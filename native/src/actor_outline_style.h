#pragma once
#include <array>

struct ActorOutlineStyle
{
    float shadow_pixels = 1.8F;
    float lit_pixels = 1.2F;
    std::array<float,3> linear_ink{0.040F,0.023F,0.074F};
};
