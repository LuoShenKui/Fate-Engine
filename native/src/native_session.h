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

int RunNativeSession(
    const std::optional<NativeProject>& project, const std::optional<SceneGeometry>& geometry,
    const ProjectBrick* door_brick, std::unique_ptr<WorldKernel> world_kernel,
    const char* project_path, bool smoke_test, bool headless_smoke, NativeSmokeEvidence* evidence = nullptr,
    NativeSessionPurpose purpose = NativeSessionPurpose::Standalone,const NativeProjectSource* presented_skin_source=nullptr);
