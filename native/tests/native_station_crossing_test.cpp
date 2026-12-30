#include "native_project.h"
#include "navigation_mesh.h"
#include "physics_world.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace
{
using Point=NavigationMesh::Point;
constexpr Point road{12.F,-.15F,0.F};
constexpr float curb_top=.049F;

void Require(bool success,const char* message)
{
    if (!success) throw std::runtime_error(message);
}

float Distance(const Point& a,const Point& b)
{
    return std::hypot(a[0]-b[0],a[2]-b[2]);
}

bool Step(PhysicsWorld& world)
{
    return world.Advance(PhysicsWorld::fixed_step);
}

struct RouteResult
{
    bool completed{};
    bool ever_plaza{};
    int steps{};
    int airborne{};
    float minimum_y{1.F};
    float maximum_y{-1.F};
    bool operator==(const RouteResult&) const = default;
};

RouteResult WalkRoute(const SceneGeometry& geometry,const std::array<Point,6>& route,const Point& origin=road)
{
    PhysicsWorld world;
    Require(world.AddPlayer(geometry,origin),"Import Jolt geometry and player");
    for (int i=0;i<24;++i) Require(Step(world),"Initial Jolt step");
    Require(world.ReadPlayerMotion().grounded,"Route begins on the original road");
    RouteResult stats;
    for (auto target : route)
    {
        bool arrived=false;
        for (int i=0;i<240;++i)
        {
            const auto feet=world.PlayerFeet();
            const auto span=Distance(feet,target);
            if (span<.075F)
            {
                arrived=true;
                world.SetPlayerInput(0,0,false);
                for (int k=0;k<8;++k) Require(Step(world),"Waypoint hold");
                const auto y=world.PlayerFeet()[1];
                if (std::abs(y-target[1])>.055F || !world.ReadPlayerMotion().grounded) return stats;
                if (target[1]>.02F) stats.ever_plaza=true;
                break;
            }
            world.SetPlayerInput((target[0]-feet[0])/span,(target[2]-feet[2])/span,false);
            Require(Step(world),"Walk at fixed 60 Hz");
            const auto after=world.PlayerFeet();
            ++stats.steps;
            if (!world.ReadPlayerMotion().grounded) ++stats.airborne;
            stats.minimum_y=std::min(stats.minimum_y,after[1]);
            stats.maximum_y=std::max(stats.maximum_y,after[1]);
            if (after[1]<-.5F) return stats;
        }
        if (!arrived) return stats;
    }
    stats.completed=true;
    return stats;
}

std::array<Point,6> Crossings(float side)
{
    return {{{15.25F,-.15F,0.F},{15.25F,-.15F,side*3.45F},
         {17.68F,curb_top,side*3.45F},{15.25F,-.15F,side*3.45F},
         {15.25F,-.15F,0.F},road}};
}

std::array<Point,6> GardenCrossings(float side,const Point& origin)
{
    return {{{-15.2F,-.15F,0.F},{-15.2F,-.15F,side*3.48F},
         {-18.8F,.07F,side*3.48F},{-15.2F,-.15F,side*3.48F},
         {-15.2F,-.15F,0.F},origin}};
}

void VerifyGardenBoundary(const SceneGeometry& g,float side,float x,float y)
{
    PhysicsWorld world;
    Require(world.AddPlayer(g,{x,y,side*5.2F}),"Start inside the garden boundary");
    for (int i=0;i<16;++i) Require(Step(world),"Settle near boundary");
    for (int i=0;i<90;++i)
    {
        world.SetPlayerInput(0,side,false);
        Require(Step(world),"Continue pressing toward painted cap");
        Require(world.ReadPlayerMotion().grounded,"Leave support before the cap");
    }
    const auto wall=world.PlayerFeet();
    std::cout << "Painted wall stopped player at x=" << x << " z=" << wall[2] << '\n';
    Require(wall[2]*side>5.75F && wall[2]*side<6.65F && std::abs(wall[1]-y)<.04F,
            "Painted cap did not block the player at its visible position");
}

void VerifyNavigator(const SceneGeometry& geometry,const NavigationMesh& mesh,const Point& from,const Point& to)
{
    PhysicsWorld world;
    Require(world.AddNavigator("primary",geometry,mesh,from,to),"Create Recast-driven native Jolt navigator");
    for (int i=0;i<840 && !world.NavigatorArrived();++i)
    {
        Require(Step(world),"Navigate fixed step");
        Require(world.NavigatorFeet()[1]>-.35F,"Navigator fell through authored connection");
    }
    const auto feet=world.NavigatorFeet();
    std::cout << "Recast-driven player arrived=" << world.NavigatorArrived()
              << "; end error=" << Distance(feet,to) << " m; y=" << feet[1] << '\n';
    Require(world.NavigatorArrived() && Distance(feet,to)<.29F && std::abs(feet[1]-to[1])<.07F,
            "Native navigator failed to finish its route");
}

std::vector<Point> CoreTrace(const SceneGeometry& g,const Point& spawn)
{
    PhysicsWorld w;
    Require(w.AddPlayer(g,spawn),"Core regression starts in the original project");
    std::vector<Point> trace;
    for (int tick=0;tick<168;++tick)
    {
        w.SetPlayerInput(tick>=12 && tick<132 ? -1.F : 0.F,0.F,false);
        Require(Step(w),"Core route fixed step");
        trace.push_back(w.PlayerFeet());
    }
    return trace;
}
}

