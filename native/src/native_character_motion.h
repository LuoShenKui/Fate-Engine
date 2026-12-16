#pragma once

#include "native_skinned_character.h"

#include <memory>

struct CharacterRotationKey
{
    float time_seconds;
    std::array<float, 4> local_rotation_xyzw;
};
struct CharacterRotationTrack
{
    std::uint32_t node;
    std::vector<CharacterRotationKey> keys;
};
struct CharacterMotionClip
{
    float duration_seconds;
    std::vector<CharacterRotationTrack> tracks;
};

// Convert native imported nodes to the existing ozz runtime, retaining the
// glTF node mapping needed to feed the renderer's skin matrices.
class NativeCharacterMotion
{
public:
    NativeCharacterMotion();
    ~NativeCharacterMotion();
    NativeCharacterMotion(const NativeCharacterMotion&) = delete;
    NativeCharacterMotion& operator=(const NativeCharacterMotion&) = delete;
    bool Initialize(const SkinnedCharacter& character, const CharacterMotionClip& clip);
    bool SampleLoop(float seconds);
    std::span<const CharacterMatrix> WorldPose() const;
private:
    struct Backend;
    std::unique_ptr<Backend> backend_;
};
