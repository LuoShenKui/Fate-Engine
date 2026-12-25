#include "native_frame_cost.h"
#include <cmath>
#include <iostream>
#include <sstream>
#include <stdexcept>
namespace
{
struct FakeStats
{
    std::uint32_t numDraw=17,numCompute=2,numBlit=1,gpuFrameNum=0;
    std::int64_t cpuTimeBegin=10,cpuTimeEnd=14,cpuTimerFreq=1000;
    std::int64_t gpuTimeBegin=20,gpuTimeEnd=27,gpuTimerFreq=1000;
};
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
}
int main()
{
    try
    {
        NativeFrameCostTrace off(false);off.BeginFrame();off.EndFrame();std::ostringstream empty;off.Print(empty);
        check(off.Samples().empty() && empty.str().empty(),"disabled trace must be inert");
        NativeFrameCostTrace on(true);FakeStats stats;
        for(unsigned i=0;i<35;++i)
        {
            on.BeginFrame();const auto t=on.Start();on.Physics(t);on.Prepare(t);on.Submit(t);on.Wait(t);on.Pose(i%5==0);
            stats.gpuFrameNum=i/2;
            if(i==34)stats.gpuTimerFreq=0;
            on.Backend(&stats);on.EndFrame();
        }
        const auto& rows=on.Samples();
        check(rows.size()==35 && rows[0].pose_publication && !rows[1].pose_publication,"trace lost frame or pose");
        check(rows[0].draws==17 && rows[0].render_thread_ms==4. && rows[0].gpu_ms==7.,"incorrect units");
        check(rows.back().gpu_ms==-1.,"invalid GPU timing must remain unknown");
        std::ostringstream out;on.Print(out);const auto log=out.str();
        check(log.find("NativeFrameCostSummary,frame_wall,5,")!=std::string::npos,"warmup was not excluded");
        check(log.find("NativeFrameCostSummary,gpu_delayed_unique,2,7,7")!=std::string::npos,"repeated delayed GPU timestamp counted twice");
        check(log.find("NativeFrameCostDropped,0")!=std::string::npos,"unexpected dropped frames");
        std::cout<<"Opt-in frame cost, unknown timer, warmup and delayed GPU dedup passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
