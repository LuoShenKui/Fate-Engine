#pragma once

#include "native_ribbon_exposure.h"

#include <cstdint>

struct NativeSprintRibbon
{
    struct Socket
    {
        std::string node;
        NativeRibbonHistory::Point offset{};
        bool operator==(const Socket&) const = default;
    };
    Socket base,tip;
    NativeRibbonExposure::Profile profile{};
    bool operator==(const NativeSprintRibbon&) const = default;
};

// Only the physics host's accepted sprint sequence can open an action window.
class NativeSprintRibbonPlayer
{
public:
    bool Bind(const SkinnedCharacter& rig,const NativeSprintRibbon& settings,std::uint64_t sequence)
    {
        Reset(sequence);
        profile_=settings.profile;
        return exposure_.Bind(rig,{settings.base.node,settings.base.offset},{settings.tip.node,settings.tip.offset});
    }

    bool Advance(double time,std::uint64_t sequence,bool publish_pose,
        std::span<const CharacterMatrix> pose,const CharacterMatrix& world)
    {
        if (!std::isfinite(time) || time<0 || (now_ && time<*now_)) return false;
        if (sequence<seen_) Reset(sequence);
        now_=time;
        bool opened=false;
        if (sequence>seen_)
        {
            seen_=sequence;
            exposure_.Reset(); // an accepted new action never joins an older strip
            opened=exposure_.BeginAction(time,profile_);
        }
        if (publish_pose) exposure_.Publish(time,pose,world);
        return opened;
    }

    void Reset(std::uint64_t sequence) { seen_=sequence; now_.reset(); exposure_.Reset(); }

    std::vector<NativeRibbonHistory::Vertex> Visible(double time)
    {
        if (!std::isfinite(time) || time<0 || (now_ && time<*now_)) return {};
        now_=time;
        return exposure_.Visible(time);
    }

private:
    NativeRibbonExposure exposure_;
    NativeRibbonExposure::Profile profile_{};
    std::uint64_t seen_{};
    std::optional<double> now_;
};
