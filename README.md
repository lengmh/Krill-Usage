<p align="center">
  <img src="media/readme-header.png" alt="Krill Usage" width="100%" />
</p>

<p align="center">
  <strong>Know what’s left without opening the dashboard.</strong><br />
  Check your remaining Krill quota and account balance from VS Code or Codex. Unofficial companion.
</p>

<p align="center">
  <a href="https://github.com/lengmh/Krill-Usage/releases"><img src="https://img.shields.io/github/v/release/lengmh/Krill-Usage?style=flat-square" alt="Latest release" /></a>
  <a href="https://github.com/lengmh/Krill-Usage/stargazers"><img src="https://img.shields.io/github/stars/lengmh/Krill-Usage?style=flat-square" alt="GitHub stars" /></a>
  <a href="https://github.com/lengmh/Krill-Usage/blob/main/LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--only-blue?style=flat-square" alt="License: GPL-3.0-only" /></a>
</p>

<p align="center">
  <a href="#选择客户端">Quick Start</a> ·
  <a href="#功能">Features</a> ·
  <a href="https://github.com/lengmh/Krill-Usage/blob/main/plugins/krill-usage/README.md">Codex Docs</a> ·
  <a href="https://github.com/lengmh/Krill-Usage/releases">Releases</a>
</p>

# Krill Usage

非官方 Krill 额度查看工具，提供 VS Code 状态栏扩展、Codex 桌面插件和独立的 TrafficMonitor 插件，用于查看套餐剩余额度与账户余额。

本项目由独立开发者维护，与 Krill 运营方无隶属、授权背书或官方支持关系。Krill 名称仅用于说明适配的服务。

## 选择客户端

- **VS Code**：在状态栏查看额度，悬停查看详情，点击立即刷新。需要桌面版 VS Code 1.95+；安装与设置见下文。
- **Codex**：通过本地 MCP 服务显示额度面板、刷新按钮和设置入口。需要支持插件与 MCP App 扩展入口的桌面应用，以及 Node.js 22+。邮箱密码登录及新增或替换 JWT 仅支持 Windows 10/11 与 .NET Framework 4.8 或更高的 4.x 版本；macOS/Linux 仅能使用已存凭据，不能完成首次 JWT 设置。详见 [Codex 插件说明](plugins/krill-usage/README.md)。

- **TrafficMonitor**：Windows x64 独立版，在任务栏显示套餐剩余额度或余额，关闭 VS Code 后仍自动刷新。构建、安装和登录见 [TrafficMonitor 插件说明](plugins/trafficmonitor/README.md)。

三个客户端分别保存凭据，Codex 不会读取 VS Code SecretStorage 或浏览器凭据。`krill_jwt` 是账户登录凭据，不保证只读权限；不要发送到聊天、写入命令参数或提交到仓库。

## VS Code 扩展

### 功能

- 使用邮箱和密码登录，默认在 VS Code `SecretStorage` 记住账号以便 JWT 失效后重新登录；也可关闭密码保存或手动输入 JWT。
- 默认每 3 分钟查询一次，支持 1–60 分钟刷新间隔。
- 按 API 返回顺序，显示第一个状态为 active 且仍有额度的套餐。
- 没有可用 active 套餐时显示账户余额，包括所有 active 套餐额度为 0 的情况。
- 悬停查看全部套餐、余额、状态、百分比和时间信息，不创建 Webview 或编辑器标签页。
- 支持状态栏图标、余额显示和低额度阈值设置；修改显示设置立即生效。
- 查询失败时直接标注「刷新失败 · 旧数据」；Hover 提供失败阶段、HTTP 状态或安全网络错误码、重试次数与时间，输出面板 `Krill Usage` 有更简短的诊断日志（不含邮箱、密码、JWT 或响应正文）。数据超过刷新间隔时标注「数据已过期」。请勿将旧数据视为当前可用额度。
- 偶发额度 GET 网络/5xx 故障最多重试一次；失败后短暂冷却，尊重 HTTP 429/503 的 `Retry-After`；手动点击不绕过服务器限流。单次请求有绝对超时，登录成功后先安全保存新 JWT，再查询额度。
- 切换或清除凭据后，丢弃旧账号的迟到请求结果。

