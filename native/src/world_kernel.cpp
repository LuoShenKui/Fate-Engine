#include "world_kernel.h"

#include "app_paths.h"
#include "native_project.h"

#include <SDL3/SDL.h>
#include <picosha2.h>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <string_view>
#include <string>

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
    const auto canonical_layout = json{{"schema","fate.world.door-layout.v1"},{"recipe",project.recipe_id},
        {"asset",project.asset_id},{"spawn",project.player_spawn ? json(*project.player_spawn) : json(nullptr)},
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

bool WorldKernel::Save(const std::filesystem::path& path)
{
    if (path.empty() || layout_identity_.empty()) return false;
    const auto response = Request({{"op", "snapshot"}});
    if (!IsOk(response))
    {
        return false;
    }
    auto pending = path;
    pending += "." + std::to_string(SDL_GetPerformanceCounter()) + ".pending";
    std::ofstream file(pending, std::ios::binary);
    const json record{{"format","fate.native.world-save.v1"},{"layout_sha256",layout_identity_},
        {"snapshot",response.at("snapshot")}};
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

bool WorldKernel::Load(const std::filesystem::path& path)
{
    std::error_code io_error;
    if (layout_identity_.empty() || path.empty() ||
        std::filesystem::file_size(path,io_error) > 1024U*1024U || io_error) return false;
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    const auto record = json::parse(file, nullptr, false);
    if (!record.is_object()) return false;
    const auto format = record.find("format"), layout = record.find("layout_sha256"), body = record.find("snapshot");
    if (format == record.end() || *format != "fate.native.world-save.v1" ||
        layout == record.end() || *layout != layout_identity_ || body == record.end() || !body->is_object())
    {
        std::cerr << "World save is not from this native Recipe layout. It was not applied.\n";
        return false;
    }
    return IsOk(Request({{"op", "restore"}, {"snapshot", *body}}));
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
    std::cout << "Same-length but changed layout was rejected without mutating the world.\n";
    return true;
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
