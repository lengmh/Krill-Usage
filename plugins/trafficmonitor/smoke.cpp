#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <iostream>
#include <string>
#include "sdk/PluginInterface.h"

static int testRefresh(ITMPlugin* plugin, IPluginItem* item, bool manual, const std::wstring& root) {
    const std::wstring oldRows = L"$23 / $60\nReset on January 31";
    const std::wstring newRows = L"$24 / $60\nReset on February 1";
    auto waitFor = [&](auto condition) {
        for (int i = 0; i < 160; ++i) {
            plugin->DataRequired();
            if (condition()) return true;
            Sleep(50);
        }
        return false;
    };
    auto matches = [&](const std::wstring& rows, const wchar_t* tooltip) {
        return item->GetItemValueText() == rows && std::wstring(plugin->GetTooltipInfo()) == tooltip;
    };
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return 20;
    auto run = [&]() {
        if (!waitFor([&] { return matches(oldRows, L"old tooltip"); })) return 21;
        item->DrawItem(dc, 0, 0, 240, 40, false);
        const int width = item->GetItemWidthEx(dc);
        if (width <= 2) return 22;
        if (manual) item->OnMouseEvent(IPluginItem::MT_LCLICKED, 0, 0, nullptr, 0);
        if (!waitFor([&] {
            return GetFileAttributesW((root + L"\\pending").c_str()) != INVALID_FILE_ATTRIBUTES;
        })) return 23;

        // The helper has signalled that it is running, but cannot return until released.
        const bool expected = manual
            ? matches(L"\u5237\u65b0\u4e2d", L"\u6b63\u5728\u8bfb\u53d6 Krill \u989d\u5ea6\u3002")
            : matches(oldRows, L"old tooltip");
        const int pendingWidth = item->GetItemWidthEx(dc);
        HANDLE release = CreateFileW((root + L"\\release").c_str(), GENERIC_WRITE, FILE_SHARE_READ,
            nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (release == INVALID_HANDLE_VALUE) return 24;
        CloseHandle(release);
        if (!waitFor([&] { return matches(newRows, L"new tooltip"); })) return 25;
        if (!expected) return 26;
        if (width != pendingWidth) return 27;
        return 0;
    };
    const int result = run();
    DeleteDC(dc);
    if (result) std::cerr << (manual ? "Manual" : "Scheduled") << " refresh probe failed: " << result << '\n';
    else std::cout << (manual
        ? "Manual refresh: progress value and tooltip shown at unchanged width\n"
        : "Scheduled refresh: prior quota and tooltip retained at unchanged width\n");
    return result;
}

int wmain(int argc, wchar_t** argv) {
    const bool testCooldown = argc == 3 && std::wstring(argv[2]) == L"cooldown";
    const bool testRefreshState = argc == 4 && (std::wstring(argv[2]) == L"auto" || std::wstring(argv[2]) == L"manual");
    if (argc != 2 && !testCooldown && !testRefreshState) return 1;
    HMODULE dll = LoadLibraryW(argv[1]);
    if (!dll) {
        std::cerr << "LoadLibrary failed: " << GetLastError() << '\n';
        return 2;
    }
    auto entry = reinterpret_cast<ITMPlugin* (*)()>(GetProcAddress(dll, "TMPluginGetInstance"));
    auto plugin = entry ? entry() : nullptr;
    if (!plugin || plugin->GetAPIVersion() != 6 || plugin->GetItem(1) != nullptr) return 3;
    auto item = plugin->GetItem(0);
    if (!item || std::wstring(item->GetItemId()) != L"lengmh.krill-usage.quota") return 4;
    if (testRefreshState) return testRefresh(plugin, item, std::wstring(argv[2]) == L"manual", argv[3]);
    if (testCooldown) {
        auto waitFor = [&](const wchar_t* expected) {
            for (int i = 0; i < 100; ++i) {
                plugin->DataRequired();
                if (std::wstring(item->GetItemValueText()) == expected) return true;
                Sleep(50);
            }
            return false;
        };
        if (!waitFor(L"rate limited")) return 8;
        item->OnMouseEvent(IPluginItem::MT_LCLICKED, 0, 0, nullptr, 0);
        if (std::wstring(item->GetItemValueText()) != L"rate limited") return 9;
        plugin->ShowOptionsDialog(nullptr);
        if (!waitFor(L"new account")) {
            std::cerr << "Previous account's cooldown blocked the new account refresh\n";
            return 10;
        }
        std::cout << "Previous account cooldown does not block refresh after credentials change\n";
        return 0;
    }
    bool refreshed = false;
    for (int i = 0; i < 250; ++i) {
        plugin->DataRequired();
        std::wstring value(item->GetItemValueText());
        if (value.rfind(L"$23 / $60\nReset on ", 0) == 0 &&
            std::wstring(plugin->GetTooltipInfo()).find(L"$3.00") != std::wstring::npos) {
            refreshed = true;
            break;
        }
        Sleep(100);
    }
    if (!refreshed) {
        std::wcerr << L"Unexpected quota value: " << item->GetItemValueText() << L'\n';
        return 5;
    }
    HDC dc = CreateCompatibleDC(nullptr);
    // Monochrome is sufficient to detect text in both rows without a desktop.
    HBITMAP bitmap = CreateBitmap(240, 40, 1, 1, nullptr);
    if (!dc || !bitmap) return 6;
    HGDIOBJ previous = SelectObject(dc, bitmap);
    if (!previous || previous == HGDI_ERROR || !PatBlt(dc, 0, 0, 240, 40, WHITENESS)) return 6;
    plugin->OnExtenedInfo(ITMPlugin::EI_VALUE_TEXT_COLOR, L"0");
    item->DrawItem(dc, 0, 0, 240, 40, false);
    bool rows[2] = {};
    for (int y = 0; y < 40; ++y)
        for (int x = 0; x < 240; ++x)
            if (GetPixel(dc, x, y) == RGB(0, 0, 0)) rows[y / 20] = true;
    SelectObject(dc, previous);
    DeleteObject(bitmap);
    DeleteDC(dc);
    if (!rows[0] || !rows[1]) return 7;
    std::cout << "DLL ABI, DPAPI-to-worker quota refresh, tooltip, and both rendered rows passed\n";
    return 0;
}