### 安装

需要桌面版 VS Code 1.95 或更新版本。此扩展使用 Node.js API，不支持纯浏览器版 VS Code。

1. 下载 [krill-usage-0.1.7.vsix](https://github.com/lengmh/Krill-Usage/releases/download/v0.1.7/krill-usage-0.1.7.vsix)。
2. 打开 Extensions，选择右上角 `...` → **Install from VSIX...**，选择下载的 VSIX。
3. 执行 **Developer: Reload Window**。

也可从命令行安装：

```powershell
code --install-extension .\krill-usage-0.1.7.vsix --force
```

发布者标识为 `lengmh`。此前手动安装的 `krill-ai.krill-usage` 属于不同扩展标识，请先卸载旧版本，避免两个实例同时轮询。新标识不会自动继承旧标识的 SecretStorage 凭据，需要重新设置 JWT。

### 首次使用

`krill_jwt` 是账号登录凭据，不能保证只读权限。请先阅读随包提供的 [PRIVACY.md](PRIVACY.md)，不要公开、截图分享或提交到仓库。

1. 执行 **Krill: Log In (Email/Password)**，在原生输入框输入邮箱与密码。
2. 扩展通过 Krill 固定 HTTPS 登录接口取得 JWT，先保存凭据，再查询额度；若额度 GET 暂时失败，已获取的 JWT 仍可供后续刷新使用。
3. 默认记住邮箱和密码，JWT 明确失效时自动重新登录一次；仅确定账号密码失效或需要人工验证时暂停自动登录；网络/服务器临时故障不会锁定账号，已获取的新 JWT 也不会因额度查询失败被丢弃。
4. 如只想保存 JWT，关闭 **Krill Usage: Remember Password**。已有密码会被清除，JWT 保留；重新开启后需再次手动登录。

本版升级保留 `lengmh.krill-usage` 标识和原有 JWT。VS Code 与 Codex 均为 v0.1.7；Codex 登录使用独立的 Windows 原生窗口和系统凭据库，详见下方说明。

### 命令

- `Krill: Log In (Email/Password)`：使用 Krill 邮箱和密码登录。
- `Krill: Set JWT`：手动设置 JWT，清除此前记住的账号密码。
- `Krill: Refresh Usage`：立即刷新。
- `Krill: Clear Credentials`：确认后清除本地凭据和当前窗口数据，不撤销服务端 JWT。

若需要验证码、TOTP 或第三方登录，请先在浏览器正常登录 Krill，再将 Local Storage 中的 `krill_jwt` 粘贴到 **Krill: Set JWT** 的密码框。不要将凭据发送到聊天。

### 设置

在 Settings 中搜索 `Krill Usage`：

- `krillUsage.rememberPassword`：默认开启，在 SecretStorage 保存邮箱密码；应用级设置，不接受仓库工作区覆盖。
- `krillUsage.refreshIntervalMinutes`：刷新间隔，默认 `3` 分钟，范围 `1–60`。
- `krillUsage.showBalanceInStatusBar`：显示套餐时附带账户余额，默认关闭。
- `krillUsage.statusBarIcon`：状态栏 Codicon，默认 `pulse`。
- `krillUsage.lowQuotaWarningPercent`：低额度警告阈值，默认 `15`。
- `krillUsage.lowQuotaCriticalPercent`：严重低额度阈值，默认 `5`。

阈值依据当前套餐的 `remaining_usd / daily_limit_usd × 100`。小于或等于严重阈值时使用错误背景色，否则小于或等于警告阈值时使用警告背景色。严重阈值高于警告阈值时，按警告阈值限制严重区间。

例如，剩余 `$230`、上限 `$600` 时约为 `38%`，将警告阈值设为 `50` 会显示警告背景色。没有可用 active 套餐时显示余额，不应用套餐低额度颜色。错误和旧数据标记仍会显示。

### 已知限制与排查

- 密码登录尚未使用真实 Krill 账号验证；接口变化或附加验证可能导致失败。可改用 `Krill: Set JWT`。
- JWT 过期：已记住密码时尝试恢复；只有确认账号密码错误或要求人工验证时暂停自动重登。网络故障使用有上限的退避，避免重复密码登录。
- 网络错误：Hover 可查看本次失败的阶段、错误代码、HTTP 状态及下次允许请求时间。`View → Output → Krill Usage` 可查看无敏感字段的请求诊断；网络恢复后可手动重试，但 429 / `Retry-After` 冷却期间不会重复请求。
- Cloudflare 验证：插件会报告验证错误，不自动完成或绕过验证。
- 查询失败后可能保留上次成功结果，会明确标为旧数据；成功刷新后恢复正常显示。
- 超过刷新间隔的数据会标为过期。时间显示每分钟更新一次，因此纯时间触发的标记最多有约 1 分钟显示延迟。
- 多窗口共享 SecretStorage。自动密码重登使用本地全局存储中的短期排他锁并重读共享凭据，避免同一时刻重复登录；清除或切换账号时丢弃迟到的旧查询结果。SecretStorage 本身仍不提供跨进程原子比较交换，极端并发下不能保证完全消除写入竞态。
- 额度和计费以 Krill 服务端为准；接口或登录方式变化可能导致扩展失效。
- `extensionKind: ["ui"]`：使用 Remote SSH、WSL 或 Dev Container 时优先在本地 UI Extension Host 运行。

## Codex 插件

Codex 插件版本为 `0.1.7`。面板显示全部套餐、账户余额、额度重置时间和套餐到期时间；点击刷新直接调用本地服务。面板可见时按设置查询，隐藏或关闭后停止界面定时查询，不提供常驻状态栏或无限期后台轮询。

### 下载与安装

从本仓库的 [v0.1.7 Release](https://github.com/lengmh/Krill-Usage/releases/tag/v0.1.7) 下载与目标系统和 CPU 架构匹配的平台包，以及 [SHA256SUMS-v0.1.7](https://github.com/lengmh/Krill-Usage/releases/download/v0.1.7/SHA256SUMS-v0.1.7) 校验文件：

- Windows x64：[krill-usage-codex-0.1.7-win32-x64.tar.gz](https://github.com/lengmh/Krill-Usage/releases/download/v0.1.7/krill-usage-codex-0.1.7-win32-x64.tar.gz)
- macOS Apple Silicon：[krill-usage-codex-0.1.7-darwin-arm64.tar.gz](https://github.com/lengmh/Krill-Usage/releases/download/v0.1.7/krill-usage-codex-0.1.7-darwin-arm64.tar.gz)
- Linux x64：[krill-usage-codex-0.1.7-linux-x64.tar.gz](https://github.com/lengmh/Krill-Usage/releases/download/v0.1.7/krill-usage-codex-0.1.7-linux-x64.tar.gz)

平台包包含对应平台的原生凭据库模块，不能跨平台复制使用。macOS/Linux 包不提供新 JWT 输入方式；没有已存凭据时，无法完成账户设置。其他平台或架构可参考[源码构建说明](plugins/krill-usage/README.md#从源码构建并安装)，构建成功不等同于宿主验收通过。

安装前确认 Node.js 22+ 在桌面应用启动环境的 PATH 中可用，并且终端能运行支持插件命令的 Codex CLI。安装 Node.js 不会自动提供 `codex` 命令。

1. 在下载目录校验平台包。Windows PowerShell 示例：

   ```powershell
   Get-FileHash .\krill-usage-codex-0.1.7-win32-x64.tar.gz -Algorithm SHA256
   ```

   将输出的完整 SHA256 值与 `SHA256SUMS-v0.1.7` 中同名文件的校验值比较，忽略字母大小写。不一致时停止安装并重新下载。
2. 校验一致后解压。Windows 示例：

   ```powershell
   tar -xzf krill-usage-codex-0.1.7-win32-x64.tar.gz
   ```

   其他平台将文件名替换为下载的对应平台包。解压后的 `krill-usage-codex` 根目录包含 `.agents/plugins/marketplace.json` 和 `plugins/krill-usage`。
3. 进入解压后的根目录，用 Codex CLI 注册：

   ```sh
   cd krill-usage-codex
   codex plugin marketplace add .
   ```

4. 重启桌面应用，在 Plugins Directory 中选择「Krill Usage Local」，安装 `krill-usage`，然后打开新会话。
5. Windows 用户按 [Codex 本地账户设置](plugins/krill-usage/README.md#本地账户设置)操作，在本地原生窗口登录或输入 JWT，再回到面板刷新。不要在终端、聊天、MCP 参数或普通设置中输入 JWT。

旧版使用者已反馈安装验收通过；本次登录更新尚未完成真实账户及桌面验收，旧版环境信息与逐项结果也尚未提供，验收范围与复核项目见 [Codex 宿主验收说明](plugins/krill-usage/README.md#桌面宿主验收与复核)。

### 发布文件与源码对应关系

本次 [v0.1.7 Release](https://github.com/lengmh/Krill-Usage/releases/tag/v0.1.7) 同时提供 VS Code VSIX 和 Codex 三平台包，全部从同一冻结提交构建。下载 [完整源码](https://github.com/lengmh/Krill-Usage/releases/download/v0.1.7/krill-usage-0.1.7-source.zip)，通过 [SHA256SUMS-v0.1.7](https://github.com/lengmh/Krill-Usage/releases/download/v0.1.7/SHA256SUMS-v0.1.7) 和 [RELEASE-0.1.7.json](https://github.com/lengmh/Krill-Usage/releases/download/v0.1.7/RELEASE-0.1.7.json) 核对 SHA256、源提交与平台。

历史 v0.1.5（VS Code + Codex）和 v0.1.6（Codex 隐私修正）的发行标签及原始资产均保留。

## 开发与验证

### VS Code

开发工具需要 Node.js 22 或更新版本。安装依赖并运行检查：

```sh
npm ci --ignore-scripts
npm run check
npm test
```

运行真实 VS Code 扩展宿主测试（Linux 无桌面环境时需要 Xvfb）：

```sh
xvfb-run -a npm run test:host
```

有桌面的 macOS 或 Windows 可直接运行 `npm run test:host`。测试会下载 VS Code，在隔离配置和临时扩展副本中运行。HTTP 返回值和交互输入使用合成数据；生产代码、宿主命令、设置与状态栏 API 参与执行。不需要 JWT，也不访问真实 Krill API。

[GitHub Actions](https://github.com/lengmh/Krill-Usage/actions) 对每次主分支提交和 Pull Request 运行单元/行为回归测试、VSIX 打包检查，以及 VS Code 1.95.0 和 stable 两个版本的扩展宿主测试。宿主 API 断言不等同于深浅色或高对比度主题的像素可读性验收。验证范围见 `TEST_REPORT.md`。

构建 VSIX：

```sh
npm run package
```

输出为 `krill-usage-0.1.7.vsix`。普通 CI 不创建 Release；v0.1.7 使用单独的、受校验的一次性 GitHub Release 工作流，不会自动发布 VS Code Marketplace。

### Codex

Codex 的依赖、构建与平台打包流程独立于 VS Code 扩展。请在 `plugins/krill-usage` 中按 [Codex 开发说明](plugins/krill-usage/README.md#打包与测试)运行检查、构建和测试。

## 许可证与署名

Copyright (c) 2026 MAOHENG LENG (lengmh) and Krill Usage contributors.

0.1.4 及之后版本使用 GNU GPL v3.0（仅该版本，全文见 `LICENSE`），标识为 `GPL-3.0-only`。允许商业使用；分发本扩展或其修改版本时，应按 GPL 提供相应源码并保留适用的版权、许可证及修改说明。许可证不要求未分发的内部修改向公众公开，也不要求将作者姓名用作衍生产品名称。

`NOTICE` 保留原始版权及 0.1.3 的 MIT 许可声明。已经按 MIT 提供的 0.1.3 不会被追溯改为 GPL。
