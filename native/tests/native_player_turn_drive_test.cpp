#include "native_player_turn_drive.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#define CHECK(condition) do {if(!(condition)){std::cerr<<"turn drive check failed "<<__LINE__<<": "<<#condition<<'\n';return EXIT_FAILURE;}}while(false)
int main()
{
    constexpr float pi=std::numbers::pi_v<float>;
    NativePlayerTurnDrive drive;
    CHECK(drive.Configure({900,90,15},0));
    float cumulative=0,prior=0,prior_yaw=0;
    for(int i=0;i<12;++i)
    {
        CHECK(drive.Step(0,-1,1.F/60,true,false));
        const auto s=drive.Sample();
        CHECK(std::abs(NativeHeadingTurn::ShortestDelta(prior_yaw,s.heading_yaw))<=pi/12+1e-6);
        if(i<6)CHECK(s.drive_scale<1e-8);
        CHECK(s.drive_scale>=prior-1e-6&&s.drive_scale<=1);
        if(i<10)CHECK(s.pivoting);
        if(i==11)CHECK(s.drive_scale==1&&!s.pivoting);
        cumulative+=s.drive_scale*3.F/60.F;prior=s.drive_scale;prior_yaw=s.heading_yaw;
    }
    CHECK(cumulative>0.F&&cumulative<.4F);
    for(int i=0;i<60;++i){CHECK(drive.Step(0,-1,1.F/60,true,false));CHECK(drive.Sample().drive_scale==1);}
    drive.Reset(0);
    CHECK(drive.Step(0,1,1.F/60,true,false)&&drive.Sample().drive_scale==1&&!drive.Sample().pivoting);
    CHECK(drive.Step(0,-1,1.F/60,true,true)&&drive.Sample().drive_scale==1&&!drive.Sample().pivoting);
    drive.Reset(0);
    CHECK(drive.Step(0,-1,1.F/60,false,false)&&drive.Sample().drive_scale==1&&!drive.Sample().pivoting);
    drive.Reset(0);
    CHECK(drive.Step(0,-1,1.F/60,true,false)&&drive.Sample().pivoting);
    CHECK(drive.Step(0,0,1.F/60,true,false)&&!drive.Sample().pivoting);
    CHECK(drive.Sample().heading_yaw>0);
    CHECK(drive.Step(0,1,1.F/60,true,false));
    CHECK(drive.Sample().drive_scale==1);
    drive.ResetSpawn();
    CHECK(drive.Sample().heading_yaw==0);
    CHECK(!drive.Configure({0,90,15},0));
    CHECK(!drive.Configure({900,200,15},0));
    CHECK(!drive.Configure({900,90,50},0));
    CHECK(!drive.Step(std::numeric_limits<float>::quiet_NaN(),0,1.F/60,true,false));
    std::cout<<"Turn drive: immediate bounded facing, monotonic acceleration, full aligned speed, action bypass, release/reset, invalid inputs. 12-tick displacement "<<cumulative<<" m\n";
}
