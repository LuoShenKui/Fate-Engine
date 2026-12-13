# Native RHI 选型记录

> 状态：首选候选，尚未最终锁定。
>
> 适用范围：Fate Native Runtime / Fate Native Room。
>
> 选型原则：用最小可运行 GPU Spike 决定，不根据宣传材料或 API 清单直接定案。

## 1. 当前建议

**首选验证 Diligent Engine Core；bgfx 保留为备选。**

Diligent 更贴合当前 Fate NPR 的工程需求：跨后端 HLSL、明确的资源/管线接口、CMake 模块化集成，以及 Windows、macOS、Linux 的原生窗口结构。Diligent 的 Sample/Tutorial 也已经展示了同一 HLSL shader 在多个后端的处理方式。

这不是对 Diligent 的最终承诺。Native Demo 的 GPU Spike 通过前，不把它写入不可替换的核心契约。

## 2. 候选对比

| 维度 | Diligent Engine Core | bgfx |
|---|---|---|
| 定位 | 低层图形 API 抽象与渲染框架 | BYO Engine 风格的跨平台渲染库 |
| API | D3D11/12、Vulkan、Metal、OpenGL/GLES、WebGPU 等，具体按平台构建 | D3D、Vulkan、Metal、OpenGL/GLES 等 |
| Shader | HLSL 可作为跨后端统一输入；OpenGL 路径可转换 GLSL，Vulkan 路径可编译 SPIR-V | 使用 bgfx shaderc 和平台目标产物；可构建统一 Shader Pipeline |
| 构建 | CMake；模块化 Core/Tools/FX/Samples；需处理子模块 | 原仓库使用 GENie；bgfx.cmake 提供 CMake，但需要 bx/bimg/bgfx 子模块 |
| 窗口 | 有 Win32/MacOS/Linux NativeWindow 结构，可由 SDL3 native handle 适配 | 接受平台 native window handle，通过 PlatformData 接入 SDL3 |
| 许可 | Apache-2.0 | BSD-2-Clause |
| 主要风险 | 后端构建、平台宏、子模块和窗口桥接复杂；API 学习成本较高 | bgfx.cmake 当前配置使用 C++20；shader 工具链和多平台 shader 产物需要纳入构建治理 |

## 3. 为什么先验证 Diligent

1. Fate NPR 需要可控的 HLSL 算法和多后端编译；Diligent 的 HLSL 工作流值得优先验证。
2. Native Renderer 需要自己实现 Fate Render Graph；Diligent 提供底层 Device/Context/Resource/Pipeline 能力，不替代 Fate 的上层调度。
3. SDL3 可以继续负责窗口、输入和手柄；通过 SDL3 Window Properties 取出 HWND、NSView、X11/Wayland handles，再填充 Diligent NativeWindow。
4. Apache-2.0 与当前 Fate 宽松依赖策略方向一致，但 Diligent 子模块和第三方依赖仍须逐项 SPDX 审核。

## 4. GPU Spike 验收

### N0-A：macOS Metal

- SDL3 创建原生窗口。
- 从 SDL3 取出 Cocoa NSView。
- Diligent Metal Factory 创建真实 Device、Context 和 SwapChain。
- 清屏、绘制 HLSL 三角形、Present。
- 窗口缩放、最小化/恢复、退出均正常。
- 日志明确显示实际 Renderer/API，不允许模拟“Metal 可用”。

### N0-B：Windows

- SDL3 HWND → Diligent Win32NativeWindow。
- D3D12 初始化和三角形绘制。
- 设备初始化失败必须报告真实错误；如启用 D3D11 fallback，需显式记录后端。

### N0-C：Linux

- 先验证 X11。
- 再验证 Wayland。
- SDL3 native handles 正确映射到 Diligent LinuxNativeWindow。
- Vulkan validation 无未解释错误。

### N0-D：跨后端 Shader

- 同一份 Fate HLSL 输入在 Metal、D3D12、Vulkan 编译。
- 输出图像与已知测试图比较。
- Resize、颜色空间、深度、纹理采样和资源生命周期有测试。
- 用 RenderDoc 或平台 GPU 调试器捕获帧。

## 5. 锁定条件

Diligent 通过 N0-A/B/C 的最低平台构建，并通过 N0-D 的 HLSL 验证后，才锁定为第一版 Native RHI。

若 SDL3 native handle 桥接、构建或 shader 编译出现结构性障碍，则以同一 Spike 验证 bgfx；不能仅凭某一个后端能清屏就锁定。

## 6. 依赖版本基线（创建 lock 前需重新核对）

- SDL3：`release-3.4.22`
- Flecs：`v4.2.0`
- Jolt Physics：`v5.7.0`
- DiligentCore：锁定经过 Spike 的 commit SHA，而不是浮动跟随 master。
- bgfx：锁定经过 Spike 的 commit SHA；同时锁定 bgfx.cmake、bx、bimg 的子模块版本。

每项依赖必须记录源仓库、Commit、SPDX License、平台构建选项、子模块、二进制产物 Hash 和升级策略。

## 7. 不属于 RHI 的工作

- Fate Render Graph：Fate 自研，负责 Pass DAG、资源生命周期、依赖、合成与诊断。
- Fate Style System：Fate 自研，负责 NPR/PBR/Custom Style Contract。
- Fate NPR Renderer：Fate 自研，复用现有可移植 HLSL 数学函数和 Profile。
- SDL3：平台/输入层，不承担 Fate Render Graph。
- Dear ImGui：仅内部调试 UI，不替代 Tauri Editor。
