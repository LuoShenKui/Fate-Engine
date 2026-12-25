#include "native_practice_contact.h"
#include "actor_hitstop.h"

#include <cstdlib>
#include <limits>

int main()
{
    constexpr std::array<float,3> origin{0,1,0};
    constexpr std::array<float,2> facing{0,1};
    constexpr NativePracticeTarget front{42,{0,1,1}};
    const auto clear=[](auto,auto) { return false; };
    NativePracticeContact contact;
    const auto step=[&](std::uint64_t frame,bool down,NativePracticeTarget target=NativePracticeTarget{42,{0,1,1}}) {
        return contact.Advance(frame,down,origin,facing,target,clear);
    };
    const auto event=step(0,true);
    if (!event || event->target_id!=42 || event->simulation_tick!=0) return 1;
    if (step(0,false) || step(1,true) || step(2,false) || step(3,true) || step(18,true)) return 2;
    if (step(19,false) || !step(20,true)) return 3;

    const float inf=std::numeric_limits<float>::infinity();
    for (auto miss : {NativePracticeTarget{0,{0,1,1}},
                      NativePracticeTarget{42,{0,1,2}},
                      NativePracticeTarget{42,{0,3,1}},
                      NativePracticeTarget{42,{0,1,-1}},
                      NativePracticeTarget{42,{1,1,0}},
                      NativePracticeTarget{42,{0,1,0}},
                      NativePracticeTarget{42,{0,inf,1}}})
    {
        contact.Reset();
        if (step(1,true,miss) || step(2,false) || step(3,true)) return 4;
    }
    contact.Reset();
    bool ray_checked=false;
    if (contact.Advance(4,true,origin,facing,front,[&](auto from,auto to) {
            ray_checked=from==origin && to==front.center;
            return true;
        }) || !ray_checked) return 5;
    contact.Reset();
    if (contact.Advance(4,true,origin,{0,0},front,clear)) return 6;
    contact.Reset(true);
    if (step(10,true) || step(11,false) || !step(12,true)) return 7;

    // Vary only whether presentation consumes the same gameplay cues.
    struct Trace { unsigned impact_count{}, held_frames{}, logic_ticks{}; std::uint64_t event_tick_sum{}; };
    const auto replay=[&](bool show_hold) {
        Trace trace;
        contact.Reset();
        ActorHitstop hold;
        for (unsigned i=0;i<60;++i)
        {
            ++trace.logic_ticks;
            if (const auto cue=step(i,i==2 || i==3 || i==25,i==25 ? NativePracticeTarget{42,{0,1,-1}} : front))
            {
                ++trace.impact_count;
                trace.event_tick_sum+=cue->simulation_tick;
                if (show_hold && !hold.Begin(6)) std::abort();
            }
            trace.held_frames+=hold.Advance(1./60.).held;
        }
        return trace;
    };
    const auto a=replay(false),b=replay(true);
    if (a.impact_count!=1 || b.impact_count!=1 || a.event_tick_sum!=2 || b.event_tick_sum!=2 ||
        a.logic_ticks!=60 || b.logic_ticks!=60 || a.held_frames!=0 || b.held_frames!=6) return 8;
}
