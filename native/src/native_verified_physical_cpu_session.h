#pragma once
#include "native_verified_physical_scene.h"
#include "native_actor_cpu_scheduler.h"

// Bounded reviewed doorless CPU session only. Single exclusive game thread;
// no renderer, jump, checkpoints, editor, audio, staging or signing API.
class NativeVerifiedPhysicalCpuSession final
{
public:
    static std::unique_ptr<NativeVerifiedPhysicalCpuSession> Open(
        std::shared_ptr<const NativeVerifiedPhysicalScene> owner,std::string& error);
    ~NativeVerifiedPhysicalCpuSession();
    NativeVerifiedPhysicalCpuSession(const NativeVerifiedPhysicalCpuSession&)=delete;
    NativeVerifiedPhysicalCpuSession& operator=(const NativeVerifiedPhysicalCpuSession&)=delete;
    // Validate before input mutation. Pause freezes input/debt; failed
    // consumed ticks poison the session and preserve last complete publication.
    NativeActorCpuScheduler::UpdateResult Advance(double seconds,float x,float z,bool paused,std::string& error);
    bool Poisoned() const;
    double FractionalTickDebt() const;
    std::shared_ptr<const NativeDoorTriggerWorldTable> InitialWorldTable() const;
    std::shared_ptr<const NativeCpuScenePresentation> LastCompleteScene() const;
    std::shared_ptr<const NativeActorCpuFrameCoordinator::PresentationSnapshot> LastCompleteSnapshot() const;
private:
    struct Impl;
    explicit NativeVerifiedPhysicalCpuSession(std::unique_ptr<Impl>);
    const std::unique_ptr<Impl> impl_;
};
