# Fate 任意生物骨架架构：只读源码审计与最小落地任务
Scope: actual native checkout 21ff061643631e6fbc2ef8a7131601ba232ced0f. No implementation, no build, no visual acceptance.
## 原则
NPR 是视觉表现，人体美术是角色造型，骨骼是变形拓扑；三者不应绑死。同一 NPR 材质/线条/阴影/形变/抽帧/渲染系统支持各式生物，不要求固定数量、人体关节名、双足、左右对称或面部。已有成熟人体角色在独立兼容 profile 继续运行，不改旧签名资产或严谨的双足/衣布验收。

## 实际现状证据
| 范围 | 当前通用能力 | 当前限制 |
|---|---|---|
| native/src/native_skinned_character.h/.cpp | 动态 node_names/node_parents/rest local+world/skins，每 palette 由 node + inverse_bind 准确引用；GLB indexed triangles，generic SkinPosition，primitive-local morph POSITION/NORMAL/TANGENT streams | embedded GLB、65536 total nodes / aggregate joint palette budget，4 weights/vertex；显式拒 JOINTS_1/WEIGHTS_1；导入不等于动画可运行；不无限承诺 |
| native/src/native_character_motion.cpp:128–211 / Ozz runtime skeleton.h | 从实际父节点构建 Ozz 任意 rooted forest，动态 child list、joint→node 索引一致性，循环/缺root拒绝，默认 track 取rest | Ozz kMaxJoints=1024，当前所有 imported GLB nodes 都纳入 Ozz，不只真正 deform joints；v1 only rotation、T/S取rest；不能宣称任意动画通道 |
| native/src/native_glb_motion.cpp / native_motion_json.h | 同rig动作用唯一节点名、父链+rest矩阵匹配，不依赖人体名称，绑定到actual node index | GLB 只支持LINEAR rotation；不是跨rig retarget，不能猜相似节点；v1 rotation [seconds,x,y,z,w] |
| native/src/character_gpu.cpp / native_art_pose_scale.* | dynamic skin, per-skin normal palettes, arbitrary subtree branch scale, display pose独立于physics | art scale仅非重叠branch，最多32 tracks、.75–1.25，必须避开protected physics/contact；不是任意骨长/控制骨 |
| native/src/native_project.cpp:975–1090 / native_skinned_character.cpp:382 | face SDF和CameraMorph可显式绑定任意唯一node name，材质/primitive morph可独立配置 | 某些现有 original-expression/identity profile 强制 Fate_Head 与固定节点/材质；不应加在generic import上 |
| native/src/native_project.h:119 / native_support_skin.h | support solver通过实际node ids绑定，显式contact point、pivot、pose feedback | Project walk_support exactly two legs，三骨 thigh/shin/ankle，角色移动仍人体 capsule/feet 语义；不能称动物走路/飞行/蛇形已经支持 |
| native/src/native_vrm_spring.h / native_character_spring_pose.cpp | actual explicit root indices + collider groups，任意线性链节点位置 | 当前输入仅VRM0、无-custom-center、无分叉、互不重叠、512 link cap，不是任意尾翼/羽毛物理 |
| native/src/native_character_cloth.h | 实际skinned cloth cage、120Hz独立物理与显示曝光 | 现waist guide/garment proxy/下体签名映射与人体样板相关，需新任意appendage binding及collision owner/feature |
| native/src/native_recipe_save.cpp:2061 / native_original_motion_guard.h / native_sewn_identity_review.cpp / native_session.cpp:113,979 | 原版验证保留历史角色正确性 | 原身高严格38-joint；Fate_Foot.L/R、Fate_Head和固定腿/头/颈/衣角色；这是原版profile/测试而非generic skin要求 |
| native/authoring/character/studio/fate_technical_art_studio.py / bind_original_dcc_head.py | 实际独立头模型绑定、geom/UV/表达验证 | Fate_Head rest frame、固定Fate_HeadRig_v01、HeadSkin/眼/发角色；不是任意rig Creator |

