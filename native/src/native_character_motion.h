#pragma once

#include "native_skinned_character.h"
#include "native_turn_step.h"

#include <memory>
#include <optional>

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
// Explicit standalone-only source-preserving sampler; legacy remains compressed.
enum class NativeClipSamplingMode { Compressed, AuthoredPrecision };
enum class CharacterMotionState { Idle, Moving, Airborne, Sprinting };
// One authoritative motion-state policy shared with presentation-rate
// selection. World motion remains read-only and is never inferred from pose.
inline CharacterMotionState SelectCharacterMotionState(CharacterMotionState previous,float speed,
    bool grounded,bool sprint_active,bool has_sprint)
{
    return !grounded ? CharacterMotionState::Airborne :
        sprint_active && has_sprint ? CharacterMotionState::Sprinting :
        speed >= ((previous == CharacterMotionState::Moving || previous == CharacterMotionState::Sprinting) ? 0.08F : 0.16F) ?
        CharacterMotionState::Moving : CharacterMotionState::Idle;
}
struct CharacterWalkPoseSample
{
    float phase;
    float weight;
    CharacterMotionState state;
};
struct CharacterAirPoseSample
{
    float phase;
    float weight;
    CharacterMotionState state;
};
// Optional presentation-only response for ordinary start/stop. Other
// transitions retain the authored default, even if they interrupt a fade.
struct CharacterLocomotionTransitionBlend
{
    std::optional<float> idle_to_move_seconds, move_to_idle_seconds;
    // Normalized entry phase, only when Idle transitions to ordinary Move.
    // Unset preserves the existing playhead; zero explicitly restarts.
    std::optional<float> idle_to_move_phase;
    bool operator==(const CharacterLocomotionTransitionBlend&) const = default;
};
bool ValidLocomotionTransitionBlend(const CharacterLocomotionTransitionBlend& blend);

struct CharacterLocomotion
{
    std::array<CharacterMotionClip, 3> clips; // idle, moving, airborne
    float move_speed_mps;
    float blend_seconds;
    std::optional<CharacterMotionClip> sprint_clip;
    std::optional<std::array<CharacterMotionClip,2>> turn_steps; // signed positive/negative world yaw steps
    // Optional distance covered by one authored visual walk cycle, in world meters.
    // Never feeds Jolt, controller speed, transitions or action clocks.
    std::optional<float> walk_cycle_meters{};
    // Optional periodic authored model-space height; only the Move layer
    // uses this. It never changes Jolt's capsule, camera, or gameplay root.
    std::vector<std::array<float,2>> move_visual_root_y_curve;
    // Versioned reviewed Move lateral curve, in character model +X meters.
    // The signed Project loader binds it to the exact Move digest and both
    // rolling sole contracts. Never a gameplay/world displacement.
    std::vector<std::array<float,2>> reviewed_move_visual_root_x_curve;
    // Optional one-shot Air presentation: restart on takeoff, clamp, hold on landing blend.
    // Off by default for existing projects. It never feeds gameplay/physics.
    bool air_one_shot=false;
    CharacterLocomotionTransitionBlend transition_blend{};
    static constexpr float min_walk_cycle_meters=.25F;
    static constexpr float max_walk_cycle_meters=8.F;
    static constexpr float max_walk_cycles_per_second=3.F;
};

bool ValidMoveVisualRootYCurve(std::span<const std::array<float,2>> keys);
bool ValidReviewedMoveVisualRootXCurve(std::span<const std::array<float,2>> keys,
    std::span<const std::array<float,2>> height_keys);
float SampleMoveVisualRootYCurve(std::span<const std::array<float,2>> keys,float phase);

class NativeGenericFeatureComposition;
class NativeSceneFeatureMotionPlayer;

class NativeCharacterMotion
{
public:
    NativeCharacterMotion();
    ~NativeCharacterMotion();
    NativeCharacterMotion(const NativeCharacterMotion&) = delete;
    NativeCharacterMotion& operator=(const NativeCharacterMotion&) = delete;
    bool Initialize(const SkinnedCharacter& character, const CharacterMotionClip& clip);
    // No Project/locomotion/cloth admission. Bounded source tracks are
    // validated once and sampled without compression only by explicit request.
    bool Initialize(const SkinnedCharacter& character, const CharacterMotionClip& clip,NativeClipSamplingMode mode);
    bool InitializeLocomotion(const SkinnedCharacter& character, const CharacterLocomotion& locomotion);
    bool SampleLoop(float seconds);
    bool AdvanceLocomotion(float dt, float speed, bool grounded, bool sprint_active = false,
        NativeTurnStepSample turn_step={});
    CharacterMotionState State() const;
    std::array<float, 4> BlendWeights() const;
    float ActiveBlendSeconds() const;
    std::span<const CharacterMatrix> WorldPose() const;
    // Matches WorldPose(), not the render cadence. Copy this with the pose
    // when publishing at a reduced rate; do not pair it with an older pose.
    std::optional<CharacterWalkPoseSample> WalkPoseSample() const;
    std::optional<CharacterAirPoseSample> AirPoseSample() const;
private:
    friend class NativeGenericFeatureComposition;
    friend class NativeSceneFeatureMotionPlayer;
    bool InitializeFeatureComposition(const SkinnedCharacter&,std::span<const CharacterMotionClip>);
    bool SampleFeatureComposition(std::span<const float>);
    bool InitializeClips(const SkinnedCharacter& character, std::span<const CharacterMotionClip> clips,
        const std::array<CharacterMotionClip,2>* turns=nullptr,NativeClipSamplingMode mode=NativeClipSamplingMode::Compressed);
    bool CopyWorldPose();
    struct Backend;
    std::unique_ptr<Backend> backend_;
};
