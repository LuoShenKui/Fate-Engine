#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

// Presentation-only facing. Movement, Jolt controller, and camera remain
// authoritative. An authored rate is opt-in; legacy projects still snap.
class NativeHeadingTurn
{
public:
    static constexpr float min_rate_degrees=180.F;
    static constexpr float max_rate_degrees=1800.F;
    static bool ValidRate(float rate)
    {
        return std::isfinite(rate) && rate>=min_rate_degrees && rate<=max_rate_degrees;
    }
    static double ShortestDelta(double from,double to)
    {
        constexpr auto pi=std::numbers::pi_v<double>;
        double delta=std::remainder(to-from,2*pi);
        // Float-authored opposite directions can land on either side of pi.
        // Pick the same turn side near the antipode, not a sign from rounding.
        if (std::abs(std::abs(delta)-pi)<1e-6) delta=pi;
        return delta;
    }
    void Reset(float yaw) { current_=target_=yaw; }
    bool Step(std::optional<float> desired,float delta_seconds,float degrees_per_second)
    {
        if(!std::isfinite(current_)||!std::isfinite(target_)||
           (desired&&!std::isfinite(*desired))||!std::isfinite(delta_seconds)||
           delta_seconds<0.F||delta_seconds>1.F||!ValidRate(degrees_per_second)) return false;
        if(desired) target_=*desired;
        const auto difference=ShortestDelta(current_,target_);
        const double cap=double(degrees_per_second)*std::numbers::pi_v<double>/180.0*delta_seconds;
        if(std::abs(difference)<=cap+1e-7) current_=target_;
        else current_+=std::clamp(difference,-cap,cap);
        return true;
    }
    float Yaw() const { return static_cast<float>(current_); }
    float Target() const { return static_cast<float>(target_); }
    bool Turning()const { return std::abs(ShortestDelta(current_,target_))>1e-6; }
private:
    double current_{},target_{};
};
