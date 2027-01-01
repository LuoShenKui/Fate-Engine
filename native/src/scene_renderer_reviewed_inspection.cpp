// Optional reviewed inspection entry only; no Jolt/WorldKernel dependency.
#include "scene_renderer.h"
#include "native_verified_physical_scene.h"
#include <algorithm>

bool SceneRenderer::InitializeOwnedTrioReviewedInspectionViewport(
    std::shared_ptr<const NativeCpuScenePresentation> snapshot,NativeReviewedInspectionBinding::Policy policy,
    std::uint32_t completed_frame,std::string& error)
{
    if(policy==NativeReviewedInspectionBinding::Policy::BoundedCpuGradeOnly1xNoShadows||
        policy==NativeReviewedInspectionBinding::Policy::BoundedCpuGradeOnly1xWorldAndActorShadows||
        policy==NativeReviewedInspectionBinding::Policy::BoundedCpuTaggedGradeOnly1xNoShadows||
        policy==NativeReviewedInspectionBinding::Policy::BoundedCpuTaggedGradeOnly1xWorldAndActorShadows||
        policy==NativeReviewedInspectionBinding::Policy::BoundedCpuTaggedGradeOnly2xWorldAndActorShadows){error="Bounded CPU owner requires distinct bounded viewport entry.";return false;}
    if(scene_registration_||owned_trio_mode_){error="Reviewed inspection requires a fresh renderer.";return false;}
    try{
        auto binding=NativeReviewedInspectionBinding::Bind(snapshot,policy,error);
        if(!binding)return false;
        const bool exact=policy==NativeReviewedInspectionBinding::Policy::InteractiveBasicDoorExactSelectedClassic2xValidation;
        if(exact&&!binding->UsesExactSignedProfile()){
            error="Exact selected Classic binding authority unavailable.";return false;
        }
        const bool actor_cast=exact||policy==NativeReviewedInspectionBinding::Policy::InteractiveBasicDoorGradeOnly2xWorldAndActorShadows;
        if(actor_cast&&std::ranges::any_of(snapshot->actors->owners->actors,[](const auto& owner){
            return !owner.asset||std::ranges::any_of(owner.asset->primitives,[](const auto& primitive){
                return !primitive.camera_morphs.empty();
            });
        })){
            error="Reviewed actor cast rejects authored camera-dependent caster geometry.";return false;
        }
        // Exact decoded immutable geometry; not a caller copy or technical
        // owner promotion. Strong binding survives the entire renderer.
        if(!InitializeOwnedTrioPhysicalViewport(snapshot->verified_owner->Geometry(),completed_frame)){
            error="Reviewed inspection actual geometry initialization failed.";return false;
        }
        const bool static_world=actor_cast||policy==NativeReviewedInspectionBinding::Policy::InteractiveBasicDoorGradeOnly2xStaticWorldShadows;
        const bool supersample=static_world||policy==NativeReviewedInspectionBinding::Policy::InteractiveBasicDoorGradeOnly2xNoShadows;
        if(supersample&&(!bgfx::isValid(scene_resolve_program_)||!bgfx::isValid(scene_resolve_sampler_)||
            !bgfx::isValid(scene_resolve_size_))){
            owned_trio_physical_poisoned_=true;error="Reviewed interactive 2x resolve resources unavailable.";return false;
        }
        // This is the same immutable static-geometry shadow map used by
        // legacy rendering. Dynamic Door poses are not part of its caster
        // geometry or receiver shaders; changing them must not refit it.
        if(static_world&&(!EnsureStaticSceneShadowResources()||!scene_shadow_bounds_||
            scene_shadow_target_.Width()!=2048||scene_shadow_target_.Height()!=2048)){
            owned_trio_physical_poisoned_=true;error="Reviewed interactive static-world shadow resources or bounds unavailable.";return false;
        }
        owned_trio_static_shadow_mode_=static_world;
        owned_trio_supersample_mode_=supersample;
        owned_trio_reviewed_binding_=std::move(binding);
        if(!snapshot->world->doors.empty()&&!EnsureBoxMesh()){
            owned_trio_physical_poisoned_=true;error="Reviewed inspection actual Door mesh unavailable.";return false;
        }
        if(!BindOwnedTrioPhysicalActorsImpl(snapshot->actors,error))return false;
        // Actual caster resources depend on the independently resident GPU
        // owners. Refuse unsupported assets or target alias at initialization;
        // the shared strict 2x submission also audits every attachment.
        if(actor_cast){
            if(!EnsureOwnedCasterResources()){
                owned_trio_physical_poisoned_=true;error="Reviewed independent actor caster resources unavailable.";return false;
            }
            for(unsigned i=0;i<3;++i){
                const auto& t=owned_caster_targets_[i];
                if(t.Width()!=512||t.Height()!=512||!bgfx::isValid(t.SampledDepth())||
                    t.SampledDepth().idx==scene_shadow_target_.SampledDepth().idx){
                    owned_trio_physical_poisoned_=true;error="Reviewed independent actor caster target invalid or aliased.";return false;
                }
                for(unsigned j=0;j<i;++j)if(t.SampledDepth().idx==owned_caster_targets_[j].SampledDepth().idx){
                    owned_trio_physical_poisoned_=true;error="Reviewed actor caster targets aliased.";return false;
                }
            }
            owned_trio_cast_mode_=true;
        }
        return true;
    }catch(const std::exception& e){owned_trio_physical_poisoned_=true;error=e.what();return false;}
}
bool SceneRenderer::PublishOwnedTrioReviewedInspectionScene(std::shared_ptr<const NativeCpuScenePresentation> snapshot,
    NativeOwnedGradeSelection channel,std::string_view mood,std::string& error)
{
    const auto reject=[&](std::string why){RejectOwnedTrioLegacy();error=std::move(why);return false;};
    if(owned_bounded_count_){error="Bounded reviewed route requires its distinct publication.";return false;}
    if(!owned_trio_reviewed_binding_||owned_trio_attempted_||owned_trio_failed_||owned_trio_batch_ready_||
        owned_trio_physical_poisoned_||!owned_trio_peers_[0]||!owned_trio_peers_[1])
        return reject("Reviewed inspection requires a fresh complete combined frame.");
    try{
        const auto prior=owned_trio_front_receipt_?owned_trio_front_receipt_->reviewed_inspection:NativeReviewedInspectionBinding::Prepared{};
        auto candidate=owned_trio_reviewed_binding_->Prepare(std::move(snapshot),channel,mood,prior,error);
        if(!candidate)return reject(error);
        // Complete Door poses and plan allocated before resident physical
        // uploads. A failed physical upload already poisons the existing route.
        auto poses=candidate->Doors();
        if(!poses.empty()&&!bgfx::isValid(box_vertices_))return reject("Reviewed inspection actual Door mesh missing.");
        if(!PublishOwnedTrioPhysicalPresentationImpl(candidate->Scene()->actors,error))return reject(error);
        doors_.swap(poses);
        ApplyPreparedTechnicalGrade(*candidate->Grade());
        owned_trio_reviewed_prepared_=std::move(candidate);
        return true;
    }catch(const std::exception& e){return reject(e.what());}
}

