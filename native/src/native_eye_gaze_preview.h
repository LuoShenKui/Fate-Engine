#pragma once
#include "native_skinned_character.h"
#include <optional>
#include <string>
#include <vector>

// Unsigned read-only artist pose audition. Not a runtime gaze controller,
// signed rig admission, automatic role inference or world/physics state.
struct NativeEyeGazePreviewContract
{
    std::string head;
    struct Eye
    {
        std::string joint, surface_node;
        std::array<float,3> local_forward,local_up;
        float max_yaw_degrees{},max_pitch_degrees{};
    };
    std::array<Eye,2> eyes;
};
struct NativeEyeGazePreviewSample
{
    std::vector<CharacterMatrix> pose;
    // Actual clamped angles relative to the evaluated incoming eye basis.
    std::array<std::array<float,2>,2> yaw_pitch_degrees{};
};
std::optional<NativeEyeGazePreviewSample> PreviewExplicitEyeGaze(
    const SkinnedCharacter& rig,std::span<const CharacterMatrix> evaluated_pose,
    const NativeEyeGazePreviewContract& authored,
    std::optional<std::array<float,3>> model_target,std::string& error);
