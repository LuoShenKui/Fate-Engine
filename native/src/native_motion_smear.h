#pragma once

#include <array>
#include <optional>

// Actor/attachment coordinates in world metres, sampled only when a new
// character pose is published. Camera transforms deliberately aren't inputs.
struct SmearActionProfile
{
    float duration_seconds;
    float min_speed_mps;
    float shutter_seconds;
    float max_stretch_metres;
    float teleport_metres;
    bool operator==(const SmearActionProfile&) const = default;
};

class NativeMotionSmear
{
public:
    using V=std::array<float,3>;
    inline static constexpr double MaxHistorySeconds=.25;

    // Motion is necessary but not sufficient: only an explicit authored action
    // event can arm the effect. Returns false without replacing an active cue.
    bool BeginAction(double time,const SmearActionProfile& profile);
    std::optional<V> Publish(double time,V world_sample);
    void ResetDiscontinuity();

private:
    struct History { double time; V sample; };
    struct Cue { double start; SmearActionProfile profile; };
    std::optional<Cue> cue_;
    std::optional<History> prior_;
};
