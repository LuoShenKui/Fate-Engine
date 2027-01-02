#pragma once

#include "native_project.h"
#include "world_kernel.h"

#include <memory>

struct NativeSmokeEvidence
{
    std::string backend;
    unsigned frames{};
    std::string preview_digest;
};

enum class NativeSessionPurpose { Standalone, EditorPreview };

#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
// Not a runtime/Player capability. Only the guarded disposable fixture can
// await an explicit external Stop after actual accepted offscreen frames.
struct NativeEditorPreviewStopControl
{
    bool (*wait_for_stop)(unsigned completed_frames,std::int64_t actual_kernel_pid){};
    bool AwaitStop(const WorldKernel&,unsigned completed_frames) const;
    unsigned consumed_frames{};
    unsigned completed_world_steps{};
    bool same_kernel_snapshot{};
};
#endif

int RunNativeSession(
    const std::optional<NativeProject>& project, const std::optional<SceneGeometry>& geometry,
    const ProjectBrick* door_brick, std::unique_ptr<WorldKernel> world_kernel,
    const char* project_path, bool smoke_test, bool headless_smoke, NativeSmokeEvidence* evidence = nullptr,
    NativeSessionPurpose purpose = NativeSessionPurpose::Standalone,const NativeProjectSource* presented_skin_source=nullptr
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
    , NativeEditorPreviewStopControl* stop_check=nullptr
#endif
    );
