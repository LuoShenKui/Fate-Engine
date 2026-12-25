# 角色材质基色作者控制

新增原生签名 material profile 可选字段 base_color_rgb，三个有限线性 RGB 数值均在 [0,1]。无字段时完整继承导入 GLB/VRM；仅替换 RGB，原作者 alpha、cutout、纹理、UV、几何、骨骼和动画原样保存。禁止把 alpha 作为颜色编辑副作用。

在原生编辑器 Character authoring → Edit character base color 选材质槽，勾选覆盖并编辑颜色，Apply 写入新内容寻址 revision。关闭覆盖恢复原始导入颜色；旧 profile/资产和 Recipe 不替换。未知槽、畸形数值、GPU preflight 拒绝需保持原工程。

验收：
- 真实 Shino 编辑器保存/重开/清除，验证旧、新 profile、绑定、源资产 SHA、其他材质与 alpha 精确。
- 原始（未染墨线）签名 VRM 的两眼线槽通过材质 profile 设置相同线性 ink RGB，实际 Vulkan 360° 动态画面应与之前直接作者 VRM 的候选一致；不同颜色必须产生可见 RGB 差异且保持相同轨迹/alpha。
- 签名正确但 RGB 为 bool/null/字符串/短向量/对象/越界时拒绝，不改变源工程。
- 真实编辑器和独立包验收，全量回归，艺术评价与物理设备另列。未取得实测证据前本新增功能不得记为完成。
