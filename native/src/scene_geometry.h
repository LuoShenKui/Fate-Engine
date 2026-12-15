#pragma once

#include <optional>
#include <string>
#include <vector>

struct SceneGeometry
{
    // Flattened, Y-up world positions and triangle indices.
    std::vector<float> positions;
    std::vector<int> triangles;
};

std::optional<SceneGeometry> LoadGlbGeometry(const char* path, std::string& error);
