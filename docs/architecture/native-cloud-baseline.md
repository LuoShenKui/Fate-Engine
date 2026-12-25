# Native 云端构建记录

基线：研发分支 `ff149483a77b5e975e4367cf25f1e10c79822756`，不使用开发者 Mac、既有本机可执行包或未提交文件。独立 Demo 暂缓。

| 检查 | 证据 | 结论 |
| --- | --- | --- |
| Native 合规入口 | 旧版本在只有 Native 锁和合规政策的工作目录中失败；`caa0932` 修复后，入口回归 4/4；全量合规的结果与旧版完全一致 | 修复仅限 Native 模式；不宣称全量依赖合规通过 |
| 远端基线构建 | [GitHub Actions 49582470435](https://github.com/LuoShenKui/Fate-Engine/actions/runs/49582470435) | Windows、Linux 停于 Recast 的旧 CMake policy；macOS 被取消 |
| Recast/Detour | 同一锁定源码在 Linux / CMake 4.5.1 上默认配置复现失败；应用 `503cd10` 中与正式 CMake 相同的局部 policy 后，配置、Recast 和 Detour 静态库编译均通过 | 已确认局部修复，无全局 policy 放宽、无依赖升级；非整引擎验收 |
| Linux 运行入口 | 云端 `8adeb58`，工作区私有 sysroot、动态 X11、Rust 1.94.1；Release 主程序链接完成，CTest 4/4：GLB 导入、项目加载、World Kernel 联动、跨进程磁盘存档 | Linux 无界面基线通过；非全新机器复现，不覆盖实时视口、视觉、Windows 或 macOS |
| World Kernel 门模块 | Linux 从锁文件编译并运行 `cargo test --locked --manifest-path runtime/door_core/Cargo.toml`，再显式运行被忽略的门模块 soak | 常规 26 项及独立 30 秒 soak 通过；不等于 C++ 宿主通过 |

原生编辑验收标准保持不变：真实视口、选择实体、修改与撤销、保存、重开、运行并保住编辑状态。构建和功能证据分开，不用灰盒或旧 Tauri 项目查看器替代。

## 原生场景编辑命令：`9a785a2`

| 验收层 | 结果 | 证据和边界 |
| --- | --- | --- |
| 源码 | 已提交于云端研发分支 | 编辑与运行复用 `LoadNativeProject` 及 Recipe 步骤，不新增场景格式；现有 v1 只接受门 Brick 的位移编辑 |
| 编译 | Linux Release 通过 | `fate_native_room` 与 `fate_native_editor_test` 均重新链接；未推送远端，未测其他平台 |
| 功能 | CTest 5/5 | 原有 4 项通过；新用例用真实项目装载入口，核验同类实例独立编辑、越界和非有限坐标拒绝、撤销重做分支、Play 数据副本隔离。同类双实例在测试内构造；没有启动 Play 运行时 |
| 交互与视觉 | 未验收 | 尚无界面、保存与重开、实际 Play 或视觉证据。下步接同一 Recipe 的持久化，再接原生视口 |

## 原生场景存储：`177c041`

| 验收层 | 结果 | 证据和边界 |
| --- | --- | --- |
| 源码 | 已提交 | 打开时捕获 Project 与 Recipe 来源；保存仅更新变化的门位移。未改内容保留，无改动不重写；通过同文件系统暂存和替换提交。 |
| 编译 | 云端 Linux Release 通过 | 原生运行入口与两项编辑测试重新链接；Windows 与 macOS 未验证。 |
| 功能 | CTest 6/6 | 用隔离的真实项目副本测试无改动、位移、撤销保存、两编辑会话冲突、外部修改、写入占用；同一加载入口重开，两进程走通数据和无界面 World Kernel。 |
| 交互与视觉 | 未验收 | 无实时视口、UI Inspector 或实际 Play 流程。基线的几何 Shader 仍仅编 Metal，Linux 原生视口不能据此验收。 |

保存保护覆盖合作的编辑会话及保存前已发生的文件变更，不宣称对抗外部进程在检查与替换之间的竞争，不保证断电持久性。

## Linux Vulkan 视口前置：`631d4f3`

| 验收层 | 结果 | 证据和边界 |
| --- | --- | --- |
| 源码 | 已提交 | 复用同一组几何及描边着色器，添加 Linux SPIR-V 生成及可选的 Vulkan 无窗口项目像素测试；原 Metal 编译探针保留 |
| 编译 | Linux CMake 生成和新入口 C++ 语法检查通过，完整编译进行中 | 固定版本 shaderc 的首次编译尚未生成四个着色器，也未重新链接整套运行时；不能沿用前一提交的 CTest 6/6 作为本提交结果 |
| 图形环境 | 软件 Vulkan 独立离屏读回通过 | 同一 bgfx、固定 Mesa Lavapipe，8×8 渲染目标读回 `158671ff` 与预期一致；只证明云端能执行 Vulkan 通道，不证明 Fate 场景或编辑器已经通过 |
| 功能与视觉 | 均待验收 | 后续必须实际读回当前 Fate 项目的像素；桌面窗口、编辑器视口交互、实际 Play 及美术仍分别待验收 |

云端 Xvfb 不能打开 X11 本机套接字；项目无窗口烟测使用 GPU API 自身的离屏目标，不依赖 Xvfb，不允许回落为 Noop。

## 可缩放离屏目标：`09b15df`

- 源码：加入可复用的颜色加深度缓冲；相同大小不重建，拒绝非法尺寸时保留原目标，成功分配后替换。
- 编译与功能：用引擎现有 bgfx 依赖编译独立测试，在 Linux Lavapipe 实际逐像素读回 63×21 和 113×43 两个尺寸的完整目标；非法尺寸与复用检查通过。
- 集成：尚未接入 SceneRenderer，不是 Fate 场景或编辑器真实渲染。Fate 首轮 shaderc 因云端会话断开，Ninja 依赖记录破损；已重新启动构建并保留上述独立测试证据。

## Fate Vulkan 场景验收与视口接续

| 验收项 | 结果 | 已验证证据 |
| --- | --- | --- |
| 编译与基础功能 | 云端 Linux Release 通过，`631d4f3` | 固定版本 shaderc 编译四个嵌入式 SPIR-V；主程序重新链接；原 CTest 6/6。 |
| 场景离屏图形 | Linux 软件 Vulkan 通过，`631d4f3` | 原项目烟测 132 帧，读回地面缺口、两档色阶、描边、门与跟踪玩家；同一轮通过 Jolt 阻挡/穿越、World Kernel、导航、骨骼与离线音频检查。 |
| 渲染接入视口目标 | Linux 隔离候选通过，`fbca60e` | 用 Release 参数重新编译并链接改动的模块，接入新目标后复跑同一 Vulkan 场景 132 帧通过。标准 CMake 构建与新增尺寸 CTest 仍需收口；两尺寸实际读回已由独立测试确认。 |
| 产品验收 | 未完成 | 尚未接入可交互原生编辑器面板。桌面交换链、窗口缩放、硬件性能与艺术验收均独立保留，不因离屏通过而签收。 |

### 08:58 云端重链复测

- `fbca60e` 的自动 CMake 首轮链接产物实跑 7/8：闭门图形烟测 5/5 次失败，尺寸测试通过。失败产物已保留，SHA-256 前缀 `e6ce50a2c3c3`。四个着色器摘要与此前一致。
- 对同一 CMake 目录按生成的链接命令原样重链，没有改源码、移动阈值或跳过步骤。产物与隔离候选一致，SHA-256 前缀 `0ffbbe15ea21`；完整 CTest 8/8，两个图形用例分别连续通过 10 次。
- 二进制符号表的函数大小差异集中在 `RunNativeSession`，但现存对象与独立重编候选一致。尚未解释首轮为何生成不同产物；干净 CMake 可复现构建仍未签收。未验收编辑器窗口、交互或视觉。

## 原生编辑场景的动态视口纹理：`5d82746`

| 验收层 | 结果 | 已验证证据 |
| --- | --- | --- |
| 源码 | 云端候选提交 | SceneRenderer 在单独视图提交同一场景，取用面板拥有的可缩放颜色/深度目标；后续视图可消费借用纹理。不改 Project 或 Recipe 格式；不切换运行时默认路径。 |
| 编译 | 独立 Linux Release 候选通过，干净 CMake 配置通过 | 编译 renderer 与测试并链接现有锁定的 bgfx 和工程库；标准完整构建、Windows 和 macOS 尚无此提交的结果。 |
| 功能 | 真实项目的 Vulkan 纹理读回 10/10 | 测试经 NativeEditSession 打开原 Project；143×91 与 97×137 都有地面、缺口、门。执行编辑命令后门中心移动 8 像素，门外像素不变；撤销及尺寸往返逐像素一致（候选 SHA-256 前缀 `4be99beea100`）。 |
| 交互与视觉 | 未验收 | 测试作为较晚的 GPU 视图读回场景纹理，未从 ImGui 面板显示。SDL3 窗口、面板输入、编辑器内实际 Play、美术和硬件性能仍分别待验收。 |

### 首轮自动产物差异：受控 A/B 定位

对基线 `0c23caf` 使用同一源文件、同一 Release 编译选项、同一生成的最终链接命令，只替换 `native_session.cpp` 编译时读到的 `scene_renderer.h`。使用 `fbca60e^` 的旧头文件，二进制逐字节复现首轮失败 SHA-256 `e6ce50a2c3c317ef47966929792a7ea3fe838e8cc4c73e12d16ab64bb71848c0`，同一闭门检查失败；使用当前头，得到良好 SHA-256 `0ffbbe15ea2151ec921f7dbbbcf88db84f671ceac2ac3eaf4cff7f67933774f5`、132 帧通过。反汇编确认构造代码用旧成员偏移 `0x4054` 而不是新偏移 `0x4058` 初始化读回状态；旧对象与新版 renderer 混合链接。四个 shader、锚点、物理和验收门限都未改。

已确定错误二进制包含过期依赖对象。还没有证明中断期间具体哪一次依赖记录被截断；本轮同目录标准构建仍由 Ninja 自动恢复受损记录。新目录 CMake 生成已通过：隔离构建、禁止会话并行写同一目录、重新验证完整 Release 与原有全部用例，不以受控重链代替。

### Docking 依赖兼容性探针

现有 bgfx 固定提交 `61b4c8ba29208d443000a970c15680b58a38b6e4` 携带 Dear ImGui 1.93.1 WIP docking（MIT，`3rdparty/dear-imgui/LICENSE.txt`）。该版本的头文件会无条件包括其同目录 `imconfig.h`，不能仅用 `IMGUI_USER_CONFIG` 消除其示例扩展。隔离探针只把四个核心源文件及内部头复制进构建目录，保留原包不改；采用项目自己的最小 imconfig，包含固定的 bgfx STB 头（实现保持局部链接）。真实编译并创建字体图集、运行 DockSpace、确认 Scene 窗口已停靠且生成 6 索引的外部图像命令。探针使用代用图像 ID，不等于真实纹理被采样或桌面运行。暂未将新依赖集成到正式目标。

### 标准 CMake 自动重建复核

基线 `0c23caf` 的原自动工作目录单会话运行 `cmake --build`，Ninja 报旧数据恢复并重编依赖、`native_session.cpp`、`scene_renderer.cpp`。自动链接得到与受控正确版本完全相同的 `0ffbbe15ea21`，CTest 8/8，两项 Vulkan 测试各连续通过 10 次。原错误产物保留。此为原目录的标准自动重建，未调用手工链接，但不是全新机器/目录的交叉平台发行验收。
### 停靠面板采样真实场景纹理：`3863b43`

- 源码：未改原 Project 或 Recipe。构建目录复用 bgfx 已固定的 Dear ImGui 核心，加入编辑器 Image 顶点/片元着色器和可选 Vulkan CTest。测试用原 `NativeEditSession` 打开项目，在视图 3 生成真实场景、对停靠 Scene 面板真正生成的 Image 绘制命令在视图 4 采样，不以纹理拷贝代替 GUI 采样。
- 编译：隔离 Release 编译与链接通过，两个编辑器着色器由固定 shaderc 生成 SPIR-V。新增目标的标准 CMake 配置通过，完整 CTest 合并待跑。
- 功能：两种尺寸 143×91 和 97×137，每轮共 26,302 个图像像素与原场景纹理完全一致（差 0），空隙与面板外清色保留，连续 10 轮（候选 SHA-256 前缀 `c4a1b5624375`）。
- 边界：目前验证的是停靠面板中的实际 Image draw 经过 GPU 采样，不包含字体/其他控件的 GPU 绘制，也没有启动 SDL3 编辑器窗口或接入用户输入、保存按钮、实际 Play 与艺术验收。

新目录已用标准 CMake 构建并链接 `fate_native_imgui_core` 静态库。以该准确归档替换候选中的 ImGui 独立对象，重新链接，再连续验证两尺寸 3 轮，图像像素差仍为 0（SHA-256 前缀 `663bd0bf508f`）。这证明了实际 CMake 配置生成的 ImGui 核心可供消费；不等于整程序的 CMake/CTest 新用例已跑完整。

### 动态场景纹理的标准构建

`4e4bf52` 在云端原 CMake 目录标准自动构建通过，CTest 9/9。三项 Vulkan（完整场景、目标尺寸、真实动态视口）各连续通过 10 次。这个完整 CTest 还不包括后来加入的停靠面板采样测试；后者有独立实测，完整组合验证分开登记。

### SDL3 编辑器输入桥：`100f8f6`

输入桥按 SDL 窗口 ID 过滤，把逻辑按键及修饰键、鼠标位置与按键、滚轮、UTF-8 文本和焦点事件移交同一 ImGui context。SDL 文本输入状态跟随 ImGui 的文本请求和真实窗口的焦点；窗口所有权、退出、重设交换链或游戏输入由宿主负责。独立 Release 编译与真实 ImGui 输入队列回归通过：异布局 Ctrl+Z、跨窗口 UTF-8 拒绝、坐标和右键、翻转滚轮、焦点丢失。未运行 SDL 桌面窗口、真实输入法组合文字，也未验证 UI 命令执行或实际 Play。

### 原生编辑器入口与共享绘制后端：`292b923`

- 源码：`fate_native_room --edit-project PROJECT.json` 接真实 SDL3/bgfx 交换链，复用原 Project、Recipe 与 NativeEditSession。加入共享 ImGui 绘制后端（GPU 字体及图像、剪裁、索引偏移、窗口 DPI）和首个可编辑门。Undo、Redo、保存与脏状态关闭保护走原有会话；旧运行入口不变。
- 编译：云端 Linux 隔离 Release 编译并链接整套入口候选通过；新建 CMake 工作目录的完整标准构建单独进行。Windows 仍无已验证的场景 Shader 后端，Metal 此提交未验。
- 功能：同一共享绘制后端在软件 Vulkan 绘制字体和场景图像，两尺寸像素各与源纹理完全一致。真实编辑面板收到合成 SDL 的 Ctrl+Z/Y，原 Recipe 门的位移、编辑状态和重做均一致。旧 `--check-project` 和软件 Vulkan 132 帧烟测仍通过。
- 边界：云端强制 X11 启动入口的结果是 `x11 not available`；这是明确失败，不是桌面验收。鼠标交互、桌面缩放、实际 Play、美术及性能待验。面板只展示首个兼容门的编辑，不等于全部对象可编辑。

### 编辑器保存/重开组合验收

在隔离的原 Project/Recipe 副本上，通过生产编辑面板、SDL→ImGui 输入队列和同一 GPU 后端，依次执行撤销、重做、Ctrl+S。新会话从磁盘读出移动后的值；再次撤销时只影响编辑态，磁盘仍保持已保存的移动值；再次 Ctrl+S 后重开还原原值。随后旧运行入口 `--check-world` 以独立进程加载该项目并验证 Rust World Kernel。三轮均通过，仍不是桌面实机或实际 Play 证明。原始 fixture 和真实项目未写入。

### Play 隔离与返回编辑器：`504d1e4`

- 源码：Play 按钮让原生窗口串行切换到原 Runtime。只有 `CreatePlayProject()` 的内存副本交给 World Kernel、物理和渲染；禁用编辑器 Play 的运行态磁盘存取。返回编辑器时保留同一 NativeEditSession 和停靠布局，保留已应用但未保存的编辑。
- 编译：Linux 全入口隔离 Release 候选链接（SHA-256 前缀 `4d99e9fc3c83`），旧项目检查与 Vulkan 烟测仍通过。完整标准 CMake 和其它平台结果分开登记。
- 功能：实际离屏编辑器 → 原 Runtime 132 帧 → 同一会话的编辑器，连续通过三轮。Play 使用未保存的 4.6 m 门铰位置；原磁盘 Recipe 仍为 4.5 m，编辑选择和撤销栈均保留。既查运行态物理、脚本交互及像素，又查回到编辑器之后的状态，不只比较副本结构。
- 边界：同一进程的三个图形生命周期在软件 Vulkan 离屏验证；实际窗口切换、鼠标、手柄、硬件和美术未签收。现阶段仍只编辑首个受支持门，不等于完整引擎。

### 可验证的云端 Shader 工具复用

默认仍从固定 bgfx 依赖构建 shaderc。可选的 FATE_NATIVE_HOST_SHADERC 指向已知宿主可执行文件，并强制给出 FATE_NATIVE_HOST_SHADERC_SHA256；CMake 拒绝不存在、相对路径、禁用 shader 的配置或错误散列，并在该文件变化后重新配置。Linux 云端已验证错误摘要会失败；用同一固定依赖的 shaderc（SHA-256 前缀 f8bd539aa1f4），从新目录由标准 CMake 生成 6 个 SPIR-V 头，与已有四个场景和两个编辑器着色器逐字节相同。该路径省去重复编 shaderc，不代表发布默认构建已经复现。

### 角色资源输入基线

复用项目既有的 [Pixiv CC0 Sendagaya Shino](https://vroid.pixiv.help/hc/en-us/articles/360013482714-Sendagaya-Shino) 和固定镜像版本。云端文件 SHA-256 1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5，与原角色验收工具一致。源 VRM 内含 3 个网格、3 套共用 148 关节的蒙皮、17 个材质、30 张纹理，未内嵌动画。未将素材本体提交到仓库；未宣称原生导入、蒙皮或角色美术已经验收。

对另一个临时复制的 shaderc 完成配置后，故意仅附加一个字节。标准 `cmake --build` 自动触发重配置，在执行着色器任务前拒绝该改动；切回之前校验过的宿主工具后配置恢复。详见 `editor-host-shaderc-drift.log`，默认从源构建不受影响。

### 原生日漫角色资产导入与 CPU 蒙皮：`4798624`

- 源码：沿用固定 cgltf，读入原嵌入式 GLB/VRM 的节点关系和绑定变换、关节索引与反绑定矩阵、归一化权重、三角面、原材质/底色/透明模式及纹理引用。同一蒙皮 palette 的相同 accessor 共用顶点流，避免按材质重复存储。资产上限与不支持的索引、权重或引用明确拒绝；没有读入外部 buffer。
- 测试：云端隔离 Release 编译/链接通过。程序生成的双关节夹具验证导入、共享流、已知加权坐标和非法关节拒绝；原 CC0 角色实测 3 个，共 22,967 个唯一带权顶点，67 个 primitive、93,633 个索引。只改变一个节点矩阵，10,006 个顶点按实际权重准确位移，其余不变。底色纹理引用存在不代表纹理已经解码或绘制。
- 边界：这是实际 CPU 蒙皮坐标验证，不是角色已进实时画面。GPU 动态更新、法线/UV、纹理解码、角色物体实例、ozz 动画消费、角色美术与性能未验收。公开默认用原生合成夹具，Shino 验收通过显式路径和固定摘要启用；未提交外部二进制素材。

### 固定版本构建与角色表面输入

- 编辑器 `292b923` 从新目录按默认方式编译 shaderc 和完整 Linux Release，CTest 12/12；五项 Vulkan 回归分别连续通过 10 次。整组合构建不含其后的 Play 或角色变更。原脚本尾部在所有测试完成后有一次被同时编辑产生的错误命令；独立只重跑 CTest 与 SHA-256 核对均成功，主程序摘要前缀 `3c5931052402`。
- 原生角色 `4798624` 在独立标准 CMake 子目标通过 3/3：数学、原创 GLB、固定 Shino。最新角色表面候选则另外实测 30 张嵌入 PNG、法线/UV、纹理绑定以及纹理采样器均被保留，67 个图元仍通过单关节精确变形验证。真实 Shino 的 MIME JSON 是带斜杠转义的形式，先按 glTF JSON 解转义后再验证 PNG 签名。当前还未解码或绘制这些纹理。

### 原生房间中的真实角色画面

经原 Project 的可选 character 资产清单校验 SHA-256 后，原引擎的 SceneRenderer 从同一帧绘制 Shino。共享顶点流按关节姿势更新，保留 UV、法线，并解码实际底色纹理；支持不透明和 alpha cutout，透明排序、面眼发专套和正式动画仍未接。本候选在真实房间 320×256 软件 Vulkan 上读回：角色比无角色画面多变 2,469 像素；改一个关节产生 538 像素差，恢复绑定姿态逐像素一致。现有门作为遮挡物覆盖 1,695 角色像素，另有 774 像素仍可见。隔离 Release 候选 SHA-256 前缀 5eba87cc2891。此为功能像素证明，非硬件性能或艺术签收。

编辑器加 Play 的 d954b25 已经在新目录经标准 CMake 完整链接（复用明确的固定摘要 host shaderc），14/14 通过，七项 Vulkan 各连续通过 10 次。角色新增代码尚需另行标准组合构建，不能沿用此前数字。

### 原角色 Ozz 时间轴回路

保留 glTF 节点/父关系与绑定姿态，将同一角色骨架按稳定节点映射交给现有 Ozz 采样、混合与 LocalToModel，再把矩阵用于原 Native 角色绘制。Project 角色可选带摘要的 motion v1 文件，明确节点名和四元数关键帧；运行循环消费已验证的 clip，原无 motion 的项目不受影响。

隔离 Release 的真实 Shino 软件 Vulkan 实测只用项目原创的单臂测试姿态，不是可交付的步行动画：0.5 秒改变 322 像素，1 秒回到循环起点逐像素一致；原场景门同时保留遮挡。候选测试 SHA-256 前缀 954da90ff324。测到 Ozz→动态蒙皮→同一 Fate GPU 的组合；完整标准编译、玩家运动驱动、真实步态、透明排序及艺术仍分开验收。

### 玩家绑定、三态混合与合法走路片段

- `4c3a72c` 在同一 Project 明确指定角色是 scene 或 player；玩家角色由原 Jolt 实际位移、着地和起跳驱动，Ozz 连续混合 Idle、Moving、Airborne。旧代理仍保留在独立的旧 GPU 测试视图；在正常角色视图由实际角色显示。此提交标准 19/19，9 项图形各连续 10 次。
- `03e52de` 加 [Mesh2Motion CC0 Walk](https://app.mesh2motion.org/assets/human/animations/walk.glb) 的原作者来源与固定 SHA-256，重新定向到原 Shino 的 22 个关节（1.625 s）；保留原 Jolt 对世界位移的权威。真实房间、门与 132 帧 Play 一并测试，单独保存/重开、带纹理原生角色仍保留。完整 CMake 的首轮 CTest 21/21（含原片重定向的 GPU 像素和实际玩家运动）。第三方 GLB 和生成资产没有进入仓库；README 记录重导步骤。
- `9f665e0` 按 [VRM 规格的朝向约定](https://vrm.dev/en/vrm/vrm_features/) 修正 VRM 0.x 的前向为 −Z；静态 Project 摆放不重写。运动素材在原生加载链中已跑通，但脚底接触、根速度与步幅匹配、正式 Idle/Jump、透明材质、实时桌面及美术仍待验收，不能把检测用 Idle/Jump 算成完整角色动画。

### 原生角色透明合成

在同一 SceneRenderer 中先提交房间/门和角色 opaque/cutout，再提交按当前姿势中心深度排序的角色 blend 图元；不写深度，保留房间遮挡，并使用独立 alpha 混合因子以免让视口整体变透明。透明实现为整图元排序，尚不处理互相穿插三角形、顺序无关透明或所有材质艺术参数。

原 Shino 的 VRM 0.x 前侧定相机 A/B 中，开启/关闭真实半透明层产生 34 像素差；背侧控制无差。仍保留原房间门遮 1,695 像素、露 776 像素，Ozz 试片差 322，循环返回逐像素一致。隔离 Release 候选 SHA-256 前缀 64bdda8b106，非人工艺术验收。另，修正 VRM 前向的 ad2b0e6 标准 CMake 首轮结果 21/21，含合法走路源和旧回归。

### P0 原生眼睛：原角色材质与高光

原 Project 支持带摘要的材质语义文件，要求精确覆盖导入的 slot，拒绝重复、缺项和对非 Eye 半透明贴图使用高光。测试复用原 Shino 固定 17 项的显式表及原 EyeHighlight 纹理，原生 shader 使用共享 FateCharacterDetail 函数；没有把所有眼睛或皮肤泛化为亮点。

Vulkan 隔离 Release 实跑同一原角色正面、同一镜头，唯一开关为眼睛高光。17 像素发生变化、最大 RGB 差 173，变化完全位于真实半透明形状（没有向关闭半透明时不受影响的像素泄漏）；实际 Pose 变化、门遮挡与回环保持。候选测试二进制 SHA-256 前缀 d6df61f8bdf1。初始远镜头只有 3 像素，改用眼睛验收近景并提高验收阈值后得到证据。不是用户美术签收；面部阴影遮罩和头发独立验收。

e9af61a 的前一透明版本标准完整构建首轮 21/21，保持以前的 Jolt、播放、保存与走路回归。

### P0 原生头发：原图遮罩与相对光视门控

使用原 Shino 两个正面头发材质在 VRM/MToon _EmissionMap 中实际引用的灰度 F00_000_Hair_00_spe，在原生带状高光中作为线性权重，不声称这是切线流向图。材质表通过资产内图名唯一绑定，校验中心、宽度、柔度与强度；FateCharacterDetail 的受光面/可见门限制背面或不受光的高光。原眼睛与头发有独立开关。

同一项目/光照/机位的隔离 Release 软件 Vulkan 证明：近景眼睛 17 像素，头发正面 7 像素；对头发单独的斜向光机位，关闭与开启相差 137 像素。两种效果在同一正面机位零重叠，头发不改变 alpha。门遮挡、Ozz 时间轴回环和纹理透明层仍保留。测试产物 SHA-256 前缀 6460140c88f0。不是切线各向异性、动态抗闪烁或美术验收；Face SDF 尚需独立接入。

前一眼睛版本 a549fa5 标准组合 21/21，11 个图形用例各连过十次。头发版本单独开始标准组合构建。

### P0 面部方向阴影

原生角色材质配置可为明确 Skin/Face slot 绑定外部线性 PNG 阈值/保护场及其 SHA-256，指定唯一头节点和软度、镜像缝和亮暗坐标。共享 FateFaceSdf.hlsl 接收相对绑定姿势的真实头轴、模型偏航和独立三方向光向量；播放中的头姿势也参与。原 Shino 没有真实面部 SDF，因此测试使用仓库原创 64×64 诊断 PNG，只经测试项目注入，不将脸部底图改称 SDF 或宣称视觉通过。

隔离 Release 软件 Vulkan 在同一 Shino 正面和两个光侧 A/B：左光 1,019 像素、右光 857 像素，开关自身变化区域的差集为 1,730 像素，alpha 未变。眼 17、头发斜向 137、眼发零串扰，以及角色/门遮挡和 Ozz 循环回归均维持。候选产物 SHA-256 前缀 b83abee6c11f。前一完整头发版本 5c928ff 标准 CMake 21/21，11 个 Vulkan 图形各连续通过十次；面部版本单独重建。

### 三套原生 Fidelity 初始配置

沿用 Project 引用、可编程 Ramp 和已存在的头发/眼睛/脸部功能，加入 Classic Cel、Bishoujo、Volumetric Anime 三个独立带摘要的档位和每档光向。Classic Cel 两阶、硬边、描边；Bishoujo 使用独立皮肤/眼睛色阶与细节开关；Volumetric 使用六阶渐变参数和另一主光取向，不声称是体积光实现。编辑器下拉作用于当前会话及其 Play，保留 Project 默认配置；运行时可通过 F6 轮换。旧单 Ramp 项目仍可加载，切换不改 Recipe、物理状态或资产所有权。

真实 Shino 同一房间同机位的隔离 Release 证明：A/B 32,634 像素、B/C 38,874、C/A 38,866，回 A 与原画面逐像素一致；角色资产、出生位置、门编辑状态与磁盘默认档保留。这是配置和组合回归，不是三种画风的用户美术验收。前一面部版本 0e7d07d 标准完整 CMake 21/21，11 个 Vulkan 图形各过十次。档位版本开始独立标准构建。

### 原项目可迁移验证包

新增只读闭包收集/暂存工具，不复制整仓。保留 Project、Recipe、锁定 Brick manifest、场景与角色资产、运动、材质和 Fidelity 引用的相对结构；验证约束摘要，拒绝越根、符号链接、未解析传递依赖和明确禁止再分发的资产。输出独立可核验的逐文件 SHA-256，并可从包内启动原 Runtime 和相邻的 Rust World Kernel。包不会覆盖已有目录；工具用于内部验证，不替代许可证汇编、公开发布或跨平台安装器。

现有三档 Shader/原角色真实项目只带入 20 个条目（含 runtime 和 kernel）。新目录内原进程读取原 Recipe，门的锁定/解锁/互动/快照通过，另在隔离 Linux 环境的已安装 Vulkan 驱动上从包内跑完真实 132 帧。不是无驱动可部署、macOS/Windows 软件包或艺术签收。闭包工具的 5 项本地回归通过；新增标准组合测试独立于纯角色验收。

### 同一原生房间内的门实例隔离

e39973c 用同一 Recipe 顺序跨编辑器、渲染、Jolt 与 Rust World Kernel 分配门实例。新测试在隔离副本编辑第二扇门：第一扇 80 像素未变，第二扇移位改变 160 像素，撤销逐像素复原，再保存并重开位置一致。运行时打开门 0 不改变第二扇门的 collider；单独触发门 1 不改变门 0 的 Kernel 状态，碰撞和快照恢复独立。原第一扇门固定探针不调整阈值。标准完整首轮 25/25，包含三档预览和原项目重定位验证；无桌面手操和完整世界签收。

### 编辑器追加门实例

原生编辑器可在选中门时复制为末尾步骤；当前只允许追加及撤销该追加，不允许任意删除或者重排以破坏旧运行态索引。保留 v1 原 Recipe 的未知编辑元数据和经验证参数，拒绝盲目复制已有显式实体 ID，保持写入冲突和原子替换约束。Play 副本可见未保存的追加；取消、撤销、再做与保存后重新打开都走同一个编辑会话。

Linux 的隔离编译候选在原 Project 副本实跑：复制第二门、保存/独立重开、撤销追加后再保存、重做后再次保存；并由独立运行程序重新载入两个 Brick，原 Rust World Kernel 回归通过。新按钮未做桌面真实鼠标验收，完整标准构建单独记录。前一多门版本 e39973c 首轮标准 CTest 25/25，证明原房间两独立碰撞体/快照与 80 主门像素不变；恢复旧运行态快照的 Project/布局身份仍需独立加固。

### 世界快照布局身份

Rust 的状态协议和按门索引的顺序不变；C++ 磁盘容器增加版本、布局 SHA-256 与原 snapshot，摘要只包含实际作用于门世界的 Recipe/场景、出生点、有序门 ID/版本/位置/初始锁定，排除绝对路径和纯画风设置。打开时没有版本、布局不同或不可信的旧裸 JSON 不会交给 Restore；不自动迁移。编辑器 Play 保持内存隔离，不写运行态持久化。

Linux 隔离 Release 测试实际连接 Rust 子进程，每轮都验证正常布局在新进程读回、同名/同门数但铰位置变化的布局拒收且原状态不变，连过三轮。整程序标准回归另跑。另修正原生房间 F6 可实际切换已配置画风（先前档位下拉与功能回归存在，但运行时热键条件未接好）。

### Door audio through the existing Brick event contract

The native room implements `audio.open_close`'s declared `builtin:door.sfx.default` fallback without editing the Brick manifest or Recipe. A successful Rust `OnUsed` first updates the actual door proxy and collider, then starts its finite spatial cue at that door. Denial, lock-only changes, initial state sync, and snapshot restore do not play the cue. Original damped open/close fallback synthesis has no external asset or deployment dependencies; it is not the final artist-authored sound.

The original room's software Vulkan smoke runs the no-device miniaudio mixer at the real accepted transition and requires finite nonzero PCM and a finite tail for open and close; it also checks a denied out-of-range attempt and restored state remain silent. The existing 132-frame pixel and Jolt traversal assertions stay in the same run. This does not verify an audible hardware device, headphone directionality, more than two simultaneous cue voices, game-wide audio zones, or replaceable/cooked audio assets.

### Native player checkpoint and door save contract

A playable room writes `fate.native.world-save.v2` via its existing F5/F9 snapshot path: the same layout digest and Rust door payload as v1, now with the capsule feet (metres), linear velocity (metres per second) and actor facing (radians). Player fields are decoded and validated before applying any door state. A playable room makes no implicit v1 upgrade; door-only files lack player state and are still supported by the door-only API.

After validating layout and fields, restore synchronizes the original door colliders and render proxies, applies the checkpoint to the live Jolt capsule, and refreshes contacts against the current room. Pending input is discarded. The normal movement controller resumes ownership of horizontal velocity on the next update. Camera orientation, animation phase, input queues, arbitrary physics bodies, and other world entities are not persisted by this contract. This remains a native checkpoint, not a complete save format for the whole engine.

### Native viewport X/Z translation handles

The selected door now has X/Z handles projected through the same matrices and target size as the original scene. Pressing owns the viewport input without moving its ImGui window. Movement previews only the renderer position; one release applies one existing Recipe edit command and one Undo step. Escape, loss of focus, leaving the image, or resizing the panel cancels the preview. Ordinary clicks still use the rigid scene picking path; the Inspector and original list remain available. This is planar translation for authored door proxies, not a generic rotate/scale gizmo or arbitrary entity creation.

The Linux offscreen editor test locates the actual drawn X handle, routes synthetic SDL mouse and keyboard events, checks no Recipe mutation during a preview or after Escape, commits the movement, and verifies immediate Undo/Redo. The staged save case verifies both the committed position on disk and the restored original after Undo/Save; the original runtime opens the staged Recipe. This does not establish live desktop capture, native input latency, artistic approval, or Y/rotation/scale editing.

The same GUI test also appends and selects a second original door, uses its drawn Z handle, verifies leaving the viewport cancels, then drags and undoes it without changing door zero. A separate staged-save run reopens the two saved positions after the Z move and reopens the original one-door Recipe after undoing the move and append.

### Verified Scene Asset reimport

The native loader now retains one immutable GLB byte buffer for its SHA-256 check and cgltf decode, rather than reopening the file between the two. World layout identity also includes that exact runtime asset revision. The same semantic asset ID does not make two different room revisions save-compatible; old, revision-unbound development saves are not implicitly migrated.

The original room's asset-revision gate changes a far tile's translation in a temporary copy of its GLB. The old manifest rejects the revision; updating only its declared runtime digest allows the same asset ID to be imported by fresh native/Jolt/Rust processes. This produces a different save identity, repeated processes agree exactly, and restore checks reject a different revision without changing the world. This is the existing static Scene Asset lane, not a general importer or a live GPU cache for every asset type.

The native editor now offers `Reload from disk` (F8) for an attached clean Recipe. It verifies a replacement project and prepares replacement graphics resources before replacing the live edit/viewport. A rejected digest or an unsaved local edit keeps the original session; a successful replacement clears stale selection/undo indices and keeps a matching preview profile ID if still defined. The staged SDL test exercises damaged GLB input, a second editor's valid on-disk Recipe update while the first editor is dirty, and successful clean reload of that on-disk revision without rebuilding the engine. It still requires truthful explicit manifest updates by authoring tools; this is not arbitrary automatic asset signing or a full Cook/cache service.

For local authoring, `native/import_scene_revision.py` previews a version update to an existing static SceneAsset. It validates both the installed revision and an immutable copy of the proposed GLB through the original native inspection path. The author applies the revision by supplying the two preview digests; identity, provenance and license are retained. Output uses a content-addressed GLB and atomic manifest replacement; the previous GLB remains untouched. A cooperative import lock serializes this tool for each manifest, but it is not a transaction across unrelated editing tools or an external signing service. In the original room fixture, the installed revision passes native loading and produces a stable new save identity across processes; digest drift, incompatible/invalid input, immutable-payload conflicts, and rights without derivatives or redistribution are rejected. A clean editor can use the existing F8 disk-reload gate.

The reimport regression now stages the installed revision with the same native closure packer. The resulting package omits the old room GLB and loose authoring input; it includes the content-addressed new GLB and exact hash only. A fresh binary/kernel in the relocated directory recovers the identical scene save identity. The additional software Vulkan suite also drives the real 132-frame runtime on the relocated revision, including original floor, door, Jolt and audio checks.

The pinned Shino import verifies and consumes the same bounded bytes for GLB, motion, character material assignment and the face field image. The disposable fixture alters each independently and expects the corresponding digest error, then loads the restored original again; the 132-frame software Vulkan candidate also runs on that original actor room. This does not add a character signing tool or artistic acceptance.

### Opt-in scene actor navigation

In an existing Native Project, `character.route_goal_meters` assigns a destination to its scene-bound character; it is not accepted with the player binding. The verified original room GLB is baked with Recast/Detour. The fixed-step Jolt world advances a separate capsule toward Detour waypoints; the scene renderer and optional Ozz locomotion use the measured capsule feet and speed. The existing player, door logic, project default and save payload are unchanged. This is a single authored destination. It does not implement autonomous goals, crowd avoidance, dynamic route replanning, dialogue, or persistence of NPC movement. Unreachable or unsupported routes are rejected explicitly; the kinematic follower does not teleport across obstacles.

The isolated cloud build runs actual Shino in the original room for 600 software Vulkan frames. It detours 8.026 m, ends 0.047 m from the requested destination, moves no more than 0.0301 m per fixed step, and transitions from Walk back to Idle. The central pit goal is rejected before movement. A separate CPU gate stops the same follower at x=4.05 m against a real Jolt door body, updates that same obstacle out of its path, and observes continuous movement to x=7.44 m. These are system integration results, not hardware, foot-lock, artist, or product sign-off.

The native editor uses the runtime's same bounded route query and acceptance tolerance. It previews that static route in the real scene viewport and refreshes the preview after a successful project reload. A route into the original room gap displays an unreachable state and disables Play while leaving the scene editable; valid routes do not alter authoring state. The offscreen editor integration detected 92 actual route-overlay vertices for the original detour and none for the unreachable target. This preview represents the static planned path; live Jolt doors can still stop a character and are not predicted by the preview.

### Posed character silhouette

The original Native Scene Renderer now submits an actual skinned-character outline rather than only proxy-box silhouettes. It uses the posed position/normal stream and the shared pixel-space Fate outline math. A visible actor-coverage stencil keeps ink outside the silhouette, including alpha coverage from cloth/hair overlays, and existing scene depth keeps it behind foreground geometry. Masked primitives sample their original alpha cutoff. Blended cards provide coverage but do not generate their own hull. A viewport without an available stencil attachment skips the actor pass rather than painting into the actor; the desktop Metal/Vulkan swap-chain paths still require hardware acceptance.

The first hull-only attempt changed interior pixels in motion; it was not accepted. In the corrected isolated Shino test, the fixed pose changed 725 outline pixels, all outside the uninked silhouette, and the original door hid 450 pixels. Eight sampled frames combining actual rig movement and camera motion had a minimum of 504 added line pixels with no interior changes, plus an exact fixed-frame repeat and toggle restoration. These are software Vulkan regressions, not a claim of full temporal stability, alpha-card silhouette art approval, or a final per-material line style.

Native fidelity presets can author optional `actor_outline` shadow/lit widths (0–6 target pixels) and linear RGB ink. Omission keeps the existing 1.8/1.2 px and ink defaults. Classic Cel now uses a wider, darker character silhouette; Bishoujo a finer, warmer silhouette; Volumetric Anime retains the existing outline-off flag. Door outlines and face, hair and eye shading are unchanged. In the original room, holding light, material effects and camera fixed, the authored widths added 1,517 versus 866 pixels; applying only the other ink colored the same 866 pixels without changing coverage. A→B→C→A restored the exact framebuffer, project and editor selection; this is a style-system test, not an art approval.

Existing character material profiles may specify `outline_width_scale` between 0 and 2 per imported slot (default 1). A zero suppresses that slot's hull, not its coverage mask or base shading. The effective width remains limited to six pixels. In a verified Shino material profile with the Face slot alone enabled, 39 pixels were drawn versus 1,470 with all default slots, and all zero weights reproduced the no-line image exactly. A signed profile with a negative scale was rejected before rendering.

The existing native editor exposes a collapsible Character Outline Preview (`F7`). Sliders change lit and shadow widths and ink for the current session; `Alt+[` / `Alt+]` adjusts both widths while that panel is open. The current preview is copied to Play but does not mutate the authored preset or Recipe. Switching presets or reloading a clean Project clears the override; the authored outline-off profile remains off. Synthetic SDL presses in the real staged editor verified the scoped controls, Play data and reload reset. The separate native framebuffer gate verified that the same temporary Play settings reproduce the expected narrower, recolored line without changing the signed preset.

### Scoped Face shadow floor

A signed character material may opt into `face_field.shadow_fill_luma` (0–0.85, default 0). It sets a minimum luminance for the existing Face ramp multiplier instead of turning up exposure for the scene or recoloring the source texture. The existing projected left/right face threshold still selects the directional ramp and remains visibly distinct. The optional floor does not change non-Face materials, effectively lit face pixels, base alpha, or legacy projects. The high test value is diagnostic, not a production preset.

In the same original room and Shino close-up, two grazing lights and a rear light raised 1,885 / 1,752 / 2,081 Face pixels respectively, with zero changed pixels outside the independently marked visible Face slot. There were still 600 different Face pixels between left and right lighting. The already-lit frontal view stayed identical, and switching back reproduced the unmodified frame exactly. The importer refused a signed negative value before GPU submission. These are software Vulkan authoring gates, not hardware or artist approval.

### Native look-review frames

`fate_native_room --capture-looks PROJECT.json NEW_DIRECTORY` runs the original scene renderer headlessly on Vulkan. It renders each signed Fidelity profile in the same authenticated room/actor with the same portrait and room cameras. For a declared standalone motion it samples Ozz at half the clip duration; otherwise it uses the bind pose. It writes PNGs then a receipt with PNG hashes, the verified scene/character/material/motion and preset/ramp bytes, Recipe hash, camera positions and pose time. Existing directories are refused and a directory without the receipt is not a complete capture. This does not launch a separate engine or alter authored assets.

The staged original Shino room produced three distinct looks at two views, six individually hashed 640×480 PNG files. Three independent native invocations returned identical PNG hashes, and the receipt matched the actual staged input bytes. The portrait diagnostic shows that the bangs and near-black hair still need art-facing work; these captures are review evidence, not user artistic approval or real desktop GPU acceptance.

Look-review PNG files now encode the linear scene target into display sRGB exactly once and are explicitly tagged; both raw RGBA and encoded PNG hashes are retained in the receipt. This is presentation color management, not a change to the paint, shadows, face or hair shader. The same transfer is applied to the editor's tagged live scene image only; ImGui fonts, controls and untagged textures retain their existing colors. With software Vulkan, all 13,013 (wide) and 13,289 (tall) docked scene pixels matched the expected transfer; the raw/untagged comparison remained byte-exact. Unverified native desktop swap chains and the remaining fringe/alpha issues stay separate from this editor and review-file proof.

The native runtime requests an sRGB backbuffer for direct linear scene draws; the editor window stays untagged because its scene composite has already applied the transfer. Initialization and resize use the same presentation flags and backend depth/stencil choice (D32FS8 on Metal, D24S8 on the other configured backends). The policy is checked in the Linux build; a real desktop swap-chain capture is still needed to certify either host.

### Masked hair at small screen sizes

A signed `hair_cutout_mips` override is available only on textured, valid-cutoff, alpha-masked Hair slots. The Vulkan renderer leaves mip zero untouched, generates coarser sRGB textures with linear-light filtering, and approximates the original alpha-test coverage per level. Blended hair is deliberately excluded: its layer ordering and falloff are a different problem. All existing materials remain unchanged unless they opt in. No new material exposure or skin/eye settings are introduced.

In the real Shino room, two authored bangs slots using this override changed 1,817 tested pixels across eight slight camera shifts, with zero changes outside the independently identified targeted hair. RGB variation across the sampled frames decreased from 19,082 to 15,748 (17.5% for this path), exact reruns matched, and a signed attempt to enable cutout mips for blended HairBack failed validation. This measures one software Vulkan camera path, not full temporal stability or artistic approval.

Motion review uses `native/fate_native_room --capture-look-motion PROJECT NEW_DIRECTORY` (use the built runtime path). It requires a signed standalone Ozz motion and renders three distinct times over its loop for both original cameras and each authored Fidelity preset. The receipt specifies the exact sampled time on every PNG as well as source digests; the ordinary one-pose capture still works with legacy bind-only projects. The original Shino/CC0 Walk fixture reproduced all 18 PNG/raw hashes in separate processes and reported differences in all 18 corresponding views when only the two authored Hair cutout mip overrides were removed. This is repeatable comparison evidence, not automatic visual sign-off.

The verified Fidelity preset accepts an optional `viewport_samples` field of 1 (the unchanged default) or 4. Four samples requests matching color/depth/stencil coverage and resolve on the actual original scene viewport; unsupported 4x configurations fail that viewport instead of silently reporting four samples. Existing profile presets still default to 1x. The isolated software Vulkan fixture found 256 intermediate edge pixels, all next to the original room's boundaries, and switching back restored the exact 1x image. This proves geometric viewport coverage, not alpha-to-coverage for clipped hair or verified desktop-window multisampling.

The signed 1x/4x walking-actor gate runs four Ozz poses in the original room, two at portrait range and two at room range. With lower-resolution raw offscreen captures it observed 1,056 / 577 intermediate actor-edge pixels respectively, 3,404 actor pixels and 1,356 ink pixels hidden by the solid core of the actual door, no leakage there, and 1,733 still-exposed pixels. At each pose, a second 4x render matched byte for byte and reapplying 1x restored the original bytes. A correctly re-signed 2x preset is rejected. Review receipt entries include the sample count so a capture can be audited against its signed authoring request. This setting controls the editor/review viewport, not the standalone window's swap chain, and is not a fix for hard masked-hair alpha transitions.

Running the regular motion-capture command with a re-signed 4x Classic Cel preset changed all six corresponding PNG/raw pairs, whereas the unmodified two looks (12 frames) stayed exactly the same on the same input motion and camera placements. An independent repeat of the 4x set and a separate restore of the complete 1x set were byte-exact.

### Verified character revision authoring

`native/import_character_revision.py` updates an existing self-contained, explicitly licensed and versioned CharacterAsset on the same Native Project. Preview takes `--root`, `--project`, `--runtime`, `--source` and `--version`. The project closure, existing manifest and immutable proposed VRM/GLB each get an explicit digest. The original native loader opens both revisions from one independently copied, verified closure, including the original signed animation, material-slot mapping and face input. Only an explicit second invocation with all three returned digests publishes a content-addressed GLB and atomically replaces the manifest; it retains the original asset ID, provenance, license and old payload. A cooperating same-manifest import is serialized. This is not an automatic rig retargeter, a multi-file transaction across independent editors or a license authority.

The staged original Shino acceptance changes Skin and Hair RGB only in the VRM, rejects a slot-incompatible replacement and a project/source drift after preview, and retains the prior payload byte for byte. The original dependency packer includes only the new referenced character, not the prior VRM or the loose input. The relocated native command rendered six changed frames on the actual new mesh/material bytes while the scene, Recipe, signed material profile and sampled animation evidence stayed unchanged. That is Linux software-render and normal entry point evidence, not art or desktop hardware sign-off.

The same authoring fixture then runs the real SDL/ImGui F8 path with the old manifest attached. A malformed manifest retains the current character; a valid replacement does not overwrite an unsaved door edit. Undoing the local edit permits the validated replacement, and Play copies the new actor identity without changing the Recipe. Restoring the old manifest with the same reload UI returns 49 changed viewport pixels to their exact starting values on the offscreen editor composite. The fixture restores its original manifest at exit.

### Native editor observation camera

F10 or the existing Fate Scene panel's Orbit view button toggles from the unchanged orthographic authoring view to a perspective camera over the selected door, character, or room origin. Right drag rotates only inside the viewport; the wheel zooms there. Closing the viewport, losing focus, resizing, moving the cursor out, pressing Escape, and releasing the button end the current drag. The camera is editor-session state. F8 keeps the selected view while cancelling any grab; returning to orthographic restores the original projection without putting the camera into the Recipe, Undo history, or Play configuration. Left-click uses the same frame's scene matrices for picking.

In software Vulkan using SDL events on the actual docked ImGui view, switching changed 53,282 raw scene pixels, rotating changed 34,639, and restoring the matched orthographic view was byte-exact. Wheel zoom, off-panel and focus cancellation, resized visible-door picking and unchanged Recipe were independently checked. This is not live hardware input or window acceptance.

The same isolated editor build reran the staged X/Z movement, cancellation, undo/save/reopen, F7 outline, and native route diagnostics. The staged orbit rerun changed 34,630 pixels for right-drag instead of 34,639 in the first capture; both exceeded the input/geometry gate and the orthographic round-trip remained byte-exact. No claim of deterministically identical intermediate cursor gains across separate ImGui runs is made.

### Native editor motion preview

For an existing character with a verified standalone motion clip, the Fate Scene panel offers a session-only motion preview, with F11 play/pause, a time slider, Alt+Left/Right steps of 1/30 second, and a Bind pose control. The first open keeps the bind pose until explicitly previewed. The original Ozz sampler feeds the same character streams at the selected time and supports reverse seeking by sampling, not by running world simulation backward. Camera gestures or door drags freeze advancement. A successful F8 discards the preview sampler and restores bind pose for the loaded revision; authored motion and Play's input are unchanged. Locomotion blend-tree authoring and a general animation editor are outside this slice.

In the original Shino room with the verified CC0 Walk and the actual perspective editor view, SDL controls changed 396 and 376 pixels at adjacent samples. Pausing retained the exact selected time and reversing to time zero reproduced the original motion-hold pixels exactly. F8 cleared and restarted the preview successfully without changing the Recipe, prop placement or Play clip. This is software Vulkan offscreen evidence, not art or desktop hardware acceptance.

The staged run repeated the motion gate with 429 and 413 changed pixels (the screen count need not match the earlier ImGui layout exactly); the rewind within that run was pixel-exact. The same candidate passed the existing orbit, X/Z transform, Escape/leave cancellation, undo/save, and real World Kernel reopen. Those input regressions used an immutable copy of the prior verified runtime and its matching Rust executable, not the concurrently rebuilding standard binary.

### Original object event visual feedback

Native Project v1 may opt into `door_use_feedback` v1 with linear `open_color`, `close_color` and a bounded lifetime in `seconds`. The original Rust Brick `OnUsed` event starts a transient, instance-local tint on that exact rendered door after its Jolt pose is synchronized. Open and close use separate colors, and the runtime's frame step fades the tint back to the authored surface. It is not spawned on denial or on restoring state; restoring clears a live tint. It does not modify the Recipe, physics, save fields, event payload or audio, and older projects with no opt-in use the same draw path as before. Because it shades the original door mesh, it uses the same scene depth and stencil, not an overlay drawn through walls. This is an event-to-render visual primitive, not a general VFX graph or particle editor.

In the existing two-door room, the normal Native Runtime's offscreen smoke actually used both world doors. The locally animated effect changed 135 pixels for each with no overlap; intermediate intensity fell, expiration and restoring the original state reproduced the stable frames, and real denial produced no change. Both the original audio and collider acceptance and the usual 132-frame graphics smoke passed. An invalid authored duration is refused. This is a Linux software Vulkan result, not art or desktop acceptance.

### Character-independent artistic key

A verified native Fidelity preset may declare an optional, finite nonzero `actor_key_light` direction independently of the existing scene `key_light`. The original renderer binds it to the character's ramp, face and hair shading, and to the character outline geometry; room geometry, door tints, and scene-geometry outline continue to use the authored scene key. If omitted, or if a legacy look is applied after the split key, the actor uses the original scene direction with no asset conversion or color fallback. Motion-capture receipts now state both inputs, with a null actor override for legacy looks.

In the same original Shino room at three authentic Ozz poses, changing only Bishoujo's character key changed 31,909 actor observations, including 2,106 marked face pixels, 8,521 marked hair pixels, and 342 silhouette-ink pixels independent of body color. The separately captured empty room was byte-exact; no changes outside the derived actor coverage and its allowable ink reach were observed. Applying the legacy preset restored every frame exactly. The regular motion command changed only the six affected Bishoujo frames without changing the other 12, and exact repeats and rollback passed. Modifying the verified preset bytes without updating their digest and supplying a correctly re-digested zero vector both fail. This is a separate lighting channel in Linux software Vulkan, not a per-character light rig for multiple actors or an art or desktop sign-off.

The native editor's character-key panel uses F12 as well as visible yaw/elevation controls. Alt+A/D rotates the current actor key only while the panel is open. Preview copies into Play but does not change the verified default preset or Recipe. Changing the selected style, explicit restore, or successfully reloading with F8 removes the temporary override. SDL events in the existing Shino perspective viewport changed 279 pixels with no authored write, ignored a rotation shortcut when the panel was closed, and F8 restored the original image byte for byte.

### Bounded camera-dependent cheek correction

A character's existing digest-verified material profile may opt one opaque Skin/Face slot with an authenticated face-field head anchor into `camera_correction`. The author supplies a one-sided bind-space cheek center, three radii, and independent signed negative/positive camera-side displacements limited to 8 mm. The original Ozz skinning is unchanged. The same vertex routine runs in color, stencil and outline, applying a smooth compact support and its normal Jacobian only to the chosen draw. The blend begins after 20 degrees, reaches the selected side by 50 degrees, and fades out near/back of the side limit. Frontal, rear, orthographic, unmarked and zero-offset paths leave the skinned input untouched. This changes neither the head joint transform nor the physics representation. Profiles may additionally author `"pitch": {"above_scale": 0.6, "below_scale": 1.2}`. Scales are relative to the original horizontal strength, retain the same result near level, and smoothly fade out near vertical views. Old profiles have the original exact azimuth-only behavior. Effective displacement remains bounded by 8 mm. On an already-authored facial corrective, the native Scene Hierarchy exposes **Edit camera pitch correction**, with independently bounded strengths for above and below. The action writes a new digest-verified profile next to its source, preserves cheek geometry settings, and supports returning to the original azimuth-only mode.

Against the original Shino in eight perspective views and two authenticated Walk poses, left/right near views changed 279/269 pixels and room views 22/27, with no frontal/rear changes, no leakage beyond the independently marked skin neighborhood, and zero changed eye-marker pixels. Turning off either configured side removed only that side. A real original door proxy placed in front of the visible cheek hid the effect exactly, and disabling the feature restored the original render. This intentionally interior cheek patch did not change ink-only pixels; the three GPU paths use the same corrected input, but no separately visible silhouette improvement is claimed. A re-digested 20 mm displacement was refused. This proves a small authoring primitive on Linux software Vulkan, not finished anime posing or visual acceptance.

#### Continuous orbit and minimal cheek-support revision

The initial signed patch passed the eight fixed views but failed the stronger 71-sample, 3° orbit of the original Shino: two samples affected one eye-marker pixel each, and the largest adjacent jump in corrected-versus-legacy RGB difference slightly exceeded one third of the peak. For this fixture only, lower the center 14 mm and contract the vertical radius by 5 mm; the engine's authoring bounds and both test thresholds are unchanged.

Holding the same authenticated Ozz time, the revised signed patch affected 45 of 71 views. The maximum aggregate RGB difference and adjacent change were 1,215 and 282; the corresponding affected-pixel counts were 298 and 80. No eye-marker pixels, pixels outside the marked face neighborhood, or pixels in the safely frontal/rear gates changed. Returning to the original camera views was exact. The fixed-view gate still changed 247/245 near pixels and 16/23 room pixels while keeping the real door occlusion and one-sided controls intact. The review emits a JSON receipt identifying the immutable scene, actor, motion and both material inputs, sampled angle, per-frame differences and pass state. This is a discrete software-render stability check, not a promise that every possible continuum, clip or visual art target has been approved.

#### Native orbit look review

Use `fate_native_room --capture-look-orbit PROJECT.json NEW_DIRECTORY` in the offscreen Vulkan build. It requires a verified standalone Ozz clip and one consistent verified face anchor. For each authored Fidelity look, it captures two fixed times in the motion and five signed azimuths (−60°, −45°, 0°, 45°, 60°) around that animated anchor. The review JSON retains the scene, Recipe, character, material, verified motion and Fidelity hashes, the unencoded linear RGBA hash, PNG hash, pose seconds, signed azimuth and actual camera coordinates. Existing still and motion review commands retain their established 6-image and 18-image outputs for the original three-look Shino fixture.

The original baseline and adjusted material were independently staged into relocatable bundles using the native packer and verified there. For the two packaged runs, all 24 side PNGs changed and all six frontal PNGs were byte-identical. Repeating the corrected bundle reproduced all 30 PNG hashes and the exact JSON receipt. Running without a verified motion and writing into an existing output directory were both refused. These frames are useful for technical and art review, but do not themselves sign off the corrective's aesthetic, real desktop rendering, or other graphics backends.

### Isolated Metal source generation from the native build

On a Linux Vulkan configuration using an absolute, digest-pinned host shaderc, add `-DFATE_NATIVE_CHECK_METAL_SHADER_SOURCE=ON` alongside `FATE_NATIVE_HOST_SHADERC` and its SHA-256, then build `fate_native_metal_shader_source_probe`. The opt-in target derives all ten production embedded geometry, character, outline and editor program entries from the same CMake generation rules and emits an independent `shader-probe/metal/receipt.json`. It checks the tool digest at configuration and execution, validates stage/type/payload of each Metal header, and records hashes of the actual embedded payloads. The default Linux runtime still includes only the Vulkan header directory. `fate_native_embedded_shader_headers` can rebuild the current target's headers without compiling the runtime.

In an independent Linux build tree all ten Metal source headers passed. An intentionally corrupted header, a bad emitter and an incorrect pinned tool digest were rejected; restoring the valid header reproduced the receipt. The ten production Vulkan headers matched the unmodified invocation byte for byte. This is only bgfx Metal source generation and validation, not a compiled macOS application, Metal GPU run, or desktop presentation test. For Direct3D 11, the Linux host compiler explicitly reports that HLSL through D3D4Linux is not compiled in; the Native build has not enabled a Windows scene renderer in this change.

### Relocatable bundle integrity and exact dependency closure

The portable strip follows the existing `bin/`, `project/`, `bundle.json` layout. It publishes the completion manifest last. `fate_native_room --check-bundle` first verifies all declared files, including both executables, then uses the original Project decoder with a file-read gate to verify that exactly the declared project dependency set was consumed, and runs the original World Kernel check. A project reference not named in the package is blocked before reading it. The portable ordinary launch uses the same gate; a package whose completion manifest is absent does not silently start a stock room. Explicit source-mode `--check-project`/`--view-project` and the existing macOS Resources path remain separate. Portable headless Vulkan verification is available through `--smoke-bundle-headless`.

The original Shino bundle contained 20 verified paths, including the actor, signed motion/material profiles, and the scene/Recipe closure. Removing or altering a motion, removing its manifest entry alone, declaring a duplicate, injecting an unused project entry, supplying an escaping path, substituting a same-bytes symlink, and removing the completion manifest were all refused with a specific reason. Restoring the bundle preserved the 132-frame native Vulkan smoke and all 18 signed look frames. Unlisted personal notes that the runtime does not read are not prohibited. This is accidental-corruption and authoring-closure verification, not cryptographic signing/authentication of the package against a person who can also modify its manifest or executable.

### NPR-00: authoring character lighting

The Native editor keeps the character key-light slider as a reversible preview.
**Apply to Recipe** turns a preview into one undo/redo command for the active
Fidelity preset; **Save** writes that command through the existing Recipe
writer. Neither the signed Fidelity preset nor the scene key light is changed.
The optional Recipe v1 field `actor_key_light_overrides` maps declared Fidelity
preset IDs to finite, nonzero direction vectors. A direction-only entry keeps
the preset's authored axes; a direction/space object overrides both, as described
in [character key light spaces](npr-character-key-light.md). Unlisted presets
inherit their existing values. Runtime and editor use the same loader; unsaved
preview still flows into the editor's isolated Play copy, not the file on disk.

The targeted test `fate_native_editor_actor_light_save` uses the checked-in
skinned triangle and two signed presets. It checks dirty state, undo/redo,
save/reload, unaffected space and preset settings, and Play copy isolation.
It does not verify desktop input, GPU appearance, or an editor-built export.

### NPR-00: first static environment import core

The native edit session can snapshot a raw, self-contained static GLB (up to
256 MiB) with explicit credit, source and license metadata. It records the
content digest in an ordinary Scene Asset manifest and uses the same geometry
decoder and descriptor commit path as an existing Scene Asset. Bind failure
removes the new import files and leaves the saved project and Recipe alone.
Opening the project does not depend on the original input file.

This is the import core for the first environment only. It does not add an
editor file picker, character import, separate mesh instances, full GLB
material support, or export-license enforcement. The blank-project integration
test checks invalid inputs and rollback, byte and metadata retention, and
editor/runtime reopen after the original GLB has been deleted.

A signed Face Skin slot may opt into `face_field.uv_rect` as `[min_u,min_v,max_u,max_v]` in mesh UV0. The face PNG is still a separate linear texture over the normalized rectangle; the shader mirrors only after remapping UVs, so a face in a packed character atlas can use the same authored field as a dedicated face UV island. The other UV islands use ordinary lighting (with a one-pixel transition) rather than inheriting the edge texels or face fill. Each bound is in [0,1], each extent is at least 1/4096, and omitted rectangles preserve the previous behavior. This does not remap albedo, hair or eyes, or add an authoring UI.

Character inverted-hull coverage reserves stencil bit 0 only. The outline test ignores unrelated bits, and its mark must leave them untouched. The pinned bgfx backend encodes the read mask in the front state and the write mask in the back state; the other fields match for both faces. The Vulkan isolation gate writes intersecting bits in both orders and checks that a new frame clears old marks. This prepares for other effects to share the depth/stencil target; it does not yet expose eyes through bangs, assign per-actor ownership, or verify the Metal/D3D backend on hardware.

The signed character material profile can declare `face_layer: "bangs_occluder"` on a textured, alpha-masked Hair slot, and `face_layer: "reveal_line"` on a textured Eye or Generic/Line alpha-blended slot. These opt-in roles are paired per character asset and require real triangles with finite UV0 for each role. Opaque eyes, full-face skin and blended rear hair are ineligible. Existing profiles still deserialize with no roles and unchanged output. The role contract is only asset metadata at this stage; it does not enable through-hair rendering. A rendering implementation must still prove projected line depth against all non-bang occluders, join only the same character's visible bangs, and keep alpha-cut holes and unrelated stencil passes unchanged.

### NPR-01: opt-in eye lines beneath bangs

The 1× Vulkan native viewport can replay a digest-verified character's marked
eye/brow lines only where its marked alpha-tested bangs own the visible depth.
The line must also pass an independent depth comparison against non-bang
geometry. This lets an intervening wall occlude the line even when bangs remain
the nearest visible surface. Transparent replay does not write scene depth;
the eye-line marker and the outline mark use separate stencil bits.

The ordinary Vulkan scene window submits the same prepass before its scene
view, using a separate size-matched target. An unavailable sampleable depth
target, unsupported backend, or multisampled editor target keeps ordinary depth
behavior instead. The two-angle Shino regression checks role-off parity, no
changes outside visible tagged hair, nearer wall occlusion, and six interposed
wall depths. This is technical coverage, not approval of artistic quality,
full-orbit temporal stability, or multiple on-screen actor ownership.

The fixed-pose 360° regression reuses the same window-independent viewport and
hard-depth attachments for 36 azimuths plus the return sample, with a small
elevation variation. At each sample it tests the effect off, on, and off again.
Every changed pixel must correspond to a nearer tagged bang, and the last
sample must reproduce the first image in both modes. This gate catches stale
stencil and depth across consecutive views; it does not test animated hair,
measured temporal aliasing, or an artistic expectation for every angle.

The orbit is repeated with an authenticated Ozz pose sampled from the
character's motion clip. The same pose drives every depth and color pass;
the first animated view must differ materially from its bind-pose control,
and the same zero-leak and exact-restoration gates still apply. When the
existing Shino Walk input is configured, the gate uses it; the standard
authenticated Shino motion is the fallback. It does not test root motion or
a freely controlled game character's speed.

The editor displays **Eye lines through bangs (preview)** for a character with
both verified material roles. The checkbox and Alt+E compare the same view
without touching authoring state. Reload restores the default. This is an
editor viewport switch; saved projects, Play and exported packages keep their
ordinary authored defaults. The preview does not assign material roles.

For a project with a verified material profile, **Scene Hierarchy** (F6) →
**Edit eye-line materials** exposes its own eligible named front-bang and
eye/line slots. Apply explicitly saves a new digest-addressed profile beside
the previous one and prepares the renderer before publishing the descriptor.
The previous profile, imported mesh, dependent textures and Recipe are not
rewritten. Both sets may be cleared together. A project with unsaved Recipe
edits must save or discard those edits before authoring a material revision.
This is scoped to existing verified profiles; it does not infer material
semantics from an arbitrary raw import or turn a mesh into a rig.

### NPR-01: sampled outline continuity gate

With the native test Shino and Walk inputs configured, run
`fate_native_vulkan_outline_orbit`. It samples a full character orbit every
2.5° plus the exact return, with linked Ozz pose samples and a small elevation
variation. Each sample renders the room alone, the actor uninked, and the
actor inked. The earlier outline area, exterior coverage and deep-interior
gates apply in every sample. The technical envelope also rejects a greater
than 20% adjacent area change in this non-occluded fixture and requires exact
loop closure. It does not replace visual motion review, animated cloth/hair,
or dense subpixel tests and isn't a visual-quality sign-off.

The developer diagnostic `fate_native_character_render_test PROJECT.json
--outline-subpixel` holds one authenticated Ozz pose and sweeps the camera
over 61 tiny steps around a near-frontal close-up. It reports changes in the
outline contribution alone (color with ink minus color without ink); this
separates apparent movement in the whole picture from the outline itself.
With the current Shino/Walk fixture, 4× reduced the worst one-frame RGB
second difference from 2,118 to 1,553 but raised the aggregate normalized
second difference from 0.00471 to 0.00521. This is not an overall anti-flicker
win and does not justify switching the editor's default to 4×.

A display-matched comparison also renders to 2× width and height without
hardware MSAA and box-resolves the signed outline contribution. Hull widths
scale with render resolution; output dimensions are unchanged. In the same 61
micro-pan frames the 2× raster candidate was 0.00420114 normalized second
difference, 1234.5 peak (1×: 0.00471219 and 2118), and mean RGB ink 177247
(1×: 176584). This reduces the aggregate and peak but increases isolated impulses
from 9 to 19. This is a **diagnostic**, not the production render path or an
approval to change defaults. Next validation must retain face-layer depth,
test other directions/camera scales and record render cost before an opt-in
editor preview can be considered.

Use `--outline-subpixel-wide` on the character Vulkan test to repeat the
same comparison at three-quarter and profile views, varying camera distance
and pitch as well. The receipt distinguishes how many RGB impulses occur from
their total amplitude; a higher count does not necessarily mean a larger
visible disturbance. Timings include readback and CPU analysis and are not
GPU-frame-time evidence. The separate occluder diagnostic
`--double-raster` combines matched outline width with 2× raster size and
checks the original wall, eye-line containment, restoration and wrap gates
before any box resolve. It is not enabled by default and does not change the
existing required tests.

### Street sample Idle/Air (NPR-10)
- Requirement: the playable native street must not freeze in a walking pose at
  rest, or reuse that pose during a jump. Replace the duplicate single-key
  fixture with two distinct licensed authored rotations; preserve the original
  Walk/Sprint bytes, Jolt movement, camera, scene and 12 Hz exposure.
- Source: Mesh2Motion `idle-subtle.glb` and `jump-air.glb`, pinned CC0 source
  revision 342da14956893dab0d2a4687588c2ce09f423e01. Reuse the rotation-only
  VRM 0.x converter and original Shino mesh. The authoring tool changes only
  the project descriptor and two signed motion files. A mismatched source
  digest is rejected without creating a destination.
- Functional gate: run two exact 360-frame native software Vulkan replays
  through Idle → Move → stop → actual Jolt jump → land. Compare camera,
  root, grounded state, motion state and published cadence exactly. Measure
  the same skinned shoe vertices projected onto actor heading; both stable
  idle intervals must reduce the placeholder's fore/aft toe stagger by at
  least half. Millimeter-quantized root-relative sole samples distinguish an
  actual animated idle from floating-point noise. Airborne mesh samples must
  change; actual rising/landing state is required.
- Independent delivery: stage the original native runtime and project, remove
  the source project, verify bundle closure, replay the same test. Cold-open
  the native editor, Play/Stop, compare original editor view and project hashes.
- Visual review: real cloud SDL/X11 recording, not a rendered mockup. Balanced
  standing and a distinct jumping pose are visibly better than the frozen
  placeholder. Foot placement/contact through transitions, environment art,
  real hardware performance and final art/product acceptance remain open.

### Street surface finish (NPR-11)
- Requirement: make the same native street read as an authored location rather
  than a generic dark road and blank beige blocks, without trading away the
  established collision or anime presentation.
- `native/tools/author_street_surface_finish.py` takes the signed dressed
  street after NPR-10. The licensed Quaternius asphalt is graded to a calmer
  cool slate in periodic UV space; center, extended roads and junctions share
  one exact embedded texture. Both original curb meshes share an original
  painted tactile paving/flagstone/drain atlas, mapped across the physical
  surfaces with repeating longitudinal UV and clamped cross-section. No
  floating decals, changed collision shape, added physical body, or scene lamp.
- `native/tools/verify_street_surface_finish.py` checks an exact 11-file
  revision, unchanged original binary geometry/indices and transforms, all
  other 41 files and signed asset references. The center orbit compares every
  actual root, sole, camera and held-pose record; raw native frame hashes
  and pixel comparisons verify the appearance changes. Separately run the
  station/garden native Jolt/Recast route regression, four mood checks,
  character comparison and relocated package smoke. Preserve source license
  and actual original project IDs. Use the same editor Play/Stop entry point.
- Engine binary unchanged; previous full build evidence is not a newly run
  full suite. Scene-art acceptance remains open: architectural silhouettes,
  road details, street furniture, signage and environmental composition need
  further work, followed by physical hardware and product demo review.

### Street shop identities and material finish (NPR-12)
- Requirement: a coherent native anime street with readable, differentiated
  commercial frontages, not more isolated shader toggles. The five existing
  shop material classes receive generated painted material maps (plaster,
  colored siding and timber). The source albedo atlas is archived in
  `native/fixtures/street_facade_albedo_source.png`, with a pinned fingerprint
  and no baked lighting. ImageGen was used for a strictly flat 2x2 set of ivory
  plaster, warm beige plaster, slate horizontal siding and cedar vertical
  siding. The authoring tool crops, re-tones and uses mirrored-repeat metre
  UVs, rather than pasting a whole perspective scene onto a wall. Existing
  mesh buffer prefix, indices, transforms and detail textures are retained.
- Nine fictional shop names are rendered using a pinned Noto Sans CJK JP
  raster font (SIL OFL; the font itself is not shipped). Signs and thin
  façade brackets, lintels and pipes are attached to verified host elevations
  as a signed visual-only asset. The initial native screenshot exposed
  horizontally mirrored Japanese text, so that candidate was rejected;
  corrected UV sign orientation is checked independently for both north and
  south and the original fails the new negative control. Actual shallow-angle
  window captures must show legible text on both sides. Crop/source artwork
  is project-local generated art, not an additional CC0 dedication.
- Reproduce the exact fixture on Linux by running
  `python3 native/tools/author_street_facade_finish.py <surface-project> <new-project> native/fixtures/street_facade_albedo_source.png /usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc`.
  The original font SHA and source art are verified before creation.
  `verify_street_facade_finish.py` checks the signed source, only five prior
  files updated, 47 prior files unchanged, one extra visual-only asset,
  exact collision/scene and a 168-frame real native orbit comparison.
- Verify station/garden Recast/Jolt routes, the 12 Hz presentation/Idle-Air
  and emotion-lighting controls in the same relocated package, plus real
  editor Play/Stop. Engine executable unchanged; earlier 78/78 is not a
  fresh full-suite result. This is improved actual scene artwork, not a
  production art sign-off. Street-end building silhouettes, vegetation,
  road details, camera framing and physical GPU/user acceptance remain open.

### Station and skyline finish (NPR-13)
- Requirements: the street-end station and its distant elevations must be
  identifiable native art, not blank building blocks; the station is still
  visibly and physically closed. No new route or physical obstacle is implied.
- `author_street_station_finish.py` reuses the pinned generated albedo for
  station plaster/wood, paints opaque window interiors and reflections, adds
  original fictional Aoba-cho station, guide and closed-entrance signs, canopy
  underside finish and wall fixtures, and 63 painted skyline planes mounted on
  verified existing building faces. Window textures are bound to actual glass
  primitives; the existing original vertex/index bytes and all placements
  remain intact. New detail is signed visual-only; no change to physical routes.
- `verify_street_station_finish.py` checks just 3 prior files changed, 51 prior
  files unchanged and one extra signed visual-only mesh. Exact 168-frame
  385-degree center orbit and pixel evidence, actual station/garden navigation,
  plus a second near-station diagnostic with identical spawn (16.80, .10, 0)
  and sustained east input, comparing root/camera/pose/grounding frame-for-
  frame. The player must remain blocked at the original station wall (x≈18.27 m).
  Check the three west-facing sign UVs independently; real window captures
  must show readable text.
- Actual shallow follow-camera captures are evidence of the revised street
  and separately marked near-station diagnostic. Runtime binary is unchanged;
  the prior 78/78 is not a fresh suite run. Full scene art, physical hardware,
  usability and product acceptance remain open. In moving shots the
  minified lettering/window detail can still alias: existing static scene
  texture upload currently creates mip level zero even for declared glTF
  mipmapped samplers. Treat this as a rendering-quality follow-up rather
  than hiding it with lower-detail art or claiming anti-flicker sign-off.

### Static scene texture minification (NPR-14)
- Actual issue: in the dressed station view, subpixel lettering/patterns
  shimmer as the camera moves. Static material upload previously discarded
  glTF minification mip semantics and allocated only level zero.
- Follow [Khronos glTF 2.0 sampler sections 3.8.4 and 5.26](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#samplers):
  six explicit min filters, independent nearest/linear mip choice, unchanged
  magnification and wrapping. Unspecified filtering retains the prior
  implementation default (linear level zero); explicit invalid filters are
  rejected. Static MASK handling remains the prior fallback, character
  skin/hair sampling and the coverage-preserving hair chain are untouched.
- Allocate the exact RGBA8 chain size under the existing aggregate scene GPU
  budget; fail rather than silently substitute a different filter if it cannot
  fit. Level zero byte-identical. Area-weighted odd/NPOT footprints operate
  in linear sRGB light; straight-alpha BLEND uses premultiplied area averaging
  and unpremultiplication, OPAQUE ignores alpha when averaging RGB. Cache
  separately by encoded shared image and no-mip / opaque-mip / blended-mip
  policy. Nearest vs linear mip selection stays in the draw sampler.
- CPU regression: six enum values and malformed filter, exact packed size
  and budget, odd dimensions, black/white sRGB average of 188, no invisible
  chroma contamination of alpha blend, correct opaque RGB despite alpha.
  Vulkan regression: the same embedded image in simultaneous no-mip and mip
  ranges matches separate control renderers for all 2,704 sampled pixels;
  eight subpixel camera phases gave temporal RGB delta 105,570 → 0 on the
  deliberately under-sampled checker. Magnified color texture exact; actual
  RGBA opaque mip sample (128,128,0) and BLEND sample over blue (128,0,127).
  The no-mip same-geometry negative shows flicker. This is functional
  anti-alias verification, not a guarantee about every atlas at every LOD.
- Compare the real same source street with previous binary and new renderer:
  full native moving orbit, station entrance/route collision, all mood and
  animation gates, independent dependency closure and native editor Play/Stop.
  Review actual signs at walking distance. Do not claim visual or physical
  hardware/product acceptance from synthetic minification alone.

### Optional authored follow camera lens

A Recipe with a player spawn can specify exactly three numeric fields in
`follow_camera`: `yaw_degrees` (-180..180), `pitch_degrees` (0.18..1.05
radians expressed in degrees), and `boom_meters` (0.95..7.2).
Missing configuration preserves the runtime's original starting lens.
Invalid or incomplete settings fail normal project loading. The native
editor's Follow Camera dialog makes a reversible Recipe edit: Apply
previews the next Play, Save writes the Recipe, and Use engine default
removes the override. Runtime mouse orbit, wheel zoom, and face inspection
are transient and do not write the Recipe. Keep the starting lens separate
from the scene's art and actor lighting; it must not affect Jolt world-space
movement or pose cadence when given the same world-space input.

The licensed street sample can be copied into a review candidate with
`native/tools/author_street_follow_camera.py`. Its 90-degree yaw and
11-degree pitch are authored composition settings, not universal engine defaults.

### Optional player spawn bearing

`player_spawn_facing_degrees` is an optional Recipe scalar in -180..180,
requiring a player spawn. 0 means world +Z; +90 means world +X.
The model-local yaw is resolved through the same forward-axis convention
as actual movement; a camera orbit does not rotate a stationary actor.
Once speed is greater than the existing locomotion threshold, measured
world velocity determines facing exactly as before. Snapshot restoration
continues to restore the checkpoint's facing, rather than reapplying
the authored starting bearing. The Player Facing dialog is a reversible
Recipe transaction independent of the authored Follow Camera.

### Street visual-only asset acceptance

The flower shop pass retains the original collision even where its early
cuboid flower props are no longer visible: the existing unindexed triangles
are partitioned only at contiguous ranges, using the original POSITION
bytes and accessor order. Exactly 504 blockout triangles per row are assigned
a fully transparent BLEND material; shared awning and storefront surfaces
keep their original materials. New chamfered planters and independently
oriented modeled petals/leaves are a CC0 GLB `visual_only` instance.
They are editable in the native scene, not a separate demo or collision
replacement. The high-detail asset has 31,624 triangles; LOD/performance
on physical devices remains a separate gate.

For any subsequent presentation-only street revision, opt in to
`FATE_NATIVE_VISUAL_CONTROL` and `FATE_NATIVE_VISUAL_CANDIDATE` for a
native collision-equivalence test. It compares decoded collision position,
triangle and partition arrays, the center path, all four station/garden
round trips and Recast routes. The paired native Vulkan helper
`native/tools/verify_street_visual_asset_pair.py` checks identical camera,
sole, root, pose cadence traces with walk, sprint, all mood cycling and
F10 A/B/A. Those do not certify final artistic quality or physical GPU
performance.

### Small-street road dressing

`native/tools/author_street_road_detail.py` adds a separate CC0 visual-only
native static asset: painted roadside lines (not a center traffic divider),
three local four-leaf cast-iron manhole motifs, three muted patch repairs
with the source asphalt UV phase, and four flush drain plates. All overlay
points and triangle centroids are sampled against the actual original
imported and extension road triangles; no intersection or curb is touched.
The final asset uses 498 triangles. An initial layered manhole mesh with
2,022 total triangles was rejected after low-angle review: small concentric
details were visibly stippled. The replacement is a single planar disk with
mipmapped painted albedo instead of stacked submillimetre ring geometry.
This is deliberately a presentation asset; collisions and navigation are
validated by the visual-equivalence gate rather than adding a second road.

### Native docked workspace

For a normal desktop viewport the native editor now starts with a real
dockspace, a searchable Scene Hierarchy and a separate Inspector.
At 900–1499 px it uses a stacked sidebar to preserve the scene viewport;
at 1500+ px with adequate height it uses a left hierarchy, central scene
and right inspector. Narrow startup keeps the compact fallback; an
untouched default layout adapts when crossing size thresholds. Intentional
undocking or panel closing stops automatic rearrangement. Reset layout
explicitly restores the default. These are live ImGui windows, not a static
preview or a second scene editor. Existing instance transforms, material
and collision operations continue through NativeEditSession; layout/filter
are transient UI state, not Recipe data. The inspector opens on original
asset selection. A new pinned real-street Vulkan test drives SDL filtering,
selection, dock layout and responsive resizing. The existing compact
viewport, gizmo, save/reload and gameplay tests remain in the suite.
Cold start still uses the default workspace; durable per-project window
layout and a smoother Open Project workflow are subsequent editor work.
