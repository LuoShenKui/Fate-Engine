#pragma once

#include "scene_geometry.h"
#include "anime_ramp.h"
#include "door_use_feedback.h"
#include "native_skinned_character.h"
#include "native_character_motion.h"

#include <array>
#include <filesystem>
#include <memory>

struct ProjectBrick
{
    std::string id;
    std::string version;
    std::optional<bool> locked;
    std::array<float, 3> position{};
};

struct NativeProject
{
    std::string recipe_id;
    std::string asset_id;
    std::string scene_runtime_sha256;
    std::string recipe_sha256;
    std::optional<std::array<float, 3>> player_spawn;
    std::optional<AnimeRampProfile> anime_ramp;
    std::vector<NativeFidelityProfile> fidelity_profiles;
    std::optional<std::size_t> active_fidelity;
    const NativeFidelityProfile* SelectedFidelity() const;
    std::vector<ProjectBrick> bricks;
    std::optional<DoorUseFeedbackStyle> door_use_feedback;
    SceneGeometry geometry;
    std::shared_ptr<const SkinnedCharacter> character;
    std::shared_ptr<const CharacterMotionClip> character_motion;
    std::shared_ptr<const CharacterLocomotion> character_locomotion;
    bool character_binds_player = false;
    std::array<float, 3> character_position{};
    std::optional<std::array<float,3>> character_route_goal;
    std::string character_runtime_sha256;
    std::string character_material_sha256;
    std::string character_motion_sha256;
};

class NativeProjectFileAccess;

struct NativeProjectSource
{
    std::filesystem::path project_path;
    std::string project_bytes;
    std::filesystem::path recipe_path;
    std::string recipe_bytes;
};

// Optional exact source revisions for editor saves. Populated only on success.
std::optional<NativeProject> LoadNativeProject(const char* path, std::string& error,
    NativeProjectSource* source = nullptr);


// Use the original decoder while recording which packaged paths and bytes it consumes.
std::optional<NativeProject> LoadNativeProjectWithFileAccess(const char* path,std::string& error,
    NativeProjectFileAccess& file_access);
