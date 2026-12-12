# H04 最小房间闭环 · 候选源实机

源：`a511a1e06b07b2f64e664273ab75b5421df33897` + `Fate-a511-room.patch`。Unity 6000.4.2f1 / URP 17.4.0 / Apple M4 Metal。编译通过，13/13 Edit Mode。真实 Play Mode 进入现有 `CharacterFoundationDemo.unity`；可编程赛璐璐只绑定该房间已有的白盒可拾取物件。不是全房或角色美术验收。

- 初始配置由导入的配方解析为 `fate.anime.programmable-cel@0.1.0`，与运行时切到同一配置的图一致。A/B 在主机位改变 1032 像素、侧机位 23451；复位 A2 与原 A 两机位逐字节一致。原有 Renderer、Mesh、Collider 实例保留。
- 角色和物件的 ECS 状态、物件 Collider 及其边界在切换前后相同。原模拟的道具飞行与目标命中在两种配置下均于注入初始抛出状态后第 4 帧命中，位置和速度相同；未通过玩家输入触发拾取或抛出。
- 重复导入在早期失败，因资源保留了销毁的临时对象；修复后原入口连续导入两次。首次渲染未预热出现历史差异，最终比较统一预热后测量且保留了失败帧。Unity QuickSearch 报索引异常，核心测试实际执行。
- 当前研发分支收敛到 `recipe.params.fidelity_profile` 的版本对象，候选回归脚本使用该语法并读取真实解析来源。此合并后工程须再次 Unity 编译/运行，**不得**将原候选证据登记为新 Git SHA 的通过。H04 仅记录最小功能候选通过，视觉标准及现有角色真实绑定尚未验收。

证据包：`Fate-a511-PlayMode.zip`。复测：从干净 Git 分支执行 `python3 tools/npr_room/run.py /path/to/Unity /new/output`。工程暂存时安装已存在的依赖到隔离副本，不写 Unity 安装或 master。
