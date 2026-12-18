# 0b708fb · 原房间 Play Mode 干净复测

精确 Git 提交 `0b708fb898480937d024b331f2985191bf4110cf`。干净检出，不附加补丁。使用 `tools/npr_room/run.py`、Unity 6000.4.2f1（7a4c1aeef971）、URP 17.4.0、Apple M4 Metal，退出码 0。

| 条件 | 源码 | 编译 | 功能 | 视觉 |
| --- | --- | --- | --- | --- |
| H04，原房间既有白盒道具 | pass | pass，18/18 Edit Mode | pass，正常 Play Mode 加载并切换/复位；原模拟命中结果等价 | 仅 A/B 可见差异通过；非角色和成片验收 |

- 版本化配方读取符号 ID `fate.anime.programmable-cel`，实际解析为 `fate.anime.programmable-cel@0.1.0`。正常 `CharacterFoundationDemo.unity`，首轮配方选择与运行时手动选择在两个机位一致。标准 → 赛璐璐分别改变 1032、23451 像素；标准复位两个机位均与最初 PNG 逐字节一致。
- Renderer、Mesh、Collider 实例及相关 ECS 状态保持一致。原目标命中由预置抛出状态开始，两种配置均第 4 帧命中，位置与速度一致。未验证玩家的拾取/抛出输入路径。
- 证据 `Fate-0b708fb-PlayMode.zip`，SHA-256 `63b3a6af99c7fd12f21306e5f5e1995af38259fcda2578541a875b6ba1ba3c45`，含真实日志、XML、锁文件、源提交、运行轨迹、原图和帧摘要。候选失败见 [a511a1e 报告](a511a1e-room.md)。Unity QuickSearch 启动索引异常仍存在，不影响这次功能结果。
- 目前是隔离的现有 Unity 宿主中可选择的配置桥，正式宿主依赖、真实角色、其他风格、最终美术和正式性能预算均未签收。
