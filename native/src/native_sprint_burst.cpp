#include "native_sprint_burst.h"

#include <cmath>
#include <utility>

bool NativeSprintBurst::Configure(const NativeSprintProfile& profile)
{
    if (profile.active_ticks<2 || profile.active_ticks>24 || profile.recovery_ticks<6 ||
        profile.recovery_ticks>180 || !std::isfinite(profile.speed_mps) ||
        profile.speed_mps<2.21F || profile.speed_mps>9.F)
        return false;
    Reset();
    profile_=profile;
    enabled_=true;
    return true;
}

NativeSprintBurst::Tick NativeSprintBurst::Step(bool grounded,bool moving)
{
    if (!enabled_) return {};
    const bool requested=std::exchange(pending_,false);
    if (recovery_)
    {
        --recovery_;
        return {};
    }
    if (!grounded || !moving)
    {
        if (remaining_)
        {
            remaining_=0;
            recovery_=profile_.recovery_ticks;
        }
        return {};
    }
    const bool began=requested && remaining_==0;
    if (began) remaining_=profile_.active_ticks;
    if (!remaining_) return {};
    if (--remaining_==0) recovery_=profile_.recovery_ticks;
    return {began,profile_.speed_mps};
}

void NativeSprintBurst::Reset()
{
    pending_=false;
    remaining_=recovery_=0;
}
