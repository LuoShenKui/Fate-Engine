#include "world_kernel.h"

#include "app_paths.h"
#include "native_project.h"
#include "physics_world.h"
#include "door_pose.h"

#include <SDL3/SDL.h>
#include <picosha2.h>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <string_view>
#include <string>
#include <stdexcept>

namespace
{
using nlohmann::json;

bool IsOk(const json& reply)
{
    return reply.is_object() && reply.value("ok", false);
}

json TriggerLayout(const NativeProject& project)
{
    auto triggers=json::array();
    for(const auto& brick:project.bricks)
        if(brick.trigger_zone)
        {
            const auto& trigger=*brick.trigger_zone;
            json row={{"id",trigger.instance_id},{"center",brick.position},
                {"half_extents",trigger.half_extents},{"enabled",trigger.enabled}};
            auto links=json::array();
            for(const auto& [event,target]:std::array<std::pair<const char*,std::string>,2>{{
                {"OnEnter",trigger.enter_door},{"OnLeave",trigger.leave_door}}})
            {
                if(target.empty())continue;
                std::size_t index=0;
                for(const auto& door:project.bricks)
                {
                    if(!door.locked)continue;
                    if(door.door_instance_id==target)
                    {
                        auto center=door.position;center[0]+=door_half_size[0];
                        links.push_back({{"event",event},{"action","Interact"},{"door",index},
                            {"door_id",target},{"interaction_center",center}});
                        break;
                    }
                    ++index;
                }
            }
            if(!links.empty())row["links"]=std::move(links);
            triggers.push_back(std::move(row));
        }
    return triggers;
}

bool InitialTriggerSnapshot(const json& snapshot,const NativeProject& project)
{
    const auto layout=TriggerLayout(project);
    if(layout.empty())return true;
    try
    {
        const bool bound=std::ranges::any_of(layout,[](const auto& row){return row.contains("links");});
        if(snapshot.at("version")!=(bound?3:2)||snapshot.at("recipe")!=project.recipe_id||
            !snapshot.at("trigger_zones").is_array()||snapshot.at("trigger_zones").size()!=layout.size())return false;
        for(std::size_t i=0;i<layout.size();++i)
        {
            const auto& expected=layout.at(i);
            const auto& actual=snapshot.at("trigger_zones").at(i);
            const auto& config=actual.at("config");
            const auto& state=actual.at("state");
            // Rust serializes f32 using its shortest decimal; compare the
            // actual declared meter values in the shared float representation.
            if(config.size()!=expected.size()||config.at("id")!=expected.at("id")||config.at("enabled")!=expected.at("enabled")||
                config.at("center").get<std::array<float,3>>()!=expected.at("center").get<std::array<float,3>>()||
                config.at("half_extents").get<std::array<float,3>>()!=expected.at("half_extents").get<std::array<float,3>>()||
                state!=json{{"enabled",expected.at("enabled")},{"occupied",false},{"has_bounds",true}})return false;
            if(expected.contains("links"))
            {
                const auto& a=config.at("links");const auto& e=expected.at("links");
                if(!a.is_array()||a.size()!=e.size())return false;
                for(std::size_t j=0;j<e.size();++j)
                {
                    auto saved=a.at(j),authored=e.at(j);
                    if(saved.at("interaction_center").get<std::array<float,3>>()!=authored.at("interaction_center").get<std::array<float,3>>())return false;
                    saved.erase("interaction_center");authored.erase("interaction_center");
                    if(saved!=authored)return false;
                }
            }
        }
        return true;
    }
    catch(const std::exception&){return false;}
}
}

std::int64_t WorldKernel::LocalPreviewProcessId() const
{
    if(!process_||!channel_ok_)return 0;
    return SDL_GetNumberProperty(SDL_GetProcessProperties(process_),SDL_PROP_PROCESS_PID_NUMBER,0);
}

