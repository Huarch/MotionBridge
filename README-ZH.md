# Motion Bridge

这是面向多款游戏的独立 Windows 运动桥接程序，将实时游戏动作转换为 OSR2/SR6 等多轴设备输出。Fallen Doll 是首个内置适配器；正常使用时不需要启动 F8Studio。

## 当前能力

- 独立、低延时的 C++20 运动与安全引擎；界面不阻塞实时输出。
- Fallen Doll Playtest、Demo、0.49 共用的 `fd-skeleton.ndjson` 输入。
- L0/L1/L2/R0/R1/R2、双手/双脚参考、增益（围绕所选中心增减输出行程）、中心、死区、曲线、范围、反向与失联回中逻辑；每个轴卡的偏好区间左侧都有独立反向开关。位置、Range、偏好区间和学习行程统一显示为 `0–100%`，Range 可按 0.1% 调整。每个轴都可独立设置偏好区间，将稳定往返的两个端点映射到可调最小值–最大值，只补足短行程并为额外动作保留余量。平移轴自动倍率最高 4×，旋转轴采用更保守的 2× 上限。
- USB 串口、Wi-Fi UDP（默认 `tcode.local:8000`）与 Intiface Desktop；初始状态始终未解锁输出。
- Intiface 会向 Motion Bridge 声明设备支持的输出功能和 Value 范围。程序会把统一的 L0 `0–100%` 自动映射到该范围：TCode 仍为 `0–9999`，Handy 声明 `0–100`，其他设备使用各自声明的范围。L0 Range 完全由用户设置，选择设备不会再自动改写。
- “设备连接”标题区的“自动重连”状态按钮同时适用于 USB、Wi-Fi 和 Intiface，并会持久保存。开启后，检测到连接故障时会按 0.5–5 秒退避重试，并且只恢复用户之前已经启用的输出。USB 会重试丢失的串口；Intiface 会重连服务器或设备；Wi-Fi 会在本机网络、地址解析或 UDP 套接字报错后重建输出。UDP 没有回执，因此软件无法确认远端 Wi-Fi 设备本身是否在线。手动停止输出或切换连接方式会立即取消重连。
- 对支持定时位置的线性设备（主要是 Handy），Motion Bridge 会优先使用 `HwPositionWithDuration`，并且只保留最新 L0 目标。独立的精确定时器会以 `20 Hz` 发送。“目标到达时间”默认使用“自动”，此时每条命令的 `Duration` 跟随真实定时周期（通常为 `50 ms`，定时器延迟时自动调整）。高级用户可以关闭“自动”，按 `5 ms` 步进在 `50–100 ms` 间调整；`50–70 ms` 是较实用的范围，更高数值会以响应延迟换取更柔和的运动。没有定时位置功能的设备仍回退到普通 `Position`；USB/Wi-Fi TCode 和振动输出不受影响。
- 高级设置支持软启动、跨轴智能限制、逐轴速度限制、输出开关、每轴归中位置和可选的全局安全距离。归中位置默认均为 `50%`，并统一用于断流后的 600 ms 归中、主动停止、启动安全位置和已关闭轴。Reference 与 Target 尚未靠近时，初始化姿势不会进入六轴处理或偏好区间学习。智能限制可选择驱动轴，并通过两个自由控制点动态调整当前轴保留的行程或响应速度；轴卡数值使用固定宽度避免位数变化引起布局抖动，与 3D 预览始终显示最终处理信号，不受硬件输出是否解锁影响。
- 外部桌面 SR6/OSR 圆柱预览，VR 游戏运行时同样可在桌面查看。
- 顶栏可独立选择界面缩放（跟随系统、75%、90%、100%、110%、125%），设置在下次启动时生效，方便高 DPI 屏幕使用更紧凑的布局。
- `adapters/motion-frame-v1.schema.json` 是未来游戏的公开输入协议。外部适配器只需向所选 NDJSON 文件逐行写入完整帧，不加载第三方 DLL。

## 使用

1. 保持现有 Fallen Doll UE4SS Mod 已安装并启用骨骼流。
2. 启动 Motion Bridge，确认“Fallen Doll 数据流已连接”。
3. 在输出区选择 USB、Wi-Fi 或 Intiface。使用 Intiface 时，应先在 Intiface Central 中连接设备；Motion Bridge 会把用户设置的 L0 `0–100%` Range 映射到设备声明的 Value 范围。
4. 先观察预览与波形，再手动点击 **ARM OUTPUT**。停止或断流会先保持 250 ms，再在 600 ms 内回中；重新启动始终未解锁。

F8Studio 仍可作为工程编辑和调试工具，与 Motion Bridge 并行，不会被修改。

## 构建便携版

```powershell
.\tools\Install-MotionBridgeToolchain.ps1
.\tools\Build-MotionBridge.ps1 -Portable
```

便携版生成在 `dist/MotionBridge-portable/`，ZIP 为 `dist/MotionBridge-portable.zip`。
分发包只含一个 `MotionBridge.exe`。首次启动会把必要的 Qt 动态运行库释放到
同目录的 `cache/runtime/`，后续启动复用缓存，不需要安装运行环境。
设置始终保存在同目录的 `config/motion-bridge.ini`；移动程序时一并带走 `config`，
升级只替换主程序即可。关闭程序后可删除 `cache`，下次启动会重新生成。
说明和第三方许可保存在运行库缓存内的 `docs`。需要自行替换 Qt 动态库时，
可先运行 `MotionBridge.exe --extract-runtime`，再替换对应缓存目录内的动态库。
该布局精简了根目录文件，并不将 Qt 改为静态链接。真实设备输出需要单独验证。
