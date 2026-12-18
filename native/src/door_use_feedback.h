#pragma once

#include <array>

struct DoorUseFeedbackStyle
{
    std::array<float,3> open_color;
    std::array<float,3> close_color;
    float seconds;
};