WorldKernel::~WorldKernel()
{
    if (process_ == nullptr)
    {
        return;
    }
    if (auto* input = SDL_GetProcessInput(process_))
    {
        constexpr std::string_view shutdown = "{\"op\":\"shutdown\"}\n";
        if (channel_ok_)
        {
            SDL_WriteIO(input, shutdown.data(), shutdown.size());
        }
        SDL_CloseIO(input);
    }
    const auto deadline = SDL_GetTicks() + 500;
    while (SDL_GetTicks() < deadline && !SDL_WaitProcess(process_, false, nullptr))
    {
        SDL_Delay(1);
    }
    if (!SDL_WaitProcess(process_, false, nullptr))
    {
        SDL_KillProcess(process_, true);
        SDL_WaitProcess(process_, true, nullptr);
    }
    SDL_DestroyProcess(process_);
}

bool WorldKernel::Start(const NativeProject& project)
{
    const auto executable = WorldKernelPath();
    if (executable.empty())
    {
        std::cerr << "Cannot locate the World Kernel beside the runtime: " << SDL_GetError() << '\n';
        return false;
    }
    const char* args[] = {executable.c_str(), nullptr};
    process_ = SDL_CreateProcess(args, true);
    if (process_ == nullptr)
    {
        std::cerr << "Cannot start World Kernel: " << SDL_GetError() << '\n';
        return false;
    }
    channel_ok_ = true;
    auto doors = json::array();
    auto layout_doors = json::array();
    for (const auto& brick : project.bricks)
    {
        if (brick.locked.has_value())
        {
            doors.push_back(*brick.locked);
            layout_doors.push_back({{"id",brick.id},{"version",brick.version},
                {"hinge",brick.position},{"initially_locked",*brick.locked}});
        }
    }
    // Runtime state is indexed by Recipe door order. The envelope binds it to
    // that geometry/layout, not to style choices or the machine's absolute path.
    auto layout = json{{"schema","fate.world.door-layout.v2"},{"recipe",project.recipe_id},
        {"asset",project.asset_id},{"scene_runtime_sha256",project.scene_runtime_sha256},{"spawn",project.player_spawn ? json(*project.player_spawn) : json(nullptr)},
        {"doors",std::move(layout_doors)}};
    // Projects without instances keep their existing save identity. With
    // instances, collision-changing edits must not reopen an old layout save.
    if (!project.static_instances.empty())
    {
        auto placed=json::array();
        // Old placement identities did not bind yaw/scale and cannot establish
        // which collision geometry a checkpoint came from. Fail closed for
        // those records while retaining the legacy identity of unplaced scenes.
        const auto has_box=std::ranges::any_of(project.static_instances,[](const auto& instance) {
            return instance.collision_box.has_value();
        });
        layout["schema"]=has_box ? "fate.world.door-layout.v5" : "fate.world.door-layout.v3";
        for (const auto& instance : project.static_instances)
        {
            if (!instance.mesh_collision)
            {
                if (!has_box) layout["schema"]="fate.world.door-layout.v4";
                placed.push_back({{"id",instance.id},{"collision_mode","visual_only"}});
                continue;
            }
            json record={{"id",instance.id},{"revision",instance.runtime_sha256},
                {"position",instance.position},{"yaw_degrees",instance.yaw_degrees},
                {"uniform_scale",instance.uniform_scale}};
            if (instance.collision_box)
            {
                record["collision_mode"]="box";
                record["center_meters"]=instance.collision_box->center;
                record["half_extents_meters"]=instance.collision_box->half_extents;
            }
            if (instance.collision_partition) record["collision_partition"]=true;
            placed.push_back(std::move(record));
        }
        layout["static_instances"]=std::move(placed);
    }
    auto trigger_layout=TriggerLayout(project);
    json initialize{{"op","initialize"},{"recipe",project.recipe_id},{"doors",doors}};
    if(!trigger_layout.empty())
    {
        if(!project.player_spawn||project.empty_scene)return false;
        // Bind the native save layout to the exact authored trigger geometry
        // and enabled default; unchanged door-only hashes keep their old bytes.
        const bool bound=std::ranges::any_of(trigger_layout,[](const auto& row){return row.contains("links");});
        layout["trigger_zone_schema"]=bound?"fate.world.trigger-layout.v2":"fate.world.trigger-layout.v1";
        layout["trigger_zones"]=trigger_layout;
        initialize["trigger_zones"]=std::move(trigger_layout);
    }
    const auto canonical_layout=layout.dump();
    const auto reply = Request(initialize);
    if (!IsOk(reply))
    {
        std::cerr << "World Kernel initialization failed: " << reply.dump() << '\n';
        return false;
    }
    if(initialize.contains("trigger_zones"))
    {
        const auto initial=Request({{"op","snapshot"}});
        if(!IsOk(initial)||!initial.contains("snapshot")||!InitialTriggerSnapshot(initial.at("snapshot"),project))
        {
            std::cerr<<"World Kernel did not establish the authored trigger layout.\n";
            return false;
        }
    }
    layout_identity_ = picosha2::hash256_hex_string(canonical_layout.begin(),canonical_layout.end());
    return true;
}

