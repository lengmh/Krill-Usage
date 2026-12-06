# Krill Usage for TrafficMonitor

独立的 Windows x64 客户端。“Krill 额度”分两行显示。第一行是当前套餐的剩余额度 / 总额度（如 `$230 / $600`），第二行是该套餐的额度重置日期（如 `Reset on Dec 7`），按 Windows 本地时区显示英文月日。服务端未提供重置时间时显示 `Reset date unavailable`。悬停可查看余额、最近更新时间及前八个套餐的详情。按服务端顺序选择第一个仍有额度的 active 套餐，全部用尽时显示余额。每 5 分钟自动查询一次，也可左键单击“Krill 额度”立即查询。查询进行中时会合并重复点击，遇到限流按服务端的 Retry-After 延后，失败时显示错误状态。

## 安装与登录

1. 准备 64 位 TrafficMonitor（目标版本 1.85.1）、.NET Framework 4.8 和安装在 `%ProgramFiles%\nodejs\node.exe` 的 64 位 Node.js 22 或更高版本。
2. 退出 TrafficMonitor，将 `KrillUsage-TrafficMonitor-0.1.3-x64.zip` 内 `plugins` 目录的内容复制到 `TrafficMonitor.exe` 同级的 `plugins` 目录。确认 `plugins\KrillUsage.dll` 和 `plugins\KrillUsage\KrillClient.exe` 同时存在。
3. 启动 TrafficMonitor，右键进入「其他功能 → 插件管理」，选中 **Krill Usage** 并打开「选项」。用邮箱密码登录，或选择「输入 JWT」粘贴 `krill_jwt`。保存后插件会自动查询。
4. 在任务栏窗口右键的「显示项目」中勾选 **Krill 额度**。主窗口需使用支持该插件项目的皮肤。

在插件选项的“第二行显示”中选择“套餐重置日期”或“距套餐重置”，点击“保存显示设置”即可切换，重启后保留。倒计时按本地时钟更新，如 `Reset in 1d 01h`。不足一天时显示小时和分钟，如 `Reset in 3h 08m`。到达重置时间后显示 `Reset in 0m`，等待服务端返回新的重置时间。

关闭 VS Code 或 Codex 后仍可刷新。退出 TrafficMonitor 后定时查询停止。JWT 过期时在插件选项中重新登录；需要额外验证时可在浏览器完成登录并选择手动输入 JWT。

## 账户数据

邮箱与密码用于向 Krill 的固定 HTTPS 登录接口申请 JWT。客户端只保存 JWT，使用 Windows DPAPI 当前用户加密后写入 `%LOCALAPPDATA%\KrillUsage\TrafficMonitor\session.dat`。额度和余额通过 Krill 的订阅接口读取，显示结果保存在进程内存。插件选项中的「清除本地登录」删除此客户端的会话文件。JWT 具有账户登录权限，请仅在本地输入框中输入。

## 从源码构建

在安装了 MSVC C++ 工具链和 Windows SDK 的 **x64 Native Tools Command Prompt** 中，从仓库根目录执行：

```powershell
powershell -ExecutionPolicy Bypass -File plugins/trafficmonitor/build.ps1
```

安装包位于 `plugins/trafficmonitor/build/KrillUsage-TrafficMonitor-0.1.3-x64.zip`。构建脚本将 VS Code 扩展的 `api`、`model`、`format`、`constants`、`jwt` 模块复制到独立插件包中。运行时 DLL 通过独立客户端调用这些模块。

插件接口 v6 取自 TrafficMonitor 作者维护的 [TrafficMonitorPlugins SDK](https://github.com/zhongyang219/TrafficMonitorPlugins/blob/570888a3ea2633a61355a9bd90705c812fee2610/include/PluginInterface.h)，与目标宿主 V1.85.1 的接口文件逐字节一致。SDK 的 [MIT 版权及许可](https://github.com/zhongyang219/TrafficMonitorPlugins/blob/570888a3ea2633a61355a9bd90705c812fee2610/LICENSE) 随源码和 ZIP 保留；本项目许可证见根目录 `LICENSE` 与 `NOTICE`。插件包不包含 TrafficMonitor 主程序。
