#pragma once

#include <json.hpp>
#include "player_checkpoint.h"

#include <filesystem>
#include <cstdint>
#include <array>
#include <span>
#include <string>
#include <string_view>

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
    // Up to four actual fixed-tick player-feet samples, in simulation order.
    nlohmann::json SampleTriggerZones(std::span<const std::array<float,3>> samples);
    bool Save(const std::filesystem::path& path, const PlayerCheckpoint* player = nullptr);
    // A requested player record must be present and valid before any world state is restored.
    bool Load(const std::filesystem::path& path, PlayerCheckpoint* player = nullptr);

private:
    friend class NativeVerifiedPhysicalCpuSession;
    friend struct NativeEditorPreviewStopControl; // Optional fixture only, value-only PID observation.
    // Private diagnostic only: no process handle or lifecycle control.
    std::int64_t LocalPreviewProcessId() const;
    SDL_Process* process_ = nullptr;
    bool channel_ok_ = false;
    std::string layout_identity_;
};

bool VerifyWorldKernel(WorldKernel& kernel, bool initially_locked);
bool VerifyDoorlessWorldKernel(WorldKernel& kernel, const NativeProject& project);

bool VerifyWorldSave(const NativeProject& project, const std::filesystem::path& path, bool initially_locked);

bool VerifyDoorlessWorldSave(const NativeProject& project, const std::filesystem::path& path);

std::filesystem::path WorldSavePath(const char* project_file);
