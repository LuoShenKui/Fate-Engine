#include "native_edit_session.h"
#include "artist_material_region.h"
#include "native_glb_motion.h"
#include "native_character_spring_pose.h"
#include "character_pose_exposure.h"
#include "native_project_files.h"
#include "native_builtin_fidelity.h"
#include "navigation_mesh.h"

#include <json.hpp>
#include <picosha2.h>

#include <algorithm>
#include <cmath>
#include <fstream>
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

            if (!same_move && (current.contains("walk_cycle_meters") || current.contains("walk_support") || current.contains("move_visual_root_y_curve") || current.contains("move_visual_swing_arc")))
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
    std::optional<JoltFabricMaterial> fabric,std::optional<CharacterFacePaintedShadow> face_paint) const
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
                    painted_shadow ? "The character already uses this painted face shadow." :
                    hair_style ? "The character already uses this hair style." :
                    garment_solver ? "The garment already uses this solver." :
                    "The character already uses these camera pitch strengths.");
        const auto next_bytes=profile.dump(2)+'\n';
        if (next_bytes.size()>limit) throw std::runtime_error("The edited character material profile exceeds the size limit.");
        const auto next_hash=digest(next_bytes);
        // Keep authored relative image references anchored to the source's
        // directory, never move/overwrite the old profile or any image file.
        const auto destination=profile_path.parent_path()/((roles ? "face-roles-" : outlines ? "outline-weights-" : camera_morph ? "camera-morph-" : base_color ? "base-color-" : artist_region ? "artist-region-" : painted_shadow ? "face-paint-" : hair_style ? "hair-style-" : garment_solver ? "garment-solver-" : "corrective-pitch-")+next_hash+".json");
        const auto next_relative=destination.lexically_relative(root).generic_u8string();
        link["path"]=std::string(next_relative.begin(),next_relative.end());
        link["sha256"]=next_hash;
        DescriptorWriteSlot profile_slot(destination);
        struct Rollback
        {
            fs::path path;
            bool rollback=false;
            ~Rollback() { if (rollback) {std::error_code ignored;fs::remove(path,ignored);} }
        } generated{destination};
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
        auto next=PublishVerifiedDescriptor(doc.dump(2)+'\n',error,
            [&](const NativeProject& candidate,std::string& diagnostic) {
                if (!candidate.character || candidate.character_runtime_sha256!=project_.character_runtime_sha256 ||
                    candidate.character_material_sha256!=next_hash ||
                    digest(read_profile(profile_path))!=project_.character_material_sha256)
                {
                    diagnostic="The character changed on disk before the new material revision could be committed.";
                    return false;
                }
                return !prepare || prepare(candidate,diagnostic);
            });
        if (next) generated.rollback=false;
        return next;
    }
    catch (const std::exception& ex)
    {
        error=ex.what();
        return std::nullopt;
    }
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
                    if (!next.contains("contact_offset_m") && prior.contains("contact_offset_m") &&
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
    try
    {
        NativeProjectSource candidate;
        const auto path = source_->project_path.u8string();
        auto validated = ValidateNativeProjectDescriptor(reinterpret_cast<const char*>(path.c_str()),
            proposed,error,candidate);
        if (!validated) return std::nullopt;
        if (candidate.recipe_bytes != source_->recipe_bytes)
            throw std::runtime_error("Recipe changed on disk; reopen before updating the Project descriptor.");
        if (!project_.empty_scene && validated->scene_runtime_sha256!=project_.scene_runtime_sha256)
            throw std::runtime_error("The environment changed on disk; reopen before updating the Project descriptor.");
        NativeEditSession next(std::move(*validated));
        next.source_ = std::move(candidate);
        if (!next.CaptureStepTemplates(error)) return std::nullopt;

        if (prepare && !prepare(next.Project(),error)) return std::nullopt;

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
            step_templates_.push_back({steps.at(i).dump(),project_.bricks[i].position});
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
    return AppendDoor(ProjectBrick{found->id,found->version,false,position},{step.dump(),position});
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
        auto next=ValidateStaticPlacement(instances,error);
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

bool NativeEditSession::Save(std::string& error)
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
        if (changed_static || changed_spawn || changed_camera || changed_facing || changed_scene_lights || changed_scene_shadows || changed_scene_wind)
        {
            auto candidate=ValidateNativeProjectRecipe(*source_,bytes,error);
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
        if (ReadNativeSourceFile(source_->project_path) != source_->project_bytes ||
            ReadNativeSourceFile(destination) != source_->recipe_bytes)
        {
            throw std::runtime_error("Project or Recipe changed on disk; reopen before saving");
        }
        // Never truncate the original. This is an atomic replacement on
        // supported local filesystems, not a power-loss durability guarantee.
        fs::rename(slot.Pending(), destination);

        source_->recipe_bytes.swap(bytes);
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