nlohmann::json WorldKernel::Request(const nlohmann::json& message)
{
    const auto failure = [this](const char* reason)
    {
        channel_ok_ = false;
        return json{{"ok", false}, {"error", reason}};
    };
    if (!channel_ok_)
    {
        return failure("World Kernel channel unavailable");
    }
    auto* input = SDL_GetProcessInput(process_);
    auto* output = SDL_GetProcessOutput(process_);
    const auto line = message.dump() + '\n';
    if (input == nullptr || output == nullptr || SDL_WriteIO(input, line.data(), line.size()) != line.size())
    {
        return failure("could not send request to World Kernel");
    }

    std::string buffer;
    const auto deadline = SDL_GetTicks() + 2000;
    while (SDL_GetTicks() < deadline)
    {
        char block[4096];
        const auto size = SDL_ReadIO(output, block, sizeof(block));
        buffer.append(block, size);
        if (size != 0)
        {
            if (buffer.find('\n') != std::string::npos)
            {
                auto response = json::parse(buffer, nullptr, false);
                return response.is_object() ? response : failure("invalid World Kernel response");
            }
        }
        else if (SDL_GetIOStatus(output) != SDL_IO_STATUS_NOT_READY)
        {
            return failure("World Kernel channel closed");
        }
        else
        {
            SDL_Delay(1);
        }
    }
    return failure("World Kernel response timed out");
}

nlohmann::json WorldKernel::SampleTriggerZones(std::span<const std::array<float,3>> samples)
{
    if(samples.empty()||samples.size()>4)return json{{"ok",false},{"error","invalid trigger batch"}};
    auto rows=json::array();
    for(const auto& p:samples)rows.push_back(p);
    return Request({{"op","sample_trigger_zones"},{"samples",std::move(rows)}});
}

bool VerifyWorldKernel(WorldKernel& kernel, bool initially_locked)
{
    const json interact{{"op", "interact"}, {"door", 0}, {"actor", "native-smoke"}};
    const json lock{{"op", "toggle_lock"}, {"door", 0}};
    const json snapshot{{"op", "snapshot"}};
    const auto initial = kernel.Request(snapshot);
    if (!IsOk(initial))
    {
        return false;
    }
    if (!initially_locked && !IsOk(kernel.Request(lock)))
    {
        return false;
    }
    const auto denied = kernel.Request(interact);
    const auto unlocked = kernel.Request(lock);
    const auto opened = kernel.Request(interact);
    const auto saved = kernel.Request(snapshot);
    const auto closed = kernel.Request(interact);
    if (!IsOk(denied) || !IsOk(unlocked) || !IsOk(opened) || !IsOk(saved) || !IsOk(closed) ||
        denied.at("event").at("event") != "OnDenied" || denied.at("state").at("open") != false ||
        unlocked.at("event").at("event") != "OnStateChanged" || unlocked.at("state").at("locked") != false ||
        opened.at("event").at("event") != "OnUsed" || opened.at("state").at("open") != true ||
        closed.at("state").at("open") != false)
    {
        return false;
    }
    if (!IsOk(kernel.Request({{"op", "restore"}, {"snapshot", saved.at("snapshot")}})) ||
        kernel.Request(snapshot) != saved || kernel.Request(interact) != closed)
    {
        return false;
    }
    return IsOk(kernel.Request({{"op", "restore"}, {"snapshot", initial.at("snapshot")}}));
}

