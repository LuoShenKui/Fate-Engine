#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

// World-space history fed only by a published actor pose. Submitting an
// unchanged camera or holding the pose must not append samples.
class NativeRibbonHistory
{
public:
    using Point=std::array<float,3>;
    struct Edge { Point a{},b{}; };
    static constexpr std::size_t max_vertices=64;
    struct Vertex { Point position{}; float along{},across{},opacity{}; };

    bool Begin(double now,float lifetime,float max_jump)
    {
        Reset();
        if (!std::isfinite(now) || !std::isfinite(lifetime) || lifetime<.025F || lifetime>.6F ||
            !std::isfinite(max_jump) || max_jump<.05F || max_jump>5.F) return false;
        active_=true;
        clock_=now;
        lifetime_=lifetime;
        max_jump_=max_jump;
        return true;
    }

    bool Publish(double now,const Edge& edge)
    {
        if (!active_ || !std::isfinite(now) || now<clock_ || !Finite(edge.a) ||
            !Finite(edge.b) || Distance(edge.a,edge.b)<.005) return false;
        clock_=now;
        Expire(now);
        if (!samples_.empty())
        {
            const auto& prior=samples_.back();
            if (now<=prior.time) return false;
            const auto travel=std::max(Distance(edge.a,prior.edge.a),Distance(edge.b,prior.edge.b));
            if (travel<.001) return false;
            // Do not stretch across a discontinuity. Restart the strip there.
            if (travel>max_jump_) samples_.clear();
        }
        if (samples_.size()==limit) samples_.erase(samples_.begin());
        samples_.push_back({now,edge});
        return true;
    }

    // Close the action window while letting the existing strip tail fade.
    void End() { active_=false; }
    void Reset() { samples_.clear(); active_=false; }

    std::vector<Vertex> Build(double now)
    {
        if (!std::isfinite(now) || now<clock_) return {};
        clock_=now;
        Expire(now);
        if (samples_.size()<2) return {};
        std::vector<Vertex> strip;
        strip.reserve(2*samples_.size());
        for (const auto& sample:samples_)
        {
            const auto age=static_cast<float>(std::clamp((now-sample.time)/lifetime_,0.0,1.0));
            strip.push_back({sample.edge.a,age,0.F,1.F-age});
            strip.push_back({sample.edge.b,age,1.F,1.F-age});
        }
        return strip;
    }

private:
    struct Sample { double time{}; Edge edge; };
    static constexpr std::size_t limit=max_vertices/2;
    static bool Finite(const Point& point)
    {
        return std::ranges::all_of(point,[](float x) { return std::isfinite(x); });
    }
    static double Distance(const Point& a,const Point& b)
    {
        return std::hypot(double(a[0])-b[0],double(a[1])-b[1],double(a[2])-b[2]);
    }
    void Expire(double now)
    {
        const auto old=std::ranges::find_if(samples_,[&](const auto& sample) {
            return now-sample.time<lifetime_;
        });
        samples_.erase(samples_.begin(),old);
    }

    std::vector<Sample> samples_;
    double clock_{};
    double lifetime_{};
    float max_jump_{};
    bool active_{};
};
