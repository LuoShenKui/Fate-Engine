#include "native_edit_session.h"
#include "native_project_files.h"
#include <iostream>
#include <limits>
int main(int argc,char** argv)
{
 if(argc!=2)return 2;
 std::string e;const std::filesystem::path path=argv[1];
 auto initial=NativeEditSession::Open(argv[1],e);
 if(!initial||initial->Project().additional_actors.size()!=1){std::cerr<<e;return 3;}
 const auto original=ReadNativeSourceFile(path);
 const auto actor=initial->Project().additional_actors.front();const auto old_pos=actor.binding.character_position;
 const auto old_yaw=actor.yaw_degrees;
 const std::array<float,3> moved{old_pos[0]+.5F,old_pos[1],old_pos[2]+.5F};
 auto reject=[&](std::string_view id,std::array<float,3> pos,float yaw,const NativeEditSession::DescriptorPreflight& preflight={}){
    auto r=initial->ConfigureAdditionalActorPlacement(id,pos,yaw,e,preflight);
    std::cout<<"reject "<<id<<": "<<e<<"\n";
    return !r&&ReadNativeSourceFile(path)==original;
 };
 if(!reject("missing",moved,45)||!reject(actor.id,moved,181)||
    !reject(actor.id,{std::numeric_limits<float>::quiet_NaN(),0,0},0)||
    !reject(actor.id,{12049.F,0,0},0)||!reject(actor.id,old_pos,old_yaw)||
    !reject(actor.id,moved,45,[](const auto&,std::string& e){e="deliberate author preflight rejection";return false;}))return 4;
 auto saved=initial->ConfigureAdditionalActorPlacement(actor.id,moved,45,e);
 if(!saved){std::cerr<<e;return 5;}
 auto cold=NativeEditSession::Open(argv[1],e);
 if(!cold)return 6;
 const auto& got=cold->Project().additional_actors.front();
 if(got.binding.character_position!=moved||got.yaw_degrees!=45.F||got.binding.character_runtime_sha256!=actor.binding.character_runtime_sha256||
   got.binding.character_material_sha256!=actor.binding.character_material_sha256||got.binding.character_motion_sha256!=actor.binding.character_motion_sha256||
   cold->Project().character_runtime_sha256!=initial->Project().character_runtime_sha256)return 7;
 auto restored=cold->ConfigureAdditionalActorPlacement(actor.id,old_pos,old_yaw,e);
 if(!restored){std::cerr<<e;return 8;}
 auto reopened=NativeEditSession::Open(argv[1],e);
 if(!reopened||reopened->Project().additional_actors.front().binding.character_position!=old_pos||
   reopened->Project().additional_actors.front().yaw_degrees!=old_yaw)return 9;
 std::cout<<"successful placement, cold reopen, restore; original signed actor identity and dependency digests retained\n";
}
