#include "world_kernel.h"

#include "app_paths.h"
#include "native_project.h"

#include <SDL3/SDL.h>
#include <picosha2.h>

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
    for (const auto& brick : project.bricks)
    {
        if (brick.locked.has_value())
        {
            doors.push_back(*brick.locked);
        }
    }
    const auto reply = Request({{"op", "initialize"}, {"recipe", project.recipe_id}, {"doors", doors}});
    if (!IsOk(reply))
    {
        std::cerr << "World Kernel initialization failed: " << reply.dump() << '\n';
        return false;
    }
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
    const auto response = Request({{"op", "snapshot"}});
    if (path.empty() || !IsOk(response))
    {
        return false;
    }
    auto pending = path;
    pending += "." + std::to_string(SDL_GetPerformanceCounter()) + ".pending";
    std::ofstream file(pending, std::ios::binary);
    file << response.at("snapshot").dump(2) << '\n';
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
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        return false;
    }
    const auto snapshot = json::parse(file, nullptr, false);
    return snapshot.is_object() && IsOk(Request({{"op", "restore"}, {"snapshot", snapshot}}));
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
    return restored == expected;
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
