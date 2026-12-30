#pragma once
#include "native_character_motion.h"
#include <filesystem>
#include <optional>
#include <string>

// Editor-only read-only unsigned Motion v1 snapshot. Never stages or binds
// an asset, never owns player/controller/physics or writes a Project.
struct NativeMotionAudition
{
    CharacterMotionClip clip;
    std::string source_name;
    // Canonical path at read time; not a claim that the on-disk file is unchanged.
    std::string source_path_utf8;
    std::string sha256;
    static std::optional<NativeMotionAudition> Open(const std::filesystem::path& project_folder,
        const std::filesystem::path& explicit_file,const SkinnedCharacter& rig,std::string& error);
    static float SecondsAtPhase(float phase,float duration);
};
