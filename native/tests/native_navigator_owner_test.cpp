#include "navigation_mesh.h"
#include "physics_world.h"
#include "scene_geometry.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace
{
using Snapshot=PhysicsWorld::NavigatorSnapshot;
struct Result
{
    std::vector<Snapshot> trace;
    float largest_step{};
};
bool Same(const Snapshot& a,const Snapshot& b)
{
    return a.feet==b.feet&&a.motion.world_x==b.motion.world_x&&a.motion.world_z==b.motion.world_z&&
        a.motion.grounded==b.motion.grounded&&a.arrived==b.arrived&&a.detours==b.detours;
}
std::optional<Result> Run(std::string actor_id,bool adversarial)
{
    SceneGeometry room;
    room.positions={-20,0,-20,-20,0,20,20,0,-20,20,0,20};room.triangles={0,1,2,1,3,2};
    NavigationMesh mesh;
    PhysicsWorld world;
    const std::array start{-3.F,.05F,0.F},goal{3.F,.05F,0.F};
    if(world.ReadNavigator("primary")||world.ReadNavigator(actor_id)||world.ReadNavigator(""))return std::nullopt;
    if(!mesh.Bake(room.CollisionPositions(),room.CollisionTriangles()))return std::nullopt;
    if(adversarial)
    {
        NavigationMesh missing;
        if(world.AddNavigator("",room,mesh,start,goal)||world.AddNavigator("bad:actor",room,mesh,start,goal)||
            world.AddNavigator("failed",room,missing,start,goal)||world.ReadNavigator("failed"))return std::nullopt;
    }
    const auto owner=actor_id;
    if(!world.AddNavigator(actor_id,room,mesh,start,goal))return std::nullopt;
    actor_id="caller-changed"; // PhysicsWorld owns a copy; caller is not the key lifetime.
    auto prior=world.ReadNavigator(owner);
    if(!prior||world.ReadNavigator(actor_id)||world.ReadNavigator("other")||
        prior->feet!=world.NavigatorFeet())return std::nullopt;
    Result result;
    for(unsigned n=0;n<300;++n)
    {
        if(adversarial&&n==90)
        {
            const auto before=world.ReadNavigator(owner);
            if(!before||world.AddNavigator("other",room,mesh,start,goal)||
                world.AddNavigator(owner,room,mesh,goal,start)||world.ReadNavigator("other"))return std::nullopt;
            const auto after=world.ReadNavigator(owner);
            if(!after||!Same(*before,*after))return std::nullopt;
        }
        if(!world.Advance(PhysicsWorld::fixed_step))return std::nullopt;
        const auto snapshot=world.ReadNavigator(owner);
        if(!snapshot||snapshot->feet!=world.NavigatorFeet()||snapshot->arrived!=world.NavigatorArrived()||
            snapshot->detours!=world.NavigatorDetours()||world.ReadNavigator("other")||
            !std::isfinite(snapshot->motion.world_x)||!std::isfinite(snapshot->motion.world_z))return std::nullopt;
        result.largest_step=std::max(result.largest_step,std::hypot(snapshot->feet[0]-prior->feet[0],snapshot->feet[2]-prior->feet[2]));
        result.trace.push_back(*snapshot);prior=snapshot;
    }
    if(!prior->arrived||std::hypot(prior->feet[0]-goal[0],prior->feet[2]-goal[2])>.1F||result.largest_step>.05F)
        return std::nullopt;
    return result;
}
}

int main()
{
    // Run sequential worlds because Jolt registration has process lifetime.
    // Identity and rejected bind attempts must not change physical output.
    const auto primary=Run("primary",false),peer=Run("npc_7",true);
    if(!primary||!peer||primary->trace.size()!=peer->trace.size()||
        !std::equal(primary->trace.begin(),primary->trace.end(),peer->trace.begin(),Same))
    {
        std::cerr<<"Keyed navigator ownership or physical equivalence failed\n";return 1;
    }
    std::cout<<"Keyed navigator: absent/wrong lookup and replacement rejected, caller key copy retained, "
             <<peer->trace.size()<<" exact Jolt/Recast snapshots; max step="<<peer->largest_step<<" m\n";
    return 0;
}
