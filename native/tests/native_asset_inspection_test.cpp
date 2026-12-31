#include "native_asset_inspection.h"
#include "native_project_files.h"
#include "native_project.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>

namespace fs=std::filesystem;
using J=nlohmann::ordered_json;
void Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
std::string Hash(std::string_view b){return picosha2::hash256_hex_string(b.begin(),b.end());}
void Write(const fs::path& p,std::string_view b){std::ofstream f(p,std::ios::binary|std::ios::trunc);Need(bool(f.write(b.data(),static_cast<std::streamsize>(b.size()))),"Test write failed");}
void WriteJson(const fs::path& p,const J& j){Write(p,std::string_view(j.dump(2)+'\n'));}
std::map<std::string,std::string> Tree(const fs::path& root){std::map<std::string,std::string> a;for(const auto& e:fs::recursive_directory_iterator(root))if(e.is_regular_file()&&!e.is_symlink())a[e.path().lexically_relative(root).generic_string()]=Hash(ReadNativeSourceFile(e.path()));return a;}
int main(int argc,char** argv){
    try{
        Need(argc==3,"Private clone Project and unbound prepared CharacterAsset relative path required");const auto project=fs::canonical(fs::u8path(argv[1])),root=project.parent_path();
        const auto initial=Tree(root);const auto project_bytes=ReadNativeSourceFile(project);auto doc=J::parse(project_bytes);const auto recipe=root/fs::u8path(doc.at("recipe").get<std::string>());const auto recipe_bytes=ReadNativeSourceFile(recipe);auto rec=J::parse(recipe_bytes);
        const auto primary=fs::u8path(doc.at("character").at("asset_manifest").get<std::string>());const auto manifest=root/primary;const auto manifest_bytes=ReadNativeSourceFile(manifest);auto m=J::parse(manifest_bytes);const auto runtime=m.at("runtime").at("sha256").get<std::string>();const auto glb=manifest.parent_path()/fs::u8path(m.at("runtime").at("entry").get<std::string>());
        const auto material=root/fs::u8path(doc.at("character").at("material_profile").at("path").get<std::string>());const auto mat_bytes=ReadNativeSourceFile(material);const auto mat=J::parse(mat_bytes);fs::path mask;for(const auto& [_,entry]:mat.at("materials").items())if(entry.contains("face_field")){mask=material.parent_path()/fs::u8path(entry.at("face_field").at("png").get<std::string>());break;}Need(!mask.empty(),"Actual original signed Face field fixture missing");const auto mask_bytes=ReadNativeSourceFile(mask);
        std::string error;auto inspect=[&](const fs::path& path){auto p=InspectNativeCookedAsset(project,path,error);return p;};
        auto has=[](const auto& deps,std::string_view role){return std::ranges::any_of(deps,[&](const auto& x){return x.role.find(role)!=std::string::npos;});};
        auto a=inspect(primary);Need(a&&a->payload_verified&&a->native_decode_verified&&a->runtime_sha256==runtime&&a->asset_files.size()==2&&a->saved_uses.size()==1&&a->saved_uses[0].id=="primary"&&a->saved_uses[0].verified,error);
        Need(a->character_geometry&&a->character_geometry->joint_nodes==38&&a->character_geometry->eye_ownership==NativeEyeOwnership::RigidHeadOnly&&a->character_geometry->eyes[0].referenced_vertices==79&&a->character_geometry->eyes[1].referenced_vertices==79,"Actual original eye geometry ownership not disclosed");
        const auto& readiness=a->saved_uses[0].verified_material_roles;
        Need(readiness&&readiness->used_face_fields>0&&std::ranges::any_of(readiness->eyes,[](const auto& eye){return eye.name=="Fate_Eye_Surface"&&!eye.positive_catchlight_material_requirements&&!eye.reveal_line_material_requirements;}),"Actual verified signed Eye material blockers not disclosed");
        const auto& deps=a->saved_uses[0].dependencies;Need(has(deps,"Material profile")&&has(deps,"Face field")&&has(deps,"Locomotion idle")&&has(deps,"Locomotion move")&&has(deps,"Locomotion air"),"Actual bound signed dependencies missing");
        Need(a->project_sha256==Hash(project_bytes)&&a->recipe_sha256==Hash(recipe_bytes)&&Tree(root)==initial,"Read-only primary inspection mutated project");
        auto q=inspect(fs::u8path(argv[2]));Need(q&&q->native_decode_verified&&q->saved_uses.empty()&&q->character_geometry&&q->asset_files.size()==2&&q->runtime_sha256!=runtime,"Unbound prepared model not distinct or incorrectly inferred as bound");
        auto same=inspect("unbound-same-content/character.asset.json");Need(same&&same->runtime_sha256==runtime&&same->saved_uses.empty()&&same->character_geometry&&same->character_geometry->eye_ownership==NativeEyeOwnership::RigidHeadOnly,"Same-content asset path must not infer binding");
        auto e=inspect(fs::u8path(doc.at("asset_manifest").get<std::string>()));Need(e&&e->type=="SceneAsset"&&!e->character_geometry&&std::ranges::any_of(e->saved_uses,[](const auto& x){return x.id=="environment"&&x.verified;}),error);
        Need(rec.contains("static_instances")&&!rec.at("static_instances").empty(),"Private static fixture absent");const auto& instance=rec.at("static_instances").front();const auto static_path=fs::u8path(instance.at("asset_manifest").get<std::string>());const auto instance_id=instance.at("id").get<std::string>();
        auto prop=inspect(static_path);Need(prop&&std::ranges::any_of(prop->saved_uses,[&](const auto& x){return x.id==instance_id&&x.verified;}),error);
        auto bad_rec=rec;bad_rec.at("static_instances").front()["runtime_sha256"]=std::string(64,'0');WriteJson(recipe,bad_rec);
        prop=inspect(static_path);Need(prop&&std::ranges::any_of(prop->saved_uses,[&](const auto& x){return x.id==instance_id&&!x.verified;}),"Stale static Recipe digest silently accepted");Write(recipe,std::string_view(recipe_bytes));
        // A correct revision digest does not admit a malformed transform.
        // Inspect must explicitly restrict its verdict to asset revision.
        auto bad_transform=rec;bad_transform.at("static_instances").front()["position_meters"]=J::array();WriteJson(recipe,bad_transform);
        std::string static_error;Need(!LoadNativeProject(project.string().c_str(),static_error)&&!static_error.empty(),"Full loader unexpectedly accepted malformed static transform");
        prop=inspect(static_path);Need(prop&&std::ranges::any_of(prop->saved_uses,[&](const auto& x){return x.id==instance_id&&x.verified&&x.kind=="Static Recipe asset revision only (transform/collision not tested)";}),"Static inspector must report revision match without implying transform admission");Write(recipe,std::string_view(recipe_bytes));
        // Explicit test-only identity profile binds original Cooked payload
        // with no active shapes. The actual native decoder reads its digest.
        const auto ip=root/"inspection-neutral-identity.json";J identity={{"version",1},{"asset_sha256",runtime},{"shapes",J::array()}};WriteJson(ip,identity);auto bound=doc;bound["character"]["identity_profile"]={{"path",ip.filename().generic_string()},{"sha256",Hash(ReadNativeSourceFile(ip))}};
        bound["additional_actors"]=J::array({J{{"id","inspection_peer"},{"character",{{"asset_manifest",primary.generic_string()},{"position_meters",J::array({2.F,0.F,2.F})},{"binding","scene"}}}}});WriteJson(project,bound);
        a=inspect(primary);Need(a&&a->saved_uses.size()==2&&a->saved_uses[0].verified&&a->saved_uses[1].verified&&has(a->saved_uses[0].dependencies,"Identity profile")&&!has(a->saved_uses[1].dependencies,"Material profile")&&!has(a->saved_uses[1].dependencies,"Identity profile"),"Actual independent saved actor dependency groups incorrect: "+error);
        // Actual routed additional actor uses the same ownership flag and
        // post-binding sole probe as LoadNativeProjectImpl. Its scene motion
        // clip set is an existing exact original, not a fabricated animation.
        auto routed=bound;auto& rp=routed["additional_actors"][0];auto& rb=rp["character"];rb["route_goal_meters"]=J::array({3.5F,0.F,2.F});rb["presentation_pose_hz"]=12;rb["locomotion"]=doc.at("character").at("locomotion");rb["locomotion"].erase("player_speed_mps");rp["support_sole_material"]="Fate_BaseBody_Neutral";WriteJson(project,routed);
        std::string full_error;auto full=LoadNativeProject(project.string().c_str(),full_error);Need(full&&full->additional_actors.size()==1&&full->additional_actors[0].binding.character_walk_support,"Actual routed peer fixture not admitted by complete native loader: "+full_error);
        a=inspect(primary);Need(a&&a->saved_uses.size()==2&&a->saved_uses[0].verified&&a->saved_uses[1].verified&&has(a->saved_uses[1].dependencies,"Locomotion move"),"Selected native routed peer binding differs from full decoder");
        auto bad_route=routed;bad_route["additional_actors"][0].erase("support_sole_material");WriteJson(project,bad_route);Need(!LoadNativeProject(project.string().c_str(),full_error)&&full_error.find("Walk support expects")!=std::string::npos,"Actual full loader accepted missing support ownership");a=inspect(primary);Need(a&&!a->saved_uses[1].verified&&a->saved_uses[1].error==full_error,"Selected routed-support flag refusal differs from complete native loader");
        bad_route=routed;bad_route["additional_actors"][0]["support_sole_material"]="wrong-sole-material";WriteJson(project,bad_route);Need(!LoadNativeProject(project.string().c_str(),full_error)&&full_error.find("heel/toe")!=std::string::npos,"Actual full loader accepted wrong sole ownership");a=inspect(primary);Need(a&&!a->saved_uses[1].verified&&a->saved_uses[1].error==full_error,"Selected routed sole post-binding refusal differs from complete native loader");WriteJson(project,bound);
        auto id_bytes=ReadNativeSourceFile(ip);Write(ip,id_bytes+" ");a=inspect(primary);Need(a&&!a->saved_uses[0].verified&&a->saved_uses[1].verified,"Tampered signed identity not isolated to its actual saved use");Write(ip,std::string_view(id_bytes));
        Write(project,std::string_view(project_bytes));fs::remove(ip);
        // Payload remains verified while selected signed actor binding fails.
        Write(material,mat_bytes+" ");a=inspect(primary);Need(a&&a->payload_verified&&a->saved_uses.size()==1&&!a->saved_uses[0].verified&&!a->saved_uses[0].verified_material_roles&&a->saved_uses[0].error.find("checksum")!=std::string::npos,"Tampered material profile silently accepted");Write(material,std::string_view(mat_bytes));
        Write(mask,mask_bytes+" ");a=inspect(primary);Need(a&&a->payload_verified&&!a->saved_uses[0].verified&&a->saved_uses[0].error.find("checksum")!=std::string::npos,"Tampered actual Face field silently accepted");Write(mask,std::string_view(mask_bytes));
        auto changed=m;changed["runtime"]["sha256"]=std::string(64,'0');WriteJson(manifest,changed);Need(!inspect(primary)&&error.find("checksum")!=std::string::npos,"Bad manifest runtime hash accepted");Write(manifest,std::string_view(manifest_bytes));
        changed=m;changed["runtime"]["entry"]="../../outside.glb";WriteJson(manifest,changed);Need(!inspect(primary),"Manifest external runtime path accepted");Write(manifest,std::string_view(manifest_bytes));
        changed=m;changed["dependencies"]=J::array({"unreviewed"});WriteJson(manifest,changed);Need(!inspect(primary),"Declared external dependency accepted");Write(manifest,std::string_view(manifest_bytes));
        Need(!inspect("../outside.asset.json"),"Selected path escape accepted");
#ifndef _WIN32
        const auto alias=root/"inspection-alias.asset.json";fs::create_symlink(manifest,alias);Need(!inspect(alias.filename()),"Selected symlink alias accepted");fs::remove(alias);
#endif
        auto evil=doc;evil["character"]["material_profile"]["path"]="../../outside.material.json";WriteJson(project,evil);a=inspect(primary);Need(a&&a->payload_verified&&!a->saved_uses[0].verified&&a->saved_uses[0].error.find("escapes")!=std::string::npos,"Signed actor external dependency not rejected before read");Write(project,std::string_view(project_bytes));
        Need(Tree(root)==initial,"Inspection or test left unexpected staged files or mutations");
        std::cout<<"Actual cooked asset inspection: selected primary signed material/Face/motion, separate identity and peer groups, actual routed support accepted/rejected same as full native loader, environment/static, distinct and same-content unbound; stale Recipe, tampered identity/material/mask/runtime, external dependency/path/symlink rejected; complete clone inventory exact. No writes by inspector.\n";return 0;
    }catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
}
