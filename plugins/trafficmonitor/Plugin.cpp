#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>
#include <ctime>
#include <vector>
#include "sdk/PluginInterface.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;
namespace {
struct Handle {
    HANDLE value = nullptr;
    void reset(HANDLE next = nullptr) { if (value) CloseHandle(value); value = next; }
    ~Handle() { reset(); }
    Handle() = default;
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};
struct Guard {
    SRWLOCK& lock;
    explicit Guard(SRWLOCK& value) : lock(value) { AcquireSRWLockExclusive(&lock); }
    ~Guard() { ReleaseSRWLockExclusive(&lock); }
};

bool launch(bool options, Handle& process, Handle& reader) {
    wchar_t path[32768];
    DWORD length = GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase), path, 32768);
    if (!length || length >= 32768) return false;
    std::wstring exe(path, length);
    exe.resize(exe.find_last_of(L"\\/") + 1);
    exe += L"KrillUsage\\KrillClient.exe";
    std::wstring command = L"\"" + exe + (options ? L"\" options" : L"\" refresh");
    STARTUPINFOEXW startup{};
    Handle writer;
    std::vector<unsigned char> storage;
    if (!options) {
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        if (!CreatePipe(&reader.value, &writer.value, &sa, 16384)) return false;
        SIZE_T size = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
        storage.resize(size);
        startup.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
        if (!InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &size)) return false;
        if (!UpdateProcThreadAttribute(startup.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                &writer.value, sizeof(HANDLE), nullptr, nullptr)) {
            DeleteProcThreadAttributeList(startup.lpAttributeList);
            return false;
        }
        startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        startup.StartupInfo.hStdOutput = writer.value;
    }
    startup.StartupInfo.cb = options ? sizeof(STARTUPINFOW) : sizeof(startup);
    PROCESS_INFORMATION pi{};
    BOOL ok = CreateProcessW(exe.c_str(), &command[0], nullptr, nullptr, !options,
        options ? 0 : CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr, &startup.StartupInfo, &pi);
    if (startup.lpAttributeList) DeleteProcThreadAttributeList(startup.lpAttributeList);
    if (!ok) return false;
    CloseHandle(pi.hThread);
    process.reset(pi.hProcess);
    return true;
}

bool countdownEnabled() {
    DWORD enabled = 0, size = sizeof(enabled);
    return RegGetValueW(HKEY_CURRENT_USER, L"Software\\KrillUsage\\TrafficMonitor", L"Countdown",
        RRF_RT_REG_DWORD, nullptr, &enabled, &size) == ERROR_SUCCESS && enabled == 1;
}

std::wstring remainingTime(long long seconds) {
    if (seconds <= 0) return L"0m";
    if (seconds < 60) return L"<1m";
    const long long minutes = seconds / 60, hours = minutes / 60;
    wchar_t text[64];
    if (hours >= 24) swprintf_s(text, L"%lldd %02lldh", hours / 24, hours % 24);
    else if (hours) swprintf_s(text, L"%lldh %02lldm", hours, minutes % 60);
    else swprintf_s(text, L"%lldm", minutes);
    return text;
}

// Select the same fitted font for measurement and painting. The caller restores the DC.
HFONT selectRowFont(HDC dc, int rowHeight) {
    LOGFONTW font{};
    TEXTMETRICW metrics{};
    if (rowHeight <= 0 || !GetTextMetricsW(dc, &metrics) || metrics.tmHeight <= rowHeight ||
        !GetObjectW(GetCurrentObject(dc, OBJ_FONT), sizeof(font), &font)) return nullptr;
    font.lfHeight = rowHeight;
    font.lfWidth = 0;
    HFONT fitted = CreateFontIndirectW(&font);
    if (fitted) SelectObject(dc, fitted);
    return fitted;
}

class Plugin final : public ITMPlugin, public IPluginItem {
    mutable SRWLOCK lock = SRWLOCK_INIT;
    Handle process, reader, options;
    bool countdown = countdownEnabled();
    long long resetEpoch = 0;
    ULONGLONG next = 0, started = 0, retryAllowed = 0;

