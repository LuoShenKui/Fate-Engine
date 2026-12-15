#pragma once

#include "scene_geometry.h"
#include "anime_ramp.h"

#include <array>

struct ProjectBrick
{
    std::string id;
    std::string version;
    std::optional<bool> locked;
    std::array<float, 3> position{};
};

struct NativeProject
{
    std::string recipe_id;
    std::string asset_id;
    std::optional<std::array<float, 3>> player_spawn;
    std::optional<AnimeRampProfile> anime_ramp;
    std::vector<ProjectBrick> bricks;
    SceneGeometry geometry;
};

std::optional<NativeProject> LoadNativeProject(const char* path, std::string& error);
