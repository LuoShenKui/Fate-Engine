#pragma once
#include "native_heading_turn.h"

struct NativeTurnStepIntent
{
    float heading_yaw{},target_yaw{};
    bool pivoting{},input_active{};
};
// direction is the signed *world* yaw travel, not model-facing convention.
struct NativeTurnStepSample
{
    int direction{};
    float ratio{},weight{};
    bool operator==(const NativeTurnStepSample&)const=default;
};
class NativeTurnStepClock
{
public:
    void Reset(){active_=false;armed_=true;releasing_=false;elapsed_=release_elapsed_=release_weight_=target_=0;direction_=0;sample_={};}
    NativeTurnStepSample Sample()const{return sample_;}
    bool Advance(float dt,float duration,std::optional<NativeTurnStepIntent> intent,
        bool grounded,bool sprint_active,bool held)
    {
        if(!std::isfinite(dt)||dt<0||dt>.25F||!std::isfinite(duration)||duration<.15F||duration>.8F||
           (intent&&(!std::isfinite(intent->heading_yaw)||!std::isfinite(intent->target_yaw))))return false;
        if(held)return true;
        const bool compatible=intent&&intent->input_active&&grounded&&!sprint_active;
        if(!intent||!intent->pivoting)armed_=true;
        if(active_&&!releasing_&&(!compatible||
            std::abs(NativeHeadingTurn::ShortestDelta(target_,intent->target_yaw))>std::numbers::pi_v<double>/6.0))
        {
            releasing_=true;release_elapsed_=0;release_weight_=sample_.weight;
        }
        if(releasing_)
        {
            release_elapsed_+=dt;
            sample_.weight=release_weight_*std::max(0.F,1.F-release_elapsed_/.033333333F);
            if(sample_.weight<=0){active_=releasing_=false;sample_={};}
            return true;
        }
        if(!active_&&armed_&&compatible&&intent->pivoting)
        {
            const auto difference=NativeHeadingTurn::ShortestDelta(intent->heading_yaw,intent->target_yaw);
            if(std::abs(difference)>=std::numbers::pi_v<double>*2.0/3.0)
            {
                active_=true;armed_=false;elapsed_=0;
                direction_=difference>=0?1:-1;target_=intent->target_yaw;
            }
        }
        if(!active_){sample_={};return true;}
        elapsed_=std::min(duration,elapsed_+dt);
        const auto smooth=[](float t){t=std::clamp(t,0.F,1.F);return t*t*(3.F-2.F*t);};
        sample_={direction_,std::clamp(elapsed_/duration,0.F,1.F),
            std::min(smooth(elapsed_/(1.F/30.F)),smooth((duration-elapsed_)/(.05F)))};
        if(elapsed_>=duration){active_=false;sample_={};}
        return true;
    }
private:
    bool active_{},armed_=true,releasing_{};
    float elapsed_{},release_elapsed_{},release_weight_{},target_{};
    int direction_{};
    NativeTurnStepSample sample_{};
};
