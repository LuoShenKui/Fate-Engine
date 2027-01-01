#pragma once
#include "native_cpu_scene_presentation.h"
#include "native_owned_fidelity_grade.h"
#include "door_pose.h"

// CPU-only independent verified source/actor epoch + reviewed grade
// preparation. No renderer queue, acknowledgement or product admission.
class NativeReviewedInspectionBinding final
{
public:
    enum class Policy {
        GradeOnly1xNoShadows, InteractiveBasicDoorGradeOnly1xNoShadows,
        InteractiveBasicDoorGradeOnly2xNoShadows,
        // Legacy static opaque world casts/receives; dynamic Door neither.
        // Explicit partial source-bound inspection, not full signed Fidelity.
        InteractiveBasicDoorGradeOnly2xStaticWorldShadows,
        // Exact signed-source numeric grade, unsigned internal plan only.
        // Legacy world receivers + every actor caster; no dynamic Door shadows.
        InteractiveBasicDoorGradeOnly2xWorldAndActorShadows,
        // Exact original immutable selected Classic profile. Explicit
        // validation only; not general signed product admission or export.
        InteractiveBasicDoorExactSelectedClassic2xValidation,
        // Distinct bounded CPU owner, 1..4 actual active roles, doorless
        // unsigned partial grade only; no tagged hard depth or casting.
        BoundedCpuGradeOnly1xNoShadows,
        // Distinct actual bounded owner, Base only, unsigned 1x world and
        // every active actor cast. Still no tagged hard depth or full Fidelity.
        BoundedCpuGradeOnly1xWorldAndActorShadows,
        // Distinct Base-only tagged physical inspection: decoded authored
        // face layers/ranks retained, no camera correction/morph or shadows.
        BoundedCpuTaggedGradeOnly1xNoShadows,
        // Explicit combined Base-only tagged physical + world/all actor cast,
        // still unsigned 1x diagnostic, not full Fidelity or product.
        BoundedCpuTaggedGradeOnly1xWorldAndActorShadows,
        // Same verified physical source and active tags, actual requested 2x
        // plus world/all actor casting. Unsigned Base-only diagnostic, not
        // full signed Fidelity or a window/export route.
        BoundedCpuTaggedGradeOnly2xWorldAndActorShadows
    };
    struct Omission {
        std::string selected_id,preset_sha256,ramp_sha256;
        bool runtime_supersample{},msaa{},static_shadows{},actor_cast{};
        // Include effective base and every exact authored scene mood with
        // a nonzero shadow request. Not an executed feature receipt.
        std::vector<std::string> shadow_channels,actor_cast_channels;
    };
    class Candidate final
    {
    public:
        const std::shared_ptr<const NativeCpuScenePresentation>& Scene()const{return scene_;}
        const NativeOwnedFidelityGradePlan::Ptr& Grade()const{return grade_;}
        const std::vector<DoorPose>& Doors()const{return doors_;}
    private:
        friend class NativeReviewedInspectionBinding;
        Candidate(const Candidate&)=delete;
        Candidate& operator=(const Candidate&)=delete;
        Candidate(std::shared_ptr<const NativeCpuScenePresentation> s,NativeOwnedFidelityGradePlan::Ptr g,std::vector<DoorPose> d)
            :scene_(std::move(s)),grade_(std::move(g)),doors_(std::move(d)){}
        const std::shared_ptr<const NativeCpuScenePresentation> scene_;
        const NativeOwnedFidelityGradePlan::Ptr grade_;
        const std::vector<DoorPose> doors_;
    };
    using Ptr=std::shared_ptr<const NativeReviewedInspectionBinding>;
    using Prepared=std::shared_ptr<const Candidate>;
    static Ptr Bind(std::shared_ptr<const NativeCpuScenePresentation>,Policy,std::string&);
    const Omission& Omitted()const{return omitted_;}
    Policy BoundPolicy()const{return policy_;}
    // Only this explicit policy exposes active resident order; primary first,
    // then lexical actual signed peer IDs. Old policies keep an empty list.
    const std::vector<std::string>& BoundedSlotIds()const{return bounded_slot_ids_;}
    bool UsesExactSignedProfile()const{
        return policy_==Policy::InteractiveBasicDoorExactSelectedClassic2xValidation&&
            grade_->ExactClassic2xValidationCompatible();
    }
    const std::shared_ptr<const NativeCpuScenePresentation>& Bound()const{return bound_;}
    // The trusted renderer must pass its actual last committed candidate,
    // not a draft. Pure preparation does not mutate state, GPU, CPU or grade.
    Prepared Prepare(std::shared_ptr<const NativeCpuScenePresentation>,NativeOwnedGradeSelection,
        std::string_view,Prepared prior,std::string&)const;
private:
    NativeReviewedInspectionBinding(const NativeReviewedInspectionBinding&)=delete;
    NativeReviewedInspectionBinding& operator=(const NativeReviewedInspectionBinding&)=delete;
    NativeReviewedInspectionBinding(std::shared_ptr<const NativeCpuScenePresentation> s,NativeOwnedFidelityGradeSource::Ptr g,Omission o,Policy policy,std::vector<std::string> slots={})
        :bound_(std::move(s)),grade_(std::move(g)),omitted_(std::move(o)),policy_(policy),bounded_slot_ids_(std::move(slots)){}
    static std::optional<std::vector<DoorPose>> Validate(const NativeCpuScenePresentation&,Policy,std::string&);
    const std::shared_ptr<const NativeCpuScenePresentation> bound_;
    const NativeOwnedFidelityGradeSource::Ptr grade_;
    const Omission omitted_;
    const Policy policy_;
    const std::vector<std::string> bounded_slot_ids_;
};
