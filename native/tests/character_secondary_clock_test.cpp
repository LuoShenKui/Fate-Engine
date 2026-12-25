#include "character_secondary_clock.h"

#include <array>
#include <iostream>
#include <limits>

int main()
{
    for (const auto frame_rate : {60,120,144})
    {
        CharacterSecondaryClock clock;
        int ticks=0;
        for (int frame=0;frame<frame_rate;++frame)
            if (!clock.Advance(1.0/frame_rate,[&](float fixed) {
                ++ticks;
                return fixed==static_cast<float>(CharacterSecondaryClock::StepSeconds);
            })) return 1;
        if (ticks!=60) return 2;
    }
    CharacterSecondaryClock clock;
    int ticks=0;
    const auto tick=[&](float){++ticks;return true;};
    for (int i=0;i<30;++i)
        if (!clock.Advance(1.0/240,tick) || !clock.Advance(7.0/240,tick)) return 3;
    if (ticks!=60 || !clock.Advance(1.0,tick) || ticks!=64 ||
        !clock.Advance(0.0,tick) || ticks!=64 ||
        clock.Advance(std::numeric_limits<double>::infinity(),tick) || ticks!=64) return 4;
    if (!clock.Advance(1.0/120,tick) || ticks!=64 ||
        clock.Advance(1.0/120,[](float){return false;}) ||
        !clock.Advance(1.0/120,tick) || ticks!=64) return 5;
    clock.Reset();
    if (!clock.Advance(1.0/120,tick) || ticks!=64) return 6;
    clock.Reset();
    std::array<float,2> at{};
    std::size_t count=0;
    if (!clock.AdvanceInterpolated(1.0/120,[&](float,float){return false;}) ||
        !clock.AdvanceInterpolated(1.0/30,[&](float,float fraction) {
            if (count>=at.size()) return false;
            at[count++]=fraction;
            return true;
        }) || count!=2 || std::abs(at[0]-.25F)>1e-5F || std::abs(at[1]-.75F)>1e-5F) return 7;
    std::cout<<"one second = 60 ticks at 60/120/144 display; jitter, pause, stall cap, abort and reset passed\n";
}
