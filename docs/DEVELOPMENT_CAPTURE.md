# 开发录制与离线回放

MotionBridge「设置 → 开发」中开启「录制实验」。名称留空时优先使用 Mod `trailer.experiment.AnimName`，并原样保存 `AnimID`；旧流回退到 `hanimeAsset`、`hanimeId`，也可手动覆盖名称。开关默认关闭，状态与名称保存在本地配置，重启后保留。

2026-12-01 补充了 Playtest 全目标绑定的诊断元数据：绑定／请求复核时，从当前有效实验对象反射读取 `AnimID` 和 `AnimName`，随每个参与者的 `trailer.experiment` 返回。缺失字段保持缺失，不猜测名字。原来的 `hanimeId=local-experiment` 生命周期标签保留；名称不参与角色门控或骨骼选择。此前已录制的数据无法追溯恢复没有输出的名称，只能用显式备注区分。

每个实验目录包含：

- `manifest.json`：填写的名称、名称来源、流中的动作 ID、参与者稳定身份与槽位、版本、会话、绑定代数、帧数和录制关闭状态。
- `motion.ndjson`：原样保存完整帧，包括原始骨骼位置、旋转、缩放、接触声明、帧边界和采样时间。
- `settings.ini`：通过应用录制时保存的本地设置快照；用于解释当时的手动角色选择和参数。离线补归档没有该文件；离线命令不会自动载入或修改它。

便携版保存于 `MotionBridge/captures/`。会话、参与者、绑定代数或名称变化时另建目录；退出实验或关闭录制时结束当前文件；单个文件到 16 MiB 后分段保存（保留完整帧，大小可能略超过阈值）。旧录制不自动删除。程序异常退出时，已经写完的完整帧仍保留；`closed:false` 表示文件未正常收尾，manifest 的帧数可能未更新，回放应以数据文件为准。

离线回放工具使用生产代码的 FallenDollInput、ContactRouter 和 MotionEngine。它输出逐帧接触原因、角色、部位、距离和六轴原始动作，无需游戏、窗口或设备。它使用默认核心算法参数，`--reference` 可指定录制中的槽位或稳定身份；不会模拟硬件输出平滑、设备状态或 UI 定时器。录制保留的是当时的骨骼映射，验证映射修正时应另存候选数据，保留原件。

在已配置的 Qt 构建环境中：

```powershell
cmake --build out/app-qt-mingw-v2 --target motion_capture_replay -j 6
out/app-qt-mingw-v2/motion_capture_replay.exe captures/<实验目录>/motion.ndjson --reference actor:3 > result.ndjson
```

省略 `--reference` 使用首次接触自动锁定。`rawAxes` 的顺序是 L0、L1、L2、R0、R1、R2。结果是录制数据的算法验证，不等于游戏实时运行或设备验收。

本地安装包同时包含 `cache/runtime/motion_capture_replay.exe`，可直接替换上述命令中的可执行文件路径，无需再次构建。目录中相邻的 Qt 运行库须保留。

已有诊断样本可以补归档，同时填写可识别名称：

```powershell
out/app-qt-mingw-v2/motion_capture_replay.exe old.ndjson --archive-root captures --name "Anya + Ghast + Skorpios（修正前）" > result.ndjson
```

本次保留 Sylph 原始样本、Anya／Ghast／Skorpios 原始样本及 Skorpios 方向修正候选，原始与候选分开命名。候选只变更参考方向声明，不修改采样坐标或距离阈值。
