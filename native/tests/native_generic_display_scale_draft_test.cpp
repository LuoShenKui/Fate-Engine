#include "native_generic_display_scale_draft.h"
#include <json.hpp>
#include <picosha2.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
namespace fs=std::filesystem;using J=nlohmann::json;
using Draft=NativeGenericDisplayScaleDraft;
void Need(bool ok,std::string_view error){if(!ok)throw std::runtime_error(std::string(error));}
std::string Read(const fs::path& p){
    Need(fs::is_regular_file(fs::symlink_status(p))&&fs::file_size(p)<=1024U*1024U,"Exact bounded proof input.");
    std::ifstream in(p,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};
}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
Draft::Scales SourceScales(const fs::path& receipt){
    const auto bytes=Read(receipt);
    Need(Hash(bytes)=="6b61c630428f82f53f0f10dc0087b8f56a29fc1030a57b8d5820841875a8d31e","Actual Blender display scale proof digest.");
    const auto j=J::parse(bytes);const auto& track=j.at("component_track_draft");
    Need(track.at("node")=="WingA"&&track.at("interpolation")=="linear"&&track.at("keys").size()==5,"Exact actual source scale track.");
    Draft::Scales scales;
    for(unsigned i=0;i<5;++i){
        const auto& k=track.at("keys").at(i);Need(k.size()==4&&k.at(0).get<float>()==i*.25F,"Actual source phase.");
        scales[i]={k.at(1).get<float>(),k.at(2).get<float>(),k.at(3).get<float>()};
    }
    return scales;
}
J Rows(const Draft::Evaluation& e){
    J frames=J::array();
    for(const auto& f:e.frames){
        J skin=J::array();for(const auto& row:f.skin)skin.push_back({{"stream",row.stream},{"skin",row.skin},{"positions",row.positions}});
        frames.push_back({{"seconds",f.seconds},{"pose",f.pose},{"skin",skin}});
    }
    return {{"group_id",e.group_id},{"root_bone_id",e.root_bone_id},{"scales",e.scales},{"frames",frames},
        {"affected",e.affected_vertices},{"unaffected",e.unaffected_vertices},{"changed_frames",e.changed_frames},
        {"bounds",{{"center",e.bounds.center},{"radius",e.bounds.radius}}}};
}
}
int main(int argc,char** argv){
    try{
        Need(argc==6,"MODE PROJECT REVIEWED_SHA PROOF_OR_LAYER FRESH_OUTPUT_OR_LAYER_SHA");
        const std::string_view mode=argv[1];const auto project=fs::u8path(argv[2]);
        std::string error;auto draft=Draft::OpenSource(project,argv[3],error);Need(draft.has_value(),error);
        if(mode=="open"){
            auto e=draft->OpenSaved(fs::u8path(argv[4]),argv[5],error);Need(e.has_value(),error);
            std::cout<<Rows(*e).dump()<<'\n';return 0;
        }
        const auto scales=SourceScales(fs::u8path(argv[4]));const auto output=fs::u8path(argv[5]);
        Need(draft->Source().Source().glb_sha256=="f503a599050f25f01a827ff226faf3c156471b4c5af94fd2ba3f171d931799f8"&&
             draft->Source().Source().motion_sha256=="c1d0b98ff48d9c98ec5f16aa01608b59984b36a09fa08643677d1841c62249f3",
             "Actual committed generic rig and control-baked clip.");
        auto e=draft->Evaluate("wing-a",scales,error);Need(e.has_value(),error);
        Need(e->root_bone_id=="b:WingA"&&e->affected_vertices==9&&e->unaffected_vertices==45&&e->changed_frames==3,
             "Actual isolated wing scale key outcome.");
        const auto first=Rows(*e);
        if(mode=="wait-stale"){
            std::cout<<"retained-scale-layer-source-ready"<<std::endl;
            std::string signal;Need(bool(std::getline(std::cin,signal))&&signal=="source-mutated","Explicit disposable stale challenge.");
            Need(!draft->SaveAs(output,"wing-a",scales,error)&&!error.empty()&&!fs::exists(output),"Stale reviewed source must not publish scale layer.");
            auto retained=draft->Evaluate("wing-a",scales,error);
            Need(retained&&Rows(*retained)==first,"Retained immutable historical preview changed.");
            std::cout<<"retained-scale-layer-save-refused"<<std::endl;return 0;
        }
        Need(mode=="create","Unknown scale layer fixture mode.");
        const auto refused=[&](std::string_view group,const Draft::Scales& candidate){
            Need(!draft->Evaluate(group,candidate,error)&&!error.empty(),"Invalid scale proposal accepted.");
            auto retained=draft->Evaluate("wing-a",scales,error);
            Need(retained&&Rows(*retained)==first,"Prior local preview changed after refusal.");
        };
        refused("WingA",scales);refused("b:Chassis",scales);
        auto bad=scales;bad[1][0]=.74F;refused("wing-a",bad);
        bad=scales;bad[2][1]=1.26F;refused("wing-a",bad);
        bad=scales;bad[3][2]=std::numeric_limits<float>::quiet_NaN();refused("wing-a",bad);
        bad=scales;bad[4][0]=1.1F;refused("wing-a",bad);
        bad=scales;bad[0][0]=.9F;refused("wing-a",bad);
        bad.fill({1,1,1});auto neutral=draft->Evaluate("wing-a",bad,error);Need(neutral&&neutral->changed_frames==0,"Exact neutral local preview.");
        Need(!draft->SaveAs(output,"wing-a",bad,error)&&!fs::exists(output),"Zero-only scale layer publication refused.");
        Need(!draft->SaveAs(project.parent_path()/"forbidden.fate-display-scale.json","wing-a",scales,error)&&
             !fs::exists(project.parent_path()/"forbidden.fate-display-scale.json"),"Reviewed source root publication refused.");
        auto digest=draft->SaveAs(output,"wing-a",scales,error);Need(digest.has_value(),error);
        Need(Hash(Read(output))==*digest,"Actual exclusive published digest.");
        Need(!draft->SaveAs(output,"wing-a",scales,error)&&Hash(Read(output))==*digest,"Occupied layer never replaced.");
        Need(!draft->OpenSaved(output,std::string(64,'0'),error),"Wrong unsigned layer digest refused.");
        auto cold=Draft::OpenSource(project,argv[3],error);Need(cold.has_value(),error);
        auto again=cold->OpenSaved(output,*digest,error);Need(again&&Rows(*again)==first,"Actual cold exact scale rederivation.");
        auto edited=scales;edited[2]={1.05F,.95F,1.15F};auto change=draft->Evaluate("wing-a",edited,error);
        auto retained=draft->Evaluate("wing-a",scales,error);
        Need(change&&retained&&Rows(*change)!=first&&Rows(*retained)==first,"Actual independent per-key edit and unchanged prior layer.");
        const auto edited_file=output.parent_path()/"edited.fate-display-scale.json";
        auto edited_digest=draft->SaveAs(edited_file,"wing-a",edited,error);Need(edited_digest.has_value(),error);
        auto edited_cold=cold->OpenSaved(edited_file,*edited_digest,error);
        Need(edited_cold&&Rows(*edited_cold)==Rows(*change)&&Hash(Read(output))==*digest,"Edited actual local key Save As and cold; original layer immutable.");
        std::cout<<J{{"draft_sha256",*digest},{"evaluation",first},{"edited_sha256",*edited_digest},{"edited_evaluation",Rows(*change)}}.dump()<<'\n';return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
