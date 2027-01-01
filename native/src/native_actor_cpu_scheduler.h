#pragma once
#include "native_actor_cpu_frame_coordinator.h"
#include "world_kernel.h"
#include "native_cpu_scene_presentation.h"

// Explicit single-thread CPU bridge, not native session or signed multi-actor
// admission. Project/physics/coordinator are exclusive borrowed owners and
// outlive this object. This bridge owns its Rust child and game-time debt.
// No external physics advance/checkpoint, world mutation or renderer callback.
// CPU event receipts only: configured Door audio is unsupported and no GPU,
// audio, editor, save or final garment-surface publication is executed.
class NativeActorCpuScheduler
{
public:
    using DoorIntent=NativeInteractiveDoorTickOutcome::Intent;
    using DoorOutcome=NativeInteractiveDoorTickOutcome::Outcome;
    struct NearestDoorSelection {
        std::string id;std::size_t recipe_index{};float distance_m{};
    };
    struct PlayerDoorOutcome {
        std::uint64_t sequence{};
        std::string id;
        std::size_t door{};
        DoorIntent intent{};
        DoorOutcome outcome{};
        float distance_m{};
        nlohmann::json rust_reply; // null for explicit host-only refusal/no-op
    };
    struct TickEvents {
        std::uint64_t tick{};
        nlohmann::json edges,actions; // exact Rust replies for this committed tick
        std::shared_ptr<const NativeCpuScenePresentation> scene; // full actual tick, even when render skips
        std::shared_ptr<const NativeActorCpuFrameCoordinator::PresentationSnapshot> snapshot; // local preview only, exact completed fixed input
        std::optional<PlayerDoorOutcome> player_door; // separate from Trigger edges/actions
    };
    struct UpdateResult {
        bool ok{};
        // Events only from successful complete ticks; if a later tick fails,
        // these earlier committed effects remain real. No replay on retry.
        std::vector<TickEvents> completed;
    };
    NativeActorCpuScheduler(const NativeProject& project,PhysicsWorld& physics,
        NativeActorCpuFrameCoordinator& coordinator,bool capture_technical_scene=false)
        :project_(project),physics_(physics),coordinator_(coordinator),capture_technical_scene_(capture_technical_scene){}
    NativeActorCpuScheduler(const NativeActorCpuScheduler&)=delete;
    NativeActorCpuScheduler& operator=(const NativeActorCpuScheduler&)=delete;
    bool Initialize(std::string& error);
    // Pause freezes fractional debt. Incoming delta is clamped to four
    // ticks, dropping excess, with at most four steps per call. Hitstop is
    // deliberately unsupported (the old actor-specific policy stays intact).
    // Invalid delta/hitstop requests reject without changing any owner.
    UpdateResult Advance(double seconds,bool paused,bool hitstop,std::string& error);
    bool Poisoned()const{return poisoned_;}
    double FractionalTickDebt()const{return debt_;}
    const std::optional<NativeActorCpuFrameCoordinator::FrameReceipt>& LastFrame()const{return last_;}
    std::shared_ptr<const NativeActorCpuFrameCoordinator::PresentationSnapshot> LastCompleteSnapshot()const
    {return last_?last_->snapshot:nullptr;}
    // Tick zero has a verified world table but no actor scene frame.
    std::shared_ptr<const NativeDoorTriggerWorldTable> InitialWorldTable()const{return initial_world_;}
    std::shared_ptr<const NativeCpuScenePresentation> LastCompleteScene()const{return scene_;}
private:
    friend class NativeVerifiedPhysicalCpuSession;
    struct PendingDoor {std::uint64_t sequence;std::size_t door;DoorIntent intent;};
    std::optional<NearestDoorSelection> NearestPlayerDoor(const std::shared_ptr<const NativeCpuScenePresentation>&)const;
    bool QueuePlayerDoor(std::shared_ptr<const NativeCpuScenePresentation>,std::uint64_t,std::string_view,DoorIntent,std::string&);
    bool ApplyPlayerDoor(const PendingDoor&,const std::array<float,3>&,TickEvents&,std::string&);
    bool Sample(const std::array<float,3>& feet,unsigned sample,TickEvents& events);
    std::shared_ptr<const NativeDoorTriggerWorldTable> ReadWorldTable(const TickEvents* events);
    const NativeProject& project_;
    PhysicsWorld& physics_;
    NativeActorCpuFrameCoordinator& coordinator_;
    WorldKernel kernel_;
    std::vector<const ProjectBrick*> doors_;
    std::map<std::string,const NativeTriggerZone*> triggers_;
    const bool capture_technical_scene_;
    std::shared_ptr<const NativeTechnicalSceneOwner> technical_owner_;
    std::shared_ptr<const NativeVerifiedPhysicalScene> verified_owner_;
    std::shared_ptr<const NativeLocalDraftPreviewSource> local_draft_owner_;
    bool has_actions_{},initialized_{},poisoned_{},interactive_basic_door_{};
    std::uint64_t last_door_sequence_{};
    std::optional<PendingDoor> pending_door_;
    double debt_{};
    std::uint64_t actor_revision_{};
    std::optional<NativeActorCpuFrameCoordinator::FrameReceipt> last_;
    std::shared_ptr<const NativeDoorTriggerWorldTable> initial_world_;
    std::shared_ptr<const NativeCpuScenePresentation> scene_;
    nlohmann::json initial_trigger_configs_;
};
