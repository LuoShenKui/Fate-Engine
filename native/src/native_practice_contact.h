#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

// Virtual practice interaction only. A fixed simulation tick supplies inputs;
// the render clock consumes the accepted cue but has no authority to create it.
struct NativePracticeTarget
{
    std::uint64_t id{};
    std::array<float,3> center{};
};

struct NativePracticeImpact
{
    std::uint64_t target_id{};
    std::uint64_t simulation_tick{};
};

class NativePracticeContact
{
public:
    static constexpr std::uint64_t recovery_ticks=18;
    static constexpr float reach=1.65F;
    static constexpr float facing_cone_cos=0.72F;

    // Report whether static scene geometry blocks the segment to the target.
    // Call once per simulation tick, even when the button is released.
    template<class Blocked>
    std::optional<NativePracticeImpact> Advance(std::uint64_t tick,bool pressed,
        const std::array<float,3>& origin,const std::array<float,2>& facing,
        const NativePracticeTarget& target,Blocked&& blocked)
    {
        if (last_tick_ && tick<=*last_tick_) return std::nullopt;
        last_tick_=tick;
        const bool edge=pressed && !was_pressed_;
        was_pressed_=pressed;
        if (!edge) return std::nullopt;
        return TryPress(tick,origin,facing,target,blocked);
    }

    // For event-driven input with key repeat already filtered by the host.
    template<class Blocked>
    std::optional<NativePracticeImpact> TryPress(std::uint64_t tick,
        const std::array<float,3>& origin,const std::array<float,2>& facing,
        const NativePracticeTarget& target,Blocked&& blocked)
    {
        if (last_attempt_ && (tick<=*last_attempt_ || tick-*last_attempt_<recovery_ticks))
            return std::nullopt;
        last_attempt_=tick; // Whiffs consume recovery too.
        if (!target.id) return std::nullopt;

        const auto x=double(target.center[0])-origin[0];
        const auto y=double(target.center[1])-origin[1];
        const auto z=double(target.center[2])-origin[2];
        const auto length=x*x+y*y+z*z;
        if (!std::isfinite(length) || length>double(reach)*reach)
            return std::nullopt;
        const auto planar=std::hypot(x,z);
        const auto heading=std::hypot(double(facing[0]),double(facing[1]));
        if (!(planar>1e-5) || !std::isfinite(heading) || !(heading>1e-5) ||
            (x*facing[0]+z*facing[1])<facing_cone_cos*planar*heading ||
            blocked(origin,target.center)) return std::nullopt;
        return NativePracticeImpact{target.id,tick};
    }

    // A respawn/cold load starts a new input history. A button already held
    // across the discontinuity must not produce a synthetic press.
    void Reset(bool held=false)
    {
        last_tick_.reset();
        last_attempt_.reset();
        was_pressed_=held;
    }

private:
    std::optional<std::uint64_t> last_tick_,last_attempt_;
    bool was_pressed_{};
};
