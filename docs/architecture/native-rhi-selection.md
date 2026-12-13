# Native RHI 选型记录

> 状态：bgfx 为首选验证对象；SDL3 GPU API 为备选；尚未完成 GPU Spike，未锁定正式 RHI。
>
> 适用范围：Fate Native Runtime / Fate Native Room。

## 1. 当前结论

**首选验证 bgfx；同时保留 SDL3 GPU API 作为对照。Diligent 不作为当前开源跨平台 RHI 首选。**

追加审查发现：DiligentCore 仓库中的 `Graphics/GraphicsEngineMetal/readme.md` 明确说明 Metal 后端实现面向商业客户提供，并要求联系其获取许可信息。因此，不能把 Diligent 当作完整开源的 macOS Metal 后端来规划。Diligent 的其他后端和抽象设计仍可作为架构参考，但当前不纳入 Fate 首选依赖。

## 2. 候选对比

| 维度 | bgfx | SDL3 GPU API | Diligent |
|---|---|---|---|
| 定位 | BYO Engine 跨平台渲染库 | SDL 内置现代 GPU API | 低层图形 API 抽象与渲染框架 |
| 后端 | D3D11/12、Vulkan、Metal、OpenGL/GLES 等 | D3D12、Vulkan、Metal（另有 WebGPU 支持状态需按版本核对） | 多个后端，但 Metal 实现需商业许可 |
| Shader | shaderc 工具链，生成后端 shader 产物 | 后端要求 SPIR-V/DXIL/MSL；可用 SDL_shadercross 转换 HLSL/SPIR-V | HLSL 跨后端工作流有吸引力，但 Metal 许可不符合当前要求 |
| 构建 | bgfx.cmake；需 bx/bimg/bgfx 依赖和子模块；CMake wrapper 使用 C++20 | SDL3 自身 CMake；Shadercross 需独立构建/锁定 | CMake 模块化，但 Metal 后端许可是阻断项 |
| SDL3 窗口接入 | 通过 native window handle / PlatformData | 原生集成，窗口直接交给 SDL GPU Device | SDL3 native handle 需适配 Diligent NativeWindow |
| 许可证 | bgfx BSD-2-Clause；bgfx.cmake wrapper CC0；bx/bimg 需逐项核验 | SDL3 zlib；SDL_shadercross 需独立核验 | Core Apache-2.0；Metal 后端不可按开源后端使用 |
| 风险 | 构建子模块、shaderc 产物、窗口/平台数据、C++20 | API 功能边界、Shader 多格式产物、后端特性限制 | Metal 商业许可，暂不采用 |

## 3. 为什么先验证 bgfx

1. 当前 Native Room 目标是 Windows、macOS、Linux 桌面，bgfx 有对应的 D3D、Metal、Vulkan 等后端。
2. bgfx 是“Bring Your Own Engine”风格，适合 Fate 自己实现 Render Graph、资源语义和 Style System。
3. SDL3 继续负责窗口、输入、手柄和平台事件；Fate Platform Adapter 负责将 SDL3 native handle 映射给 bgfx。
4. bgfx 的 CMake wrapper 需要 C++20，并带 bx/bimg/bgfx 子模块和 shader 工具链；必须锁定 commit 与子模块，不能跟随浮动 master。
5. 许可审查必须覆盖 bgfx、bx、bimg、shaderc 及其构建时第三方依赖，不能只看 bgfx 主仓库许可证。

## 4. SDL3 GPU API 的定位

SDL3 GPU API 是真实的现代 GPU 接口，具备图形与 Compute 能力，并面向 Vulkan、Metal、Direct3D 12 等后端。它可以作为轻量候选，特别适合快速验证窗口、资源、Render Pass、Compute 和 Shader 交付链。

但它定位于可移植的共同功能集，并非所有最新 GPU 特性的通用暴露层。Fate 需要通过实际能力清单验证：
- 多 Render Target / Depth / Stencil；
- Compute / Storage Buffer / Storage Texture；
- Texture Array / Cube / Sampler；
- Resource Binding 与 Pipeline State；
- 多 Pass 资源依赖；
- GPU 时间戳、调试标记和帧捕获；
- NPR 轮廓、面部阈值、透明和后处理所需功能。

若 SDL3 GPU API 的共同功能集足够覆盖 Fate 的长期目标，可以考虑直接将其作为一个 Native RHI Adapter；否则保留为轻量后端或测试后端。

## 5. GPU Spike 验收

### N0-A：macOS Metal

- SDL3 创建原生窗口。
- bgfx 获取 Cocoa Native Window。
- 真实初始化 Metal Renderer。
- 清屏、绘制 HLSL 生成的三角形、Present。
- 窗口缩放、最小化/恢复、退出正常。
- 日志明确输出实际 Renderer/API，不允许模拟“Metal 可用”。

### N0-B：Windows

- SDL3 HWND → bgfx PlatformData。
- 验证 D3D12；必要时显式验证 D3D11 fallback。
- 记录驱动、GPU、后端和初始化错误。

### N0-C：Linux

- 先验证 X11。
- 再验证 Wayland。
- Vulkan 初始化和 validation 无未解释错误。

### N0-D：Shader / Visual

- Fate Ramp HLSL 通过 bgfx shaderc 编译到 Metal、D3D、Vulkan 对应目标。
- 同一组输入输出有 CPU 参考测试。
- GPU 输出图像有固定测试场景和图像回归。
- RenderDoc / Xcode GPU Capture 能抓取真实帧。
- Resize、颜色空间、深度、纹理采样、资源销毁和设备重建均有测试。

## 6. 锁定条件

bgfx 只有通过 macOS Metal、Windows D3D、Linux Vulkan 的构建与真实运行验收，并且 Fate NPR HLSL 具备稳定 shader 编译链后，才锁定为第一版 Native RHI。

如果 bgfx 构建/窗口适配成本过高，使用同一组验收条件测试 SDL3 GPU API。不能仅凭清屏成功就锁定。

## 7. 依赖版本基线（建锁前重新核对）

- SDL3：`release-3.4.22`
- Flecs：`v4.2.0`
- Jolt Physics：`v5.7.0`
- bgfx / bgfx.cmake / bx / bimg：锁定经过 Spike 的精确 commit 和子模块版本。
- SDL_shadercross：只有 SDL3 GPU 对照 Spike 需要时再纳入，并单独锁定版本与许可证。

每项依赖记录源仓库、Commit、SPDX License、构建选项、平台覆盖、子模块、二进制产物 Hash 和升级策略。

## 8. Fate 自研边界

- Fate Render Graph：Pass DAG、资源生命周期、依赖、合成与诊断。
- Fate RHI：稳定的 Fate 资源/管线/命令接口，封装 bgfx 或 SDL3 GPU。
- Fate Style System：NPR/PBR/Custom Style Contract。
- Fate NPR Renderer：复用现有可移植 HLSL 数学函数和 Profile。
- SDL3：窗口、输入、手柄、平台事件。
- Dear ImGui：仅内部调试 UI，不替代 Tauri Editor。
