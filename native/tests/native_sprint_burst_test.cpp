#include "native_sprint_burst.h"

#include <iostream>
#include <limits>

int main()
{
    NativeSprintBurst sprint;
    sprint.Request();
    if (sprint.Step(true,true).began) return 1;
    if (sprint.Configure({0,6,4.F}) || sprint.Configure({3,6,std::numeric_limits<float>::infinity()}) ||
        !sprint.Configure({3,6,4.F})) return 2;
    sprint.Request();
    if (sprint.Step(false,true).began || sprint.Step(true,true).began) return 3;
    sprint.Request();
    if (sprint.Step(true,false).began || sprint.Step(true,true).began) return 4;
    sprint.Request();
    sprint.Request();
    const auto first=sprint.Step(true,true);
    if (!first.began || first.speed_mps!=4.F) return 5;
    sprint.Request();
    const auto second=sprint.Step(true,true),third=sprint.Step(true,true);
    if (second.began || third.began || second.speed_mps!=4.F || third.speed_mps!=4.F) return 6;
    for (int i=0;i<6;++i)
    {
        sprint.Request();
        if (sprint.Step(true,true).speed_mps!=0.F) return 7;
    }
    if (sprint.Step(true,true).began) return 8;
    sprint.Request();
    if (!sprint.Step(true,true).began || sprint.Step(true,false).speed_mps!=0.F ||
        sprint.Step(true,true).speed_mps!=0.F) return 9;
    sprint.Request();
    sprint.Reset();
    if (sprint.Step(true,true).began) return 10;
    sprint.Request();
    if (!sprint.Step(true,true).began || sprint.Step(false,true).speed_mps!=0.F) return 11;
    std::cout<<"Sprint intent: grounded/moving gate, 60 Hz burst/recovery, rejected edge consumption, immediate stop and checkpoint reset passed.\n";
}
