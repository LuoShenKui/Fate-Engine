#include "world_kernel.h"

#include "app_paths.h"
#include "native_project.h"
#include "physics_world.h"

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
    const auto canonical_layout = json{{"schema","fate.world.door-layout.v2"},{"recipe",project.recipe_id},
        {"asset",project.asset_id},{"scene_runtime_sha256",project.scene_runtime_sha256},{"spawn",project.player_spawn ? json(*project.player_spawn) : json(nullptr)},
        {"doors",std::move(layout_doors)}}.dump();
    const auto reply = Request({{"op", "initialize"}, {"recipe", project.recipe_id}, {"doors", doors}});
    if (!IsOk(reply))
    {
        std::cerr << "World Kernel initialization failed: " << reply.dump() << '\n';
        return false;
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
    return VerifyPlayerCheckpoint(project,path,initially_locked);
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
