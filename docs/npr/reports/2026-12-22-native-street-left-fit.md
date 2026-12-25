# Shino 左脸修形：近景冲刺实际起效校准
前置功能基线为原 Fate Engine `dd1d1c1`，Linux Release 全量 129/129。新连续录制源码 `d0e5cab`（实际运行时 SHA-256 5ce1ae782161eac4a0dd8c6d05414a78ac40240b0e5819802e4451bb69598b37）已在 Linux Release 编译并过 4 项针对性回归，后续 `0668b84`、`ea434c5` 只变更 Python 作者与对照工具，未发布、未推送。当前跑的是原生链路，不是单独做网页或动画。
## 发现与处置
左右同挂在角色上时，近景冲刺的左侧旧参数虽然在像素层面起效，峰值权重只有 0.0077；右侧同镜头峰值为 0.3286。慢放确实几乎看不出左侧原效果。根因不是节奏或蒙皮损坏：左侧目标水平角下，实际相机相对姿态头部的俯仰分量达 36–51°，旧左侧配置中心为 5°。只将左侧俯仰改成 23° ±40°，强度上限 0.65；左右水平角、网格、眉眼层与右侧轮廓修形保持原样。近景冲刺左峰值为 0.3120，最大差异像素 5→83，右侧仍为 172。新增效果在同一段持姿和换帧都可读回，随后回到零；像素多不等于美术质感。
## 固定机位与场景遮挡
固定 56 组仍为 16 目标有效、40 中性像素不变、56 组眉眼叠层增量一致。同街走路/冲刺各三帧前景墙后 464 个额外眉眼像素归零，移墙恢复，经过后重新可见；墙不改变玩家位置、镜头或12Hz姿态时序。
## 运动与搬迁复验
四组前后同帧的左脸最大改动像素：走路近景 26→95；走路全身 9→17；冲刺近景 5→83；冲刺全身 8→13。同一原生街道每组仍有 96 次相同帧回放，左右独立／逆序／关闭的四组对照通过；右侧与不带形变的基线像素保持精确，168 帧相机、移动和发布姿态记录不变。搬迁包签名依赖 25 项；移走源工程后，近景冲刺绕镜 168 帧、96 次 A/B 像素哈希与源工程保持精确。

## 下一验收
录屏是 60Hz 逻辑帧按 15fps 慢放。现有“近景”仍偏俯拍，左侧效果能测但在整张图里仍很细。下一次用更贴近眼平线的镜头，同时覆盖低角、平视和绕后，逐段看脸型及眉眼进入与退出。还没有第二角色修形、实体设备或手绘观感/产品验收。
## 复验入口
```sh
python3 native/tools/author_shino_cheek_candidate.py "$STREET" "$BASE" --side both
python3 native/tools/author_shino_cheek_candidate.py "$STREET" "$NEW" --side both --left-live-pitch
python3 native/tools/verify_street_cheek_pair.py "$RUNTIME" "$BASE/corrective" "$BASE_ORBITS"
python3 native/tools/verify_street_cheek_pair.py "$RUNTIME" "$NEW/corrective" "$NEW_ORBITS"
python3 native/tools/compare_street_cheek_fit.py "$BASE_ORBITS" "$NEW_ORBITS"
python3 native/tools/verify_street_face_wall.py "$RUNTIME" "$NEW/corrective" "$WALL"
```
