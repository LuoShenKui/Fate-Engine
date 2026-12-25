#pragma once

#include <algorithm>
#include <cmath>

// Presentation-only pause. The caller supplies an accepted action/impact cue;
// platforms, physics, root transforms and cameras continue on their own clock.
class ActorHitstop
{
public:
    static constexpr unsigned max_ticks = 30;

    // Cue durations are authored in 60 Hz ticks, independent of display cadence.
    // Concurrent cues extend to the longest remaining duration; they don't stack.
    bool Begin(unsigned ticks)
    {
        if (ticks == 0 || ticks > max_ticks) return false;
        remaining_ = std::max(remaining_, ticks / 60.0);
        return true;
    }

    struct Frame
    {
        double animation_delta{};
        bool held{};
    };

    Frame Advance(double delta)
    {
        if (!std::isfinite(delta) || delta < 0.0 || delta > 0.25)
            return {0.0, remaining_ > 0.0};
        if (remaining_ == 0.0) return {delta, false};

        const auto frozen = std::min(delta, remaining_);
        const auto resumed = delta - frozen;
        remaining_ -= frozen;
        if (remaining_ < 1e-12) remaining_ = 0.0;
        return {resumed, resumed < 1e-12};
    }

    void Reset() { remaining_ = 0.0; }

private:
    double remaining_{};
};