## 三层设计，独立版本/拥有者
1. **Deform graph**：只记录真实导出的变形骨、父/子、bind local/inverse-bind、skin palette及mesh ownership。ID是稳定 asset-local opaque string (unique within skeleton revision)，在审核载入时解析为真实 GLB node。GLB geometry/parent transform 是权威，不另存矛盾的父关系；descriptor 验证绑定的 rig digest + source node correspondence。名字用于显示/旧兼容，不当跨资产ID。DCC工作骨、helper、IK target和控制器烘焙到真实输出骨；优化后若仅保留变形骨也要完整祖先/skin/rest映射（当前 Ozz ALL nodes）。无环有界图、独立 root policy、有限矩阵、inversebind一致、重复/缺失 ID、无效权重严格拒绝。预算使用实际运行时限制（当前≤1024 total Ozz nodes，并独立审计GLB importer预算/每顶点4影响），绝不暗中截断/转码。稳定骨 ID 的跨 revision 保留需显式审查映射，不能把新拓扑当旧签名。
2. **Semantic feature/profile**：可选、版本、显式绑定，不推断 humanoid/no head/no feet。例：
   - display profile: 可选 head anchors / iris owner IDs / face material binding / camera-corrective anchor；允许多个组或无组，但多组新功能需独立验证，不冒用单头角色验收。
   - limb groups: {id,kind,root,chain:[IDs],endEffector,side?: label}; 4臂可有四组，翼可以 branch graph，尾/脊椎/蛇可为长链。Group ID 不等于骨id；side仅美术标签，非全局强制L/R。
   - support contacts: {id,limb,authored contact geometry/pivot,phase function/contact state,protected branch,collision role}; N 足/蹄或触手接触，各自独立状态与资源预算，先支持四足平地，不假设每条腿三骨；接触求解次序/重叠和共享躯干需显式约束。
   - secondary dynamics: {id,selected chain/edges,parent frame,collider owner,parameters,time domain}; 先复用已有独立线性链，分叉翼/多段尾的 solver另行扩展；与 animation/IK/cloth ownership不能竞争同一骨。
   - controller capability: humanoid compatibility / quadruped / winged / serpentine / static scene actor; motion pose与physics/world actor分开，逻辑控制器不根据骨命名擅自决定。
   - missing optional feature = 功能不可用/显示清楚，不影响通用渲染；声明却解析错误 = 拒绝该签名profile/资产，不偷偷忽略或降级。旧签名不默认添加新profile；旧 original/VRM adapter unchanged。
3. **Art control & motion adaptation**：Blender 原生可编辑 control rig/constraints/IK/形态键由作者设计，再烘焙为deform rig运动；control bones 不强塞 runtime。Retarget profile是源→目标显式 semantic group mapping、rest basis/orientation/scale、chain length/distribution、缺失/多余肢体策略、contact constraints。人体两条手臂动作不能自动生成为四臂，尾/翼需独立动画层；没有同构或明确mapping时直接不支持。Motion schema 新 T/R/S轨仅以后独立版本、动画导入、Ozz和pose质量门，不把旧rotation-only声明为全通道。NPR 12Hz pose曝光、60Hz+逻辑/相机、120Hz cloth仍独立时钟；physics和art变形不得写同一个owner。

## 技术实施优先级（现有主树不动；下一独立分支/测试）
A. 真实现有通用能力探针，最小而重要。复用 native/tests/make_skinned_triangle.py、make_same_rig_motion_fixture.py、skinned_character_test.cpp、native_glb_motion_test.cpp、native_character_render_test.cpp。原创非人体 technical fixture，一只抽象多附肢rig（root/chassis→four independent arm branches + tail chain + bilateral wing branch；没有任何 Fate_Head、Fate_Foot、J_Bip_ 等人形必需名称；另有quad contact-only fixture供后续）。GLB actual skin与显式各branch influence、indexed simple geometry、generic材质/一小morph；同rig rotation clip独立动画各枝，直接实际 cgltf read/Ozz sample/SkinPosition vs 手算 world*inverseBind oracle; 0/.25/.5/.75/1各采样（循环终点用明确实际相位契约），不相关branch绝对不串扰，父骨motion只影响其后代。至少 native Vulkan mono front/45/side/rear、实际360 camera/pose timing，旧12/60cadence independent。若实际 editor/Project拒绝，定位是原版profile、motion/locomotion、material或import gate，不能换成假结果或跳过签名。Motion v1 no translation/scale通过，generic art branch scale / blendshape separate test。光照/outline/normal unaffected. 明确 technical not art.
B. 添加小版本化 RigDescriptor/SemanticBinding 数据合同（signed manifest/bytes, exact source digest; reference ID->actual node mapping，optional profile) 和只读 asset readiness UI，generic no anatomy default；先只支持 arbitrary hierarchy + optional named branch collections，legacy original adapter unchanged。实际 loader + exact cold package，同名歧义/重叠pose owner/缺节点/错绑定/坏digest/循环树/异常权重/1025+ Ozz节点明确拒绝，不能静默 truncate。原版人体回归，过去38骨/pose/cloth tests unchanged.
C. 真实通用 DCC rig handoff：不走 rigid-head binder。新明确 mesh/skin/rig descriptor和导出校验；Blender骨架rest/hierarchy/skin indices、4 weights、UV0/morph exact；DCC controls仅作者可编辑，输出deform骨且烘焙，确保不存在未导出的driver/constraint依赖。单独审核签名、实际 native Ozz & skin。
D. feature逐项扩展（每项用不同实际fixture+negative）：N支撑点与四足gait/地面接触、腿joint数及共用骨盆约束；tail linear spring from native-owned data并保持protected contact；wing branch及flight controller separate、animation branch owner；蛇形spine曲线/多接触点与独立controller；多臂独立IK/攻击动画层与武器socket，再做明确motion retarget。不能把“支持任意骨树”宣传成“已拥有四足/飞行/蛇形动力学”。
E. 美术：实际艺术输入另行制作，每类生物形态合理=眼/手/翼/尾应承重与关节可变形；原生可编辑艺术mesh与真正造型审查，然后才UV、绑定、姿态、物理/动画、native signing。
