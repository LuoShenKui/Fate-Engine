# Shino 可玩房间候选验收

## 源码

基线 f24e5b77f0b4eae6790c35f17f56d0672c085bfe 加本轮完整补丁，未提交。staged.json 标识宿主归档，room-inputs.json 含本轮编译前文件散列，input/sources.json 标识工具工作树。未改 ECS、配方契约、碰撞、运行时 Shader 或原有 RoomProbe 断言。未带 --playable 的 H04/H05 保留原入口，本轮未重跑两套完整门槛。复跑见同目录 README.md。

## 编译与依赖

Unity 6000.4.2f1 (7a4c1aeef971)，URP 17.4.0，Apple M4 Metal。新版 RoomControls 和 PrepareRoom 已纳入 Edit Mode 前的暂存。首次导入日志有 GUID 编译诊断，Unity API Updater 后 Edit Mode 18/18，无跳过。prepare、测试播放器构建退出码均为 0。缺失 Lit 时记录警告并保留原材质，主相机缺失时跳过跟随，恢复后可重新绑定。独立 Edit Mode 故障注入通过，见 guards/guard.log。没有验证缺失依赖时的渲染质量。

## 输入回归

测试专用 macOS Player 两次启动均从 recipe.params.fidelity_profile 解析 fate.anime.programmable-cel@0.1.0。经进程内 NSEvent 输入 C、V、W+D、F，沿原 Input Manager 走近拾取，全程只读 ECS。两次起点 x=z=0，拾取时 Cel 第 126 帧 x=z≈1.55735，Standard 第 158 帧 x=z≈1.55751。HasProp 和 IsHeld 从 0 到 1，HeldProp 对应该道具，皮肤网格数为 3。两次退出均为 0。见 input/results.json、cel.log 和 standard.log。C 循环三机位回到跟随，V 切换复位。左 Shift、空格、E、G 及 W/S 梯子方向只核对源码。未测真人键盘、交互式菜单连续播放或无测试器的新版独立构建。

## 视觉观察，尚未验收

input/cel-cel.png、cel-control.png、cel-restored.png 是原场景同机位顺序实拍。相机 (0, 1.56, -0.77)，垂直视场 60°，1280×720。下方 600 行差异 180324 像素，含道具。两次运行中恢复 Cel 的全图 RGB 差异均为 0。Standard 仅作复位对照，眼周出现明显黑块。

Cel 正脸没有遮住双眼的黑带，金色虹膜与高光可辨，嘴鼻明暗偏浅。刘海与头顶接近纯黑，发束层次弱，发梢和刘海边缘有锯齿。近景上方留白多，背景地平线穿过眼睛高度。后续宜优先核查发材质和抗锯齿，以及近景构图。没有验证转头、光照变化、时间稳定性或完整艺术风格。

## Archived artifact fingerprints

- `Fate-Shino-review-evidence.zip`: SHA-256 `b04ee1a60f9d22feda57b09d45dc4a4cb250843b79b1434e728c2304e80d78fb`.
- `Fate-Shino-review-project.zip`: SHA-256 `b4760d83076b8d84ea3c7dfd24eafb4b1d55f98d99dcee58eb0a61aa65003f14`.
- Review verified the staged source hashes, project runtime sources, test XML, raw RGB restoration, and pickup receipts. The report was extended after testing; no tested source changed.
