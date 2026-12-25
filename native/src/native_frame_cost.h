#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

// Opt-in diagnostic only. BGFX timing belongs to a potentially delayed
// rendered frame, so report its own frame number, never relabel it as logic.
class NativeFrameCostTrace
{
public:
    using Clock=std::chrono::steady_clock;
    using Time=Clock::time_point;
    struct Sample
    {
        double frame_ms{},physics_ms{},prepare_ms{},submit_ms{},wait_ms{};
        double render_thread_ms{-1.},gpu_ms{-1.};
        std::uint32_t gpu_frame{},draws{},computes{},blits{};
        bool pose_publication{};
    };
    explicit NativeFrameCostTrace(bool enabled):enabled_(enabled)
    {
        if(enabled_) samples_.reserve(max_samples);
    }
    bool Enabled() const{return enabled_;}
    void BeginFrame(){if(enabled_){sample_={};frame_=Clock::now();}}
    Time Start() const{return enabled_?Clock::now():Time{};}
    void Physics(Time t){if(enabled_)sample_.physics_ms+=Ms(t);}
    void Prepare(Time t){if(enabled_)sample_.prepare_ms=Ms(t);}
    void Submit(Time t){if(enabled_)sample_.submit_ms=Ms(t);}
    void Wait(Time t){if(enabled_)sample_.wait_ms=Ms(t);}
    void Pose(bool v){if(enabled_)sample_.pose_publication=v;}
    template<class Stats>
    void Backend(const Stats* stats)
    {
        if(!enabled_ || !stats)return;
        sample_.draws=stats->numDraw;sample_.computes=stats->numCompute;sample_.blits=stats->numBlit;
        sample_.gpu_frame=stats->gpuFrameNum;
        sample_.render_thread_ms=Ticks(stats->cpuTimeBegin,stats->cpuTimeEnd,stats->cpuTimerFreq);
        sample_.gpu_ms=Ticks(stats->gpuTimeBegin,stats->gpuTimeEnd,stats->gpuTimerFreq);
    }
    void EndFrame()
    {
        if(!enabled_)return;
        sample_.frame_ms=Ms(frame_);
        if(samples_.size()<max_samples)samples_.push_back(sample_);
        else ++dropped_;
    }
    const std::vector<Sample>& Samples() const{return samples_;}
    std::size_t Dropped() const{return dropped_;}
    void Print(std::ostream& out) const
    {
        if(!enabled_)return;
        std::uint32_t last_gpu=0;bool had_gpu=false;
        std::vector<double> frame,physics,prepare,submit,wait,render,gpu;
        out<<"NativeFrameCostColumns,index,frame_ms,physics_ms,prepare_ms,submit_ms,frame_wait_ms,render_thread_ms,gpu_ms,gpu_frame,draws,computes,blits,pose_publication\n";
        for(std::size_t i=0;i<samples_.size();++i)
        {
            const auto& s=samples_[i];
            out<<"NativeFrameCost,"<<i<<','<<s.frame_ms<<','<<s.physics_ms<<','<<s.prepare_ms<<','<<s.submit_ms
                <<','<<s.wait_ms<<','<<s.render_thread_ms<<','<<s.gpu_ms<<','<<s.gpu_frame<<','<<s.draws<<','<<s.computes<<','<<s.blits<<','<<s.pose_publication<<'\n';
            if(i<30)continue; // Exclude initial pipeline warm-up, preserve rows above.
            frame.push_back(s.frame_ms);physics.push_back(s.physics_ms);prepare.push_back(s.prepare_ms);submit.push_back(s.submit_ms);wait.push_back(s.wait_ms);
            if(s.render_thread_ms>=0.)render.push_back(s.render_thread_ms);
            if(s.gpu_ms>=0. && (!had_gpu || s.gpu_frame!=last_gpu))
            {gpu.push_back(s.gpu_ms);last_gpu=s.gpu_frame;had_gpu=true;}
        }
        const auto report=[&](std::string_view name,std::vector<double>& values){
            std::ranges::sort(values);
            const auto percentile=[&](double q){return values.empty()?-1.:values[std::size_t(std::ceil(q*values.size()))-1];};
            out<<"NativeFrameCostSummary,"<<name<<','<<values.size()<<','<<percentile(.5)<<','<<percentile(.95)<<'\n';
        };
        report("frame_wall",frame);report("physics",physics);report("actor_prepare",prepare);report("render_submit",submit);
        report("frame_wait",wait);report("render_thread",render);report("gpu_delayed_unique",gpu);
        out<<"NativeFrameCostDropped,"<<dropped_<<'\n';
    }
private:
    static constexpr std::size_t max_samples=7200;
    static double Ms(Time start){return std::chrono::duration<double,std::milli>(Clock::now()-start).count();}
    static double Ticks(std::int64_t start,std::int64_t end,std::int64_t freq)
    {
        if(freq<=0 || end<=start || start<0)return -1.;
        return (static_cast<double>(end)-static_cast<double>(start))*1000./static_cast<double>(freq);
    }
    bool enabled_;
    std::size_t dropped_{};
    Time frame_{};
    Sample sample_{};
    std::vector<Sample> samples_;
};
