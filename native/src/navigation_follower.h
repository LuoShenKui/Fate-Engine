#pragma once

#include "navigation_mesh.h"
#include <algorithm>
#include <cmath>
#include <utility>

class NavigationFollower
{
public:
    using Point = NavigationMesh::Point;

    bool Plan(const NavigationMesh& mesh, const Point& start, const Point& goal)
    {
        route_ = mesh.FindPath(start,goal);
        next_ = 0;
        if (route_.empty() || Distance(route_.front(),start) > 0.23F ||
            Distance(route_.back(),goal) > 0.23F)
        {
            route_.clear();
            return false;
        }
        return true;
    }

    Point Start() const { return route_.front(); }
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
    static float Distance(const Point& a,const Point& b)
    {
        return std::hypot(a[0]-b[0],a[2]-b[2]);
    }
    std::vector<Point> route_;
    std::size_t next_ = 0;
};