bool SceneRenderer::InitializeOwnedBoundedReviewedInspectionViewport(
    std::shared_ptr<const NativeCpuScenePresentation> snapshot,std::uint32_t completed_frame,std::string& error)
{
    if(scene_registration_||owned_trio_mode_){error="Bounded reviewed inspection requires a fresh renderer.";return false;}
    try{
        using Policy=NativeReviewedInspectionBinding::Policy;
        auto binding=NativeReviewedInspectionBinding::Bind(snapshot,Policy::BoundedCpuGradeOnly1xNoShadows,error);
        if(!binding)return false;
        const auto count=binding->BoundedSlotIds().size();
        if(count<1||count>4||binding->UsesExactSignedProfile()||!snapshot->world->doors.empty()||!snapshot->world->triggers.empty()){
            error="Bounded reviewed route requires 1..4 real doorless grade-only owners.";return false;}
        if(!InitializeOwnedTrioPhysicalViewport(snapshot->verified_owner->Geometry(),completed_frame)){
            error="Bounded actual verified geometry initialization failed.";return false;}
        owned_bounded_count_=static_cast<unsigned>(count);
        owned_trio_reviewed_binding_=std::move(binding);
        return BindOwnedTrioPhysicalActorsImpl(snapshot->actors,error);
    }catch(const std::exception& e){owned_trio_physical_poisoned_=true;error=e.what();return false;}
}
bool SceneRenderer::InitializeOwnedBoundedReviewedShadowViewport(
    std::shared_ptr<const NativeCpuScenePresentation> snapshot,std::uint32_t completed_frame,std::string& error)
{
    if(scene_registration_||owned_trio_mode_){error="Bounded reviewed shadow requires a fresh renderer.";return false;}
    try{
        using Policy=NativeReviewedInspectionBinding::Policy;
        auto binding=NativeReviewedInspectionBinding::Bind(snapshot,Policy::BoundedCpuGradeOnly1xWorldAndActorShadows,error);
        if(!binding)return false;
        const auto count=binding->BoundedSlotIds().size();const auto* caps=bgfx::getCaps();
        if(count<1||count>4||binding->UsesExactSignedProfile()||!snapshot->world->doors.empty()||!snapshot->world->triggers.empty()||
            !caps||bgfx::getRendererType()!=bgfx::RendererType::Vulkan||caps->limits.maxTextureSize<2048||
            caps->limits.maxTextureSamplers<fate::npr::OwnedBoundedCastSamplerCount(count)||
            !fate::npr::BuildOwnedBoundedCastPassOrder(caps->limits.maxViews,count).valid){
            error="Bounded reviewed actual world/actor shadow scope or backend capacity unavailable.";return false;}
        if(!InitializeOwnedTrioPhysicalViewport(snapshot->verified_owner->Geometry(),completed_frame)){
            error="Bounded actual verified shadow geometry initialization failed.";return false;}
        owned_bounded_count_=static_cast<unsigned>(count);
        owned_bounded_shadow_mode_=true;
        owned_trio_reviewed_binding_=std::move(binding);
        if(!BindOwnedTrioPhysicalActorsImpl(snapshot->actors,error))return false;
        if(!EnsureStaticSceneShadowResources()||!scene_shadow_bounds_||scene_shadow_target_.Width()!=2048||
            scene_shadow_target_.Height()!=2048||!EnsureOwnedCasterResources(owned_bounded_count_)){
            owned_trio_physical_poisoned_=true;error="Bounded actual static/local caster resources unavailable.";return false;}
        owned_trio_static_shadow_mode_=owned_trio_cast_mode_=true;
        return true;
    }catch(const std::exception& e){owned_trio_physical_poisoned_=true;error=e.what();return false;}
}
bool SceneRenderer::PublishOwnedBoundedReviewedInspectionScene(std::shared_ptr<const NativeCpuScenePresentation> snapshot,
    NativeOwnedGradeSelection channel,std::string_view mood,std::string& error)
{
    const auto reject=[&](std::string why){RejectOwnedTrioLegacy();error=std::move(why);return false;};
    if(!owned_bounded_count_||owned_bounded_tagged_mode_||owned_local_draft_binding_){error="Bounded reviewed route not initialized.";return false;}
    if(!owned_trio_reviewed_binding_||owned_trio_attempted_||owned_trio_failed_||owned_trio_batch_ready_||
        owned_trio_physical_poisoned_)return reject("Bounded reviewed inspection requires a fresh complete combined frame.");
    try{
        const auto prior=owned_bounded_front_?owned_bounded_front_->reviewed_inspection:NativeReviewedInspectionBinding::Prepared{};
        auto candidate=owned_trio_reviewed_binding_->Prepare(std::move(snapshot),channel,mood,prior,error);
        if(!candidate)return reject(error);
        if(!candidate->Doors().empty()||
            (owned_bounded_shadow_mode_?(!candidate->Grade()->Source()->Technical1xWorldAndActorShadowCompatible()||
                channel!=NativeOwnedGradeSelection::Base||!mood.empty()||!candidate->Grade()->SceneGrade().shadows||
                candidate->Grade()->SceneGrade().shadows->strength<=0.F||!candidate->Grade()->SceneGrade().shadows->actor_cast):
                !candidate->Grade()->Source()->Technical1xNoShadowCompatible()))
            return reject("Bounded prepared world or grade unsupported.");
        if(!PublishOwnedTrioPhysicalPresentationImpl(candidate->Scene()->actors,error))return reject(error);
        doors_.clear();ApplyPreparedTechnicalGrade(*candidate->Grade());
        owned_trio_reviewed_prepared_=std::move(candidate);
        return true;
    }catch(const std::exception& e){return reject(e.what());}
}

