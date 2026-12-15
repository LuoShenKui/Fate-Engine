#pragma once

#include <json.hpp>

#include <filesystem>

struct SDL_Process;
struct NativeProject;

class WorldKernel
{
public:
    WorldKernel() = default;
    ~WorldKernel();
    WorldKernel(const WorldKernel&) = delete;
    WorldKernel& operator=(const WorldKernel&) = delete;

    bool Start(const NativeProject& project);
    nlohmann::json Request(const nlohmann::json& message);
    bool Save(const std::filesystem::path& path);
    bool Load(const std::filesystem::path& path);

private:
    SDL_Process* process_ = nullptr;
    bool channel_ok_ = false;
};

bool VerifyWorldKernel(WorldKernel& kernel, bool initially_locked);

bool VerifyWorldSave(const NativeProject& project, const std::filesystem::path& path, bool initially_locked);

std::filesystem::path WorldSavePath(const char* project_file);
