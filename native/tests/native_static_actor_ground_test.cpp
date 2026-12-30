#include "native_edit_session.h"
#include "native_project_files.h"
#include "navigation_mesh.h"
#include "physics_world.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace
{
void Require(bool v,const std::string& why){if(!v)throw std::runtime_error(why);}
void Tile(std::vector<float>& v,std::vector<int>& t,float x0,float z0,float x1,float z1,float y,float slope=0)
{
    const auto i=static_cast<int>(v.size()/3);
    v.insert(v.end(),{x0,y+slope*x0,z0,x0,y+slope*x0,z1,x1,y+slope*x1,z1,x1,y+slope*x1,z0});
    t.insert(t.end(),{i,i+1,i+2,i,i+2,i+3});
}
void SelfTest()
{
    std::vector<float> v;std::vector<int> t;
    Tile(v,t,-3,-3,3,3,-.17F);
    const auto flat=FindWalkableGroundHeight(v,t,{0,.24F,0});
    Require(flat&&std::abs(*flat+.17F)<1.e-6F,"flat exact collision height");
    Require(!FindWalkableGroundHeight(v,t,{0,1.F,0}),"unbounded vertical snap");
    Require(!FindWalkableGroundHeight(v,t,{0,std::numeric_limits<float>::quiet_NaN(),0}),"nonfinite snap");
    Require(!FindWalkableGroundHeight(v,t,{2.99F,0,0}),"snap outside walkable erosion");
    Require(!FindWalkableGroundHeight(v,t,{4.F,0,0}),"snap off collision surface");
    v.clear();t.clear();
    Tile(v,t,-3,-3,3,3,.05F,.2F);
    const auto slope=FindWalkableGroundHeight(v,t,{.5F,.35F,0});
    Require(slope&&std::abs(*slope-.15F)<1.e-5F,"slope exact collision height");
    // Both layers are independently walkable; use nearest authored height.
    v.clear();t.clear();Tile(v,t,-3,-3,3,3,-.17F);Tile(v,t,-3,-3,3,3,2.13F);
    const auto lower=FindWalkableGroundHeight(v,t,{0,.1F,0});
    const auto upper=FindWalkableGroundHeight(v,t,{0,2.4F,0});
    Require(lower&&upper&&std::abs(*lower+.17F)<1.e-6F&&std::abs(*upper-2.13F)<1.e-5F,"wrong stacked floor");
    Require(!FindWalkableGroundHeight(v,t,{0,1.F,0}),"snap across unsupported gap");
    std::cout<<"Exact flat/slope/stacked collision height, no horizontal edge/outside, bounded vertical and nonfinite rejection passed.\n";
}
float Bottom(const SkinnedCharacter& c)
{
    float bottom=std::numeric_limits<float>::infinity();
    for(const auto& p:c.primitives)for(auto id:p.indices)
    {
        auto pt=SkinPosition(c.vertex_streams.at(p.vertex_stream).at(id),c.skins.at(p.skin),c.bind_world);
        Require(bool(pt),"bind mesh");bottom=std::min(bottom,(*pt)[1]);
    }
    return bottom;
}
void Real(const char* path)
{
    std::string error;
    auto edit=NativeEditSession::Open(path,error);Require(bool(edit),error);
    const auto& project=edit->Project();
    Require(project.character&&project.character_binds_player&&project.additional_actors.size()==1,"original pair fixture expected");
    const auto peer=project.additional_actors.front();
    const auto original=ReadNativeSourceFile(path);
    const auto id=peer.id;const auto before=peer.binding.character_position;
    const auto primary_sha=project.character_runtime_sha256,recipe_sha=project.recipe_sha256,scene_sha=project.scene_runtime_sha256;
    const float bottom=Bottom(*peer.binding.character);
    const auto reject=[&](std::string_view label,const std::array<float,3>& position){
        auto r=edit->SuggestAdditionalActorGroundPlacement(label,position,error);
        Require(!r&&ReadNativeSourceFile(path)==original,"rejected suggestion changed saved scene");
    };
    reject("missing",before);
    reject(id,{before[0],before[1]+2.F,before[2]});
    reject(id,{12000.F,before[1],12000.F});
    reject(id,{before[0],std::numeric_limits<float>::quiet_NaN(),before[2]});
    const auto snap=edit->SuggestAdditionalActorGroundPlacement(id,before,error);
    Require(bool(snap),error);
    Require((*snap)[0]==before[0]&&(*snap)[2]==before[2]&&ReadNativeSourceFile(path)==original,
        "suggestion altered horizontal position or wrote project");
    Require(std::abs((*snap)[1]-before[1])>.04F&&std::abs((*snap)[1]-before[1])<=.75F,
        "real displaced peer should have meaningful bounded support snap");
    // Independent real Jolt capsule on the exact same collision scene:
    // compare its settled feet to the static artist's unquantized mesh bottom.
    PhysicsWorld world;
    auto foot=*snap;foot[1]+=bottom;
    auto spawn=foot;spawn[1]+=.04F;
    Require(world.AddPlayer(project.geometry,spawn),"independent Jolt scene support");
    for(int tick=0;tick<60;++tick)Require(world.Advance(1./60.),"Jolt support step");
    const auto settled=world.PlayerFeet();
    Require(world.ReadPlayerMotion().grounded&&std::abs(settled[1]-foot[1])<.025F,
        "snapped mesh bottom disagrees with actual settled Jolt support");
    std::cout<<std::setprecision(9)<<"RealGroundSnap,old_y="<<before[1]<<",new_y="<<(*snap)[1]
        <<",bind_bottom="<<bottom<<",foot_y="<<foot[1]<<",jolt_y="<<settled[1]<<'\n';
    auto rejected=edit->ConfigureAdditionalActorPlacement(id,*snap,peer.yaw_degrees,error,
        [](const NativeProject&,std::string& e){e="deliberate renderer reject";return false;});
    Require(!rejected&&ReadNativeSourceFile(path)==original,"rejected Apply changed descriptor");
    auto applied=edit->ConfigureAdditionalActorPlacement(id,*snap,peer.yaw_degrees,error);
    Require(bool(applied),error);
    auto cold=NativeEditSession::Open(path,error);Require(bool(cold),error);
    const auto& now=cold->Project().additional_actors.front();
    Require(now.id==id&&now.binding.character_position==*snap&&now.yaw_degrees==peer.yaw_degrees&&
        now.binding.character_runtime_sha256==peer.binding.character_runtime_sha256&&
        now.binding.character_material_sha256==peer.binding.character_material_sha256&&
        cold->Project().character_runtime_sha256==primary_sha&&cold->Project().recipe_sha256==recipe_sha&&
        cold->Project().scene_runtime_sha256==scene_sha,"cold Apply changed identity/scene");
    auto restored=cold->ConfigureAdditionalActorPlacement(id,before,peer.yaw_degrees,error);
    Require(bool(restored)&&ReadNativeSourceFile(path)==original,"manual Y did not roundtrip exactly");
    std::cout<<"Read-only suggestion, explicit Apply, actual Jolt support, cold open and explicit elevated Y byte-exact restore passed.\n";
}
}
int main(int argc,char** argv)
{
    try {SelfTest();if(argc==2)Real(argv[1]);else Require(argc==1,"optional bound real Project path");return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