int main(int argc,char** argv)
{
    try
    {
        const bool garden=argc==4 && std::string_view(argv[3])=="garden";
        const bool visual=argc==4 && std::string_view(argv[3])=="visual-equivalent";
        if (argc!=3 && !garden && !visual) return 2;
        const Point origin=garden?Point{-12.F,-.15F,0.F}:road;
        std::string error;
        const auto old=LoadNativeProject(argv[1],error);
        if (!old) throw std::runtime_error(error);
        const auto next=LoadNativeProject(argv[2],error);
        if (!next) throw std::runtime_error(error);
        Require(old->player_spawn && old->player_spawn==next->player_spawn && old->bricks.empty() && next->bricks.empty(),
            "Authored center spawn and doorless street should not change");
        const auto& g0=old->geometry;
        const auto& g1=next->geometry;
        if (visual)
        {
            Require(std::ranges::equal(g0.CollisionPositions(),g1.CollisionPositions()) &&
                std::ranges::equal(g0.CollisionTriangles(),g1.CollisionTriangles()) &&
                std::ranges::equal(g0.CollisionPartitions(),g1.CollisionPartitions()),
                "Visual-only candidate changed actual decoded collision arrays");
            Require(CoreTrace(g0,*old->player_spawn)==CoreTrace(g1,*next->player_spawn),"Center trace changed");
            NavigationMesh before,after;
            Require(before.Bake(g0.CollisionPositions(),g0.CollisionTriangles()) &&
                    after.Bake(g1.CollisionPositions(),g1.CollisionTriangles()),"Bake paired street");
            const Point garden_origin{-12.F,-.15F,0.F};
            for(float side : {1.F,-1.F})
                for(bool is_garden : {false,true})
                {
                    const auto start=is_garden ? garden_origin : road;
                    const auto route=is_garden ? GardenCrossings(side,start) : Crossings(side);
                    const auto first=WalkRoute(g0,route,start), second=WalkRoute(g1,route,start);
                    Require(first.completed && first==second,"Paired physical route changed");
                    const auto target=route[2];
                    const auto forward=before.FindAuthoredRoute(start,target);
                    const auto reverse=before.FindAuthoredRoute(target,start);
                    Require(!forward.empty() && !reverse.empty() &&
                        forward==after.FindAuthoredRoute(start,target) &&
                        reverse==after.FindAuthoredRoute(target,start),"Paired Recast path changed");
                    std::cout << (is_garden?"garden":"station") << " side=" <<side<<" steps="<<second.steps
                        <<" airborne="<<second.airborne<<" route points="<<forward.size()<<"/"<<reverse.size()<<'\n';
                }
            std::cout<<"Decoded collision arrays and partitions, center and four round trips, Recast paths identical.\n";
            return 0;
        }
        const auto same_prefix=[](auto previous,auto candidate) {
            return previous.size()<candidate.size() &&
                   std::equal(previous.begin(),previous.end(),candidate.begin());
        };
        Require(same_prefix(g0.CollisionPositions(),g1.CollisionPositions()) &&
            same_prefix(g0.CollisionTriangles(),g1.CollisionTriangles()),
            "Candidate must append support without changing former collision");
        auto expected_boundaries=std::vector<std::size_t>(g0.CollisionPartitions().begin(),
                                                           g0.CollisionPartitions().end());
        if (!garden) Require(expected_boundaries.empty(),"Station baseline already has split bodies");
        if (expected_boundaries.empty() || expected_boundaries.back()!=g0.CollisionTriangles().size())
            expected_boundaries.push_back(g0.CollisionTriangles().size());
        expected_boundaries.push_back(g1.CollisionTriangles().size());
        Require(std::ranges::equal(g1.CollisionPartitions(),expected_boundaries),
                "Base and extension must be independent Jolt bodies");
        const auto extra=g1.CollisionPositions().subspan(g0.CollisionPositions().size());
        Require(extra.size()%3==0,"Support has incomplete positions");
        for (std::size_t i=0;i<extra.size();i+=3)
            Require(garden?(extra[i]<=-14.F && extra[i]>=-20.56F):
                           (extra[i]>=14.F && extra[i]<=18.6F),
                    "Support enters the protected center or an unapproved area");

        NavigationMesh before,after;
        Require(before.Bake(g0.CollisionPositions(),g0.CollisionTriangles()) &&
                after.Bake(g1.CollisionPositions(),g1.CollisionTriangles()),"Bake actual signed street variants");
        Require(CoreTrace(g0,*old->player_spawn)==CoreTrace(g1,*next->player_spawn),"Center trace changed");
        for (float side : {1.F,-1.F})
        {
            const auto plan=garden?GardenCrossings(side,origin):Crossings(side);
            const auto old_walk=WalkRoute(g0,plan,origin), new_walk=WalkRoute(g1,plan,origin);
            const auto& goal=plan[2];
            const auto forward=after.FindAuthoredRoute(origin,goal),reverse=after.FindAuthoredRoute(goal,origin);
            std::cout << "side="<<side<<" baseline="<<old_walk.completed<<" min-y="<<old_walk.minimum_y
                      <<"; candidate="<<new_walk.completed<<" plaza="<<new_walk.ever_plaza
                      <<" simulation steps="<<new_walk.steps<<" airborne="<<new_walk.airborne
                      <<" y=["<<new_walk.minimum_y<<','<<new_walk.maximum_y<<"]"
                      <<" Recast forward="<<forward.size()<<" reverse="<<reverse.size()<<'\n';
            Require(!old_walk.completed && old_walk.minimum_y<-.5F &&
                    (garden || before.FindAuthoredRoute(origin,goal).empty()),
                    "Visual-only branches must fail the direct physical route");
            Require(new_walk.completed && new_walk.ever_plaza && new_walk.minimum_y>-.25F &&
                    new_walk.maximum_y>.024F && new_walk.airborne<=24,"Jolt did not traverse the curb and return normally");
            Require(!forward.empty() && !reverse.empty(),"Recast could not connect the authored goal and return");
            VerifyNavigator(g1,after,origin,goal);
            VerifyNavigator(g1,after,goal,origin);
            if (garden)
            {
                VerifyGardenBoundary(g1,side,-15.2F,-.15F);
                VerifyGardenBoundary(g1,side,-19.0F,.07F);
                const Point crossing{-16.F,-.15F,side*3.48F};
                Require(before.FindAuthoredRoute(origin,crossing).empty() &&
                        !after.FindAuthoredRoute(origin,crossing).empty(),
                        "Only the repaired street should route inside the side-road crossing");
                Require(after.FindAuthoredRoute(origin,{-16.F,-.15F,side*8.F}).empty(),
                        "Navigation must not claim space beyond the painted wall");
                const auto a=WalkRoute(g0,Crossings(side)),b=WalkRoute(g1,Crossings(side));
                Require(a.completed && b.completed && a.minimum_y==b.minimum_y &&
                        a.maximum_y==b.maximum_y && a.steps==b.steps && a.airborne==b.airborne,
                        "Former station routes must stay unchanged");
            }
        }
        Require(after.FindAuthoredRoute(road,{15.25F,-.15F,13.F}).empty(),
                "Nav must not claim support beyond the authored station connection");
        std::cout << "Both " << (garden?"garden":"station")
                  << " approaches and returns passed; original center trace is exact.\n";
        return 0;
    }
    catch (const std::exception& ex)
    {
        std::cerr << ex.what() << '\n';
        return 1;
    }
}
