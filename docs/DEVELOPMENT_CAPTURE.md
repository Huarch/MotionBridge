# 开发录制与离线回放

MotionBridge「设置 → 开发」中开启「录制实验」。名称留空时优先使用 Mod `trailer.experiment.AnimName`，并原样保存 `AnimID`；旧流回退到 `hanimeAsset`、`hanimeId`，也可手动覆盖名称。开关默认关闭，状态与名称保存在本地配置，重启后保留。

2026-12-01 补充了 Playtest 全目标绑定的诊断元数据：绑定／请求复核时，从当前有效实验对象反射读取 `AnimID` 和 `AnimName`，随每个参与者的 `trailer.experiment` 返回。缺失字段保持缺失，不猜测名字。原来的 `hanimeId=local-experiment` 生命周期标签保留；名称不参与角色门控或骨骼选择。此前已录制的数据无法追溯恢复没有输出的名称，只能用显式备注区分。

每个实验目录包含：

- `manifest.json`：填写的名称、名称来源、流中的动作 ID、参与者稳定身份与槽位、版本、会话、绑定代数和录制关闭状态。`frames` 只计 active 帧，`waitingFrames` 合计保留的 waiting 和 error 帧，均按完整帧而非行数统计。
- `motion.ndjson`：原样保存完整帧，包括原始骨骼位置、旋转、缩放、接触声明、帧边界和采样时间。
- `settings.ini`：通过应用录制时保存的本地设置快照；用于解释当时的手动角色选择和参数。离线补归档没有该文件；离线命令不会自动载入或修改它。

便携版保存于 `MotionBridge/captures/`。只在首个完整 active 帧到达时建目录。录制期间，同一 `sessionId` 的 waiting / error 帧（包括零参与者的 `skeleton_frame_end`）原样保留，不改变已有作用域。恢复 active 时，如果动作、参与者、绑定代数和实验信息没变，就续写原文件；否则另开一段。

连续保留 250 帧 waiting / error 后收尾（50 Hz 下约 5 秒，按帧计数，不是无数据超时）；恢复 active 会清零连续计数。显式 inactive、stopped、空状态、会话切换或关闭录制也会收尾。单文件达到 16 MiB 后分段，保留完整帧，大小可能略超过阈值。旧录制不自动删除。`closed:false` 表示尚未正常收尾，计数可能未更新，以数据文件为准。

## 离线回放

工具复用 FallenDollInput、ContactRouter 和 MotionEngine，无需游戏、窗口或设备。在已配置的 Qt 构建环境中：

```powershell
cmake --build out/audit-fix-build --target motion_capture_replay -j 4
$replay = ".\out\audit-fix-build\motion_capture_replay.exe"
$stream = "tests/fixtures/all-contacts/demo-desktop-oblique.ndjson"
& $replay $stream > result.ndjson
& $replay $stream --mode auto --full-pipeline > auto.ndjson 2> auto-summary.txt
& $replay "captures/<实验目录>/motion.ndjson" --settings "captures/<实验目录>/settings.ini" --mode driven --reference actor:3 --full-pipeline > driven.ndjson
```

- `--mode standard|driven|auto`：选择路由策略，默认 `standard`。`--reference` 接受槽位或稳定身份，默认首次接触自动锁定。
- `--settings <path>`：仅显式指定时才以 `QSettings::IniFormat` 只读加载快照。读取 `contactRouting/config`（应用保存的 QVariantMap）、`contact/*`、`motion/*` 和 `output/*` 中的算法与输出整形参数。优先级是显式 `--mode` / `--reference` > 快照 > 默认值。不搜索相邻配置、不回写旧键、不连接设备。
- `--full-pipeline`：按录制时间逐帧运行 OutputSignalProcessor（软启动、限速、智能限制与回位），再调用 `encode_tcode`。首帧或时钟不递增时使用 `output/rateHz`（默认 50 Hz）计算指令间隔，其余用相邻帧时间差，取整并限制为 1–999 ms。不重采样到实时输出时钟，不模拟 UI 定时器、传输或硬件执行。

### 输出与判读

stdout 每帧一行 JSON，保留 `sequence`、`captureMonotonicUs`、`state`、`reason`、`reference`、`target`、`part`、`distanceMeters` 和 `rawAxes`。`state` 是引擎状态，不是输入包的生命周期状态。新增字段：

- `routeMode` 是实际路由 `STANDARD`、`DRIVEN` 或 `IDLE`。例如 Auto 在持续接触时可以一直是 STANDARD，等待时可以是 IDLE 而 `state` 仍为 holding。
- `contactValid` 表示当前有效的物理接触，`rotationValid` 表示旋转有效。`axialMeters`、`radialMeters` 为轴向和径向距离，`twistDegrees`、`rollDegrees`、`pitchDegrees` 为角度。非活动帧可沿用上一帧的几何值，不代表新测量；Driven 不要求物理接触。
- `deviceAxes` 默认是引擎输出，启用 `--full-pipeline` 后是整形结果并附加 `tcode` 字符串。`rawAxes` 和 `deviceAxes` 均按 L0、L1、L2、R0、R1、R2 排列。

stderr 最后一行汇总 `frames`（回放总帧数）、`active`、`holding`、`returning`、`idle`、`fault`。`routeTransitions` 统计相邻帧实际路由变化（含 IDLE，不计首帧），`rotationInvalid` 只计活动帧中旋转无效的次数。`maxStepL0`、`maxStepR1`、`maxStepR2` 是相邻帧 `deviceAxes` 对应轴的最大绝对差（归一化值，不是速度）。

回放只验证录制数据上的算法表现，不等于游戏实时运行或设备验收。录制保留的是当时的骨骼映射，验证映射修正时应另存候选数据，保留原件。

使用安装包内的 `cache/runtime/motion_capture_replay.exe` 时，先用 `--help` 确认版本支持所需参数，并保留相邻的 Qt 运行库。

已有诊断样本可以补归档，同时填写可识别名称：

```powershell
& $replay old.ndjson --archive-root captures --name "Anya + Ghast + Skorpios（修正前）" > result.ndjson
```

本次保留 Sylph 原始样本、Anya／Ghast／Skorpios 原始样本及 Skorpios 方向修正候选，原始与候选分开命名。候选只变更参考方向声明，不修改采样坐标或距离阈值。
