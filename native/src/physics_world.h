#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceTable.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterTable.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterTable.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>

#include <optional>
#include <vector>

#include "door_pose.h"
#include "player_dimensions.h"
#include "player_checkpoint.h"

struct SceneGeometry;


struct PlayerMotion
{
    float world_x{}, world_z{};
    bool grounded{};
};

class PhysicsWorld
{
public:
    static constexpr double fixed_step = 1.0 / 60.0;

    PhysicsWorld();
    bool Advance(double frame_seconds);
    void AddCollisionProbe();
    bool ProbeReachedFloor() const;
    bool SetDoorPose(const DoorPose& pose, std::size_t door = 0);
    bool AddPlayer(const SceneGeometry& geometry, const std::array<float, 3>& spawn);
    void SetPlayerInput(float x, float z, bool jump);
    std::array<float, 3> PlayerFeet() const;
    PlayerCheckpoint CapturePlayerCheckpoint(float facing) const;
    void ApplyPlayerCheckpoint(const PlayerCheckpoint& state);
    PlayerMotion ReadPlayerMotion() const { return player_motion_; }
    float CameraBoomFraction(const std::array<float, 3>& focus, const std::array<float, 3>& boom) const;
    bool DoorBlocksPassage(const std::array<float, 3>& hinge, std::size_t door = 0) const;

private:
    struct JoltRegistration
    {
        JoltRegistration();
        ~JoltRegistration();
        JoltRegistration(const JoltRegistration&) = delete;
        JoltRegistration& operator=(const JoltRegistration&) = delete;
    };

    // Jolt types must remain registered until the physics system is destroyed.
    JoltRegistration registration_;
    JPH::BroadPhaseLayerInterfaceTable broad_phase_layers_{2, 2};
    JPH::ObjectLayerPairFilterTable collision_layers_{2};
    std::optional<JPH::ObjectVsBroadPhaseLayerFilterTable> broad_phase_filter_;
    JPH::TempAllocatorImpl scratch_{4 * 1024 * 1024};
    JPH::JobSystemSingleThreaded jobs_{JPH::cMaxPhysicsJobs};
    JPH::PhysicsSystem system_;
    void AdvancePlayer(float seconds);

    JPH::Ref<JPH::CharacterVirtual> player_;
    JPH::RVec3 player_spawn_ = JPH::RVec3::sZero();
    JPH::Vec3 player_input_ = JPH::Vec3::sZero();
    bool player_jump_ = false;
    PlayerMotion player_motion_;
    JPH::BodyID probe_sphere_;
    std::vector<JPH::BodyID> doors_;
    double accumulator_ = 0.0;
};
