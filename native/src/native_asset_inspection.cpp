#include "native_asset_inspection.h"
#include "native_project.h"
#include "native_project_files.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <map>
#include <stdexcept>
#include <utility>

namespace {
namespace fs=std::filesystem;
using J=nlohmann::json;
constexpr std::uintmax_t Meb=1024U*1024U;
void Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
std::string Text(const fs::path& p){auto s=p.generic_u8string();return {s.begin(),s.end()};}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
bool Digest(std::string_view s){return s.size()==64&&std::ranges::all_of(s,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});}
// We deliberately reject path traversal in the selected Project-local entry;
// existing actor relative references must resolve within this canonical root.
void Portable(const fs::path& p,bool strict){
    const auto s=Text(p);Need(!s.empty()&&!p.has_root_path()&&!p.is_absolute()&&std::ranges::none_of(s,[](unsigned char c){return c<32||c==127||std::string_view("\\:\"<>|?*").find(c)!=std::string_view::npos;}),"Use a portable relative file path.");
    if(strict)Need(std::ranges::all_of(p,[](const auto& c){return c!="."&&c!=".."&&!c.empty();}),"Selected asset path must not traverse directories.");
}
fs::path Local(const fs::path& root,const fs::path& input){
    const auto file=fs::absolute(input).lexically_normal();const auto rel=file.lexically_relative(root);
    Need(!rel.empty()&&!rel.has_root_path()&&*rel.begin()!=".."&&rel!=".","Asset dependency escapes Project root.");
    Portable(rel,true);
    Need(fs::is_regular_file(fs::symlink_status(file))&&fs::canonical(file)==file,"Asset dependency must be a regular Project-local file without symlinks: "+Text(rel));
    return file;
}
fs::path Ref(const fs::path& root,const fs::path& doc,std::string_view relative,bool strict=false){auto p=fs::u8path(relative);Portable(p,strict);return Local(root,doc.parent_path()/p);}
std::string Read(const fs::path& file,std::uintmax_t limit){
    const auto n=fs::file_size(file);Need(n>0&&n<=limit,"Asset dependency exceeds bounded inspection budget.");
    std::ifstream f(file,std::ios::binary);Need(bool(f),"Cannot open local asset dependency.");
    std::string b(static_cast<std::size_t>(n),'\0');Need(bool(f.read(b.data(),static_cast<std::streamsize>(b.size())))&&f.peek()==std::char_traits<char>::eof()&&!f.bad()&&fs::file_size(file)==n,"Asset dependency changed while reading.");return b;
}
struct Closure final:NativeProjectFileAccess {
    fs::path root;std::map<std::string,NativeAssetDependencyInspection> files;std::uintmax_t total{};
    explicit Closure(fs::path p):root(std::move(p)){}
    std::string Name(const fs::path& f)const{return Text(Local(root,f).lexically_relative(root));}
    void BeforeRead(const fs::path& p)override{const auto name=Name(p);const auto n=fs::file_size(Local(root,p));Need(n>0&&n<=128*Meb&&files.size()<128&&total<=256*Meb&&n<=256*Meb-total,"Selected asset dependency exceeds inspection byte/file budget.");}
    void AfterRead(const fs::path& p,std::string_view b)override{
        const auto name=Name(p);Need(b.size()>0&&b.size()<=128*Meb&&b.size()<=256*Meb-total,"Actor asset exceeded bounded dependency reads.");
        NativeAssetDependencyInspection x{name,Hash(b),"Native decoder input",b.size()};
        auto [i,new_file]=files.try_emplace(name,x);if(new_file)total+=b.size();else Need(i->second.sha256==x.sha256&&i->second.bytes==x.bytes,"Asset dependency changed during native decode.");
    }
    std::string Capture(const fs::path& p,std::uintmax_t max,std::string_view role){BeforeRead(p);auto b=Read(Local(root,p),max);AfterRead(p,b);files.at(Name(p)).role=std::string(role);return b;}
    // Relabel ONLY inputs actually consumed by the native loader. No guessed
    // material files, no scanning arbitrary sibling masks or motion files.
    void Mark(const fs::path& p,std::string_view role,std::string_view expected={}){
        const auto name=Name(p);const auto it=files.find(name);Need(it!=files.end(),"Declared asset dependency was not consumed by native decoder: "+name);
        if(!expected.empty())Need(Digest(expected)&&it->second.sha256==expected,"Signed dependency hash mismatch: "+name);
        if(it->second.role!="Native decoder input"&&it->second.role!=role)it->second.role+="; "+std::string(role);else it->second.role=std::string(role);
    }
    std::string ConsumedBytes(const fs::path& p,std::uintmax_t max)const{
        auto name=Name(p);const auto i=files.find(name);Need(i!=files.end(),"Asset dependency was not consumed by native decoder.");auto b=Read(Local(root,p),max);Need(b.size()==i->second.bytes&&Hash(b)==i->second.sha256,"Consumed asset dependency changed during inspection: "+name);return b;
    }
    void Check()const{for(const auto& [name,x]:files){auto b=Read(Local(root,root/fs::u8path(name)),x.bytes);Need(b.size()==x.bytes&&Hash(b)==x.sha256,"Asset dependency changed; inspect again: "+name);}}
    std::vector<NativeAssetDependencyInspection> Rows()const{std::vector<NativeAssetDependencyInspection> r;for(const auto& [_,x]:files)r.push_back(x);return r;}
};
std::string BoundedText(const J& j,std::string_view key,std::size_t limit=256){
    const auto it=j.find(key);if(it==j.end()||!it->is_string())return {};const auto str=it->get<std::string>();
    Need(str.size()<=limit,"Asset metadata text exceeds inspection budget.");
    Need(std::ranges::none_of(str,[](unsigned char c){return c<32||c==127;}),"Unsupported control character in asset metadata.");return str;
}
void MarkLink(Closure& gate,const fs::path& doc,const J& link,std::string_view role){
    auto file=Ref(gate.root,doc,link.at("path").get<std::string>());gate.Mark(file,role,link.at("sha256").get<std::string>());
}
void LabelActor(Closure& gate,const fs::path& project,const fs::path& manifest,const fs::path& payload,
    const J& placement,std::string_view runtime){
    gate.Mark(manifest,"CharacterAsset manifest (observed)");gate.Mark(payload,"Character GLB (manifest digest matched)",runtime);
    if(placement.contains("material_profile")){
        const auto& link=placement.at("material_profile");MarkLink(gate,project,link,"Material profile (digest matched)");
        const auto file=Ref(gate.root,project,link.at("path").get<std::string>());const auto mat=J::parse(gate.ConsumedBytes(file,8*Meb));
        for(const auto& [name,m]:mat.at("materials").items())for(const auto key:{"face_field","surface_ink"})if(m.contains(key)){
            const auto& field=m.at(key);const auto mask=Ref(gate.root,file,field.at("png").get<std::string>());
            gate.Mark(mask,std::string(key==std::string_view("face_field")?"Face field: ":"Surface ink: ")+name,field.at("sha256").get<std::string>());
        }
    }
    if(placement.contains("identity_profile"))MarkLink(gate,project,placement.at("identity_profile"),"Identity profile (digest matched)");
    if(placement.contains("motion"))MarkLink(gate,project,placement.at("motion"),"Motion (digest matched)");
    if(placement.contains("locomotion"))for(const auto key:{"idle","move","air","turn_positive","turn_negative"})if(placement.at("locomotion").contains(key))
        MarkLink(gate,project,placement.at("locomotion").at(key),std::string("Locomotion ")+key);
    if(placement.contains("sprint")&&placement.at("sprint").contains("motion"))MarkLink(gate,project,placement.at("sprint").at("motion"),"Sprint motion");
}
}

