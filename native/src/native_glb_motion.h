#pragma once

#include "native_character_motion.h"

#include <filesystem>
#include <string_view>

// Convert one explicitly selected clip from an embedded GLB with matching
// rest transforms and hierarchy. Does not write or bind a project asset.
std::optional<CharacterMotionClip> ReadSameRigGlbMotion(std::string_view bytes,
    std::size_t clip_index, const SkinnedCharacter& rig, std::string& error);

// Immutable source snapshot: indices and names refer to the exact bytes that
// will be converted, even if the original file changes after inspection.
class NativeGlbMotionSource
{
public:
    static std::optional<NativeGlbMotionSource> Open(const std::filesystem::path& file, std::string& error);
    const std::vector<std::string>& ClipNames() const { return clips_; }
    const std::string& Sha256() const { return sha256_; }
    // Read-only decode of the very same immutable source that Stage uses.
    std::optional<CharacterMotionClip> ReadClip(std::size_t clip_index,const SkinnedCharacter& rig,std::string& error) const;
    std::optional<std::filesystem::path> Stage(const std::filesystem::path& project_root,
        std::size_t clip_index, const SkinnedCharacter& rig, std::string& error) const;

private:
    std::string bytes_,sha256_;
    std::vector<std::string> clips_;
};

// Stage one selected clip as existing v1 motion JSON. The returned path is
// project-relative; no Project or Recipe binding is changed.
std::optional<std::filesystem::path> StageSameRigMotionAsset(
    const std::filesystem::path& project_root, const std::filesystem::path& glb,
    std::size_t clip_index, const SkinnedCharacter& rig, std::string& error);