bool VerifyDoorlessWorldKernel(WorldKernel& kernel, const NativeProject& project)
{
    const json snapshot{{"op","snapshot"}};
    const auto initial=kernel.Request(snapshot);
    if(!IsOk(initial)||!initial.contains("snapshot"))return false;
    const auto& expected=initial.at("snapshot");
    if(TriggerLayout(project).empty())
    {
        if(expected!=json{{"version",1},{"recipe",project.recipe_id},{"doors",json::array()}})return false;
    }
    else if(expected.at("doors")!=json::array()||!InitialTriggerSnapshot(expected,project))return false;
    auto different=expected;
    different["recipe"]=project.recipe_id+".wrong";
    return !IsOk(kernel.Request({{"op","restore"},{"snapshot",different}})) &&
        kernel.Request(snapshot)==initial &&
        IsOk(kernel.Request({{"op","restore"},{"snapshot",expected}})) && kernel.Request(snapshot)==initial;
}

bool WorldKernel::Save(const std::filesystem::path& path, const PlayerCheckpoint* player)
{
    if (path.empty() || layout_identity_.empty() || (player && !ValidPlayerCheckpoint(*player))) return false;
    const auto response = Request({{"op", "snapshot"}});
    if (!IsOk(response))
    {
        return false;
    }
    auto pending = path;
    pending += "." + std::to_string(SDL_GetPerformanceCounter()) + ".pending";
    std::ofstream file(pending, std::ios::binary);
    json record{{"format", player ? "fate.native.world-save.v2" : "fate.native.world-save.v1"},
        {"layout_sha256",layout_identity_},{"snapshot",response.at("snapshot")}};
    if (player)
        record["player"] = {{"feet_m",player->feet},{"velocity_mps",player->velocity},{"facing_rad",player->facing}};
    file << record.dump(2) << '\n';
    file.close();
    if (!file)
    {
        return false;
    }
    std::error_code error;
    std::filesystem::rename(pending, path, error);
    return !error;
}

bool WorldKernel::Load(const std::filesystem::path& path, PlayerCheckpoint* player)
{
    std::error_code io_error;
    if (layout_identity_.empty() || path.empty() ||
        std::filesystem::file_size(path,io_error) > 1024U*1024U || io_error) return false;
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    const auto record = json::parse(file, nullptr, false);
    if (!record.is_object()) return false;
    const auto format = record.find("format"), layout = record.find("layout_sha256"), body = record.find("snapshot");
    const auto expected_format = player ? "fate.native.world-save.v2" : "fate.native.world-save.v1";
    if (format == record.end() || *format != expected_format ||
        layout == record.end() || *layout != layout_identity_ || body == record.end() || !body->is_object())
    {
        std::cerr << "World save is not from this native Recipe layout. It was not applied.\n";
        return false;
    }
    PlayerCheckpoint parsed;
    if (player)
    {
        try
        {
            const auto& fields = record.at("player");
            const auto vector = [&](const char* key)
            {
                const auto& value = fields.at(key);
                if (!value.is_array() || value.size() != 3 ||
                    !std::ranges::all_of(value,[](const json& n){ return n.is_number(); }))
                    throw std::runtime_error("invalid player vector");
                return value.get<std::array<float,3>>();
            };
            if (!fields.at("facing_rad").is_number()) return false;
            parsed = {vector("feet_m"),vector("velocity_mps"),fields.at("facing_rad").get<float>()};
            if (!ValidPlayerCheckpoint(parsed)) return false;
        }
        catch (const std::exception&) { return false; }
    }
    if (!IsOk(Request({{"op", "restore"}, {"snapshot", *body}}))) return false;
    if (player) *player = parsed;
    return true;
}

