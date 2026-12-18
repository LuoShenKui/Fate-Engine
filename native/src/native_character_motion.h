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
enum class CharacterMotionState { Idle, Moving, Airborne };
struct CharacterLocomotion
{
    std::array<CharacterMotionClip, 3> clips; // idle, moving, airborne
    float move_speed_mps;
    float blend_seconds;
};

class NativeCharacterMotion
{
public:
    NativeCharacterMotion();
    ~NativeCharacterMotion();
    NativeCharacterMotion(const NativeCharacterMotion&) = delete;
    NativeCharacterMotion& operator=(const NativeCharacterMotion&) = delete;
    bool Initialize(const SkinnedCharacter& character, const CharacterMotionClip& clip);
    bool InitializeLocomotion(const SkinnedCharacter& character, const CharacterLocomotion& locomotion);
    bool SampleLoop(float seconds);
    bool AdvanceLocomotion(float dt, float speed, bool grounded);
    CharacterMotionState State() const;
    std::array<float, 3> BlendWeights() const;
    std::span<const CharacterMatrix> WorldPose() const;
private:
    bool InitializeClips(const SkinnedCharacter& character, std::span<const CharacterMotionClip> clips);
    bool CopyWorldPose();
    struct Backend;
    std::unique_ptr<Backend> backend_;
};
