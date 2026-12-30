// Private composition command. The Python gate replays reviewed base-color
// provenance and verifies exact signed Face candidate receipts.
#include "native_edit_session.h"
#include "native_reviewed_base_color.h"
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
struct Review{Closure closure;J receipt;fs::path manifest;J metadata;};
Review Inspect(const fs::path& path,const fs::path& glb_path,std::string_view old_sha,std::string_view new_sha,
    std::string_view png,std::string_view field,std::string_view expected_face_closure){
    Need(Digest(old_sha)&&Digest(new_sha)&&Digest(png)&&Digest(field)&&Digest(expected_face_closure),
         "Supply exact original, new GLB, PNG, Face field and prior closure hashes");
    Closure gate(path);std::string error;
    const auto p=LoadNativeProjectWithFileAccess(Text(path).c_str(),error,gate);
    if(!p)throw std::runtime_error("Original Face candidate load rejected: "+error);
    Need(p->character&&!p->empty_scene&&!p->character_binds_player&&p->additional_actors.empty()&&
         p->character->garment_contacts.empty()&&p->character_runtime_sha256==old_sha&&
         p->character_identity_sha256.empty(),"Editable original single actor required; identity profile re-sign not automatic");
    Need(Hash(J(gate.files).dump())==expected_face_closure,"Signed Face candidate closure differs from reviewed receipt");
    auto doc=J::parse(gate.Exact(path));auto actor=doc.at("character");
    auto manifest=gate.root/Relative(actor.at("asset_manifest").get<std::string>());
    auto metadata=J::parse(gate.Exact(manifest));
    Need(metadata.at("license").at("id")=="Fate-Internal-Original"&&metadata.at("license").at("redistribution")==false&&
         metadata.at("runtime").at("sha256")==old_sha,"Private owner-original runtime required");
    auto old_glb=manifest.parent_path()/Relative(metadata.at("runtime").at("entry").get<std::string>());
    auto profile=gate.root/Relative(actor.at("material_profile").at("path").get<std::string>());
    auto field_json=J::parse(gate.Exact(profile)).at("materials").at("Fate_Head_Skin").at("face_field");
    Need(field_json.at("sha256")==field&&!field_json.contains("uv_rect"),"Prior reviewed full-UV0 Face field changed");
    const auto& mats=p->character->materials;
    auto face=std::ranges::find(mats,std::string("Fate_Head_Skin"),&CharacterMaterial::name);
    Need(face!=mats.end()&&face->face_field&&!face->face_field->uv_rect&&face->semantic=="Skin"&&face->region=="Face",
        "Signed full-UV0 Face field not loaded");
    const auto& img=p->character->images.at(face->face_field->image).encoded;
    Need(Hash({reinterpret_cast<const char*>(img.data()),img.size()})==field,"Loaded signed Face bytes differ");
    auto bytes=Read(glb_path,64U*1024U*1024U);
    Need(Hash(bytes)==new_sha,"New approved base-color GLB SHA mismatch");
    if(!ValidateReviewedOriginalBaseColorDelta(gate.Exact(old_glb),bytes,png,error))
        throw std::runtime_error("Native exact base revision rejected: "+error);
    J receipt={{"version",1},{"kind","native_combined_base_face_review"},{"project_sha256",Hash(gate.Exact(path))},
        {"face_closure_sha256",expected_face_closure},{"prior_asset_sha256",old_sha},{"new_asset_sha256",new_sha},
        {"material_profile_sha256",Hash(gate.Exact(profile))},{"base_png_sha256",png},{"face_field_sha256",field},
        {"face_parameters",field_json},{"file_count",gate.files.size()},{"native_loader_verified",true},
        {"visual_accepted",false},{"automatic_signing",false}};
    receipt["review_sha256"]=Hash(receipt.dump());
    return {std::move(gate),std::move(receipt),std::move(manifest),std::move(metadata)};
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
        Need(argc>=2,"Expected review or apply");std::string_view mode=argv[1];
        Need((mode=="review"&&argc==9)||(mode=="apply"&&argc==11),
             "review PROJECT NEW_GLB OLD_SHA NEW_SHA PNG_SHA FIELD_SHA FACE_CLOSURE_SHA; apply same approval OUTPUT");
        auto source=fs::canonical(fs::u8path(argv[2]));auto glb=fs::u8path(argv[3]);
        std::string_view old_sha=argv[4],new_sha=argv[5],png=argv[6],field=argv[7],face_closure=argv[8];
        auto review=Inspect(source,glb,old_sha,new_sha,png,field,face_closure);
        if(mode=="review"){std::cout<<review.receipt.dump(2)<<'\n';return 0;}
        Need(Digest(argv[9])&&review.receipt.at("review_sha256")==argv[9],"Native combined review approval missing/stale");
        auto out=fs::absolute(fs::u8path(argv[10])).lexically_normal();
        Need(fs::canonical(out.parent_path())==out.parent_path()&&!fs::exists(out)&&!fs::is_symlink(out),"Choose fresh private output directory");
        auto relative=out.lexically_relative(review.closure.root);
        Need(relative.empty()||*relative.begin()=="..","Output must be outside reviewed Face Project root");
        Pending pending{fs::path(out).concat(".fate-combined-pending")};
        Need(fs::create_directory(pending.path),"Private staging directory occupied");pending.owned=true;
        for(const auto& [path,digest]:review.closure.files){
            const auto dest=pending.path/Relative(path);fs::create_directories(dest.parent_path());
            WriteNew(dest,review.closure.Exact(review.closure.root/Relative(path)));
        }
        auto project=pending.path/source.filename();
        auto old_manifest_rel=review.manifest.lexically_relative(review.closure.root);
        auto dir=pending.path/old_manifest_rel.parent_path();
        auto new_glb=dir/("reviewed-base-"+std::string(new_sha)+".glb");
        auto new_manifest=dir/("reviewed-base-"+std::string(new_sha)+".asset.json");
        auto raw=Read(glb,64U*1024U*1024U);Need(Hash(raw)==new_sha,"Approved GLB changed before staging");
        WriteNew(new_glb,raw);auto metadata=review.metadata;
        metadata["runtime"]["entry"]=new_glb.filename().string();metadata["runtime"]["sha256"]=new_sha;
        WriteNew(new_manifest,metadata.dump(2)+'\n');
        std::string error;auto session=NativeEditSession::Open(Text(project).c_str(),error);
        if(!session)throw std::runtime_error("Private Face candidate reopen rejected: "+error);
        auto changed=session->BindReviewedOriginalBaseColorAsset(new_manifest.lexically_relative(pending.path),old_sha,new_sha,png,field,error);
        if(!changed)throw std::runtime_error("Existing native descriptor transaction rejected: "+error);
        Closure cold_gate(project);
        auto cold=LoadNativeProjectWithFileAccess(Text(project).c_str(),error,cold_gate);
        if(!cold)throw std::runtime_error("Cold combined candidate rejected: "+error);
        const auto& c=*cold->character;auto m=std::ranges::find(c.materials,std::string("Fate_Head_Skin"),&CharacterMaterial::name);
        Need(m!=c.materials.end()&&m->base_texture&&m->face_field&&!m->face_field->uv_rect&&
             cold->character_runtime_sha256==new_sha&&cold->character_material_sha256==review.receipt.at("material_profile_sha256").get<std::string>(),
             "Combined cold signed profile/texture binding changed");
        const auto& bp=c.images.at(c.textures.at(*m->base_texture).image).encoded;
        const auto& fp=c.images.at(m->face_field->image).encoded;
        Need(Hash({reinterpret_cast<const char*>(bp.data()),bp.size()})==png&&
             Hash({reinterpret_cast<const char*>(fp.data()),fp.size()})==field,"Cold combined Base/Face bytes mismatch");
        auto before_doc=J::parse(review.closure.Exact(source)),after_doc=J::parse(cold_gate.Exact(project));
        after_doc["character"]["asset_manifest"]=before_doc.at("character").at("asset_manifest");
        Need(after_doc==before_doc,"Unexpected Project descriptor changes");
        // Every previously consumed dependency except prior runtime/manifest
        // and descriptor must remain consumed, exact and Project-local.
        auto old_glb_rel=Text(old_manifest_rel.parent_path()/Relative(review.metadata.at("runtime").at("entry").get<std::string>()));
        for(const auto& [path,digest]:review.closure.files)
            if(path!=Text(old_manifest_rel)&&path!=old_glb_rel&&path!=source.filename().string()){
                auto j=cold_gate.files.find(path);Need(j!=cold_gate.files.end()&&j->second==digest,"Combined cold closure changed protected dependency");
            }
        auto again=Inspect(source,glb,old_sha,new_sha,png,field,face_closure);
        Need(again.receipt==review.receipt,"Reviewed inputs changed during candidate composition");
        J receipt={{"version",1},{"kind","native_combined_base_face_candidate"},{"approved_native_review_sha256",argv[9]},
            {"project_filename",source.filename().string()},{"candidate_project_sha256",Hash(cold_gate.Exact(project))},
            {"candidate_closure_sha256",Hash(J(cold_gate.files).dump())},{"new_asset_sha256",new_sha},
            {"base_png_sha256",png},{"face_field_sha256",field},{"material_profile_sha256",cold->character_material_sha256},
            {"protected_rig_geometry_expressions_preserved",true},{"non_target_dependencies_exact",true},
            {"native_loader_verified",true},{"private_signed_asset_revision",true},{"automatic_signing",false},
            {"native_cook_verified",false},{"gpu_verified",false},{"visual_accepted",false}};
        WriteNew(pending.path/"native-combined-base-face-receipt.json",receipt.dump(2)+'\n');
        Need(!fs::exists(out)&&!fs::is_symlink(out),"Output appeared during staging");
        // Reserve output without replacing an unrelated raced empty directory.
        Need(fs::create_directory(out),"Output directory occupied");
        std::vector<fs::path> moved;
        try{
            for(const auto& entry:fs::directory_iterator(pending.path)){
                auto dest=out/entry.path().filename();Need(!fs::exists(dest)&&!fs::is_symlink(dest),"Output changed during publish");
                fs::rename(entry.path(),dest);moved.push_back(dest);
            }
        }catch(...){for(auto i=moved.rbegin();i!=moved.rend();++i)fs::rename(*i,pending.path/i->filename());fs::remove(out);throw;}
        fs::remove(pending.path);pending.owned=false;
        std::cout<<receipt.dump(2)<<'\n';return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
