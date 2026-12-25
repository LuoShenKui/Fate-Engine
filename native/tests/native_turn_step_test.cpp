#include "native_turn_step.h"
#include <iostream>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){std::cerr<<"turn step check "<<__LINE__<<": "<<#x<<'\n';return EXIT_FAILURE;}}while(false)
int main()
{
    constexpr float pi=std::numbers::pi_v<float>,dt=1.F/60,duration=.4F;
    for(int sign:{-1,1})
    {
        NativeTurnStepClock clock;
        for(int i=0;i<24;++i)
        {
            const float h=sign*std::min(pi,(i+1)*pi/12);
            const NativeTurnStepIntent intent{h,sign*pi,i<11,true};
            CHECK(clock.Advance(dt,duration,intent,true,false,false));
            const auto s=clock.Sample();
            if(i==0)CHECK(s.direction==sign&&s.weight>0&&s.weight<1);
            if(i>=1&&i<20)CHECK(s.direction==sign&&s.weight>.99F);
            if(i==23)CHECK(s.weight<1e-5F);
        }
        CHECK(clock.Advance(dt,duration,NativeTurnStepIntent{sign*pi,sign*pi,false,true},true,false,false));
        CHECK(clock.Sample().weight==0);
    }
    NativeTurnStepClock clock;
    CHECK(clock.Advance(dt,duration,NativeTurnStepIntent{0,pi/2,true,true},true,false,false));
    CHECK(clock.Sample().weight==0); // do not impose a 180-degree clip on a minor turn
    CHECK(clock.Advance(dt,duration,NativeTurnStepIntent{0,pi,true,true},true,false,false));
    const auto early=clock.Sample();CHECK(early.weight>0);
    CHECK(clock.Advance(dt,duration,NativeTurnStepIntent{0,pi,true,true},true,false,true));
    CHECK(clock.Sample()==early);
    CHECK(clock.Advance(dt,duration,NativeTurnStepIntent{0,pi,true,false},true,false,false));CHECK(clock.Sample().weight<early.weight);
    CHECK(clock.Advance(dt,duration,NativeTurnStepIntent{0,pi,true,false},true,false,false));CHECK(clock.Sample().weight==0);
    clock.Reset();
    CHECK(clock.Advance(dt,duration,NativeTurnStepIntent{0,pi,true,true},true,true,false));CHECK(clock.Sample().weight==0);
    CHECK(clock.Advance(dt,duration,NativeTurnStepIntent{0,pi,true,true},false,false,false));CHECK(clock.Sample().weight==0);
    CHECK(!clock.Advance(-dt,duration,{},true,false,false));
    std::cout<<"Turn step: two signed clips, 24-tick one-shot incl running tail, 90-degree bypass, held clock, release, jump/sprint cancellation.\n";
}
