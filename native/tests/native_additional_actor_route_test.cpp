#include "native_edit_session.h"
#include "native_project_files.h"
#include <iostream>
#include <limits>
#include <json.hpp>
int main(int argc,char** argv)
{
    if(argc!=2)return 2;
    std::string e;const std::filesystem::path path=argv[1];
    auto initial=NativeEditSession::Open(argv[1],e);
    if(!initial||initial->Project().additional_actors.size()!=1){std::cerr<<e;return 3;}
    const auto original=ReadNativeSourceFile(path);
    const auto actor=initial->Project().additional_actors.front();
    if(!actor.binding.character_route_goal)return 4;
    const auto goal=*actor.binding.character_route_goal;
    const auto moved=std::array{goal[0]+1.F,goal[1],goal[2]};
    auto reject=[&](std::string_view id,std::array<float,3> target,const NativeEditSession::DescriptorPreflight& preflight={}){
        auto r=initial->ConfigureAdditionalActorRouteGoal(id,target,e,preflight);
        std::cout<<"reject "<<id<<": "<<e<<std::endl;
        return !r&&ReadNativeSourceFile(path)==original;
    };
    if(!reject("missing",moved)||!reject(actor.id,goal)||!reject(actor.id,{12049.F,0,0})||
        !reject(actor.id,{std::numeric_limits<float>::quiet_NaN(),0,0})||
        !reject(actor.id,{12000.F,0,0})||!reject(actor.id,{goal[0],100.F,goal[2]})||
        !reject(actor.id,moved,[](const auto&,std::string& e){e="deliberate renderer preflight rejection";return false;}))return 5;
    auto saved=initial->ConfigureAdditionalActorRouteGoal(actor.id,moved,e);
    if(!saved){std::cerr<<e;return 6;}
    auto cold=NativeEditSession::Open(argv[1],e);
    if(!cold||cold->Project().additional_actors.front().binding.character_route_goal!=std::optional{moved})return 7;
    // Descriptor equality apart from the author's exact field, including all
    // signed motion refs, physical parameters, recipe and other placements.
    auto a=nlohmann::json::parse(original),b=nlohmann::json::parse(ReadNativeSourceFile(path));
    b["additional_actors"][0]["character"]["route_goal_meters"]=a["additional_actors"][0]["character"]["route_goal_meters"];
    if(a!=b)return 8;
    auto restored=cold->ConfigureAdditionalActorRouteGoal(actor.id,goal,e);
    if(!restored){std::cerr<<e;return 9;}
    auto reopened=NativeEditSession::Open(argv[1],e);
    if(!reopened||reopened->Project().additional_actors.front().binding.character_route_goal!=std::optional{goal})return 10;
    auto after=nlohmann::json::parse(ReadNativeSourceFile(path));
    // The existing descriptor writer serializes numeric floats as their
    // exact float32 value. Only the edited goal may differ lexically;
    // restore exact parsed goal and every unrelated JSON field.
    after["additional_actors"][0]["character"]["route_goal_meters"]=a["additional_actors"][0]["character"]["route_goal_meters"];
    if(after!=a)return 11;
    if(actor.binding.character_walk_support)
    {
        const auto exact=ReadNativeSourceFile(path);
        const auto chains=*reopened->Project().additional_actors.front().binding.character_walk_support;
        const float stride=*reopened->Project().additional_actors.front().binding.character_locomotion->walk_cycle_meters;
        auto candidate=chains;candidate[0].max_correction_m=.07F;
        const float next_stride=stride+.1F;
        auto reject_support=[&](float distance,const std::array<SupportSkinChain,2>& values,
            const NativeEditSession::DescriptorPreflight& prepare={}){
            return !reopened->ConfigureAdditionalActorSupportTuning(actor.id,distance,values,e,prepare)&&
                ReadNativeSourceFile(path)==exact;
        };
        auto invalid=chains;invalid[0].nodes[2]=invalid[1].nodes[2];
        if(!reject_support(stride,chains)||!reject_support(-1.F,candidate)||!reject_support(stride,invalid)||
            !reject_support(next_stride,candidate,[](const auto&,std::string& error){error="deliberate support preflight rejection";return false;}))return 12;
        auto changed=reopened->ConfigureAdditionalActorSupportTuning(actor.id,next_stride,candidate,e);
        if(!changed){std::cerr<<e;return 13;}
        auto cold_support=NativeEditSession::Open(argv[1],e);
        if(!cold_support||cold_support->Project().additional_actors.front().binding.character_walk_support!=std::optional{candidate}||
            cold_support->Project().additional_actors.front().binding.character_locomotion->walk_cycle_meters!=std::optional{next_stride})return 14;
        auto expected=nlohmann::json::parse(exact),actual=nlohmann::json::parse(ReadNativeSourceFile(path));
        auto& before=expected["additional_actors"][0]["character"]["locomotion"];
        auto& edited=actual["additional_actors"][0]["character"]["locomotion"];
        edited["walk_cycle_meters"]=before["walk_cycle_meters"];
        edited["walk_support"]=before["walk_support"];
        if(expected!=actual)return 15;
        auto restore=cold_support->ConfigureAdditionalActorSupportTuning(actor.id,stride,chains,e);
        if(!restore){std::cerr<<e;return 16;}
        auto final=NativeEditSession::Open(argv[1],e);
        if(!final||final->Project().additional_actors.front().binding.character_walk_support!=std::optional{chains}||
            final->Project().additional_actors.front().binding.character_locomotion->walk_cycle_meters!=std::optional{stride})return 17;
        std::cout<<"Routed support tuning cold-reopen, exact unrelated fields, invalid chain and renderer-preflight rollback passed."<<std::endl;
    }
    std::cout<<"Route goal saved, cold reopened and restored; exact float32 goal and every unrelated descriptor field and signed reference unchanged."<<std::endl;
}
