#include "native_original_motion_guard.h"
#include <map>
#include <set>
#include "native_edit_session.h"
#include "native_eye_overlay_profile.h"
#include "native_character_identity.h"
#include "native_original_character_cook.h"
#include "artist_material_region.h"
#include "native_glb_motion.h"
#include "native_character_spring_pose.h"
#include "character_pose_exposure.h"
#include "native_project_files.h"
#include "native_builtin_fidelity.h"
#include "native_builtin_trigger_zone.h"
#include "native_support_pivot_geometry.h"
#include "navigation_mesh.h"

#include <json.hpp>
#include <picosha2.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>

namespace
{
namespace fs = std::filesystem;

struct StarterFidelity
{
    std::string_view id;
    std::span<const unsigned char> preset,ramp;
};
constexpr std::array starter_fidelities{
    StarterFidelity{"classic-cel",fate::builtin_fidelity::classic_cel_preset,fate::builtin_fidelity::classic_cel_ramp},
    StarterFidelity{"bishoujo",fate::builtin_fidelity::bishoujo_preset,fate::builtin_fidelity::bishoujo_ramp},
    StarterFidelity{"volumetric-anime",fate::builtin_fidelity::volumetric_anime_preset,
        fate::builtin_fidelity::volumetric_anime_ramp},
};

// Cooperating editor sessions serialize writes to this file. Keep staging on
// the same filesystem and never remove a directory owned by another session.
class DescriptorWriteSlot
{
public:
    explicit DescriptorWriteSlot(const fs::path& destination) : directory_(destination)
    {
        directory_ += ".fate-write";
        pending_ = directory_ / "pending.json";
        if (!fs::create_directory(directory_))
        {
            throw std::runtime_error("Project file write slot is occupied");
        }
    }
    DescriptorWriteSlot(const DescriptorWriteSlot&) = delete;
    DescriptorWriteSlot& operator=(const DescriptorWriteSlot&) = delete;

    ~DescriptorWriteSlot()
    {
        std::error_code ignored;
        fs::remove(pending_, ignored);
        fs::remove(directory_, ignored);
    }

    const fs::path& Pending() const { return pending_; }

private:
    fs::path directory_;
    fs::path pending_;
};
void WriteStaticInstances(nlohmann::ordered_json& recipe,const std::vector<NativeStaticInstance>& instances)
{
    if (instances.empty())
    {
        recipe.erase("static_instances");
        return;
    }
    auto next=nlohmann::ordered_json::array();
    const auto original=recipe.value("static_instances",nlohmann::ordered_json::array());
    for (const auto& instance : instances)
    {
        const auto old=std::ranges::find_if(original,[&](const auto& entry) {
            return entry.at("id")==instance.id;
        });
        auto entry=old!=original.end() ? *old : nlohmann::ordered_json::object();
        entry["id"]=instance.id;
        entry["asset_manifest"]=instance.manifest;
        entry["runtime_sha256"]=instance.runtime_sha256;
        entry["position_meters"]=instance.position;
        if (instance.yaw_degrees==0.F) entry.erase("yaw_degrees");
        else entry["yaw_degrees"]=instance.yaw_degrees;
        if (instance.uniform_scale==1.F) entry.erase("uniform_scale");
        else entry["uniform_scale"]=instance.uniform_scale;
        if (instance.base_color_linear) entry["base_color_linear"]=*instance.base_color_linear;
        else entry.erase("base_color_linear");
        if (instance.presentation_background) entry["presentation_background"]=true;
        else entry.erase("presentation_background");
        if (!instance.casts_scene_shadow) entry["casts_scene_shadow"]=false;
        else entry.erase("casts_scene_shadow");
        if (instance.collision_partition) entry["collision_partition"]=true;
        else entry.erase("collision_partition");
        if (instance.collision_box)
        {
            entry["collision_mode"]="box";
            entry["collision_box"]={{"center_meters",instance.collision_box->center},
                {"half_extents_meters",instance.collision_box->half_extents}};
        }
        else
        {
            entry.erase("collision_box");
            if (instance.mesh_collision) entry.erase("collision_mode");
            else entry["collision_mode"]="visual_only";
        }
        next.push_back(std::move(entry));
    }
    recipe["static_instances"]=std::move(next);
}

// Start and goal authoring share one navigation contract. A valid transform
// cannot publish a broken routed actor merely because the renderer accepts it.
bool ValidateCommittedActorRoute(const NativeProject& project,const NativeActorBinding& actor,std::string& diagnostic)
{
    if(!actor.character_route_goal)return true;
    NavigationMesh navigation;
    if(!navigation.Bake(project.geometry.CollisionPositions(),project.geometry.CollisionTriangles()))
    {diagnostic="The committed collision geometry cannot build a navigation mesh.";return false;}
    const auto& goal=*actor.character_route_goal;
    const auto path=navigation.FindAuthoredRoute(actor.character_position,goal);
    if(path.empty()||std::abs(path.front()[1]-actor.character_position[1])>.3F||
        std::abs(path.back()[1]-goal[1])>.3F)
    {diagnostic="The actor route start or goal is not reachable on the authored navigation surface.";return false;}
    return true;
}
}

std::optional<NativeEditSession> NativeEditSession::CreateEmpty(const fs::path& directory,std::string& error)
{
    // Write the descriptor last; no existing project directory is ever reused.
    fs::path root;
    bool owned = false;
    try
    {
        if (directory.empty() || directory.filename().empty() || directory.filename() == "." ||
            directory.filename() == "..") throw std::runtime_error("Choose a new project folder.");
        root = fs::absolute(directory);
        if (!fs::create_directory(root)) throw std::runtime_error("Project folder already exists.");
        owned = true;
        const auto write = [&](const char* filename, const nlohmann::ordered_json& document) {
            std::ofstream file(root / filename, std::ios::binary);
            file << document.dump(2) << '\n';
            file.close();
            if (!file) throw std::runtime_error(std::string("Could not create ") + filename);
        };
        const auto label = directory.filename().u8string();
        write("scene.recipe.json", {{"version",1},{"id","main"},
            {"name",std::string(label.begin(),label.end())},{"steps",nlohmann::ordered_json::array()}});
        write("brick.lock.json", {{"version",1},{"packages",nlohmann::ordered_json::array()}});
        const auto write_bytes=[&](const fs::path& path,std::span<const unsigned char> bytes) {
            std::ofstream file(path,std::ios::binary);
            file.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
            file.close();
            if (!file) throw std::runtime_error("Could not write a starter Fidelity asset.");
        };
        const auto style=root/"fidelity";
        if (!fs::create_directory(style)) throw std::runtime_error("Could not create the starter Fidelity directory.");
        auto presets=nlohmann::ordered_json::array();
        for (const auto& asset : starter_fidelities)
        {
            const auto filename=std::string(asset.id)+".json";
            write_bytes(style/filename,asset.preset);
            write_bytes(style/(std::string(asset.id)+".ramp.json"),asset.ramp);
            const auto sha=picosha2::hash256_hex_string(asset.preset.begin(),asset.preset.end());
            presets.push_back({{"path","fidelity/"+filename},{"sha256",sha}});
        }
        write("fate.project.json", {{"version",1},{"recipe","scene.recipe.json"},
            {"brick_lockfile","brick.lock.json"},{"allow_empty_scene",true},
            {"fidelity",{{"default","classic-cel"},{"presets",std::move(presets)}}}});
        const auto path = (root / "fate.project.json").u8string();
        auto session = Open(reinterpret_cast<const char*>(path.c_str()),error);
        if (session) return session;
    }
    catch (const std::exception& ex) { error = ex.what(); }
    if (owned)
    {
        std::error_code ignored;
        for (const char* name : {"fate.project.json","brick.lock.json","scene.recipe.json"})
            fs::remove(root / name,ignored);
        for (const auto& asset : starter_fidelities)
            for (const auto* extension : {".json",".ramp.json"})
                fs::remove(root/"fidelity"/(std::string(asset.id)+extension),ignored);
        fs::remove(root/"fidelity",ignored);
        fs::remove(root,ignored);
    }
    return std::nullopt;
}