namespace
{
bool VerifyPlayerCheckpoint(const NativeProject& project, const std::filesystem::path& old_path, bool initially_locked)
{
    const auto fail = [](const char* stage){
        std::cerr << "Native player checkpoint verification failed at " << stage << ".\n";
        return false;
    };
    if (!project.player_spawn) return true;
    auto path = old_path;
    path += ".player";
    auto invalid = old_path;
    invalid += ".invalid-player";
    PlayerCheckpoint expected;
    json snapshot;
    {
        WorldKernel first;
        PhysicsWorld physics;
        if (!first.Start(project)) return fail("writer kernel start");
        if (!physics.AddPlayer(project.geometry,*project.player_spawn)) return fail("writer capsule creation");
        if (initially_locked && !IsOk(first.Request({{"op","toggle_lock"},{"door",0}}))) return fail("opening lock");
        if (!IsOk(first.Request({{"op","interact"},{"door",0},{"actor","player-save-test"}}))) return fail("opening door");
        for (int step = 0; step < 25 && !physics.ReadPlayerMotion().grounded; ++step)
            if (!physics.Advance(PhysicsWorld::fixed_step)) return fail("physics step");
        if (!physics.ReadPlayerMotion().grounded)
        {
            std::cerr << "Player-save fixture did not settle on the authored floor.\n";
            return false;
        }
        for (int step = 0; step < 10; ++step)
        {
            physics.SetPlayerInput(0.F,1.F,step == 0);
            if (!physics.Advance(PhysicsWorld::fixed_step)) return fail("physics step");
        }
        expected = physics.CapturePlayerCheckpoint(1.25F);
        snapshot = first.Request({{"op","snapshot"}});
        if (!IsOk(snapshot) || expected.feet[2] <= (*project.player_spawn)[2] + 0.15F ||
            std::abs(expected.velocity[1]) < 0.1F || !first.Save(path,&expected))
        {
            std::cerr << "Moving/jumping capsule checkpoint failed: "
                << expected.feet[1] << ',' << expected.feet[2] << " vy=" << expected.velocity[1] << '\n';
            return false;
        }
        std::ifstream recorded(path,std::ios::binary);
        auto damaged = json::parse(recorded,nullptr,false);
        if (!damaged.is_object()) return fail("readback of written checkpoint");
        damaged["player"]["feet_m"] = json::array({1.0,2.0,"invalid"});
        std::ofstream output(invalid,std::ios::binary);
        output << damaged.dump();
        output.close();
        if (!output) return fail("write corrupt fixture");
    }
    WorldKernel second;
    PhysicsWorld physics;
    if (!second.Start(project)) return fail("reader kernel start");
    if (!physics.AddPlayer(project.geometry,*project.player_spawn)) return fail("reader capsule creation");
    const auto before = second.Request({{"op","snapshot"}});
    const auto unmodified = physics.CapturePlayerCheckpoint(0.F);
    PlayerCheckpoint record = unmodified;
    if (!IsOk(before) || before == snapshot || second.Load(invalid,&record) || second.Load(old_path,&record) ||
        second.Request({{"op","snapshot"}}) != before || record.feet != unmodified.feet ||
        record.velocity != unmodified.velocity || record.facing != unmodified.facing ||
        !second.Load(path,&record) || second.Request({{"op","snapshot"}}) != snapshot) return fail("validation or restoration");
    const auto door = std::find_if(project.bricks.begin(),project.bricks.end(),[](const auto& b){return b.locked.has_value();});
    if (door == project.bricks.end() || !physics.SetDoorPose(PoseFromDoorHinge(door->position,true))) return fail("restored collider");
    physics.ApplyPlayerCheckpoint(record);
    const auto actual = physics.CapturePlayerCheckpoint(record.facing);
    for (std::size_t i = 0; i < actual.feet.size(); ++i)
        if (std::abs(actual.feet[i]-expected.feet[i]) > 1e-5F) return fail("restored position");
    if (actual.velocity != expected.velocity || actual.facing != expected.facing ||
        !physics.Advance(PhysicsWorld::fixed_step) ||
        (actual.velocity[1] > 0 ? physics.PlayerFeet()[1] <= actual.feet[1] :
            physics.PlayerFeet()[1] >= actual.feet[1])) return fail("restored velocity, facing or next physics frame");
    std::cout << "New physics world and Rust process recovered Jolt capsule position, motion and facing; malformed and older playerless records did not apply.\n";
    return true;
}
}

