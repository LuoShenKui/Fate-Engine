// Optional editor-only local draft viewport. No reviewed owner construction,
// source promotion, UI texture handle, Play or hidden frame advancement.
#include "scene_renderer.h"
#include "native_local_draft_cpu_preview.h"
#include "native_cpu_scene_presentation.h"
#include "native_project.h"
#include <algorithm>
#include <exception>

bool SceneRenderer::ValidateLocalDraftScene(const NativeLocalDraftPreviewSource& source,const NativeCpuScenePresentation& scene,std::string& error)
{
    const auto fail=[&](std::string why){error=std::move(why);return false;};
    if(!source.project_||scene.local_draft_owner.get()!=&source||scene.verified_owner||scene.technical_owner||
        scene.interactive_basic_door||scene.player_door||!scene.tick||!scene.actors||!scene.actors->owners||
        scene.actors->tick!=scene.tick||!scene.world||!scene.world->doors.empty()||!scene.world->triggers.empty())
        return fail("Requires actual complete local draft scene, no reviewed or technical authority.");
    const auto& p=*source.project_;const auto& a=*scene.actors;const auto& seal=*a.owners;const auto& w=*scene.world;
    const auto count=p.additional_actors.size()+1;
    if(count<1||count>4||count!=source.ActorCount()||!p.character_binds_player||!p.bricks.empty()||!p.SelectedFidelity()||
        seal.actors.size()!=count||a.actors.size()!=count||seal.scene_runtime_sha256!=p.scene_runtime_sha256||
        seal.recipe_sha256!=p.recipe_sha256||w.scene_runtime_sha256!=p.scene_runtime_sha256||
        w.recipe_sha256!=p.recipe_sha256||w.recipe_id!=p.recipe_id||w.rust_version!=1)
        return fail("Local draft exact source/actor/world identity mismatch.");
    std::string_view previous;bool primary=false;
    for(unsigned i=0;i<count;++i){
        const auto& owner=seal.actors[i];const auto& row=a.actors[i];
        if(owner.id.empty()||(i&&owner.id<=previous)||row.receipt.id!=owner.id)return fail("Local draft stable owner order mismatch.");
        previous=owner.id;
        const NativeActorBinding* b=nullptr;
        if(owner.id=="primary"){b=&p;primary=true;}
        else for(const auto& peer:p.additional_actors)if(peer.id==owner.id){b=&peer.binding;break;}
        if(!b||!b->character||!b->character_locomotion||owner.asset!=b->character||owner.locomotion!=b->character_locomotion||
            owner.runtime_sha256!=b->character_runtime_sha256||owner.material_sha256!=b->character_material_sha256||
            owner.identity_sha256!=b->character_identity_sha256||owner.garment_contact!=0||
            b->character->garment_contacts.size()!=1||owner.garment_stream!=b->character->garment_contacts[0].stream||
            owner.garment_stream>=b->character->vertex_streams.size()||
            owner.garment_vertex_count!=b->character->vertex_streams[owner.garment_stream].size()||
            !row.raw_cloth||row.raw_cloth->size()!=owner.garment_vertex_count||!row.cloth_driver_pose||
            row.cloth_driver_pose->size()!=b->character->bind_world.size()||row.pose.size()!=b->character->bind_world.size()||
            !row.face||!row.exposure_tick||row.exposure_tick>scene.tick||row.live_cloth_steps!=scene.tick*2||
            row.cloth_steps_at_exposure!=row.exposure_tick*2)
            return fail("Local draft actual actor asset/locomotion/cloth ownership mismatch.");
        if(std::ranges::any_of(owner.asset->materials,[](const auto& m){
            return m.face_layer!=FaceLayerRole::None||m.eye_overlay_stack.has_value()||m.camera_correction.has_value();})||
            std::ranges::any_of(owner.asset->primitives,[](const auto& primitive){return !primitive.camera_morphs.empty();}))
            return fail("Local draft Base 1x viewport refuses authored face layers, ranks or camera correction/morph.");
    }
    if(!primary)return fail("Local draft requires real primary owner.");
    error.clear();return true;
}
bool SceneRenderer::InitializeOwnedLocalDraftViewport(const NativeLocalDraftCpuPreview& preview,std::uint32_t completed_frame,std::string& error)
{
    error.clear();
    if(scene_registration_||owned_trio_mode_){error="Local draft requires a fresh exclusive renderer.";return false;}
    try{
        const auto source=preview.source_;
        const auto scene=preview.RetainedSceneForViewport();
        if(!source||preview.Poisoned()||!scene||!preview.last_||preview.last_->tick!=scene->tick||
            !source->Current(error)||!ValidateLocalDraftScene(*source,*scene,error)){
            if(error.empty())error="Local draft requires current validated source and real complete CPU frame.";
            return false;
        }
        auto binding=std::make_shared<LocalDraftRenderBinding>();
        binding->source=source;binding->bound=scene;
        binding->geometry=std::shared_ptr<const SceneGeometry>(source,&source->project_->geometry);
        binding->slots.push_back("primary");
        for(const auto& row:scene->actors->owners->actors)if(row.id!="primary")binding->slots.push_back(row.id);
        if(binding->slots.size()!=source->ActorCount()){error="Local draft stable slot count mismatch.";return false;}
        const auto& original=*source->project_->SelectedFidelity();
        binding->selected_id=original.id;binding->omitted_runtime_supersample=original.runtime_supersample;
        binding->omitted_msaa=original.viewport_samples!=1;
        const auto record=[&](const NativeSceneShadowStyle& s){
            binding->omitted_static_shadows|=s.strength>0.F;binding->omitted_actor_cast|=s.actor_cast;};
        if(const auto s=original.EffectiveSceneShadows())record(*s);
        for(const auto& mood:original.scene_moods)record(mood.shadows);
        // Explicit derived local diagnostic only. No signed identity alias:
        // preserve effective authored light before removing shadow requests.
        auto profile=original;profile.actor_key_light=original.IndependentActorKeyLight();
        profile.id="local-unreviewed-draft-base-1x";profile.label="UNREVIEWED LOCAL DRAFT | Base 1x/no-shadows";
        profile.signed_preset_sha256.clear();profile.signed_ramp_sha256.clear();
        profile.viewport_samples=1;profile.runtime_supersample=false;
        profile.scene_shadows.reset();profile.scene_shadow_override.reset();
        for(auto& m:profile.scene_moods){m.shadows.strength=0.F;m.shadows.actor_cast=false;}
        auto grade=NativeOwnedFidelityGradeSource::Copy(profile,error);
        if(!grade||!grade->Technical1xNoShadowCompatible())return false;
        binding->grade=NativeOwnedFidelityGradePlan::Resolve(std::move(grade),NativeOwnedGradeSelection::Base,{},nullptr,error);
        if(!binding->grade)return false;
        const auto* caps=bgfx::getCaps();
        if(!caps||bgfx::getRendererType()!=bgfx::RendererType::Vulkan||
            !fate::npr::BuildOwnedTrioViewportPassOrder(caps->limits.maxViews).valid){
            error="Local draft actual exclusive Vulkan viewport unavailable.";return false;
        }
        if(!InitializeOwnedTrioPhysicalViewport(*binding->geometry,completed_frame)){
            error="Local draft actual exclusive geometry initialization failed.";return false;
        }
        owned_bounded_count_=static_cast<unsigned>(binding->slots.size());
        owned_local_draft_binding_=std::move(binding);
        return BindOwnedTrioPhysicalActorsImpl(scene->actors,error);
    }catch(const std::exception& e){owned_trio_physical_poisoned_=true;error=e.what();return false;}
}
bool SceneRenderer::PublishOwnedLocalDraftViewport(const NativeLocalDraftCpuPreview& preview,std::string& error)
{
    const auto fail=[&](std::string why){RejectOwnedTrioLegacy();error=std::move(why);return false;};
    const auto& binding=owned_local_draft_binding_;
    if(!binding){error="Local draft viewport not initialized.";return false;}
    if(owned_trio_attempted_||owned_trio_failed_||owned_trio_batch_ready_||owned_trio_physical_poisoned_)
        return fail("Local draft requires a fresh complete frame.");
    try{
        const auto scene=preview.RetainedSceneForViewport();
        if(preview.source_!=binding->source||preview.Poisoned()||!preview.last_||!scene||preview.last_->tick!=scene->tick||
            !scene->actors||scene->actors->owners!=binding->bound->actors->owners||
            scene->actors->actor_snapshot_revision!=binding->bound->actors->actor_snapshot_revision||
            !scene->world||*scene->world!=*binding->bound->world)
            return fail("Foreign local source or actor session epoch.");
        const auto& previous=owned_local_draft_committed_?owned_local_draft_committed_:binding->bound;
        if(scene->tick<previous->tick||(scene->tick==previous->tick&&scene!=previous))
            return fail("Stale or inconsistent local draft frame.");
        if(!ValidateLocalDraftScene(*binding->source,*scene,error))return fail(error);
        if(!PublishOwnedTrioPhysicalPresentationImpl(scene->actors,error))return fail(error);
        doors_.clear();ApplyPreparedTechnicalGrade(*binding->grade);
        owned_local_draft_prepared_=scene;return true;
    }catch(const std::exception& e){return fail(e.what());}
}
std::optional<SceneRenderer::LocalDraftViewportReceipt> SceneRenderer::SubmitOwnedLocalDraftViewport(
    std::uint16_t width,std::uint16_t height,std::string& error)
{
    const auto fail=[&](std::string why)->std::optional<LocalDraftViewportReceipt>{RejectOwnedTrioLegacy();error=std::move(why);return {};};
    const auto& b=owned_local_draft_binding_;
    if(!b){error="Local draft viewport not initialized.";return {};}
    try{
        const auto& scene=owned_local_draft_prepared_;const auto& physical=owned_bounded_physical_prepared_;
        if(!scene||!physical||physical->source!=scene->actors||physical->ids!=b->slots||
            physical->garment.size()!=b->slots.size()||physical->exposure_ticks.size()!=b->slots.size()||
            physical->peer_body.size()!=b->slots.size()*(b->slots.size()-1))
            return fail("Local draft complete physical evidence missing.");
        LocalDraftViewportReceipt receipt;
        receipt.source_=b->source;receipt.epoch_=scene->actors->owners;
        receipt.candidate_sha256=b->source->CandidateSha256();receipt.selected_id=b->selected_id;
        receipt.tick=scene->tick;receipt.revision=owned_trio_revision_+1;receipt.frame=owned_trio_last_frame_+1U;
        receipt.width=width;receipt.height=height;receipt.omitted_runtime_supersample=b->omitted_runtime_supersample;
        receipt.omitted_msaa=b->omitted_msaa;receipt.omitted_static_shadows=b->omitted_static_shadows;receipt.omitted_actor_cast=b->omitted_actor_cast;
        for(unsigned i=0;i<b->slots.size();++i){
            const auto& g=physical->garment[i];const auto* actor=owned_bounded_batch_[i].actor;
            if(!actor||!g.final_positions||g.final_positions->size()!=g.vertices||g.solver.remaining_pairs||
                g.measured_signed_pairs||g.measured_full_body_pairs)
                return fail("Local draft actual final garment contact failed.");
            receipt.actors.push_back({b->slots[i],physical->exposure_ticks[i],actor->PoseRevision(),
                g.final_positions->size(),g.measured_signed_pairs,g.measured_full_body_pairs,actor->Exposure()});
        }
        for(const auto& pair:physical->peer_body){
            if(!pair.body_triangles||pair.pairs)return fail("Local draft actual directed peer contact failed.");
            receipt.directed_peer_pairs.push_back(pair.pairs);
        }
        LocalDraftWindowTicketPtr ticket;
        if(owned_local_draft_window_enabled_)ticket=LocalDraftWindowTicketPtr(new LocalDraftWindowTicket(receipt.source_,receipt.epoch_,receipt));
        auto queued=QueueOwnedBoundedViewportImpl(width,height,error);
        if(!queued)return {};
        if(queued->reviewed_binding||queued->reviewed_inspection||queued->width!=receipt.width||
            queued->height!=receipt.height||queued->revision!=receipt.revision||queued->frame!=receipt.frame||
            queued->physical!=physical)return fail("Local draft actual queued evidence mismatch.");
        owned_local_draft_window_candidate_=std::move(ticket);
        owned_local_draft_pending_=std::move(receipt);return owned_local_draft_pending_;
    }catch(const std::exception& e){return fail(e.what());}
}
bool SceneRenderer::AcknowledgeOwnedLocalDraftFrame(std::uint32_t frame,bool adopt)
{
    return bool(owned_local_draft_binding_)&&AcknowledgeOwnedFrameImpl(frame,adopt);
}
