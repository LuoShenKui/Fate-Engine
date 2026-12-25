# 原生街道：移动绕镜时的脸颊修形

这是 NPR 视角驱动变形的整合回归，不是美术验收。用同一条原生街道、Shino 网格、Ozz 姿态和 Jolt 相机；分别走路和触发原生冲刺输入，分别用近景与全身镜头绕转。每个逻辑帧记录开启、关闭、再开启修形的 Vulkan 像素，不运行额外逻辑步，也不切眉眼叠层。此回归不改变原工程或打包内容。

- 左右旧候选均已通过固定机位角度检查，移动绕镜才揭露差异。左侧四组有效。右侧旧候选四组各 96 次比较没有任何像素变化，拒收。
- 诊断读取与计算权重相同的头部局部坐标。在右侧水平角的有效区间内，实际走路近景俯仰约 38–45°，旧候选 5°±29° 的权重全为零；全身镜头最大权重也不到 0.001。不是物理、镜头或 12Hz 采样停了。
- 右侧原网格、目标和水平角约束不变。单独复核俯仰 23°±31°：原生街道走路和冲刺的近景／全身四组均产生差异，恢复读回完全一致。固定角度复验：8 个目标机位有效、48 个中性机位不变，56 个机位眉眼叠层有符号差值一致。
- 原作者工具可用 `--side right --right-live-pitch` 生成该签名候选。默认旧右侧与左侧参数不变，可重放历史数据。正负候选是两个独立项目，尚无同时绑定、第二角色或产品验收。
- 逐帧对照基础版 `7fb0eb7` 的 Linux Release 原生运行时与 Rust 内核编译通过，CTest 129/129（包括 68 个图形测试）。新增头部局部观测版 `aee3853` 单独完成 Linux Release 编译，以上右侧动态和固定机位均用该版本，未把基础版全量结果计给新版本。

复现：

```sh
python3 native/tools/author_shino_cheek_candidate.py "$STREET" "$REVIEW" --side right --right-live-pitch
python3 native/tools/verify_street_camera_morph.py "$RUNTIME" "$REVIEW/corrective" "$ORBIT"
"$RUNTIME" --capture-face-layers "$REVIEW/corrective/corrective-off.project.json" "$OFF"
"$RUNTIME" --capture-face-layers "$REVIEW/corrective/fate.project.json" "$ON"
python3 native/tools/verify_shino_cheek_candidate.py "$OFF" "$ON" --side right
```

下一门槛：在同一角色同一签名材质中组合左右两形，拒绝重复绑定并固定蒙皮顶点预算；在实际街道测试正面中性、切入／切出、同镜头眉眼层、前景墙遮挡，并做连续近景人工审看。