std::optional<NativeCookedAssetInspection> InspectNativeCookedAsset(const fs::path& requested_project,const fs::path& relative,std::string& error)
{
    try{
        const auto project=fs::canonical(requested_project);Need(fs::is_regular_file(project)&&fs::absolute(requested_project).lexically_normal()==project,"Open a regular saved local Project without aliases.");
        const auto root=project.parent_path();Portable(relative,true);const auto manifest=Local(root,root/relative);
        Closure saved(root);const auto project_bytes=saved.Capture(project,8*Meb,"Saved Project (observed)");const auto doc=J::parse(project_bytes);Need(doc.at("version")==1,"Unsupported saved Project version.");
        const auto recipe=Ref(root,project,doc.at("recipe").get<std::string>());const auto recipe_bytes=saved.Capture(recipe,8*Meb,"Saved Recipe (observed)");const auto rec=J::parse(recipe_bytes);Need(rec.at("version")==1,"Unsupported saved Recipe version.");
        Closure base(root);const auto manifest_bytes=base.Capture(manifest,Meb,"Asset manifest (observed)");const auto m=J::parse(manifest_bytes);const auto& id=m.at("asset");const auto& run=m.at("runtime");const auto& compat=m.at("compatibility");
        NativeCookedAssetInspection out;out.manifest=Text(relative);out.asset_id=BoundedText(id,"id");out.name=BoundedText(id,"name");out.type=BoundedText(id,"type");out.license=BoundedText(m.at("license"),"id");
        if(m.contains("provenance")){out.author=BoundedText(m.at("provenance"),"author",1024);out.provenance=BoundedText(m.at("provenance"),"source",4096);}
        Need(!out.asset_id.empty()&&!out.license.empty()&&(out.type=="CharacterAsset"||out.type=="SceneAsset")&&run.at("format")=="glb"&&compat.at("engine")==">=0.1.0"&&compat.at("fate_asset_protocol")==">=0.1 <0.2"&&m.at("dependencies").is_array()&&m.at("dependencies").empty(),"Unsupported cooked asset metadata or declared external dependencies.");
        out.manifest_sha256=Hash(manifest_bytes);out.runtime_sha256=run.at("sha256").get<std::string>();Need(Digest(out.runtime_sha256),"Invalid declared runtime SHA-256.");
        out.project_sha256=Hash(project_bytes);out.recipe_sha256=Hash(recipe_bytes);
        const auto payload=Ref(root,manifest,run.at("entry").get<std::string>(),true);
        const auto raw=base.Capture(payload,(out.type=="CharacterAsset"?128:64)*Meb,"Cooked GLB payload");Need(Hash(raw)==out.runtime_sha256,"Cooked GLB checksum differs from its manifest.");out.payload_verified=true;
        std::string decode_error;
        if(out.type=="CharacterAsset"){const auto decoded=LoadSkinnedCharacterBytes(raw,decode_error);Need(bool(decoded),"Native character GLB decoder rejected asset: "+decode_error);out.character_geometry=InspectCharacterGeometryReadiness(*decoded);}
        else {const auto decoded=LoadGlbGeometryBytes(raw,decode_error);Need(bool(decoded),"Native scene GLB decoder rejected asset: "+decode_error);}
        out.native_decode_verified=true;base.Mark(payload,"Cooked GLB (manifest digest matched)",out.runtime_sha256);out.asset_files=base.Rows();
        // Determine exact saved role references, not same-content heuristic.
        // Ref comparison is lexical under the Project root; a selected alias
        // cannot be called unbound. We refuse unsafe/missing saved links.
        auto selected=[&](const J& placement){return Ref(root,project,placement.at("asset_manifest").get<std::string>())==manifest;};
        auto actor=[&](const J& place,std::string id,bool player_spawn,bool additional,std::string_view support){
            if(!selected(place))return;
            Need(out.type=="CharacterAsset","Saved actor reference is not a CharacterAsset.");
            NativeAssetSavedUseInspection u;u.id=std::move(id);u.kind="Character asset and actor decoder only";Closure closure(root);
            // Existing native binding parser reads the very material/profile/
            // mask/motion bytes it verifies. Errors keep partial observed rows
            // so recovery is actionable, but never set verified on failure.
            std::shared_ptr<const SkinnedCharacter> inspected_character;
            u.verified=fate::asset_inspection_detail::VerifySavedActorBinding(project,place.dump(),player_spawn,additional,support,closure,u.error,&inspected_character);
            if(!u.verified&&u.error.empty())u.error="Native actor binding rejected selected asset.";
            if(u.verified){
                try {LabelActor(closure,project,manifest,payload,place,out.runtime_sha256);Need(closure.files.at(closure.Name(manifest)).sha256==out.manifest_sha256,"Selected manifest changed during binding inspection.");}
                catch(const std::exception& e){u.verified=false;u.error=std::string("Consumed dependency review refused: ")+e.what();}
            }
            closure.Check();
            if(u.verified&&inspected_character&&place.contains("material_profile"))
                u.verified_material_roles=InspectVerifiedCharacterMaterialReadiness(*inspected_character);
            u.dependencies=closure.Rows();out.saved_uses.push_back(std::move(u));
        };
        if(doc.contains("character")){
            bool has_spawn=false;
            if(rec.contains("player_spawn_meters")){const auto& spawn=rec.at("player_spawn_meters");Need(spawn.is_array()&&spawn.size()==3,"Saved Recipe player spawn malformed.");has_spawn=std::ranges::all_of(spawn,[](const auto& x){return x.is_number()&&std::isfinite(x.template get<float>());});Need(has_spawn,"Saved Recipe player spawn malformed.");}
            actor(doc.at("character"),"primary",has_spawn,false,{});
        }
        if(doc.contains("additional_actors")){
            const auto& peers=doc.at("additional_actors");Need(peers.is_array()&&peers.size()<=1,"Unsupported saved additional actor inventory.");
            for(const auto& peer:peers){const auto& place=peer.at("character");std::string support;if(peer.contains("support_sole_material")){support=peer.at("support_sole_material").get<std::string>();Need(!support.empty()&&support.size()<=256,"Invalid saved routed support sole material.");}
                actor(place,peer.at("id").get<std::string>(),false,true,support);}
        }
        if(doc.contains("asset_manifest")&&selected(doc)){
            Need(out.type=="SceneAsset","Saved environment is not a SceneAsset.");out.saved_uses.push_back({"environment","Environment asset revision only (scene composition not tested)",true,{},out.asset_files});
        }
        if(rec.contains("static_instances")){
            const auto& all=rec.at("static_instances");Need(all.is_array()&&all.size()<=64,"Unsupported saved static scene inventory.");
            for(const auto& entry:all)if(selected(entry)){
                Need(out.type=="SceneAsset","Saved static instance is not a SceneAsset.");const auto expected=entry.at("runtime_sha256").get<std::string>();const bool valid=Digest(expected)&&expected==out.runtime_sha256;
                out.saved_uses.push_back({entry.at("id").get<std::string>(),"Static Recipe asset revision only (transform/collision not tested)",valid,valid?std::string{}:std::string("Saved Recipe runtime revision differs from selected manifest."),out.asset_files});
            }
        }
        saved.Check();base.Check();
        for(const auto& use:out.saved_uses)for(const auto& f:use.dependencies){
            const auto bytes=Read(Local(root,root/fs::u8path(f.relative_path)),f.bytes);
            Need(bytes.size()==f.bytes&&Hash(bytes)==f.sha256,"Selected binding dependency changed before inspection finished: "+f.relative_path);
        }
        error.clear();return out;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
