#pragma once
#include "native_skinned_character.h"
#include "native_jolt_garment.h"
#include <memory>

struct CharacterLocomotion;
class NativeActorCpuFrameCoordinator;

// Render-facing actor-only immutable data. No PhysicsWorld, registry,
// controller or Jolt implementation header. Only coordinator can construct
// the actual cohort publication; consumers receive shared_ptr<const ...>.
// No Door/world table, signed multi-actor admission or final surface result.
class NativeActorPhysicalPresentation
{
public:
    ~NativeActorPhysicalPresentation()=default;
    struct ActorReceipt {
        std::string id;
        std::array<float,3> origin;
        float yaw{},speed{};
        bool published{};
        unsigned support_changed{};
    };
    // Own actual loaded immutable objects, not only their dimensions or
    // reported source digests. The shared sealed cohort is an in-process
    // epoch token (no persistence or signed multi-actor closure claim).
    struct SealedOwner {
        std::string id;
        std::shared_ptr<const SkinnedCharacter> asset;
        std::shared_ptr<const CharacterLocomotion> locomotion;
        std::string runtime_sha256,material_sha256,identity_sha256;
        std::size_t garment_contact{},garment_stream{},garment_vertex_count{};
    };
    struct OwnerSet {
        std::string scene_runtime_sha256,recipe_sha256;
        std::vector<SealedOwner> actors; // stable existing ID order, no GPU slot policy
    };
    // CharacterExpressionAmount uses string_view into the borrowed Project;
    // a retained snapshot must own the identifier strings independently.
    struct OwnedExpression {
        std::string id;
        float weight{};
        bool operator==(const OwnedExpression&)const=default;
    };
    struct ActorPresentation {
        ActorReceipt receipt;
        std::uint64_t exposure_tick{},cloth_steps_at_exposure{},live_cloth_steps{};
        std::vector<CharacterMatrix> pose; // current support-corrected model space
        std::shared_ptr<const std::vector<CharacterMatrix>> cloth_driver_pose; // held pre-support Ozz model space
        std::shared_ptr<const std::vector<std::array<float,3>>> raw_cloth; // held full model-space mapped stream
        std::shared_ptr<const std::vector<OwnedExpression>> face;
        NativeJoltGarment::StepResult cloth_step_at_exposure{},live_cloth_step{};
        float mapped_strain_at_exposure{},live_mapped_strain{};
    };
    std::shared_ptr<const OwnerSet> owners;
    std::uint64_t tick{},actor_snapshot_revision{};
    std::vector<ActorPresentation> actors;
    const ActorPresentation* Find(std::string_view id)const{
        for(const auto& actor:actors)if(actor.receipt.id==id)return &actor;
        return nullptr;
    }
private:
    friend class NativeActorCpuFrameCoordinator;
    NativeActorPhysicalPresentation()=default;
    NativeActorPhysicalPresentation(const NativeActorPhysicalPresentation&)=delete;
    NativeActorPhysicalPresentation& operator=(const NativeActorPhysicalPresentation&)=delete;
};
