#pragma once
#include "native_actor_frame_inputs.h"
#include "native_actor_simulation_registry.h"
#include "native_actor_physical_presentation.h"

// Explicit bounded CPU integration path for the supported legacy physical
// locomotion profile. Not the default session, signed actor admission,
// renderer or final garment surface resolver. All owners are borrowed,
// exclusive to this single game-thread coordinator, and outlive it.
class NativeActorCpuFrameCoordinator
{
public:
    using ActorReceipt=NativeActorPhysicalPresentation::ActorReceipt;
    using OwnerSet=NativeActorPhysicalPresentation::OwnerSet;
    using OwnedExpression=NativeActorPhysicalPresentation::OwnedExpression;
    using ActorPresentation=NativeActorPhysicalPresentation::ActorPresentation;
    struct PresentationSnapshot {
        NativeActorFrameInputs inputs;
        std::shared_ptr<const NativeActorPhysicalPresentation> physical;
    };
    // Complete CPU actor-only presentation. Door/world state and queued
    // events remain separate work: do not treat this as a whole-scene frame.
    struct FrameReceipt {
        std::uint64_t tick{};
        NativeActorFrameInputs inputs;
        std::vector<ActorReceipt> actors; // stable ID order
        std::shared_ptr<const PresentationSnapshot> snapshot;
    };
    NativeActorCpuFrameCoordinator(const NativeProject& project,PhysicsWorld& physics,
        NativeActorMotionRegistry& motion,NativeActorSimulationRegistry& simulations)
        :project_(project),physics_(physics),motion_(motion),simulations_(simulations){}
    NativeActorCpuFrameCoordinator(const NativeActorCpuFrameCoordinator&)=delete;
    NativeActorCpuFrameCoordinator& operator=(const NativeActorCpuFrameCoordinator&)=delete;
    bool Initialize(std::string& error);
    // Optional read-only diagnostic observation after each internally prepared
    // actor, before any display commit. It never supplies a simulation step,
    // order, pose, control or state. Throwing poisons the frame just like any
    // other mid-prepare failure; production callers omit it. This trusted
    // single-thread observer must not mutate owners via captured references;
    // const parameters are not a concurrency or reentrancy guarantee.
    using ObservePrepared=std::function<void(std::string_view,const NativeActorMotionRegistry&,
        const NativeActorSimulationRegistry&)>;
    std::optional<FrameReceipt> Advance(std::string& error,const ObservePrepared& observe={});
    bool ReadyForScheduler(const NativeProject& project,const PhysicsWorld& physics)const
    {return initialized_&&!poisoned_&&published_tick_==0&& &project==&project_&& &physics==&physics_;}
    bool Poisoned()const{return poisoned_;}
    std::uint64_t PublishedTick()const{return published_tick_;}
    std::shared_ptr<const PresentationSnapshot> LastCompleteSnapshot()const{return latest_;}
private:
    bool ValidateBindings(std::string& error)const;
    const NativeProject& project_;
    PhysicsWorld& physics_;
    NativeActorMotionRegistry& motion_;
    NativeActorSimulationRegistry& simulations_;
    bool initialized_{},poisoned_{};
    std::uint64_t published_tick_{};
    std::shared_ptr<const OwnerSet> sealed_;
    std::shared_ptr<const PresentationSnapshot> latest_;
    std::array<NativeSupportSkin,2> primary_support_;
    std::vector<CharacterMatrix> primary_base_;
    std::optional<CharacterWalkPoseSample> primary_shown_;
    std::array<float,3> previous_primary_{};
    float previous_yaw_{},unexposed_{};
};
