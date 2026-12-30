// Low-level private candidate revision command. The Python reviewed pigment
// binder independently checks artist provenance, actual UV0 and full approval.
#include "native_edit_session.h"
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

namespace {
namespace fs=std::filesystem;
using J=nlohmann::json;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
bool Digest(std::string_view s){return s.size()==64&&std::ranges::all_of(s,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});}
std::string Text(const fs::path& p){const auto s=p.generic_u8string();return {s.begin(),s.end()};}
std::string Read(const fs::path& p,std::uintmax_t limit=512U*1024U*1024U){
    Need(fs::is_regular_file(fs::symlink_status(p))&&fs::file_size(p)>0&&fs::file_size(p)<=limit,"Reviewed input must be a bounded ordinary file");
    std::ifstream f(p,std::ios::binary);Need(bool(f),"Cannot read reviewed input");
    std::string b{std::istreambuf_iterator<char>{f},{}};Need(!f.bad()&&b.size()==fs::file_size(p),"Reviewed input changed while reading");return b;
}
fs::path Relative(const std::string& s){
    auto p=fs::u8path(s);Need(!s.empty()&&s.find('\\')==std::string::npos&&!p.has_root_path()&&
        std::ranges::all_of(p,[](const auto& c){return c!="."&&c!=".."&&!c.empty();}),"Invalid Project-relative reviewed path");return p;
}
struct Closure final:NativeProjectFileAccess{
    explicit Closure(const fs::path& p):root(fs::canonical(p.parent_path())){}
    fs::path root;
    std::map<std::string,std::string> files;
    std::string Name(const fs::path& p)const{
        auto a=fs::absolute(p).lexically_normal(),c=fs::canonical(p);
        auto r=c.lexically_relative(root);
        Need(a==c&&!r.empty()&&!r.has_root_path()&&*r.begin()!=".."&&r!=".","Reviewed dependency is outside private root or uses symlink");
        return Text(r);
    }
    void BeforeRead(const fs::path& p)override{(void)Name(p);}
    void AfterRead(const fs::path& p,std::string_view b)override{
        auto [i,added]=files.try_emplace(Name(p),Hash(b));Need(added||i->second==Hash(b),"Reviewed dependency changed during native load");
    }
    std::string Exact(const fs::path& p)const{
        auto i=files.find(Name(p));Need(i!=files.end(),"Requested file is not consumed by native Project");
        auto b=Read(p);Need(Hash(b)==i->second,"Reviewed dependency changed");return b;
    }
};
struct Review{Closure closure;J receipt;fs::path profile;};
Review Inspect(const fs::path& path,std::string_view glb,std::string_view slot,std::string_view field){
    Need(Digest(glb)&&Digest(field)&&slot=="Fate_Head_Skin","Exact canonical Face slot and reviewed hashes required");
    Closure gate(path);std::string error;
    const auto project=LoadNativeProjectWithFileAccess(Text(path).c_str(),error,gate);
    if(!project)throw std::runtime_error("Original Project review rejected: "+error);
    Need(project->character&&!project->empty_scene&&!project->character_binds_player&&project->additional_actors.empty()&&
         project->character->garment_contacts.empty()&&project->character_runtime_sha256==glb,
        "Choose an editable, nonphysical, single original actor binding the exact reviewed GLB");
    auto doc=J::parse(gate.Exact(path));auto& actor=doc.at("character");
    auto m=J::parse(gate.Exact(gate.root/Relative(actor.at("asset_manifest").get<std::string>())));
    Need(m.at("license").at("id")=="Fate-Internal-Original"&&m.at("license").at("redistribution")==false&&
         std::ranges::any_of(m.at("semantic").at("tags"),[](const auto& t){return t=="fate-original";}),
        "Reviewed pigment revision requires private owner-original Fate actor");
    auto profile=gate.root/Relative(actor.at("material_profile").at("path").get<std::string>());
    auto p=J::parse(gate.Exact(profile));
    auto& f=p.at("materials").at(slot).at("face_field");
    Need(!f.contains("uv_rect")&&f.at("sha256")!=field,
        "Existing full-UV0 Face field required; atlas or unchanged resource refused");
    const auto& materials=project->character->materials;
    const auto item=std::ranges::find(materials,slot,&CharacterMaterial::name);
    Need(item!=materials.end()&&item->semantic=="Skin"&&item->region=="Face"&&item->face_field&&
         !item->face_field->uv_rect&&f.at("head")=="Fate_Head",
         "Existing signed Skin/Face field on the canonical head rig is required");
    J receipt={{"version",1},{"kind","native_face_field_revision_review"},{"project_sha256",Hash(gate.Exact(path))},
        {"closure_sha256",Hash(J(gate.files).dump())},{"asset_sha256",glb},{"profile_sha256",Hash(gate.Exact(profile))},
        {"slot",slot},{"old_field_sha256",f.at("sha256")},{"new_field_sha256",field},
        {"face_parameters",f},{"file_count",gate.files.size()},{"native_loader_verified",true},{"visual_accepted",false}};
    receipt["review_sha256"]=Hash(receipt.dump());
    return {std::move(gate),std::move(receipt),std::move(profile)};
}
void WriteNew(const fs::path& p,std::string_view bytes){
    Need(!fs::exists(p)&&!fs::is_symlink(p),"Candidate path already exists");
    std::ofstream f(p,std::ios::binary);Need(bool(f),"Cannot write candidate file");
    f.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));f.close();Need(bool(f),"Incomplete candidate file");
}
struct Pending {fs::path path;bool owned=false;~Pending(){if(owned){std::error_code ec;fs::remove_all(path,ec);}}};
}
int main(int argc,char** argv){
    try{
        Need(argc>=2,"Expected review or apply command");
        std::string_view mode=argv[1];
        Need((mode=="review"&&argc==6)||(mode=="apply"&&argc==9),
            "review PROJECT GLB_SHA SLOT FIELD_SHA; apply PROJECT GLB_SHA SLOT FIELD_SHA RESOURCE NATIVE_APPROVAL_SHA OUTPUT");
        auto source=fs::canonical(fs::u8path(argv[2]));std::string_view glb=argv[3],slot=argv[4],field=argv[5];
        auto review=Inspect(source,glb,slot,field);
        if(mode=="review"){std::cout<<review.receipt.dump(2)<<'\n';return 0;}
        Need(Digest(argv[7])&&review.receipt.at("review_sha256")==argv[7],"Explicit exact native review approval missing or stale");
        const auto bytes=Read(fs::u8path(argv[6]),1024U*1024U);Need(Hash(bytes)==field,"Reviewed Face resource SHA mismatch");
        auto output=fs::absolute(fs::u8path(argv[8])).lexically_normal();
        Need(fs::canonical(output.parent_path())==output.parent_path()&&!fs::exists(output)&&!fs::is_symlink(output),
            "Choose new private output directory with existing ordinary parent");
        auto relative=output.lexically_relative(review.closure.root);
        Need(relative.empty()||*relative.begin()=="..","Output must be outside reviewed Project root");
        Pending pending{fs::path(output).concat(".fate-pigment-pending")};
        Need(fs::create_directory(pending.path),"Private candidate staging slot already occupied");pending.owned=true;
        for(const auto& [path,digest]:review.closure.files){
            const auto dest=pending.path/Relative(path);fs::create_directories(dest.parent_path());
            const auto raw=review.closure.Exact(review.closure.root/Relative(path));WriteNew(dest,raw);
        }
        const auto candidate=pending.path/source.filename();
        auto image=pending.path/review.profile.lexically_relative(review.closure.root).parent_path()/("artist-face-field-"+std::string(field)+".png");
        WriteNew(image,bytes);
        std::string error;
        auto session=NativeEditSession::Open(Text(candidate).c_str(),error);
        if(!session)throw std::runtime_error("Private candidate load rejected: "+error);
        auto verify=[&](const NativeProject& project,std::string& diagnostic){
            if(!project.character||project.character_runtime_sha256!=glb){diagnostic="Candidate changed actor GLB";return false;}
            const auto& c=*project.character;
            const auto m=std::ranges::find(c.materials,slot,&CharacterMaterial::name);
            if(m==c.materials.end()||!m->face_field||m->face_field->uv_rect||
               m->face_field->image>=c.images.size()){diagnostic="Candidate lost full UV0 Face field";return false;}
            const auto& pixels=c.images.at(m->face_field->image).encoded;
            if(pixels.size()!=bytes.size()||Hash({reinterpret_cast<const char*>(pixels.data()),pixels.size()})!=field){
                diagnostic="Candidate decoded binding did not load reviewed field bytes";return false;}
            return true;
        };
        auto changed=session->ConfigureReviewedFaceFieldResource(slot,field,error,verify);
        if(!changed)throw std::runtime_error("Signed candidate material revision rejected: "+error);
        Closure cold_gate(candidate);
        const auto cold=LoadNativeProjectWithFileAccess(Text(candidate).c_str(),error,cold_gate);
        if(!cold||!verify(*cold,error))throw std::runtime_error("Cold candidate reload rejected: "+error);
        auto again=Inspect(source,glb,slot,field);Need(again.receipt==review.receipt,"Reviewed source closure changed during candidate revision");
        auto d=J::parse(cold_gate.Exact(candidate));auto profile=pending.path/Relative(d.at("character").at("material_profile").at("path").get<std::string>());
        auto p=J::parse(cold_gate.Exact(profile));auto new_field=p.at("materials").at(slot).at("face_field");
        auto old_field=review.receipt.at("face_parameters");old_field["sha256"]=field;old_field["png"]=image.filename().string();
        Need(new_field==old_field,"Revision changed unrelated artist lighting controls");
        J receipt={{"version",1},{"kind","native_face_field_candidate"},{"native_review_sha256",argv[7]},
            {"asset_sha256",glb},{"slot",slot},{"resource_sha256",field},{"candidate_project_sha256",Hash(cold_gate.Exact(candidate))},
            {"candidate_profile_sha256",Hash(cold_gate.Exact(profile))},{"candidate_closure_sha256",Hash(J(cold_gate.files).dump())},
            {"project_filename",source.filename().string()},{"native_loader_verified",true},{"signed_profile_revision_verified",true},
            {"visual_accepted",false},{"native_cook_verified",false},{"gpu_verified",false}};
        WriteNew(pending.path/"native-face-field-receipt.json",receipt.dump(2)+"\n");
        Need(!fs::exists(output)&&!fs::is_symlink(output),"Candidate output appeared during staging");
        fs::rename(pending.path,output);pending.owned=false;
        std::cout<<receipt.dump(2)<<'\n';return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