bool VerifyWorldSave(const NativeProject& project, const std::filesystem::path& path, bool initially_locked)
{
    json expected;
    {
        WorldKernel first;
        if (!first.Start(project) ||
            (initially_locked && !IsOk(first.Request({{"op", "toggle_lock"}, {"door", 0}}))))
        {
            return false;
        }
        const auto opened = first.Request({{"op", "interact"}, {"door", 0}, {"actor", "native-smoke"}});
        expected = first.Request({{"op", "snapshot"}});
        if (!IsOk(opened) || opened.at("state").at("open") != true || !IsOk(expected) || !first.Save(path))
        {
            return false;
        }
    }
    WorldKernel restarted;
    if (!restarted.Start(project) || restarted.Request({{"op", "snapshot"}}) == expected ||
        !restarted.Load(path))
    {
        return false;
    }
    const auto restored = restarted.Request({{"op", "snapshot"}});
    if (restored != expected) return false;
    auto changed = project;
    const auto door = std::find_if(changed.bricks.begin(),changed.bricks.end(),[](const auto& b){return b.locked.has_value();});
    if (door == changed.bricks.end()) return false;
    door->position[0] += 0.5F; // Same Recipe name and door count, but not the same ordered layout.
    WorldKernel different;
    if (!different.Start(changed)) return false;
    const json before = different.Request({{"op","snapshot"}});
    if (!IsOk(before) || different.Load(path) || different.Request({{"op","snapshot"}}) != before)
        return false;
    changed = project;
    changed.scene_runtime_sha256.assign(64,'a'); // Same semantic asset identity, different verified revision.
    WorldKernel different_scene;
    if (!different_scene.Start(changed)) return false;
    const auto same_asset_new_revision = different_scene.Request({{"op","snapshot"}});
    if (!IsOk(same_asset_new_revision) || different_scene.Load(path) ||
        different_scene.Request({{"op","snapshot"}}) != same_asset_new_revision) return false;
    std::cout << "Different door layout or a different scene revision was rejected without mutating the world.\n";
    if (!VerifyPlayerCheckpoint(project,path,initially_locked)) return false;
    auto placed=project;
    placed.static_instances.push_back({"test-placement","props/test.asset.json",std::string(64,'b'),{3,0,1}});
    auto placement_checkpoint=path;
    placement_checkpoint+=".placement";
    struct RemovePlacementCheckpoint
    {
        std::filesystem::path file;
        ~RemovePlacementCheckpoint() { std::error_code ignored; std::filesystem::remove(file,ignored); }
    } cleanup{placement_checkpoint};
    json placement_expected;
    {
        WorldKernel placement;
        if (!placement.Start(placed) ||
            (initially_locked && !IsOk(placement.Request({{"op","toggle_lock"},{"door",0}}))) ||
            !IsOk(placement.Request({{"op","interact"},{"door",0},{"actor","placement-save-test"}}))) return false;
        placement_expected=placement.Request({{"op","snapshot"}});
        if (!IsOk(placement_expected) || !placement.Save(placement_checkpoint)) return false;
    }
    const auto reads_placement_checkpoint=[&](const NativeProject& candidate,bool accept)
    {
        WorldKernel reader;
        if (!reader.Start(candidate)) return false;
        const json request{{"op","snapshot"}};
        const auto idle=reader.Request(request);
        return IsOk(idle) && idle!=placement_expected && reader.Load(placement_checkpoint)==accept &&
            reader.Request(request)==(accept ? placement_expected : idle);
    };
    auto recolored=placed;
    recolored.static_instances.back().base_color_linear=std::array{0.2F,0.4F,0.6F};
    if (!reads_placement_checkpoint(placed,true) || !reads_placement_checkpoint(recolored,true))
        return false;
    auto moved=placed;
    moved.static_instances.back().position[0]+=1.F;
    auto rotated=placed;
    rotated.static_instances.back().yaw_degrees=45.F;
    auto scaled=placed;
    scaled.static_instances.back().uniform_scale=1.5F;
    auto decorative=placed;
    decorative.static_instances.back().mesh_collision=false;
    if (!reads_placement_checkpoint(moved,false) || !reads_placement_checkpoint(rotated,false) ||
        !reads_placement_checkpoint(scaled,false) || !reads_placement_checkpoint(decorative,false)) return false;
    auto proxy=placed;
    proxy.static_instances.back().collision_box=StaticCollisionBox{{0.F,1.F,0.F},{.25F,.5F,1.F}};
    if (!reads_placement_checkpoint(proxy,false)) return false;
    auto proxy_path=path;
    proxy_path+=".proxy";
    {
        WorldKernel proxy_author;
        if (!proxy_author.Start(proxy) || !proxy_author.Save(proxy_path)) return false;
    }
    auto resized=proxy;
    resized.static_instances.back().collision_box->half_extents[0]=.75F;
    auto offset=proxy;
    offset.static_instances.back().collision_box->center[0]=.5F;
    const auto accepts_proxy=[&](const NativeProject& candidate,bool expected) {
        WorldKernel reader;
        return reader.Start(candidate) && reader.Load(proxy_path)==expected;
    };
    if (!accepts_proxy(proxy,true) || !accepts_proxy(resized,false) || !accepts_proxy(offset,false)) return false;
    std::cout << "Static translation, yaw and scale invalidate the checkpoint; unchanged and recolored layouts restore.\n";
    return true;
}

