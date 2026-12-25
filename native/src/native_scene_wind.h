#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace fate::npr
{
// Authored stylized acceleration, not a fluid/air-velocity simulation.
// The world vector is independent of camera, actor lighting and animation cadence.
using SceneWind = std::array<float,3>;
inline bool ValidSceneWind(const SceneWind& wind)
{
    return std::ranges::all_of(wind,[](float x){return std::isfinite(x);}) &&
        std::hypot(wind[0],wind[1],wind[2]) <= 4.F;
}
inline bool CalmWind(const SceneWind& wind) { return wind[0]==0.F && wind[1]==0.F && wind[2]==0.F; }
inline std::optional<SceneWind> WindInModel(const SceneWind& wind,float yaw)
{
    if(!ValidSceneWind(wind)||!std::isfinite(yaw))return std::nullopt;
    if(CalmWind(wind))return SceneWind{}; // preserve the original no-wind arithmetic.
    const float c=std::cos(yaw),s=std::sin(yaw);
    return SceneWind{c*wind[0]+s*wind[2],wind[1],-s*wind[0]+c*wind[2]};
}
}
