#pragma once

#include <algorithm>
#include <cmath>

// Dedicated secondary simulation clock. It never ticks the input, camera or
// render exposure clocks. The supplied callback owns an exact animation sample.
class CharacterSecondaryClock
{
public:
    static constexpr double StepSeconds=1.0/60.0;
    static constexpr int MaxSteps=4;
    void Reset() { remainder_=0; }
    // Read-only prediction of the same bounded fixed-step callback; a
    // render-frame rate switch must not publish a motion that has not
    // advanced its shared skeleton/secondary pose yet.
    bool WillStep(double dt)const
    {
        return std::isfinite(dt)&&dt>0.&&
            remainder_+std::min(dt,MaxSteps*StepSeconds)+1.e-8>=StepSeconds;
    }

    // Exact read-only count, using the same bounded span and tolerance as
    // AdvanceInterpolated; no extra pose can publish when no tick is due.
    unsigned StepsDue(double dt)const
    {
        if(!std::isfinite(dt)||dt<=0.)return 0;
        double remaining=remainder_+std::min(dt,MaxSteps*StepSeconds);
        unsigned count=0;
        while(count<MaxSteps&&remaining+1.e-8>=StepSeconds)
        {++count;remaining=std::max(0.0,remaining-StepSeconds);}
        return count;
    }

    bool Advance(double dt,auto&& step)
    {
        return AdvanceInterpolated(dt,[&](float fixed,float){return step(fixed);});
    }

    bool AdvanceInterpolated(double dt,auto&& step)
    {
        if (!std::isfinite(dt) || dt<0.0) return false;
        if (dt==0.0) return true;
        const auto span=std::min(dt,MaxSteps*StepSeconds);
        const auto first=std::max(0.0,StepSeconds-remainder_);
        remainder_+=span;
        constexpr double tolerance=1e-8;
        for (int n=0;n<MaxSteps && remainder_+tolerance>=StepSeconds;++n)
        {
            const auto fraction=static_cast<float>(std::clamp((first+n*StepSeconds)/span,0.0,1.0));
            if (!step(static_cast<float>(StepSeconds),fraction)) { Reset(); return false; }
            remainder_=std::max(0.0,remainder_-StepSeconds);
        }
        return true;
    }

private:
    double remainder_{};
};
