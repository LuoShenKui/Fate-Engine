#include "actor_hitstop.h"
#include "character_pose_exposure.h"

#include <array>
#include <cmath>
#include <iostream>
#include <limits>

int main()
{
    ActorHitstop pause;
    if (pause.Begin(0) || pause.Begin(ActorHitstop::max_ticks + 1)) return 1;
    if (!pause.Begin(5) || !pause.Advance(0.0).held ||
        !pause.Advance(std::numeric_limits<double>::quiet_NaN()).held ||
        !pause.Advance(-0.01).held || !pause.Advance(0.26).held) return 2;
    if (!pause.Begin(2)) return 3;
    const auto split = pause.Advance(6.0/60.0);
    if (split.held || std::abs(split.animation_delta - 1.0/60.0) > 1e-10) return 4;
    if (!pause.Begin(5)) return 5;
    pause.Reset();
    if (pause.Advance(1.0/60.0).held) return 6;

    for (int cadence : {0,12})
        for (int hz : {60,120,144})
        {
            ActorHitstop hold;
            CharacterPoseExposure exposure(cadence), reference(cadence);
            constexpr int cue_ticks = 5;
            std::array<bool,144> expected{};
            for (int i=0; i<hz; ++i) expected[i] = reference.PublishThisFrame(1.0/hz);
            double accumulated=0.0;
            int publications=0, holds=0;
            for (int i=0; i<hz; ++i)
            {
                if (i == hz/4 && !hold.Begin(cue_ticks)) return 7;
                const auto frame=hold.Advance(1.0/hz);
                accumulated += frame.animation_delta;
                const bool publish = !frame.held && exposure.PublishThisFrame(frame.animation_delta);
                if (i < hz/4 && publish != expected[i]) return 8;
                holds += frame.held;
                publications += publish;
            }
            const int expected_holds=cue_ticks*hz/60;
            if (holds!=expected_holds || std::abs(accumulated-(1.0-cue_ticks/60.0))>1e-10 ||
                (cadence==0 ? publications!=hz-expected_holds : publications!=11)) return 9;
        }

    std::cout << "Actor hitstop: bounded cues, overlap, pause, reset, partial release and 0/12 Hz at 60/120/144 Hz\n";
}
