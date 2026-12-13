# PR #94 文件迁移审查

> PR：[#94 NPR G1](https://github.com/LuoShenKui/Fate-Engine/pull/94)
>
> 审查基线：base `master@f5e5a06062502c42446c2418e387fbd51052df3d`，head `feat/anime-npr-ramp@3582e63ebbfd0a27aef415f5a97321eec1f5d4d9`。
>
> 文件级清单：[`pr94-npr-file-migration-map.csv`](./pr94-npr-file-migration-map.csv)。

## 1. PR 状态

- 19 个提交，137 个变更文件，+8,930 / -60 行。
- PR 为 Draft，GitHub 报告 mergeable，merge state 为 clean。
- 分支不落后 master，CI 有成功记录。
- 这只说明 Git 合并条件和该次 CI 检查通过，不代表 137 个文件都适合进入 Native Core。

## 2. 文件分层结论

### A. 应保留为 Unity Adapter

- `AnimeRampBinder.cs`、`AnimeFaceBinder.cs`、`AnimeDetailBinder.cs`、`AnimeLightingBinder.cs`、`AnimeOutlineBinder.cs`。
- `Anime*Binding.cs`、URP `AnimeOutlineFeature.cs`。
- Unity asmdef、Package Manifest、Unity Editor Tests。
- Unity Sample Labs、Unity Room/Character capture harness。

这些文件使用 Unity `Renderer`、`MaterialPropertyBlock`、URP Renderer Feature、Unity Editor API。保留它们用于 Unity 兼容与视觉对照，但不能把 UnityEngine/URP 作为 Fate Native Core 的依赖。

### B. 应保留为跨宿主风格契约

- `style/profiles/anime/**`
- `style/rendering/contracts/**`
- `style/rendering/plugins/anime/**`

这些 Profile、Schema 和语义契约应成为 Fate Style System 的正式输入。Native Renderer 和 Unity Adapter 分别实现它们，不允许各自定义一套不兼容的参数。

### C. 应移植到 Native NPR Renderer 的可移植算法

- `FateRamp.hlsl`
- `FateFaceSdf.hlsl`
- `FateArtLighting.hlsl`
- `FateOutline.hlsl`
- 相关 host-independent C++ smoke tests。

这些 HLSL include 中的数学函数不直接依赖 Unity API；可以作为 Native HLSL 算法来源。需要在 Diligent/bgfx 等候选后端上真实编译，并进行 GPU 视觉验收。C++ smoke test 目前是 CPU 算术验证，不等于 GPU Shader 编译或视觉通过。

### D. 应归档为历史证据

- `experiments/npr/**`
- `docs/npr/reports/**`
- Unity 采集输出和视觉验收报告。

保留原始 GLSL、像素夹具、哈希、运行记录和报告，不将旧实验实现当作 Native Runtime 的正式渲染后端。

## 3. PR #94 合并策略

不直接合并到 master。建议：

1. 先完成本清单和 master 文件映射。
2. 将 PR #94 的可移植 Style Contract、HLSL 算法、CPU smoke tests 与 Unity Adapter 分开标注。
3. 维持 PR #94 为独立 Draft，直到 Unity Adapter 的边界、许可证和验收记录审查完成。
4. 后续可先合并到集成分支，或拆成共享契约/算法与 Unity Adapter 两个 PR。
5. Native Renderer 通过真实 GPU 编译和视觉验收后，再更新 NPR 的最终架构状态。

## 4. 尚未通过的验收

- 现有 HLSL 的 Native Backend 编译。
- Native Ramp/Face/Detail/Lighting/Outline GPU 测试。
- Native Room 中的真实角色和场景视觉验收。
- 多平台 GPU 后端一致性。
- NPR 对 Render Graph、深度、透明、后处理和动画时序的集成。


## 5. Integration branch status

The PR head `3582e63ebbfd0a27aef415f5a97321eec1f5d4d9` has been integrated into `feat/native-runtime-demo` using merge commit `e75b3c8f813565184fdb138774db32a9f8416307`.

- This is an integration merge into the isolated Native Runtime branch only.
- `master` is unchanged.
- PR #94 remains open as a Draft against master.
- The two shared compliance files retain the Native branch's dependency-policy and native-lock changes.
- The six conflicting Unity host files use the newer versions from PR #94.
- No source files were deleted as part of this integration.

