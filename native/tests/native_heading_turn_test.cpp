#include "native_heading_turn.h"
#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>
#define CHECK(condition) do { if(!(condition)) { std::cerr<<"heading turn check failed at line "<<__LINE__<<": "<<#condition<<'\n'; return EXIT_FAILURE; } } while(false)
int main()
{
    constexpr float pi=std::numbers::pi_v<float>;
    constexpr float rate=900.F;
    NativeHeadingTurn turn;
    turn.Reset(pi/2);
    const float target=3*pi/2;
    CHECK(turn.Step(target,0,rate) && turn.Yaw()==pi/2 && turn.Turning());
    for(int i=0;i<12;++i){
        const auto prev=turn.Yaw();
        CHECK(turn.Step(i==0?std::optional{target}:std::nullopt,1.F/60,rate));
        const auto delta=NativeHeadingTurn::ShortestDelta(prev,turn.Yaw());
        CHECK(delta>=-1e-6&&delta<=pi/12+1e-6);
    }
    CHECK(!turn.Turning()&&turn.Yaw()==target);
    // Real direction reversal remains on a consistent arc under different
    // render update rates, rather than choosing a random antipodal sign.
    std::array<float,3> middle{};
    int j=0;
    for(int hz:{60,120,144}){
        turn.Reset(pi/2);
        for(int i=0;i<(hz==144?14:hz/10);++i)
            CHECK(turn.Step(target,1.F/hz,rate));
        CHECK(turn.Step(std::nullopt,hz==144?(.1F-14.F/144):0.F,rate));
        middle[j++]=turn.Yaw();
        for(int i=0;i<hz;++i)CHECK(turn.Step(std::nullopt,1.F/hz,rate));
        CHECK(!turn.Turning()&&turn.Yaw()==target);
    }
    for(float x:middle)CHECK(std::abs(x-pi)<2e-6);
    turn.Reset(179*pi/180);
    CHECK(turn.Step(-179*pi/180,1.F/60,rate) && !turn.Turning());
    CHECK(std::abs(NativeHeadingTurn::ShortestDelta(179*pi/180,turn.Yaw())-2*pi/180)<1e-6);
    const auto previous=turn.Yaw();
    for(float bad:{-1.F,0.F,10000.F,std::numeric_limits<float>::infinity()})
        CHECK(!turn.Step(1.F,.01F,bad)&&turn.Yaw()==previous);
    CHECK(!turn.Step(std::numeric_limits<float>::quiet_NaN(),.01F,rate));
    CHECK(!turn.Step(1.F,-.01F,rate));
    turn.Reset(0.F);
    // While already moving toward a new target, reversing the target is a
    // bounded change, not a teleport or a queue of stale input.
    CHECK(turn.Step(pi/2,1.F/60,rate));
    const auto prior=turn.Yaw();
    CHECK(turn.Step(-pi/2,1.F/60,rate));
    CHECK(NativeHeadingTurn::ShortestDelta(prior,turn.Yaw())<0);
    std::cout<<"native heading turn preliminary CPU: shortest arc, 180 reversal, wrap, 60/120/144 Hz, retarget, zero-dt, invalid input passed\n";
}
