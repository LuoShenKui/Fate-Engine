#pragma once
#include "native_project.h"
#include <array>
#include <memory>

class SceneRenderer;
class PhysicsWorld;

// Editor-only diagnostic, no dependency or capture path in the shipping
// player. Reads the actual final CharacterGpu pose and renderer model.
class NativeReviewedSoleTrace
{
public:
    static constexpr const char* environment="FATE_NATIVE_QA_REVIEWED_SOLE_TRACE";
    struct FrameInput
    {
        unsigned frame{};
        std::optional<CharacterWalkPoseSample> live,shown;
        CharacterMotionState motion_state{};
        float display_dt{},speed{};
        bool grounded{},sprint_applied{},turn_step_active{},hitstop{},discontinuity{},
            support_evaluated{},eligible{},published{};
        std::array<bool,2> applied{};
        std::array<float,3> actor_feet{};
    };
    NativeReviewedSoleTrace(const NativeProject& project,const NativeProjectSource& source);
    ~NativeReviewedSoleTrace();
    bool Capture(const SceneRenderer& renderer,const PhysicsWorld& physics,const FrameInput& frame) noexcept;
    bool Finish(unsigned submitted_frames) noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
