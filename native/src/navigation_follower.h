#pragma once

#include "navigation_mesh.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <span>
#include <limits>
#include <numbers>

class NavigationFollower
{
public:
    using Point = NavigationMesh::Point;
    struct ObstacleRect { float min_x,max_x,min_z,max_z; };

    bool Plan(const NavigationMesh& mesh, const Point& start, const Point& goal)
    {
        route_ = mesh.FindAuthoredRoute(start,goal);
        next_ = 0;
        return !route_.empty();
    }

    Point Start() const { return route_.front(); }
    const std::vector<Point>& Waypoints()const{return route_;}
    // Verified local route around an actually obstructing stationary actor:
    // no teleport, each segment uses Recast and clears the combined
    // capsule radius. Jolt remains the authority at live door contacts. If no valid alternative exists,
    // leave the original authored route untouched and wait.
    bool DetourAround(const NavigationMesh& mesh,const Point& actual,const Point& obstacle,std::span<const ObstacleRect> doors={})
    {
        if(Arrived()||route_.empty()||next_>=route_.size()||std::abs(actual[1]-obstacle[1])>.45F)return false;
        const auto final=route_.back();
        if(!doors.empty())return DetourWithDoors(mesh,actual,obstacle,final,doors);
        const float dx=obstacle[0]-actual[0],dz=obstacle[2]-actual[2],length=std::hypot(dx,dz);
        if(length<.01F)return false;
        const float fx=dx/length,fz=dz/length;
        const float lateral_x=-fz,lateral_z=fx;
        constexpr float offset=.92F,clearance=.58F;
        // A capsule resting against another collider may have been moved a
        // few centimeters from the nearest navigable polygon. First retreat
        // from the actual contact normal instead of steering straight toward
        // that projected start (which can be trapped against a door/actor).
        const Point retreat{actual[0]-fx*.38F,actual[1],actual[2]-fz*.38F};
        const auto segment_distance=[&](const Point& a,const Point& b){
            const float vx=b[0]-a[0],vz=b[2]-a[2],den=vx*vx+vz*vz;
            const float t=den>1e-8F?std::clamp(((obstacle[0]-a[0])*vx+(obstacle[2]-a[2])*vz)/den,0.F,1.F):0.F;
            return std::hypot(a[0]+t*vx-obstacle[0],a[2]+t*vz-obstacle[2]);
        };
        std::vector<Point> chosen;
        float best=1.e9F;
        for(float side:{1.F,-1.F})
        {
            const Point shoulder{obstacle[0]+side*lateral_x*offset-fx*offset*.55F,actual[1],
                obstacle[2]+side*lateral_z*offset-fz*offset*.55F};
            const Point exit{obstacle[0]+side*lateral_x*offset+fx*offset,actual[1],
                obstacle[2]+side*lateral_z*offset+fz*offset};
            std::vector<Point> candidate;
            auto append=[&](const Point& from,const Point& to){
                auto part=mesh.FindAuthoredRoute(from,to);
                if(part.empty()||std::abs(part.front()[1]-from[1])>.3F||std::abs(part.back()[1]-to[1])>.3F)return false;
                if(candidate.empty())
                {
                    // FindAuthoredRoute already bounds the projection to
                    // 0.23m. Do not turn that synthetic projected start
                    // into a movement target for an already-positioned actor.
                    if(part.size()<2)return false;
                    candidate.insert(candidate.end(),part.begin()+1,part.end());
                }
                else candidate.insert(candidate.end(),part.begin(),part.end());
                return true;
            };
            if(!append(actual,retreat))continue;
            if(!append(candidate.back(),shoulder))continue;
            const auto first=candidate.back();
            if(!append(first,exit))continue;
            const auto second=candidate.back();
            if(!append(second,final))continue;
            float total=0.F;bool clear=true;
            Point last=actual;
            for(const auto& p:candidate)
            {
                // Existing initial contact may be exactly at the hard
                // clearance; never accept a shortcut through the obstacle.
                if(std::abs(last[1]-obstacle[1])<.55F&&std::abs(p[1]-obstacle[1])<.55F&&segment_distance(last,p)<clearance)
                    {clear=false;break;}
                total+=Distance(last,p);last=p;
            }
            if(clear&&total<best){best=total;chosen=std::move(candidate);}
        }
        if(chosen.empty())return false;
        route_=std::move(chosen);next_=0;
        return true;
    }
    bool Arrived() const { return !route_.empty() && next_ >= route_.size(); }
    Point DesiredVelocity(const Point& actual, float seconds, float speed)
    {
        while (next_ < route_.size() && Distance(actual,route_[next_]) < 0.065F &&
            std::abs(actual[1]-route_[next_][1]) < 0.3F) ++next_;
        if (next_ >= route_.size() || !(seconds > 0)) return {};
        const auto& goal = route_[next_];
        const float dx = goal[0]-actual[0], dz = goal[2]-actual[2];
        const auto distance = std::hypot(dx,dz);
        if (distance < 1e-5F) return {};
        const auto magnitude = std::min(speed,distance/seconds);
        return {dx*magnitude/distance,0.F,dz*magnitude/distance};
    }

private:
    // Bounded local visibility graph: each candidate edge is checked against
    // the static Recast mesh, the stationary capsule and live door bounds.
    // Replanning is transactional: only publish a complete viable route.
    bool DetourWithDoors(const NavigationMesh& mesh,const Point& actual,const Point& actor,
        const Point& final,std::span<const ObstacleRect> doors)
    {
        constexpr float clearance=.58F;
        const auto inside=[](const Point& p,const ObstacleRect& r){
            return p[0]>=r.min_x&&p[0]<=r.max_x&&p[2]>=r.min_z&&p[2]<=r.max_z;
        };
        const auto segment_rect=[&](const Point& a,const Point& b,const ObstacleRect& r,bool initial){
            if(initial&&inside(a,r)&&!inside(b,r)) {
                // An already-contacting capsule can be in the padded
                // AABB shell even though Jolt has no overlap. Permit one
                // recovery edge out of that shell; actual Jolt collision
                // still clips the desired motion, including corner sliding.
                // Never plan such an edge from inside the physical volume.
                const float d[]={a[0]-r.min_x,r.max_x-a[0],a[2]-r.min_z,r.max_z-a[2]};
                const float nearest=*std::min_element(d,d+4);
                if(nearest<=.08F)return false;
            }
            float lo=0.F,hi=1.F;
            for(int axis:{0,2}) {
                const float delta=b[axis]-a[axis],mn=axis==0?r.min_x:r.min_z,mx=axis==0?r.max_x:r.max_z;
                if(std::abs(delta)<1e-7F){if(a[axis]<mn||a[axis]>mx)return false;continue;}
                float first=(mn-a[axis])/delta,second=(mx-a[axis])/delta;
                if(first>second)std::swap(first,second);
                lo=std::max(lo,first);hi=std::min(hi,second);
                if(lo>hi)return false;
            }
            return true;
        };
        const auto clear=[&](const Point& a,const Point& b,bool initial){
            if(std::abs(a[1]-actor[1])<.55F&&std::abs(b[1]-actor[1])<.55F) {
                const float vx=b[0]-a[0],vz=b[2]-a[2],den=vx*vx+vz*vz;
                const float t=den>1e-8F?std::clamp(((actor[0]-a[0])*vx+(actor[2]-a[2])*vz)/den,0.F,1.F):0.F;
                if(std::hypot(a[0]+t*vx-actor[0],a[2]+t*vz-actor[2])<clearance)return false;
            }
            for(const auto& r:doors)if(segment_rect(a,b,r,initial))return false;
            return true;
        };
        std::vector<Point> nodes{actual,final};
        const auto add=[&](Point p){
            const auto route=mesh.FindAuthoredRoute(p,p);
            if(route.empty()||std::abs(route.back()[1]-p[1])>.3F)return;
            p=route.back();
            if(Distance(p,actor)<clearance+.03F)return;
            for(const auto& r:doors)if(inside(p,r))return;
            for(const auto& old:nodes)if(Distance(p,old)<.06F)return;
            nodes.push_back(p);
        };
        for(float radius:{1.F,2.F,3.5F,5.F})for(int i=0;i<12;++i) {
            const float theta=2.F*std::numbers::pi_v<float>*i/12.F;
            add({actor[0]+radius*std::cos(theta),actual[1],actor[2]+radius*std::sin(theta)});
        }
        for(const auto& r:doors)
            for(float x:{r.min_x-.15F,r.max_x+.15F})
                for(float z:{r.min_z-.15F,r.max_z+.15F,actual[2]})add({x,actual[1],z});
        const auto n=nodes.size();
        const float infinity=std::numeric_limits<float>::infinity();
        std::vector<float> cost(n,infinity);
        std::vector<bool> done(n,false);
        std::vector<std::vector<Point>> paths(n);
        cost[0]=0.F;
        for(std::size_t iter=0;iter<n;iter++) {
            std::size_t u=n;
            for(std::size_t i=0;i<n;i++)if(!done[i]&&(u==n||cost[i]<cost[u]))u=i;
            if(u==n||!std::isfinite(cost[u]))break;
            if(u==1){route_=std::move(paths[1]);next_=0;return !route_.empty();}
            done[u]=true;
            for(std::size_t v=1;v<n;v++)if(!done[v]&&v!=u){
                auto part=mesh.FindAuthoredRoute(nodes[u],nodes[v]);
                if(part.size()<2||std::abs(part.front()[1]-nodes[u][1])>.3F||
                    std::abs(part.back()[1]-nodes[v][1])>.3F||Distance(part.back(),nodes[v])>.065F)continue;
                float len=0.F;bool valid=true;Point last=nodes[u];
                for(std::size_t i=1;i<part.size();++i) {
                    if(!clear(last,part[i],u==0&&i==1)){valid=false;break;}
                    len+=Distance(last,part[i]);last=part[i];
                }
                if(valid&&cost[u]+len<cost[v]) {
                    cost[v]=cost[u]+len;paths[v]=paths[u];
                    paths[v].insert(paths[v].end(),part.begin()+1,part.end());
                }
            }
        }
        return false;
    }
    static float Distance(const Point& a,const Point& b)
    {
        return std::hypot(a[0]-b[0],a[2]-b[2]);
    }
    std::vector<Point> route_;
    std::size_t next_ = 0;
};