bool SceneRenderer::InitializeOwnedBoundedTaggedPhysicalViewport(
    std::shared_ptr<const NativeCpuScenePresentation> snapshot,std::uint32_t completed_frame,std::string& error)
{
    if(scene_registration_||owned_trio_mode_){error="Physical bounded tagged route requires a fresh renderer.";return false;}
    try{
        using Policy=NativeReviewedInspectionBinding::Policy;
        auto binding=NativeReviewedInspectionBinding::Bind(snapshot,Policy::BoundedCpuTaggedGradeOnly1xNoShadows,error);
        if(!binding)return false;
        const auto count=binding->BoundedSlotIds().size();const auto* caps=bgfx::getCaps();
        if(count<1||count>4||binding->UsesExactSignedProfile()||!snapshot->world->doors.empty()||!snapshot->world->triggers.empty()||
            !caps||bgfx::getRendererType()!=bgfx::RendererType::Vulkan||caps->limits.maxTextureSamplers<5||
            !fate::npr::BuildOwnedBoundedTaggedPassOrder(caps->limits.maxViews,count).valid){
            error="Physical bounded tagged requires actual doorless 1..4 owned active source and backend.";return false;}
        if(!InitializeOwnedTrioPhysicalViewport(snapshot->verified_owner->Geometry(),completed_frame)){
            error="Physical bounded tagged actual verified geometry initialization failed.";return false;}
        owned_bounded_count_=static_cast<unsigned>(count);owned_bounded_tagged_mode_=owned_bounded_tagged_physical_mode_=true;
        owned_trio_reviewed_binding_=std::move(binding);
        return BindOwnedTrioPhysicalActorsImpl(snapshot->actors,error);
    }catch(const std::exception& e){owned_trio_physical_poisoned_=true;error=e.what();return false;}
}
bool SceneRenderer::InitializeOwnedBoundedTaggedPhysicalShadowViewport(
    std::shared_ptr<const NativeCpuScenePresentation> snapshot,std::uint32_t completed_frame,std::string& error)
{
    return InitializeOwnedBoundedTaggedPhysicalShadowViewportImpl(std::move(snapshot),completed_frame,error,false);
}
bool SceneRenderer::InitializeOwnedBoundedTaggedPhysicalShadowSupersampleViewport(
    std::shared_ptr<const NativeCpuScenePresentation> snapshot,std::uint32_t completed_frame,std::string& error)
{
    return InitializeOwnedBoundedTaggedPhysicalShadowViewportImpl(std::move(snapshot),completed_frame,error,true);
}
bool SceneRenderer::InitializeOwnedBoundedTaggedPhysicalShadowViewportImpl(
    std::shared_ptr<const NativeCpuScenePresentation> snapshot,std::uint32_t completed_frame,std::string& error,bool doubled)
{
    if(scene_registration_||owned_trio_mode_){error="Combined physical tagged shadow route requires a fresh renderer.";return false;}
    try{
        using Policy=NativeReviewedInspectionBinding::Policy;
        auto binding=NativeReviewedInspectionBinding::Bind(snapshot,doubled?Policy::BoundedCpuTaggedGradeOnly2xWorldAndActorShadows:Policy::BoundedCpuTaggedGradeOnly1xWorldAndActorShadows,error);
        if(!binding)return false;
        const auto count=binding->BoundedSlotIds().size();const auto* caps=bgfx::getCaps();
        if(count<1||count>4||binding->UsesExactSignedProfile()||!snapshot->world->doors.empty()||!snapshot->world->triggers.empty()||
            !caps||bgfx::getRendererType()!=bgfx::RendererType::Vulkan||caps->limits.maxTextureSize<2048||
            caps->limits.maxTextureSamplers<fate::npr::OwnedBoundedTaggedCastSamplerCount(count)||
            !(doubled?fate::npr::BuildOwnedBoundedTaggedCastSupersamplePassOrder(caps->limits.maxViews,count):
                fate::npr::BuildOwnedBoundedTaggedCastPassOrder(caps->limits.maxViews,count)).valid){
            error="Combined actual physical tagged shadow scope/backend capacity unavailable.";return false;}
        if(!InitializeOwnedTrioPhysicalViewport(snapshot->verified_owner->Geometry(),completed_frame)){
            error="Combined actual verified geometry initialization failed.";return false;}
        owned_bounded_count_=static_cast<unsigned>(count);owned_bounded_tagged_mode_=owned_bounded_tagged_physical_mode_=true;
        owned_bounded_shadow_mode_=true;owned_trio_supersample_mode_=doubled;owned_trio_reviewed_binding_=std::move(binding);
        if(!BindOwnedTrioPhysicalActorsImpl(snapshot->actors,error))return false;
        if((doubled&&(!bgfx::isValid(scene_resolve_program_)||!bgfx::isValid(scene_resolve_sampler_)||!bgfx::isValid(scene_resolve_size_)))||
            !EnsureStaticSceneShadowResources()||!scene_shadow_bounds_||scene_shadow_target_.Width()!=2048||
            scene_shadow_target_.Height()!=2048||!EnsureOwnedCasterResources(owned_bounded_count_)){
            owned_trio_physical_poisoned_=true;error="Combined actual world/local caster resources unavailable.";return false;}
        owned_trio_static_shadow_mode_=owned_trio_cast_mode_=true;
        return true;
    }catch(const std::exception& e){owned_trio_physical_poisoned_=true;error=e.what();return false;}
}
bool SceneRenderer::PublishOwnedBoundedTaggedPhysicalScene(std::shared_ptr<const NativeCpuScenePresentation> snapshot,
    NativeOwnedGradeSelection channel,std::string_view mood,std::span<const OwnedBoundedTaggedReveal> reveals,std::string& error)
{
    const auto reject=[&](std::string why){RejectOwnedTrioLegacy();error=std::move(why);return false;};
    if(!owned_bounded_tagged_physical_mode_){error="Physical bounded tagged route not initialized.";return false;}
    if(!owned_trio_reviewed_binding_||owned_trio_attempted_||owned_trio_failed_||owned_trio_batch_ready_||
        owned_trio_physical_poisoned_||reveals.size()!=owned_bounded_count_||
        channel!=NativeOwnedGradeSelection::Base||!mood.empty())return reject("Physical bounded tagged requires complete Base frame/reveal set.");
    try{
        const auto& slots=owned_trio_reviewed_binding_->BoundedSlotIds();
        if(slots.size()!=owned_bounded_count_)return reject("Physical bounded tagged immutable slot count mismatch.");
        std::array<std::optional<bool>,4> selected;
        for(const auto& row:reveals){
            if(!row.owner_slot||row.owner_slot>owned_bounded_count_||selected[row.owner_slot-1].has_value()||
                row.id!=slots[row.owner_slot-1])return reject("Physical bounded tagged unknown or duplicated reveal owner.");
            selected[row.owner_slot-1]=row.reveal;
        }
        for(unsigned i=0;i<owned_bounded_count_;++i)if(!selected[i].has_value())
            return reject("Physical bounded tagged missing reveal owner.");
        const auto prior=owned_tagged_physical_front_?owned_tagged_physical_front_->reviewed_inspection:NativeReviewedInspectionBinding::Prepared{};
        auto candidate=owned_trio_reviewed_binding_->Prepare(std::move(snapshot),channel,mood,prior,error);
        if(!candidate)return reject(error);
        if(!candidate->Doors().empty()||
            (owned_bounded_shadow_mode_?(!(owned_trio_supersample_mode_?candidate->Grade()->Source()->Technical2xWorldAndActorShadowCompatible():
                candidate->Grade()->Source()->Technical1xWorldAndActorShadowCompatible())||
                !candidate->Grade()->SceneGrade().shadows||candidate->Grade()->SceneGrade().shadows->strength<=0.F||
                !candidate->Grade()->SceneGrade().shadows->actor_cast):
                !candidate->Grade()->Source()->Technical1xNoShadowCompatible()))
            return reject("Physical bounded tagged prepared world or grade unsupported.");
        // Exact full held physical pose/cloth/face and directed peer contact
        // evidence published by the same existing reviewed physical path.
        if(!PublishOwnedTrioPhysicalPresentationImpl(candidate->Scene()->actors,error))return reject(error);
        for(unsigned i=0;i<owned_bounded_count_;++i)owned_bounded_batch_[i].reveal=*selected[i];
        doors_.clear();ApplyPreparedTechnicalGrade(*candidate->Grade());
        owned_trio_reviewed_prepared_=std::move(candidate);
        return true;
    }catch(const std::exception& e){return reject(e.what());}
}
