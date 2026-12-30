#include "physics_world.h"
#include "scene_geometry.h"
#include "navigation_mesh.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <vector>
using V=std::array<float,3>;
float Distance(V a,V b){return std::hypot(a[0]-b[0],a[2]-b[2]);}
struct Result {std::vector<V> player,npc;float min{std::numeric_limits<float>::max()};bool stopped{},resumed{},blocked_player{};};
std::optional<Result> Run(bool reverse,bool split,bool contact)
{
    SceneGeometry room;
    room.positions={-20,0,-20,-20,0,20,20,0,-20,20,0,20};room.triangles={0,1,2,1,3,2};
    NavigationMesh mesh;PhysicsWorld p;Result q;
    if(!mesh.Bake(room.CollisionPositions(),room.CollisionTriangles()))return {};
    auto pl=[&]{return p.AddPlayer(room,{0,.05F,contact?0.F:5.F});};
    auto npc=[&]{return p.AddNavigator("peer",room,mesh,{-3,.05F,0},{3,.05F,0});};
    if(reverse?(!npc()||!pl()):(!pl()||!npc()))return {};
    const double dt=PhysicsWorld::fixed_step;
    auto tick=[&]{
        if(!(split?p.Advance(dt*.5)&&p.Advance(dt*.5):p.Advance(dt)))return false;
        q.player.push_back(p.PlayerFeet());q.npc.push_back(p.NavigatorFeet());
        q.min=std::min(q.min,Distance(q.player.back(),q.npc.back()));
        return true;
    };
    for(unsigned i=0;i<180;++i)if(!tick())return {};
    const auto held=p.NavigatorFeet();
    q.stopped=held[0]<-.52F&&held[0]>-.8F&&!p.NavigatorArrived();
    // Now the player actively walks toward the pinned navigator. Their
    // centers cannot cross, even though both want opposite velocities.
    p.SetPlayerInput(-1,0,false);
    for(unsigned i=0;i<60;++i)if(!tick())return {};
    q.blocked_player=!contact||p.PlayerFeet()[0]>=held[0]-.04F;
    p.SetPlayerInput(0,1,false);
    for(unsigned i=0;i<75;++i)if(!tick())return {};
    p.SetPlayerInput(0,0,false);
    for(unsigned i=0;i<220;++i)if(!tick())return {};
    q.resumed=p.NavigatorArrived()&&Distance(p.NavigatorFeet(),{3,0,0})<.1F;
    std::cout<<"CharacterPair,"<<reverse<<','<<split<<','<<contact<<",held="<<held[0]<<",min="<<q.min
      <<",stopped="<<q.stopped<<",player_blocked="<<q.blocked_player<<",resumed="<<q.resumed<<std::endl;
    return q;
}
std::optional<Result> Avoid(bool split)
{
    SceneGeometry room;
    room.positions={-20,0,-20,-20,0,20,20,0,-20,20,0,20};room.triangles={0,1,2,1,3,2};
    NavigationMesh mesh;PhysicsWorld p;Result q;
    if(!mesh.Bake(room.CollisionPositions(),room.CollisionTriangles())||!p.AddPlayer(room,{0,.05F,0})||
       !p.AddNavigator("peer",room,mesh,{-3,.05F,0},{3,.05F,0},true))return {};
    constexpr auto dt=PhysicsWorld::fixed_step;float lateral=0;
    for(unsigned i=0;i<500;++i)
    {
        if(!(split?p.Advance(dt*.5)&&p.Advance(dt*.5):p.Advance(dt)))return {};
        q.player.push_back(p.PlayerFeet());q.npc.push_back(p.NavigatorFeet());
        q.min=std::min(q.min,Distance(q.player.back(),q.npc.back()));
        lateral=std::max(lateral,std::abs(q.npc.back()[2]));
    }
    q.resumed=p.NavigatorArrived()&&Distance(p.NavigatorFeet(),{3,0,0})<.1F;
    std::cout<<"LocalAvoidance,"<<split<<",detours="<<p.NavigatorDetours()<<",min="<<q.min<<",lateral="<<lateral<<",arrived="<<q.resumed<<std::endl;
    if(!q.resumed||p.NavigatorDetours()!=1||q.min<.54F||lateral<.6F||Distance(p.PlayerFeet(),{0,0,0})>.01F)return {};
    return q;
}
std::optional<Result> AvoidDoor(bool split)
{
    SceneGeometry room;
    for(int z=0;z<3;z++)for(int x=0;x<3;x++) {
        if(x==1&&z==1)continue;
        const int i=static_cast<int>(room.positions.size()/3);
        const float l=x*3.F,t=z*3.F;
        room.positions.insert(room.positions.end(),{l,0,t,l,0,t+3.F,l+3.F,0,t,l+3.F,0,t+3.F});
        room.triangles.insert(room.triangles.end(),{i,i+1,i+2,i+1,i+3,i+2});
    }
    NavigationMesh mesh;PhysicsWorld p;Result q;
    if(!mesh.Bake(room.CollisionPositions(),room.CollisionTriangles())||
        !p.AddPlayer(room,{5.25F,.05F,2.64666F})||
        !p.SetDoorPose(PoseFromDoorHinge({4.5F,0,2.4F},true))||
        !p.AddNavigator("peer",room,mesh,{1.5F,.05F,4.5F},{7.5F,.05F,4.5F},true))return {};
    constexpr auto dt=PhysicsWorld::fixed_step;float lowest_z=9.F,max_step=0.F;
    for(unsigned i=0;i<600;++i) {
        if(!(split?p.Advance(dt*.5)&&p.Advance(dt*.5):p.Advance(dt)))return {};
        const auto feet=p.NavigatorFeet();
        if(!q.npc.empty())max_step=std::max(max_step,Distance(feet,q.npc.back()));
        q.player.push_back(p.PlayerFeet());q.npc.push_back(feet);
        q.min=std::min(q.min,Distance(q.player.back(),feet));lowest_z=std::min(lowest_z,feet[2]);
    }
    q.resumed=p.NavigatorArrived()&&Distance(p.NavigatorFeet(),{7.5F,0,4.5F})<.1F;
    std::cout<<"DoorAwareAvoidance,"<<split<<",detours="<<p.NavigatorDetours()<<",min="<<q.min
        <<",lowest_z="<<lowest_z<<",max_step="<<max_step<<",arrived="<<q.resumed<<std::endl;
    if(!q.resumed||p.NavigatorDetours()!=1||q.min<.54F||lowest_z>.8F||max_step>.05F||
        Distance(p.PlayerFeet(),{5.25F,0,2.64666F})>.01F)return {};
    return q;
}
bool BlockedNarrowDoor()
{
    SceneGeometry room;
    room.positions={-5,0,-1,-5,0,1,5,0,-1,5,0,1};room.triangles={0,1,2,1,3,2};
    NavigationMesh mesh;PhysicsWorld p;
    if(!mesh.Bake(room.CollisionPositions(),room.CollisionTriangles())||
       !p.AddPlayer(room,{-.75F,.05F,0})||
       !p.SetDoorPose(PoseFromDoorHinge({0,0,.75F},true))||
       !p.AddNavigator("peer",room,mesh,{-3,.05F,0},{3,.05F,0},true))return false;
    float min=std::numeric_limits<float>::max(),max_step=0.F;auto before=p.NavigatorFeet();
    for(unsigned i=0;i<600;i++){
        if(!p.Advance(PhysicsWorld::fixed_step))return false;
        const auto feet=p.NavigatorFeet();min=std::min(min,Distance(p.PlayerFeet(),feet));
        max_step=std::max(max_step,Distance(before,feet));before=feet;
    }
    std::cout<<"BlockedNarrowDoor,detours="<<p.NavigatorDetours()<<",min="<<min<<",max_step="<<max_step
       <<",arrived="<<p.NavigatorArrived()<<",npc="<<before[0]<<','<<before[2]<<std::endl;
    return !p.NavigatorArrived()&&p.NavigatorDetours()==0&&before[0]<-1.25F&&min>=.54F&&
        max_step<.05F&&Distance(p.PlayerFeet(),{-.75F,0,0})<.01F;
}
int main()
{
    auto a=Run(false,false,true),b=Run(true,false,true),c=Run(false,true,true),d=Run(false,false,false);
    if(!a||!b||!c||!d)return 1;
    if(!a->stopped||!a->resumed||!a->blocked_player||a->min<.54F||!b->stopped||!b->resumed||!b->blocked_player||b->min<.54F||
      a->player!=c->player||a->npc!=c->npc||!c->stopped||!c->resumed||!d->resumed||d->stopped)return 2;
    auto e=Avoid(false),f=Avoid(true);
    if(!e||!f||e->player!=f->player||e->npc!=f->npc)return 3;
    auto g=AvoidDoor(false),h=AvoidDoor(true);
    if(!g||!h||g->player!=h->player||g->npc!=h->npc)return 4;
    if(!BlockedNarrowDoor())return 5;
    return 0;
}