    std::wstring displayValue() const {
        const size_t split = value.find(L'\n');
        if (!countdown || resetEpoch <= 0 || split == std::wstring::npos) return value;
        return value.substr(0, split + 1) + L"Reset in " + remainingTime(resetEpoch - std::time(nullptr));
    }
    std::wstring manualRefreshRows;
    bool showingManualRefresh() const { return process.value && !manualRefreshRows.empty(); }
    std::wstring visibleRows() const { return showingManualRefresh() ? L"刷新中" : displayValue(); }

    bool drawingTaskbar = true;
    int taskbarHeight = 0;
    COLORREF textColor = CLR_INVALID;
    std::wstring value = L"待刷新", detail = L"Krill Usage";

    void failed(ULONGLONG now) {
        value = L"刷新失败";
        detail = L"请检查插件文件、Node.js 安装与本地登录。";
        resetEpoch = 0;
        next = now + 300000;
    }
    void receive(ULONGLONG now) {
        // The helper has exited. Its bounded UTF-8 reply fits in the pipe buffer.
        char bytes[16384];
        DWORD count = 0;
        if (!ReadFile(reader.value, bytes, sizeof(bytes), &count, nullptr) || !count) { failed(now); return; }
        std::wstring reply(count, 0);
        int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, count, &reply[0], count);
        reply.resize(chars);
        size_t first = reply.find(L'\n'), second = reply.find(L'\n', first + 1);
        if (first == std::wstring::npos || second == std::wstring::npos) { failed(now); return; }
        int seconds = 0, cooldown = 0;
        long long epoch = 0;
        if (swscanf_s(reply.substr(0, first).c_str(), L"%d %lld %d", &seconds, &epoch, &cooldown) != 3 ||
            seconds < 1 || seconds > 3600 || cooldown < 0 || cooldown > seconds) { failed(now); return; }
        resetEpoch = epoch;
        retryAllowed = now + 1000ULL * cooldown;
        value = reply.substr(first + 1, second - first - 1);
        const size_t separator = value.find(L'\t');
        if (separator != std::wstring::npos) value[separator] = L'\n';
        detail = reply.substr(second + 1);
        next = now + seconds * 1000;
    }
    void startRefresh(ULONGLONG now, bool manual) {
        // Measure the previous rows while painting the manual progress message.
        manualRefreshRows = manual ? displayValue() : std::wstring();
        started = now;
        if (!launch(false, process, reader)) { reader.reset(); failed(now); }
    }
