#include "native_edit_session.h"
#include "native_project_files.h"
#include <json.hpp>
#include <filesystem>
#include <iostream>
#include <limits>
#include <fstream>

int main(int argc,char** argv)
{
    if(argc!=2)return 1;
    const std::filesystem::path project=argv[1];std::string error;
    const auto original=NativeEditSession::Open(argv[1],error);
    if(!original||!original->Project().character_locomotion||!original->Project().character_locomotion->turn_steps)return 2;
    const auto saved=original->PlayerTurnAuthoring();
    if(!saved||!saved->rate||!saved->drive||!saved->clips)return 3;
    const auto before=ReadNativeSourceFile(project);
    const auto doc=nlohmann::ordered_json::parse(before);
    const auto root=project.parent_path();
    const auto recipe=root/std::filesystem::u8path(doc.at("recipe").get<std::string>());
    const auto recipe_before=ReadNativeSourceFile(recipe);
    std::array<std::string,2> clips_before;
    for(unsigned i=0;i<2;++i)clips_before[i]=ReadNativeSourceFile(root/(*saved->clips)[i]);
    const auto same_assets=[&]{return ReadNativeSourceFile(recipe)==recipe_before&&
        ReadNativeSourceFile(root/(*saved->clips)[0])==clips_before[0]&&ReadNativeSourceFile(root/(*saved->clips)[1])==clips_before[1];};
    auto invalid=*saved;invalid.rate=std::numeric_limits<float>::quiet_NaN();
    if(original->ConfigurePlayerTurn(invalid,error)||ReadNativeSourceFile(project)!=before)return 4;
    invalid=*saved;invalid.drive.reset();
    if(original->ConfigurePlayerTurn(invalid,error)||ReadNativeSourceFile(project)!=before)return 5;
    invalid=*saved;(*invalid.clips)[0]="missing.motion.json";
    if(original->ConfigurePlayerTurn(invalid,error)||ReadNativeSourceFile(project)!=before)return 6;
    invalid=*saved;(*invalid.clips)[0]="../outside.motion.json";
    if(original->ConfigurePlayerTurn(invalid,error)||ReadNativeSourceFile(project)!=before)return 7;
    invalid=*saved;invalid.rate=600.F;invalid.drive->rate_degrees_per_second=600.F;
    if(original->ConfigurePlayerTurn(invalid,error)||ReadNativeSourceFile(project)!=before)return 8;
    auto clear=*saved;clear.clips.reset();bool inspected=false;
    if(original->ConfigurePlayerTurn(clear,error,[&](const NativeProject& p,std::string& why){
        inspected=p.character_locomotion&&!p.character_locomotion->turn_steps&&p.character_turn_drive==saved->drive;
        why="Deliberate viewport rejection.";return false;
    })||!inspected||ReadNativeSourceFile(project)!=before||!same_assets())return 9;
    const auto cleared=original->ConfigurePlayerTurn(clear,error);
    const auto cold=NativeEditSession::Open(argv[1],error);
    if(!cleared||!cold||cold->Project().character_locomotion->turn_steps||cold->Project().character_turn_drive!=saved->drive||!same_assets()){std::cerr<<error;return 10;}
    auto compare=nlohmann::ordered_json::parse(ReadNativeSourceFile(project));
    auto& loc=compare.at("character").at("locomotion");
    loc["turn_positive"]=doc.at("character").at("locomotion").at("turn_positive");
    loc["turn_negative"]=doc.at("character").at("locomotion").at("turn_negative");
    // ordered_json equality reflects ordering; compare semantic values.
    if(nlohmann::json::parse(compare.dump())!=nlohmann::json::parse(before))return 11;
    const auto cleared_bytes=ReadNativeSourceFile(project);
    if(original->ConfigurePlayerTurn(clear,error)||ReadNativeSourceFile(project)!=cleared_bytes)return 12;
    auto altered=clear;altered.rate=600.F;altered.drive->rate_degrees_per_second=600.F;
    const auto tuned=cold->ConfigurePlayerTurn(altered,error);
    if(!tuned||tuned->Project().character_turn_rate_degrees_per_second!=altered.rate||!same_assets()){std::cerr<<error;return 13;}
    const auto reb=tuned->ConfigurePlayerTurn(*saved,error);
    const auto reopened=NativeEditSession::Open(argv[1],error);
    if(!reb||!reopened||!reopened->Project().character_locomotion->turn_steps||reopened->Project().character_turn_drive!=saved->drive||!same_assets()){std::cerr<<error;return 14;}
    if(nlohmann::json::parse(ReadNativeSourceFile(project))!=nlohmann::json::parse(before))return 15;
    const auto paths=reopened->PlayerMotionPaths();
    if(!paths)return 16;
    std::array<std::filesystem::path,3> base_paths;
    for(unsigned i=0;i<3;++i)base_paths[i]=std::filesystem::u8path(paths->locomotion[i]);
    const auto final=ReadNativeSourceFile(project);
    const auto& loc_params=*reopened->Project().character_locomotion;
    if(reopened->ConfigurePlayerLocomotion(base_paths,loc_params.move_speed_mps+.1F,loc_params.blend_seconds,error)||
        ReadNativeSourceFile(project)!=final||!same_assets())return 17;
    // Explicit clear all requires no remaining duplicate fields.
    const auto plain=reopened->ConfigurePlayerTurn({},error);
    const auto plain_cold=NativeEditSession::Open(argv[1],error);
    if(!plain||!plain_cold||plain_cold->Project().character_locomotion->turn_steps||
        plain_cold->Project().character_turn_rate_degrees_per_second||plain_cold->Project().character_turn_drive||!same_assets())return 18;
    std::cout<<"Native player-turn authoring: atomic clear/rebind, bad paths and policies, stale save, viewport rejection, unchanged Recipe/assets, cold reopen passed\n";
}
