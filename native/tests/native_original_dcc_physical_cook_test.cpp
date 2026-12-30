#include "native_original_character_cook.h"
#include "native_project_files.h"
#include <set>
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace {
using Json=nlohmann::json;
namespace fs=std::filesystem;
std::string Read(const fs::path& p){
    std::ifstream f(p,std::ios::binary);
    if(!f)throw std::runtime_error("Cannot read "+p.string());
    return {std::istreambuf_iterator<char>{f},{}};
}
std::string Hash(const std::string& bytes){return picosha2::hash256_hex_string(bytes.begin(),bytes.end());}
void Need(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
const SkinnedPrimitive& Head(const SkinnedCharacter& a){
    const auto i=std::ranges::find_if(a.primitives,[&](const auto& p){return a.node_names[p.node]=="Fate_Head_Base_v01";});
    if(i==a.primitives.end())throw std::runtime_error("Missing original DCC head");return *i;
}
bool EqualV(const SkinVertex& a,const SkinVertex& b){
    return a.position==b.position&&a.normal==b.normal&&a.uv0==b.uv0&&a.joints==b.joints&&a.weights==b.weights;
}
struct ClosureOnly final:NativeProjectFileAccess{
    explicit ClosureOnly(fs::path p):root(fs::canonical(p)){}
    fs::path root;std::set<fs::path> read;
    void BeforeRead(const fs::path& p)override{
        auto rel=fs::canonical(p).lexically_relative(root);
        Need(!rel.empty()&&!rel.has_root_path()&&*rel.begin()!=".."&&rel!=".",
             "Native relocation read outside copied Project root");read.insert(rel);
    }
    void AfterRead(const fs::path&,std::string_view)override{}
};
}
int main(int argc,char** argv)
{
    if(argc==3&&std::string_view(argv[1])=="--verify-relocated"){
        try{
            const auto path=fs::absolute(argv[2]);ClosureOnly gate(path.parent_path());std::string error;
            auto p=LoadNativeProjectWithFileAccess(path.string().c_str(),error,gate);
            if(!p)throw std::runtime_error("Independent relocated native load: "+error);
            Need(p->character&&p->character_binds_player&&p->character_locomotion&&p->character_walk_support&&
                 p->character_pose_hz==12&&p->character->expressions.size()==2&&
                 std::ranges::any_of(p->character->garment_contacts,[](const auto& x){return x.jolt_cloth;}),
                 "Relocated physical expression/motion contract missing");
            const auto& head=Head(*p->character);
            auto w=CharacterExpressionWeights(*p->character,head,std::array{
                CharacterExpressionAmount{"blink",.5F},CharacterExpressionAmount{"smile",1.F}});
            Need(w.has_value()&&head.morph_targets.size()==2&&p->character->vertex_streams[head.vertex_stream].size()==6,
                 "Relocated DCC head expression data unavailable");
            std::cout<<"Independent relocated native Project loaded with "<<gate.read.size()<<
                " closure-only files; GLB SHA256 "<<p->character_runtime_sha256<<'\n';return 0;
        }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
    }
    if(argc!=4)return 1;
    try{
        const auto source=fs::absolute(argv[1]),physical=fs::absolute(argv[2]),output=fs::absolute(argv[3]);
        const auto source_bytes=Read(source),template_bytes=Read(physical);
        const auto tpl_json=Json::parse(template_bytes),src_json=Json::parse(source_bytes);
        std::string error;NativeProjectSource captured;
        auto a=LoadNativeProject(source.string().c_str(),error,&captured);
        if(!a)throw std::runtime_error("Editable source loader: "+error);
        auto t=LoadNativeProject(physical.string().c_str(),error);
        if(!t)throw std::runtime_error("Recovered physical template loader: "+error);
        Need(a->character&&t->character&&a->scene_runtime_sha256==t->scene_runtime_sha256,
            "Scene/character baseline mismatch");
        Need(t->character_binds_player&&t->character_locomotion&&t->character_walk_support&&t->character_pose_hz==12&&
            std::ranges::any_of(t->character->garment_contacts,[](const auto& x){return x.jolt_cloth;}),
            "Missing historical physical/motion gate");
        Need(!a->character_binds_player&&a->character->garment_contacts.empty()&&a->character->expressions.size()==2,
            "Editable independent head must be nonphysical v3 expression source");
        auto wrong=output;wrong+=".wrong-template";
        Need(!CookOriginalCharacterProject(captured,*a,physical,wrong,error,std::string(64,'0'))&&
            !fs::exists(wrong)&&!fs::exists(fs::path(wrong).concat(".fate-cook-pending")),
            "Template digest negative did not reject atomically");
        auto cooked=CookOriginalCharacterProject(captured,*a,physical,output,error,Hash(template_bytes));
        if(!cooked)throw std::runtime_error("Actual physical Project Cook: "+error);
        auto q=LoadNativeProject(cooked->string().c_str(),error);
        if(!q)throw std::runtime_error("Cold cooked Project reload: "+error);
        const auto result=Json::parse(Read(*cooked));
        const auto& in=tpl_json.at("character");const auto& out=result.at("character");
        Need(q->character&&q->character_binds_player&&q->character_locomotion&&q->character_walk_support&&
            q->character_pose_hz==12&&q->scene_runtime_sha256==t->scene_runtime_sha256&&q->character_identity_sha256.empty(),
            "Physical reload lost original player or scene contract");
        Need(std::ranges::any_of(q->character->garment_contacts,[](const auto& x){return x.jolt_cloth;}),
            "Physical reload lost native Jolt contact binding");
        Need(in["locomotion"]==out["locomotion"]&&in["presentation_pose_hz"]==out["presentation_pose_hz"],
            "Recovered signed original locomotion or walk-support settings changed");
        for(const auto* role:{"idle","move","air"}){
            const auto& ref=out["locomotion"][role];const auto path=ref["path"].get<std::string>();
            const auto before=Read(physical.parent_path()/path),after=Read(cooked->parent_path()/path);
            Need(before==after&&Hash(after)==ref["sha256"].get<std::string>(),"Recovered original signed motion bytes changed");
        }
        const auto physical_material=Json::parse(Read(physical.parent_path()/in["material_profile"]["path"].get<std::string>()));
        const auto material=Json::parse(Read(cooked->parent_path()/out["material_profile"]["path"].get<std::string>()));
        const auto& x=physical_material["materials"]["Fate_Original_Pleated_Skirt"]["garment_contact"];
        const auto& y=material["materials"]["Fate_Original_Pleated_Skirt"]["garment_contact"];
        Need(x==y&&y["jolt_cloth"]==true,"Exact recovered garment role lost");
        Need(physical_material["materials"]["Fate_Head_Skin"]["face_field"]["sha256"]==
            material["materials"]["Fate_Head_Skin"]["face_field"]["sha256"],
            "Original signed face field not preserved");
        Need(src_json["character"]["facial_presentation"]==out["facial_presentation"]&&q->character->expressions.size()==2,
            "Authored facial presentation replaced by legacy template");
        const auto& h=Head(*a->character),&k=Head(*q->character);
        Need(a->character->vertex_streams[h.vertex_stream].size()==6&&q->character->vertex_streams[k.vertex_stream].size()==6&&
            h.morph_targets.size()==3&&k.morph_targets.size()==2,"New independent source topology or targets changed");
        unsigned moved=0;
        for(float blink:{0.F,.25F,.5F,1.F})for(float smile:{0.F,.5F,1.F}){
            const std::array mix{CharacterExpressionAmount{"blink",blink},CharacterExpressionAmount{"smile",smile}};
            const auto wa=CharacterExpressionWeights(*a->character,h,mix),wb=CharacterExpressionWeights(*q->character,k,mix);
            Need(wa&&wb,"Cooked expression mix unavailable");
            for(std::size_t i=0;i<6;++i){
                const auto u=BlendCharacterVertex(*a->character,h,i,*wa),v=BlendCharacterVertex(*q->character,k,i,*wb);
                Need(u&&v&&EqualV(*u,*v),"Physical Cook changed genuine authored expression vertices");
                moved+=u->position!=a->character->vertex_streams[h.vertex_stream][i].position;
            }
        }
        Need(moved>0&&Read(source)==source_bytes&&Read(physical)==template_bytes,
            "Input files changed or no actual expression displacement");
        std::cout<<"Actual physical Cook, cold Project reload, unchanged signed idle/move/air bytes + support/12Hz + Jolt garment role, "
                 <<"new six-vertex v3 head mixed 12 states exact; moved samples "<<moved<<"\n"
                 <<"Cooked Project "<<cooked->string()<<"\n"
                 <<"Cooked GLB SHA256 "<<q->character_runtime_sha256<<"\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
