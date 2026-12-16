#pragma once

#include <algorithm>
#include <array>
#include <cmath>

struct PlayerCheckpoint
{
    std::array<float,3> feet{};
    std::array<float,3> velocity{};
    float facing{};
};

inline bool ValidPlayerCheckpoint(const PlayerCheckpoint& state)
{
    const auto finite_range = [](float value, float limit) {
        return std::isfinite(value) && std::abs(value) <= limit;
    };
    return std::ranges::all_of(state.feet,[&](float value){ return finite_range(value,1.0e6F); }) &&
        std::ranges::all_of(state.velocity,[&](float value){ return finite_range(value,100.F); }) &&
        finite_range(state.facing,8.F);
}
