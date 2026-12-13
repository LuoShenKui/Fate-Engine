# Shino 房间复跑

在仓库根目录运行。准备 Unity 6000.4.2f1、Python 3 和已校验的 CC0 Shino 转换暂存。STAGE 指向含 evidence/character.stage.json 和 project/Assets/FateNprCharacter 的目录。OUT 必须是全新路径。macOS 输入回归使用已安装的 MacStandaloneSupport，需图形会话。

```sh
UNITY=/Applications/Unity/Hub/Editor/6000.4.2f1/Unity.app/Contents/MacOS/Unity
python3 tools/npr_room/run.py "$UNITY" "$OUT" --shino-stage "$STAGE" --playable
python3 -B tools/npr_room/checks/input_mac.py "$UNITY" "$OUT"
python3 -B tools/npr_room/checks/guards.py "$UNITY" "$OUT"
```

依次执行，前一步成功后继续，执行期间保持工程关闭。首步从 HEAD 归档宿主和 adapter，工具脚本取自当前工作树。先运行 Edit Mode，再写配方、导入资源和设置 URP。可玩入口见 PLAY.md。每次复跑使用新 OUT，保留失败证据。

输入脚本在本轮临时工程内构建测试专用播放器，构建结束移除测试源。每种配置独立启动，发送播放器进程内的 macOS NSEvent。C 进入近景，V 两次记录 Cel、Standard、恢复 Cel，C 两次回跟随，按需切换到 Standard。W+D 接近后 F 拾取。检查相机位置、旋转、视场、角色和物件状态、原始像素恢复以及避开顶部提示的像素差。证据在 evidence/input，results.json 仅在两次通过后生成。RGB24 由下向上，PNG 无损翻转行序。画面差异本身不能判定艺术质量。

guards.py 临时移走隔离工程中的 Lit.mat 和 meta，在 Edit Mode 反射调用缺失材质、无主相机和恢复相机路径，退出时还原文件。检查 evidence/guards/guard.log。强制中断时丢弃该临时工程再准备。

交付工程仅取 project 下的 Assets、Packages、ProjectSettings 和 PLAY.md，排除性能测试临时文件。不要分发 evidence 下的 Check.app、调试信息或检查脚本。正式播放器可在未装测试器的准备工程中以 FATE_MAC_APP 指定新 .app 路径，执行 Unity -batchmode -projectPath "$OUT/project" -executeMethod PrepareRoom.BuildMac -quit。

原门槛各用新目录独立运行：
```sh
python3 tools/npr_room/run.py "$UNITY" "$H04"
python3 tools/npr_room/run.py "$UNITY" "$H05" --shino-stage "$STAGE"
```
