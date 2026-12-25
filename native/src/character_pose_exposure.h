#pragma once

#include "native_support_foot.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

// Optional extra display sample: only in established ordinary Move and clear
// of both authored support regions, including a forward phase guard. This
// never mutates the base clock or the support windows.
inline bool CanRefineUnplantedMovePose(float phase,float weight,float advance_seconds,
    const std::array<SupportWindow,2>& windows,float max_cycles_per_second)
{
    if(!std::isfinite(phase)||phase<0.F||phase>=1.F||!std::isfinite(weight)||weight<.95F||weight>1.F||
        !std::isfinite(advance_seconds)||advance_seconds<=0.F||advance_seconds>1.F/45.F||
        !std::isfinite(max_cycles_per_second)||max_cycles_per_second<=0.F||max_cycles_per_second>3.F)return false;
    const auto wrap=[](float t){return t-std::floor(t);};
    for(const auto& window:windows)
    {
        if(!std::isfinite(window.begin)||!std::isfinite(window.end)||!std::isfinite(window.fade)||
            window.begin<0.F||window.begin>=1.F||window.end<0.F||window.end>=1.F)return false;
        const float stance_length=wrap(window.end-window.begin);
        if(!(window.fade>0.F&&window.fade<=stance_length*.5F))return false;
        const float entry=wrap(phase-window.begin),release=wrap(phase-window.end);
        const float forward=max_cycles_per_second*advance_seconds+window.fade;
        if(entry<stance_length+window.fade||entry>1.F-forward||
            release<window.fade||release>1.F-forward)return false;
    }
    return true;
}

// Brief shared display refinement while locomotion blends into idle. Neither
// the ordinary 12Hz base clock nor simulation is advanced twice. No new
// exposures once the moving/sprint blend falls to 5% or below.
inline bool CanRefineStopTransition(float move_weight,float sprint_weight,float advance_seconds)
{
    return std::isfinite(move_weight)&&std::isfinite(sprint_weight)&&
        move_weight>=0.F&&sprint_weight>=0.F&&move_weight<=1.F&&sprint_weight<=1.F&&
        move_weight+sprint_weight<=1.00001F&&move_weight+sprint_weight>.05F&&
        std::isfinite(advance_seconds)&&advance_seconds>0.F&&advance_seconds<=1.F/45.F;
}

// A reviewed authored biped locomotion can request two additional shared
// display windows in its steady gait and optionally refine the entry blend.
// Both are presentation-only: the original base clock and solver stay intact.
struct MoveExposureRefinement
{
    bool startup=false;
    std::optional<std::array<std::array<float,2>,2>> settled_windows;
    bool Enabled() const {return startup||settled_windows.has_value();}
    bool operator==(const MoveExposureRefinement&) const = default;
};
inline bool ValidMoveExposureRefinement(const MoveExposureRefinement& profile)
{
    if(!profile.settled_windows)return true;
    const auto& w=*profile.settled_windows;
    for(const auto& range:w)
        if(!std::isfinite(range[0])||!std::isfinite(range[1])||range[0]<0.F||
            range[1]>1.F||range[1]<=range[0]||range[1]-range[0]>.25F)return false;
    return w[0][1]<w[1][0];
}
inline bool CanRefineSettledMove(float phase,float weight,float advance_seconds,const MoveExposureRefinement& profile)
{
    if(!profile.settled_windows||!ValidMoveExposureRefinement(profile)||!std::isfinite(phase)||
        phase<0.F||phase>=1.F||!std::isfinite(weight)||weight<.99995F||weight>1.F||
        !std::isfinite(advance_seconds)||advance_seconds<=0.F||advance_seconds>1.F/45.F)return false;
    for(const auto& range:*profile.settled_windows)
        if(phase>=range[0]&&phase<=range[1])return true;
    return false;
}
inline bool CanRefineStartupMove(float move_weight,const std::array<float,4>& weights,float advance_seconds,float blend_seconds)
{
    if(!std::isfinite(move_weight)||move_weight<=0.F||move_weight>=.95F||
        !std::isfinite(advance_seconds)||advance_seconds<=0.F||advance_seconds>1.F/45.F||
        !std::isfinite(blend_seconds)||blend_seconds<=0.F)return false;
    for(float w:weights)if(!std::isfinite(w)||w<0.F||w>1.F)return false;
    if(weights[0]+weights[2]+weights[3]<=.05F)return false;
    const float step=std::clamp(advance_seconds/blend_seconds,0.F,1.F);
    return move_weight+(1.F-move_weight)*step<.95F;
}

// Presentation clock only. It never schedules simulation, camera, or root
// movement. Missing an exposure does not accumulate catch-up skinning work.
class CharacterPoseExposure
{
public:
    static constexpr std::array Rates{0,8,12,24,30};
    static constexpr bool Accepts(int hz)
    {
        for (const auto rate:Rates) if (rate==hz) return true;
        return false;
    }
    explicit CharacterPoseExposure(int hz) : hz_(Accepts(hz) ? hz : 0) {}

    // State-specific cadence is opt-in. A rate transition publishes the
    // new state immediately, then starts a clean local exposure phase.
    // Invalid input leaves the existing clock entirely unchanged.
    bool PublishThisFrame(double dt,int requested_hz)
    {
        if(!Accepts(requested_hz)||!std::isfinite(dt)||dt<0.0||dt>0.25)return false;
        if(requested_hz!=hz_)
        {
            hz_=requested_hz;time_=0.;exposure_=0;published_=false;
        }
        return PublishThisFrame(dt);
    }
    int ActiveRate()const{return hz_;}

    bool PublishThisFrame(double dt)
    {
        if (!std::isfinite(dt) || dt<0.0 || dt>0.25) return false;
        const auto index=hz_ ? static_cast<std::uint64_t>(time_*hz_+1e-6) : 0U;
        const bool changed=!published_ || index!=exposure_;
        exposure_=index;
        published_=true;
        time_+=dt;
        return hz_==0 || changed;
    }

private:
    int hz_;
    double time_=0.0;
    std::uint64_t exposure_=0;
    bool published_=false;
};
