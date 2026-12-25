#pragma once

#include <array>
#include <optional>
#include <span>

using SpringPoint = std::array<float,3>;

struct SpringTipState
{
    SpringPoint previous;
    SpringPoint current;
};

struct SpringWorldSphere
{
    SpringPoint center;
    float radius;
};

// One deterministic 1/60 s solver step in a single coordinate space. The caller
// owns spring-chain transforms and may publish resulting poses at a lower cadence.
std::optional<SpringTipState> StepSpringTip60(const SpringTipState& state,
    SpringPoint head,SpringPoint rest_direction,float length,float stiffness,float drag,
    SpringPoint acceleration,float tip_radius,std::span<const SpringWorldSphere> spheres,
    float bend_preference_degrees=180.F);
