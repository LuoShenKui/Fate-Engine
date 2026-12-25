#include "native_edit_session.h"
#include "native_project_files.h"
#include <iostream>
#include <json.hpp>
int main(int argc,char** argv)
{
    if(argc!=2)return 2;
    std::string e;const std::filesystem::path path=argv[1];
    auto initial=NativeEditSession::Open(argv[1],e);
    if(!initial||initial->Project().additional_actors.size()!=1){std::cerr<<e;return 3;}
    const auto original=ReadNativeSourceFile(path);
    const auto actor=initial->Project().additional_actors.front();
    if(!actor.binding.character_route_goal||!actor.binding.character_locomotion)return 4;
    const auto pos=actor.binding.character_position;const auto yaw=actor.yaw_degrees;
    const auto moved=std::array{pos[0]+.2F,pos[1],pos[2]};
    const auto reject=[&](std::array<float,3> target,const NativeEditSession::DescriptorPreflight& prep={}){
        auto r=initial->ConfigureAdditionalActorPlacement(actor.id,target,yaw,e,prep);
        const bool unchanged=ReadNativeSourceFile(path)==original;
        std::cout<<"routed placement "<<target[0]<<','<<target[1]<<','<<target[2]<<": stored="<<bool(r)
            <<" unchanged="<<unchanged<<" diagnostic="<<e<<std::endl;
        return !r&&unchanged;
    };
    if(!reject({12000.F,pos[1],pos[2]})||!reject({pos[0],100.F,pos[2]})||
        !reject(moved,[](const auto&,std::string& err){err="test preflight rejection";return false;}))return 5;
    auto written=initial->ConfigureAdditionalActorPlacement(actor.id,moved,yaw,e);
    if(!written){std::cerr<<e;return 6;}
    auto cold=NativeEditSession::Open(argv[1],e);
    if(!cold)return 7;
    auto next=cold->Project().additional_actors.front();
    if(next.binding.character_position!=moved||next.binding.character_route_goal!=actor.binding.character_route_goal||next.yaw_degrees!=yaw)return 8;
    auto a=nlohmann::json::parse(original),b=nlohmann::json::parse(ReadNativeSourceFile(path));
    b["additional_actors"][0]["character"]["position_meters"]=a["additional_actors"][0]["character"]["position_meters"];
    if(a!=b)return 9;
    auto restored=cold->ConfigureAdditionalActorPlacement(actor.id,pos,yaw,e);
    if(!restored){std::cerr<<e;return 10;}
    auto again=NativeEditSession::Open(argv[1],e);
    if(!again||again->Project().additional_actors.front().binding.character_position!=pos)return 11;
    b=nlohmann::json::parse(ReadNativeSourceFile(path));
    b["additional_actors"][0]["character"]["position_meters"]=a["additional_actors"][0]["character"]["position_meters"];
    if(a!=b)return 12;
    std::cout<<"Routed start saved, cold reopened, restored; route goal and all other signed fields unchanged."<<std::endl;
}
