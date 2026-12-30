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
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "door_pose.h"
#include "player_dimensions.h"
#include "player_checkpoint.h"
#include "navigation_follower.h"
#include "native_sprint_burst.h"
#include "native_player_turn_drive.h"
#include "native_practice_contact.h"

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
    // Optional measured player feet once per completed fixed step (maximum
    // four, including catch-up). Only gameplay trigger host requests samples.
    bool Advance(double frame_seconds,std::vector<std::array<float,3>>* player_tick_samples);
    // Opt in only for bound gameplay actions. Called on the game thread after
    // Jolt completed the fixed update and before another substep. A false
    // callback stops catch-up; the completed substep is still consumed.
    using PlayerTickAction = std::function<bool(const std::array<float,3>& feet,unsigned sample)>;
    bool AdvanceWithPlayerTickAction(double frame_seconds,const PlayerTickAction& action);
    void AddCollisionProbe();
    bool ProbeReachedFloor() const;
    bool SetDoorPose(const DoorPose& pose, std::size_t door = 0);
    bool AddPlayer(const SceneGeometry& geometry, const std::array<float, 3>& spawn);
    // The existing physics world holds exactly one routed capsule. Its
    // owner key is captured once and cannot be reassigned by a second actor.
    bool AddNavigator(std::string_view actor_id,const SceneGeometry& geometry,const NavigationMesh& mesh,
        const std::array<float,3>& start,const std::array<float,3>& goal,bool avoid_stationary_player=false);
    struct NavigatorSnapshot
    {
        std::array<float,3> feet;
        PlayerMotion motion;
        bool arrived;
        std::uint64_t detours;
    };
    // Actor-facing publication consumes one coherent measured snapshot, not
    // an implicit role lookup. Unknown or absent owners return no data.
    std::optional<NavigatorSnapshot> ReadNavigator(std::string_view actor_id) const;
    // Physical camera-peer/contact compatibility and role-level test probes.
    // Never use these scalar reads to publish a particular actor's pose.
    std::array<float,3> NavigatorFeet() const;
    bool NavigatorArrived() const { return navigator_route_.Arrived(); }
    std::uint64_t NavigatorDetours() const {return navigator_detours_;}
    void SetPlayerInput(float x, float z, bool jump);
    bool ConfigurePlayerMoveSpeed(float meters_per_second);
    bool ConfigurePlayerTurnDrive(NativePlayerTurnDriveProfile profile,float initial_world_yaw);
    std::optional<NativePlayerTurnDriveSample> ReadPlayerTurnDrive() const
    { return player_turn_drive_ ? std::optional{player_turn_drive_->Sample()} : std::nullopt; }
    void ResetPlayerTurnDrive(float world_yaw){if(player_turn_drive_)player_turn_drive_->Reset(world_yaw);}
    bool ConfigurePlayerSprint(const NativeSprintProfile& profile) { return player_ && player_sprint_.Configure(profile); }
    bool PlayerSprintApplied() const { return player_sprint_applied_; }
    void RequestPlayerSprint() { player_sprint_.Request(); }
    bool ConfigurePracticeTarget(const NativePracticeTarget& target);
    void RequestPracticeContact();
    std::optional<NativePracticeImpact> TakePracticeImpact();
    std::uint64_t PlayerSprintSequence() const { return player_sprint_sequence_; }
    std::array<float, 3> PlayerFeet() const;
    PlayerCheckpoint CapturePlayerCheckpoint(float facing) const;
    void ApplyPlayerCheckpoint(const PlayerCheckpoint& state);
    PlayerMotion ReadPlayerMotion() const { return player_motion_; }
    struct PlayerPresentationSnapshot
    {
        std::array<float,3> feet;
        PlayerMotion motion;
        bool sprint_applied;
        std::uint64_t sprint_sequence;
        std::optional<NativePlayerTurnDriveSample> turn_drive;
    };
    // The current one-player controller may only drive the fixed primary
    // actor. A camera-only player is not automatically bound by this read.
    std::optional<PlayerPresentationSnapshot> ReadPlayerPresentation(std::string_view actor_id) const
    {
        if(actor_id!="primary"||!player_)return std::nullopt;
        return PlayerPresentationSnapshot{PlayerFeet(),ReadPlayerMotion(),PlayerSprintApplied(),
            PlayerSprintSequence(),ReadPlayerTurnDrive()};
    }
    float CameraBoomFraction(const std::array<float, 3>& focus, const std::array<float, 3>& boom) const;
    float CameraPeerFraction(const std::array<float,3>& focus,const std::array<float,3>& boom) const;
    bool HasCameraPeer() const { return player_ && navigator_; }
    bool DoorBlocksPassage(const std::array<float, 3>& hinge, std::size_t door = 0) const;
    // Read actual static upward surface beneath a presented world point;
    // no guessed capsule-feet padding, no mutation or contact refresh.
    struct GroundSurface {float y;std::array<float,3> normal;};
    std::optional<GroundSurface> ReadGroundSurfaceAt(const std::array<float,3>& world_point) const;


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
    bool AdvanceImpl(double frame_seconds,std::vector<std::array<float,3>>* player_tick_samples,
        const PlayerTickAction* action);
    bool advancing_=false;
    bool action_callback_active_=false,action_colliders_changed_=false;
    bool AdvancePlayer(float seconds);
    void AdvanceNavigator(float seconds);
    bool LoadStaticRoom(const SceneGeometry& geometry);
    JPH::Ref<JPH::CharacterVirtual> MakeCapsule(const JPH::RVec3& position);
    void BindCharacterPair();
    JPH::CharacterVsCharacterCollisionSimple character_pair_;
    // Two agents block one another without imposing the other agent's
    // desired velocity. Gameplay pushes require an explicit action later.
    struct CharacterPairContact : JPH::CharacterContactListener
    {
        void OnCharacterContactAdded(const JPH::CharacterVirtual*, const JPH::CharacterContact&,JPH::CharacterContactSettings& settings) override
        {settings.mCanPushCharacter=false;}
        void OnCharacterContactPersisted(const JPH::CharacterVirtual*, const JPH::CharacterContact&,JPH::CharacterContactSettings& settings) override
        {settings.mCanPushCharacter=false;}
    } character_pair_contact_;
    bool static_room_loaded_ = false;
    NavigationFollower navigator_route_;
    // AddNavigator's caller owns the baked mesh for the lifetime of
    // navigation updates. Never used after the last simulation step.
    const NavigationMesh* navigator_mesh_{};
    bool navigator_avoids_stationary_player_{};
    unsigned navigator_blocked_ticks_{},navigator_detour_cooldown_{};
    std::uint64_t navigator_detours_{};

    JPH::Ref<JPH::CharacterVirtual> navigator_;
    std::string navigator_actor_id_;
    PlayerMotion navigator_motion_;


    JPH::Ref<JPH::CharacterVirtual> player_;
    JPH::RVec3 player_spawn_ = JPH::RVec3::sZero();
    JPH::Vec3 player_input_ = JPH::Vec3::sZero();
    bool player_jump_ = false;
    float player_move_speed_mps_=2.2F;
    std::optional<NativePlayerTurnDrive> player_turn_drive_;
    NativeSprintBurst player_sprint_;
    bool player_sprint_applied_{};
    std::uint64_t player_sprint_sequence_{};
    PlayerMotion player_motion_;
    std::optional<NativePracticeTarget> practice_target_;
    std::optional<NativePracticeImpact> practice_impact_;
    NativePracticeContact practice_contact_;
    std::uint64_t simulation_tick_{};
    bool practice_requested_{};
    std::array<float,2> practice_heading_{0.F,1.F};
    void AdvancePracticeContact();
    void ResetPracticeContact();
    JPH::BodyID probe_sphere_;
    std::vector<JPH::BodyID> doors_;
    double accumulator_ = 0.0;
};

bool VerifyNavigatorDoorCollision(const SceneGeometry& geometry);
