#include "native_original_character_cook.h"
#include "native_project_files.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>

namespace {
namespace fs=std::filesystem;
using J=nlohmann::json;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
bool Digest(std::string_view s){
    return s.size()==64&&std::ranges::all_of(s,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});
}
std::string Utf8(const fs::path& p){auto s=p.u8string();return {s.begin(),s.end()};}
std::string Read(const fs::path& p){
    std::ifstream f(p,std::ios::binary);
    Need(bool(f),"Cannot read reviewed file");
    return {std::istreambuf_iterator<char>{f},{}};
}
struct Closure final:NativeProjectFileAccess{
    explicit Closure(const fs::path& p):root(fs::canonical(p.parent_path())){}
    fs::path root;
    std::map<std::string,std::string> files;
    std::string Relative(const fs::path& p)const{
        const auto r=fs::canonical(p).lexically_relative(root);
        Need(!r.empty()&&!r.has_root_path()&&*r.begin()!=".."&&r!=".",
             "Reviewed Project dependency leaves its private root");
        const auto text=r.generic_u8string();return {text.begin(),text.end()};
    }
    void BeforeRead(const fs::path& p)override{(void)Relative(p);}
    void AfterRead(const fs::path& p,std::string_view bytes)override{
        const auto name=Relative(p),sha=Hash(bytes);
        const auto [i,inserted]=files.try_emplace(name,sha);
        Need(inserted||i->second==sha,"Reviewed dependency changed during load");
    }
    std::string Exact(const fs::path& p)const{
        const auto i=files.find(Relative(p));
        Need(i!=files.end(),"Requested descriptor was not consumed by the native loader");
        auto bytes=Read(p);Need(Hash(bytes)==i->second,"Reviewed byte revision changed");
        return bytes;
    }
    std::string DigestAll()const{
        J j=files;return Hash(j.dump());
    }
};
fs::path RelativeInput(const J& value){
    const auto s=value.get<std::string>();
    Need(!s.empty()&&s.find('\\')==std::string::npos,"Invalid reviewed descriptor path");
    auto p=fs::u8path(s);
    Need(!p.is_absolute()&&!p.has_root_path()&&
        std::ranges::all_of(p,[](const auto& part){return part!="."&&part!=".."&&!part.empty();}),
        "Invalid reviewed descriptor path");
    return p;
}
bool OriginalManifest(const J& m){
    return m.at("license").at("id")=="Fate-Internal-Original"&&
        m.at("license").at("redistribution")==false&&
        std::ranges::any_of(m.at("semantic").at("tags"),[](const auto& t){return t=="fate-original";});
}
struct Review{
    NativeProject source;
    NativeProjectSource revision;
    J receipt;
};
Review Inspect(const fs::path& source_path,const fs::path& template_path,std::string_view bound_sha){
    Need(Digest(bound_sha)&&source_path!=template_path,"Explicit distinct reviewed Project paths and bound GLB digest required");
    Closure source_gate(source_path),template_gate(template_path);
    std::string error;
    auto a=LoadNativeProjectWithFileAccess(Utf8(source_path).c_str(),error,source_gate);
    if(!a)throw std::runtime_error("Editable Project review rejected: "+error);
    auto t=LoadNativeProjectWithFileAccess(Utf8(template_path).c_str(),error,template_gate);
    if(!t)throw std::runtime_error("Physical template review rejected: "+error);
    Need(a->character&&!a->empty_scene&&a->additional_actors.empty()&&!a->character_binds_player&&
         a->character->garment_contacts.empty()&&a->character_runtime_sha256==bound_sha,
         "Editable Project must already bind the exact preflighted original DCC GLB, without live physics");
    Need(t->character&&t->character_binds_player&&t->additional_actors.empty()&&t->character_locomotion&&t->character_walk_support&&
        std::ranges::any_of(t->character->garment_contacts,[](const auto& c){return c.jolt_cloth;}),
        "Reviewed physical template must retain original player motion/WalkSupport/Jolt binding");
    Need(a->scene_runtime_sha256==t->scene_runtime_sha256,"Editable and physical Projects do not share the same scene");
    const auto source_bytes=source_gate.Exact(source_path),template_bytes=template_gate.Exact(template_path);
    const auto s=J::parse(source_bytes),u=J::parse(template_bytes);
    Need(OriginalManifest(J::parse(source_gate.Exact(source_gate.root/RelativeInput(s.at("character").at("asset_manifest")))))&&
         OriginalManifest(J::parse(template_gate.Exact(template_gate.root/RelativeInput(u.at("character").at("asset_manifest"))))),
         "Reviewed DCC Projects must be private owner-original Fate assets");
    const auto recipe=fs::canonical(source_gate.root/RelativeInput(s.at("recipe")));
    const auto recipe_bytes=source_gate.Exact(recipe);
    Review result{std::move(*a),{source_path,source_bytes,recipe,recipe_bytes},J::object()};
    result.receipt={
        {"schema",1},{"stage","review"},{"bound_glb_sha256",bound_sha},
        {"source_project_sha256",Hash(source_bytes)},{"template_project_sha256",Hash(template_bytes)},
        {"source_closure_sha256",source_gate.DigestAll()},{"template_closure_sha256",template_gate.DigestAll()},
        {"source_file_count",source_gate.files.size()},{"template_file_count",template_gate.files.size()},
        {"template_character_sha256",t->character_runtime_sha256},{"scene_sha256",result.source.scene_runtime_sha256},
        {"native_loader_verified",true},{"physical_prerequisites_verified",true},{"native_cook_verified",false},
        {"visual_accepted",false},{"redistribution",false}
    };
    result.receipt["review_sha256"]=Hash(result.receipt.dump());
    return result;
}
struct Pending{
    fs::path p;bool own=false;
    ~Pending(){if(own){std::error_code ec;fs::remove_all(p,ec);}}
};
void WriteNew(const fs::path& p,std::string_view s){
    Need(!fs::exists(p),"Workflow receipt already exists");
    std::ofstream f(p,std::ios::binary);Need(bool(f),"Cannot write private Cook receipt");
    f.write(s.data(),static_cast<std::streamsize>(s.size()));f.close();Need(bool(f),"Private Cook receipt write failed");
}
}
int main(int argc,char** argv){
    try{
        Need(argc>=2,"Usage: review <source-project> <physical-template> <bound-glb-sha256>; or cook <source-project> <physical-template> <bound-glb-sha256> <approved-review-sha256> <new-output-directory>");
        const std::string_view mode(argv[1]);
        Need((mode=="review"&&argc==5)||(mode=="cook"&&argc==7),"Invalid explicit reviewed workflow arguments");
        const auto source=fs::canonical(fs::u8path(argv[2])),physical=fs::canonical(fs::u8path(argv[3]));
        const std::string_view bound_sha(argv[4]);
        auto review=Inspect(source,physical,bound_sha);
        if(mode=="review"){std::cout<<review.receipt.dump(2)<<'\n';return 0;}
        const std::string_view approved(argv[5]);
        Need(Digest(approved)&&review.receipt.at("review_sha256").get<std::string>()==approved,
             "Reviewed source/template closure changed or exact approval digest missing");
        const auto requested=fs::absolute(fs::u8path(argv[6])).lexically_normal();
        Need(fs::is_directory(requested.parent_path())&&!fs::exists(requested),"Choose a new Cook destination with an existing parent");
        const auto output=fs::canonical(requested.parent_path())/requested.filename();
        Need(!fs::exists(output),"Cook output exists");
        Pending pending{fs::path(output).concat(".fate-reviewed-pending")};
        Need(fs::create_directory(pending.p),"Reviewed Cook staging slot occupied");pending.own=true;
        std::string error;
        auto candidate=CookOriginalCharacterProject(review.revision,review.source,physical,pending.p/"candidate",
            error,review.receipt.at("template_project_sha256").get<std::string>());
        if(!candidate)throw std::runtime_error("Reviewed original Cook rejected: "+error);
        // Preserve review consistency even across the real native Cook's
        // internal temporary directory publication: nothing reaches the
        // requested destination until full source/template digests match again.
        auto again=Inspect(source,physical,bound_sha);
        Need(again.receipt==review.receipt,"Reviewed inputs changed during Cook");
        Closure gate(*candidate);
        auto cooked=LoadNativeProjectWithFileAccess(Utf8(*candidate).c_str(),error,gate);
        if(!cooked)throw std::runtime_error("Reviewed Cook closure reload rejected: "+error);
        Need(cooked->character&&cooked->character_binds_player&&cooked->character_locomotion&&cooked->character_walk_support&&
            cooked->scene_runtime_sha256==review.source.scene_runtime_sha256&&
            std::ranges::any_of(cooked->character->garment_contacts,[](const auto& c){return c.jolt_cloth;}),
            "Cooked Project lost reviewed physical closure");
        J receipt={{"schema",1},{"stage","cooked"},{"approved_review_sha256",approved},
            {"bound_glb_sha256",bound_sha},{"cooked_glb_sha256",cooked->character_runtime_sha256},
            {"cooked_project_sha256",Hash(gate.Exact(*candidate))},{"cooked_closure_sha256",gate.DigestAll()},
            {"cooked_file_count",gate.files.size()},{"native_loader_verified",true},{"native_cook_verified",true},
            {"visual_accepted",false},{"physical_simulation_verified",false},{"redistribution",false}};
        WriteNew(candidate->parent_path()/"reviewed-cook-receipt.json",receipt.dump(2)+"\n");
        Need(!fs::exists(output),"Cook destination appeared during staging");
        fs::rename(candidate->parent_path(),output);
        std::cout<<receipt.dump(2)<<'\n';return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
