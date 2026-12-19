<!-- Suggested forum title: [Release][Multi-Axis][v2.2 Rewrite] MotionBridge + Fallen Doll Mod — Most Experiments, TCode & Intiface (Handy / OSR2 / SR6) -->

![PixPin_2026-08-27_03-20-02|690x374](upload://cvGVBFJtcoofbpj2SVQhdvHgOrE.jpeg)
![PixPin_2026-08-27_03-21-04|690x375](upload://xEfgn154cZX6ZGT6s5J4YBJMRUm.jpeg)

## English

This project provides real-time multi-axis hardware output for **Operation Lovecraft: Fallen Doll** through two components that run together:

- **Fallen Doll Mod**: runs inside the game, reads live bone data during an HAnime, and streams it out.
- **MotionBridge**: a portable Windows app that receives the stream, calculates six-axis motion, shows a 3D preview, and drives your hardware.

Steam pages: [Fallen Doll Playtest](https://store.steampowered.com/app/1685960/) | [Fallen Doll Demo](https://store.steampowered.com/app/1811180/)

### Supported versions and devices

Download the Mod package that matches your exact game edition. Packages for different editions cannot be mixed, because installing the wrong package prevents the Mod from loading.

| Game edition | Supported modes | Mod release label |
| --- | --- | --- |
| Fallen Doll Playtest `0.9.0 / 0.9.1` | Desktop, VR | `Playtest` |
| Fallen Doll Demo / Legacy `0.49` | Steam Demo (Desktop, VR), Legacy `0.49` | `Demo` |
| Fallen Doll Community `0.9.0b` | Desktop, VR (tested on build `7313`) | `Community` |

- **USB TCode** and **Wi-Fi UDP TCode** (`tcode.local:8000` by default): outputs six-axis `L0/L1/L2/R0/R1/R2` motion for SR6 and OSR2 devices (OSR2 uses `L0`).
- **Intiface Central / Desktop** (compatible with 3.1.1): drives linear devices such as the Handy on `L0` via `Position-with-duration` or `Position`.

### Main features

- **Multi-part contact recognition**: rewritten without per-action static tables, so most experiment animations work automatically across entrances, hands, feet, and breasts. When a scene has no direct contact, **Driven** or **Auto** mode can follow body movement instead.
- **Separate 3D preview**: an independent preview window can stay on top of desktop or VR mirrors so you can check direction and travel before enabling hardware output.
- **Per-axis tuning and protection**: individual output range, gain, inversion, preferred travel (expanding short strokes into a chosen interval), speed limits, linked-axis limits, return position, and default-on rotation flip protection.
- **Startup and stream-loss safety**: output starts disabled until you enable it manually. If the stream stops, output holds briefly and returns smoothly to the return position; optional auto-reconnect retries unexpected USB, Wi-Fi, or Intiface disconnects.
- **Portable Windows app**: settings stay in `config` beside `MotionBridge.exe`, so upgrading only replaces the executable. Supports English and Simplified Chinese, light/dark themes, display scaling, Windows 11 Acrylic/Mica backdrops, and startup update checks.

### Quick start

1. Download the **Fallen Doll Mod** ZIP matching your game edition and close the game completely so file locks do not block installation. Mod `v1.1.0` uses Named Pipe transport and requires **MotionBridge `v2.2.0+`**.
2. Extract the **entire** ZIP. Full packages (with UE4SS included) can be installed by double-clicking **`Install Mod.cmd`**; do not run it from inside a ZIP preview window, because the script cannot find bundled files there. Slim `v1.1.0` packages contain only the Mod files without UE4SS: install UE4SS from an earlier full package or a `-with-UE4SS` package first if needed, then replace `ue4ss\Mods\fd_tcode_probe`.
3. Download and extract the latest **MotionBridge** portable ZIP, then run `MotionBridge.exe`.
4. Launch the game and enter an HAnime. Wait until the MotionBridge footer switches from **Waiting for game input** to **Game input online** (or shows the active action name).
5. Open **3D preview** to check direction and travel. Then open **Device connection**, pick **USB**, **Wi-Fi**, or **Intiface**, set conservative axis ranges, and click **Enable output**. For Intiface, connect the device in Intiface Central first so MotionBridge can detect it.

Run the installer, game, and MotionBridge under the same Windows user account so permission boundaries do not block the data stream; administrator mode is normally not required. Click **Center & disarm** before changing hardware or testing a new pose so unverified movement cannot drive the device.

<details>
<summary>Manual Mod installation (if automatic install fails)</summary>

1. Close the game and extract the entire Mod ZIP.
2. Open the extracted `Game` folder and copy its contents (`dwmapi.dll` and the `ue4ss` folder) into the target path below. Do not copy the outer `Game` folder itself. Allow Windows to merge folders and replace files when prompted.

| Game edition | Target path inside the game root |
| --- | --- |
| Playtest `0.9.0 / 0.9.1` / Community `0.9.0b` / Legacy `0.49` | `Paralogue\Binaries\Win64` |
| Demo Desktop | `Desktop\WindowsNoEditor\Paralogue\Binaries\Win64` |
| Demo VR | `VR\WindowsNoEditor\Paralogue\Binaries\Win64` |

3. Confirm that the target path contains `dwmapi.dll`, `ue4ss\UE4SS.dll`, and `ue4ss\Mods\fd_tcode_probe\Scripts\main.lua`.

</details>

<details>
<summary>Troubleshooting: footer stays on "Waiting for game input"</summary>

The Mod adds no in-game menu, overlay, or console, so the MotionBridge footer is the only indicator that it is active. Current Mod releases stream over a local Windows Named Pipe (`\\.\pipe\MotionBridge.SkeletonStream.v1`) with no disk writes; MotionBridge also reads `%USERPROFILE%\.f8\studio\games\fallen-doll\runtime\fd-skeleton.ndjson` for older Mods or `FD_TCODE_SPOOL_FILE=1`.

Check these four items in order:

1. Verify that your Mod package matches your game edition (the repository's Latest tag points only to the newest upload and may not match your edition).
2. Confirm that the game and MotionBridge run under the same Windows user account and that `dwmapi.dll`, `ue4ss\UE4SS.dll`, and `ue4ss\Mods\fd_tcode_probe\Scripts\main.lua` exist in the target path.
3. Launch the game and check `<target path>\ue4ss\UE4SS.log` for `fd_tcode_probe` errors. If no log file is created at all, UE4SS (the Lua injection framework) did not inject.
4. If using file mode (`FD_TCODE_SPOOL_FILE=1`) or an older Mod, check whether `fd-skeleton.ndjson` updates during an HAnime and clear any old `F8STUDIO_GAMES_DIR` or `FD_TCODE_RUNTIME_DIR` environment variables.

If the problem continues, reply here or ask on Discord with your game edition, full Mod ZIP filename, scene name, and error lines from `UE4SS.log` or `Install-Mod.log`.

</details>

### Downloads and community

- **MotionBridge (Windows x64 portable)**: [latest release](https://github.com/Huarch/MotionBridge/releases/latest)
- **Fallen Doll Mod**: [all releases](https://github.com/Huarch/MotionBridge-GameMod/releases) (pick the newest **Playtest**, **Demo**, or **Community** package for your edition)
- **Discord**: [join MotionBridge Discord](https://discord.gg/wc8mn4ejsz) — [Announcements](https://discord.com/channels/1543519483942015016/1543529702558269470) | [Install help](https://discord.com/channels/1543519483942015016/1543529706769354752) | [Support](https://discord.com/channels/1543519483942015016/1543529735399809036) | [Bugs](https://discord.com/channels/1543519483942015016/1543529729993482300) | [Requests](https://discord.com/channels/1543519483942015016/1543529732015136838) | [English](https://discord.com/channels/1543519483942015016/1543529710267539496) | [中文](https://discord.com/channels/1543519483942015016/1543529720413429910) | [Showcase](https://discord.com/channels/1543519483942015016/1543546254787612752)

SHA-256 checksums are listed on each Release page for verification.

### Acknowledgements and notes

Thanks to **@mooomoo** and **@zpoogz** for testing the Handy through Intiface and sharing detailed feedback.

This is an unofficial community project. Release packages do not include game files, device drivers, or Intiface Central, which must be installed separately.

---

## 中文

本项目为 **Operation Lovecraft: Fallen Doll** 提供实时多轴设备联动，由两个配合运行的组件组成：

- **Fallen Doll Mod**：装在游戏目录内，在运行 HAnime 时采集角色骨骼数据并实时传出。
- **MotionBridge**：独立运行的 Windows 便携软件，负责接收骨骼数据、计算六轴动作、提供 3D 预览，并向硬件发送控制信号。

Steam 游戏页面：[Fallen Doll Playtest](https://store.steampowered.com/app/1685960/) | [Fallen Doll Demo](https://store.steampowered.com/app/1811180/)

### 支持的版本与设备

请根据实际游玩的游戏版本下载对应的 Mod 发布包。不同游戏版本的 Mod 包不能混用，因为装错版本会导致 Mod 无法加载。

| 游戏版本 | 支持模式 | 对应 Mod 包标签 |
| --- | --- | --- |
| Fallen Doll Playtest `0.9.0 / 0.9.1` | 桌面、VR | `Playtest` |
| Fallen Doll Demo / Legacy `0.49` | Steam Demo（桌面、VR）、Legacy `0.49` | `Demo` |
| Fallen Doll 社区版 `0.9.0b` | 桌面、VR（已实测构建 `7313`） | `Community` |

- **USB TCode** 与 **Wi-Fi UDP TCode**（默认地址 `tcode.local:8000`）：支持发送六轴 `L0/L1/L2/R0/R1/R2` 信号，适配 SR6 与 OSR2 等 TCode 设备（OSR2 只使用其中的 `L0` 轴）。
- **Intiface Central / Desktop**（兼容 3.1.1）：通过设备声明的定时位置（`Position-with-duration`）或普通位置（`Position`）功能输出 `L0` 轴，适用于 Handy 等线性设备。

### 主要功能

- **多部位接触识别**：重构后不再依赖逐条动作静态表，可以自动支持大部分实验动画，并识别入口部位、手部、脚部和胸部的接触。当场景里没有直接接触时，用户可以切到跟随模式或使用自动模式，让软件改按角色的身体移动来生成输出。
- **独立 3D 预览**：独立的预览窗口可以置顶显示在桌面或 VR 镜像画面上方，方便在启用硬件输出前核对方向和行程。
- **逐轴调节与保护**：每个轴都支持单独设置输出范围、增益、反向、偏好行程（自动放大偏短的往返幅度）、速度限制、跨轴联动限制和归位位置。软件同时默认开启旋转翻转保护，避免姿态跨过角度边界时设备突然反转。
- **启动与断流保护**：软件启动后默认不会向设备发送信号，必须由用户手动启用输出。数据流中断时，输出会短暂保持，随后平滑回到设定的归位位置；开启自动重连后，USB、Wi-Fi 或 Intiface 意外断开时也会自动尝试恢复。
- **便携运行与界面设置**：配置保存在程序同目录的 `config` 文件夹内，升级时直接替换 `MotionBridge.exe` 即可。界面支持简体中文与英文、深浅色主题、界面缩放、Windows 11 亚克力/云母背景，以及启动时检查更新。

### 快速上手

1. 下载与游戏版本匹配的 **Fallen Doll Mod** 压缩包，并先完全关闭游戏，避免文件被占用导致安装失败。`v1.1.0` 默认使用命名管道传输，必须配合 **MotionBridge `v2.2.0+`** 使用。
2. **完整解压** Mod 压缩包。如果下载的是包含 UE4SS 的完整包，直接双击运行 **`Install Mod.cmd`** 即可（不要在压缩软件预览窗口里运行，因为那样会让安装器找不到配套文件）。`v1.1.0` 为纯 Mod 精简包，不含 UE4SS 本体；游戏目录里还没有 UE4SS 时，须先通过旧版完整包或带 `-with-UE4SS` 的包安装 UE4SS，再覆盖 `ue4ss\Mods\fd_tcode_probe`。
3. 下载并解压最新版 **MotionBridge** 便携包，然后运行 `MotionBridge.exe`。
4. 启动游戏并进入 HAnime，在 MotionBridge 底栏等待状态从**等待游戏输入**变为**已收到游戏数据**（或显示当前动作名称）。
5. 打开 **3D 预览**确认方向和幅度正常，再进入**设备连接**页面选择 **USB**、**Wi-Fi** 或 **Intiface**，先设置保守的各轴输出范围，最后点击**启用输出**。使用 Intiface 时，须先在 Intiface Central 中连接设备，MotionBridge 才能识别到它。

安装器、游戏和 MotionBridge 必须使用同一个 Windows 用户账号运行，否则跨账号权限隔离会导致软件收不到数据；正常情况下不需要使用管理员权限。更换设备或测试新姿势前，应先点击**归位并停用**，防止未确认的新动作直接驱动硬件。

<details>
<summary>手动安装 Mod（仅在自动安装失败时使用）</summary>

1. 完全关闭游戏，并完整解压下载好的 Mod 压缩包。
2. 打开解压后的 `Game` 文件夹，将里面的 `dwmapi.dll` 和 `ue4ss` 文件夹复制到对应游戏版本的目标路径，不要把外层 `Game` 文件夹一起复制进去。系统提示合并文件夹或替换文件时，应选择确认。

| 游戏版本 | 游戏根目录内的目标路径 |
| --- | --- |
| Playtest `0.9.0 / 0.9.1` / 社区版 `0.9.0b` / Legacy `0.49` | `Paralogue\Binaries\Win64` |
| Demo 桌面版 | `Desktop\WindowsNoEditor\Paralogue\Binaries\Win64` |
| Demo VR 版 | `VR\WindowsNoEditor\Paralogue\Binaries\Win64` |

3. 复制完成后，检查目标路径下是否已经同时包含 `dwmapi.dll`、`ue4ss\UE4SS.dll` 和 `ue4ss\Mods\fd_tcode_probe\Scripts\main.lua` 这三个文件。

</details>

<details>
<summary>收不到游戏数据时的排查步骤</summary>

Mod 运行时不会在游戏内显示菜单、浮层或控制台窗口，因此只能通过 MotionBridge 底栏的状态来确认它是否生效。进入 HAnime 后，新版 Mod 默认通过本机命名管道（`\\.\pipe\MotionBridge.SkeletonStream.v1`）把骨骼数据直接发给 MotionBridge，运行过程中不会写入硬盘。MotionBridge 同时也兼容本地文件模式（`%USERPROFILE%\.f8\studio\games\fallen-doll\runtime\fd-skeleton.ndjson`），方便配合旧版 Mod 或设置了 `FD_TCODE_SPOOL_FILE=1` 的环境使用。

如果进入 HAnime 后底栏一直显示**等待游戏输入**，可以按下面四步排查：

1. 核对下载的 Mod 发布包是否与当前游戏版本对应。仓库的 Latest 标签只指向最近发布的那一个版本，直接下载可能会装错版本。
2. 确认游戏与 MotionBridge 运行在同一个 Windows 用户账号下，并检查目标路径中是否同时包含 `dwmapi.dll`、`ue4ss\UE4SS.dll` 和 `ue4ss\Mods\fd_tcode_probe\Scripts\main.lua`。
3. 启动游戏后打开 `<目标路径>\ue4ss\UE4SS.log`，查看 `fd_tcode_probe` 是否正常加载以及有没有报错。如果游戏启动后根本没有生成这份日志，就说明 UE4SS（用于向游戏加载 Lua 脚本的注入框架）没有成功注入。
4. 如果手动启用了文件模式（`FD_TCODE_SPOOL_FILE=1`）或仍在使用旧版 Mod，可以检查进入 HAnime 后 `fd-skeleton.ndjson` 是否存在且修改时间持续变化，同时排查系统环境变量里有没有残留旧的 `F8STUDIO_GAMES_DIR` 或 `FD_TCODE_RUNTIME_DIR`，因为这两个变量会把运行目录重定向到别处。

排查完以上四项后如果问题没有解决，可以在本帖回复或前往 Discord 反馈，并附上游戏版本、Mod 压缩包完整文件名、所在场景，以及 `UE4SS.log` 或 `Install-Mod.log` 中的报错内容。

</details>

### 下载与社区

- **MotionBridge（Windows x64 便携版）**：[最新 Release 下载](https://github.com/Huarch/MotionBridge/releases/latest)
- **Fallen Doll Mod**：[全部版本 Release 页面](https://github.com/Huarch/MotionBridge-GameMod/releases)（按游戏版本选择名称中带有 **Playtest**、**Demo** 或 **Community** 的最新包）
- **Discord 社区**：[加入 MotionBridge Discord](https://discord.gg/wc8mn4ejsz) —— [公告](https://discord.com/channels/1543519483942015016/1543529702558269470) | [下载与安装求助](https://discord.com/channels/1543519483942015016/1543529706769354752) | [支持与排错](https://discord.com/channels/1543519483942015016/1543529735399809036) | [Bug 反馈](https://discord.com/channels/1543519483942015016/1543529729993482300) | [功能建议](https://discord.com/channels/1543519483942015016/1543529732015136838) | [英文社区](https://discord.com/channels/1543519483942015016/1543529710267539496) | [中文社区](https://discord.com/channels/1543519483942015016/1543529720413429910) | [展示区](https://discord.com/channels/1543519483942015016/1543546254787612752)

每个 Release 页面都会附带对应压缩包的 SHA-256 校验值，下载后可以自行核对文件完整性。

### 致谢与说明

感谢 **@mooomoo** 和 **@zpoogz** 参与 Handy 通过 Intiface 的实机测试并提供详细反馈。

本项目为非官方社区项目，发布包中不包含游戏本体、设备驱动或 Intiface Central，这些软件需要自行安装。
