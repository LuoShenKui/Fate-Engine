# 原生 NPR-08：Shino 左斜视脸颊专项

这是现有原生街道工程的 V05（镜头修形）子项。右侧沿用旧审阅件。左侧镜像首版在两个近景 Walk 姿态下改变刘海下眉眼层（4、1 像素），Sprint B 在目标机位未起效；不采用。扩大角域并下移到较低脸颊后，眉眼层差异消失，但 Sprint B 正面仍有 55 个变化像素；同样不采用。保留负对照，不调低门槛。

最终候选限定左下脸颊：52 个顶点，最大位移 4.12 毫米；原有 41 个表情/口型及 14,940,712 字节原始缓冲区不变。右侧默认生成的 VRM 哈希不变。左边候选只绑定一个修形，不代表左右同时绑定或可重定向到其他角色。

| 证据 | 测试范围 |
| --- | --- |
| 源码 | 原生仓库工具按左/右生成隔离工程副本；同一左侧网格有绑定、无绑定两个描述文件。 |
| 编译 | 两个 Python 工具通过 py_compile；未改 C++、Rust 或 GPU 代码，复用归档的 Linux Vulkan 二进制，不计新的全量编译或 CTest。 |
| 功能 | 原生入口加载真实 Shino；Walk/Sprint × 两相位 × 近/远 × 七角度共 56 组，目标左斜 -45° 8/8 起效，其他 48/48 线性读回完全相同；新网格不绑定时 168 张线性读回与原始网格逐像素相同，56 组眉眼层的有符号 PNG RGB 差值完全一致。 |
| 视觉 | 机器比较和裁切审阅只用于抓回归。未做直接逐帧动态形变、全俯仰、左右同用、第二角色、实体硬件或美术验收。 |

复现（使用已配置 Vulkan 的原生运行时，输出目录不得预存在）：

```sh
python3 native/tools/author_shino_cheek_candidate.py "$STREET" "$REVIEW" --side left
"$RUNTIME" --capture-face-layers "$REVIEW/corrective/corrective-off.project.json" "$OFF"
"$RUNTIME" --capture-face-layers "$REVIEW/corrective/fate.project.json" "$ON"
python3 native/tools/verify_shino_cheek_candidate.py "$OFF" "$ON" --side left
python3 native/tools/verify_street_face_wall.py "$RUNTIME" "$REVIEW/corrective" "$WALL"
```

下一门槛：用同一渲染帧分别读取修形开/关/恢复，追踪近、远实际绕镜过渡；分别核对裸脸、眉眼透层与物理遮挡。左右同时绑定先完成每材质多绑定契约和预算验证，不靠交替换材质绕过。