std::optional<NativeEditSession> NativeEditSession::BindFirstEnvironment(const fs::path& manifest,
    std::string& error) const
{
    try
    {
        if (!source_ || !project_.empty_scene || IsDirty())
            throw std::runtime_error("Open a saved empty project before binding its first environment.");
        if (manifest.empty() || manifest.is_absolute() || manifest.has_root_path())
            throw std::runtime_error("Use a manifest path relative to the new project folder.");
        const auto root = fs::canonical(source_->project_path.parent_path());
        const auto resolved = fs::canonical(root / manifest);
        const auto relative = resolved.lexically_relative(root);
        if (relative.empty() || *relative.begin() == ".." || !fs::is_regular_file(resolved))
            throw std::runtime_error("The Scene Asset manifest must be a file inside the project folder.");
        const auto relative_utf8 = relative.generic_u8string();
        auto document = nlohmann::ordered_json::parse(source_->project_bytes);
        document["asset_manifest"] = std::string(relative_utf8.begin(),relative_utf8.end());
        document.erase("allow_empty_scene");
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error);
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

std::optional<NativeEditSession> NativeEditSession::BindFirstCharacter(const fs::path& manifest,
    const std::array<float,3>& position, std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if (!source_ || project_.empty_scene || IsDirty() || project_.character)
            throw std::runtime_error("Open a saved Project with an environment and no character.");
        if (manifest.empty() || manifest.is_absolute() || manifest.has_root_path())
            throw std::runtime_error("Use a CharacterAsset manifest relative to the Project folder.");
        const auto root=fs::canonical(source_->project_path.parent_path());
        const auto resolved=fs::canonical(root/manifest);
        const auto relative=resolved.lexically_relative(root);
        if (relative.empty() || *relative.begin()==".." || !fs::is_regular_file(resolved))
            throw std::runtime_error("The CharacterAsset manifest must be a file inside the Project folder.");
        const auto metadata=nlohmann::json::parse(ReadNativeSourceFile(resolved));
        if (metadata.at("asset").at("type")!="CharacterAsset")
            throw std::runtime_error("Choose a cooked CharacterAsset manifest.");
        const auto runtime=fs::u8path(metadata.at("runtime").at("entry").get<std::string>());
        if (runtime.empty() || runtime.is_absolute() || runtime.has_root_path())
            throw std::runtime_error("Character runtime must be a relative file.");
        const auto payload=fs::canonical(resolved.parent_path()/runtime);
        const auto local=payload.lexically_relative(root);
        if (local.empty() || *local.begin()==".." || !fs::is_regular_file(payload))
            throw std::runtime_error("The character payload must remain inside the Project folder.");
        const auto bytes=relative.generic_u8string();
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        document["character"]={{"asset_manifest",std::string(bytes.begin(),bytes.end())},
            {"position_meters",position},{"binding","scene"}};
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                const auto valid_normal=[](const auto& vertex) {
                    return vertex.normal && std::ranges::any_of(*vertex.normal,[](float n) { return n!=0.F; });
                };
                if (!candidate.character ||
                    !std::ranges::all_of(candidate.character->vertex_streams,[&](const auto& stream) {
                        return std::ranges::all_of(stream,valid_normal);
                    }))
                {
                    diagnostic="The cooked CharacterAsset must supply nonzero vertex normals for rendering.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

namespace
{
// New peer bindings obey the portable Project boundary, even where legacy
// hand-written descriptors permit paths elsewhere in the staging root.
bool PortablePeerName(std::u8string_view name)
{
    return !name.empty()&&!std::ranges::any_of(name,[](char8_t c){
        return c<32||c==127||std::u8string_view(u8"\\:\"<>|?*").find(c)!=std::u8string_view::npos;});
}
fs::path PeerJsonPath(const std::string& raw)
{
    const auto name=std::u8string(raw.begin(),raw.end());
    if(!PortablePeerName(name))throw std::runtime_error("Character reference must be a portable relative file.");
    return fs::path(name);
}
fs::path RequirePortablePeerFile(const fs::path& root,const fs::path& directory,
    const fs::path& reference,std::string_view role)
{
    const auto name=reference.generic_u8string();
    if(reference.has_root_path()||!PortablePeerName(name))
        throw std::runtime_error(std::string(role)+" must be a portable relative file.");
    const auto file=(directory/reference).lexically_normal();
    const auto local=file.lexically_relative(root);
    if(local.empty()||*local.begin()==".."||!fs::is_regular_file(fs::symlink_status(file))||
        fs::canonical(file)!=file)
        throw std::runtime_error(std::string(role)+" must be a Project-local regular file without symlinks.");
    return file;
}
std::string PeerRelativePath(const fs::path& root,const fs::path& file)
{
    const auto relative=file.lexically_relative(root).generic_u8string();
    return std::string(relative.begin(),relative.end());
}
std::string ReadBoundedPeerJson(const fs::path& file,std::uintmax_t limit)
{
    const auto size=fs::file_size(file);
    if(!size||size>limit)throw std::runtime_error("Scene character metadata exceeds its import budget.");
    std::ifstream in(file,std::ios::binary);
    std::string bytes(static_cast<std::size_t>(size),'\0');
    if(!in.read(bytes.data(),static_cast<std::streamsize>(bytes.size()))||
        in.peek()!=std::char_traits<char>::eof()||in.bad())
        throw std::runtime_error("Scene character metadata changed while reading.");
    return bytes;
}
// Observe only actual consumed candidate AudioAsset bytes. Other Recipe
// dependencies retain their existing save rules (some legacy files are
// outside the descriptor's directory).
struct DoorAudioRecipeSeal final:NativeProjectFileAccess
{
    fs::path root;
    std::set<fs::path> manifests;
    std::map<fs::path,std::uintmax_t> expected;
    std::map<fs::path,std::pair<std::string,std::uintmax_t>> consumed;
    DoorAudioRecipeSeal(const fs::path& project,const nlohmann::ordered_json& recipe)
        :root(fs::canonical(project.parent_path()))
    {
        for(const auto& step:recipe.at("steps"))
        {
            if(!step.contains("slot_bindings")||!step.at("slot_bindings").is_object()||
                !step.at("slot_bindings").contains("audio.open_close"))continue;
            const auto path=RequirePortablePeerFile(root,root,PeerJsonPath(
                step.at("slot_bindings").at("audio.open_close").at("asset_manifest").get<std::string>()),"Door audio manifest");
            manifests.insert(path);expected.emplace(path,1024U*1024U);
        }
    }
    void BeforeRead(const fs::path&) override {}
    void AfterRead(const fs::path& file,std::string_view bytes) override
    {
        const auto path=fs::absolute(file).lexically_normal();
        const auto found=expected.find(path);if(found==expected.end())return;
        if(bytes.empty()||bytes.size()>found->second)throw std::runtime_error("Door audio dependency exceeds save review budget.");
        const auto stamp=std::pair{picosha2::hash256_hex_string(bytes.begin(),bytes.end()),std::uintmax_t(bytes.size())};
        const auto [it,added]=consumed.emplace(path,stamp);
        if(!added&&it->second!=stamp)throw std::runtime_error("Door audio dependency changed during validation.");
        if(manifests.contains(path))
        {
            // The ordinary signed loader still validates the entire manifest
            // and WAV. This extraction only identifies the actual read to seal.
            const auto manifest=nlohmann::ordered_json::parse(bytes);
            const auto payload=RequirePortablePeerFile(root,path.parent_path(),PeerJsonPath(
                manifest.at("runtime").at("entry").get<std::string>()),"Door audio WAV");
            expected.emplace(payload,NativeDoorAudioCue::max_bytes);
        }
    }
    void Check()const
    {
        if(consumed.size()!=expected.size())throw std::runtime_error("Door audio save did not consume the complete dependency closure.");
        for(const auto& [path,stamp]:consumed)
        {
            const auto local=RequirePortablePeerFile(root,root,path.lexically_relative(root),"Door audio dependency");
            const auto bytes=ReadBoundedPeerJson(local,stamp.second);
            if(bytes.size()!=stamp.second||picosha2::hash256_hex_string(bytes.begin(),bytes.end())!=stamp.first)
                throw std::runtime_error("Door audio dependency changed before Save; reopen and re-review.");
        }
    }
};

struct PeerFileSeal
{
    fs::path path;
    std::string sha256;
    std::uintmax_t byte_limit;
};
bool VerifyPeerFiles(const fs::path& root,const std::vector<PeerFileSeal>& seals,std::string& diagnostic)
{
    for(const auto& seal:seals)
    {
        // Recheck the full selected closure after an editor/renderer callback.
        // Retain the existing loader's per-file budgets; avoid loading a second
        // copy of large GLB bytes into memory merely to check drift.
        const auto file=RequirePortablePeerFile(root,root,seal.path.lexically_relative(root),"Scene character dependency");
        std::ifstream in(file,std::ios::binary);
        std::array<char,8192> block{};
        picosha2::hash256_one_by_one hasher;
        std::uintmax_t size=0;
        if(in)
        {
            do
            {
                in.read(block.data(),static_cast<std::streamsize>(block.size()));
                const auto got=static_cast<std::uintmax_t>(in.gcount());
                if(got>seal.byte_limit-size)
                {diagnostic="Scene character dependency exceeded its import budget during preflight.";return false;}
                size+=got;
                hasher.process(block.begin(),block.begin()+static_cast<std::ptrdiff_t>(got));
            }while(in);
        }
        hasher.finish();
        if(size==0||in.bad()||!in.eof()||picosha2::get_hash_hex_string(hasher)!=seal.sha256)
        {diagnostic="Scene character dependency changed during preflight; reopen and retry.";return false;}
    }
    return true;
}
nlohmann::ordered_json ValidatePeerProfile(const fs::path& root,const NativeEditSession::SignedActorProfile& profile,
    bool material,std::vector<PeerFileSeal>& seals)
{
    const auto path=RequirePortablePeerFile(root,root,profile.path,"Character profile");
    const std::uintmax_t limit=material ? 8U*1024U*1024U : 64U*1024U;
    const auto bytes=ReadBoundedPeerJson(path,limit);
    if(picosha2::hash256_hex_string(bytes.begin(),bytes.end())!=profile.sha256)
        throw std::runtime_error("Selected character profile checksum mismatch.");
    seals.push_back({path,profile.sha256,limit});
    if(material)
    {
        const auto parsed=nlohmann::ordered_json::parse(bytes);
        const auto& slots=parsed.at("materials");
        if(!slots.is_object())throw std::runtime_error("Expected a character material slot map.");
        for(const auto& slot:slots)
            for(const auto* key:{"face_field","internal_ink_distance"})
                if(slot.contains(key))
                {
                    const auto& input=slot.at(key);
                    const auto image=RequirePortablePeerFile(root,path.parent_path(),
                        PeerJsonPath(input.at("png").get<std::string>()),"Character profile image");
                    const std::uintmax_t image_limit=std::string_view(key)=="face_field"?1024U*1024U:4U*1024U*1024U;
                    seals.push_back({image,input.at("sha256").get<std::string>(),image_limit});
                }
    }
    return {{"path",PeerRelativePath(root,path)},{"sha256",profile.sha256}};
}
bool SamePrimaryRevision(const NativeProject& before,const NativeProject& after)
{
    return after.character&&before.character_runtime_sha256==after.character_runtime_sha256&&
        before.character_material_sha256==after.character_material_sha256&&
        before.character_identity_sha256==after.character_identity_sha256&&
        before.character_motion_sha256==after.character_motion_sha256&&
        before.character_binds_player==after.character_binds_player&&
        before.character_position==after.character_position;
}
}

std::optional<NativeEditSession> NativeEditSession::BindAdditionalSceneCharacter(std::string_view id,
    const SceneCharacterAsset& asset,const std::array<float,3>& position,float yaw_degrees,
    std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if(!source_||project_.empty_scene||!project_.character||IsDirty())
            throw std::runtime_error("Open a saved Project with a primary character and finish other edits first.");
        if(!project_.additional_actors.empty())
            throw std::runtime_error("The current runtime supports only one additional scene character.");
        if(id.empty()||id.size()>64||id=="primary"||!std::ranges::all_of(id,[](unsigned char c){
            return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';}))
            throw std::runtime_error("Invalid additional actor identity.");
        if(!std::ranges::all_of(position,[](float v){return std::isfinite(v)&&std::abs(v)<=12048.F;})||
            !std::isfinite(yaw_degrees)||yaw_degrees<-180.F||yaw_degrees>180.F)
            throw std::runtime_error("Additional actor transform is outside supported finite position/yaw bounds.");

        const auto root=fs::canonical(source_->project_path.parent_path());
        const auto manifest=RequirePortablePeerFile(root,root,asset.manifest,"CharacterAsset manifest");
        const auto manifest_bytes=ReadBoundedPeerJson(manifest,8U*1024U*1024U);
        const auto metadata=nlohmann::ordered_json::parse(manifest_bytes);
        std::vector<PeerFileSeal> seals{{manifest,picosha2::hash256_hex_string(manifest_bytes.begin(),manifest_bytes.end()),
            8U*1024U*1024U}};
        if(metadata.at("asset").at("type")!="CharacterAsset")
            throw std::runtime_error("Choose a cooked CharacterAsset manifest.");
        const auto& runtime=metadata.at("runtime");
        const auto expected=runtime.at("sha256").get<std::string>();
        const auto payload=RequirePortablePeerFile(root,manifest.parent_path(),
            PeerJsonPath(runtime.at("entry").get<std::string>()),"CharacterAsset payload");
        seals.push_back({payload,expected,128U*1024U*1024U});
        nlohmann::ordered_json binding={{"asset_manifest",PeerRelativePath(root,manifest)},
            {"position_meters",position},{"binding","scene"}};
        if(asset.material)binding["material_profile"]=ValidatePeerProfile(root,*asset.material,true,seals);
        if(asset.identity)binding["identity_profile"]=ValidatePeerProfile(root,*asset.identity,false,seals);
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        if(document.contains("additional_actors"))
            throw std::runtime_error("Additional actor list changed; reopen the Project.");
        document["additional_actors"]=nlohmann::ordered_json::array({
            {{"id",std::string(id)},{"yaw_degrees",yaw_degrees},{"character",std::move(binding)}}});
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,[&](const NativeProject& candidate,std::string& diagnostic){
            if(!SamePrimaryRevision(project_,candidate)||candidate.additional_actors.size()!=1)
            {diagnostic="The primary character or additional scene binding changed unexpectedly.";return false;}
            const auto& peer=candidate.additional_actors.front();
            const auto& loaded=peer.binding;
            if(peer.id!=id||peer.yaw_degrees!=yaw_degrees||loaded.character_position!=position||
                loaded.character_binds_player||!loaded.character||loaded.character_runtime_sha256!=expected||
                loaded.character_material_sha256!=(asset.material?asset.material->sha256:std::string{})||
                loaded.character_identity_sha256!=(asset.identity?asset.identity->sha256:std::string{}))
            {diagnostic="The selected additional character revision or placement did not survive validation.";return false;}
            const auto valid_normal=[](const auto& vertex){
                return vertex.normal&&std::ranges::any_of(*vertex.normal,[](float n){return n!=0.F;});
            };
            if(!std::ranges::all_of(loaded.character->vertex_streams,[&](const auto& stream){
                return std::ranges::all_of(stream,valid_normal);}))
            {diagnostic="The cooked CharacterAsset must supply nonzero vertex normals for rendering.";return false;}
            if(prepare&&!prepare(candidate,diagnostic))return false;
            return VerifyPeerFiles(root,seals,diagnostic);
        });
    }
    catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}

std::optional<NativeEditSession> NativeEditSession::RemoveAdditionalSceneCharacter(std::string_view id,
    std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if(!source_||project_.empty_scene||!project_.character||IsDirty())
            throw std::runtime_error("Open a saved Project and finish other edits before removing a scene character.");
        const auto previous=std::ranges::find(project_.additional_actors,id,&NativeActorInstance::id);
        if(previous==project_.additional_actors.end())
            throw std::runtime_error("No additional actor has this identity.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& entries=document.at("additional_actors");
        const auto selected=std::ranges::find_if(entries,[&](const auto& actor){return actor.at("id")==id;});
        if(selected==entries.end())throw std::runtime_error("The saved actor identity is missing; reopen the Project.");
        entries.erase(selected);
        if(entries.empty())document.erase("additional_actors");
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,[&](const NativeProject& candidate,std::string& diagnostic){
            if(!SamePrimaryRevision(project_,candidate)||
                candidate.additional_actors.size()+1!=project_.additional_actors.size()||
                std::ranges::find(candidate.additional_actors,id,&NativeActorInstance::id)!=candidate.additional_actors.end())
            {diagnostic="Removing a scene character unexpectedly changed another actor.";return false;}
            return !prepare||prepare(candidate,diagnostic);
        });
    }
    catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}

std::optional<std::array<float,3>> NativeEditSession::SuggestAdditionalActorGroundPlacement(std::string_view id,
    const std::array<float,3>& draft,std::string& error) const
{
    try
    {
        if(!source_||IsDirty())throw std::runtime_error("Save pending Recipe edits before snapping a scene character.");
        if(!std::ranges::all_of(draft,[](float v){return std::isfinite(v)&&std::abs(v)<=12048.F;}))
            throw std::runtime_error("Ground snap needs a finite supported draft position.");
        const auto actor=std::ranges::find(project_.additional_actors,id,&NativeActorInstance::id);
        if(actor==project_.additional_actors.end()||!actor->binding.character)
            throw std::runtime_error("No additional scene character has this identity.");
        const auto& binding=actor->binding;
        if(binding.character_binds_player||binding.character_motion||binding.character_locomotion||binding.character_route_goal)
            throw std::runtime_error("Ground snap is limited to static scene characters; routed and moving actors keep their authored support policy.");
        const auto& character=*binding.character;
        float bottom=std::numeric_limits<float>::infinity();
        for(const auto& primitive:character.primitives)
        {
            const auto& stream=character.vertex_streams.at(primitive.vertex_stream);
            const auto& skin=character.skins.at(primitive.skin);
            for(const auto index:primitive.indices)
            {
                const auto skinned=SkinPosition(stream.at(index),skin,character.bind_world);
                if(!skinned||!std::isfinite((*skinned)[1]))throw std::runtime_error("Could not evaluate the original bind-mesh bottom.");
                bottom=std::min(bottom,(*skinned)[1]);
            }
        }
        if(!std::isfinite(bottom)||std::abs(bottom)>.75F)
            throw std::runtime_error("Static scene character has an unsupported local ground origin.");
        auto foot=draft;foot[1]+=bottom;
        const auto height=FindWalkableGroundHeight(project_.geometry.CollisionPositions(),
            project_.geometry.CollisionTriangles(),foot);
        if(!height)throw std::runtime_error("No unambiguous walkable collision surface at this exact X/Z within 0.75 m.");
        auto snapped=draft;snapped[1]=*height-bottom;
        if(!std::isfinite(snapped[1])||std::abs(snapped[1])>12048.F)
            throw std::runtime_error("Snapped height is outside supported scene bounds.");
        error.clear();return snapped;
    }
    catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}

std::optional<NativeEditSession> NativeEditSession::ConfigureAdditionalActorPlacement(std::string_view id,
    const std::array<float,3>& position,float yaw_degrees,std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if(!source_||IsDirty())throw std::runtime_error("Save pending Recipe edits before moving an additional actor.");
        if(!std::ranges::all_of(position,[](float v){return std::isfinite(v)&&std::abs(v)<=12048.F;})||
            !std::isfinite(yaw_degrees)||yaw_degrees<-180.F||yaw_degrees>180.F)
            throw std::runtime_error("Additional actor transform is outside supported finite position/yaw bounds.");
        const auto previous=std::ranges::find(project_.additional_actors,id,&NativeActorInstance::id);
        if(previous==project_.additional_actors.end())throw std::runtime_error("No additional actor has this identity.");
        if(previous->binding.character_position==position&&previous->yaw_degrees==yaw_degrees)
            throw std::runtime_error("The additional actor already has this transform.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& entries=document.at("additional_actors");
        auto selected=std::ranges::find_if(entries,[&](const auto& a){return a.at("id")==id;});
        if(selected==entries.end())throw std::runtime_error("The saved actor identity is missing; reopen the Project.");
        selected->at("character")["position_meters"]=position;
        (*selected)["yaw_degrees"]=yaw_degrees;
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,[&](const NativeProject& candidate,std::string& diagnostic){
            const auto next=std::ranges::find(candidate.additional_actors,id,&NativeActorInstance::id);
            if(candidate.character_runtime_sha256!=project_.character_runtime_sha256||
                candidate.character_material_sha256!=project_.character_material_sha256||
                candidate.character_motion_sha256!=project_.character_motion_sha256||
                candidate.additional_actors.size()!=project_.additional_actors.size()||
                next==candidate.additional_actors.end()||next->binding.character_runtime_sha256!=previous->binding.character_runtime_sha256||
                next->binding.character_material_sha256!=previous->binding.character_material_sha256||
                next->binding.character_motion_sha256!=previous->binding.character_motion_sha256||
                next->binding.character_scene_feature_sha256!=previous->binding.character_scene_feature_sha256||
                next->binding.character_position!=position||next->yaw_degrees!=yaw_degrees||
                next->binding.character_route_goal!=previous->binding.character_route_goal)
            {diagnostic="An actor dependency or transform changed unexpectedly; the Project was not written.";return false;}
            if(!ValidateCommittedActorRoute(candidate,next->binding,diagnostic))return false;
            return !prepare||prepare(candidate,diagnostic);
        });
    }
    catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}

std::optional<NativeEditSession> NativeEditSession::ConfigureAdditionalActorRouteGoal(std::string_view id,
    const std::array<float,3>& goal,std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if(!source_||IsDirty())throw std::runtime_error("Save pending Recipe edits before changing an additional actor route.");
        if(!std::ranges::all_of(goal,[](float v){return std::isfinite(v)&&std::abs(v)<=12048.F;}))
            throw std::runtime_error("Additional actor route goal is outside supported finite position bounds.");
        const auto previous=std::ranges::find(project_.additional_actors,id,&NativeActorInstance::id);
        if(previous==project_.additional_actors.end()||!previous->binding.character_route_goal||!previous->binding.character_locomotion)
            throw std::runtime_error("An existing signed routed scene character is required.");
        if(*previous->binding.character_route_goal==goal)
            throw std::runtime_error("The additional actor already has this route goal.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& entries=document.at("additional_actors");
        auto selected=std::ranges::find_if(entries,[&](const auto& a){return a.at("id")==id;});
        if(selected==entries.end())throw std::runtime_error("The saved actor identity is missing; reopen the Project.");
        selected->at("character").at("route_goal_meters")=goal;
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,[&](const NativeProject& candidate,std::string& diagnostic){
            const auto next=std::ranges::find(candidate.additional_actors,id,&NativeActorInstance::id);
            if(candidate.character_runtime_sha256!=project_.character_runtime_sha256||
                candidate.character_material_sha256!=project_.character_material_sha256||
                candidate.character_motion_sha256!=project_.character_motion_sha256||
                candidate.additional_actors.size()!=project_.additional_actors.size()||
                next==candidate.additional_actors.end()||next->binding.character_runtime_sha256!=previous->binding.character_runtime_sha256||
                next->binding.character_material_sha256!=previous->binding.character_material_sha256||
                next->binding.character_motion_sha256!=previous->binding.character_motion_sha256||
                next->binding.character_scene_feature_sha256!=previous->binding.character_scene_feature_sha256||
                next->binding.character_position!=previous->binding.character_position||next->yaw_degrees!=previous->yaw_degrees||
                next->binding.character_route_goal!=std::optional{goal}||!next->binding.character_locomotion)
            {diagnostic="An actor dependency or route binding changed unexpectedly; the Project was not written.";return false;}
            if(!ValidateCommittedActorRoute(candidate,next->binding,diagnostic))return false;
            return !prepare||prepare(candidate,diagnostic);
        });
    }
    catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}

std::optional<NativeEditSession> NativeEditSession::ConfigureAdditionalActorSupportTuning(
    std::string_view id,float stride,const std::array<SupportSkinChain,2>& chains,std::string& error,
    const DescriptorPreflight& prepare) const
{
    try
    {
        if(!source_||IsDirty())throw std::runtime_error("Save pending Recipe edits before tuning routed support.");
        const auto previous=std::ranges::find(project_.additional_actors,id,&NativeActorInstance::id);
        if(previous==project_.additional_actors.end()||previous->support_sole_material.empty()||
            !previous->binding.character_route_goal||!previous->binding.character_walk_support||
            !previous->binding.character_locomotion||!previous->binding.character_locomotion->walk_cycle_meters)
            throw std::runtime_error("An existing signed routed support profile is required.");
        if(!std::isfinite(stride))throw std::runtime_error("Stride must be finite.");
        const auto& before=*previous->binding.character_walk_support;
        for(size_t i=0;i<chains.size();++i)
        {
            auto mutable_fields=before[i];
            mutable_fields.window=chains[i].window;
            mutable_fields.max_correction_m=chains[i].max_correction_m;
            mutable_fields.max_planted_slip_mps=chains[i].max_planted_slip_mps;
            mutable_fields.max_support_edge_slip_mps=chains[i].max_support_edge_slip_mps;
            if(mutable_fields!=chains[i])
                throw std::runtime_error("Tuning cannot replace signed chain, contact, or physical composition fields.");
        }
        if(stride==*previous->binding.character_locomotion->walk_cycle_meters&&chains==before)
            throw std::runtime_error("The routed support profile is unchanged.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& entries=document.at("additional_actors");
        auto selected=std::ranges::find_if(entries,[&](const auto& a){return a.at("id")==id;});
        if(selected==entries.end())throw std::runtime_error("The saved actor is missing; reopen the Project.");
        auto& modes=selected->at("character").at("locomotion");
        modes["walk_cycle_meters"]=stride;
        for(size_t i=0;i<chains.size();++i)
        {
            auto& side=modes.at("walk_support").at(i==0?"left":"right");
            const auto& c=chains[i];
            side["phase"]={c.window.begin,c.window.end,c.window.fade};
            side["max_correction_m"]=c.max_correction_m;
            side["max_planted_slip_mps"]=c.max_planted_slip_mps;
            side["max_support_edge_slip_mps"]=c.max_support_edge_slip_mps;
        }
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,[&](const NativeProject& candidate,std::string& diagnostic){
            const auto next=std::ranges::find(candidate.additional_actors,id,&NativeActorInstance::id);
            if(candidate.character_runtime_sha256!=project_.character_runtime_sha256||
                candidate.character_material_sha256!=project_.character_material_sha256||
                candidate.character_motion_sha256!=project_.character_motion_sha256||
                candidate.additional_actors.size()!=project_.additional_actors.size()||
                next==candidate.additional_actors.end()||next->support_sole_material!=previous->support_sole_material||
                next->binding.character_runtime_sha256!=previous->binding.character_runtime_sha256||
                next->binding.character_material_sha256!=previous->binding.character_material_sha256||
                next->binding.character_motion_sha256!=previous->binding.character_motion_sha256||
                next->binding.character_scene_feature_sha256!=previous->binding.character_scene_feature_sha256||
                next->binding.character_position!=previous->binding.character_position||
                next->yaw_degrees!=previous->yaw_degrees||
                next->binding.character_route_goal!=previous->binding.character_route_goal||
                next->binding.character_pose_hz!=previous->binding.character_pose_hz||
                !next->binding.character_locomotion||next->binding.character_locomotion->walk_cycle_meters!=std::optional{stride}||
                next->binding.character_walk_support!=std::optional{chains})
            {diagnostic="A signed actor reference or support setting changed unexpectedly; Project unchanged.";return false;}
            if(!ValidateCommittedActorRoute(candidate,next->binding,diagnostic))return false;
            return !prepare||prepare(candidate,diagnostic);
        });
    }
    catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}

std::optional<NativeEditSession> NativeEditSession::AssignCharacterToPlayer(
    std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if (!source_ || project_.empty_scene || !project_.character || project_.character_binds_player)
            throw std::runtime_error("A saved scene character is required before assigning the player.");
        if (IsDirty() || !project_.player_spawn)
            throw std::runtime_error("Set and save the Recipe player spawn before assigning the player.");
        if (project_.character_route_goal)
            throw std::runtime_error("This actor already has a route. Its authored route was not modified.");
        auto document = nlohmann::ordered_json::parse(source_->project_bytes);
        auto& placement = document.at("character");
        placement["binding"] = "player";
        placement["position_meters"] = std::array<float,3>{};
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                if (candidate.character_runtime_sha256 != project_.character_runtime_sha256 ||
                    candidate.character_motion_sha256 != project_.character_motion_sha256 ||
                    candidate.character_material_sha256 != project_.character_material_sha256)
                {
                    diagnostic = "The character assets changed on disk. Reopen before assigning the player.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error = ex.what();
        return std::nullopt;
    }
}

std::optional<NativeEditSession> NativeEditSession::ConfigurePlayerSprintMotion(
    const std::optional<fs::path>& clip,std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if (!source_ || !project_.character || !project_.character_binds_player ||
            !project_.character_locomotion || !project_.character_sprint || IsDirty() ||
            project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Save the Project with a player, locomotion, and sprint before binding an action clip.");

        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& sprint=document.at("character").at("sprint");
        const auto old=sprint.contains("motion") ? sprint.at("motion") : nlohmann::ordered_json{};
        if (clip)
        {
            if (clip->empty() || clip->is_absolute() || clip->has_root_path())
                throw std::runtime_error("Choose a Project-relative sprint motion file.");
            const auto root=fs::canonical(source_->project_path.parent_path());
            const auto logical=(root/(*clip)).lexically_normal();
            const auto relative=logical.lexically_relative(root);
            if (relative.empty() || *relative.begin()==".." || fs::canonical(logical)!=logical ||
                !fs::is_regular_file(logical))
                throw std::runtime_error("Sprint motion must be a regular non-symlink file inside this Project.");
            constexpr std::size_t max_bytes=4U*1024U*1024U;
            const auto size=fs::file_size(logical);
            if (size==0 || size>max_bytes)
                throw std::runtime_error("Sprint motion must be between 1 byte and 4 MiB.");
            std::ifstream input(logical,std::ios::binary);
            std::string bytes(static_cast<std::size_t>(size),'\0');
            if (!input.read(bytes.data(),static_cast<std::streamsize>(bytes.size())) ||
                input.peek()!=std::char_traits<char>::eof())
                throw std::runtime_error("Sprint motion changed during reading.");
            const auto name=relative.generic_u8string();
            sprint["motion"]={{"path",std::string(name.begin(),name.end())},
                {"sha256",picosha2::hash256_hex_string(bytes.begin(),bytes.end())}};
        }
        else sprint.erase("motion");
        const auto replacement=sprint.contains("motion") ? sprint.at("motion") : nlohmann::ordered_json{};
        if (replacement==old) throw std::runtime_error("The sprint action binding has not changed.");

        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                if (!candidate.character || !candidate.character_locomotion ||
                    candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=project_.character_material_sha256 ||
                    candidate.character_sprint!=project_.character_sprint ||
                    candidate.character_sprint_smear!=project_.character_sprint_smear ||
                    candidate.character_locomotion->sprint_clip.has_value()!=clip.has_value())
                {
                    diagnostic="The player binding or sprint settings changed before saving the clip.";
                    return false;
                }
                NativeCharacterMotion sampler;
                if (!sampler.InitializeLocomotion(*candidate.character,*candidate.character_locomotion))
                {
                    diagnostic="The sprint motion could not initialize on this avatar.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

std::optional<NativeEditSession::PlayerTurnSettings> NativeEditSession::PlayerTurnAuthoring() const
{
    if(!source_||!project_.character_binds_player||!project_.character_locomotion)return std::nullopt;
    PlayerTurnSettings result{project_.character_turn_rate_degrees_per_second,project_.character_turn_drive,{}};
    if(project_.character_locomotion->turn_steps)
    {
        const auto doc=nlohmann::json::parse(source_->project_bytes);
        const auto& loc=doc.at("character").at("locomotion");
        result.clips=std::array{fs::u8path(loc.at("turn_positive").at("path").get<std::string>()),
            fs::u8path(loc.at("turn_negative").at("path").get<std::string>())};
    }
    return result;
}

std::optional<NativeEditSession> NativeEditSession::ConfigurePlayerTurn(
    const PlayerTurnSettings& settings,std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if(!source_||!project_.character||!project_.character_binds_player||!project_.character_locomotion||
            IsDirty()||project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Save a Project with player locomotion before editing turning.");
        if((settings.rate&&!NativeHeadingTurn::ValidRate(*settings.rate))||
            (settings.drive&&(!settings.rate||!settings.drive->Valid()||settings.drive->rate_degrees_per_second!=*settings.rate))||
            (settings.clips&&!settings.drive))
            throw std::runtime_error("Both turn clips need valid explicit heading and turn-drive policy.");
        auto doc=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& character=doc.at("character");
        const auto original=character;
        const auto old_pair=project_.character_locomotion->turn_steps.has_value();
        if(old_pair&&settings.clips&&(settings.rate!=project_.character_turn_rate_degrees_per_second||
            settings.drive!=project_.character_turn_drive))
            throw std::runtime_error("Clear the existing directional motion pair before changing its authored turn-drive policy.");
        if(settings.rate)
        {
            if(project_.character_turn_rate_degrees_per_second!=settings.rate)
                character["presentation_turn_rate_degrees_per_second"]=*settings.rate;
        }
        else character.erase("presentation_turn_rate_degrees_per_second");
        if(settings.drive)
        {
            if(project_.character_turn_drive!=settings.drive)
                character["locomotion_turn_drive"]={{"hold_angle_degrees",settings.drive->hold_angle_degrees},
                    {"release_angle_degrees",settings.drive->release_angle_degrees}};
        }
        else character.erase("locomotion_turn_drive");
        auto& loc=character.at("locomotion");
        const std::array<const char*,2> labels{"turn_positive","turn_negative"};
        if(settings.clips)
        {
            const auto root=fs::canonical(source_->project_path.parent_path());
            for(unsigned i=0;i<2;++i)
            {
                const auto& path=(*settings.clips)[i];
                if(path.empty()||path.is_absolute()||path.has_root_path())
                    throw std::runtime_error("Choose both Project-relative directional motion files.");
                const auto logical=(root/path).lexically_normal();
                const auto relative=logical.lexically_relative(root);
                if(relative.empty()||*relative.begin()==".."||fs::canonical(logical)!=logical||
                    !fs::is_regular_file(logical))
                    throw std::runtime_error("Directional motion must be a regular non-symlink file inside this Project.");
                const auto name=relative.generic_u8string();
                const auto size=fs::file_size(logical);
                if(size==0||size>4U*1024U*1024U)
                    throw std::runtime_error("Directional motion must be between 1 byte and 4 MiB.");
                std::ifstream input(logical,std::ios::binary);std::string bytes(static_cast<std::size_t>(size),'\0');
                if(!input.read(bytes.data(),static_cast<std::streamsize>(bytes.size()))||
                    input.peek()!=std::char_traits<char>::eof())
                    throw std::runtime_error("Directional motion changed during reading.");
                loc[labels[i]]={{"path",std::string(name.begin(),name.end())},
                    {"sha256",picosha2::hash256_hex_string(bytes.begin(),bytes.end())}};
            }
        }
        else for(const auto label:labels)loc.erase(label);
        if(character==original)throw std::runtime_error("Turn settings have not changed.");
        return PublishVerifiedDescriptor(doc.dump(2)+'\n',error,[&](const NativeProject& candidate,std::string& diagnostic){
            if(!candidate.character||!candidate.character_locomotion||
                candidate.character_runtime_sha256!=project_.character_runtime_sha256||
                candidate.character_material_sha256!=project_.character_material_sha256||
                candidate.character_turn_rate_degrees_per_second!=settings.rate||
                candidate.character_turn_drive!=settings.drive||
                candidate.character_locomotion->turn_steps.has_value()!=settings.clips.has_value())
            {
                diagnostic="Turn binding or source character changed during validation.";return false;
            }
            NativeCharacterMotion sampler;
            if(!sampler.InitializeLocomotion(*candidate.character,*candidate.character_locomotion))
            {
                diagnostic="The directional motion pair cannot initialize on the current rig.";return false;
            }
            return !prepare||prepare(candidate,diagnostic);
        });
    }
    catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}

std::optional<NativeEditSession::SavedPlayerMotionPaths> NativeEditSession::PlayerMotionPaths() const
{
    if (!source_ || !project_.character_locomotion) return std::nullopt;
    const auto document=nlohmann::json::parse(source_->project_bytes);
    const auto& character=document.at("character");
    const auto& locomotion=character.at("locomotion");
    SavedPlayerMotionPaths result;
    const std::array labels{"idle","move","air"};
    for (std::size_t i=0; i<labels.size(); ++i)
        result.locomotion[i]=locomotion.at(labels[i]).at("path").get<std::string>();
    if (project_.character_locomotion->sprint_clip)
        result.sprint=character.at("sprint").at("motion").at("path").get<std::string>();
    return result;
}

std::optional<fs::path> NativeEditSession::StagePlayerGlbMotion(const NativeGlbMotionSource& source,
    std::size_t clip_index, std::string& error) const
{
    try
    {
        if (!source_ || !project_.character || !project_.character_binds_player || IsDirty())
            throw std::runtime_error("Open a saved Project with an assigned player avatar.");
        if (ReadNativeSourceFile(source_->project_path) != source_->project_bytes ||
            ReadNativeSourceFile(source_->recipe_path) != source_->recipe_bytes)
            throw std::runtime_error("Project or Recipe changed on disk; reopen before importing motion.");
        return source.Stage(source_->project_path.parent_path(), clip_index,
            *project_.character, error);
    }
    catch (const std::exception& ex)
    {
        error = ex.what();
        return std::nullopt;
    }
}

const char* NativeEditSession::SceneMotionAuthoringBlocker() const
{
    if(!source_||project_.empty_scene||!project_.character||project_.character_binds_player||
       project_.character_route_goal||project_.character_locomotion||!project_.additional_actors.empty()||
       IsDirty()||project_.active_fidelity!=saved_fidelity_||actor_outline_preview_||
       !presentation_mood_preview_.empty()||actor_light_preview_||scene_light_preview_||
       actor_key_space_preview_||face_key_preview_||scene_shadow_preview_||scene_wind_preview_||
       !undo_.empty()||!redo_.empty())
        return "Open a saved ordinary Project with one stationary scene character, no unsaved edits, presentation preview or retained Undo/Redo history.";
    if(!opened_revision_seal_)
        return "Reopen a saved Project with a complete local consumed dependency seal before editing scene motion.";
    return nullptr;
}

void NativeEditSession::RequireSceneMotionRevisionReady() const
{
    if(const auto* blocker=SceneMotionAuthoringBlocker())throw std::runtime_error(blocker);
    const auto doc=nlohmann::ordered_json::parse(source_->project_bytes);
    if(doc.at("version")!=1)
        throw std::runtime_error("Scene motion authoring requires ordinary Project v1.");
    VerifySavedStaticReviewSeal();
}

namespace {
// The Stage receipt authorizes one canonical, content-addressed file only.
// Keep the independently opened Project/Recipe/rig pins attached to it.
std::string ReadStagedSceneMotionDigest(const fs::path& root,const fs::path& relative)
{
    constexpr std::string_view prefix="motion-",suffix=".motion.json";
    const auto name=relative.generic_string();
    if(relative.has_parent_path()||relative.has_root_path()||
       name.size()!=prefix.size()+64+suffix.size()||!name.starts_with(prefix)||!name.ends_with(suffix))
        throw std::runtime_error("Choose the canonical scene clip staged by the same-rig importer.");
    const auto expected=name.substr(prefix.size(),64);
    if(!std::ranges::all_of(expected,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');}))
        throw std::runtime_error("Invalid staged scene motion digest.");
    const auto file=RequirePortablePeerFile(root,root,relative,"Staged scene motion");
    if(fs::hard_link_count(file)!=1)
        throw std::runtime_error("Staged scene motion must not be a linked file.");
    const auto bytes=ReadBoundedPeerJson(file,4U*1024U*1024U);
    if(picosha2::hash256_hex_string(bytes.begin(),bytes.end())!=expected)
        throw std::runtime_error("Staged scene motion bytes changed; stage the clip again.");
    return expected;
}
}

std::optional<CharacterMotionClip> NativeEditSession::PreviewSceneGlbMotion(const NativeGlbMotionSource& source,
    std::size_t clip_index,std::string& error) const
{
    try{
        RequireSceneMotionRevisionReady();
        auto clip=source.ReadClip(clip_index,*project_.character,error);
        if(!clip)return std::nullopt;
        NativeCharacterMotion sampler;
        if(!sampler.Initialize(*project_.character,*clip))throw std::runtime_error("Actual current rig cannot sample the reviewed raw clip.");
        RequireSceneMotionRevisionReady();
        error.clear();return clip;
    }catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}

std::optional<NativeEditSession::SceneMotionStage> NativeEditSession::StageSceneGlbMotion(
    const NativeGlbMotionSource& source,std::size_t clip_index,std::string& error) const
{
    try{
        RequireSceneMotionRevisionReady();
        const auto root=fs::canonical(source_->project_path.parent_path());
        const auto relative=source.Stage(root,clip_index,*project_.character,error);
        if(!relative)return std::nullopt;
        SceneMotionStage staged;
        staged.relative_=*relative;
        staged.sha256_=ReadStagedSceneMotionDigest(root,*relative);
        staged.project_path_=source_->project_path;
        staged.project_sha_=picosha2::hash256_hex_string(source_->project_bytes);
        staged.recipe_sha_=picosha2::hash256_hex_string(source_->recipe_bytes);
        staged.rig_sha_=project_.character_runtime_sha256;
        staged.source_seal_=*opened_revision_seal_;
        // Stage may leave a complete unbound digest asset if the Project
        // changed in the meantime; it must not return a valid stale receipt.
        RequireSceneMotionRevisionReady();
        error.clear();return staged;
    }catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}

std::optional<NativeEditSession> NativeEditSession::ConfigureSceneClip(const SceneMotionStage& staged,
    std::string& error,const DescriptorPreflight& prepare) const
{
    try{
        RequireSceneMotionRevisionReady();
        if(staged.project_path_!=source_->project_path||
           staged.project_sha_!=picosha2::hash256_hex_string(source_->project_bytes)||
           staged.recipe_sha_!=picosha2::hash256_hex_string(source_->recipe_bytes)||
           staged.rig_sha_!=project_.character_runtime_sha256||staged.source_seal_!=*opened_revision_seal_)
            throw std::runtime_error("Staged scene motion belongs to a different saved Project revision; stage again.");
        if(project_.character_motion_sha256==staged.sha256_)
            throw std::runtime_error("The scene motion binding has not changed.");
        if(project_.character_clip_hitstop||project_.character_clip_smear)
            throw std::runtime_error("Clear saved hitstop and smear markers explicitly before replacing their scene clip.");
        const auto root=fs::canonical(source_->project_path.parent_path());
        const auto digest=ReadStagedSceneMotionDigest(root,staged.relative_);
        if(digest!=staged.sha256_)throw std::runtime_error("Staged scene motion receipt digest differs.");
        const auto file=RequirePortablePeerFile(root,root,staged.relative_,"Staged scene motion");
        auto doc=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& placement=doc.at("character");
        std::vector<fs::path> removed;
        if(placement.contains("motion"))
            removed.push_back(RequirePortablePeerFile(root,root,
                fs::u8path(placement.at("motion").at("path").get<std::string>()),"Prior scene motion"));
        placement["motion"]={{"path",PeerRelativePath(root,file)},{"sha256",digest}};
        return PublishReviewedDependencyDescriptor(doc.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic){
                if(!candidate.character||candidate.character_binds_player||candidate.character_route_goal||
                   candidate.character_locomotion||!candidate.additional_actors.empty()||
                   !candidate.character_motion||candidate.character_motion_sha256!=digest||
                   candidate.character_runtime_sha256!=project_.character_runtime_sha256||
                   candidate.character_material_sha256!=project_.character_material_sha256||
                   candidate.character_identity_sha256!=project_.character_identity_sha256||
                   candidate.character_position!=project_.character_position||
                   candidate.character_clip_hitstop||candidate.character_clip_smear||
                   candidate.character_pose_hz!=project_.character_pose_hz)
                {
                    diagnostic="The scene actor or unrelated presentation binding changed before saving its clip.";
                    return false;
                }
                NativeCharacterMotion sampler;
                if(!sampler.Initialize(*candidate.character,*candidate.character_motion))
                {
                    diagnostic="The staged scene clip could not initialize on this actor.";
                    return false;
                }
                if(prepare&&!prepare(candidate,diagnostic))return false;
                // The reviewed transaction also rechecks every consumed prior
                // and candidate dependency while the descriptor write slots
                // are held; refuse if the staged file was swapped/linked.
                return ReadStagedSceneMotionDigest(root,staged.relative_)==digest;
            },removed,{file});
    }catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}

std::optional<NativeEditSession> NativeEditSession::ConfigurePlayerLocomotion(
    const std::array<fs::path,3>& clips,float speed,float blend,
    std::string& error,const DescriptorPreflight& prepare,std::optional<bool> air_one_shot,
    std::optional<CharacterLocomotionTransitionBlend> transition_blend) const
{
    try
    {
        if (!source_ || !project_.character || !project_.character_binds_player || IsDirty())
            throw std::runtime_error("Open a saved Project with an assigned player avatar.");
        if (project_.character_motion)
            throw std::runtime_error("This actor already has a standalone motion. It was not replaced.");

        const auto root = fs::canonical(source_->project_path.parent_path());
        const std::array<const char*,3> roles{"idle","move","air"};
        nlohmann::ordered_json locomotion{{"move_speed_mps",speed},{"blend_seconds",blend}};
        for (std::size_t i=0;i<clips.size();++i)
        {
            const auto& path=clips[i];
            if (path.empty() || path.is_absolute() || path.has_root_path())
                throw std::runtime_error(std::string(roles[i]) + ": choose a Project-relative motion file.");
            const auto resolved=fs::canonical(root/path);
            const auto relative=resolved.lexically_relative(root);
            if (relative.empty() || *relative.begin()==".." || !fs::is_regular_file(resolved))
                throw std::runtime_error(std::string(roles[i]) + ": motion must be inside the Project folder.");
            constexpr std::size_t max_bytes=4U*1024U*1024U;
            const auto size=fs::file_size(resolved);
            if (size==0 || size>max_bytes)
                throw std::runtime_error(std::string(roles[i]) + ": motion must be between 1 byte and 4 MiB.");
            std::ifstream input(resolved,std::ios::binary);
            std::string bytes(static_cast<std::size_t>(size),'\0');
            if (!input.read(bytes.data(),static_cast<std::streamsize>(bytes.size())) ||
                input.peek()!=std::char_traits<char>::eof())
                throw std::runtime_error(std::string(roles[i]) + ": motion file changed during reading.");
            const auto name=relative.generic_u8string();
            locomotion[roles[i]]={{"path",std::string(name.begin(),name.end())},
                {"sha256",picosha2::hash256_hex_string(bytes.begin(),bytes.end())}};
        }
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& character=document.at("character");
        if (character.contains("locomotion"))
        {
            const auto& current=character.at("locomotion");
            const bool same_move=current.at("move").at("sha256")==locomotion.at("move").at("sha256");
            if(current.contains("turn_positive")&&(!same_move||
                current.at("idle").at("sha256")!=locomotion.at("idle").at("sha256")||
                current.at("move_speed_mps").get<float>()!=speed||current.at("blend_seconds").get<float>()!=blend||
                (transition_blend&&*transition_blend!=project_.character_locomotion->transition_blend)))
                throw std::runtime_error("Clear the authored turn motion pair before changing its Idle/Move source, speed, or blend.");

            if (!same_move && (current.contains("walk_cycle_meters") || current.contains("walk_support") || current.contains("move_visual_root_y_curve") || current.contains("reviewed_move_visual_root_x_curve") || current.contains("move_visual_swing_arc")))
                throw std::runtime_error(current.contains("move_visual_swing_arc") ?
                    "Clear the authored walk stride, foot contacts and visual height before replacing the Move clip. Also clear the Move swing arc." :
                    "Clear the authored walk stride, foot contacts and visual height before replacing the Move clip.");
            // Stride and contact phases describe the Move bytes, not Idle or Air.
            // Keep all other authored fields, including unknown forward extensions.
            auto updated=current;
            for (auto it=locomotion.begin(); it!=locomotion.end(); ++it)
            {
                // Toggling a presentation option must not rewrite an unchanged
                // authored decimal through the float UI representation.
                if ((it.key()=="move_speed_mps" || it.key()=="blend_seconds") &&
                    current.at(it.key()).get<float>()==it.value().get<float>()) continue;
                updated[it.key()]=it.value();
            }
            locomotion=std::move(updated);
        }
        if (air_one_shot)
        {
            if (*air_one_shot) locomotion["air_playback"]="one_shot";
            else locomotion.erase("air_playback");
        }
        if (transition_blend)
        {
            if (!ValidLocomotionTransitionBlend(*transition_blend))
                throw std::runtime_error("Locomotion transition blend seconds must be 0.025–2; entry phase must be [0,1).");
            const auto update=[&](const char* name,const std::optional<float>& value) {
                if (!value) locomotion.erase(name);
                else if (!locomotion.contains(name) || locomotion.at(name).get<float>()!=*value)
                    locomotion[name]=*value;
            };
            update("idle_to_move_blend_seconds",transition_blend->idle_to_move_seconds);
            update("move_to_idle_blend_seconds",transition_blend->move_to_idle_seconds);
            update("idle_to_move_phase",transition_blend->idle_to_move_phase);
        }
        character["locomotion"]=std::move(locomotion);
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                if (!candidate.character || candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=project_.character_material_sha256)
                {
                    diagnostic="The character assets changed on disk. Reopen before changing motion.";
                    return false;
                }
                NativeCharacterMotion sampler;
                if (!candidate.character_locomotion ||
                    (transition_blend && candidate.character_locomotion->transition_blend!=*transition_blend) ||
                    !sampler.InitializeLocomotion(*candidate.character,*candidate.character_locomotion))
                {
                    diagnostic="The motion set could not initialize on this avatar's skeleton.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

std::optional<NativeEditSession> NativeEditSession::BindCharacterMaterialProfile(
    const std::filesystem::path& profile,std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if (!source_ || !project_.character || IsDirty())
            throw std::runtime_error("Open a saved Project with an imported character and finish other edits first.");
        if (profile.empty() || profile.has_root_path() || profile.extension()!=".json" ||
            std::ranges::any_of(profile,[](const auto& part){return part=="." || part=="..";}))
            throw std::runtime_error("Choose a project-relative JSON character material profile.");
        const auto root=fs::canonical(source_->project_path.parent_path());
        const auto path=root/profile;
        if (!fs::is_regular_file(fs::symlink_status(path)) || fs::canonical(path)!=path)
            throw std::runtime_error("The material profile must be a project-local regular file without symlinks.");
        constexpr std::size_t limit=8U*1024U*1024U;
        const auto size=fs::file_size(path);
        if (!size || size>limit)
            throw std::runtime_error("The character material profile must be between 1 byte and 8 MiB.");
        std::ifstream input(path,std::ios::binary);
        std::string bytes(static_cast<std::size_t>(size),'\0');
        if (!input.read(bytes.data(),static_cast<std::streamsize>(bytes.size())) ||
            input.peek()!=std::char_traits<char>::eof())
            throw std::runtime_error("The character material profile changed while reading.");
        // Do not let an otherwise valid project-local profile read an image
        // outside this Project. The normal loader still checks image content,
        // digest and the complete slot contract before publishing.
        const auto parsed=nlohmann::ordered_json::parse(bytes);
        const auto& slots=parsed.at("materials");
        if (!slots.is_object()) throw std::runtime_error("Expected a material slot map.");
        for (const auto& slot : slots)
        {
            if (!slot.contains("face_field")) continue;
            const auto name=slot.at("face_field").at("png").get<std::string>();
            const fs::path file(std::u8string(name.begin(),name.end()));
            const auto candidate=(path.parent_path()/file).lexically_normal();
            const auto within=candidate.lexically_relative(root);
            if (file.empty() || file.has_root_path() || within.empty() || *within.begin()==".." ||
                !fs::is_regular_file(fs::symlink_status(candidate)) || fs::canonical(candidate)!=candidate)
                throw std::runtime_error("The face field image must be a project-local regular file without symlinks.");
        }
        const auto digest=picosha2::hash256_hex_string(bytes.begin(),bytes.end());
        const auto relative=profile.generic_u8string();
        const std::string portable_path(relative.begin(),relative.end());
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& character=document.at("character");
        const nlohmann::ordered_json link={{"path",portable_path},{"sha256",digest}};
        if (character.contains("material_profile") && character.at("material_profile")==link)
            throw std::runtime_error("The selected material profile is already bound.");
        character["material_profile"]=link;
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                if (!candidate.character || candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=digest)
                {
                    diagnostic="The character or material profile changed before publishing.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

std::vector<NativeEditSession::EyeOverlayRow> NativeEditSession::CharacterEyeOverlayRows() const
{
    std::vector<EyeOverlayRow> rows;
    if(!project_.character)return rows;
    const auto& actor=*project_.character;
    for(std::size_t i=0;i<actor.materials.size();++i)
    {
        const auto& m=actor.materials[i];
        std::string why;
        const auto owner=fate::npr::EyeOverlayPrimitiveOwner(actor,i,why);
        rows.push_back({m.name,m.semantic,m.region,std::move(why),owner,m.eye_overlay_stack});
    }
    return rows;
}

NativeEditSession::EyeOverlayDraft NativeEditSession::CurrentCharacterEyeOverlayDraft() const
{
    EyeOverlayDraft draft{project_.character_runtime_sha256,project_.character_material_sha256,{}};
    if(project_.character)for(const auto& m:project_.character->materials)
        if(m.eye_overlay_stack)draft.ranked.emplace_back(m.name,*m.eye_overlay_stack);
    return draft;
}

bool NativeEditSession::ValidateCharacterEyeOverlayDraft(const EyeOverlayDraft& draft,std::string& error) const
{
    error.clear();
    const auto reject=[&](std::string why){error=std::move(why);return false;};
    if(!source_||!opened_revision_seal_||!project_.character||IsDirty()||draft.asset_sha256.empty()||draft.profile_sha256.empty()||
        draft.asset_sha256!=project_.character_runtime_sha256||draft.profile_sha256!=project_.character_material_sha256)
        return reject("Reopen the exact saved local character and verified material profile to establish a complete dependency seal; reload stale drafts.");
    const auto& actor=*project_.character;
    if(draft.ranked.empty())return true;
    if(actor.materials.size()>fate::npr::MaxOverlayDraws||actor.primitives.size()>fate::npr::MaxOverlayDraws||
        draft.ranked.size()>actor.materials.size())
        return reject("Eye overlay draft exceeds the material/draw budget.");
    std::set<std::string_view> names,selected;
    for(const auto& m:actor.materials)
        if(m.name.empty()||!names.insert(m.name).second)return reject("Eye overlay requires unique named material slots.");
    std::vector<fate::npr::OverlayDrawOrder> records;
    for(const auto& [slot,stack]:draft.ranked)
    {
        const auto m=std::ranges::find(actor.materials,slot,&CharacterMaterial::name);
        if(m==actor.materials.end()||!selected.insert(slot).second)return reject("Unknown or repeated eye overlay material slot: "+slot);
        if(!fate::npr::ValidOverlayGroup(stack.group)||stack.rank<0||stack.rank>fate::npr::MaxOverlayRank)
            return reject("Invalid eye overlay group or rank: "+slot);
        const auto owner=fate::npr::EyeOverlayPrimitiveOwner(actor,static_cast<std::size_t>(m-actor.materials.begin()),error);
        if(!owner)return false;
        records.push_back({*owner,0.F,stack.group,stack.rank});
    }
    if(!fate::npr::OrderActorOverlayDraws(records))
        return reject("Each eye overlay group requires at least two material owners and unique ranks.");
    return true;
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterEyeOverlayDraft(
    const EyeOverlayDraft& draft,std::string& error,const DescriptorPreflight& prepare) const
{
    if(!prepare){error="Eye overlay revision requires actual renderer preflight.";return std::nullopt;}
    if(!ValidateCharacterEyeOverlayDraft(draft,error))return std::nullopt;
    return WriteCharacterMaterialRevision(MaterialRevisionKind::EyeOverlayOrder,{},{},error,prepare,
        {},{},{},{},{},{},{},{},{},{},{},&draft);
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterFaceLayers(
    const FaceLayerSelection& selection,std::string& error,const DescriptorPreflight& prepare) const
{
    return WriteCharacterMaterialRevision(MaterialRevisionKind::FaceRoles,selection.bangs,selection.lines,error,prepare);
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterArtistRegion(
    std::string_view slot,std::string_view region,std::string& error,const DescriptorPreflight& prepare) const
{
    return WriteCharacterMaterialRevision(MaterialRevisionKind::ArtistRegion,{std::string(slot)},
        {std::string(region)},error,prepare);
}

std::vector<std::string> NativeEditSession::CharacterRampNormalGuideSlots() const
{
    std::vector<std::string> result;
    if (!project_.character)return result;
    const auto& actor=*project_.character;
    std::vector<bool> used(actor.materials.size());
    for(const auto& p:actor.primitives)if(p.material&&*p.material<used.size())used[*p.material]=true;
    for(std::size_t i=0;i<actor.materials.size();++i)
        if(used[i]&&CanUseCharacterRampNormalGuide(actor.materials[i]))result.push_back(actor.materials[i].name);
    return result;
}

std::vector<std::string> NativeEditSession::CharacterRampNormalGuideNodes() const
{
    std::vector<std::string> result;
    if(!project_.character)return result;
    std::map<std::string_view,std::size_t> counts;
    for(const auto& name:project_.character->node_names)if(!name.empty()&&name.size()<=1024)++counts[name];
    for(const auto& [name,count]:counts)if(count==1)result.emplace_back(name);
    return result;
}

std::optional<NativeEditSession::RampNormalGuideSetting> NativeEditSession::CurrentCharacterRampNormalGuide(std::string_view slot) const
{
    if(!project_.character)return std::nullopt;
    const auto& actor=*project_.character;
    const auto found=std::ranges::find(actor.materials,slot,&CharacterMaterial::name);
    if(found==actor.materials.end()||!found->ramp_normal_guide)return std::nullopt;
    const auto& guide=*found->ramp_normal_guide;
    return RampNormalGuideSetting{guide.direction,guide.strength,guide.node ? actor.node_names.at(*guide.node) : std::string{}};
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterRampNormalGuide(std::string_view slot,
    std::optional<RampNormalGuideSetting> guide,std::string& error,const DescriptorPreflight& prepare) const
{
    if(!prepare){error="Ramp normal guide requires a prepared renderer preflight.";return std::nullopt;}
    return WriteCharacterMaterialRevision(MaterialRevisionKind::RampNormalGuide,{std::string(slot)},{},error,prepare,
        std::nullopt,{},std::nullopt,std::nullopt,std::nullopt,std::nullopt,std::nullopt,std::nullopt,
        std::nullopt,std::nullopt,guide);
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterBaseColor(
    std::string_view slot,std::optional<std::array<float,3>> rgb,std::string& error,
    const DescriptorPreflight& prepare) const
{
    return WriteCharacterMaterialRevision(MaterialRevisionKind::BaseColor,{std::string(slot)},{},
        error,prepare,std::nullopt,{},rgb);
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterFacePaintedShadow(
    std::string_view slot,std::optional<CharacterFacePaintedShadow> paint,std::string& error,
    const DescriptorPreflight& prepare) const
{
    return WriteCharacterMaterialRevision(MaterialRevisionKind::FacePaintedShadow,{std::string(slot)},{},
        error,prepare,std::nullopt,{},std::nullopt,std::nullopt,std::nullopt,std::nullopt,std::nullopt,
        std::nullopt,std::nullopt,paint);
}

std::optional<NativeEditSession> NativeEditSession::ConfigureReviewedFaceFieldResource(
    std::string_view slot,std::string_view resource_sha256,std::string& error,const DescriptorPreflight& prepare) const
{
    if(!prepare){error="Reviewed face field requires explicit candidate preflight.";return std::nullopt;}
    return WriteCharacterMaterialRevision(MaterialRevisionKind::ReviewedFaceField,
        {std::string(slot)},{std::string(resource_sha256)},error,prepare);
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterGarmentSolver(
    std::string_view slot,bool physical,std::string& error,const DescriptorPreflight& prepare,
    std::optional<float> max_skin_distance,const std::optional<std::vector<std::string>>& waist_nodes,
    std::optional<JoltFabricMaterial> fabric) const
{
    return WriteCharacterMaterialRevision(MaterialRevisionKind::GarmentSolver,{std::string(slot)},{},
        error,prepare,std::nullopt,{},std::nullopt,std::nullopt,physical,max_skin_distance,waist_nodes,std::nullopt,fabric);
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterGarmentCage(
    std::string_view slot,const std::optional<fs::path>& source,std::string& error,
    const DescriptorPreflight& prepare) const
{
    try
    {
        if(!source_||!project_.character||!prepare||IsDirty())
            throw std::runtime_error("Open saved garment and provide actual preview/solver preflight.");
        const auto& actor=*project_.character;
        const auto current=std::ranges::find_if(actor.garment_contacts,[&](const auto& g){
            return actor.materials.at(g.material_slot).name==slot;
        });
        if(current==actor.garment_contacts.end())
            throw std::runtime_error("Choose an existing verified Cloth garment.");
        std::string raw;
        if(source)
        {
            if(!current->jolt_cloth)throw std::runtime_error("Enable Jolt before importing an authored cage.");
            if(source->empty()||source->has_root_path()||source->is_absolute())
                throw std::runtime_error("Choose a Project-relative cage JSON file.");
            const auto root=fs::canonical(source_->project_path.parent_path());
            const auto file=fs::canonical(root / *source);
            const auto relative=file.lexically_relative(root);
            if(relative.empty()||*relative.begin()==".."||!fs::is_regular_file(file)||file.extension()!=".json")
                throw std::runtime_error("Authored cage JSON must be inside the Project folder.");
            const auto length=fs::file_size(file);
            if(!length||length>256U*1024U)throw std::runtime_error("Authored cage JSON exceeds 256 KiB.");
            raw=ReadNativeSourceFile(file);
            if(raw.size()!=length||ReadNativeSourceFile(file)!=raw)throw std::runtime_error("Authored cage changed while reading.");
            if(!nlohmann::ordered_json::parse(raw).is_object())throw std::runtime_error("Authored cage needs a JSON object.");
        }
        return WriteCharacterMaterialRevision(MaterialRevisionKind::GarmentSolver,{std::string(slot)},{},error,prepare,
            std::nullopt,{},std::nullopt,std::nullopt,current->jolt_cloth,std::nullopt,std::nullopt,
            std::optional<std::string>{std::move(raw)});
    }
    catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterHairStyle(
    std::string_view slot,const HairBandStyle& style,std::string& error,
    const DescriptorPreflight& prepare) const
{
    return WriteCharacterMaterialRevision(MaterialRevisionKind::HairStyle,{std::string(slot)},{},
        error,prepare,std::nullopt,{},std::nullopt,style);
}

std::vector<std::string> NativeEditSession::PaintedOutlineMaterialSlots() const
{
    if (!project_.character) return {};
    const auto& actor=*project_.character;
    std::vector<bool> present(actor.materials.size());
    for (const auto& primitive : actor.primitives)
    {
        if (!primitive.material || present[*primitive.material]) continue;
        const auto& material=actor.materials[*primitive.material];
        if (material.alpha==CharacterMaterial::Alpha::Blend) continue;
        const auto& vertices=actor.vertex_streams[primitive.vertex_stream];
        present[*primitive.material]=std::ranges::any_of(primitive.indices,[&](auto i) {
            return vertices[i].outline_vertex_alpha<1.F;
        });
    }
    std::vector<std::string> result;
    for (std::size_t i=0;i<actor.materials.size();++i)
        if (present[i] || actor.materials[i].use_outline_vertex_alpha) result.push_back(actor.materials[i].name);
    return result;
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterOutlineWeights(
    const std::vector<std::string>& slots,std::string& error,const DescriptorPreflight& prepare) const
{
    return WriteCharacterMaterialRevision(MaterialRevisionKind::OutlineWeights,slots,{},error,prepare);
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterCorrectivePitch(
    std::string_view slot,std::optional<CharacterCorrectionPitch> pitch,std::string& error,
    const DescriptorPreflight& prepare) const
{
    return WriteCharacterMaterialRevision(MaterialRevisionKind::CorrectivePitch,
        {std::string(slot)},{},error,prepare,pitch);
}

std::vector<std::string> NativeEditSession::CharacterCameraMorphTargets(std::string_view slot) const
{
    if (!project_.character) return {};
    const auto& actor=*project_.character;
    const auto material=std::ranges::find(actor.materials,slot,&CharacterMaterial::name);
    if (material==actor.materials.end()) return {};
    const auto index=static_cast<std::uint32_t>(material-actor.materials.begin());
    std::vector<std::string> result;
    bool first=true;
    for (const auto& p : actor.primitives)
    {
        if (p.material!=index) continue;
        const auto can_use=[&](const std::string& name) {
            if (name.empty()) return false;
            const auto target=std::ranges::find(p.morph_targets,name,&CharacterMorphTarget::name);
            return target!=p.morph_targets.end() && target->position &&
                std::count_if(p.morph_targets.begin(),p.morph_targets.end(),
                    [&](const auto& other){return other.name==name;})==1 &&
                (!target->normal || std::ranges::all_of(actor.vertex_streams.at(p.vertex_stream),
                    [](const auto& vertex){return vertex.normal.has_value();}));
        };
        if (first)
        {
            for (const auto& target : p.morph_targets) if (can_use(target.name)) result.push_back(target.name);
            first=false;
        }
        else std::erase_if(result,[&](const auto& name){return !can_use(name);});
        if (result.empty()) break;
    }
    return result;
}

std::vector<NativeEditSession::CameraMorphSetting> NativeEditSession::CurrentCharacterCameraMorphs(
    std::string_view slot) const
{
    if (!project_.character) return {};
    const auto& actor=*project_.character;
    const auto material=std::ranges::find(actor.materials,slot,&CharacterMaterial::name);
    if (material==actor.materials.end()) return {};
    const auto index=static_cast<std::uint32_t>(material-actor.materials.begin());
    std::vector<CameraMorphSetting> result;
    for (const auto& p : actor.primitives)
        if (p.material==index)
        {
            for (const auto& m:p.camera_morphs)
                result.push_back({p.morph_targets.at(m.target).name,actor.node_names.at(m.head),
                    m.yaw_degrees,m.pitch_degrees,m.yaw_radius_degrees,m.pitch_radius_degrees,m.peak_weight,
                    m.yaw_core_degrees,m.pitch_core_degrees});
            break;
        }
    return result;
}

std::optional<NativeEditSession::CameraMorphSetting> NativeEditSession::CurrentCharacterCameraMorph(
    std::string_view slot) const
{
    const auto settings=CurrentCharacterCameraMorphs(slot);
    return settings.size()==1 ? std::optional{settings.front()} : std::nullopt;
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterCameraMorph(
    std::string_view slot,const std::optional<CameraMorphSetting>& morph,std::string& error,
    const DescriptorPreflight& prepare) const
{
    if (CurrentCharacterCameraMorphs(slot).size()>1)
    {
        error="Use the list editor to change a slot with multiple camera morphs.";
        return std::nullopt;
    }
    return ConfigureCharacterCameraMorphs(slot,morph ? std::vector{*morph} : std::vector<CameraMorphSetting>{},error,prepare);
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterCameraMorphs(
    std::string_view slot,const std::vector<CameraMorphSetting>& morphs,std::string& error,
    const DescriptorPreflight& prepare) const
{
    return WriteCharacterMaterialRevision(MaterialRevisionKind::CameraMorph,
        {std::string(slot)},{},error,prepare,std::nullopt,morphs);
}

std::optional<NativeEditSession> NativeEditSession::WriteCharacterMaterialRevision(
    MaterialRevisionKind kind,const std::vector<std::string>& primary,const std::vector<std::string>& secondary,
    std::string& error,const DescriptorPreflight& prepare,std::optional<CharacterCorrectionPitch> pitch,
    const std::vector<CameraMorphSetting>& morphs,std::optional<std::array<float,3>> rgb,
    std::optional<HairBandStyle> hair,std::optional<bool> physical_garment,std::optional<float> max_garment_excursion,
    const std::optional<std::vector<std::string>>& waist_nodes,const std::optional<std::string>& authored_cage_json,
    std::optional<JoltFabricMaterial> fabric,std::optional<CharacterFacePaintedShadow> face_paint,
    std::optional<RampNormalGuideSetting> ramp_guide,const EyeOverlayDraft* eye_overlay) const
{
    try
    {
        if (!source_ || !project_.character || project_.character_material_sha256.empty() || IsDirty())
            throw std::runtime_error("Open a saved Project with a verified character material profile.");
        const bool roles=kind==MaterialRevisionKind::FaceRoles;
        const bool outlines=kind==MaterialRevisionKind::OutlineWeights;
        const bool camera_morph=kind==MaterialRevisionKind::CameraMorph;
        const bool base_color=kind==MaterialRevisionKind::BaseColor;
        const bool artist_region=kind==MaterialRevisionKind::ArtistRegion;
        const bool ramp_normal_guide=kind==MaterialRevisionKind::RampNormalGuide;
        const bool reviewed_face_field=kind==MaterialRevisionKind::ReviewedFaceField;
        const bool overlay_order=kind==MaterialRevisionKind::EyeOverlayOrder;
        if((ramp_normal_guide||overlay_order)&&(ReadNativeSourceFile(source_->project_path)!=source_->project_bytes||
            ReadNativeSourceFile(source_->recipe_path)!=source_->recipe_bytes))
            throw std::runtime_error("Project or Recipe changed on disk; reopen before editing the material profile.");
        const bool hair_style=kind==MaterialRevisionKind::HairStyle;
        const bool garment_solver=kind==MaterialRevisionKind::GarmentSolver;
        const bool painted_shadow=kind==MaterialRevisionKind::FacePaintedShadow;
        if (roles && (primary.empty()!=secondary.empty()))
            throw std::runtime_error("Choose both front bangs and eye-line slots, or clear both roles.");
        const auto root=fs::canonical(source_->project_path.parent_path());
        auto doc=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& link=doc.at("character").at("material_profile");
        const auto relative_path=fs::u8path(link.at("path").get<std::string>());
        if (relative_path.empty() || relative_path.has_root_path())
            throw std::runtime_error("Choose a Project-relative character material profile.");
        const auto profile_path=fs::canonical(root/relative_path);
        const auto relative=profile_path.lexically_relative(root);
        if (relative.empty() || *relative.begin()==".." || !fs::is_regular_file(profile_path))
            throw std::runtime_error("The character material profile must be inside the Project folder.");
        if (profile_path!=(root/relative_path).lexically_normal())
            throw std::runtime_error("A symlink cannot be the source of an authored material revision.");
        constexpr std::size_t limit=8U*1024U*1024U;
        const auto read_profile=[&](const fs::path& path) {
            if (!fs::is_regular_file(fs::symlink_status(path)))
                throw std::runtime_error("The character material revision must be a regular file.");
            const auto size=fs::file_size(path);
            if (!size || size>limit) throw std::runtime_error("Character material revision exceeds the size limit.");
            std::ifstream input(path,std::ios::binary);
            std::string bytes(static_cast<std::size_t>(size),'\0');
            if (!input.read(bytes.data(),static_cast<std::streamsize>(bytes.size())) ||
                input.peek()!=std::char_traits<char>::eof())
                throw std::runtime_error("Character material revision changed during reading.");
            return bytes;
        };
        const auto digest=[](const std::string& bytes){return picosha2::hash256_hex_string(bytes.begin(),bytes.end());};
        const auto before=read_profile(profile_path);
        if (digest(before)!=project_.character_material_sha256)
            throw std::runtime_error("The character material profile changed on disk. Reopen before editing it.");
        auto profile=nlohmann::ordered_json::parse(before);
        auto& slots=profile.at("materials");
        if (roles)
        {
            for (auto& slot : slots) slot.erase("face_layer");
            const auto set=[&](const std::vector<std::string>& names,const char* role) {
                for (const auto& name : names)
                {
                    if (!slots.contains(name) || slots.at(name).contains("face_layer"))
                        throw std::runtime_error("Unknown or duplicate face-layer material slot: "+name);
                    slots.at(name)["face_layer"]=role;
                }
            };
            set(primary,"bangs_occluder");
            set(secondary,"reveal_line");
        }
        else if (outlines)
        {
            const auto eligible=PaintedOutlineMaterialSlots();
            // Retain explicit false values on unselected slots; clear active ones.
            for (auto& slot : slots)
                if (slot.value("use_outline_vertex_alpha",false)) slot.erase("use_outline_vertex_alpha");
            std::vector<std::string> selected;
            for (const auto& name : primary)
            {
                if (!slots.contains(name) || std::ranges::find(eligible,name)==eligible.end() ||
                    std::ranges::find(selected,name)!=selected.end())
                    throw std::runtime_error("Unknown, duplicate or unpainted outline material slot: "+name);
                slots.at(name)["use_outline_vertex_alpha"]=true;
                selected.push_back(name);
            }
        }
        else if (camera_morph)
        {
            const auto& slot=primary.at(0);
            if (!slots.contains(slot)) throw std::runtime_error("Unknown camera morph material slot: "+slot);
            auto& authored=slots.at(slot);
            if (morphs.size()>MaxCameraMorphsPerMaterial)
                throw std::runtime_error("A slot supports at most four camera morphs.");
            if (CurrentCharacterCameraMorphs(slot)==morphs)
                throw std::runtime_error("The character already uses these camera morphs.");
            const auto targets=CharacterCameraMorphTargets(slot);
            auto bindings=nlohmann::ordered_json::array();
            std::vector<std::string> used;
            const auto valid=[](float value,float lo,float hi){return std::isfinite(value) && value>=lo && value<=hi;};
            for (const auto& morph : morphs)
            {
                if (std::ranges::find(targets,morph.target)==targets.end() || std::ranges::find(used,morph.target)!=used.end())
                    throw std::runtime_error("Camera morphs require distinct supported targets shared across the slot.");
                if (!valid(morph.yaw_degrees,-180.F,180.F) || !valid(morph.pitch_degrees,-90.F,90.F) ||
                    !valid(morph.yaw_radius_degrees,1.F,90.F) || !valid(morph.pitch_radius_degrees,1.F,90.F) ||
                    !valid(morph.peak_weight,0.F,1.F) || morph.peak_weight==0.F ||
                    !valid(morph.yaw_core_degrees,0.F,morph.yaw_radius_degrees-1.F) ||
                    !valid(morph.pitch_core_degrees,0.F,morph.pitch_radius_degrees-1.F))
                    throw std::runtime_error("Camera morph angles, range, core and peak must be finite and in bounds.");
                used.push_back(morph.target);
                bindings.push_back({{"target",morph.target},{"head",morph.head},
                    {"yaw_degrees",morph.yaw_degrees},{"pitch_degrees",morph.pitch_degrees},
                    {"yaw_radius_degrees",morph.yaw_radius_degrees},{"pitch_radius_degrees",morph.pitch_radius_degrees},
                    {"peak_weight",morph.peak_weight}});
                if (morph.yaw_core_degrees>0.F) bindings.back()["yaw_core_degrees"]=morph.yaw_core_degrees;
                if (morph.pitch_core_degrees>0.F) bindings.back()["pitch_core_degrees"]=morph.pitch_core_degrees;
            }
            authored.erase("camera_morph");
            authored.erase("camera_morphs");
            if (bindings.size()==1) authored["camera_morph"]=bindings.front();
            else if (!bindings.empty()) authored["camera_morphs"]=std::move(bindings);
        }
        else if (garment_solver)
        {
            const auto& slot=primary.at(0);
            const auto& actor=*project_.character;
            const auto current=std::ranges::find_if(actor.garment_contacts,[&](const auto& g) {
                return actor.materials.at(g.material_slot).name==slot;
            });
            if (!physical_garment || current==actor.garment_contacts.end() || !slots.contains(slot) ||
                !slots.at(slot).contains("garment_contact"))
                throw std::runtime_error("Choose a Cloth slot with an existing verified garment collision binding.");
            if (max_garment_excursion && (!*physical_garment || !std::isfinite(*max_garment_excursion) ||
                *max_garment_excursion<.04F || *max_garment_excursion>.25F))
                throw std::runtime_error("Jolt garment excursion must be finite, 0.04 to 0.25 meters, on an enabled solver.");
            const bool excursion_changed=max_garment_excursion &&
                *max_garment_excursion!=current->jolt_max_skin_distance_metres;
            if (waist_nodes && !*physical_garment)
                throw std::runtime_error("Enable Jolt before editing the waist skin guide.");
            std::vector<std::string> original_waist_nodes;
            for(auto n:current->jolt_waist_follow_nodes)original_waist_nodes.push_back(actor.node_names.at(n));
            const bool waist_changed=waist_nodes&&*waist_nodes!=original_waist_nodes;
            if(fabric&&(!*physical_garment||!prepare||!ValidJoltFabricMaterial(*fabric)))
                throw std::runtime_error("Enable Jolt and provide valid fabric values and a real solver preflight.");
            const bool fabric_changed=fabric&&*fabric!=current->jolt_fabric_material;
            const auto& original_binding=slots.at(slot).at("garment_contact");
            const bool cage_changed=authored_cage_json&&
                (authored_cage_json->empty()?original_binding.contains("jolt_authored_cage"):
                 !original_binding.contains("jolt_authored_cage") ||
                 original_binding.at("jolt_authored_cage")!=nlohmann::ordered_json::parse(*authored_cage_json));
            if (*physical_garment==current->jolt_cloth && !excursion_changed && !waist_changed && !cage_changed && !fabric_changed)
                throw std::runtime_error("The garment already uses this solver and physical settings.");
            if (*physical_garment && !current->jolt_cloth &&
                ((!project_.character_binds_player && !project_.character_route_goal) || !project_.character_locomotion ||
                std::ranges::any_of(actor.garment_contacts,[](const auto& g){return g.jolt_cloth;})))
                throw std::runtime_error("Jolt garment requires one player or routed scene locomotion cloth.");
            auto& binding=slots.at(slot).at("garment_contact");
            if (*physical_garment) binding["jolt_cloth"]=true;
            else binding.erase("jolt_cloth");
            // An unchanged value is not rewritten: exact signed material bytes
            // and optional default semantics survive a solver-only toggle.
            if (excursion_changed)
            {
                if (*max_garment_excursion==.22F) binding.erase("jolt_max_skin_distance_metres");
                else binding["jolt_max_skin_distance_metres"]=*max_garment_excursion;
            }
            if(waist_changed)
            {
                if(waist_nodes->empty())binding.erase("jolt_waist_follow_nodes");
                else binding["jolt_waist_follow_nodes"]=*waist_nodes;
            }
            if(fabric_changed)
            {
                if(*fabric==JoltFabricMaterial{})binding.erase("jolt_fabric_material");
                else
                {
                    // Preserve unchanged signed artist-authored channel values
                    // and existing key order. Omitted material uses defaults.
                    const auto& old=current->jolt_fabric_material;
                    if(!binding.contains("jolt_fabric_material"))
                        binding["jolt_fabric_material"]={{"stretch_compliance",fabric->stretch_compliance},
                            {"shear_compliance",fabric->shear_compliance},{"bend_compliance",fabric->bend_compliance},
                            {"friction",fabric->friction},{"damping",fabric->damping}};
                    else
                    {
                        auto& value=binding.at("jolt_fabric_material");
                        if(fabric->stretch_compliance!=old.stretch_compliance)value["stretch_compliance"]=fabric->stretch_compliance;
                        if(fabric->shear_compliance!=old.shear_compliance)value["shear_compliance"]=fabric->shear_compliance;
                        if(fabric->bend_compliance!=old.bend_compliance)value["bend_compliance"]=fabric->bend_compliance;
                        if(fabric->friction!=old.friction)value["friction"]=fabric->friction;
                        if(fabric->damping!=old.damping)value["damping"]=fabric->damping;
                    }
                }
            }
            if(cage_changed)
            {
                if(authored_cage_json->empty())binding.erase("jolt_authored_cage");
                else binding["jolt_authored_cage"]=nlohmann::ordered_json::parse(*authored_cage_json);
            }
        }
        else if (hair_style)
        {
            const auto& slot=primary.at(0);
            const auto& materials=project_.character->materials;
            const auto selected=std::ranges::find(materials,slot,&CharacterMaterial::name);
            if (!hair || !slots.contains(slot) || !slots.at(slot).contains("hair_band") ||
                selected==materials.end() || selected->semantic!="Hair" || !selected->hair_image)
                throw std::runtime_error("Choose a Hair slot with an existing verified painted band.");
            const auto valid=[](float v){return std::isfinite(v) && v>=0.F && v<=1.F;};
            if (!std::ranges::all_of(hair->band,valid) || hair->band[1]<=0.F ||
                hair->band[2]>hair->band[1] || !valid(hair->view_response) ||
                !std::ranges::all_of(hair->tint,valid))
                throw std::runtime_error("Hair band values must be finite in [0,1], with positive width and softness no greater than width.");
            const auto previous=CurrentHairBandStyle(*selected);
            if (*hair==previous)
                throw std::runtime_error("The character already uses this hair style.");
            auto& band=slots.at(slot).at("hair_band");
            // A mask-filter toggle is not permission to reserialize unchanged
            // artist channels or introduce previously omitted defaults.
            constexpr std::array<const char*,4> keys{"center","width","softness","strength"};
            for (std::size_t channel=0;channel<keys.size();++channel)
                if (hair->band[channel]!=previous.band[channel]) band[keys[channel]]=hair->band[channel];
            if (hair->view_response!=previous.view_response) band["view_response"]=hair->view_response;
            if (hair->tint!=previous.tint)
            {
                if (band.contains("highlight_tint"))
                    for (std::size_t channel=0;channel<hair->tint.size();++channel)
                    {
                        if (hair->tint[channel]!=previous.tint[channel]) band["highlight_tint"][channel]=hair->tint[channel];
                    }
                else band["highlight_tint"]=hair->tint;
            }
            if (hair->mask_mips!=previous.mask_mips)
            {
                if (hair->mask_mips) band["mask_mips"]=true;
                else band.erase("mask_mips");
            }
        }
        else if (reviewed_face_field)
        {
            const auto& slot=primary.at(0);
            const auto& hash=secondary.at(0);
            if(!prepare||hash.size()!=64||!std::ranges::all_of(hash,[](char c){
                return (c>='0'&&c<='9')||(c>='a'&&c<='f');}))
                throw std::runtime_error("Explicit reviewed Face resource SHA-256 is required.");
            if(!slots.contains(slot)||!slots.at(slot).contains("face_field"))
                throw std::runtime_error("Choose an existing verified full-UV0 Face field.");
            auto& field=slots.at(slot).at("face_field");
            if(field.contains("uv_rect"))
                throw std::runtime_error("Reviewed full-UV0 pigment cannot replace an atlas Face field.");
            const auto filename="artist-face-field-"+hash+".png";
            const auto image=profile_path.parent_path()/filename;
            const auto data=read_profile(image);
            if(data.size()>1024U*1024U||digest(data)!=hash)
                throw std::runtime_error("Reviewed Face resource bytes do not match their SHA-256.");
            if(field.at("sha256")==hash)
                throw std::runtime_error("Face field already uses the reviewed resource bytes.");
            field["png"]=filename;field["sha256"]=hash;
        }
        else if (painted_shadow)
        {
            const auto& slot=primary.at(0);
            if(!slots.contains(slot)||!slots.at(slot).contains("face_field"))
                throw std::runtime_error("Choose a material with an existing signed Face field.");
            auto& field=slots.at(slot).at("face_field");
            if(face_paint)
            {
                if(!std::isfinite(face_paint->strength)||face_paint->strength<0.F||face_paint->strength>1.F||
                    !std::ranges::all_of(face_paint->tint_linear,[](float v){return std::isfinite(v)&&v>=0.F&&v<=1.F;}))
                    throw std::runtime_error("Painted face shadow parameters must be finite and in [0,1].");
                field["painted_shadow"]={{"strength",face_paint->strength},{"tint_linear",face_paint->tint_linear}};
            }
            else field.erase("painted_shadow");
        }
        else if (overlay_order)
        {
            if(!eye_overlay||!prepare||!ValidateCharacterEyeOverlayDraft(*eye_overlay,error))
                throw std::runtime_error(error.empty()?"Eye overlay revision requires a validated complete draft.":error);
            // A v1 no-op must not normalize or migrate an ordinary profile.
            const auto old=fate::npr::ParseCharacterMaterialProfile(before,project_.character_runtime_sha256);
            if(eye_overlay->ranked.empty()&&old.at("version")==1)
                throw std::runtime_error("The character already uses ordinary alpha ordering.");
            if(old.at("version")==1&&old.contains("asset_sha256"))
                throw std::runtime_error("Legacy profile already contains asset_sha256; explicit migration requires a reviewed profile.");
            for(auto& entry:slots)entry.erase("eye_overlay_stack");
            if(eye_overlay->ranked.empty())
            {
                profile["version"]=1;
                profile.erase("asset_sha256");
            }
            else
            {
                // ordered_json stores object members in a vector. Edit
                // materials before inserting the top-level asset digest:
                // insertion can invalidate the existing slots reference.
                for(const auto& [slot,stack]:eye_overlay->ranked)
                {
                    if(!slots.contains(slot))throw std::runtime_error("Eye overlay slot is absent from the signed profile: "+slot);
                    slots.at(slot)["eye_overlay_stack"]={{"group",stack.group},{"rank",stack.rank}};
                }
                profile["version"]=2;
                profile["asset_sha256"]=eye_overlay->asset_sha256;
            }
            // Never silently discard legacy notes/unknown keys on migration.
            (void)fate::npr::ParseCharacterMaterialProfile(profile.dump(),eye_overlay->asset_sha256);
        }
        else if (ramp_normal_guide)
        {
            const auto& slot=primary.at(0);
            const auto eligible=CharacterRampNormalGuideSlots();
            if(!prepare||!slots.contains(slot)||std::ranges::find(eligible,slot)==eligible.end())
                throw std::runtime_error("Choose an ordinary opaque or masked assigned material and provide renderer preflight for a ramp normal guide.");
            auto& authored=slots.at(slot);
            const auto previous=CurrentCharacterRampNormalGuide(slot);
            if(ramp_guide)
            {
                CharacterRampNormalGuide decoded{ramp_guide->direction,ramp_guide->strength,{}};
                if(!ValidRampNormalGuide(decoded))
                    throw std::runtime_error("Ramp normal guide needs bounded nonzero direction and strength [0,1].");
                if(!ramp_guide->node.empty())
                {
                    const auto nodes=CharacterRampNormalGuideNodes();
                    if(std::ranges::find(nodes,ramp_guide->node)==nodes.end())
                        throw std::runtime_error("Ramp normal guide needs a unique existing rig node, or Actor local.");
                    const auto& actor=*project_.character;
                    decoded.node=static_cast<std::uint32_t>(std::ranges::find(actor.node_names,ramp_guide->node)-actor.node_names.begin());
                    constexpr std::array<float,16> identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
                    auto active=decoded;active.strength=1.F;
                    if(ResolveRampNormalGuide(active,identity.data(),actor.bind_world)[3]==0.F)
                        throw std::runtime_error("Ramp normal guide node has a degenerate bind direction.");
                }
                if(ramp_guide->strength==0.F)ramp_guide.reset();
            }
            if(previous==ramp_guide)
                throw std::runtime_error("The character already uses this ramp normal guide.");
            if(!ramp_guide)authored.erase("ramp_normal_guide");
            else
            {
                // A strength-only edit keeps original signed direction decimals,
                // node and field order; edit only channels whose UI values changed.
                if(!previous)authored["ramp_normal_guide"]={{"direction",ramp_guide->direction},{"strength",ramp_guide->strength}};
                auto& guide=authored.at("ramp_normal_guide");
                if(previous)
                {
                    for(unsigned i=0;i<3;++i)if(previous->direction[i]!=ramp_guide->direction[i])guide["direction"][i]=ramp_guide->direction[i];
                    if(previous->strength!=ramp_guide->strength)guide["strength"]=ramp_guide->strength;
                }
                if(!previous||previous->node!=ramp_guide->node)
                {
                    if(ramp_guide->node.empty())guide.erase("node");
                    else guide["node"]=ramp_guide->node;
                }
            }
        }
        else if (artist_region)
        {
            const auto& slot=primary.at(0);
            const auto& region=secondary.at(0);
            if (!slots.contains(slot) || !slots.at(slot).contains("region") || !slots.at(slot).at("region").is_string())
                throw std::runtime_error("Choose a slot with an explicit saved material region.");
            auto& authored=slots.at(slot);
            const auto previous=authored.at("region").get<std::string>();
            if ((!previous.empty()&&!ValidArtistMaterialRegion(previous)) ||
                (!region.empty()&&!ValidArtistMaterialRegion(region)))
                throw std::runtime_error("Only explicit Artist.name or empty regions can be authored here; built-in regions are protected.");
            authored["region"]=region;
        }
        else if (base_color)
        {
            const auto& slot=primary.at(0);
            if (!slots.contains(slot)) throw std::runtime_error("Unknown character base color slot: "+slot);
            auto& authored=slots.at(slot);
            if (rgb)
            {
                if (!std::ranges::all_of(*rgb,[](float v){return std::isfinite(v) && v>=0.F && v<=1.F;}))
                    throw std::runtime_error("Character base color channels must be finite and in [0,1].");
                authored["base_color_rgb"]=*rgb;
            }
            else authored.erase("base_color_rgb");
        }
        else
        {
            const auto& slot=primary.at(0);
            if (!slots.contains(slot) || !slots.at(slot).contains("camera_correction"))
                throw std::runtime_error("Camera pitch requires a material with an existing face corrective.");
            auto& corrective=slots.at(slot).at("camera_correction");
            if (pitch) corrective["pitch"]={{"above_scale",pitch->above_scale},{"below_scale",pitch->below_scale}};
            else corrective.erase("pitch");
        }
        const auto unchanged=nlohmann::json::parse(before);
        if (nlohmann::json(profile)==unchanged)
            throw std::runtime_error(roles ? "The character already uses these face-layer roles." :
                outlines ? "The character already uses these outline weights." :
                    camera_morph ? "The character already uses this camera morph." :
                    base_color ? "The character already uses this base color override." :
                    artist_region ? "The character already uses this artist region." :
                    ramp_normal_guide ? "The character already uses this ramp normal guide." :
                    overlay_order ? "The character already uses this eye overlay order." :
                    reviewed_face_field ? "The character already uses this reviewed face field." :
                    painted_shadow ? "The character already uses this painted face shadow." :
                    hair_style ? "The character already uses this hair style." :
                    garment_solver ? "The garment already uses this solver." :
                    "The character already uses these camera pitch strengths.");
        const auto next_bytes=profile.dump(2)+'\n';
        if (next_bytes.size()>limit) throw std::runtime_error("The edited character material profile exceeds the size limit.");
        const auto next_hash=digest(next_bytes);
        // Keep authored relative image references anchored to the source's
        // directory, never move/overwrite the old profile or any image file.
        const auto destination=profile_path.parent_path()/((roles ? "face-roles-" : outlines ? "outline-weights-" : camera_morph ? "camera-morph-" : base_color ? "base-color-" : artist_region ? "artist-region-" : ramp_normal_guide ? "ramp-normal-guide-" : overlay_order ? "eye-overlay-order-" : reviewed_face_field ? "artist-face-field-" : painted_shadow ? "face-paint-" : hair_style ? "hair-style-" : garment_solver ? "garment-solver-" : "corrective-pitch-")+next_hash+".json");
        const auto next_relative=destination.lexically_relative(root).generic_u8string();
        link["path"]=std::string(next_relative.begin(),next_relative.end());
        link["sha256"]=next_hash;
        DescriptorWriteSlot profile_slot(destination);
        struct Rollback
        {
            fs::path path;
            // An externally changed candidate is no longer our immutable
            // revision. Keep it for diagnosis instead of deleting it.
            std::optional<std::string> owned_bytes;
            bool rollback=false;
            ~Rollback()
            {
                if(!rollback)return;
                if(owned_bytes)try {
                    if(!fs::is_regular_file(fs::symlink_status(path))||
                        fs::file_size(path)!=owned_bytes->size()||ReadNativeSourceFile(path)!=*owned_bytes)return;
                }catch(...){return;}
                std::error_code ignored;fs::remove(path,ignored);
            }
        } generated{destination,overlay_order?std::optional<std::string>{next_bytes}:std::nullopt};
        if (fs::symlink_status(destination).type()!=fs::file_type::not_found)
        {
            if (read_profile(destination)!=next_bytes)
                throw std::runtime_error("An unrelated material file already occupies the revision path.");
        }
        else
        {
            std::ofstream out(profile_slot.Pending(),std::ios::binary|std::ios::trunc);
            out.write(next_bytes.data(),static_cast<std::streamsize>(next_bytes.size()));
            out.close();
            if (!out) throw std::runtime_error("Could not stage the complete character material revision.");
            fs::rename(profile_slot.Pending(),destination);
            generated.rollback=true;
        }
        const DescriptorPreflight candidate_preflight=
            [&](const NativeProject& candidate,std::string& diagnostic) {
                if (!candidate.character || candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=next_hash ||
                    digest(read_profile(profile_path))!=project_.character_material_sha256)
                {
                    diagnostic="The character changed on disk before the new material revision could be committed.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            };
        const auto proposed=doc.dump(2)+'\n';
        auto next=overlay_order?
            PublishReviewedDependencyDescriptor(proposed,error,candidate_preflight,{profile_path},{destination}):
            PublishVerifiedDescriptor(proposed,error,candidate_preflight);
        if (next) generated.rollback=false;
        return next;
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

namespace {
void ReviewCatalogRead(NativeProjectFileAccess* gate,const fs::path& root,const std::string& name)
{
    if(!gate)return;
    const auto relative=fs::u8path(name);
    if(relative.empty()||relative.has_root_path()||std::ranges::any_of(relative,[](const auto& x){return x=="."||x==".."||x.empty();})||
       std::ranges::any_of(name,[](unsigned char c){return c<32||c==127||std::string_view("\\:\"<>|?*").find(c)!=std::string_view::npos;}))
        throw std::runtime_error("Reviewed hair catalog requires portable Project-local paths.");
    gate->BeforeRead(root/relative);
}
std::string IdentityProfileBytes(const fs::path& root,const nlohmann::json& link,NativeProjectFileAccess* gate=nullptr)
{
    const auto relative=fs::u8path(link.at("path").get<std::string>());
    if(relative.empty()||relative.has_root_path())throw std::runtime_error("Identity profile must be Project-relative.");
    ReviewCatalogRead(gate,root,link.at("path").get<std::string>());
    const auto absolute=fs::canonical(root/relative);
    const auto local=absolute.lexically_relative(root);
    if(local.empty()||*local.begin()==".."||!fs::is_regular_file(absolute)||fs::file_size(absolute)>64U*1024U)
        throw std::runtime_error("Identity profile is not a bounded Project-local file.");
    std::ifstream in(absolute,std::ios::binary);
    std::string bytes(static_cast<std::size_t>(fs::file_size(absolute)),'\0');
    if(!in.read(bytes.data(),static_cast<std::streamsize>(bytes.size()))||in.peek()!=std::char_traits<char>::eof()||
        picosha2::hash256_hex_string(bytes.begin(),bytes.end())!=link.at("sha256").get<std::string>())
        throw std::runtime_error("Identity profile changed on disk. Reopen the Project.");
    if(gate)gate->AfterRead(root/relative,bytes);
    return bytes;
}
}


namespace {
using HairJson=nlohmann::ordered_json;
struct HairCatalogEntry {
    std::string id,label,asset_manifest,asset_sha;
    HairJson material;
};
std::vector<HairCatalogEntry> ReadHairCatalog(const fs::path& root,const HairJson& document,NativeProjectFileAccess* gate=nullptr)
{
    if(!document.contains("editor_hair_modules"))return {};
    const auto& link=document.at("editor_hair_modules");
    if(!link.is_object()||link.size()!=2)throw std::runtime_error("Invalid signed hair catalog link.");
    const auto data=HairJson::parse(IdentityProfileBytes(root,link,gate));
    if(!data.is_object()||data.size()!=2||data.at("version")!=1||!data.at("variants").is_array()||
        data.at("variants").size()<2||data.at("variants").size()>16)
        throw std::runtime_error("Hair catalog requires version 1 and 2-16 authored variants.");
    std::set<std::string> ids,hashes;
    auto bounded=[](const std::string& s,std::size_t n){return !s.empty()&&s.size()<=n&&
        std::ranges::none_of(s,[](unsigned char c){return c<32||c==127;});};
    auto digest=[](const std::string& x){return x.size()==64&&std::ranges::all_of(x,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});};
    auto local=[&](const std::string& s){const auto p=fs::u8path(s);if(p.empty()||p.has_root_path())return false;
        if(std::ranges::any_of(p,[](const auto& part){return part=="..";}))return false;
        const auto a=fs::canonical(root/p),r=a.lexically_relative(root);
        return !r.empty()&&*r.begin()!=".."&&fs::is_regular_file(a);};
    std::vector<HairCatalogEntry> entries;
    for(const auto& v:data.at("variants")){
        if(!v.is_object()||v.size()!=5)throw std::runtime_error("Invalid hair module catalog entry.");
        HairCatalogEntry e{v.at("id").get<std::string>(),v.at("label").get<std::string>(),
            v.at("asset_manifest").get<std::string>(),v.at("asset_sha256").get<std::string>(),v.at("material_profile")};
        if(!bounded(e.id,64)||!bounded(e.label,96)||!ids.insert(e.id).second||!digest(e.asset_sha)||!hashes.insert(e.asset_sha).second||
            !local(e.asset_manifest)||!e.material.is_object()||e.material.size()!=2||
            !local(e.material.at("path").get<std::string>())||!digest(e.material.at("sha256").get<std::string>()))
            throw std::runtime_error("Invalid or duplicate hair module member.");
        // Verify the exact material profile now, even for inactive catalog
        // entries. The normal asset loader verifies selected GLB bytes.
        const auto profile_bytes=IdentityProfileBytes(root,e.material,gate);
        if(gate){
            const auto profile=HairJson::parse(profile_bytes);
            const auto parent=(root/fs::u8path(e.material.at("path").get<std::string>())).parent_path();
            for(const auto& material:profile.at("materials"))for(const auto* key:{"face_field","internal_ink_distance"})
                if(material.contains(key))ReviewCatalogRead(gate,parent,material.at(key).at("png").get<std::string>());
        }
        const auto rel=fs::u8path(e.asset_manifest);ReviewCatalogRead(gate,root,e.asset_manifest);
        const auto manifest_path=root/rel;if(fs::file_size(manifest_path)>64U*1024U)throw std::runtime_error("Hair module manifest exceeds 64 KiB.");
        const auto bytes=ReadNativeSourceFile(manifest_path);
        if(gate)gate->AfterRead(manifest_path,bytes);
        const auto manifest=HairJson::parse(bytes);
        if(manifest.at("runtime").at("sha256")!=e.asset_sha)
            throw std::runtime_error("Hair module asset manifest digest does not match the catalog.");
        if(gate){
            if(manifest.at("asset").at("type")!="CharacterAsset"||manifest.at("license").at("id")!="Fate-Internal-Original"||
               manifest.at("license").at("redistribution")!=false||
               !manifest.at("semantic").at("tags").is_array()||!std::ranges::any_of(manifest.at("semantic").at("tags"),[](const auto& t){return t=="fate-original";}))
                throw std::runtime_error("Reviewed hair catalog requires private owner-original CharacterAssets.");
            ReviewCatalogRead(gate,manifest_path.parent_path(),manifest.at("runtime").at("entry").get<std::string>());
        }
        entries.push_back(std::move(e));
    }
    return entries;
}
struct OriginalBaseFamilyEntry {std::string id,label;HairJson hair;std::string face,silhouette;};
std::vector<OriginalBaseFamilyEntry> ReadOriginalBaseFamilies(const fs::path& root,const HairJson& document)
{
    if(!document.contains("editor_original_base_families"))return {};
    const auto& link=document.at("editor_original_base_families");
    if(!link.is_object()||link.size()!=2)throw std::runtime_error("Invalid original base-family link.");
    const auto data=HairJson::parse(IdentityProfileBytes(root,link));
    if(!data.is_object()||data.size()!=2||(data.at("version")!=1&&data.at("version")!=2)||!data.at("families").is_array()||
        data.at("families").size()<2||data.at("families").size()>8)
        throw std::runtime_error("Original base-family catalog requires version 1/2 and 2-8 signed families.");
    std::set<std::string> ids,hashes;std::vector<OriginalBaseFamilyEntry> result;
    std::set<std::string> expected_hair;
    for(const auto& item:data.at("families"))
    {
        const bool v2=data.at("version")==2;
        if(!item.is_object()||item.size()!=(v2?5U:3U))throw std::runtime_error("Invalid original base-family entry.");
        OriginalBaseFamilyEntry entry{item.at("id").get<std::string>(),item.at("label").get<std::string>(),item.at("hair_catalog"),
            v2?item.at("face").get<std::string>():item.at("id").get<std::string>(),
            v2?item.at("silhouette").get<std::string>():"regular"};
        if(entry.silhouette!="regular"&&entry.silhouette!="narrow")throw std::runtime_error("Unknown signed original silhouette.");
        if(entry.face.empty()||entry.face.size()>64||!std::ranges::all_of(entry.face,[](char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-';})||entry.id.empty()||entry.id.size()>64||entry.label.empty()||entry.label.size()>96||
            !std::ranges::all_of(entry.id,[](char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-';})||
            !ids.insert(entry.id).second||!entry.hair.is_object()||entry.hair.size()!=2||
            !hashes.insert(entry.hair.at("sha256").get<std::string>()).second)
            throw std::runtime_error("Invalid or duplicate base-family member.");
        const auto members=ReadHairCatalog(root,HairJson{{"editor_hair_modules",entry.hair}});
        std::set<std::string> member_ids;for(const auto& member:members)member_ids.insert(member.id);
        if(expected_hair.empty())expected_hair=member_ids;
        if(expected_hair!=member_ids)throw std::runtime_error("Every base family must provide the same hair choices.");
        result.push_back(std::move(entry));
    }
    if(data.at("version")==2){
        std::map<std::string,std::set<std::string>> options;
        for(const auto& e:result)
            if(!options[e.face].insert(e.silhouette).second)throw std::runtime_error("Duplicate signed face/body combination.");
        for(const auto& [face,styles]:options)
            if(styles!=std::set<std::string>{"regular","narrow"})throw std::runtime_error("Original face/body catalog requires both silhouettes for each face.");
    }
    return result;
}
namespace HeightGuard {
float OriginalHeightY(float y,float amount){return y+amount*std::clamp((y-.10F)/(.91F-.10F),0.F,1.F);}
using V=std::array<float,3>;
V OriginalHeightPoint(V p,float amount){p[1]=OriginalHeightY(p[1],amount);return p;}
bool Near(V a,V b,float eps=3e-6F){for(unsigned c=0;c<3;++c)if(!std::isfinite(a[c])||!std::isfinite(b[c])||std::abs(a[c]-b[c])>eps)return false;return true;}
V Add(V a,V b){return {a[0]+b[0],a[1]+b[1],a[2]+b[2]};}
V Sub(V a,V b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
float Dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
V Cross(V a,V b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
struct Result{float max_angle=0,max_inverse_error=0,max_vertex_error=0,min_triangle_ratio=1;std::size_t bones=0,vertices=0,targets=0;};
bool HeightVariant(const SkinnedCharacter& a,const SkinnedCharacter& b,float amount,Result& result,std::string& error){
 auto fail=[&](std::string s){error=std::move(s);return false;};
 if(amount!=-.065F&&amount!=.075F)return fail("Unsupported signed original height.");
 if(a.node_names!=b.node_names||a.node_parents!=b.node_parents||a.primitives.size()!=b.primitives.size()||a.skins.size()!=b.skins.size()||
    a.faces_negative_z!=b.faces_negative_z||a.authored_vrm0_springs||b.authored_vrm0_springs||!a.expressions.empty()||!b.expressions.empty())return fail("Original rig hierarchy changed.");
 std::set<unsigned> joints;
 for(std::size_t i=0;i<a.skins.size();++i){
  if(a.skins[i].size()!=b.skins[i].size())return fail("Original skin palette changed.");
  for(std::size_t j=0;j<a.skins[i].size();++j){
   const auto& x=a.skins[i][j];const auto& y=b.skins[i][j];
   if(x.node!=y.node||x.node>=a.bind_world.size()||y.node>=b.bind_world.size())return fail("Joint semantics changed.");
   joints.insert(x.node);const auto& base=a.bind_world[x.node];const auto& neww=b.bind_world[y.node];
   const V p{base[12],base[13],base[14]},q{neww[12],neww[13],neww[14]};
   if(!Near(OriginalHeightPoint(p,amount),q,2e-5F))return fail("Rest translation outside authored height transform: "+a.node_names[x.node]);
   float trace=0;
   std::array<V,3> axis{};
   for(unsigned c=0;c<3;++c){
    axis[c]={neww[c*4],neww[c*4+1],neww[c*4+2]};
    if(std::abs(Dot(axis[c],axis[c])-1.F)>2e-4F)return fail("Height joint basis scale changed.");
    trace+=Dot(axis[c],V{base[c*4],base[c*4+1],base[c*4+2]});
   }
   if(std::abs(Dot(axis[0],axis[1]))>2e-4F||std::abs(Dot(axis[0],axis[2]))>2e-4F||std::abs(Dot(axis[1],axis[2]))>2e-4F||Dot(Cross(axis[0],axis[1]),axis[2])<.999F)return fail("Invalid height joint basis.");
   const auto angle=std::acos(std::clamp((trace-1.F)*.5F,-1.F,1.F))*57.2957795F;
   result.max_angle=std::max(result.max_angle,angle);
   if(angle>12.F)return fail("Height changed bone rotation beyond authored bound: "+a.node_names[x.node]);
   for(unsigned row=0;row<4;++row)for(unsigned col=0;col<4;++col){
    float v=0;for(unsigned k=0;k<4;++k)v+=neww[k*4+row]*y.inverse_bind[col*4+k];
    const auto err=std::abs(v-(row==col?1.F:0.F));result.max_inverse_error=std::max(result.max_inverse_error,err);
    if(err>2e-4F)return fail("Height inverse bind inconsistent with rest: "+a.node_names[x.node]);
   }
  }
 }
 result.bones=joints.size();
 if(result.bones!=38)return fail("Expected original 38-joint height skeleton.");
 if(a.images.size()!=b.images.size()||a.materials.size()!=b.materials.size())return fail("Height changed appearance catalog.");
 for(std::size_t i=0;i<a.images.size();++i)if(a.images[i].encoded!=b.images[i].encoded||a.images[i].media_type!=b.images[i].media_type)return fail("Height changed texture bytes.");
 for(std::size_t i=0;i<a.materials.size();++i)if(a.materials[i].name!=b.materials[i].name||a.materials[i].base_color!=b.materials[i].base_color||a.materials[i].base_texture!=b.materials[i].base_texture)return fail("Height changed material.");
 for(std::size_t i=0;i<a.primitives.size();++i){
  const auto& p=a.primitives[i];const auto& q=b.primitives[i];
  const auto name=a.node_names[p.node];
  if(p.node!=q.node||p.mesh!=q.mesh||p.skin!=q.skin||p.material!=q.material||p.indices!=q.indices||p.morph_targets.size()!=q.morph_targets.size())return fail("Height topology changed: "+name);
  const auto& va=a.vertex_streams.at(p.vertex_stream);const auto& vb=b.vertex_streams.at(q.vertex_stream);
  if(va.size()!=vb.size())return fail("Height vertex count changed: "+name);
  for(std::size_t j=0;j<va.size();++j){
   const auto& x=va[j];const auto& y=vb[j];const auto expected=OriginalHeightPoint(x.position,amount);
   if(!Near(expected,y.position)||x.joints!=y.joints||x.weights!=y.weights||x.uv0!=y.uv0||x.shadow_bias!=y.shadow_bias||x.outline_vertex_alpha!=y.outline_vertex_alpha||!x.normal||!y.normal)return fail("Height vertex changed outside authored transform: "+name);
   const auto delta=Sub(expected,y.position);result.max_vertex_error=std::max(result.max_vertex_error,std::sqrt(Dot(delta,delta)));
   const auto na=Dot(*x.normal,*x.normal),nb=Dot(*y.normal,*y.normal);
   if(na<.9F||na>1.1F||nb<.9F||nb>1.1F||Dot(*x.normal,*y.normal)<.90F*std::sqrt(na*nb))return fail("Height altered normal outside bound: "+name);
   auto expected_normal=*x.normal;
   if(x.position[1]>.10F&&x.position[1]<.91F){
    expected_normal[1]/=1.F+amount/.81F;const auto len=std::sqrt(Dot(expected_normal,expected_normal));
    if(len<.9F||len>1.2F)return fail("Invalid authored height normal transport: "+name);
    for(auto& c:expected_normal)c/=len;
   }
   if(!Near(expected_normal,*y.normal,1e-5F))return fail("Height changed the original authored normal field: "+name);
  }
  result.vertices+=va.size();
  for(std::size_t j=0;j<p.indices.size();j+=3){
   const unsigned u=p.indices[j],v=p.indices[j+1],w=p.indices[j+2];
   const auto n=Cross(Sub(va[v].position,va[u].position),Sub(va[w].position,va[u].position));
   const auto m=Cross(Sub(vb[v].position,vb[u].position),Sub(vb[w].position,vb[u].position));
   const auto aa=Dot(n,n);if(aa<=1e-18F)continue;
   const auto ratio=Dot(n,m)/aa;result.min_triangle_ratio=std::min(result.min_triangle_ratio,ratio);
   if(ratio<.65F||Dot(m,m)>1.6F*aa)return fail("Height triangle orientation/area changed: "+name);
  }
  for(std::size_t j=0;j<p.morph_targets.size();++j){
   const auto& x=p.morph_targets[j];const auto& y=q.morph_targets[j];
   if(x.name!=y.name||x.default_weight!=y.default_weight||!x.position||!y.position||x.normal||y.normal||x.tangent||y.tangent)return fail("Height authored morph catalog changed: "+name);
   const auto& da=a.morph_delta_streams.at(*x.position);const auto& db=b.morph_delta_streams.at(*y.position);
   if(da.size()!=va.size()||db.size()!=vb.size())return fail("Height authored morph stream differs.");
   for(std::size_t k=0;k<da.size();++k)
    if(!Near(OriginalHeightPoint(Add(va[k].position,da[k]),amount),Add(vb[k].position,db[k]),4e-6F))return fail("Height authored identity endpoint changed outside transform: "+name);
   ++result.targets;
  }
 }
 error.clear();return true;
}

bool CompatibleHeightSkeleton(const SkinnedCharacter& a,const SkinnedCharacter& b){
 if(a.skins.size()!=b.skins.size()||a.faces_negative_z!=b.faces_negative_z)return false;
 for(std::size_t s=0;s<a.skins.size();++s){
  if(a.skins[s].size()!=b.skins[s].size())return false;
  for(std::size_t i=0;i<a.skins[s].size();++i){
   const auto& x=a.skins[s][i];const auto& y=b.skins[s][i];
   if(x.inverse_bind!=y.inverse_bind)return false;
   std::optional<std::uint32_t> l=x.node,r=y.node;
   for(std::size_t k=0;l&&r;++k){
    if(k>=a.node_names.size()||k>=b.node_names.size()||*l>=a.node_names.size()||*r>=b.node_names.size())return false;
    if(a.node_names[*l]!=b.node_names[*r]||a.bind_local[*l]!=b.bind_local[*r]||a.bind_world[*l]!=b.bind_world[*r])return false;
    l=a.node_parents[*l];r=b.node_parents[*r];
   }
   if(l||r)return false;
  }
 }
 return !a.skins.empty();
}
}
struct OriginalHeightEntry{std::string id,label;float offset_m;HairJson base,physical;};
std::vector<OriginalHeightEntry> ReadOriginalHeightCatalog(const fs::path& root,const HairJson& document)
{
 if(!document.contains("editor_original_height_families"))return {};
 const auto& link=document.at("editor_original_height_families");
 if(!link.is_object()||link.size()!=2)throw std::runtime_error("Invalid signed original height catalog link.");
 const auto data=HairJson::parse(IdentityProfileBytes(root,link));
 if(!data.is_object()||data.size()!=2||data.at("version")!=1||!data.at("variants").is_array()||data.at("variants").size()!=3)
  throw std::runtime_error("Original height catalog requires exactly three signed heights.");
 std::set<std::string> ids,base_hash,physical_hash;std::vector<OriginalHeightEntry> result;
 using Combination=std::tuple<std::string,std::string,std::string,std::string>;
 std::set<Combination> combinations;
 for(const auto& v:data.at("variants")){
  if(!v.is_object()||v.size()!=5)throw std::runtime_error("Invalid signed original height entry.");
  OriginalHeightEntry e{v.at("id").get<std::string>(),v.at("label").get<std::string>(),v.at("offset_m").get<float>(),v.at("base_catalog"),v.at("physical_template")};
  if((e.id=="standard"?e.offset_m!=0.F:e.id=="short"?e.offset_m!=-.065F:e.id=="tall"?e.offset_m!=.075F:true)||
   e.label.empty()||e.label.size()>96||!ids.insert(e.id).second||!e.base.is_object()||e.base.size()!=2||!e.physical.is_object()||e.physical.size()!=2||
   !base_hash.insert(e.base.at("sha256").get<std::string>()).second||!physical_hash.insert(e.physical.at("sha256").get<std::string>()).second)
    throw std::runtime_error("Invalid or duplicate height variant.");
  (void)IdentityProfileBytes(root,e.physical);
  const auto f=ReadOriginalBaseFamilies(root,HairJson{{"editor_original_base_families",e.base}});
  std::set<Combination> group;
  for(const auto& m:f)for(const auto& h:ReadHairCatalog(root,HairJson{{"editor_hair_modules",m.hair}}))group.emplace(m.id,m.face,m.silhouette,h.id);
  if(combinations.empty())combinations=group;
  if(combinations!=group)throw std::runtime_error("Every original height requires the same face/body/hair combinations.");
  result.push_back(std::move(e));
 }
 return result;
}
const OriginalHeightEntry* ActiveOriginalHeight(const std::vector<OriginalHeightEntry>& catalog,const HairJson& doc)
{
 const OriginalHeightEntry* active=nullptr;
 for(const auto& e:catalog)if(e.base==doc.at("editor_original_base_families")&&e.physical==doc.at("editor_character_cook_template")){
  if(active)throw std::runtime_error("Ambiguous original height binding.");active=&e;
 }
 if(!catalog.empty()&&!active)throw std::runtime_error("Original height asset and physical template must be from the same signed variant.");
 return active;
}
bool VerifyOriginalHeightPhysical(const fs::path& root,const OriginalHeightEntry& variant,const NativeProject& target,std::string& error)
{
 const auto before=IdentityProfileBytes(root,variant.physical);
 const auto path=fs::canonical(root/fs::u8path(variant.physical.at("path").get<std::string>())).u8string();
 auto p=LoadNativeProject(reinterpret_cast<const char*>(path.c_str()),error);
 if(!p||!p->character||!target.character||!p->character_binds_player||!p->character_locomotion||
    p->scene_runtime_sha256!=target.scene_runtime_sha256||!HeightGuard::CompatibleHeightSkeleton(*p->character,*target.character)||
    std::ranges::none_of(p->character->garment_contacts,[](const auto& g){return g.jolt_cloth;})){
    error="Signed height physical template is not compatible with the exact original rig/scene/Jolt garment.";return false;
 }
 if(IdentityProfileBytes(root,variant.physical)!=before){error="Height physical template changed during preflight.";return false;}
 return true;
}


struct OriginalMotionEntry{std::string height;HairJson baseline,expressive;};
std::vector<OriginalMotionEntry> ReadOriginalMotionCatalog(const fs::path& root,const HairJson& doc,
        const std::vector<OriginalHeightEntry>& heights)
{
 if(!doc.contains("editor_original_motion_catalog")){
   if(doc.contains("editor_original_motion"))throw std::runtime_error("Original action has no signed catalog.");
   return {};
 }
 const auto data=HairJson::parse(IdentityProfileBytes(root,doc.at("editor_original_motion_catalog")));
 if(heights.size()!=3||!data.is_object()||data.size()!=2||data.at("version")!=1||
    !data.at("variants").is_array()||data.at("variants").size()!=heights.size())throw std::runtime_error("Original action requires a signed variant for every height.");
 const auto selection=doc.value("editor_original_motion",std::string("standard"));
 if(selection!="standard"&&selection!="expressive")throw std::runtime_error("Unknown original action.");
 std::set<std::string> ids;std::vector<OriginalMotionEntry> result;
 for(const auto& v:data.at("variants")){
   if(!v.is_object()||v.size()!=3)throw std::runtime_error("Invalid original action entry.");
   OriginalMotionEntry e{v.at("height").get<std::string>(),v.at("baseline_template"),v.at("expressive_template")};
   const auto h=std::ranges::find(heights,e.height,&OriginalHeightEntry::id);
   if(h==heights.end()||!ids.insert(e.height).second||e.baseline!=h->physical||
      !e.expressive.is_object()||e.expressive.size()!=2||e.expressive==e.baseline)
      throw std::runtime_error("Original action template not bound to its exact signed height.");
   const auto a=HairJson::parse(IdentityProfileBytes(root,e.baseline));
   auto b=HairJson::parse(IdentityProfileBytes(root,e.expressive));
   const auto base_path=fs::canonical(root/fs::u8path(e.baseline.at("path").get<std::string>()));
   const auto exp_path=fs::canonical(root/fs::u8path(e.expressive.at("path").get<std::string>()));
   if(base_path.parent_path()!=exp_path.parent_path())throw std::runtime_error("Original action template directory changed.");
   auto& bmove=b.at("character").at("locomotion").at("move");
   const auto amove=a.at("character").at("locomotion").at("move"),next=bmove;
   bmove=amove;
   if(a!=b)throw std::runtime_error("Original action changes protected physical template fields.");
   const auto read_clip=[&](const HairJson& ref){
    if(!ref.is_object()||ref.size()!=2)throw std::runtime_error("Invalid original action clip link.");
    const auto relative=fs::u8path(ref.at("path").get<std::string>());
    if(relative.empty()||relative.has_root_path()||relative.has_parent_path())throw std::runtime_error("Original action clip must be in the physical template directory.");
    const auto file=fs::canonical(base_path.parent_path()/relative);
    // An authored rotation clip is larger than an identity profile. Keep the
    // existing 64 KiB identity guard intact; separately bound signed clips.
    if(file.parent_path()!=base_path.parent_path()||!fs::is_regular_file(file)||fs::file_size(file)>4U*1024U*1024U)
       throw std::runtime_error("Original action clip is not bounded and local.");
    std::ifstream in(file,std::ios::binary);
    std::string bytes(static_cast<std::size_t>(fs::file_size(file)), '\0');
    if(!in.read(bytes.data(),static_cast<std::streamsize>(bytes.size()))||in.peek()!=std::char_traits<char>::eof()||
       picosha2::hash256_hex_string(bytes.begin(),bytes.end())!=ref.at("sha256").get<std::string>())
       throw std::runtime_error("Original action clip changed on disk.");
    return nlohmann::json::parse(bytes);
   };
   std::string guard_error;
   if(!FateOriginalMotionGuard::Validate(read_clip(amove),read_clip(next),guard_error))
      throw std::runtime_error("Original action phase guard: "+guard_error);
   result.push_back(std::move(e));
 }
 return result;
}
HairJson ActiveOriginalCookLink(const fs::path& root,const HairJson& doc,
   const std::vector<OriginalHeightEntry>& heights,const OriginalHeightEntry* active)
{
 const auto actions=ReadOriginalMotionCatalog(root,doc,heights);
 const auto base=doc.at("editor_character_cook_template");
 if(actions.empty()||doc.value("editor_original_motion",std::string("standard"))=="standard")return base;
 if(!active)throw std::runtime_error("Original action requires an active signed height.");
 const auto action=std::ranges::find(actions,active->id,&OriginalMotionEntry::height);
 if(action==actions.end()||action->baseline!=base)throw std::runtime_error("Active exact action-height pair missing.");
 return action->expressive;
}
bool HairModuleMaterial(const CharacterMaterial& m){
    return m.semantic=="Hair"||m.region=="Fate.HairModule.Accessory";
}
bool SameVertex(const SkinVertex& a,const SkinVertex& b){
    return a.position==b.position&&a.joints==b.joints&&a.weights==b.weights&&a.normal==b.normal&&a.uv0==b.uv0&&
        a.outline_vertex_alpha==b.outline_vertex_alpha&&a.shadow_bias==b.shadow_bias;
}
bool BoundedOriginalFaceVariant(const SkinnedCharacter& a,const SkinnedCharacter& b,const SkinnedPrimitive& p,const SkinnedPrimitive& q,float stature=0.F)
{
    const auto& x=a.vertex_streams.at(p.vertex_stream);const auto& y=b.vertex_streams.at(q.vertex_stream);
    if(x.size()!=y.size()||p.indices!=q.indices||x.empty())return false;
    const auto& skin=a.skins.at(p.skin);
    const auto delta=[](const auto& v,const auto& w){return std::array<float,3>{v[0]-w[0],v[1]-w[1],v[2]-w[2]};};
    const auto dot=[](const auto& v,const auto& w){return v[0]*w[0]+v[1]*w[1]+v[2]*w[2];};
    const auto cross=[](const auto& v,const auto& w){return std::array<float,3>{v[1]*w[2]-v[2]*w[1],v[2]*w[0]-v[0]*w[2],v[0]*w[1]-v[1]*w[0]};};
    for(std::size_t i=0;i<x.size();++i)
    {
        const auto& v=x[i];const auto& w=y[i];
        if(v.joints!=w.joints||v.weights!=w.weights||v.uv0!=w.uv0||v.shadow_bias!=w.shadow_bias||
            v.outline_vertex_alpha!=w.outline_vertex_alpha||bool(v.normal)!=bool(w.normal))return false;
        for(unsigned k=0;k<4;++k)if(v.weights[k]>0.F&&(v.joints[k]>=skin.size()||a.node_names.at(skin[v.joints[k]].node)!="Fate_Head"))return false;
        if(v.position!=w.position)
        {
            if(v.position[1]-stature<1.40F||v.position[1]-stature>1.55F||w.position[1]-stature<1.40F||w.position[1]-stature>1.55F)return false;
            const auto d=delta(v.position,w.position);
            if(!std::isfinite(dot(d,d))||dot(d,d)>.025F*.025F)return false;
        }
        if(v.normal&&(!std::ranges::all_of(*w.normal,[](float f){return std::isfinite(f);})||dot(*w.normal,*w.normal)<.25F))return false;
    }
    if(p.indices.size()%3)return false;
    for(std::size_t i=0;i<p.indices.size();i+=3)
    {
        const auto u=p.indices[i],v=p.indices[i+1],w=p.indices[i+2];
        if(u>=x.size()||v>=x.size()||w>=x.size())return false;
        if(x[u].position==y[u].position&&x[v].position==y[v].position&&x[w].position==y[w].position)continue;
        const auto n=cross(delta(x[v].position,x[u].position),delta(x[w].position,x[u].position));
        const auto m=cross(delta(y[v].position,y[u].position),delta(y[w].position,y[u].position));
        const auto a2=dot(n,n),b2=dot(m,m);
        if(!(a2>0.F&&b2>=.42F*a2&&b2<=2.25F*a2&&dot(n,m)>.8F*std::sqrt(a2*b2)))return false;
    }
    return true;
}
// Original narrow upper-body family uses the same authored spatial field
// as the Blender source: no arbitrary mesh replacement, no bind changes,
// and exact preservation of all non-silhouette meshes.
using BodyV=std::array<float,3>;
BodyV OriginalNarrowBody(BodyV v,float stature=0.F)
{
    const double x=v[0],y=-double(v[2]),z=v[1]-stature;
    const auto smooth=[](double a,double b,double t){const auto q=std::clamp((t-a)/(b-a),0.,1.);return q*q*(3.-2.*q);};
    const auto ax=std::abs(x);
    const auto shoulder=smooth(1.13,1.22,z)*(1-smooth(1.34,1.414,z))*smooth(.045,.145,ax)*(1-smooth(.24,.31,ax));
    const auto torso=(1-smooth(.12,.23,ax))*smooth(1.09,1.17,z)*(1-smooth(1.29,1.35,z));
    const auto front=1-smooth(-.065,-.025,y);
    const auto q1=(ax-.075)/.066,q2=(z-1.225)/.075;
    const auto dy=-.0075*torso*front*std::exp(-q1*q1-q2*q2);
    return {float(x-.115*x*shoulder),float(z+stature-.009*shoulder*smooth(.10,.18,ax)),float(-y-dy)};
}
bool OriginalNarrowMesh(std::string_view n)
{
    constexpr std::array<std::string_view,9> names{"Fate_BaseBody_v01","Fate_Original_Tailored_Vest",
        "Fate_Original_Bow_-1","Fate_Original_Bow_1","Fate_Original_Bow_Knot",
        "Fate_Original_Bow_Tail_-1","Fate_Original_Bow_Tail_1","Fate_Original_Collar_-1","Fate_Original_Collar_1"};
    return std::ranges::find(names,n)!=names.end();
}
bool NearOriginalBody(BodyV a,BodyV b)
{
    for(unsigned c=0;c<3;++c)if(!std::isfinite(a[c])||!std::isfinite(b[c])||std::abs(a[c]-b[c])>2e-6F)return false;
    return true;
}
bool BoundedOriginalBodyVariant(const SkinnedCharacter& regular,const SkinnedCharacter& narrow,
    const SkinnedPrimitive& p,const SkinnedPrimitive& q,float stature=0.F)
{
    const auto& a=regular.vertex_streams.at(p.vertex_stream);const auto& b=narrow.vertex_streams.at(q.vertex_stream);
    if(a.size()!=b.size()||p.indices!=q.indices||p.indices.empty()||p.indices.size()%3)return false;
    const auto sub=[](BodyV v,BodyV w){return BodyV{v[0]-w[0],v[1]-w[1],v[2]-w[2]};};
    const auto add=[](BodyV v,BodyV w){return BodyV{v[0]+w[0],v[1]+w[1],v[2]+w[2]};};
    const auto cross=[](BodyV v,BodyV w){return BodyV{v[1]*w[2]-v[2]*w[1],v[2]*w[0]-v[0]*w[2],v[0]*w[1]-v[1]*w[0]};};
    const auto dot=[](BodyV v,BodyV w){return v[0]*w[0]+v[1]*w[1]+v[2]*w[2];};
    for(std::size_t i=0;i<a.size();++i){
        const auto& v=a[i];const auto& w=b[i];
        if(v.joints!=w.joints||v.weights!=w.weights||v.uv0!=w.uv0||v.shadow_bias!=w.shadow_bias||
            v.outline_vertex_alpha!=w.outline_vertex_alpha||!v.normal||!w.normal||
            !NearOriginalBody(OriginalNarrowBody(v.position,stature),w.position))return false;
        const auto d=sub(v.position,w.position);
        if(dot(d,d)>.035F*.035F)return false;
        const float nn=dot(*w.normal,*w.normal),old=dot(*v.normal,*v.normal);
        if(!std::isfinite(nn)||!std::isfinite(old)||nn<.90F||nn>1.10F||old<.90F||old>1.10F||
            dot(*v.normal,*w.normal)<.90F*std::sqrt(nn*old))return false;
    }
    for(std::size_t i=0;i<p.indices.size();i+=3){
        const auto u=p.indices[i],v=p.indices[i+1],w=p.indices[i+2];
        if(u>=a.size()||v>=a.size()||w>=a.size())return false;
        if(a[u].position==b[u].position&&a[v].position==b[v].position&&a[w].position==b[w].position)continue;
        const auto n=cross(sub(a[v].position,a[u].position),sub(a[w].position,a[u].position));
        const auto m=cross(sub(b[v].position,b[u].position),sub(b[w].position,b[u].position));const auto aa=dot(n,n),bb=dot(m,m);
        if(!(aa>1e-18F&&dot(n,m)>=.30F*aa&&bb<=9.F*aa))return false;
    }
    if(p.morph_targets.size()!=q.morph_targets.size())return false;
    for(std::size_t k=0;k<p.morph_targets.size();++k){
        const auto& x=p.morph_targets[k];const auto& y=q.morph_targets[k];
        if(x.name!=y.name||x.default_weight!=0.F||y.default_weight!=0.F||
            !x.position||!y.position||x.normal||y.normal||x.tangent||y.tangent)return false;
        const auto& da=regular.morph_delta_streams.at(*x.position);const auto& db=narrow.morph_delta_streams.at(*y.position);
        if(da.size()!=a.size()||db.size()!=b.size())return false;
        for(std::size_t i=0;i<a.size();++i)
            if(!NearOriginalBody(OriginalNarrowBody(add(a[i].position,da[i]),stature),add(b[i].position,db[i])))return false;
    }
    return true;
}
bool SameHairFamily(const SkinnedCharacter& a,const SkinnedCharacter& b,
    const HairJson& am,const HairJson& bm,std::string& error,bool face_family=false,int body_direction=0,bool face_change=false,float stature=0.F)
{
    auto fail=[&](const char* s){error=s;return false;};
    if(a.faces_negative_z!=b.faces_negative_z||a.skins.size()!=b.skins.size()||
        a.skins.empty()||a.garment_contacts.size()!=0||b.garment_contacts.size()!=0||
        a.authored_vrm0_springs||b.authored_vrm0_springs||!a.expressions.empty()||!b.expressions.empty()||
        a.face_width_identity||b.face_width_identity||a.appearance_identity||b.appearance_identity)
        return fail("Hair module v1 requires same original static-fit rig (no physical cloth/spring/expression remap).");
    const auto rigid_hair=[](const SkinnedCharacter& c){
        std::optional<std::uint32_t> head;
        for(const auto& m:c.materials)if(m.face_field){
            if(head&&*head!=m.face_field->head)return false;head=m.face_field->head;}
        if(!head||*head>=c.node_names.size()||c.node_names[*head]!="Fate_Head")return false;
        std::size_t hair_vertices=0,hair_count=0;
        for(const auto& p:c.primitives){
            if(!p.material||*p.material>=c.materials.size())return false;
            const auto& m=c.materials[*p.material];if(!HairModuleMaterial(m))continue;
            if(p.skin>=c.skins.size()||p.node>=c.bind_world.size()||p.vertex_stream>=c.vertex_streams.size()||
               !p.camera_morphs.empty()||!p.morph_targets.empty()||m.face_field||p.indices.empty()||p.indices.size()%3)
                return false;
            const auto& vertices=c.vertex_streams[p.vertex_stream];const auto& skin=c.skins[p.skin];
            if(++hair_count>128||vertices.size()>100000-hair_vertices)return false;
            hair_vertices+=vertices.size();
            for(auto i:p.indices)if(i>=vertices.size())return false;
            for(const auto& v:vertices){
                float sum=0;
                if(!std::ranges::all_of(v.position,[](float x){return std::isfinite(x);}))return false;
                for(unsigned k=0;k<4;++k){
                    const auto w=v.weights[k];if(!std::isfinite(w)||w<0||
                      (w>0&&(v.joints[k]>=skin.size()||skin[v.joints[k]].node!=*head)))return false;
                    sum+=w;
                }
                if(std::abs(sum-1.F)>.002F)return false;
            }
        }
        return hair_count>0&&hair_vertices>0;
    };
    if(!rigid_hair(a)||!rigid_hair(b))
        return fail("Hair module v1 requires a bounded rigid original-head mount.");
    // The rig is compared by names and exact inverse binds, not unstable mesh
    // node indices. Source and candidate must share the same palette order.
    for(std::size_t s=0;s<a.skins.size();++s){
        if(a.skins[s].size()!=b.skins[s].size())return fail("Hair module changes the skeleton palette.");
        for(std::size_t j=0;j<a.skins[s].size();++j){
            const auto& x=a.skins[s][j];const auto& y=b.skins[s][j];
            if(x.node>=a.node_names.size()||y.node>=b.node_names.size()||a.node_names[x.node]!=b.node_names[y.node]||
                x.inverse_bind!=y.inverse_bind||a.bind_local[x.node]!=b.bind_local[y.node]||a.bind_world[x.node]!=b.bind_world[y.node])
                return fail("Hair module changes a skeleton bind transform.");
            const auto xp=a.node_parents[x.node],yp=b.node_parents[y.node];
            if(bool(xp)!=bool(yp)||(xp&&a.node_names[*xp]!=b.node_names[*yp]))return fail("Hair module changes rig hierarchy.");
        }
    }
    using Key=std::pair<std::string,std::string>;
    const auto nonhair=[&](const SkinnedCharacter& c){
        std::map<Key,const SkinnedPrimitive*> m;
        for(const auto& p:c.primitives){
            if(!p.material||*p.material>=c.materials.size()||p.node>=c.node_names.size())throw std::runtime_error("Hair family requires explicit primitive material and node.");
            const auto& mat=c.materials[*p.material];if(!face_family&&HairModuleMaterial(mat))continue;
            if(!m.emplace(Key{c.node_names[p.node],mat.name},&p).second)throw std::runtime_error("Ambiguous non-hair primitive in module.");
        }return m;
    };
    const auto left=nonhair(a),right=nonhair(b);
    if(left.empty()||left.size()!=right.size())return fail("Hair module changes non-hair primitive count.");
    const auto same_image=[](const SkinnedCharacter& x,std::uint32_t xi,const SkinnedCharacter& y,std::uint32_t yi){
        return xi<x.images.size()&&yi<y.images.size()&&x.images[xi].media_type==y.images[yi].media_type&&x.images[xi].encoded==y.images[yi].encoded;};
    for(const auto& [key,p]:left){
        const auto it=right.find(key);if(it==right.end())return fail("Hair module changes non-hair primitive identity.");
        const auto& q=*it->second;
        const auto& ma=a.materials[*p->material];const auto& mb=b.materials[*q.material];
        if(p->indices!=q.indices||p->skin!=q.skin||p->has_shadow_bias!=q.has_shadow_bias||
            !p->camera_morphs.empty()||!q.camera_morphs.empty()||a.bind_world[p->node]!=b.bind_world[q.node]||
            am.at("materials").at(ma.name)!=bm.at("materials").at(mb.name)||ma.base_color!=mb.base_color||
            ma.alpha!=mb.alpha||ma.alpha_cutoff!=mb.alpha_cutoff||ma.base_texcoord!=mb.base_texcoord||ma.texture_palette!=mb.texture_palette||
            bool(ma.base_texture)!=bool(mb.base_texture)||bool(ma.face_field)!=bool(mb.face_field))
            return fail("Hair module changes non-hair topology or material.");
        if(ma.base_texture){
            const auto& x=a.textures.at(*ma.base_texture);const auto& y=b.textures.at(*mb.base_texture);
            if(x.wrap_s!=y.wrap_s||x.wrap_t!=y.wrap_t||x.min_filter!=y.min_filter||x.mag_filter!=y.mag_filter||
               !same_image(a,x.image,b,y.image))return fail("Hair module changes non-hair texture.");
        }
        if(ma.face_field){
            if(a.node_names.at(ma.face_field->head)!=b.node_names.at(mb.face_field->head)||
              !same_image(a,ma.face_field->image,b,mb.face_field->image))return fail("Hair module changes signed face field.");
        }
        const auto& x=a.vertex_streams.at(p->vertex_stream);const auto& y=b.vertex_streams.at(q.vertex_stream);
        const bool face_scope=face_change&&(key.first=="Fate_Head_Base_v01"||key.first=="Fate_MouthLine"||key.first=="Fate_NoseInterior");
        const bool body_scope=body_direction!=0&&OriginalNarrowMesh(key.first);
        if(body_scope){
            const bool ok=body_direction>0?BoundedOriginalBodyVariant(a,b,*p,q,stature):BoundedOriginalBodyVariant(b,a,q,*p,stature);
            if(!ok)return fail("Signed original upper-body silhouette failed exact authored mapping.");
            continue; // target mapping and attributes were validated together above
        }
        if(x.size()!=y.size()||p->morph_targets.size()!=q.morph_targets.size()||
            (face_scope?!BoundedOriginalFaceVariant(a,b,*p,q,stature):!std::equal(x.begin(),x.end(),y.begin(),SameVertex)))
            return fail("Original catalog member changes protected vertex data.");
        for(std::size_t i=0;i<p->morph_targets.size();++i){
            const auto& x=p->morph_targets[i];const auto& y=q.morph_targets[i];
            const auto same_delta=[&](auto i,auto j){
                if(bool(i)!=bool(j))return false;
                if(!i)return true;
                const auto& da=a.morph_delta_streams.at(*i);const auto& db=b.morph_delta_streams.at(*j);
                if(da==db)return true;
                if(!face_scope||key.first!="Fate_Head_Base_v01"||da.size()!=db.size())return false;
                const auto& stream=a.vertex_streams.at(p->vertex_stream);
                if(da.size()!=stream.size())return false;
                const bool eye=x.name.starts_with("FATE_ID_OriginalEye");
                const float limit=eye?.002F:.015F;
                for(std::size_t k=0;k<da.size();++k){float d2=0.F;
                    for(unsigned c=0;c<3;++c){const auto d=da[k][c]-db[k][c];d2+=d*d;}
                    if(!std::isfinite(d2)||d2>limit*limit)return false;
                    // A nonlinear lower-face sculpt can alter the sharp-eye
                    // falloff just below the eye; keep actual aperture and
                    // dependent lenses/ink immutable (separate strict meshes).
                    if(d2>0.F&&(stream[k].position[1]-stature<1.40F||stream[k].position[1]-stature>(eye?1.535F:1.55F)))return false;
                }
                return true;
            };
            if(x.name!=y.name||x.default_weight!=y.default_weight||!same_delta(x.position,y.position)||
                !same_delta(x.normal,y.normal)||!same_delta(x.tangent,y.tangent))
                return fail("Hair module changes non-hair authored identity shape.");
        }
    }
    return true;
}
HairJson HairIdentityShapes(const SkinnedCharacter& target,
    const std::vector<NativeEditSession::CharacterIdentityControl>& controls)
{
        // Target mesh ordinals may change with distinct authored lock counts.
        // Resolve unique control names on the verified same non-hair geometry.
        std::map<std::string,std::uint32_t> catalog;
        for(const auto& p:target.primitives)for(const auto& t:p.morph_targets)
            if(t.name.starts_with("FATE_ID_")&&t.position&&t.default_weight==0.F){
                const auto [it,ok]=catalog.emplace(t.name,p.mesh);
                if(!ok&&it->second!=p.mesh)throw std::runtime_error("Ambiguous identity on alternate hair module.");}
        if(catalog.size()!=controls.size())throw std::runtime_error("Hair module changes identity control catalog.");
        auto shapes=HairJson::array();
        for(const auto& c:controls){
            const auto it=catalog.find(c.target);if(it==catalog.end())throw std::runtime_error("Hair module removes an identity control.");
            if(c.weight!=0.F)shapes.push_back({{"mesh",it->second},{"target",c.target},{"weight",c.weight}});
        }
    return shapes;
}
}
std::optional<std::vector<NativeEditSession::CharacterHairModuleOption>>
NativeEditSession::CharacterHairModules(std::string& error) const
{
    try{
        if(!source_||!project_.character)return std::vector<CharacterHairModuleOption>{};
        const auto doc=HairJson::parse(source_->project_bytes);const auto root=fs::canonical(source_->project_path.parent_path());
        const auto entries=ReadHairCatalog(root,doc);std::vector<CharacterHairModuleOption> result;
        const auto& actor=doc.at("character");
        for(const auto& e:entries)result.push_back({e.id,e.label,e.asset_sha==project_.character_runtime_sha256&&
            actor.at("asset_manifest")==e.asset_manifest&&actor.at("material_profile")==e.material});
        if(!result.empty()&&std::ranges::count_if(result,[](const auto& e){return e.active;})!=1)
            throw std::runtime_error("Current actor is not one exact signed hair catalog member.");
        error.clear();return result;
    }catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}
std::optional<std::vector<NativeEditSession::HairCatalogReviewedMember>>
NativeEditSession::CaptureReviewedHairCatalogMembers(NativeProjectFileAccess& gate,std::string& error)const
{
    try {
        if(!source_||!project_.character)throw std::runtime_error("Open a saved original hair catalog Project.");
        const auto saved=HairJson::parse(source_->project_bytes);
        const auto root=fs::canonical(source_->project_path.parent_path());
        const auto entries=ReadHairCatalog(root,saved,&gate);
        const auto& actor=saved.at("character");
        const auto is_active=[&](const HairCatalogEntry& e){
            return e.asset_sha==project_.character_runtime_sha256&&actor.at("asset_manifest")==e.asset_manifest&&actor.at("material_profile")==e.material;
        };
        if(entries.empty()||std::ranges::count_if(entries,is_active)!=1)
            throw std::runtime_error("Current actor is not one exact signed hair catalog member.");
        const auto controls=CharacterIdentityControls(error);if(!controls)return std::nullopt;
        auto proposed=saved;proposed.at("character").erase("identity_profile");
        const auto path=source_->project_path.u8string();
        NativeProjectSource neutral_source;
        auto neutral=ValidateNativeProjectDescriptor(reinterpret_cast<const char*>(path.c_str()),proposed.dump(2)+'\n',error,neutral_source,&gate);
        if(!neutral||!neutral->character)return std::nullopt;
        if(neutral->character_runtime_sha256!=project_.character_runtime_sha256||
           neutral_source.recipe_bytes!=source_->recipe_bytes||neutral->scene_runtime_sha256!=project_.scene_runtime_sha256)
            throw std::runtime_error("Hair catalog neutral source changed.");
        const auto am=HairJson::parse(IdentityProfileBytes(root,actor.at("material_profile"),&gate));
        std::vector<HairCatalogReviewedMember> result;
        for(const auto& e:entries){
            // The runtime loader validates the actual inactive GLB and all
            // loaded material/scene dependencies, not just declared digests.
            proposed.at("character")["asset_manifest"]=e.asset_manifest;
            proposed.at("character")["material_profile"]=e.material;
            NativeProjectSource target_source;
            auto target=ValidateNativeProjectDescriptor(reinterpret_cast<const char*>(path.c_str()),proposed.dump(2)+'\n',error,target_source,&gate);
            if(!target||!target->character)return std::nullopt;
            if(target_source.recipe_bytes!=source_->recipe_bytes||target->character_runtime_sha256!=e.asset_sha||
               target->character_material_sha256!=e.material.at("sha256").get<std::string>()||
               target->scene_runtime_sha256!=neutral->scene_runtime_sha256)
                throw std::runtime_error("Hair catalog member identity or scene changed.");
            const auto bm=HairJson::parse(IdentityProfileBytes(root,e.material,&gate));
            if(!SameHairFamily(*neutral->character,*target->character,am,bm,error))return std::nullopt;
            (void)HairIdentityShapes(*target->character,*controls);
            result.push_back({e.id,e.asset_sha,e.material.at("sha256").get<std::string>(),is_active(e)});
        }
        error.clear();return result;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::optional<std::vector<NativeEditSession::CharacterOriginalBaseFamilyOption>>
NativeEditSession::CharacterOriginalBaseFamilies(std::string& error) const
{
    try{
        if(!source_)return std::vector<CharacterOriginalBaseFamilyOption>{};
        const auto doc=HairJson::parse(source_->project_bytes);const auto root=fs::canonical(source_->project_path.parent_path());
        const auto entries=ReadOriginalBaseFamilies(root,doc);
        std::vector<CharacterOriginalBaseFamilyOption> result;
        for(const auto& entry:entries)
            result.push_back({entry.id,entry.label,doc.contains("editor_hair_modules")&&doc.at("editor_hair_modules")==entry.hair,entry.face,entry.silhouette});
        if(!result.empty()&&std::ranges::count_if(result,[](const auto& e){return e.active;})!=1)
            throw std::runtime_error("Current character is not bound to one original base family.");
        error.clear();return result;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::optional<NativeEditSession> NativeEditSession::ConfigureOriginalBaseFamily(
    std::string_view family,std::string& error,const DescriptorPreflight& prepare) const
{
    auto options=CharacterHairModules(error);if(!options)return std::nullopt;
    const auto active=std::ranges::find_if(*options,[](const auto& o){return o.active;});
    if(active==options->end()){error="Base-family switching requires a selected original hair style.";return std::nullopt;}
    return ConfigureOriginalCatalogMember(active->id,family,error,prepare);
}
std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterHairModule(
    std::string_view id,std::string& error,const DescriptorPreflight& prepare) const
{
    return ConfigureOriginalCatalogMember(id,std::nullopt,error,prepare);
}
std::optional<std::vector<NativeEditSession::CharacterOriginalHeightOption>> NativeEditSession::CharacterOriginalHeights(std::string& error) const
{
 try{
  if(!source_)return std::vector<CharacterOriginalHeightOption>{};
  const auto doc=HairJson::parse(source_->project_bytes);const auto root=fs::canonical(source_->project_path.parent_path());
  const auto entries=ReadOriginalHeightCatalog(root,doc);const auto active=ActiveOriginalHeight(entries,doc);
  std::vector<CharacterOriginalHeightOption> result;
  for(const auto& e:entries)result.push_back({e.id,e.label,active&&active->id==e.id,e.offset_m});
  error.clear();return result;
 }catch(const std::exception& e){error=e.what();return std::nullopt;}
}

std::optional<std::vector<NativeEditSession::CharacterOriginalMotionOption>> NativeEditSession::CharacterOriginalMotions(std::string& error) const
{
 try{
  if(!source_)return std::vector<CharacterOriginalMotionOption>{};
  const auto doc=HairJson::parse(source_->project_bytes);const auto root=fs::canonical(source_->project_path.parent_path());
  const auto heights=ReadOriginalHeightCatalog(root,doc);
  const auto actions=ReadOriginalMotionCatalog(root,doc,heights);
  if(actions.empty())return std::vector<CharacterOriginalMotionOption>{};
  const auto active=ActiveOriginalHeight(heights,doc);
  if(!active)throw std::runtime_error("Action requires an active original height.");
  const auto selected=doc.value("editor_original_motion",std::string("standard"));
  error.clear();return std::vector<CharacterOriginalMotionOption>{{"standard","Standard jog",selected=="standard"},{"expressive","Expressive jog",selected=="expressive"}};
 }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::optional<NativeEditSession> NativeEditSession::ConfigureOriginalMotion(std::string_view id,std::string& error,const DescriptorPreflight& prepare) const
{
 try{
  if(!source_||!project_.character||IsDirty()||project_.active_fidelity!=saved_fidelity_)
    throw std::runtime_error("Save current original character before selecting an action.");
  const auto options=CharacterOriginalMotions(error);if(!options)return std::nullopt;
  if(std::ranges::none_of(*options,[&](const auto& o){return o.id==id&&!o.active;}))throw std::runtime_error("Choose another signed original action.");
  auto doc=HairJson::parse(source_->project_bytes);const auto root=fs::canonical(source_->project_path.parent_path());
  doc["editor_original_motion"]=std::string(id);
  const auto heights=ReadOriginalHeightCatalog(root,doc);const auto active=ActiveOriginalHeight(heights,doc);
  if(!active)throw std::runtime_error("Action requires an active original height.");
  auto physical=*active;physical.physical=ActiveOriginalCookLink(root,doc,heights,active);
  if(!VerifyOriginalHeightPhysical(root,physical,project_,error))return std::nullopt;
  return PublishVerifiedDescriptor(doc.dump(2)+'\n',error,[&](const NativeProject& c,std::string& e){
    if(!c.character||c.character_runtime_sha256!=project_.character_runtime_sha256||
        c.character_identity_sha256!=project_.character_identity_sha256||c.character_material_sha256!=project_.character_material_sha256||
        c.scene_runtime_sha256!=project_.scene_runtime_sha256){e="Original actor/scene changed during action selection.";return false;}
    const auto again=ReadOriginalHeightCatalog(root,doc);const auto bound=ActiveOriginalHeight(again,doc);
    if(!bound||bound->id!=active->id||ActiveOriginalCookLink(root,doc,again,bound)!=physical.physical||
       !VerifyOriginalHeightPhysical(root,physical,c,e))return false;
    return !prepare||prepare(c,e);
  });
 }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
std::optional<NativeEditSession> NativeEditSession::ConfigureOriginalHeight(std::string_view height,std::string& error,const DescriptorPreflight& prepare) const
{
 auto options=CharacterHairModules(error);if(!options)return std::nullopt;
 const auto active=std::ranges::find_if(*options,[](const auto& o){return o.active;});
 if(active==options->end()){error="Height selection requires an original hair choice.";return std::nullopt;}
 return ConfigureOriginalCatalogMember(active->id,std::nullopt,error,prepare,height);
}
std::optional<NativeEditSession> NativeEditSession::ConfigureOriginalCatalogMember(
    std::string_view id,std::optional<std::string_view> family,std::string& error,const DescriptorPreflight& prepare,std::optional<std::string_view> height) const
{
    try{
        if(!source_||!project_.character||IsDirty()||project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Save the current character before switching hair modules.");
        const auto options=CharacterHairModules(error);if(!options)return std::nullopt;
        if(std::ranges::none_of(*options,[&](const auto& o){return o.id==id&&((family||height)?o.active:!o.active);} ))
            throw std::runtime_error("Choose another authored signed hair module.");
        auto controls=CharacterIdentityControls(error);if(!controls)return std::nullopt;
        auto doc=HairJson::parse(source_->project_bytes);const auto root=fs::canonical(source_->project_path.parent_path());
        int body_direction=0;bool face_change=false;
        const auto heights=ReadOriginalHeightCatalog(root,doc);const auto source_height=ActiveOriginalHeight(heights,doc);
        const OriginalHeightEntry* selected_height=source_height;
        const float stature=source_height?source_height->offset_m:0.F;
        std::optional<HairCatalogEntry> standard_module;
        if(height){
            if(!source_height||family)throw std::runtime_error("Height selection requires a complete signed original height catalog.");
            auto selected=std::ranges::find(heights,*height,&OriginalHeightEntry::id);
            if(selected==heights.end()||selected->id==source_height->id)throw std::runtime_error("Choose another signed original height.");
            selected_height=&*selected;
            const auto current_families=ReadOriginalBaseFamilies(root,doc);
            const auto current=std::ranges::find_if(current_families,[&](const auto& f){return f.hair==doc.at("editor_hair_modules");});
            if(current==current_families.end())throw std::runtime_error("Current height face/body family missing.");
            const auto standard=std::ranges::find(heights,std::string("standard"),&OriginalHeightEntry::id);
            const auto standard_families=ReadOriginalBaseFamilies(root,HairJson{{"editor_original_base_families",standard->base}});
            const auto reference=std::ranges::find(standard_families,current->id,&OriginalBaseFamilyEntry::id);
            if(reference==standard_families.end())throw std::runtime_error("Standard reference family missing.");
            const auto refs=ReadHairCatalog(root,HairJson{{"editor_hair_modules",reference->hair}});
            const auto ref=std::ranges::find(refs,id,&HairCatalogEntry::id);
            if(ref==refs.end())throw std::runtime_error("Standard reference hair missing.");
            standard_module=*ref;
            doc["editor_original_base_families"]=selected->base;doc["editor_character_cook_template"]=selected->physical;
            const auto target_families=ReadOriginalBaseFamilies(root,doc);
            const auto target=std::ranges::find(target_families,current->id,&OriginalBaseFamilyEntry::id);
            if(target==target_families.end()||target->face!=current->face||target->silhouette!=current->silhouette)
                throw std::runtime_error("Height selection cannot change the original face/body silhouette.");
            doc["editor_hair_modules"]=target->hair;
        }
        if(family){
            const auto families=ReadOriginalBaseFamilies(root,doc);
            const auto target=std::ranges::find(families,*family,&OriginalBaseFamilyEntry::id);
            if(target==families.end()||doc.at("editor_hair_modules")==target->hair)
                throw std::runtime_error("Choose another signed original base family.");
            const auto current=std::ranges::find_if(families,[&](const auto& f){return f.hair==doc.at("editor_hair_modules");});
            if(current==families.end())throw std::runtime_error("Current signed original family missing.");
            if(current->silhouette!=target->silhouette)body_direction=target->silhouette=="narrow"?1:-1;
            face_change=current->face!=target->face;
            doc["editor_hair_modules"]=target->hair;
        }
        const auto entries=ReadHairCatalog(root,doc);const auto module=std::ranges::find(entries,id,&HairCatalogEntry::id);
        if(module==entries.end())throw std::runtime_error("Hair module catalog changed.");
        auto& actor=doc.at("character");const auto old_material=actor.at("material_profile");
        const auto old_profile=actor.contains("identity_profile")?std::optional<HairJson>{actor.at("identity_profile")}:std::nullopt;
        actor.erase("identity_profile");const auto path=source_->project_path.u8string();NativeProjectSource neutral_source,target_source;
        auto neutral=ValidateNativeProjectDescriptor(reinterpret_cast<const char*>(path.c_str()),doc.dump(2)+'\n',error,neutral_source);
        if(!neutral||!neutral->character)return std::nullopt;
        actor["asset_manifest"]=module->asset_manifest;actor["material_profile"]=module->material;
        auto target=ValidateNativeProjectDescriptor(reinterpret_cast<const char*>(path.c_str()),doc.dump(2)+'\n',error,target_source);
        if(!target||!target->character)return std::nullopt;
        if(neutral->character_runtime_sha256!=project_.character_runtime_sha256||neutral_source.recipe_bytes!=source_->recipe_bytes||
           target_source.recipe_bytes!=source_->recipe_bytes||target->character_runtime_sha256!=module->asset_sha||
           target->character_material_sha256!=module->material.at("sha256").get<std::string>()||neutral->scene_runtime_sha256!=target->scene_runtime_sha256)
            throw std::runtime_error("Hair module source identity or scene changed.");
        const auto am=HairJson::parse(IdentityProfileBytes(root,old_material)),bm=HairJson::parse(IdentityProfileBytes(root,module->material));
        if(height){
            auto reference_doc=doc;
            auto& ref_actor=reference_doc.at("character");ref_actor["asset_manifest"]=standard_module->asset_manifest;ref_actor["material_profile"]=standard_module->material;
            NativeProjectSource reference_source;
            auto reference=ValidateNativeProjectDescriptor(reinterpret_cast<const char*>(path.c_str()),reference_doc.dump(2)+'\n',error,reference_source);
            if(!reference||!reference->character||reference->character_runtime_sha256!=standard_module->asset_sha)return std::nullopt;
            HeightGuard::Result r;
            if(source_height->offset_m!=0.F){if(!HeightGuard::HeightVariant(*reference->character,*neutral->character,source_height->offset_m,r,error))return std::nullopt;}
            else if(neutral->character_runtime_sha256!=reference->character_runtime_sha256)throw std::runtime_error("Current standard height reference differs.");
            r={};
            if(selected_height->offset_m!=0.F){if(!HeightGuard::HeightVariant(*reference->character,*target->character,selected_height->offset_m,r,error))return std::nullopt;}
            else if(target->character_runtime_sha256!=reference->character_runtime_sha256)throw std::runtime_error("Target standard height reference differs.");
            if(!VerifyOriginalHeightPhysical(root,*selected_height,*target,error))return std::nullopt;
            auto active_physical=*selected_height;
            active_physical.physical=ActiveOriginalCookLink(root,doc,heights,selected_height);
            if(active_physical.physical!=selected_height->physical&&!VerifyOriginalHeightPhysical(root,active_physical,*target,error))return std::nullopt;
        }
        else if(!SameHairFamily(*neutral->character,*target->character,am,bm,error,family.has_value(),body_direction,face_change,stature))return std::nullopt;
        auto shapes=HairIdentityShapes(*target->character,*controls);
        std::string next_hash;fs::path destination;std::unique_ptr<DescriptorWriteSlot> revision;
        struct Rollback{fs::path p;bool remove=false;~Rollback(){if(remove){std::error_code ec;fs::remove(p,ec);}}} generated;
        if(!shapes.empty()){
            const HairJson identity{{"version",1},{"asset_sha256",module->asset_sha},{"shapes",shapes}};
            const auto bytes=identity.dump(2)+'\n';next_hash=picosha2::hash256_hex_string(bytes.begin(),bytes.end());
            destination=root/("character-identity-"+next_hash+".json");revision=std::make_unique<DescriptorWriteSlot>(destination);generated.p=destination;
            if(fs::symlink_status(destination).type()!=fs::file_type::not_found){
                if(!fs::is_regular_file(fs::symlink_status(destination))||ReadNativeSourceFile(destination)!=bytes)
                    throw std::runtime_error("Hair identity revision path has unrelated content.");
            }else{
                std::ofstream out(revision->Pending(),std::ios::binary|std::ios::trunc);out<<bytes;out.close();
                if(!out)throw std::runtime_error("Could not stage hair identity revision.");
                fs::rename(revision->Pending(),destination);generated.remove=true;
            }
            actor["identity_profile"]={{"path",destination.filename().generic_string()},{"sha256",next_hash}};
        }
        auto next=PublishVerifiedDescriptor(doc.dump(2)+'\n',error,[&](const NativeProject& candidate,std::string& e){
            if(!candidate.character||candidate.character_runtime_sha256!=module->asset_sha||
                candidate.character_material_sha256!=module->material.at("sha256").get<std::string>()||candidate.character_identity_sha256!=next_hash)
            {e="Hair module or identity changed during staging.";return false;}
            if(old_profile)(void)IdentityProfileBytes(root,*old_profile);
            if(!next_hash.empty())(void)IdentityProfileBytes(root,actor.at("identity_profile"));
            (void)ReadHairCatalog(root,doc);
            if(family||height)(void)ReadOriginalBaseFamilies(root,doc);
            if(height){
                const auto reread=ReadOriginalHeightCatalog(root,doc);const auto active=ActiveOriginalHeight(reread,doc);
                if(!active||active->id!=selected_height->id||!VerifyOriginalHeightPhysical(root,*active,candidate,e))return false;
                auto physical=*active;physical.physical=ActiveOriginalCookLink(root,doc,reread,active);
                if(physical.physical!=active->physical&&!VerifyOriginalHeightPhysical(root,physical,candidate,e))return false;
            }
            return !prepare||prepare(candidate,e);
        });
        if(next)generated.remove=false;return next;
    }catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}

std::optional<NativeEditSession> NativeEditSession::ConfigureOriginalIrisPalette(
    std::optional<CharacterIrisPalette> palette,std::string& error,const DescriptorPreflight& prepare) const
{
    try{
        if(!source_||!project_.character||IsDirty()||project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Save other Project edits before changing original iris color.");
        const auto eye=std::ranges::find(project_.character->materials,std::string("Fate_Eye_Surface"),&CharacterMaterial::name);
        if(eye==project_.character->materials.end()||eye->semantic!="Eye")
            throw std::runtime_error("Original Fate eye slot is not available.");
        auto doc=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& actor=doc.at("character");
        if(palette)
        {
            using Hue=CharacterIrisPalette::Hue;
            const char* hue=palette->hue==Hue::OriginalTeal?"teal":palette->hue==Hue::OriginalViolet?"violet":
                palette->hue==Hue::OriginalAmber?"amber":nullptr;
            if(!hue||!std::isfinite(palette->weight)||palette->weight<0.F||palette->weight>1.F)
                throw std::runtime_error("Invalid original iris palette.");
            actor["original_iris_palette"]={{"hue",hue},{"weight",palette->weight}};
        }else actor.erase("original_iris_palette");
        if(nlohmann::json(doc)==nlohmann::json::parse(source_->project_bytes))
            throw std::runtime_error("This iris palette is already saved.");
        return PublishVerifiedDescriptor(doc.dump(2)+'\n',error,[&](const NativeProject& c,std::string& e){
            if(!c.character||c.character_runtime_sha256!=project_.character_runtime_sha256||
                c.character_identity_sha256!=project_.character_identity_sha256||c.character_material_sha256!=project_.character_material_sha256)
            {e="Original source changed during iris palette revision.";return false;}
            const auto m=std::ranges::find(c.character->materials,std::string("Fate_Eye_Surface"),&CharacterMaterial::name);
            if(m==c.character->materials.end()||m->texture_palette!=palette){e="Original iris palette did not reload.";return false;}
            return !prepare||prepare(c,e);
        });
    }catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}
std::optional<NativeEditSession> NativeEditSession::ConfigureOriginalHairPalette(
    std::optional<CharacterTexturePalette> palette,std::string& error,const DescriptorPreflight& prepare) const
{
    try{
        if(!source_||!project_.character||IsDirty()||project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Save other Project edits before changing original hair pigment.");
        auto doc=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& actor=doc.at("character");
        if(palette){
            using Hue=CharacterTexturePalette::Hue;
            const char* hue=palette->hue==Hue::OriginalHairBlack?"black":palette->hue==Hue::OriginalHairHoney?"honey":
                palette->hue==Hue::OriginalHairSilver?"silver":nullptr;
            if(!hue||!std::isfinite(palette->weight)||palette->weight<0.F||palette->weight>1.F)
                throw std::runtime_error("Invalid original hair pigment.");
            actor["original_hair_palette"]={{"hue",hue},{"weight",palette->weight}};
        }else actor.erase("original_hair_palette");
        if(nlohmann::json(doc)==nlohmann::json::parse(source_->project_bytes))
            throw std::runtime_error("This hair pigment is already saved.");
        return PublishVerifiedDescriptor(doc.dump(2)+'\n',error,[&](const NativeProject& c,std::string& e){
            if(!c.character||c.character_runtime_sha256!=project_.character_runtime_sha256||
                c.character_identity_sha256!=project_.character_identity_sha256||c.character_material_sha256!=project_.character_material_sha256)
            {e="Original source changed during hair pigment revision.";return false;}
            for(const auto* slot:{"Fate_Hair_Base","Fate_Hair_Cap_Painted"}){
                auto m=std::ranges::find(c.character->materials,std::string(slot),&CharacterMaterial::name);
                if(m==c.character->materials.end()||m->texture_palette!=palette){e="Original hair pigment did not reload.";return false;}
            }
            return !prepare||prepare(c,e);
        });
    }catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}
std::optional<NativeEditSession> NativeEditSession::ConfigureOriginalSkinPalette(
    std::optional<CharacterTexturePalette> palette,std::string& error,const DescriptorPreflight& prepare) const
{
    try{
        if(!source_||!project_.character||IsDirty()||project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Save other Project edits before changing original skin pigment.");
        auto doc=nlohmann::ordered_json::parse(source_->project_bytes);auto& actor=doc.at("character");
        if(palette){
            using Hue=CharacterTexturePalette::Hue;
            const char* hue=palette->hue==Hue::OriginalSkinWarm?"warm":palette->hue==Hue::OriginalSkinBronze?"bronze":nullptr;
            if(!hue||!std::isfinite(palette->weight)||palette->weight<0.F||palette->weight>1.F)
                throw std::runtime_error("Invalid original skin pigment.");
            actor["original_skin_palette"]={{"hue",hue},{"weight",palette->weight}};
        }else actor.erase("original_skin_palette");
        if(nlohmann::json(doc)==nlohmann::json::parse(source_->project_bytes))
            throw std::runtime_error("This skin pigment is already saved.");
        return PublishVerifiedDescriptor(doc.dump(2)+'\n',error,[&](const NativeProject& c,std::string& e){
            if(!c.character||c.character_runtime_sha256!=project_.character_runtime_sha256||
                c.character_identity_sha256!=project_.character_identity_sha256||c.character_material_sha256!=project_.character_material_sha256)
            {e="Original source changed during skin pigment revision.";return false;}
            const auto m=std::ranges::find(c.character->materials,std::string("Fate_BaseBody_Neutral"),&CharacterMaterial::name);
            if(m==c.character->materials.end()||m->texture_palette!=palette){e="Original skin pigment did not reload.";return false;}
            return !prepare||prepare(c,e);
        });
    }catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}
bool NativeEditSession::HasOriginalCharacterCookTemplate() const
{
    try{return source_&&nlohmann::json::parse(source_->project_bytes).contains("editor_character_cook_template");}
    catch(const std::exception&){return false;}
}
std::optional<fs::path> NativeEditSession::CookOriginalCharacter(std::string& error) const
{return CookOriginalCharacterMode(error,false);}
std::optional<fs::path> NativeEditSession::CookOriginalCharacterAnimated(std::string& error) const
{return CookOriginalCharacterMode(error,true);}
std::optional<fs::path> NativeEditSession::CookOriginalCharacterMode(std::string& error,bool animated_eyelids) const
{
    try{
        if(!source_||!project_.character||IsDirty()||project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Commit identity and save all Project edits before cooking.");
        const auto root=fs::canonical(source_->project_path.parent_path());
        const auto doc=nlohmann::json::parse(source_->project_bytes);
        const auto heights=ReadOriginalHeightCatalog(root,doc);
        const auto active=ActiveOriginalHeight(heights,doc);
        const auto link=ActiveOriginalCookLink(root,doc,heights,active);
        if(doc.contains("editor_original_motion_catalog")){
            if(!active)throw std::runtime_error("Original action requires exact height binding.");
            auto bound=*active;bound.physical=link;
            if(!VerifyOriginalHeightPhysical(root,bound,project_,error))return std::nullopt;
        }
        if(!link.is_object()||link.size()!=2)throw std::runtime_error("Invalid original physical template link.");
        const auto verified=IdentityProfileBytes(root,link);
        (void)verified;
        const auto template_path=fs::canonical(root/fs::u8path(link.at("path").get<std::string>()));
        auto output_root=root/"cooked-characters";
        if(!fs::exists(output_root))fs::create_directory(output_root);
        if(!fs::is_directory(output_root)||fs::is_symlink(output_root)||fs::canonical(output_root).parent_path()!=root)
            throw std::runtime_error("Cook output must be a Project-local directory.");
        const auto revision=project_.character_runtime_sha256+"|"+project_.character_identity_sha256+"|"+
            project_.character_material_sha256+"|"+link.at("sha256").get<std::string>()+"|"+
            (doc.at("character").contains("original_iris_palette")?doc.at("character").at("original_iris_palette").dump():std::string{})+"|"+
            (doc.at("character").contains("original_hair_palette")?doc.at("character").at("original_hair_palette").dump():std::string{})+"|"+
            (doc.at("character").contains("original_skin_palette")?doc.at("character").at("original_skin_palette").dump():std::string{});
        const auto mode_revision=animated_eyelids?revision+"|FATE_NPR_EYELIDS:v2":revision;
        const auto id=picosha2::hash256_hex_string(mode_revision.begin(),mode_revision.end());
        return animated_eyelids?
            CookOriginalCharacterProjectAnimated(*source_,project_,template_path,output_root/id,error,link.at("sha256").get<std::string>()):
            CookOriginalCharacterProject(*source_,project_,template_path,output_root/id,error,link.at("sha256").get<std::string>());
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}

std::optional<std::vector<NativeEditSession::CharacterIdentityControl>>
NativeEditSession::CharacterIdentityControls(std::string& error) const
{
    try
    {
        if(!source_||!project_.character)throw std::runtime_error("Open a saved Project with a character first.");
        using Key=std::pair<std::uint32_t,std::string>;
        std::map<Key,float> values;
        for(const auto& primitive:project_.character->primitives)
            for(const auto& target:primitive.morph_targets)
                if(target.name.starts_with("FATE_ID_")&&target.name.size()<=128&&target.position&&target.default_weight==0.F)
                    values.try_emplace(Key{primitive.mesh,target.name},0.F);
        if(const auto& recipe=project_.character->face_width_identity)
        {
            values.try_emplace(Key{recipe->mesh,std::string(FaceWidthIdentityTarget)},0.F);
            if(recipe->eye_almond)values.try_emplace(Key{recipe->mesh,std::string(EyeAlmondIdentityTarget)},0.F);
        }
        if(const auto& recipe=project_.character->appearance_identity)
            for(auto target:{HairChestnutIdentityTarget,HairSilverIdentityTarget,IrisTealIdentityTarget,IrisVioletIdentityTarget})
                values.try_emplace(Key{recipe->mesh,std::string(target)},0.F);
        if(values.size()>256)throw std::runtime_error("The character exceeds the supported identity control catalog size.");
        const auto document=nlohmann::json::parse(source_->project_bytes);
        const auto& actor=document.at("character");
        if(actor.contains("identity_profile"))
        {
            const auto& link=actor.at("identity_profile");
            if(link.at("sha256")!=project_.character_identity_sha256)throw std::runtime_error("Identity snapshot mismatch. Reopen the Project.");
            const auto profile=nlohmann::json::parse(IdentityProfileBytes(fs::canonical(source_->project_path.parent_path()),link));
            if(profile.at("asset_sha256")!=project_.character_runtime_sha256)throw std::runtime_error("The identity profile belongs to another character.");
            for(const auto& shape:profile.at("shapes"))
            {
                const Key key{shape.at("mesh").get<std::uint32_t>(),shape.at("target").get<std::string>()};
                const auto it=values.find(key);
                if(it==values.end())throw std::runtime_error("The saved identity control is no longer authored on this character.");
                it->second=shape.at("weight").get<float>();
            }
        }
        std::vector<CharacterIdentityControl> result;
        for(const auto& [key,weight]:values)result.push_back({key.first,key.second,weight});
        error.clear();return result;
    }
    catch(const std::exception& e){error=e.what();return std::nullopt;}
}

std::optional<NativeProject> NativeEditSession::PreviewCharacterIdentity(
    const std::vector<CharacterIdentityControl>& controls,std::string& error) const
{
    try
    {
        if(!source_||!project_.character||IsDirty()||project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Save other edits before previewing a character identity.");
        if(ReadNativeSourceFile(source_->project_path)!=source_->project_bytes||
            ReadNativeSourceFile(source_->recipe_path)!=source_->recipe_bytes)
            throw std::runtime_error("Project or Recipe changed on disk. Reopen before previewing identity.");
        auto current=CharacterIdentityControls(error);if(!current)return std::nullopt;
        if(controls.empty()||controls.size()!=current->size())throw std::runtime_error("Identity controls must match the signed character catalog.");
        std::vector<CharacterIdentityShape> shapes;
        for(std::size_t i=0;i<controls.size();++i)
        {
            const auto& c=controls[i];const auto& old=(*current)[i];
            if(c.mesh!=old.mesh||c.target!=old.target||!std::isfinite(c.weight)||c.weight<0.F||c.weight>1.F)
                throw std::runtime_error("Identity controls must match the authored catalog and use finite values in [0,1].");
            if(c.weight!=0.F)shapes.push_back({c.mesh,c.target,c.weight});
        }
        if(shapes.size()>16)throw std::runtime_error("A draft identity supports at most 16 active shapes.");
        auto doc=nlohmann::ordered_json::parse(source_->project_bytes);
        doc.at("character").erase("identity_profile");
        NativeProjectSource neutral_source;const auto path=source_->project_path.u8string();
        auto candidate=ValidateNativeProjectDescriptor(reinterpret_cast<const char*>(path.c_str()),doc.dump(2)+'\n',error,neutral_source);
        if(!candidate)return std::nullopt;
        if(!candidate->character||neutral_source.recipe_bytes!=source_->recipe_bytes||
            candidate->scene_runtime_sha256!=project_.scene_runtime_sha256||candidate->character_runtime_sha256!=project_.character_runtime_sha256||
            candidate->character_material_sha256!=project_.character_material_sha256||
            candidate->character->face_width_identity!=project_.character->face_width_identity||
            candidate->character->appearance_identity!=project_.character->appearance_identity||!candidate->character_identity_sha256.empty())
            throw std::runtime_error("Signed base character or scene changed during identity preview.");
        auto draft=std::make_shared<SkinnedCharacter>(*candidate->character);
        if(!ApplyCharacterIdentityShapes(*draft,shapes,error))return std::nullopt;
        candidate->character=std::move(draft);
        // No signed identity digest is assigned to a draft. Only Commit may
        // publish a content-addressed profile through the C02 transaction.
        error.clear();return candidate;
    }
    catch(const std::exception& e){error=e.what();return std::nullopt;}
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterIdentity(
    const std::vector<CharacterIdentityControl>& controls,std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if(!source_||!project_.character||IsDirty()||project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Save other edits and use a saved character Project before changing identity.");
        auto current=CharacterIdentityControls(error);if(!current)return std::nullopt;
        if(controls.empty()||controls.size()!=current->size())throw std::runtime_error("Identity controls must match the signed character catalog.");
        auto shapes=nlohmann::ordered_json::array();
        for(std::size_t i=0;i<controls.size();++i)
        {
            const auto& c=controls[i];const auto& old=(*current)[i];
            if(c.mesh!=old.mesh||c.target!=old.target||!std::isfinite(c.weight)||c.weight<0.F||c.weight>1.F)
                throw std::runtime_error("Identity controls must match the authored catalog and use finite values in [0,1].");
            if(c.weight!=0.F)shapes.push_back({{"mesh",c.mesh},{"target",c.target},{"weight",c.weight}});
        }
        if(shapes.size()>16)throw std::runtime_error("A saved identity profile supports at most 16 active shapes.");
        if(controls==*current)throw std::runtime_error("Identity controls are unchanged.");
        auto doc=nlohmann::ordered_json::parse(source_->project_bytes);auto& actor=doc.at("character");
        auto old_link=actor.contains("identity_profile")?std::optional<nlohmann::json>{actor.at("identity_profile")}:std::nullopt;
        const auto root=fs::canonical(source_->project_path.parent_path());
        std::string next_hash;fs::path destination;
        std::unique_ptr<DescriptorWriteSlot> revision_slot;
        struct Rollback{fs::path path;bool remove=false;~Rollback(){if(remove){std::error_code ec;fs::remove(path,ec);}}} generated;
        if(shapes.empty())actor.erase("identity_profile");
        else
        {
            const nlohmann::ordered_json profile{{"version",1},{"asset_sha256",project_.character_runtime_sha256},{"shapes",shapes}};
            const auto bytes=profile.dump(2)+'\n';next_hash=picosha2::hash256_hex_string(bytes.begin(),bytes.end());
            destination=root/("character-identity-"+next_hash+".json");
            actor["identity_profile"]={{"path",destination.filename().generic_string()},{"sha256",next_hash}};
            revision_slot=std::make_unique<DescriptorWriteSlot>(destination);
            generated.path=destination;
            if(fs::symlink_status(destination).type()!=fs::file_type::not_found)
            {
                if(fs::symlink_status(destination).type()!=fs::file_type::regular||fs::file_size(destination)!=bytes.size()||ReadNativeSourceFile(destination)!=bytes)
                    throw std::runtime_error("Identity revision path has unrelated content.");
            }
            else
            {
                std::ofstream out(revision_slot->Pending(),std::ios::binary|std::ios::trunc);
                out.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));out.close();
                if(!out)throw std::runtime_error("Could not stage identity revision.");
                fs::rename(revision_slot->Pending(),destination);generated.remove=true;
            }
        }
        auto next=PublishVerifiedDescriptor(doc.dump(2)+'\n',error,[&](const NativeProject& candidate,std::string& diagnostic){
            if(!candidate.character||candidate.character_runtime_sha256!=project_.character_runtime_sha256||
                candidate.character_material_sha256!=project_.character_material_sha256||
                candidate.character->face_width_identity!=project_.character->face_width_identity||
                candidate.character->appearance_identity!=project_.character->appearance_identity||candidate.character_identity_sha256!=next_hash)
            {diagnostic="Signed character or identity changed while preparing the revision.";return false;}
            if(prepare&&!prepare(candidate,diagnostic))return false;
            if(old_link)IdentityProfileBytes(root,*old_link);
            if(!next_hash.empty())IdentityProfileBytes(root,actor.at("identity_profile"));
            return true;
        });
        if(next)generated.remove=false;
        return next;
    }
    catch(const std::exception& e){error=e.what();return std::nullopt;}
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterPoseExposure(int hz,
    std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if (!source_ || !project_.character || (!project_.character_motion && !project_.character_locomotion) ||
            IsDirty() || (project_.active_fidelity!=saved_fidelity_))
            throw std::runtime_error("Open a saved animated Project and finish other edits before changing pose cadence.");
        if (!hz && project_.character_pose_hz_by_state)
            throw std::runtime_error("Clear per-state cadence before selecting continuous base.");
        if (!hz && project_.character_visual_swing_arc)
            throw std::runtime_error("Clear the Move swing arc before choosing continuous presentation.");
        if (!CharacterPoseExposure::Accepts(hz) || hz==project_.character_pose_hz)
            throw std::runtime_error("Choose a different supported pose cadence.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& character=document.at("character");
        if (hz) character["presentation_pose_hz"]=hz;
        else character.erase("presentation_pose_hz");
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic)
            {
                if (!candidate.character || (!candidate.character_motion && !candidate.character_locomotion) ||
                    candidate.character_pose_hz!=hz || candidate.character_pose_hz_by_state!=project_.character_pose_hz_by_state ||
                    candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=project_.character_material_sha256 ||
                    candidate.character_motion_sha256!=project_.character_motion_sha256)
                {
                    diagnostic="The animated character changed before the cadence could be saved.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterStatePoseExposure(
    const std::optional<std::array<int,4>>& rates,std::string& error,const DescriptorPreflight& prepare,
    std::optional<bool> swing_refinement,std::optional<bool> stop_refinement,
    std::optional<MoveExposureRefinement> move_refinement) const
{
    try
    {
        if(!source_||!project_.character||!project_.character_locomotion||!project_.character_pose_hz||
            IsDirty()||(project_.active_fidelity!=saved_fidelity_))
            throw std::runtime_error("Open a saved locomotion Project with an authored nonzero base cadence.");
        const bool compatible=rates&&(*rates)[1]==30&&project_.character_binds_player&&
            project_.character_walk_support&&project_.character_locomotion->walk_cycle_meters;
        const bool refine=swing_refinement.value_or(project_.character_move_swing_refinement&&compatible);
        const bool stop_compatible=compatible&&rates==std::optional{std::array<int,4>{12,30,24,30}};
        const bool stop=stop_refinement.value_or(project_.character_stop_transition_refinement&&stop_compatible);
        const auto moving=move_refinement.value_or(stop_compatible?project_.character_move_exposure_refinement:MoveExposureRefinement{});
        if((rates==project_.character_pose_hz_by_state&&refine==project_.character_move_swing_refinement&&
            stop==project_.character_stop_transition_refinement&&moving==project_.character_move_exposure_refinement)||
            (rates&&!std::ranges::all_of(*rates,CharacterPoseExposure::Accepts))||(refine&&!compatible)||(stop&&!stop_compatible)||
            !ValidMoveExposureRefinement(moving)||(moving.Enabled()&&!stop_compatible))
            throw std::runtime_error("Choose a different valid per-state cadence/refinement with the required foot windows.");
        auto doc=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& actor=doc.at("character");
        if(rates!=project_.character_pose_hz_by_state)
        {
            if(rates)actor["presentation_pose_hz_by_state"]={{"idle",(*rates)[0]},{"move",(*rates)[1]},{"air",(*rates)[2]},{"sprint",(*rates)[3]}};
            else actor.erase("presentation_pose_hz_by_state");
        }
        if(refine!=project_.character_move_swing_refinement)
        {
            if(refine)actor["presentation_move_swing_refinement"]=true;
            else actor.erase("presentation_move_swing_refinement");
        }
        if(stop!=project_.character_stop_transition_refinement)
        {
            if(stop)actor["presentation_stop_transition_refinement"]=true;
            else actor.erase("presentation_stop_transition_refinement");
        }
        if(moving!=project_.character_move_exposure_refinement)
        {
            if(moving.Enabled())
            {
                auto value=nlohmann::ordered_json{{"startup",moving.startup}};
                if(moving.settled_windows)value["settled_windows"]=*moving.settled_windows;
                actor["presentation_move_exposure_refinement"]=std::move(value);
            }
            else actor.erase("presentation_move_exposure_refinement");
        }
        return PublishVerifiedDescriptor(doc.dump(2)+'\n',error,[&](const NativeProject& candidate,std::string& diagnostic){
            if(!candidate.character||!candidate.character_locomotion||
                candidate.character_pose_hz_by_state!=rates||candidate.character_pose_hz!=project_.character_pose_hz||
                candidate.character_move_swing_refinement!=refine||candidate.character_stop_transition_refinement!=stop||
                candidate.character_move_exposure_refinement!=moving||
                candidate.character_runtime_sha256!=project_.character_runtime_sha256||
                candidate.character_material_sha256!=project_.character_material_sha256||
                candidate.character_motion_sha256!=project_.character_motion_sha256)
            {diagnostic="The animated character changed before per-state cadence could be saved.";return false;}
            return !prepare||prepare(candidate,diagnostic);
        });
    }
    catch(const std::exception& e){error=e.what();return std::nullopt;}
}

std::optional<NativeEditSession> NativeEditSession::ConfigureBaseFacialStrength(float weight,
    std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        const auto& original=project_.character_facial_presentation;
        if (!source_ || !project_.character || !original || !original->expression ||
            IsDirty() || project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Open a saved Project with an authored base face expression.");
        if (!std::isfinite(weight) || weight<0.F || weight>1.F)
            throw std::runtime_error("Base expression strength must be between 0 and 1.");
        if (weight==original->expression->weight)
            throw std::runtime_error("No base expression strength change to save.");
        const auto same_blink=[](const auto& a,const auto& b) {
            if (a.has_value()!=b.has_value()) return false;
            return !a || (a->id==b->id && a->period_seconds==b->period_seconds &&
                a->duration_seconds==b->duration_seconds && a->binary==b->binary &&
                a->preserve_expression==b->preserve_expression &&
                a->preserve_transfer_end==b->preserve_transfer_end);
        };
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        document.at("character").at("facial_presentation").at("expression")["weight"]=weight;
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                const auto& verified=candidate.character_facial_presentation;
                if (!verified || !verified->expression || verified->expression->weight!=weight ||
                    verified->expression->id!=original->expression->id ||
                    !same_blink(verified->blink,original->blink) ||
                    verified->motion_expressions!=original->motion_expressions ||
                    candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=project_.character_material_sha256 ||
                    candidate.character_motion_sha256!=project_.character_motion_sha256 ||
                    candidate.character_pose_hz!=project_.character_pose_hz)
                {
                    diagnostic="The character or other facial state changed before base strength publication.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what(); return std::nullopt;
    }
}

std::optional<NativeEditSession> NativeEditSession::ConfigureMotionFacialExpressions(
    const std::array<std::optional<CharacterMotionFacialExpression>,3>& states,
    std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if (!source_ || !project_.character || !project_.character_binds_player ||
            !project_.character_locomotion || !project_.character_facial_presentation ||
            !project_.character_facial_presentation->expression || IsDirty() ||
            project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Open a saved player with authored locomotion and a base face expression.");
        if (states==project_.character_facial_presentation->motion_expressions)
            throw std::runtime_error("No motion expression change to save.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& facial=document.at("character").at("facial_presentation");
        constexpr std::array names{"moving","airborne","sprinting"};
        nlohmann::ordered_json encoded=nlohmann::ordered_json::object();
        for (std::size_t i=0;i<states.size();++i)
            if (const auto& state=states[i]; state)
            {
                auto entry=nlohmann::ordered_json{{"id",state->expression.id},{"weight",state->expression.weight}};
                if (state->preserve_expression) entry["preserve_expression"]=*state->preserve_expression;
                encoded[names[i]]=std::move(entry);
            }
        if (encoded.empty()) facial.erase("motion_expressions");
        else facial["motion_expressions"]=std::move(encoded);
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                if (!candidate.character_facial_presentation ||
                    candidate.character_facial_presentation->motion_expressions!=states ||
                    candidate.character_facial_presentation->expression!=project_.character_facial_presentation->expression ||
                    candidate.character_facial_presentation->blink.has_value()!=project_.character_facial_presentation->blink.has_value() ||
                    (candidate.character_facial_presentation->blink &&
                     candidate.character_facial_presentation->blink->preserve_transfer_end!=
                         project_.character_facial_presentation->blink->preserve_transfer_end) ||
                    candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=project_.character_material_sha256 ||
                    candidate.character_motion_sha256!=project_.character_motion_sha256 ||
                    candidate.character_pose_hz!=project_.character_pose_hz)
                {
                    diagnostic="Character or native face state changed before descriptor publication.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what(); return std::nullopt;
    }
}

std::optional<NativeEditSession> NativeEditSession::ConfigureWalkCycleDistance(
    std::optional<float> meters,std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        const auto& original=project_.character_locomotion;
        if (!source_ || !project_.character || !original || IsDirty() ||
            project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Open a saved locomotion Project and finish other edits before calibrating the walk cycle.");
        if (meters && !(*meters>=CharacterLocomotion::min_walk_cycle_meters &&
            *meters<=CharacterLocomotion::max_walk_cycle_meters))
            throw std::runtime_error("Walk-cycle distance must be between 0.25 and 8 meters.");
        if (meters==original->walk_cycle_meters)
            throw std::runtime_error("The walk-cycle distance is unchanged.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& modes=document.at("character").at("locomotion");
        if (meters) modes["walk_cycle_meters"]=*meters;
        else modes.erase("walk_cycle_meters");
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic)
            {
                const auto& verified=candidate.character_locomotion;
                if (!candidate.character || !verified || verified->walk_cycle_meters!=meters ||
                    verified->move_visual_root_y_curve!=original->move_visual_root_y_curve ||
                    verified->reviewed_move_visual_root_x_curve!=original->reviewed_move_visual_root_x_curve ||
                    verified->move_speed_mps!=original->move_speed_mps ||
                    verified->blend_seconds!=original->blend_seconds ||
                    candidate.character_pose_hz!=project_.character_pose_hz ||
                    candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=project_.character_material_sha256 ||
                    candidate.character_motion_sha256!=project_.character_motion_sha256)
                {
                    diagnostic="The character or locomotion changed before the walk-cycle distance could be saved.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

std::optional<NativeEditSession> NativeEditSession::ConfigureMoveVisualRootYCurve(
    const std::vector<std::array<float,2>>& keys,std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        const auto& original=project_.character_locomotion;
        if (!source_ || !project_.character || !original || IsDirty() ||
            project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Open a saved locomotion Project and finish other edits before calibrating visual height.");
        if (!ValidMoveVisualRootYCurve(keys))
            throw std::runtime_error("Height curve needs increasing phase 0..1, periodic endpoints and bounded height.");
        if (keys==original->move_visual_root_y_curve)
            throw std::runtime_error("The Move height curve is unchanged.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& modes=document.at("character").at("locomotion");
        if (keys.empty()) modes.erase("move_visual_root_y_curve");
        else modes["move_visual_root_y_curve"]=keys;
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                const auto& actual=candidate.character_locomotion;
                if (!candidate.character || !actual || actual->move_visual_root_y_curve!=keys ||
                    actual->reviewed_move_visual_root_x_curve!=original->reviewed_move_visual_root_x_curve ||
                    actual->walk_cycle_meters!=original->walk_cycle_meters ||
                    actual->move_speed_mps!=original->move_speed_mps ||
                    actual->blend_seconds!=original->blend_seconds ||
                    candidate.character_walk_support!=project_.character_walk_support ||
                    candidate.character_pose_hz!=project_.character_pose_hz ||
                    candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=project_.character_material_sha256 ||
                    candidate.character_motion_sha256!=project_.character_motion_sha256)
                {
                    diagnostic="The character or locomotion changed before the height curve could be saved.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

std::optional<NativeEditSession> NativeEditSession::ConfigureMoveVisualSwingArc(
    const std::optional<VisualSwingArcStyle>& style,std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        const auto& original=project_.character_locomotion;
        if (!source_ || !project_.character || !original || !project_.character_binds_player ||
            IsDirty() || project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Open a saved player locomotion Project before editing the Move swing arc.");
        if (style && (!project_.character_walk_support || !project_.character_pose_hz ||
            !NativeVisualSwingArc::ValidStyle(*style)))
            throw std::runtime_error("Swing arc needs authored contacts, stepwise presentation and valid onset/cap angles.");
        if (style==project_.character_visual_swing_arc)
            throw std::runtime_error("The Move swing arc is unchanged.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& modes=document.at("character").at("locomotion");
        if(style)
        {
            modes["move_visual_swing_arc"]={{"onset_degrees",style->onset_degrees},{"cap_degrees",style->cap_degrees}};
            if(style->backward_onset_degrees>0.F)
            {
                modes["move_visual_swing_arc"]["backward_onset_degrees"]=style->backward_onset_degrees;
                modes["move_visual_swing_arc"]["backward_cap_degrees"]=style->backward_cap_degrees;
            }
        }
        else modes.erase("move_visual_swing_arc");
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                const auto& actual=candidate.character_locomotion;
                if (!candidate.character || !candidate.character_binds_player || !actual ||
                    candidate.character_visual_swing_arc!=style ||
                    candidate.character_walk_support!=project_.character_walk_support ||
                    candidate.character_pose_hz!=project_.character_pose_hz ||
                    actual->move_visual_root_y_curve!=original->move_visual_root_y_curve ||
                    actual->reviewed_move_visual_root_x_curve!=original->reviewed_move_visual_root_x_curve ||
                    actual->walk_cycle_meters!=original->walk_cycle_meters ||
                    actual->move_speed_mps!=original->move_speed_mps ||
                    actual->blend_seconds!=original->blend_seconds ||
                    candidate.player_move_speed_mps!=project_.player_move_speed_mps ||
                    candidate.character_spring_roots!=project_.character_spring_roots ||
                    candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=project_.character_material_sha256 ||
                    candidate.character_motion_sha256!=project_.character_motion_sha256)
                {
                    diagnostic="Character or locomotion changed before the swing arc could be saved.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

std::optional<NativeEditSession> NativeEditSession::ConfigureWalkSupport(
    const std::optional<std::array<SupportSkinChain,2>>& support,std::string& error,
    const DescriptorPreflight& prepare) const
{
    try
    {
        const auto& original=project_.character_locomotion;
        if (!source_ || !project_.character || !original || !project_.character_binds_player ||
            IsDirty() || project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Open a saved player locomotion Project and finish other edits before editing walk contacts.");
        if (!support && project_.character_visual_swing_arc)
            throw std::runtime_error("Clear the Move swing arc before clearing walk contacts.");
        if (support==project_.character_walk_support)
            throw std::runtime_error("The walk contacts are unchanged.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& modes=document.at("character").at("locomotion");
        if (!support) modes.erase("walk_support");
        else
        {
            const auto& names=project_.character->node_names;
            std::array<NativeSupportSkin,2> validated;
            auto value=nlohmann::ordered_json::object();
            for (std::size_t side=0;side<support->size();++side)
            {
                const auto& chain=(*support)[side];
                if (!validated[side].Bind(project_.character->node_parents,chain))
                    throw std::runtime_error("Each contact needs a direct hip, knee, ankle chain and a valid phase window.");
                std::array<std::string,3> nodes;
                for (std::size_t i=0;i<nodes.size();++i)
                {
                    const auto index=chain.nodes[i];
                    if (index>=names.size() || names[index].empty() || names[index].size()>256 ||
                        std::ranges::count(names,names[index])!=1)
                        throw std::runtime_error("Choose uniquely named walk contact nodes.");
                    nodes[i]=names[index];
                }
                value[side==0 ? "left" : "right"]={
                    {"nodes",nodes},
                    {"phase",{chain.window.begin,chain.window.end,chain.window.fade}},
                    {"max_correction_m",chain.max_correction_m}
                };
                if (chain.contact_offset_m!=SupportPoint{})
                    value[side==0 ? "left" : "right"]["contact_offset_m"]=chain.contact_offset_m;
                if(chain.contact_pivot)
                {
                    if(!ValidateReviewedSupportPivotGeometry(*project_.character,chain.nodes[2],*chain.contact_pivot))
                        throw std::runtime_error("Reviewed pivot no longer matches the signed rig and material.");
                    value[side==0 ? "left" : "right"]["contact_pivot"]=SerializeReviewedSupportPivot(*chain.contact_pivot);
                }
                if (chain.max_knee_swivel_degrees>0.F)
                    value[side==0 ? "left" : "right"]["max_knee_swivel_degrees"]=chain.max_knee_swivel_degrees;
                if (chain.reproject_springs_on_publication)
                    value[side==0 ? "left" : "right"]["reproject_springs_on_publication"]=true;
                if (chain.max_planted_slip_mps!=.24F)
                    value[side==0 ? "left" : "right"]["max_planted_slip_mps"]=chain.max_planted_slip_mps;
                if (chain.max_support_edge_slip_mps!=3.6F)
                    value[side==0 ? "left" : "right"]["max_support_edge_slip_mps"]=chain.max_support_edge_slip_mps;
                // Preserve the original numeric representation of fields the author
                // did not change. Rewriting all float32 values as widened decimals
                // makes local parameter edits unnecessarily dirty other authored data.
                const auto side_name=side==0 ? "left" : "right";
                if (modes.contains("walk_support") && modes.at("walk_support").contains(side_name))
                {
                    const auto& prior=modes.at("walk_support").at(side_name);
                    auto& next=value.at(side_name);
                    if(chain.contact_pivot&&prior.contains("contact_pivot")&&project_.character_walk_support&&
                        (*project_.character_walk_support)[side].contact_pivot==chain.contact_pivot)
                        next["contact_pivot"]=prior.at("contact_pivot"); // keep exact authored review numerics
                    // Authored explicit defaults are also legitimate signed
                    // data. Preserve them when unchanged, but still remove
                    // a previously nondefault field when reset to default.
                    const auto preserve_scalar_default=[&](const char* key,float authored) {
                        if (!next.contains(key) && prior.contains(key) && prior.at(key).is_number() &&
                            prior.at(key).get<float>()==authored)
                            next[key]=prior.at(key);
                    };
                    preserve_scalar_default("max_knee_swivel_degrees",chain.max_knee_swivel_degrees);
                    preserve_scalar_default("max_planted_slip_mps",chain.max_planted_slip_mps);
                    preserve_scalar_default("max_support_edge_slip_mps",chain.max_support_edge_slip_mps);
                    if (!next.contains("reproject_springs_on_publication") && prior.contains("reproject_springs_on_publication") &&
                        prior.at("reproject_springs_on_publication").is_boolean() &&
                        prior.at("reproject_springs_on_publication").get<bool>()==chain.reproject_springs_on_publication)
                        next["reproject_springs_on_publication"]=prior.at("reproject_springs_on_publication");
                    if (!chain.contact_pivot&&!next.contains("contact_offset_m") && prior.contains("contact_offset_m") &&
                        prior.at("contact_offset_m").is_array() && prior.at("contact_offset_m").size()==3)
                    {
                        const auto& old=prior.at("contact_offset_m");
                        bool unchanged=true;
                        for (std::size_t i=0;i<3;++i)
                            unchanged=unchanged && old[i].is_number() && old[i].get<float>()==chain.contact_offset_m[i];
                        if (unchanged) next["contact_offset_m"]=old;
                    }
                    for (const auto* key:{"phase","max_correction_m","contact_offset_m",
                        "max_knee_swivel_degrees","max_planted_slip_mps","max_support_edge_slip_mps"})
                    {
                        if (!prior.contains(key) || !next.contains(key)) continue;
                        const auto& original=prior.at(key);
                        auto& replacement=next.at(key);
                        if (original.is_number() && replacement.is_number() &&
                            original.get<float>()==replacement.get<float>())
                            replacement=original;
                        else if (original.is_array() && replacement.is_array() &&
                            original.size()==replacement.size())
                            for (std::size_t element=0;element<original.size();++element)
                                if (original[element].is_number() && replacement[element].is_number() &&
                                    original[element].get<float>()==replacement[element].get<float>())
                                    replacement[element]=original[element];
                    }
                    // Keep the original author key ordering. New keys append,
                    // cleared keys disappear, existing keys retain their order.
                    auto ordered=nlohmann::ordered_json::object();
                    for (auto it=prior.begin();it!=prior.end();++it)
                        if (next.contains(it.key())) ordered[it.key()]=next.at(it.key());
                    for (auto it=next.begin();it!=next.end();++it)
                        if (!ordered.contains(it.key())) ordered[it.key()]=it.value();
                    next=std::move(ordered);
                }
            }
            if (modes.contains("walk_support"))
            {
                auto ordered=nlohmann::ordered_json::object();
                const auto& prior=modes.at("walk_support");
                for (auto it=prior.begin();it!=prior.end();++it)
                    if (value.contains(it.key())) ordered[it.key()]=value.at(it.key());
                for (auto it=value.begin();it!=value.end();++it)
                    if (!ordered.contains(it.key())) ordered[it.key()]=it.value();
                value=std::move(ordered);
            }
            if (!NativeSupportSkin::Disjoint(validated[0],validated[1]))
                throw std::runtime_error("The left and right walk contact chains overlap.");
            modes["walk_support"]=std::move(value);
        }
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic)
            {
                const auto& actual=candidate.character_locomotion;
                if (!candidate.character || !candidate.character_binds_player || !actual ||
                    candidate.character_walk_support!=support ||
                    actual->walk_cycle_meters!=original->walk_cycle_meters ||
                    actual->move_visual_root_y_curve!=original->move_visual_root_y_curve ||
                    actual->reviewed_move_visual_root_x_curve!=original->reviewed_move_visual_root_x_curve ||
                    actual->move_speed_mps!=original->move_speed_mps ||
                    actual->blend_seconds!=original->blend_seconds ||
                    candidate.character_pose_hz!=project_.character_pose_hz ||
                    candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=project_.character_material_sha256)
                {
                    diagnostic="The character or locomotion changed before the walk contacts could be saved.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

std::optional<NativeEditSession> NativeEditSession::ConfigureCharacterSpringRoots(
    std::span<const std::uint32_t> roots,std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if (!source_ || !project_.character || !project_.character->authored_vrm0_springs ||
            IsDirty() || project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Open a saved Spring-capable Project and finish other edits before saving the rig.");
        if (std::ranges::equal(roots,project_.character_spring_roots) || roots.size()>128)
            throw std::runtime_error("Choose a different spring root selection, with at most 128 roots.");
        NativeCharacterSpringPose validated;
        if (!roots.empty() && !validated.Bind(*project_.character,roots))
            throw std::runtime_error("The selection does not form supported, distinct authored VRM0 spring chains.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& character=document.at("character");
        if (roots.empty()) { character.erase("secondary_spring_roots"); character.erase("secondary_spring_root_motion_scale"); character.erase("secondary_spring_bend_preference_degrees"); }
        else
        {
            auto names=nlohmann::ordered_json::array();
            for (const auto root : roots) names.push_back(project_.character->node_names.at(root));
            character["secondary_spring_roots"]=std::move(names);
        }
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                if (!candidate.character ||
                    !std::ranges::equal(roots,candidate.character_spring_roots) ||
                    candidate.character_pose_hz!=project_.character_pose_hz ||
                    candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=project_.character_material_sha256 ||
                    candidate.character_motion_sha256!=project_.character_motion_sha256)
                {
                    diagnostic="The character assets or selected rig changed before saving.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

std::optional<NativeEditSession> NativeEditSession::ConfigureClipSmear(
    const std::optional<NativeClipSmear>& smear,std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if (!source_ || !project_.character_motion || project_.character_binds_player || project_.character_route_goal ||
            IsDirty() || project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Open a saved scene-bound animated Project before editing the action marker.");
        if (smear==project_.character_clip_smear)
            throw std::runtime_error("The smear marker has not changed.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& character=document.at("character");
        if (!smear) character.erase("clip_smear");
        else
        {
            const auto& p=smear->action;
            character["clip_smear"]={{"node",smear->attachment_node},{"offset_meters",smear->offset},
                {"at_seconds",smear->phase_seconds},{"duration_seconds",p.duration_seconds},
                {"min_speed_mps",p.min_speed_mps},{"shutter_seconds",p.shutter_seconds},
                {"max_stretch_meters",p.max_stretch_metres},{"teleport_meters",p.teleport_metres}};
        }
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                if (candidate.character_clip_smear!=smear ||
                    candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_motion_sha256!=project_.character_motion_sha256 ||
                    candidate.character_material_sha256!=project_.character_material_sha256)
                {
                    diagnostic="The character or motion changed before the marker could be saved.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

std::optional<NativeEditSession> NativeEditSession::ConfigureClipHitstop(
    const std::optional<NativeClipHitstop>& marker,std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if (!source_ || !project_.character_motion || project_.character_binds_player || project_.character_route_goal ||
            IsDirty() || project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Open a saved scene-bound animated Project before editing hitstop.");
        if (marker==project_.character_clip_hitstop)
            throw std::runtime_error("The hitstop marker has not changed.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& character=document.at("character");
        if (marker)
            character["clip_hitstop"]={{"at_seconds",marker->phase_seconds},{"duration_ticks",marker->duration_ticks}};
        else
            character.erase("clip_hitstop");
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                if (candidate.character_clip_hitstop!=marker ||
                    candidate.character_clip_smear!=project_.character_clip_smear ||
                    candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_motion_sha256!=project_.character_motion_sha256 ||
                    candidate.character_material_sha256!=project_.character_material_sha256)
                {
                    diagnostic="The character or motion changed before the marker could be saved.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

std::optional<NativeEditSession> NativeEditSession::ConfigurePracticeHitstop(
    const std::optional<NativePracticeHitstop>& settings,std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if (!source_ || !project_.character_binds_player || !project_.character_locomotion ||
            !project_.player_spawn || IsDirty() || project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Open a saved Project with a player-bound locomotion character before editing its practice target.");
        if (settings==project_.character_practice_hitstop)
            throw std::runtime_error("The practice target has not changed.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& character=document.at("character");
        if (settings)
        {
            character["practice_hitstop"]={{"target_center_meters",settings->target_center},
                {"duration_ticks",settings->duration_ticks}};
            if (settings->impact_strength!=0.F)
                character["practice_hitstop"]["impact_strength"]=settings->impact_strength;
        }
        else
            character.erase("practice_hitstop");
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                if (candidate.character_practice_hitstop!=settings || !candidate.character_locomotion ||
                    !candidate.character_binds_player || candidate.player_spawn!=project_.player_spawn ||
                    candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=project_.character_material_sha256 ||
                    candidate.character_sprint!=project_.character_sprint ||
                    candidate.character_sprint_smear!=project_.character_sprint_smear)
                {
                    diagnostic="Player binding, placement or rig changed before the practice target could be saved.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

std::optional<NativeEditSession> NativeEditSession::ConfigurePlayerSprint(
    const std::optional<NativeSprintSettings>& settings,std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if (!source_ || !project_.character_binds_player || !project_.character_locomotion ||
            IsDirty() || project_.active_fidelity!=saved_fidelity_)
            throw std::runtime_error("Open a saved Project with a player-bound locomotion character before editing sprint.");
        const std::optional<NativeSprintProfile> burst=settings ? std::optional{settings->burst} : std::nullopt;
        const auto smear=settings ? settings->smear : std::nullopt;
        if (burst==project_.character_sprint && smear==project_.character_sprint_smear)
            throw std::runtime_error("The sprint settings have not changed.");
        auto document=nlohmann::ordered_json::parse(source_->project_bytes);
        auto& character=document.at("character");
        if (!settings) character.erase("sprint");
        else
        {
            auto sprint=nlohmann::ordered_json{{"active_ticks",burst->active_ticks},
                {"recovery_ticks",burst->recovery_ticks},{"speed_mps",burst->speed_mps}};
            if (smear)
            {
                const auto& p=smear->action;
                sprint["smear"]={{"node",smear->attachment_node},{"offset_meters",smear->offset},
                    {"duration_seconds",p.duration_seconds},{"min_speed_mps",p.min_speed_mps},
                    {"shutter_seconds",p.shutter_seconds},{"max_stretch_meters",p.max_stretch_metres},
                    {"teleport_meters",p.teleport_metres}};
            }
            // The sprint editor does not edit ribbon yet. Preserve both authored
            // fields when tuning the burst; removing sprint removes its children.
            if (character.contains("sprint"))
                for (const auto* field:{"motion","ribbon"})
                    if (character["sprint"].contains(field)) sprint[field]=character["sprint"][field];
            character["sprint"]=std::move(sprint);
        }
        return PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                if (candidate.character_sprint!=burst || candidate.character_sprint_smear!=smear ||
                    candidate.character_sprint_ribbon!=(settings ? project_.character_sprint_ribbon : std::nullopt) ||
                    !candidate.character_binds_player || !candidate.character_locomotion ||
                    candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=project_.character_material_sha256)
                {
                    diagnostic="Player binding or rig changed before sprint could be saved.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
}

bool NativeEditSession::SaveFidelityDefault(std::string& error)
{
    if (!CanSaveFidelityDefault())
    {
        error = "Open a saved Project with a different Fidelity preview and no pending Recipe edits.";
        return false;
    }
    try
    {
        auto document=nlohmann::json::parse(source_->project_bytes);
        const auto& selected_id=project_.SelectedFidelity()->id;
        document.at("fidelity").at("default")=selected_id;
        auto saved=PublishVerifiedDescriptor(document.dump(2)+'\n',error,
            [&selected_id](const NativeProject& candidate,std::string& diagnostic) {
                if (const auto* selected=candidate.SelectedFidelity(); selected && selected->id==selected_id)
                    return true;
                diagnostic="The chosen Fidelity preset is no longer available.";
                return false;
            });
        if (!saved) return false;
        source_ = std::move(saved->source_);
        opened_revision_seal_.reset();
        saved_fidelity_ = project_.active_fidelity;
        return true;
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return false;
    }
}

std::optional<NativeEditSession> NativeEditSession::PublishVerifiedDescriptor(
    const std::string& proposed,std::string& error,const DescriptorPreflight& prepare) const
{
    return PublishVerifiedDescriptor(proposed,error,prepare,nullptr,{});
}
std::optional<NativeEditSession> NativeEditSession::PublishVerifiedDescriptor(
    const std::string& proposed,std::string& error,const DescriptorPreflight& prepare,
    NativeProjectFileAccess* gate,const std::function<bool(std::string&)>& before_publish,OpenedRevisionSeal* prepared_seal,
    const EnvironmentRevision* reviewed_environment) const
{
    try
    {
        NativeProjectSource candidate;
        const auto path = source_->project_path.u8string();
        auto validated = ValidateNativeProjectDescriptor(reinterpret_cast<const char*>(path.c_str()),
            proposed,error,candidate,gate);
        if (!validated) return std::nullopt;
        if (candidate.recipe_bytes != source_->recipe_bytes)
            throw std::runtime_error("Recipe changed on disk; reopen before updating the Project descriptor.");
        if(reviewed_environment)
        {
            // Private exception only for the explicit reviewed revision path.
            // Full candidate closure, identity and collision equality are
            // additionally gated before publication, never a general bypass.
            if(project_.empty_scene||!gate||!before_publish||!prepared_seal||!prepare||
               validated->scene_runtime_sha256!=reviewed_environment->runtime_sha256)
                throw std::runtime_error("Exact reviewed environment revision required.");
        }
        else if (!project_.empty_scene && validated->scene_runtime_sha256!=project_.scene_runtime_sha256)
            throw std::runtime_error("The environment changed on disk; reopen before updating the Project descriptor.");
        NativeEditSession next(std::move(*validated));
        next.source_ = std::move(candidate);
        if (!next.CaptureStepTemplates(error)) return std::nullopt;

        if (prepare && !prepare(next.Project(),error)) return std::nullopt;
        if(prepared_seal) next.opened_revision_seal_=std::move(*prepared_seal);

        const auto root = fs::canonical(source_->project_path.parent_path());
        const auto destination = root / source_->project_path.filename();
        DescriptorWriteSlot slot(destination);
        const auto recipe_destination = fs::canonical(source_->recipe_path.parent_path()) / source_->recipe_path.filename();
        DescriptorWriteSlot recipe_slot(recipe_destination);
        const auto file_status = fs::symlink_status(destination);
        if (!fs::is_regular_file(file_status))
            throw std::runtime_error("Project descriptor is not a regular file");
        std::ofstream file(slot.Pending(),std::ios::binary | std::ios::trunc);
        file.write(proposed.data(),static_cast<std::streamsize>(proposed.size()));
        file.close();
        if (!file) throw std::runtime_error("Could not write complete project descriptor");
        fs::permissions(slot.Pending(),file_status.permissions());
        if (ReadNativeSourceFile(destination) != source_->project_bytes ||
            ReadNativeSourceFile(source_->recipe_path) != source_->recipe_bytes)
            throw std::runtime_error("Project or Recipe changed on disk; reopen before updating the Project descriptor.");
        if (before_publish && !before_publish(error)) return std::nullopt;
        fs::rename(slot.Pending(),destination);
        error.clear();
        return next;
    }
    catch (const std::exception& ex)
    {
        error = ex.what();
        return std::nullopt;
    }
}

bool NativeEditSession::AcceptsRawAssetFile(const fs::path& path,bool character)
{
    auto extension=path.extension().u8string();
    for (auto& c : extension) if (c>=u8'A' && c<=u8'Z') c+=u8'a'-u8'A';
    return extension==u8".glb" || (character && extension==u8".vrm");
}

std::optional<NativeEditSession> NativeEditSession::ImportFirstEnvironment(const fs::path& glb,
    const AssetImportMetadata& metadata, std::string& error) const
{
    return ImportFirstAsset(glb,metadata,std::nullopt,error,{});
}

std::optional<NativeEditSession> NativeEditSession::ImportFirstCharacter(const fs::path& glb_or_vrm,
    const AssetImportMetadata& metadata,const std::array<float,3>& position,
    std::string& error,const DescriptorPreflight& prepare) const
{
    return ImportFirstAsset(glb_or_vrm,metadata,position,error,prepare);
}

namespace {
enum class RawImportRole { Environment, Character, StaticProp };

// Publish only complete snapshots, and roll back only staged files this
// operation owns if project or Recipe validation rejects the new reference.
bool SnapshotRawAsset(const fs::path& project_folder,const fs::path& glb,
    const NativeEditSession::AssetImportMetadata& metadata,RawImportRole role,std::string& error,
    const std::function<bool(const fs::path&,std::string&)>& accept)
{
    const bool character=role==RawImportRole::Character;
    const bool prop=role==RawImportRole::StaticProp;
    const char* payload_name=character ? "character.glb" : (prop ? "prop.glb" : "environment.glb");
    const char* manifest_name=character ? "character.asset.json" : (prop ? "prop.asset.json" : "environment.asset.json");
    fs::path owned_directory;
    bool owns_directory = false;
    try
    {
        const auto required = [](const std::string& value) {
            return value.size() <= 512 && value.find_first_not_of(" \t") != std::string::npos &&
                std::ranges::none_of(value, [](unsigned char c) { return c < 32 || c == 127; });
        };
        if (!required(metadata.name) || !required(metadata.author) || !required(metadata.source) ||
            !required(metadata.license_id))
            throw std::runtime_error("The asset name, author, source and license are required.");
        if (!NativeEditSession::AcceptsRawAssetFile(glb,character) || !fs::is_regular_file(glb))
            throw std::runtime_error(character ? "Select an embedded skinned .glb or .vrm file." : "Select a static .glb file.");
        const std::uintmax_t byte_limit=(character ? 128U : (prop ? 64U : 256U))*1024U*1024U;
        const auto size = fs::file_size(glb);
        if (size < 12 || size > byte_limit)
            throw std::runtime_error(character ? "The character file is incomplete or larger than 128 MiB." :
                (prop ? "The static prop GLB is incomplete or larger than 64 MiB." :
                "The GLB is empty, incomplete or larger than 256 MiB."));
        std::ifstream input(glb,std::ios::binary);
        std::string bytes(static_cast<std::size_t>(size), '\0');
        if (!input.read(bytes.data(),static_cast<std::streamsize>(bytes.size())) ||
            input.peek() != std::char_traits<char>::eof() || input.bad() || bytes.compare(0,4,"glTF") != 0)
            throw std::runtime_error("The complete GLB could not be read.");

        const auto digest = picosha2::hash256_hex_string(bytes.begin(),bytes.end());
        const fs::path relative = (character ? "character-" : (prop ? "prop-" : "environment-")) + digest;
        owned_directory = fs::canonical(project_folder) / relative;
        if (!fs::create_directory(owned_directory))
            throw std::runtime_error("These asset bytes already exist in this project. Select the existing cooked asset instead.");
        owns_directory = true;

        const nlohmann::ordered_json manifest{
            {"asset",{{"id",(character ? "fate.character.imported." :
                (prop ? "fate.scene.prop.imported." : "fate.scene.imported.")) + digest},{"version","0.1.0"},
                {"name",metadata.name},{"type",character ? "CharacterAsset" : "SceneAsset"}}},
            {"semantic",{{"category",character ? "character" : (prop ? "prop" : "environment")},
                {"subtype",character ? "skinned_mesh" : "static_mesh"},{"tags",{"editor-import"}}}},
            {"runtime",{{"format","glb"},{"entry",payload_name},{"sha256",digest}}},
            {"compatibility",{{"fate_asset_protocol",">=0.1 <0.2"},{"engine",">=0.1.0"}}},
            {"dependencies",nlohmann::ordered_json::array()},
            {"provenance",{{"author",metadata.author},{"source",metadata.source}}},
            {"license",{{"id",metadata.license_id},{"commercial_use",metadata.commercial_use},
                {"redistribution",metadata.redistribution},{"derivatives",metadata.derivatives},
                {"attribution",metadata.attribution_required ? "required" : "not_required"}}}
        };
        const auto write = [&](const char* name, const std::string& content) {
            std::ofstream file(owned_directory / name,std::ios::binary);
            file.write(content.data(),static_cast<std::streamsize>(content.size()));
            file.close();
            if (!file) throw std::runtime_error(std::string("Could not write complete asset file: ") + name);
        };
        write(payload_name,bytes);
        write(manifest_name,manifest.dump(2)+'\n');
        if (accept(relative/manifest_name,error)) return true;
    }
    catch (const std::exception& ex) { error = ex.what(); }
    if (owns_directory)
    {
        std::error_code ignored;
        fs::remove(owned_directory / manifest_name,ignored);
        fs::remove(owned_directory / payload_name,ignored);
        fs::remove(owned_directory,ignored);
    }
    return false;
}

} // namespace

std::optional<NativeEditSession> NativeEditSession::ImportFirstAsset(const fs::path& glb,
    const AssetImportMetadata& metadata,std::optional<std::array<float,3>> character_position,
    std::string& error,const DescriptorPreflight& prepare) const
{
    if (character_position && (!source_ || project_.empty_scene || IsDirty() || project_.character))
    {
        error="Open a saved Project with an environment and no character.";
        return std::nullopt;
    }
    if (!character_position && (!source_ || !project_.empty_scene || IsDirty()))
    {
        error="Open a saved empty project before importing its first environment.";
        return std::nullopt;
    }
    std::optional<NativeEditSession> next;
    SnapshotRawAsset(source_->project_path.parent_path(),glb,metadata,
        character_position ? RawImportRole::Character : RawImportRole::Environment,error,
        [&](const fs::path& manifest,std::string& diagnostic) {
            next=character_position ? BindFirstCharacter(manifest,*character_position,diagnostic,prepare) :
                BindFirstEnvironment(manifest,diagnostic);
            return next.has_value();
        });
    return next;
}

bool NativeEditSession::ImportStaticProp(const fs::path& glb,const AssetImportMetadata& metadata,
    const std::array<float,3>& position,std::string& error)
{
    if (!source_ || project_.empty_scene || IsDirty())
    {
        error="Bind an environment and save your Recipe before importing a static prop.";
        return false;
    }
    if (!IsStaticTransformValid(position,0.F,1.F))
    {
        error="Static placement coordinates must be finite.";
        return false;
    }
    return SnapshotRawAsset(source_->project_path.parent_path(),glb,metadata,RawImportRole::StaticProp,error,
        [&](const fs::path& manifest,std::string& diagnostic) {
            return PlaceStaticInstance(manifest,position,diagnostic);
        });
}

bool NativeEditSession::CaptureStepTemplates(std::string& error)
{
    try
    {
        const auto recipe = nlohmann::ordered_json::parse(source_->recipe_bytes);
        const auto& steps=recipe.at("steps");
        if (steps.size()!=project_.bricks.size()) throw std::runtime_error("Recipe step count changed during open");
        for (std::size_t i=0;i<steps.size();++i)
        {
            StepTemplate entry{steps.at(i).dump(),project_.bricks[i].position};
            if(const auto& z=project_.bricks[i].trigger_zone)
            {entry.enter_door=z->enter_door;entry.leave_door=z->leave_door;}
            step_templates_.push_back(std::move(entry));
        }
        persisted_templates_=step_templates_;
        return true;
    }
    catch (const std::exception& ex)
    {
        error = ex.what();
        return false;
    }
}

bool NativeEditSession::CanCopyStepTemplate(std::size_t step) const
{
    const auto item = nlohmann::ordered_json::parse(step_templates_.at(step).json, nullptr, false);
    // Do not silently copy a stable identity from later authoring schemas.
    return item.is_object() && !item.contains("id") && !item.contains("instance_id") && !item.contains("entity_id");
}

bool NativeEditSession::AddDoor(const std::array<float,3>& position)
{
    if (!source_ || step_templates_.size() != project_.bricks.size() || project_.bricks.size() >= 64 ||
        !std::ranges::all_of(position, [](float v) { return std::isfinite(v); })) return false;
    const auto found = std::ranges::find(project_.bricks, "fate.door.basic", &ProjectBrick::id);
    // The room contract already requires a primary door. Use its validated lockfile
    // binding, not its instance data, to create an independent unlocked door.
    if (found == project_.bricks.end()) return false;
    const auto source = nlohmann::ordered_json::parse(step_templates_[found-project_.bricks.begin()].json);
    const nlohmann::ordered_json step{
        {"brick",source.at("brick")},
        {"params",{{"locked",false}}},
        {"position_meters",position},
    };
    return AppendBrick(ProjectBrick{found->id,found->version,false,position},{step.dump(),position});
}

std::optional<NativeEditSession> NativeEditSession::InstallTriggerZoneBrick(
    std::string& error,const DescriptorPreflight& prepare) const
{
    try
    {
        if(!source_||IsDirty())throw std::runtime_error("Save local Recipe changes before installing a Brick package.");
        auto descriptor=nlohmann::ordered_json::parse(source_->project_bytes);
        const auto root=fs::canonical(source_->project_path.parent_path());
        const auto relative=fs::u8path(descriptor.at("brick_lockfile").get<std::string>());
        if(relative.empty()||relative.has_root_path())throw std::runtime_error("TriggerZone installation requires a local Project lock.");
        const auto old_entry=(root/relative).lexically_normal();
        if(!fs::is_regular_file(fs::symlink_status(old_entry)))throw std::runtime_error("Brick lock must be an ordinary file.");
        const auto old_lock=fs::canonical(old_entry);
        const auto within=old_lock.lexically_relative(root);
        if(within.empty()||*within.begin()=="..")throw std::runtime_error("Brick lock is outside the Project folder.");
        const auto old_bytes=ReadNativeSourceFile(old_lock);
        auto lock=nlohmann::ordered_json::parse(old_bytes);
        if(lock.at("version")!=1||!lock.at("packages").is_array())throw std::runtime_error("Malformed Brick lock.");
        for(const auto& entry:lock.at("packages"))
        {
            if(!entry.is_object()||!entry.at("package").is_string()||!entry.at("version").is_string()||
                !entry.at("checksum").is_string()||!entry.at("license").is_string()||
                !entry.at("source").is_object()||!entry.at("source").at("type").is_string()||
                !entry.at("source").at("uri").is_string()||!entry.at("compat").is_object()||
                !entry.at("compat").at("engine").is_string()||!entry.at("compat").at("contract").is_string())
                throw std::runtime_error("Malformed Brick lock entry.");
            if(entry.at("package")=="fate.trigger_zone.basic")
                throw std::runtime_error("TriggerZone Brick is already locked. Add an instance; no package was replaced.");
        }
        if(ReadNativeSourceFile(source_->project_path)!=source_->project_bytes||
            ReadNativeSourceFile(source_->recipe_path)!=source_->recipe_bytes)
            throw std::runtime_error("Project or Recipe changed on disk; reopen before installing.");
        // Never change the original lock. Cooperating old-lock slot protects
        // against concurrent installation; same-directory revision preserves
        // every existing source URI and exact canonical package manifest.
        DescriptorWriteSlot old_slot(old_lock);
        const std::string bytes(reinterpret_cast<const char*>(fate::builtin_trigger_zone::manifest),
            sizeof(fate::builtin_trigger_zone::manifest));
        const std::string digest=picosha2::hash256_hex_string(bytes.begin(),bytes.end());
        if(digest!=fate::builtin_trigger_zone::sha256)throw std::runtime_error("Built-in TriggerZone manifest hash mismatch.");
        const auto manifest=nlohmann::ordered_json::parse(bytes);
        if(manifest.at("id")!="fate.trigger_zone.basic"||manifest.at("version")!="0.1.0"||
            manifest.at("contract_version")!="0.1"||manifest.at("engine_compat")!=">=0.1.0")
            throw std::runtime_error("Built-in TriggerZone package identity mismatch.");
        const auto folder=old_lock.parent_path()/("fate-trigger-zone-"+digest);
        const auto manifest_path=folder/"manifest.json";
        const auto uri="file://"+folder.filename().generic_string();
        lock["packages"].push_back({{"package",manifest.at("id")},{"version",manifest.at("version")},
            {"source",{{"type","dir"},{"uri",uri}}},{"checksum","sha256:"+digest},{"license",manifest.at("license")},
            {"compat",{{"engine",manifest.at("engine_compat")},{"contract",manifest.at("contract_version")}}}});
        const auto lock_bytes=lock.dump(2)+'\n';
        const auto lock_sha=picosha2::hash256_hex_string(lock_bytes.begin(),lock_bytes.end());
        const auto revision=old_lock.parent_path()/("brick-trigger-"+lock_sha+".lock.json");
        DescriptorWriteSlot revision_slot(revision);
        struct Rollback
        {
            std::vector<fs::path> files;
            fs::path directory;
            bool keep=false;
            ~Rollback(){if(!keep){std::error_code ec;for(auto it=files.rbegin();it!=files.rend();++it)fs::remove(*it,ec);
                if(!directory.empty())fs::remove(directory,ec);}}
        } generated;
        if(fs::create_directory(folder))generated.directory=folder;
        else if(fs::symlink_status(folder).type()!=fs::file_type::directory)
            throw std::runtime_error("TriggerZone manifest directory has unrelated content.");
        DescriptorWriteSlot manifest_slot(manifest_path);
        const auto publish_immutable=[&](const fs::path& path,const std::string& data,const DescriptorWriteSlot& slot) {
            if(fs::symlink_status(path).type()!=fs::file_type::not_found)
            {
                if(!fs::is_regular_file(fs::symlink_status(path))||ReadNativeSourceFile(path)!=data)
                    throw std::runtime_error("Immutable TriggerZone package revision has unrelated content.");
                return;
            }
            std::ofstream out(slot.Pending(),std::ios::binary|std::ios::trunc);
            out.write(data.data(),static_cast<std::streamsize>(data.size()));out.close();
            if(!out)throw std::runtime_error("Could not write TriggerZone package revision.");
            fs::rename(slot.Pending(),path);generated.files.push_back(path);
        };
        publish_immutable(manifest_path,bytes,manifest_slot);
        publish_immutable(revision,lock_bytes,revision_slot);
        descriptor["brick_lockfile"]=revision.lexically_relative(root).generic_string();
        auto next=PublishVerifiedDescriptor(descriptor.dump(2)+'\n',error,[&](const NativeProject& candidate,std::string& diagnostic) {
            if(ReadNativeSourceFile(old_lock)!=old_bytes||ReadNativeSourceFile(revision)!=lock_bytes||
                ReadNativeSourceFile(manifest_path)!=bytes||candidate.bricks.size()!=project_.bricks.size())
            {diagnostic="Brick lock or manifest changed during installation.";return false;}
            return !prepare||prepare(candidate,diagnostic);
        });
        if(next)generated.keep=true;
        return next;
    }
    catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}

namespace
{
void WriteTriggerEventLinks(nlohmann::ordered_json& recipe,const auto& templates)
{
    auto links=nlohmann::ordered_json::array();
    for(std::size_t i=0;i<templates.size();++i)
    {
        for(const auto& [edge,target]:std::array<std::pair<const char*,std::string>,2>{{
            {"OnEnter",templates[i].enter_door},{"OnLeave",templates[i].leave_door}}})
            if(!target.empty())
                links.push_back({{"from",recipe.at("steps").at(i).at("instance_id")},
                    {"to",target},{"event",edge},{"action","Interact"}});
    }
    if(!links.empty()||(recipe.contains("params")&&recipe.at("params").is_object()&&recipe.at("params").contains("event_links")))
        recipe["params"]["event_links"]=std::move(links);
}
nlohmann::ordered_json TriggerRecipeStep(const NativeTriggerZone& zone,const std::array<float,3>& position)
{
    return {{"brick","fate.trigger_zone.basic"},{"instance_id",zone.instance_id},
        {"position_meters",position},{"half_extents_meters",zone.half_extents},{"params",{{"enabled",zone.enabled}}}};
}
}

std::optional<NativeProject> NativeEditSession::ValidateBrickSteps(
    const std::vector<StepTemplate>& templates,const std::vector<std::array<float,3>>& positions,
    std::string& error) const
{
    try
    {
        if(!source_||project_.empty_scene||templates.size()!=positions.size())
            throw std::runtime_error("Brick draft requires a saved scene and consistent Recipe history.");
        if(ReadNativeSourceFile(source_->project_path)!=source_->project_bytes||
            ReadNativeSourceFile(source_->recipe_path)!=source_->recipe_bytes)
            throw std::runtime_error("Project or Recipe changed on disk; reopen before editing Bricks.");
        auto recipe=nlohmann::ordered_json::parse(source_->recipe_bytes);
        recipe["steps"]=nlohmann::ordered_json::array();
        for(std::size_t i=0;i<templates.size();++i)
        {
            auto entry=nlohmann::ordered_json::parse(templates[i].json);
            if(templates[i].force_position||positions[i]!=templates[i].authored_position)
                entry["position_meters"]=positions[i];
            recipe["steps"].push_back(std::move(entry));
        }
        WriteTriggerEventLinks(recipe,templates);
        if(project_.player_spawn)recipe["player_spawn_meters"]=*project_.player_spawn;
        auto validated=ValidateNativeProjectRecipe(*source_,recipe.dump(),error);
        if(validated&&validated->scene_runtime_sha256!=project_.scene_runtime_sha256)
            throw std::runtime_error("Environment changed on disk; reopen before editing Bricks.");
        return validated;
    }
    catch(const std::exception& ex){error=ex.what();return std::nullopt;}
}

bool NativeEditSession::SetSelectedDoorInstanceId(std::string id,std::string& error)
{
    if(!selected_||*selected_>=project_.bricks.size()||step_templates_.size()!=project_.bricks.size()||
        !project_.bricks[*selected_].locked||project_.bricks[*selected_].id!="fate.door.basic")
    {error="Select a Door Brick first.";return false;}
    if(id.empty()||id.size()>64||!std::ranges::all_of(id,[](unsigned char ch){
        return (ch>='a'&&ch<='z')||(ch>='0'&&ch<='9')||ch=='_'||ch=='-';
    })){error="Door ID must be 1–64 lowercase ASCII letters, digits, underscores or hyphens.";return false;}
    const auto step=*selected_;const auto& original=project_.bricks[step];
    if(original.door_instance_id==id){error="Door ID is unchanged.";return false;}
    if(!original.door_instance_id.empty()&&std::ranges::any_of(project_.bricks,[&](const auto& b){
        return b.trigger_zone&&(b.trigger_zone->enter_door==original.door_instance_id||
            b.trigger_zone->leave_door==original.door_instance_id);
    })){error="Door ID is referenced by a TriggerZone. Remove its links before renaming.";return false;}
    auto next=step_templates_;
    try
    {
        auto entry=nlohmann::ordered_json::parse(next[step].json);
        if(entry.contains("id")||entry.contains("entity_id"))
            throw std::runtime_error("Door has a different legacy identity field; no automatic migration.");
        entry["instance_id"]=id;
        next[step].json=entry.dump();
        std::vector<std::array<float,3>> positions;
        for(const auto& b:project_.bricks)positions.push_back(b.position);
        auto candidate=ValidateBrickSteps(next,positions,error);
        if(!candidate||candidate->bricks.size()!=next.size()||candidate->bricks[step].door_instance_id!=id)return false;
        BrickEdit change{step,original,candidate->bricks[step],step_templates_[step],std::move(next[step])};
        project_.bricks[step]=change.after;step_templates_[step]=change.after_template;
        undo_.push_back(std::move(change));redo_.clear();return true;
    }
    catch(const std::exception& ex){error=ex.what();return false;}
}

std::optional<NativeEditSession::DoorAudioBinding> NativeEditSession::SelectedDoorAudioBinding() const
{
    if(!selected_||*selected_>=project_.bricks.size()||*selected_>=step_templates_.size()||
        !project_.bricks[*selected_].door_audio)return std::nullopt;
    const auto entry=nlohmann::ordered_json::parse(step_templates_[*selected_].json);
    const auto& slot=entry.at("slot_bindings").at("audio.open_close");
    return DoorAudioBinding{slot.at("asset_manifest").get<std::string>(),slot.at("sha256").get<std::string>()};
}

bool NativeEditSession::SetSelectedDoorAudio(std::optional<std::string> manifest,std::string& error)
{
    if(!source_||!selected_||*selected_>=project_.bricks.size()||step_templates_.size()!=project_.bricks.size()||
        !project_.bricks[*selected_].locked||project_.bricks[*selected_].id!="fate.door.basic"||
        project_.bricks[*selected_].door_instance_id.empty())
    {error="Select a Door Brick with an explicit stable ID first.";return false;}
    const auto step=*selected_;const auto& original=project_.bricks[step];
    auto next=step_templates_;
    try
    {
        auto entry=nlohmann::ordered_json::parse(next[step].json);
        if(manifest)
        {
            if(manifest->empty()||manifest->size()>1023||!manifest->ends_with(".asset.json")||
                manifest->find("//")!=std::string::npos)
                throw std::runtime_error("Choose a portable Project-relative AudioAsset .asset.json file.");
            const auto reference=PeerJsonPath(*manifest);
            for(const auto& part:reference)
                if(part.empty()||part=="."||part=="..")throw std::runtime_error("Choose a portable Project-relative AudioAsset .asset.json file.");
            const auto root=fs::canonical(source_->project_path.parent_path());
            const auto file=RequirePortablePeerFile(root,root,reference,"Door audio manifest");
            const auto bytes=ReadBoundedPeerJson(file,1024U*1024U);
            const auto sha=picosha2::hash256_hex_string(bytes.begin(),bytes.end());
            if(SelectedDoorAudioBinding()==DoorAudioBinding{*manifest,sha})
                throw std::runtime_error("Door audio binding is unchanged.");
            if(entry.contains("slot_bindings"))
            {
                const auto& slots=entry.at("slot_bindings");
                if(!slots.is_object()||(!slots.empty()&&
                    (slots.size()!=1||!slots.contains("audio.open_close"))))
                    throw std::runtime_error("Door has unsupported legacy slot bindings; no automatic migration.");
            }
            entry["slot_bindings"]["audio.open_close"]={{"version",1},{"asset_manifest",*manifest},{"sha256",sha}};
        }
        else
        {
            if(!SelectedDoorAudioBinding())throw std::runtime_error("Door already uses the built-in cue.");
            auto& slots=entry.at("slot_bindings");
            slots.erase("audio.open_close");
            if(slots.empty())entry.erase("slot_bindings");
        }
        next[step].json=entry.dump();
        std::vector<std::array<float,3>> positions;
        for(const auto& b:project_.bricks)positions.push_back(b.position);
        auto candidate=ValidateBrickSteps(next,positions,error);
        if(!candidate||candidate->bricks.size()!=next.size()||
            candidate->bricks[step].door_instance_id!=original.door_instance_id||
            candidate->bricks[step].door_audio.has_value()!=manifest.has_value())return false;
        BrickEdit change{step,original,candidate->bricks[step],step_templates_[step],std::move(next[step])};
        project_.bricks[step]=change.after;step_templates_[step]=change.after_template;
        undo_.push_back(std::move(change));redo_.clear();return true;
    }
    catch(const std::exception& ex){error=ex.what();return false;}
}

bool NativeEditSession::AddTriggerZone(const NativeTriggerZone& zone,const std::array<float,3>& position,std::string& error)
{
    if(step_templates_.size()!=project_.bricks.size()){error="Recipe history out of sync.";return false;}
    auto next=step_templates_;
    StepTemplate authored{TriggerRecipeStep(zone,position).dump(),position,false,zone.enter_door,zone.leave_door};
    next.push_back(authored);
    std::vector<std::array<float,3>> positions;
    for(const auto& b:project_.bricks)positions.push_back(b.position);
    positions.push_back(position);
    auto candidate=ValidateBrickSteps(next,positions,error);
    if(!candidate||candidate->bricks.size()!=next.size()||!candidate->bricks.back().trigger_zone)return false;
    return AppendBrick(std::move(candidate->bricks.back()),std::move(authored));
}

bool NativeEditSession::ConfigureSelectedTriggerZone(const NativeTriggerZone& zone,const std::array<float,3>& position,std::string& error)
{
    if(!selected_||*selected_>=project_.bricks.size()||step_templates_.size()!=project_.bricks.size()||
        !project_.bricks[*selected_].trigger_zone){error="Select a TriggerZone first.";return false;}
    const auto step=*selected_;const auto& current=project_.bricks[step];const auto& original=*current.trigger_zone;
    if(zone.instance_id==original.instance_id&&zone.half_extents==original.half_extents&&zone.enabled==original.enabled&&zone.enter_door==original.enter_door&&
        zone.leave_door==original.leave_door&&position==current.position)
    {error="TriggerZone is unchanged.";return false;}
    auto next=step_templates_;
    StepTemplate authored{TriggerRecipeStep(zone,position).dump(),position,false,zone.enter_door,zone.leave_door};
    next[step]=authored;
    std::vector<std::array<float,3>> positions;
    for(const auto& b:project_.bricks)positions.push_back(b.position);
    positions[step]=position;
    auto candidate=ValidateBrickSteps(next,positions,error);
    if(!candidate||candidate->bricks.size()!=next.size()||!candidate->bricks[step].trigger_zone)return false;
    BrickEdit change{step,current,candidate->bricks[step],step_templates_[step],std::move(authored)};
    project_.bricks[step]=change.after;
    step_templates_[step]=change.after_template;
    undo_.push_back(std::move(change));redo_.clear();return true;
}

bool NativeEditSession::RemoveSelectedTriggerZone(std::string& error)
{
    if(!selected_||*selected_>=project_.bricks.size()||step_templates_.size()!=project_.bricks.size()||
        !project_.bricks[*selected_].trigger_zone){error="Select a TriggerZone first.";return false;}
    const auto step=*selected_;
    auto next=step_templates_;next.erase(next.begin()+step);
    std::vector<std::array<float,3>> positions;
    for(std::size_t i=0;i<project_.bricks.size();++i)if(i!=step)positions.push_back(project_.bricks[i].position);
    auto candidate=ValidateBrickSteps(next,positions,error);
    if(!candidate||candidate->bricks.size()!=next.size())return false;
    undo_.push_back(Remove{project_.bricks[step],step_templates_[step],step});
    EraseBrickStep(step);redo_.clear();return true;
}

std::optional<NativeProject> NativeEditSession::ValidateStaticPlacement(
    const std::vector<NativeStaticInstance>& instances,std::string& error) const
{
    if (!source_ || project_.empty_scene)
    {
        error="Bind a base environment before placing a static asset.";
        return std::nullopt;
    }
    auto recipe=nlohmann::ordered_json::parse(source_->recipe_bytes);
    WriteStaticInstances(recipe,instances);
    auto candidate=ValidateNativeProjectRecipe(*source_,recipe.dump(),error);
    if (candidate && candidate->scene_runtime_sha256!=project_.scene_runtime_sha256)
    {
        error="Base environment changed on disk; reload before editing placements.";
        return std::nullopt;
    }
    return candidate;
}

bool NativeEditSession::ApplyStaticEdit(const StaticEdit& change,bool backwards,std::string& error)
{
    try
    {
        auto instances=project_.static_instances;
        const auto& expected=backwards ? change.after : change.before;
        const auto& replacement=backwards ? change.before : change.after;
        if (change.index>instances.size() || (expected &&
            (change.index==instances.size() || instances[change.index]!=*expected)))
            throw std::runtime_error("Static placement history no longer matches this Recipe.");
        const auto entry=instances.begin()+static_cast<std::ptrdiff_t>(change.index);
        if (expected && replacement) *entry=*replacement;
        else if (expected) instances.erase(entry);
        else if (replacement) instances.insert(entry,*replacement);
        else return false;
        std::optional<NativeProject> next;
        if(change.reviewed_revision||HasReviewedStaticHistory()){
            // Ordinary subsequent static edits must not weaken an active
            // reviewed revision's exact source/dependency boundary.
            VerifyReviewedStaticHistory();
            if(change.reviewed_revision){VerifyReviewedStaticRevision(change.reviewed_revision->first);VerifyReviewedStaticRevision(change.reviewed_revision->second);}
            auto recipe=nlohmann::ordered_json::parse(source_->recipe_bytes);WriteStaticInstances(recipe,instances);OpenedRevisionSeal prepared;
            next=ValidateReviewedStaticRecipe(recipe.dump(),error,prepared);if(!next)return false;
            if(next->static_instances!=instances||next->scene_runtime_sha256!=project_.scene_runtime_sha256)throw std::runtime_error("Reviewed static candidate changed another scene placement or the environment.");
            // Do not silently change collision mode/footprint. The authored
            // mesh collider is rederived by the native loader, no copied indices.
            if(change.reviewed_revision&&expected&&expected->mesh_collision&&(change.index>=project_.static_box_fits.size()||change.index>=next->static_box_fits.size()||!project_.static_box_fits[change.index]||project_.static_box_fits[change.index]!=next->static_box_fits[change.index]))
                throw std::runtime_error("Reviewed mesh replacement changed its derived bounds; separate collision review required.");
            VerifyReviewedStaticHistory();
            if(change.reviewed_revision){VerifyReviewedStaticRevision(change.reviewed_revision->first);VerifyReviewedStaticRevision(change.reviewed_revision->second);}
            VerifyPreparedStaticRecipeSeal(prepared);
        }else next=ValidateStaticPlacement(instances,error);
        if (!next) return false;
        project_.geometry=std::move(next->geometry);
        project_.static_instances=std::move(next->static_instances);
        project_.static_triangle_starts=std::move(next->static_triangle_starts);
        project_.static_box_fits=std::move(next->static_box_fits);
        ++geometry_revision_;
        return true;
    }
    catch (const std::exception& ex) { error=ex.what(); return false; }
}

namespace {
std::string NextStaticInstanceId(const std::vector<NativeStaticInstance>& instances)
{
    constexpr std::size_t max_static_instances=64;
    if (instances.size()>=max_static_instances)
        throw std::runtime_error("A scene supports up to 64 static instances.");
    for (unsigned i=1; i<=max_static_instances; ++i)
    {
        auto id="static-"+std::to_string(i);
        if (std::ranges::none_of(instances,[&](const auto& old){ return old.id==id; })) return id;
    }
    throw std::runtime_error("Could not assign a static instance ID.");
}
}

bool NativeEditSession::PlaceStaticInstance(const fs::path& manifest,const std::array<float,3>& position,
    std::string& error)
{
    try
    {
        if (!source_ || project_.empty_scene)
            throw std::runtime_error("Bind a base environment before placing a static asset.");
        if (!std::ranges::all_of(position,[](float value){ return std::isfinite(value); }))
            throw std::runtime_error("Static placement coordinates must be finite.");
        const auto reference=manifest.generic_u8string();
        std::string relative(reference.begin(),reference.end());
        auto id=NextStaticInstanceId(project_.static_instances);
        const auto digest=ReadNativeStaticManifestRevision(source_->project_path,relative);
        return RecordStaticEdit({project_.static_instances.size(),std::nullopt,
            NativeStaticInstance{std::move(id),std::move(relative),digest,position}},error);
    }
    catch (const std::exception& ex) { error=ex.what(); return false; }
}

bool NativeEditSession::RecordStaticEdit(StaticEdit change,std::string& error)
{
    try
    {
        undo_.reserve(undo_.size()+1);
        if (!ApplyStaticEdit(change,false,error)) return false;
        undo_.push_back(std::move(change));
        redo_.clear();
        error.clear();
        return true;
    }
    catch (const std::exception& ex) { error=ex.what(); return false; }
}

std::optional<std::string> NativeEditSession::DuplicateStaticInstance(std::string_view id,std::string& error)
{
    try
    {
        const auto& instances=project_.static_instances;
        const auto found=std::ranges::find(instances,id,&NativeStaticInstance::id);
        if (found==instances.end()) throw std::runtime_error("Static instance is no longer in this scene.");
        if (found->presentation_background) throw std::runtime_error("The scene already has a presentation background.");
        auto copy=*found;
        copy.id=NextStaticInstanceId(instances);
        const auto original_x=copy.position[0];
        copy.position[0]+=1.F;
        if (!IsStaticTransformValid(copy.position,copy.yaw_degrees,copy.uniform_scale) || copy.position[0]==original_x)
            throw std::runtime_error("Could not offset the duplicate by one metre along X.");
        auto new_id=copy.id;
        if (!RecordStaticEdit({instances.size(),std::nullopt,std::move(copy)},error)) return std::nullopt;
        return new_id;
    }
    catch (const std::exception& ex) { error=ex.what(); return std::nullopt; }
}

namespace {
// Initial group tool is a local 1km layout operation, not an unbounded
// world transform. Float32 precision at <=1km permits a small, explicit
// derived tolerance (2*epsilon*max coordinate magnitude, <=0.239mm).
constexpr float static_group_world_bound=1000.F;
bool GroupCoordinate(float x){return std::isfinite(x)&&std::abs(x)<=static_group_world_bound;}
double GroupTolerance(double a,double b)
{
    return 2.*std::numeric_limits<float>::epsilon()*std::max({1.,std::abs(a),std::abs(b)});
}
bool GroupTranslated(float old,float copied,float delta)
{
    return GroupCoordinate(old)&&GroupCoordinate(copied)&&
        std::abs(static_cast<double>(copied)-static_cast<double>(old)-static_cast<double>(delta))<=GroupTolerance(old,copied);
}
bool GroupOffset(float a,float b,float copied_a,float copied_b)
{
    const double before=static_cast<double>(a)-b,after=static_cast<double>(copied_a)-copied_b;
    return (before==0.?after==0.:after!=0.&&std::signbit(before)==std::signbit(after))&&
        std::abs(after-before)<=GroupTolerance(a,copied_a)+GroupTolerance(b,copied_b);
}
void VerifyPropCorners(const NativeProject& original,const NativeProject& next,std::size_t source,std::size_t copy,
    const std::array<float,3>& translation,std::size_t* collision_corner)
{
    const auto& a=original.geometry;const auto& b=next.geometry;
    const auto new_collision=b.CollisionPositions();const auto new_ci=b.CollisionTriangles();
    const auto sa=original.static_triangle_starts.at(source);
    const auto ea=source+1<original.static_instances.size()?original.static_triangle_starts[source+1]:a.triangles.size();
    const auto sb=next.static_triangle_starts.at(copy);
    const auto eb=copy+1<next.static_triangle_starts.size()?next.static_triangle_starts[copy+1]:b.triangles.size();
    if(sa>=ea||sb>=eb||(ea-sa)%3||ea-sa!=eb-sb)
        throw std::runtime_error("Copied static prop index span differs.");
    // Compare actual indexed corner positions and all three edge vectors
    // of every triangle, so a small but nonzero edge cannot collapse.
    for(std::size_t j=0;j<ea-sa;j+=3){
        std::array<std::size_t,3> av{},bv{};
        for(unsigned corner=0;corner<3;++corner){
            av[corner]=3*static_cast<std::size_t>(a.triangles[sa+j+corner]);
            bv[corner]=3*static_cast<std::size_t>(b.triangles[sb+j+corner]);
            if(av[corner]+2>=a.positions.size()||bv[corner]+2>=b.positions.size())
                throw std::runtime_error("Copied static prop corner is invalid.");
            for(unsigned axis=0;axis<3;++axis)
                if(!GroupTranslated(a.positions[av[corner]+axis],b.positions[bv[corner]+axis],translation[axis]))
                    throw std::runtime_error("Copied static prop vertex exceeds bounded translation precision.");
            if(collision_corner&&original.static_instances[source].mesh_collision){
                if(*collision_corner>=new_ci.size())throw std::runtime_error("Copied mesh collision span is missing.");
                const auto cv=3*static_cast<std::size_t>(new_ci[(*collision_corner)++]);
                if(cv+2>=new_collision.size()||
                   !std::equal(b.positions.begin()+bv[corner],b.positions.begin()+bv[corner]+3,new_collision.begin()+cv))
                    throw std::runtime_error("Copied mesh collision corner differs from actual rendered corner.");
            }
        }
        for(unsigned edge=0;edge<3;++edge){
            const unsigned to=(edge+1)%3;
            for(unsigned axis=0;axis<3;++axis)
                if(!GroupOffset(a.positions[av[edge]+axis],a.positions[av[to]+axis],
                                b.positions[bv[edge]+axis],b.positions[bv[to]+axis]))
                    throw std::runtime_error("Copied static prop edge collapsed or lost relative shape.");
        }
    }
}
void VerifyGroupGeometry(const NativeProject& old,const NativeProject& next,
    const std::vector<std::size_t>& source_indices,const std::array<float,3>& translation,const NativeProject* relative_reference=nullptr)
{
    const auto& a=old.geometry;const auto& b=next.geometry;
    const auto count=old.static_instances.size();
    if(next.static_instances.size()!=count+source_indices.size()||
       old.static_triangle_starts.size()!=count||next.static_triangle_starts.size()!=next.static_instances.size()||
       b.positions.size()<a.positions.size()||b.triangles.size()<a.triangles.size()||
       !std::equal(a.positions.begin(),a.positions.end(),b.positions.begin())||
       !std::equal(a.triangles.begin(),a.triangles.end(),b.triangles.begin())||
       !std::equal(old.static_triangle_starts.begin(),old.static_triangle_starts.end(),next.static_triangle_starts.begin()))
        throw std::runtime_error("Static group candidate did not retain original indexed geometry.");
    const auto old_collision=a.CollisionPositions(),new_collision=b.CollisionPositions();
    const auto old_ci=a.CollisionTriangles(),new_ci=b.CollisionTriangles();
    if(new_collision.size()<old_collision.size()||new_ci.size()<old_ci.size()||
       !std::equal(old_collision.begin(),old_collision.end(),new_collision.begin())||
       !std::equal(old_ci.begin(),old_ci.end(),new_ci.begin())||
       !std::ranges::equal(a.CollisionPartitions(),b.CollisionPartitions()))
        throw std::runtime_error("Static group candidate did not retain original collision geometry.");
    std::size_t collision_corner=old_ci.size();
    for(std::size_t i=0;i<source_indices.size();++i){
        const auto source=source_indices[i],copy=count+i;
        VerifyPropCorners(relative_reference?*relative_reference:old,next,source,copy,translation,&collision_corner);

    }
    if(collision_corner!=new_ci.size())
        throw std::runtime_error("Static group candidate has unexpected collision corners.");
}
}

bool NativeEditSession::ApplyStaticGroupEdit(const StaticGroupEdit& change,bool backwards,std::string& error,bool initial,
    const DescriptorPreflight& prepare,const StaticPropLayout* marker)
{
    try
    {
        const auto& expected=backwards?change.after:change.before;
        const auto& replacement=backwards?change.before:change.after;
        if(project_.static_instances!=expected)
            throw std::runtime_error("Static group history no longer matches this Recipe.");
        VerifyReviewedStaticHistory();
        for(const auto& pin:change.asset_pins)VerifyReviewedStaticRevision(pin);
        auto recipe=nlohmann::ordered_json::parse(source_->recipe_bytes);
        WriteStaticInstances(recipe,replacement);
        OpenedRevisionSeal prepared;
        auto next=ValidateReviewedStaticRecipe(recipe.dump(),error,prepared,change.layout.has_value());
        if(!next)return false;
        if(next->static_instances!=replacement||next->scene_runtime_sha256!=project_.scene_runtime_sha256)
            throw std::runtime_error("Static group candidate changed another placement or environment.");
        const auto recipe_key=[&]{
            const auto root=fs::canonical(source_->project_path.parent_path());
            const auto u8=source_->recipe_path.lexically_relative(root).generic_u8string();
            return std::string(u8.begin(),u8.end());
        }();
        const auto same_closure=[&](OpenedRevisionSeal a,OpenedRevisionSeal b){
            a.erase(recipe_key);b.erase(recipe_key);return a==b;
        };
        std::optional<OpenedRevisionSeal> reference_seal;
        if(!backwards){
            if(change.layout){
                auto relative_rows=change.before;
                relative_rows.insert(relative_rows.end(),change.layout->relative_rows.begin(),change.layout->relative_rows.end());
                auto relative_recipe=nlohmann::ordered_json::parse(source_->recipe_bytes);WriteStaticInstances(relative_recipe,relative_rows);
                reference_seal.emplace();
                const auto relative=ValidateReviewedStaticRecipe(relative_recipe.dump(),error,*reference_seal,true);
                if(!relative)return false;
                if(relative->static_instances!=relative_rows||relative->scene_runtime_sha256!=project_.scene_runtime_sha256||
                   !same_closure(prepared,*reference_seal))
                    throw std::runtime_error("Static layout relative reference closure differs.");
                VerifyGroupGeometry(project_,*next,change.source_indices,change.translation,&*relative);
            }else VerifyGroupGeometry(project_,*next,change.source_indices,change.translation);
        }
        if(initial){
            // Old duplicate must consume the exact same closure. The
            // explicit layout variant may add only exact mapped local assets.
            auto expected_closure=*opened_revision_seal_;
            if(change.layout){
                for(const auto& [name,stamp]:change.layout->mapped_dependencies){
                    auto [it,added]=expected_closure.emplace(name,stamp);
                    if(!added&&it->second!=stamp)throw std::runtime_error("Mapped static layout asset conflicts with saved closure.");
                }
            }
            if(!same_closure(expected_closure,prepared))
                throw std::runtime_error("Static group/layout changed the authorized immutable dependency closure.");
        }
        if(prepare){
            // Preserve the exact current non-static Recipe/actor state,
            // including any independent history draft, for candidate rendering.
            // No old scene ownership is changed while the callback runs.
            NativeProject view=project_;
            view.geometry=std::move(next->geometry);
            view.static_instances=std::move(next->static_instances);
            view.static_triangle_starts=std::move(next->static_triangle_starts);
            view.static_box_fits=std::move(next->static_box_fits);
            if(!prepare(view,error))return false;
            next->geometry=std::move(view.geometry);
            next->static_instances=std::move(view.static_instances);
            next->static_triangle_starts=std::move(view.static_triangle_starts);
            next->static_box_fits=std::move(view.static_box_fits);
        }
        VerifyReviewedStaticHistory();
        for(const auto& pin:change.asset_pins)VerifyReviewedStaticRevision(pin);
        VerifyPreparedStaticRecipeSeal(prepared);
        if(reference_seal)VerifyPreparedStaticRecipeSeal(*reference_seal);
        // External marker is only an input to the initial local draft. Once
        // incorporated, undo/save depend on installed assets, not that file.
        if(marker&&!OpenStaticPropLayout(marker->Path(),marker->Sha256(),error))return false;
        // Only validated composed static geometry is adopted. Other Recipe
        // drafts, actor bindings, selection and presentation remain intact.
        project_.geometry=std::move(next->geometry);
        project_.static_instances=std::move(next->static_instances);
        project_.static_triangle_starts=std::move(next->static_triangle_starts);
        project_.static_box_fits=std::move(next->static_box_fits);
        ++geometry_revision_;
        error.clear();
        return true;
    }
    catch(const std::exception& e){error=e.what();return false;}
}

std::optional<std::vector<std::string>> NativeEditSession::DuplicateStaticPropGroup(
    std::span<const std::string> ids,const std::array<float,3>& translation,
    std::size_t expected_geometry_revision,std::string& error,const DescriptorPreflight& prepare)
{
    try
    {
        if(!source_||project_.empty_scene||IsDirty()||!opened_revision_seal_||
           project_.active_fidelity!=saved_fidelity_||actor_outline_preview_||!presentation_mood_preview_.empty()||
           actor_light_preview_||scene_light_preview_||actor_key_space_preview_||face_key_preview_||scene_shadow_preview_||scene_wind_preview_)
            throw std::runtime_error("Use a saved local Project with no active preview or unsaved Recipe; reopen if needed.");
        if(expected_geometry_revision!=geometry_revision_)
            throw std::runtime_error("Static group selection is stale; select again.");
        const auto& instances=project_.static_instances;
        if(ids.size()<2||ids.size()>8||instances.size()+ids.size()>64)
            throw std::runtime_error("Duplicate 2..8 props, within the existing 64 instance limit.");
        if(!std::ranges::all_of(translation,GroupCoordinate)||
           translation==std::array<float,3>{})
            throw std::runtime_error("Use an explicit nonzero world translation within +/-1000 metres.");
        const std::set<std::string> chosen(ids.begin(),ids.end());
        if(chosen.size()!=ids.size())throw std::runtime_error("Choose distinct static props.");
        VerifyReviewedStaticHistory();
        StaticGroupEdit change{instances,instances,{},{},translation};
        std::vector<std::string> result;result.reserve(ids.size());
        // Unrecognized authored fields cannot be silently lost on copies.
        const auto authored=nlohmann::ordered_json::parse(source_->recipe_bytes).at("static_instances");
        const std::set<std::string> known_fields{"id","asset_manifest","runtime_sha256","position_meters","yaw_degrees",
            "uniform_scale","base_color_linear","collision_mode","collision_box","collision_partition",
            "presentation_background","casts_scene_shadow"};
        // Recipe order makes new IDs independent of checkbox click order.
        for(const auto& row:instances){
            if(!chosen.contains(row.id))continue;
            if(row.presentation_background||row.collision_partition||row.collision_box)
                throw std::runtime_error("Static group excludes backgrounds, collision partitions and manual boxes.");
            const auto authored_row=std::ranges::find_if(authored,[&](const auto& item){return item.at("id")==row.id;});
            if(authored_row==authored.end()||!authored_row->is_object())
                throw std::runtime_error("Selected static prop is not in the committed Recipe.");
            for(auto item=authored_row->begin();item!=authored_row->end();++item)
                if(!known_fields.contains(item.key()))
                    throw std::runtime_error("Selected static prop has unsupported authored fields.");
            auto pin=CurrentStaticAssetRevision(row.id,error);
            if(!pin)return std::nullopt;
            auto copy=row;
            copy.id=NextStaticInstanceId(change.after);
            for(unsigned axis=0;axis<3;++axis){
                copy.position[axis]+=translation[axis];
                if(!GroupTranslated(row.position[axis],copy.position[axis],translation[axis])||
                   (translation[axis]!=0.F&&copy.position[axis]==row.position[axis]))
                    throw std::runtime_error("Static group placement exceeds the +/-1000m bound or position precision.");
            }
            if(!IsStaticTransformValid(copy.position,copy.yaw_degrees,copy.uniform_scale))
                throw std::runtime_error("Static group translated transform is invalid.");
            for(std::size_t member=0;member<change.source_indices.size();++member){
                const auto& previous=instances[change.source_indices[member]];
                const auto& previous_copy=change.after[instances.size()+member];
                for(unsigned axis=0;axis<3;++axis)
                    if(!GroupOffset(previous.position[axis],row.position[axis],previous_copy.position[axis],copy.position[axis]))
                        throw std::runtime_error("Static group relative placement collapsed or lost precision.");
            }
            change.source_indices.push_back(static_cast<std::size_t>(&row-instances.data()));
            change.asset_pins.push_back(std::move(*pin));
            result.push_back(copy.id);
            change.after.push_back(std::move(copy));
        }
        if(result.size()!=ids.size())throw std::runtime_error("A selected static prop is no longer in this scene.");
        undo_.reserve(undo_.size()+1);
        if(!ApplyStaticGroupEdit(change,false,error,true,prepare))return std::nullopt;
        undo_.push_back(std::move(change));redo_.clear();
        return std::optional<std::vector<std::string>>(std::move(result));
    }
    catch(const std::exception& e){error=e.what();return std::nullopt;}
}

std::optional<std::string> NativeEditSession::SaveStaticPropLayout(std::span<const std::string> ids,
    std::size_t expected_geometry_revision,const fs::path& destination,std::string& error)const
{
    try{
        RequireStaticPropLayoutReady();
        if(expected_geometry_revision!=geometry_revision_||ids.size()<2||ids.size()>8)
            throw std::runtime_error("Select 2..8 current committed static props.");
        const std::set<std::string> selected(ids.begin(),ids.end());
        if(selected.size()!=ids.size())throw std::runtime_error("Select distinct static props.");
        const auto authored=nlohmann::ordered_json::parse(source_->recipe_bytes).at("static_instances");
        const std::set<std::string> known{"id","asset_manifest","runtime_sha256","position_meters","yaw_degrees","uniform_scale",
            "base_color_linear","collision_mode","collision_box","collision_partition","presentation_background","casts_scene_shadow"};
        StaticPropLayout layout;
        std::vector<NativeStaticInstance> relative_rows;
        std::vector<std::size_t> selected_indices;
        std::array<float,3> anchor{};
        for(std::size_t i=0;i<project_.static_instances.size();++i){
            const auto& row=project_.static_instances[i];if(!selected.contains(row.id))continue;
            if(row.presentation_background||row.collision_partition||row.collision_box)
                throw std::runtime_error("Static layout excludes backgrounds, collision partitions and manual boxes.");
            const auto original=std::ranges::find_if(authored,[&](const auto& item){return item.at("id")==row.id;});
            if(original==authored.end()||!original->is_object())throw std::runtime_error("Static layout prop is not committed.");
            for(auto f=original->begin();f!=original->end();++f)
                if(!known.contains(f.key()))throw std::runtime_error("Static layout prop has unsupported authored fields.");
            const auto resolved=ResolveStaticLayoutAsset(fs::u8path(row.manifest),error);
            if(!resolved)return std::nullopt;
            if(resolved->revision.runtime_sha256!=row.runtime_sha256)
                throw std::runtime_error("Static layout source asset changed; reopen.");
            for(const auto& [name,stamp]:resolved->dependencies){
                const auto it=opened_revision_seal_->find(name);
                if(it==opened_revision_seal_->end()||it->second!=stamp)
                    throw std::runtime_error("Static layout source asset is not in the saved exact closure.");
            }
            const auto found=std::ranges::find(layout.slots_,resolved->slot);
            const auto slot=static_cast<std::size_t>(found-layout.slots_.begin());
            if(found==layout.slots_.end())layout.slots_.push_back(resolved->slot);
            if(relative_rows.empty())anchor=row.position;
            auto relative=row;
            for(unsigned axis=0;axis<3;++axis){
                relative.position[axis]-=anchor[axis];
                if(!GroupTranslated(row.position[axis],relative.position[axis],-anchor[axis]))
                    throw std::runtime_error("Static layout relative position exceeds bounded precision.");
            }
            for(std::size_t n=0;n<relative_rows.size();++n)for(unsigned axis=0;axis<3;++axis)
                if(!GroupOffset(project_.static_instances[selected_indices[n]].position[axis],row.position[axis],
                    relative_rows[n].position[axis],relative.position[axis]))
                    throw std::runtime_error("Static layout relative placement collapsed.");
            layout.rows_.push_back({slot,relative.position,row.yaw_degrees,row.uniform_scale,row.base_color_linear,row.mesh_collision,row.casts_scene_shadow});
            selected_indices.push_back(i);relative_rows.push_back(std::move(relative));
        }
        if(selected_indices.size()!=ids.size())throw std::runtime_error("Unknown selected static layout prop.");
        auto recipe=nlohmann::ordered_json::parse(source_->recipe_bytes);WriteStaticInstances(recipe,relative_rows);
        OpenedRevisionSeal relative_seal;
        const auto relative=ValidateReviewedStaticRecipe(recipe.dump(),error,relative_seal,true);
        if(!relative)return std::nullopt;
        if(relative->static_instances!=relative_rows||relative->scene_runtime_sha256!=project_.scene_runtime_sha256)
            throw std::runtime_error("Static layout reference geometry did not retain selected source roles.");
        const std::array<float,3> shift{-anchor[0],-anchor[1],-anchor[2]};
        for(std::size_t i=0;i<relative_rows.size();++i)VerifyPropCorners(project_,*relative,selected_indices[i],i,shift,nullptr);
        VerifyPreparedStaticRecipeSeal(relative_seal);VerifyReviewedStaticHistory();
        return PublishStaticPropLayout(layout,destination,error);
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}

std::optional<std::vector<std::string>> NativeEditSession::PlaceStaticPropLayout(const StaticPropLayout& layout,
    std::span<const StaticPropLayoutMapping> mapping,const std::array<float,3>& anchor,
    std::size_t expected_geometry_revision,std::string& error,const DescriptorPreflight& prepare)
{
    try{
        RequireStaticPropLayoutReady();
        if(expected_geometry_revision!=geometry_revision_||!std::ranges::all_of(anchor,GroupCoordinate))
            throw std::runtime_error("Static layout placement is stale or outside the +/-1000m bound.");
        const auto root=fs::canonical(source_->project_path.parent_path());
        const auto rel=layout.Path().lexically_relative(root);
        if(rel.empty()||*rel.begin()!="..")throw std::runtime_error("Use an explicit static layout marker outside the target Project.");
        const auto current=OpenStaticPropLayout(layout.Path(),layout.Sha256(),error);
        if(!current)return std::nullopt;
        if(mapping.size()!=current->Slots().size()||project_.static_instances.size()+current->Rows().size()>64)
            throw std::runtime_error("Explicitly map every asset slot and remain within 64 static instances.");
        std::vector<std::optional<ResolvedStaticLayoutAsset>> resolved(mapping.size());
        StaticGroupEdit change{project_.static_instances,project_.static_instances,{},{},anchor,StaticLayoutPlacement{}};
        for(const auto& item:mapping){
            if(item.slot>=resolved.size()||resolved[item.slot]||item.manifest.empty())
                throw std::runtime_error("Unknown or duplicate static layout asset mapping.");
            auto asset=ResolveStaticLayoutAsset(item.manifest,error);if(!asset)return std::nullopt;
            if(asset->slot!=current->Slots()[item.slot])
                throw std::runtime_error("Mapped static layout asset does not match exact manifest and runtime pins.");
            for(const auto& [name,stamp]:asset->dependencies){
                auto [it,added]=change.layout->mapped_dependencies.emplace(name,stamp);
                if(!added&&it->second!=stamp)throw std::runtime_error("Mapped static layout asset dependency conflict.");
            }
            change.asset_pins.push_back(asset->revision);resolved[item.slot]=std::move(asset);
        }
        std::vector<std::string> result;result.reserve(current->Rows().size());
        for(const auto& row:current->Rows()){
            const auto& asset=*resolved.at(row.slot);
            const auto text=asset.revision.manifest.generic_u8string();std::string manifest(text.begin(),text.end());
            NativeStaticInstance relative{NextStaticInstanceId(change.after),std::move(manifest),asset.revision.runtime_sha256,
                row.offset,row.yaw,row.scale,row.color,row.mesh_collision};
            relative.casts_scene_shadow=row.casts_scene_shadow;
            auto placed=relative;
            for(unsigned axis=0;axis<3;++axis){
                placed.position[axis]+=anchor[axis];
                if(!GroupTranslated(relative.position[axis],placed.position[axis],anchor[axis]))
                    throw std::runtime_error("Static layout target position exceeds bounded precision.");
            }
            for(std::size_t i=0;i<change.layout->relative_rows.size();++i)for(unsigned axis=0;axis<3;++axis)
                if(!GroupOffset(change.layout->relative_rows[i].position[axis],row.offset[axis],
                    change.after[change.before.size()+i].position[axis],placed.position[axis]))
                    throw std::runtime_error("Static layout target relative placement collapsed.");
            change.source_indices.push_back(change.after.size());
            result.push_back(placed.id);change.layout->relative_rows.push_back(std::move(relative));
            change.after.push_back(std::move(placed));
        }
        undo_.reserve(undo_.size()+1);
        if(!ApplyStaticGroupEdit(change,false,error,true,prepare,&*current))return std::nullopt;
        undo_.push_back(std::move(change));redo_.clear();
        return std::optional<std::vector<std::string>>(std::move(result));
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}

bool NativeEditSession::MoveStaticInstance(std::string_view id,const std::array<float,3>& position,std::string& error)
{
    const auto found=std::ranges::find(project_.static_instances,id,&NativeStaticInstance::id);
    if (found==project_.static_instances.end()) { error="Static instance is no longer in this scene."; return false; }
    return TransformStaticInstance(id,position,found->yaw_degrees,found->uniform_scale,error);
}

bool NativeEditSession::TransformStaticInstance(std::string_view id,const std::array<float,3>& position,
    float yaw_degrees,float uniform_scale,std::string& error)
{
    try
    {
        const auto& instances=project_.static_instances;
        const auto found=std::ranges::find_if(instances,[id](const auto& item) { return item.id==id; });
        if (found==instances.end()) throw std::runtime_error("Static instance is no longer in this scene.");
        if (!IsStaticTransformValid(position,yaw_degrees,uniform_scale))
            throw std::runtime_error("Use finite coordinates, yaw -180..180 degrees and uniform scale 0.01..100.");
        auto next=*found;
        next.position=position;
        next.yaw_degrees=yaw_degrees;
        next.uniform_scale=uniform_scale;
        if (next==*found) { error.clear(); return false; }
        return RecordStaticEdit({static_cast<std::size_t>(found-instances.begin()),*found,std::move(next)},error);
    }
    catch (const std::exception& ex) { error=ex.what(); return false; }
}

bool NativeEditSession::SetStaticInstanceBaseColor(std::string_view id,
    std::optional<std::array<float,3>> linear_rgb,std::string& error)
{
    try
    {
        const auto& instances=project_.static_instances;
        const auto found=std::ranges::find(instances,id,&NativeStaticInstance::id);
        if (found==instances.end()) throw std::runtime_error("Static instance is no longer in this scene.");
        if (linear_rgb && !IsStaticLinearColorValid(*linear_rgb))
            throw std::runtime_error("Static base color requires finite RGB channels in 0..1.");
        if (linear_rgb==found->base_color_linear) { error.clear(); return false; }
        auto next=*found;
        next.base_color_linear=linear_rgb;
        return RecordStaticEdit({static_cast<std::size_t>(found-instances.begin()),*found,std::move(next)},error);
    }
    catch (const std::exception& ex) { error=ex.what(); return false; }
}

bool NativeEditSession::SetStaticInstanceMeshCollision(std::string_view id,bool enabled,std::string& error)
{
    return SetStaticInstanceCollision(id,enabled,std::nullopt,error);
}

bool NativeEditSession::SetStaticInstanceCollision(std::string_view id,bool enabled,
    std::optional<StaticCollisionBox> box,std::string& error)
{
    try
    {
        const auto& instances=project_.static_instances;
        const auto found=std::ranges::find(instances,id,&NativeStaticInstance::id);
        if (found==instances.end()) throw std::runtime_error("Static instance is no longer in this scene.");
        if (found->collision_partition && (!enabled || box))
            throw std::runtime_error("An independent collision partition requires mesh collision.");
        if (found->presentation_background && (enabled || box))
            throw std::runtime_error("The presentation background cannot have collision.");
        if (box && (!enabled || !BuildStaticCollisionBoxGeometry(*box,found->position,
            found->yaw_degrees,found->uniform_scale)))
            throw std::runtime_error("Invalid collision box. Use finite local coordinates and positive half sizes.");
        if (enabled==found->mesh_collision && box==found->collision_box) { error.clear(); return false; }
        auto next=*found;
        next.mesh_collision=enabled;
        next.collision_box=std::move(box);
        return RecordStaticEdit({static_cast<std::size_t>(found-instances.begin()),*found,std::move(next)},error);
    }
    catch (const std::exception& ex) { error=ex.what(); return false; }
}

bool NativeEditSession::SetStaticInstanceSceneShadowCasting(std::string_view id,bool enabled,std::string& error)
{
    try
    {
        const auto& instances=project_.static_instances;
        const auto found=std::ranges::find(instances,id,&NativeStaticInstance::id);
        if (found==instances.end()) throw std::runtime_error("Static instance is no longer in this scene.");
        if (found->presentation_background)
            throw std::runtime_error("Presentation background does not cast scene shadows.");
        if (enabled==found->casts_scene_shadow) { error.clear(); return false; }
        auto next=*found;
        next.casts_scene_shadow=enabled;
        return RecordStaticEdit({static_cast<std::size_t>(found-instances.begin()),*found,std::move(next)},error);
    }
    catch (const std::exception& ex) { error=ex.what(); return false; }
}

bool NativeEditSession::RemoveStaticInstance(std::string_view id,std::string& error)
{
    try
    {
        const auto& instances=project_.static_instances;
        const auto found=std::ranges::find_if(instances,[id](const auto& item) { return item.id==id; });
        if (found==instances.end()) throw std::runtime_error("Static instance is no longer in this scene.");
        return RecordStaticEdit({static_cast<std::size_t>(found-instances.begin()),*found,std::nullopt},error);
    }
    catch (const std::exception& ex) { error=ex.what(); return false; }
}

bool NativeEditSession::Save(std::string& error,const std::function<void()>& before_audio_publish)
{
    try
    {
        if (!source_)
        {
            throw std::runtime_error("No Recipe source is attached to this edit session");
        }
        if (!IsDirty())
        {
            error.clear();
            return true;
        }

        auto recipe = nlohmann::ordered_json::parse(source_->recipe_bytes);
        auto& steps = recipe.at("steps");
        if (steps.size()!=persisted_positions_.size() || steps.size()!=persisted_templates_.size() ||
            step_templates_.size()!=project_.bricks.size())
            throw std::runtime_error("Recipe instance history is out of sync");
        // Serialize the retained source template by instance, never by its
        // former array index. A middle removal must not inherit its metadata.
        steps=nlohmann::ordered_json::array();
        std::vector<std::array<float,3>> saved_positions;
        saved_positions.reserve(project_.bricks.size());
        auto saved_templates=step_templates_;
        for (std::size_t step=0;step<project_.bricks.size();++step)
        {
            const auto& position=project_.bricks[step].position;
            const auto& authored=step_templates_[step];
            auto entry=nlohmann::ordered_json::parse(authored.json);
            if (authored.force_position || position!=authored.authored_position)
                entry["position_meters"]=position;
            steps.push_back(std::move(entry));
            saved_positions.push_back(position);
        }
        WriteTriggerEventLinks(recipe,step_templates_);
        auto saved_actor_lights = project_.actor_key_light_overrides;
        if (saved_actor_lights != persisted_actor_lights_)
        {
            if (saved_actor_lights.empty()) recipe.erase("actor_key_light_overrides");
            else
            {
                auto authored=nlohmann::ordered_json::object();
                for (const auto& [id,key] : saved_actor_lights)
                    authored[id]=key.space ? nlohmann::ordered_json{{"direction",key.direction},
                        {"space",ActorKeySpaceName(*key.space)}} : nlohmann::ordered_json(key.direction);
                recipe["actor_key_light_overrides"]=std::move(authored);
            }
        }
        auto saved_face_keys=project_.face_key_overrides;
        if(saved_face_keys!=persisted_face_keys_)
        {
            if(saved_face_keys.empty())recipe.erase("face_key_overrides");
            else
            {
                auto authored=nlohmann::ordered_json::object();
                for(const auto& [id,moods]:saved_face_keys)
                {
                    authored[id]=nlohmann::ordered_json::object();
                    for(const auto& [mood,key]:moods)
                    {
                        auto value=nlohmann::ordered_json{{"direction",key.direction},{"space",ActorKeySpaceName(key.space)}};
                        if(key.tint_linear)value["tint_linear"]=*key.tint_linear;
                        authored[id][mood]=std::move(value);
                    }
                }
                recipe["face_key_overrides"]=std::move(authored);
            }
        }
        auto saved_scene_lights=project_.scene_key_light_overrides;
        const bool changed_scene_lights=saved_scene_lights!=persisted_scene_lights_;
        if (changed_scene_lights)
        {
            if (saved_scene_lights.empty()) recipe.erase("scene_key_light_overrides");
            else recipe["scene_key_light_overrides"]=saved_scene_lights;
        }
        auto saved_scene_shadows=project_.scene_shadow_overrides;
        const bool changed_scene_shadows=saved_scene_shadows!=persisted_scene_shadows_;
        if (changed_scene_shadows)
        {
            if (saved_scene_shadows.empty()) recipe.erase("scene_shadow_overrides");
            else
            {
                auto authored=nlohmann::ordered_json::object();
                for (const auto& [id,style] : saved_scene_shadows)
                    authored[id]={{"strength",style.strength},{"softness_texels",style.softness_texels},
                        {"tint_linear",style.tint_linear},{"actor_cast",style.actor_cast}};
                recipe["scene_shadow_overrides"]=std::move(authored);
            }
        }
        const auto saved_scene_wind=project_.scene_wind_acceleration;
        const bool changed_scene_wind=saved_scene_wind!=persisted_scene_wind_;
        if(changed_scene_wind)
        {
            if(saved_scene_wind)recipe["scene_wind_acceleration_mps2"]=*saved_scene_wind;
            else recipe.erase("scene_wind_acceleration_mps2");
        }
        auto saved_static_instances=project_.static_instances;
        const bool changed_static=saved_static_instances!=persisted_static_instances_;
        if (changed_static) WriteStaticInstances(recipe,saved_static_instances);
        const auto saved_spawn = project_.player_spawn;
        const bool changed_spawn = saved_spawn != persisted_player_spawn_;
        if (changed_spawn)
        {
            if (saved_spawn) recipe["player_spawn_meters"] = *saved_spawn;
            else recipe.erase("player_spawn_meters");
        }
        const auto saved_facing=project_.player_spawn_facing_degrees;
        const bool changed_facing=saved_facing!=persisted_spawn_facing_;
        if (changed_facing)
        {
            if (saved_facing) recipe["player_spawn_facing_degrees"]=*saved_facing;
            else recipe.erase("player_spawn_facing_degrees");
        }
        const auto saved_camera=project_.follow_camera;
        const bool changed_camera=saved_camera!=persisted_follow_camera_;
        if (changed_camera)
        {
            if (saved_camera)
            {
                recipe["follow_camera"]={{"yaw_degrees",saved_camera->yaw_degrees},
                    {"pitch_degrees",saved_camera->pitch_degrees},{"boom_meters",saved_camera->boom_meters}};
                if(saved_camera->avoid_peer_obstruction)recipe["follow_camera"]["avoid_peer_obstruction"]=true;
                if (saved_camera->face_focus_height_meters!=FollowCameraSettings::default_face_focus_height)
                    recipe["follow_camera"]["face_focus_height_meters"]=saved_camera->face_focus_height_meters;
                if (saved_camera->body_framing)
                    recipe["follow_camera"]["body_framing"]={
                        {"focus_height_meters",saved_camera->body_framing->focus_height_meters},
                        {"lead_meters",saved_camera->body_framing->lead_meters}};
            }
            else recipe.erase("follow_camera");
        }
        auto bytes=recipe.dump(2)+'\n';
        auto digest=picosha2::hash256_hex_string(bytes.begin(),bytes.end());

        // Resolve parent aliases for the writer slot but don't silently replace
        // a symlink at the Recipe entry itself.
        const auto destination = fs::canonical(source_->recipe_path.parent_path()) /
            source_->recipe_path.filename();
        DescriptorWriteSlot slot(destination);
        std::optional<OpenedRevisionSeal> reviewed_static_seal;
        const bool has_audio=std::ranges::any_of(project_.bricks,[](const auto& b){return b.door_audio.has_value();});
        std::optional<DoorAudioRecipeSeal> audio_seal;
        if(HasReviewedStaticHistory()){
            VerifyReviewedStaticHistory();reviewed_static_seal.emplace();
            auto candidate=ValidateReviewedStaticRecipe(bytes,error,*reviewed_static_seal);
            if(!candidate)return false;
            if(candidate->static_instances!=saved_static_instances||candidate->scene_runtime_sha256!=project_.scene_runtime_sha256)throw std::runtime_error("Reviewed static candidate changed before saving.");
        }
        if (!reviewed_static_seal && (has_audio || step_templates_!=persisted_templates_ || changed_static || changed_spawn || changed_camera || changed_facing || changed_scene_lights || changed_scene_shadows || changed_scene_wind))
        {
            if(has_audio)audio_seal.emplace(source_->project_path,recipe);
            auto candidate=ValidateNativeProjectRecipe(*source_,bytes,error,audio_seal?&*audio_seal:nullptr);
            if (!candidate) return false;
            if (candidate->scene_runtime_sha256!=project_.scene_runtime_sha256)
                throw std::runtime_error("Base environment changed on disk; reload before saving.");
        }
        const auto file_status = fs::symlink_status(destination);
        if (!fs::is_regular_file(file_status))
        {
            throw std::runtime_error("Recipe save target is not a regular file");
        }
        std::ofstream file(slot.Pending(), std::ios::binary | std::ios::trunc);
        file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        file.close();
        if (!file)
        {
            throw std::runtime_error("Could not write complete Recipe staging file");
        }
        fs::permissions(slot.Pending(), file_status.permissions());
        if(has_audio&&before_audio_publish)before_audio_publish();
        if (ReadNativeSourceFile(source_->project_path) != source_->project_bytes ||
            ReadNativeSourceFile(destination) != source_->recipe_bytes)
        {
            throw std::runtime_error("Project or Recipe changed on disk; reopen before saving");
        }
        // Never truncate the original. This is an atomic replacement on
        // supported local filesystems, not a power-loss durability guarantee.
        if(reviewed_static_seal){VerifyReviewedStaticHistory();VerifyPreparedStaticRecipeSeal(*reviewed_static_seal);}
        // Final exact candidate audio recheck while the cooperative Recipe
        // writer slot is held. Not an OS transaction over arbitrary writers.
        if(audio_seal)audio_seal->Check();
        fs::rename(slot.Pending(), destination);

        source_->recipe_bytes.swap(bytes);
        opened_revision_seal_=std::move(reviewed_static_seal);
        persisted_positions_.swap(saved_positions);
        persisted_templates_.swap(saved_templates);
        persisted_actor_lights_.swap(saved_actor_lights);
        persisted_face_keys_.swap(saved_face_keys);
        persisted_scene_lights_.swap(saved_scene_lights);
        persisted_scene_shadows_.swap(saved_scene_shadows);
        persisted_scene_wind_=saved_scene_wind;
        persisted_static_instances_.swap(saved_static_instances);
        persisted_player_spawn_ = saved_spawn;
        persisted_follow_camera_ = saved_camera;
        persisted_spawn_facing_ = saved_facing;
        project_.recipe_sha256.swap(digest);
        error.clear();
        return true;
    }
    catch (const std::exception& ex)
    {
        error = ex.what();
        return false;
    }
}


std::optional<NativeEditSession::ExportRevision> NativeEditSession::SavedExportRevision() const
{
    if (!CanExport()) return std::nullopt;
    const auto sha=[](const std::string& bytes) {
        return picosha2::hash256_hex_string(bytes.begin(),bytes.end());
    };
    return ExportRevision{source_->project_path,sha(source_->project_bytes),sha(source_->recipe_bytes)};
}