public:
    int OnMouseEvent(MouseEventType type, int, int, void*, int) override {
        if (type != MT_LCLICKED) return 0;
        Guard guard(lock);
        const ULONGLONG now = GetTickCount64();
        if (!process.value && !options.value && now >= retryAllowed) startRefresh(now, true);
        return 1;
    }
    IPluginItem* GetItem(int index) override { return index == 0 ? this : nullptr; }
    const wchar_t* GetItemName() const override { return L"Krill 额度"; }
    const wchar_t* GetItemId() const override { return L"lengmh.krill-usage.quota"; }
    const wchar_t* GetItemLableText() const override { return L"Krill "; }
    const wchar_t* GetItemValueSampleText() const override { return L"Reset date unavailable"; }
    bool IsCustomDraw() const override { return true; }
    int GetItemWidth() const override { return 130; }
    int GetItemWidthEx(void* context) const override {
        HDC dc = static_cast<HDC>(context);
        if (!dc) return 0;
        std::wstring rows;
        int height;
        {
            Guard guard(lock);
            rows = showingManualRefresh() ? manualRefreshRows : displayValue();
            height = taskbarHeight;
        }
        const int saved = SaveDC(dc);
        if (!saved) return 0;
        const size_t split = rows.find(L'\n');
        HFONT fitted = split == std::wstring::npos ? nullptr : selectRowFont(dc, height / 2);
        const UINT flags = DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX;
        RECT first{}, second{};
        DrawTextW(dc, rows.c_str(), split == std::wstring::npos ? -1 : static_cast<int>(split), &first, flags);
        if (split != std::wstring::npos) DrawTextW(dc, rows.c_str() + split + 1, -1, &second, flags);
        RestoreDC(dc, saved);
        if (fitted) DeleteObject(fitted);
        return max(first.right, second.right) + 2;
    }
    void OnExtenedInfo(ExtendedInfoIndex index, const wchar_t* data) override {
        if (!data) return;
        Guard guard(lock);
        if (index == EI_VALUE_TEXT_COLOR) textColor = static_cast<COLORREF>(wcstoul(data, nullptr, 10));
        if (index == EI_DRAW_TASKBAR_WND) drawingTaskbar = data[0] == L'1';
    }
    void DrawItem(void* context, int x, int y, int w, int h, bool dark) override {
        HDC dc = static_cast<HDC>(context);
        if (!dc || w < 1 || h < 1) return;
        std::wstring rows;
        COLORREF color;
        {
            Guard guard(lock);
            rows = visibleRows();
            color = textColor;
            if (drawingTaskbar) taskbarHeight = h;
        }
        const int saved = SaveDC(dc);
        if (!saved) return;
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, color != CLR_INVALID ? color : (dark ? RGB(255,255,255) : RGB(0,0,0)));
        const size_t split = rows.find(L'\n');
        RECT bounds{x, y, x + w, y + h};
        const UINT flags = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS;
        HFONT compact = nullptr;
        if (split == std::wstring::npos) {
            DrawTextW(dc, rows.c_str(), -1, &bounds, flags);
        } else {
            const int rowHeight = max(1, h / 2);
            compact = selectRowFont(dc, rowHeight);
            bounds.bottom = y + rowHeight;
            DrawTextW(dc, rows.c_str(), static_cast<int>(split), &bounds, flags);
            bounds.top = bounds.bottom;
            bounds.bottom = y + h;
            DrawTextW(dc, rows.c_str() + split + 1, -1, &bounds, flags);
        }
        RestoreDC(dc, saved);
        if (compact) DeleteObject(compact);
    }
    const wchar_t* GetInfo(PluginInfoIndex index) override {
        static const wchar_t* const info[] = { L"Krill Usage", L"Krill 套餐额度与账户余额", L"Krill Usage contributors", L"2026 Krill Usage contributors", L"0.1.4", L"https://github.com/lengmh/Krill-Usage" };
        return index >= 0 && index < TMI_MAX ? info[index] : L"";
    }
    const wchar_t* GetItemValueText() const override {
        thread_local std::wstring copy;
        Guard guard(lock); copy = visibleRows(); return copy.c_str();
    }
    const wchar_t* GetTooltipInfo() override {
        thread_local std::wstring copy;
        Guard guard(lock); copy = showingManualRefresh() ? L"正在读取 Krill 额度。" : detail; return copy.c_str();
    }
    OptionReturn ShowOptionsDialog(void*) override {
        Guard guard(lock);
        if (!options.value) {
            Handle unused;
            if (!launch(true, options, unused)) detail = L"无法打开 Krill Usage 选项。";
        }
        return OR_OPTION_UNCHANGED;
    }
    void DataRequired() override {
        Guard guard(lock);
        ULONGLONG now = GetTickCount64();
        if (options.value) {
            if (WaitForSingleObject(options.value, 0) == WAIT_TIMEOUT) return;
            DWORD result = 0;
            GetExitCodeProcess(options.value, &result);
            options.reset();
            countdown = countdownEnabled();
            if (result == 1) { // Account changed. Discard any old account's pending reply and display.
                process.reset(); reader.reset(); resetEpoch = 0; next = 0; retryAllowed = 0;
                value = L"待刷新"; detail = L"账户已更新。";
            }
        }
        if (process.value) {
            if (WaitForSingleObject(process.value, 0) == WAIT_TIMEOUT) {
                if (now - started < 45000) return;
                process.reset(); reader.reset(); failed(now); return;
            }
            DWORD code = 2;
            GetExitCodeProcess(process.value, &code);
            process.reset();
            if (code == 0) receive(now); else failed(now);
            reader.reset(); return;
        }
        if (now >= next && now >= retryAllowed) startRefresh(now, false);
    }
};
}
extern "C" __declspec(dllexport) ITMPlugin* TMPluginGetInstance() {
    static Plugin plugin;
    return &plugin;
}