bool VerifyDoorlessWorldSave(const NativeProject& project, const std::filesystem::path& path)
{
    const json snapshot{{"op","snapshot"}};
    json expected;
    {
        WorldKernel first;
        if (!first.Start(project) || !VerifyDoorlessWorldKernel(first,project)) return false;
        expected=first.Request(snapshot);
        if (!IsOk(expected) || !first.Save(path)) return false;
    }
    WorldKernel restarted;
    if (!restarted.Start(project) || !restarted.Load(path) || restarted.Request(snapshot)!=expected)
        return false;
    auto changed=project;
    if (!changed.static_instances.empty()) changed.static_instances.front().position[0]+=1.F;
    else changed.scene_runtime_sha256 += ".different";
    WorldKernel different;
    if (!different.Start(changed)) return false;
    const auto before=different.Request(snapshot);
    return IsOk(before) && !different.Load(path) && different.Request(snapshot)==before;
}

std::filesystem::path WorldSavePath(const char* project_file)
{
    std::error_code error;
    const auto project = std::filesystem::canonical(std::filesystem::u8path(project_file), error);
    if (error)
    {
        return {};
    }
    const auto project_name = project.generic_u8string();
    const auto key = picosha2::hash256_hex_string(project_name.begin(), project_name.end());
    char* directory = SDL_GetPrefPath("FateEngine", "NativeRoom");
    if (directory == nullptr)
    {
        return {};
    }
    auto file = std::filesystem::u8path(directory) / (key + ".snapshot.json");
    SDL_free(directory);
    return file;
}
