#pragma once

#include <algorithm>
#include <cmath>

// A single, bounded actor-only pulse. It runs on the presentation clock even
// when the actor's animation is frozen and must never feed the simulation.
class NativeImpactFrame
{
public:
    static constexpr double duration=5.0/60.0;
    static constexpr double cooldown=.45;
    static constexpr float max_strength=.85F;

    bool Begin(float strength)
    {
        if (!std::isfinite(strength) || strength<=0.F || strength>max_strength || refractory_>0.0)
            return false;
        strength_=strength;
        remaining_=duration;
        refractory_=cooldown;
        return true;
    }

    float SampleAndAdvance(double real_delta)
    {
        if (!std::isfinite(real_delta) || real_delta<=0.0) return 0.F;
        // After a long pause, drop the visual frame rather than showing it late.
        if (real_delta>.1) { Reset(); return 0.F; }
        const auto result=strength_*static_cast<float>(remaining_/duration);
        remaining_=std::max(0.0,remaining_-real_delta);
        refractory_=std::max(0.0,refractory_-real_delta);
        if (remaining_<1e-10) remaining_=0.0;
        if (refractory_<1e-10) refractory_=0.0;
        return result;
    }

    void Reset() { strength_=0.F; remaining_=refractory_=0.0; }

private:
    float strength_{};
    double remaining_{},refractory_{};
};
