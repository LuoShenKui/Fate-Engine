#pragma once
#include <cstdint>
#include "native_verified_physical_scene.h"
#include "native_local_draft_preview_source.h"
#include "native_actor_cpu_scheduler.h"
#include "player_camera.h"

// Bounded reviewed doorless or explicit basic-Door CPU session. Single exclusive game thread;
// no renderer, jump, checkpoints, editor, audio, staging or signing API.
class NativeVerifiedPhysicalCpuSession final
{
public:
    static std::unique_ptr<NativeVerifiedPhysicalCpuSession> Open(
        std::shared_ptr<const NativeVerifiedPhysicalScene> owner,std::string& error);
    static std::unique_ptr<NativeVerifiedPhysicalCpuSession> OpenBoundedDoorless(
        std::shared_ptr<const NativeVerifiedPhysicalScene> owner,std::string& error);
    // Separate opt-in for reviewed basic Door 0.1.1 initial locked/unlocked
    // state and closed collider only. No use/toggle, Trigger or action links.
    static std::unique_ptr<NativeVerifiedPhysicalCpuSession> OpenBasicDoor(
        std::shared_ptr<const NativeVerifiedPhysicalScene> owner,std::string& error);
    // Explicit third CPU mode: named basic Door requests only. Current
    // static reviewed renderer refuses even its initial closed frames.
    static std::unique_ptr<NativeVerifiedPhysicalCpuSession> OpenInteractiveBasicDoor(
        std::shared_ptr<const NativeVerifiedPhysicalScene> owner,std::string& error);
    bool QueuePlayerDoor(std::shared_ptr<const NativeCpuScenePresentation> expected,std::uint64_t sequence,
        std::string_view id,NativeActorCpuScheduler::DoorIntent intent,std::string& error);
    // Scene-driven selection only. Existing next-fixed-tick Rust/Jolt
    // authority remeasures distance and applies lock/range/collision rules.
    std::optional<NativeActorCpuScheduler::NearestDoorSelection> NearestPlayerDoor(
        const std::shared_ptr<const NativeCpuScenePresentation>& expected) const;
    std::optional<NativeActorCpuScheduler::NearestDoorSelection> QueueNearestPlayerDoor(
        const std::shared_ptr<const NativeCpuScenePresentation>& expected,std::uint64_t sequence,
        NativeActorCpuScheduler::DoorIntent intent,std::string& error);
    // Read actual Jolt body transforms against the latest authoritative
    // table (initial table before tick 1). No mutable physical-world access.
    bool BasicDoorCollidersMatch() const;
    ~NativeVerifiedPhysicalCpuSession();
    NativeVerifiedPhysicalCpuSession(const NativeVerifiedPhysicalCpuSession&)=delete;
    NativeVerifiedPhysicalCpuSession& operator=(const NativeVerifiedPhysicalCpuSession&)=delete;
    // Validate before input mutation. Pause freezes input/debt; failed
    // consumed ticks poison the session and preserve last complete publication.
    NativeActorCpuScheduler::UpdateResult Advance(double seconds,float x,float z,bool paused,std::string& error);
    // Read-only actual source camera + current completed physical world.
    // Never expose a mutable PhysicsWorld, even to the native Player host.
    PlayerCamera CreateReviewedCamera() const;
    std::optional<CameraPlacement> PlaceReviewedCamera(const PlayerCamera&,
        const std::shared_ptr<const NativeCpuScenePresentation>& expected) const;
    bool Poisoned() const;
    double FractionalTickDebt() const;
    std::shared_ptr<const NativeDoorTriggerWorldTable> InitialWorldTable() const;
    std::shared_ptr<const NativeCpuScenePresentation> LastCompleteScene() const;
    std::shared_ptr<const NativeActorCpuFrameCoordinator::PresentationSnapshot> LastCompleteSnapshot() const;
private:
    friend class NativeLocalDraftCpuPreview;
    std::int64_t LocalPreviewKernelPid() const;
    static std::unique_ptr<NativeVerifiedPhysicalCpuSession> OpenImpl(
        std::shared_ptr<const NativeVerifiedPhysicalScene> owner,bool basic_door,bool interactive,std::string& error,bool bounded=false,NativeLocalDraftPreviewSource::Ptr local={});
    struct Impl;
    explicit NativeVerifiedPhysicalCpuSession(std::unique_ptr<Impl>);
    const std::unique_ptr<Impl> impl_;
    bool nearest_paused_{}; // only new nearest queue gate; legacy explicit queue unchanged
};
