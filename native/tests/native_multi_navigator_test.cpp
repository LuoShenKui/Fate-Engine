#include "physics_world.h"
#include "scene_geometry.h"
#include "navigation_mesh.h"
#include "peer_camera_clearance.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {
using V=std::array<float,3>;
using Snapshot=PhysicsWorld::NavigatorSnapshot;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
float Distance(const V& a,const V& b){return std::hypot(a[0]-b[0],a[2]-b[2]);}
bool Same(const Snapshot& a,const Snapshot& b)
{return a.feet==b.feet&&a.motion.world_x==b.motion.world_x&&a.motion.world_z==b.motion.world_z&&
    a.motion.grounded==b.motion.grounded&&a.arrived==b.arrived&&a.detours==b.detours;}
SceneGeometry Floor()
{
    SceneGeometry room;room.positions={-20,0,-20,-20,0,20,20,0,-20,20,0,20};
    room.triangles={0,1,2,1,3,2};return room;
}
struct Row {Snapshot a,b;V player;};
std::vector<Row> Routes(bool reverse,bool split,bool crossing)
{
    const auto room=Floor();NavigationMesh mesh;PhysicsWorld p;
    Need(mesh.Bake(room.CollisionPositions(),room.CollisionTriangles()),"actual Recast floor");
    Need(!p.ConfigureNavigatorCapacity(0)&&!p.ConfigureNavigatorCapacity(5)&&p.ConfigureNavigatorCapacity(2),"explicit bounded capacity");
    Need(p.AddPlayer(room,{0,.05F,8.F}),"actual player");
    const V a0{-3,.05F,-2},a1{3,.05F,-2},b0{3,.05F,crossing?-2.F:2.F},b1{-3,.05F,crossing?-2.F:2.F};
    const auto a=[&]{return p.AddNavigator("alpha",room,mesh,a0,a1);};
    const auto b=[&]{return p.AddNavigator("beta",room,mesh,b0,b1);};
    Need(reverse?(b()&&a()):(a()&&b()),"two real named Recast/Jolt routes");
    Need(p.NavigatorCount()==2&&!p.ReadNavigator("missing")&&!p.ReadNavigator("primary"),"exact key set");
    const auto initial_a=*p.ReadNavigator("alpha"),initial_b=*p.ReadNavigator("beta");
    Need(!p.AddNavigator("alpha",room,mesh,b0,b1)&&!p.AddNavigator("gamma",room,mesh,{-3,.05F,5},{3,.05F,5})&&
        !p.ConfigureNavigatorCapacity(4)&&Same(initial_a,*p.ReadNavigator("alpha"))&&Same(initial_b,*p.ReadNavigator("beta")),"no admission/replacement side effect");
    const V focus{-6,1,crossing?-2.F:2.F},boom{12,0,0};
    const float hard=std::min(PeerCameraFraction(focus,boom,initial_a.feet),PeerCameraFraction(focus,boom,initial_b.feet));
    const float soft=std::min(PeerCameraSoftFraction(focus,boom,initial_a.feet),PeerCameraSoftFraction(focus,boom,initial_b.feet));
    Need(hard<1&&p.CameraPeerFraction(focus,boom)==hard&&p.CameraPeerSoftFraction(focus,boom)==soft,"camera min exact independent actual capsules");
    auto last_a=initial_a.feet,last_b=initial_b.feet;
    float smallest=100.F,max_step=0.F;
    std::vector<Row> rows;
    for(unsigned tick=0;tick<360;++tick)
    {
        Need(split?(p.Advance(PhysicsWorld::fixed_step*.5)&&p.Advance(PhysicsWorld::fixed_step*.5)):p.Advance(PhysicsWorld::fixed_step),"fixed steps");
        const auto sa=*p.ReadNavigator("alpha"),sb=*p.ReadNavigator("beta");
        if(tick==10)Need(!p.AddNavigator("late",room,mesh,{-3,.05F,5},{3,.05F,5})&&p.NavigatorCount()==2,"late rejected");
        smallest=std::min(smallest,Distance(sa.feet,sb.feet));
        max_step=std::max({max_step,Distance(sa.feet,last_a),Distance(sb.feet,last_b)});
        Need(sa.motion.grounded&&sb.motion.grounded&&std::isfinite(sa.motion.world_x)&&std::isfinite(sb.motion.world_x),"independent measured motion");
        rows.push_back({sa,sb,p.PlayerFeet()});last_a=sa.feet;last_b=sb.feet;
    }
    const auto& end=rows.back();
    Need(max_step<.05F&&smallest>=.54F,"capsule motion/no penetration");
    if(crossing)
        Need(!end.a.arrived&&!end.b.arrived&&end.a.feet[0]<end.b.feet[0]&&smallest<.75F,"opposed routes contact, cannot tunnel or push through");
    else
        Need(end.a.arrived&&end.b.arrived&&Distance(end.a.feet,a1)<.1F&&Distance(end.b.feet,b1)<.1F,"distinct routes both arrived");
    std::cout<<"MultiNavigator,"<<reverse<<','<<split<<','<<crossing<<",min="<<smallest<<",max_step="<<max_step<<'\n';
    return rows;
}
void InvalidSetup()
{
    const auto room=Floor();NavigationMesh mesh,missing;PhysicsWorld p;
    Need(mesh.Bake(room.CollisionPositions(),room.CollisionTriangles())&&p.ConfigureNavigatorCapacity(4),"max bounded configuration");
    const V a{-3,.05F,0},b{3,.05F,0};
    auto bad=b;bad[0]=std::numeric_limits<float>::quiet_NaN();
    Need(!p.AddNavigator("primary",room,mesh,a,b)&&!p.AddNavigator("",room,mesh,a,b)&&
        !p.AddNavigator("bad:id",room,mesh,a,b)&&!p.AddNavigator("failed",room,missing,a,b)&&
        !p.AddNavigator("nonfinite",room,mesh,a,bad)&&p.NavigatorCount()==0,"invalid/primary/no route no identity");
    Need(p.AddNavigator("first",room,mesh,a,b)&&!p.AddNavigator("overlap",room,mesh,a,b)&&
        !p.AddPlayer(room,a)&&p.NavigatorCount()==1,"overlap no mutation");
    Need(p.AddNavigator("second",room,mesh,{-3,.05F,3},{3,.05F,3})&&
        p.AddNavigator("third",room,mesh,{-3,.05F,6},{3,.05F,6})&&
        p.AddNavigator("fourth",room,mesh,{-3,.05F,9},{3,.05F,9})&&p.NavigatorCount()==4,"four independent capsules admitted");
    Need(!p.AddNavigator("fifth",room,mesh,{-3,.05F,12},{3,.05F,12}),"capacity enforced");
    Need(p.Advance(PhysicsWorld::fixed_step)&&!p.AddPlayer(room,{0,.05F,15})&&!p.ConfigureNavigatorCapacity(2),"late setup rejected");
}
void SnapOverlap()
{
    // Deliberately invalid player spawn just below a real floor exercises
    // the exact final admission guard. Both the physical geometry and the
    // one Recast mesh have exactly the same source bytes.
    const auto room=Floor();NavigationMesh mesh;PhysicsWorld p;
    Need(mesh.Bake(room.CollisionPositions(),room.CollisionTriangles())&&
        p.ConfigureNavigatorCapacity(2),"actual shared floor/mesh");
    const V a{-3,.05F,0},b{3,.05F,0};
    const auto route=mesh.FindAuthoredRoute(a,b);
    Need(!route.empty()&&route.front()[1]>.001F&&route.front()[1]<=.25F,"measured Recast height above actual floor");
    const auto point=route.front();
    // Make the pre-snap separation lie halfway between final and pre-snap
    // thresholds; no arbitrary hard-coded voxel height assumption.
    auto spawn=point;spawn[1]=-(2.F*player_half_height-point[1]*.5F);
    Need(p.AddPlayer(room,spawn),"existing actual capsule below floor");
    const auto before=p.PlayerFeet();
    const auto surface=p.ReadGroundSurfaceAt(point);
    Need(surface&&std::abs(surface->y)<.001F&&
        point[1]-before[1]>=2.F*player_half_height&&
        surface->y-before[1]<2.F*player_half_height&&
        std::abs(surface->y-point[1])<=.25F,"actual pre-snap outside, floor-snap inside vertical overlap threshold");
    Need(!p.AddNavigator("overlap",room,mesh,a,b)&&p.NavigatorCount()==0&&
        !p.ReadNavigator("overlap")&&p.PlayerFeet()==before,"final snapped overlap refused before publication/contact refresh");
    std::cout<<"MultiNavigator post-snap overlap pre="<<point[1]<<",floor="<<surface->y<<",player="<<before[1]<<'\n';
}
void SceneIdentity()
{
    auto room=Floor(),different=Floor(),partitioned=Floor();
    different.positions[0]+=.1F;
    partitioned.collision=SceneGeometry::CollisionGeometry{room.positions,room.triangles,{3}};
    NavigationMesh mesh,other;PhysicsWorld p;
    Need(mesh.Bake(room.CollisionPositions(),room.CollisionTriangles())&&
        other.Bake(room.CollisionPositions(),room.CollisionTriangles())&&p.ConfigureNavigatorCapacity(3)&&
        p.AddNavigator("alpha",room,mesh,{-3,.05F,0},{3,.05F,0}),"shared actual geometry and mesh");
    const auto before=*p.ReadNavigator("alpha");
    const V start{-3,.05F,4},goal{3,.05F,4};
    Need(!p.AddNavigator("different",different,mesh,start,goal)&&
        !p.AddNavigator("partitioned",partitioned,mesh,start,goal)&&
        !p.AddNavigator("different_mesh",room,other,start,goal)&&
        p.NavigatorCount()==1&&Same(before,*p.ReadNavigator("alpha")),"different physical geometry/partition/mesh refused");
    const auto same=room;
    Need(p.AddNavigator("beta",same,mesh,start,goal)&&p.NavigatorCount()==2,"same exact geometry independent value accepted");
    const auto beta=*p.ReadNavigator("beta");
    const auto generation=mesh.BakeGeneration();
    const std::vector<float> empty;
    Need(!mesh.Bake(empty,room.CollisionTriangles())&&mesh.BakeGeneration()==generation,"failed rebake retains identity");
    Need(mesh.Bake(room.CollisionPositions(),room.CollisionTriangles())&&mesh.BakeGeneration()!=generation,"successful mesh replacement");
    Need(!p.AddNavigator("rebaked",room,mesh,{-3,.05F,8},{3,.05F,8})&&
        !p.Advance(PhysicsWorld::fixed_step)&&p.NavigatorCount()==2&&
        Same(before,*p.ReadNavigator("alpha"))&&Same(beta,*p.ReadNavigator("beta")),"rebaked mesh refuses advance/admission without snapshots changing");
}
void CallbackMeshReplacement()
{
    const auto room=Floor();NavigationMesh mesh;PhysicsWorld p;
    Need(mesh.Bake(room.CollisionPositions(),room.CollisionTriangles())&&p.ConfigureNavigatorCapacity(2)&&
        p.AddPlayer(room,{0,.05F,8})&&p.AddNavigator("alpha",room,mesh,{-3,.05F,-2},{3,.05F,-2})&&
        p.AddNavigator("beta",room,mesh,{3,.05F,2},{-3,.05F,2}),"callback rebake actual setup");
    const auto initial_a=*p.ReadNavigator("alpha"),initial_b=*p.ReadNavigator("beta");
    std::optional<Snapshot> first_a,first_b;
    V first_player{};
    unsigned callbacks=0;
    const auto accepted=p.AdvanceWithPlayerTickAction(2*PhysicsWorld::fixed_step,[&](const V& feet,unsigned tick){
        Need(tick==0&&callbacks++==0,"callback rebake cannot reach second tick");
        first_a=p.ReadNavigator("alpha");first_b=p.ReadNavigator("beta");first_player=feet;
        Need(first_a&&first_b&&!Same(initial_a,*first_a)&&!Same(initial_b,*first_b),"first completed physical tick retained");
        return mesh.Bake(room.CollisionPositions(),room.CollisionTriangles());
    });
    Need(!accepted&&callbacks==1&&first_a&&first_b&&Same(*first_a,*p.ReadNavigator("alpha"))&&
        Same(*first_b,*p.ReadNavigator("beta"))&&p.PlayerFeet()==first_player,"no second physical tick after actual callback rebake");
    Need(!p.Advance(PhysicsWorld::fixed_step)&&Same(*first_a,*p.ReadNavigator("alpha"))&&
        Same(*first_b,*p.ReadNavigator("beta"))&&p.PlayerFeet()==first_player,"later Advance fails closed on stale routes");
}
struct DoorRows {std::vector<Snapshot> a,b;std::vector<V> player;};
DoorRows Door(bool open)
{
    const auto room=Floor();NavigationMesh mesh;PhysicsWorld p;DoorRows rows;
    Need(mesh.Bake(room.CollisionPositions(),room.CollisionTriangles())&&p.ConfigureNavigatorCapacity(2)&&
        p.AddPlayer(room,{10,.05F,10}),"door callback player");
    // Two independent blockers on parallel real routes. Same hinge shape as
    // existing Door substep test. Both capsules approach the front at z=.88.
    const V h0{-.75F,0,1.35F},h1{3.25F,0,1.35F};
    Need(p.SetDoorPose(PoseFromDoorHinge(h0,false),0)&&p.SetDoorPose(PoseFromDoorHinge(h1,false),1)&&
        p.AddNavigator("alpha",room,mesh,{0,.05F,.88F},{0,.05F,3.F})&&
        p.AddNavigator("beta",room,mesh,{4,.05F,.88F},{4,.05F,3.F}),"two actual closed doors");
    const auto sample=[&](const V& feet,unsigned step){
        Need(step==rows.player.size()&&step<2,"fixed tick callback order");
        rows.a.push_back(*p.ReadNavigator("alpha"));rows.b.push_back(*p.ReadNavigator("beta"));rows.player.push_back(feet);
        if(step==0&&open)return p.SetDoorPose(PoseFromDoorHinge(h0,true),0)&&p.SetDoorPose(PoseFromDoorHinge(h1,true),1);
        return true;
    };
    // This tests physics callback mechanics, not independent Rust event authorization.
    Need(p.AdvanceWithPlayerTickAction(2*PhysicsWorld::fixed_step,sample)&&rows.player.size()==2,"two fixed ticks");
    return rows;
}
}
int main()
{
    try{
        InvalidSetup();
        SnapOverlap();
        SceneIdentity();
        CallbackMeshReplacement();
        auto a=Routes(false,false,false),b=Routes(true,false,false),c=Routes(false,true,false);
        Need(a.size()==b.size()&&a.size()==c.size(),"row count");
        for(std::size_t i=0;i<a.size();++i)Need(Same(a[i].a,b[i].a)&&Same(a[i].b,b[i].b)&&a[i].player==b[i].player&&
            Same(a[i].a,c[i].a)&&Same(a[i].b,c[i].b)&&a[i].player==c[i].player,"stable ID ordering/admission order and split stepping exact");
        const auto cross_a=Routes(false,false,true),cross_b=Routes(true,false,true),cross_c=Routes(false,true,true);
        Need(cross_a.size()==cross_b.size()&&cross_a.size()==cross_c.size(),"opposed row count");
        for(std::size_t i=0;i<cross_a.size();++i)
            Need(Same(cross_a[i].a,cross_b[i].a)&&Same(cross_a[i].b,cross_b[i].b)&&cross_a[i].player==cross_b[i].player&&
                Same(cross_a[i].a,cross_c[i].a)&&Same(cross_a[i].b,cross_c[i].b)&&cross_a[i].player==cross_c[i].player,
                "opposed actual per-tick reverse admission/split-step equality");
        const auto closed=Door(false),opened=Door(true);
        Need(Same(closed.a[0],opened.a[0])&&Same(closed.b[0],opened.b[0])&&closed.player==opened.player,"first tick exact and unrelated player unchanged");
        Need(opened.a[1].feet[2]>closed.a[1].feet[2]+.01F&&opened.b[1].feet[2]>closed.b[1].feet[2]+.01F,"both capsule contacts refreshed between substeps");
        std::cout<<"MultiNavigator fixed-step two-door delta "<<opened.a[1].feet[2]-closed.a[1].feet[2]<<','<<opened.b[1].feet[2]-closed.b[1].feet[2]<<'\n';
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
