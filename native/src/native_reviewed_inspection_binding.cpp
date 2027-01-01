#include "native_reviewed_inspection_binding.h"
#include "native_verified_physical_scene.h"
#include "native_project.h"
#include "native_eye_overlay_stack.h"
#include <algorithm>
#include <cmath>

namespace {
bool Bounded(const auto& v){return std::ranges::all_of(v,[](float x){return std::isfinite(x)&&std::abs(x)<=128.F;});}
bool Digest(std::string_view s){return s.size()==64&&std::ranges::all_of(s,[](char c){return(c>='0'&&c<='9')||(c>='a'&&c<='f');});}
bool TaggedPhysicalAsset(const SkinnedCharacter& asset)
{
    std::string error;
    if(!fate::npr::ValidateEyeOverlayStackBindings(asset,error)||
        std::ranges::any_of(asset.primitives,[](const auto& p){return !p.camera_morphs.empty();})||
        std::ranges::any_of(asset.materials,[](const auto& m){return m.camera_correction.has_value();}))return false;
    bool bangs=false,reveal=false;unsigned ranks=0;
    for(std::size_t slot=0;slot<asset.materials.size();++slot){
        const auto& m=asset.materials[slot];ranks+=m.eye_overlay_stack.has_value();
        if(m.face_layer==FaceLayerRole::None)continue;
        if(!CanUseCharacterFaceLayerRole(m,m.face_layer)||!m.base_texture||*m.base_texture>=asset.textures.size()||
            asset.textures[*m.base_texture].image>=asset.images.size())return false;
        bool assigned=false;
        for(const auto& p:asset.primitives)if(p.material==slot){
            if(p.vertex_stream>=asset.vertex_streams.size()||p.indices.empty()||p.indices.size()%3)return false;
            const auto& vertices=asset.vertex_streams[p.vertex_stream];
            if(!std::ranges::all_of(p.indices,[&](auto i){return i<vertices.size()&&vertices[i].uv0&&
                std::ranges::all_of(*vertices[i].uv0,[](float v){return std::isfinite(v);});}))return false;
            assigned=true;
        }
        if(!assigned)return false;
        bangs|=m.face_layer==FaceLayerRole::BangsOccluder;reveal|=m.face_layer==FaceLayerRole::RevealLine;
    }
    return bangs&&reveal&&ranks>=2;
}

}
std::optional<std::vector<DoorPose>> NativeReviewedInspectionBinding::Validate(const NativeCpuScenePresentation& scene,Policy policy,std::string& error)
{
    const auto fail=[&](std::string why)->std::optional<std::vector<DoorPose>>{error=std::move(why);return {};};
    const bool tagged_2x=policy==Policy::BoundedCpuTaggedGradeOnly2xWorldAndActorShadows;
    const bool tagged=tagged_2x||policy==Policy::BoundedCpuTaggedGradeOnly1xNoShadows||policy==Policy::BoundedCpuTaggedGradeOnly1xWorldAndActorShadows;
    const bool bounded=tagged||policy==Policy::BoundedCpuGradeOnly1xNoShadows||policy==Policy::BoundedCpuGradeOnly1xWorldAndActorShadows;
    const bool dynamic=policy==Policy::InteractiveBasicDoorGradeOnly1xNoShadows||
        policy==Policy::InteractiveBasicDoorGradeOnly2xNoShadows||
        policy==Policy::InteractiveBasicDoorGradeOnly2xStaticWorldShadows||
        policy==Policy::InteractiveBasicDoorGradeOnly2xWorldAndActorShadows||
        policy==Policy::InteractiveBasicDoorExactSelectedClassic2xValidation;
    if((!dynamic&&!bounded&&policy!=Policy::GradeOnly1xNoShadows)||scene.interactive_basic_door!=dynamic||
        (!dynamic&&scene.player_door)||!scene.tick||!scene.verified_owner||scene.technical_owner||scene.local_draft_owner||!scene.actors||!scene.world||
        scene.actors->tick!=scene.tick||!scene.actors->owners)return fail("Requires complete verified scene, not a technical or actor-only source.");
    const auto& source=*scene.verified_owner;
    using Profile=NativeVerifiedPhysicalScene::OwnerProfile;
    if(source.Profile()!=(bounded?Profile::BoundedCpu:Profile::ReviewedTrio))
        return fail(bounded?"Bounded inspection requires the distinct verified BoundedCpu owner.":"Bounded CPU-only owner is not a reviewed trio renderer source.");
    const auto& p=*source.project_;const auto& a=*scene.actors;const auto& seal=*a.owners;const auto& w=*scene.world;
    const auto count=p.additional_actors.size()+1;
    if(!Digest(source.ReviewedProjectSha256())||(bounded?(count<1||count>4||!p.bricks.empty()):count!=3)||!p.character_binds_player||
        !p.SelectedFidelity()||seal.actors.size()!=count||a.actors.size()!=count||seal.scene_runtime_sha256!=p.scene_runtime_sha256||
        seal.recipe_sha256!=p.recipe_sha256||w.scene_runtime_sha256!=p.scene_runtime_sha256||w.recipe_sha256!=p.recipe_sha256||
        w.recipe_id!=p.recipe_id||w.rust_version!=1||!w.triggers.empty()||w.doors.size()!=p.bricks.size()||w.doors.size()>64||(dynamic&&w.doors.empty()))
        return fail("Verified source/actor/world closure mismatch.");
    std::string_view previous;bool primary=false;
    for(std::size_t i=0;i<seal.actors.size();++i){
        const auto& owner=seal.actors[i];const auto& row=a.actors[i];
        if(owner.id.empty()||(i&&owner.id<=previous)||row.receipt.id!=owner.id)return fail("Invalid actual stable owner order.");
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
            return fail("Verified actual actor asset/locomotion/cloth ownership mismatch.");
        // First bounded GPU scope does not own hard-depth/reveal layers or
        // authored camera-dependent geometry. Refuse instead of omitting.
        if(tagged&&!TaggedPhysicalAsset(*owner.asset))
            return fail("Bounded tagged physical inspection requires legal assigned bangs/reveal/ranks on every active asset and no authored camera morph or correction.");
        if(bounded&&!tagged&&(std::ranges::any_of(owner.asset->materials,[](const auto& material){
                return material.face_layer!=FaceLayerRole::None||material.eye_overlay_stack.has_value();
            })||std::ranges::any_of(owner.asset->primitives,[](const auto& primitive){return !primitive.camera_morphs.empty();})))
            return fail("Bounded 1x inspection rejects authored face layers/eye overlay tags or camera morphs.");
    }
    if(bounded&&!primary)return fail("Bounded 1x inspection requires the actual primary actor.");
    std::vector<DoorPose> poses;poses.reserve(w.doors.size());
    for(std::size_t i=0;i<w.doors.size();++i){
        const auto& d=w.doors[i];const auto& brick=p.bricks[i];
        if(brick.id!="fate.door.basic"||brick.version!="0.1.1"||!brick.locked||brick.trigger_zone||brick.door_audio||
            d.recipe_index!=i||d.door_index!=i||d.id!=brick.door_instance_id||d.hinge!=brick.position||
            !d.enabled||(!dynamic&&(d.locked!=*brick.locked||d.open))||(dynamic&&(d.id.empty()||(d.locked&&d.open)))||
            !d.has_collision||!d.has_trigger||!Bounded(d.hinge)||!Bounded(d.center)||!std::isfinite(d.yaw))
            return fail("Verified basic Door authored layout or closed-state mismatch.");
        const auto pose=PoseFromDoorHinge(d.hinge,d.open);
        if(pose.center!=d.center||pose.yaw!=d.yaw)return fail("Verified Door actual collider pose mismatch.");
        poses.push_back(pose);
    }
    if(scene.player_door){
        // The scheduler has already checked exact reply and complete Rust/
        // Jolt table. Here check current-tick structural correspondence,
        // never infer or replay an action across skipped display ticks.
        const auto& event=*scene.player_door;
        using I=NativeInteractiveDoorTickOutcome::Intent;
        using O=NativeInteractiveDoorTickOutcome::Outcome;
        if(!dynamic||event.tick!=scene.tick||!event.sequence||event.door>=w.doors.size()||
            event.id!=w.doors[event.door].id||!std::isfinite(event.distance_m)||event.distance_m<0.F||
            (event.intent!=I::Interact&&event.intent!=I::SetLocked&&event.intent!=I::SetUnlocked))
            return fail("Verified interactive Door outcome identity mismatch.");
        const auto& row=w.doors[event.door];
        switch(event.outcome){
        case O::RustReply:
            if(!event.rust_reply_json||event.rust_reply_json->empty())return fail("Missing actual Rust Door reply.");
            break;
        case O::BlockedByActor:
            if(event.intent!=I::Interact||row.locked||event.distance_m>1.5F||event.rust_reply_json)
                return fail("Invalid blocked interactive Door evidence.");
            break;
        case O::OutOfRange:
            if(event.intent==I::Interact||event.distance_m<=1.5F||event.rust_reply_json)
                return fail("Invalid host range Door evidence.");
            break;
        case O::RequiresClosed:
            if(event.intent==I::Interact||!row.open||event.distance_m>1.5F||event.rust_reply_json)
                return fail("Invalid host closed Door evidence.");
            break;
        case O::AlreadyInState:
            if(event.intent==I::Interact||row.open||row.locked!=(event.intent==I::SetLocked)||
                event.distance_m>1.5F||event.rust_reply_json)
                return fail("Invalid host unchanged Door evidence.");
            break;
        default:return fail("Unknown verified interactive Door outcome.");
        }
    }
    error.clear();return poses;
}
NativeReviewedInspectionBinding::Ptr NativeReviewedInspectionBinding::Bind(
    std::shared_ptr<const NativeCpuScenePresentation> scene,Policy policy,std::string& error)
{
    try{
        const bool tagged_2x=policy==Policy::BoundedCpuTaggedGradeOnly2xWorldAndActorShadows;
        const bool tagged=tagged_2x||policy==Policy::BoundedCpuTaggedGradeOnly1xNoShadows||policy==Policy::BoundedCpuTaggedGradeOnly1xWorldAndActorShadows;
        const bool bounded=tagged||policy==Policy::BoundedCpuGradeOnly1xNoShadows||policy==Policy::BoundedCpuGradeOnly1xWorldAndActorShadows;
        const bool exact=policy==Policy::InteractiveBasicDoorExactSelectedClassic2xValidation;
        const bool bounded_cast=policy==Policy::BoundedCpuGradeOnly1xWorldAndActorShadows||policy==Policy::BoundedCpuTaggedGradeOnly1xWorldAndActorShadows;
        const bool actor_cast=tagged_2x||bounded_cast||exact||policy==Policy::InteractiveBasicDoorGradeOnly2xWorldAndActorShadows;
        const bool static_world=actor_cast||policy==Policy::InteractiveBasicDoorGradeOnly2xStaticWorldShadows;
        const bool supersample=(!bounded_cast&&static_world)||policy==Policy::InteractiveBasicDoorGradeOnly2xNoShadows;
        if((policy!=Policy::GradeOnly1xNoShadows&&policy!=Policy::InteractiveBasicDoorGradeOnly1xNoShadows&&!bounded&&!supersample)||!scene){
            error="Explicit reviewed inspection policy and scene required.";return {};}
        if(!Validate(*scene,policy,error))return {};
        const auto& original=scene->verified_owner->SelectedFidelity();
        if(!Digest(original.signed_preset_sha256)||!Digest(original.signed_ramp_sha256)){
            error="Verified selected Fidelity identity absent.";return {};
        }
        if(supersample&&(!original.runtime_supersample||original.viewport_samples!=1)){
            error=tagged_2x?"Bounded tagged physical 2x requires original signed runtime supersample and single sample.":"Reviewed interactive 2x requires original signed runtime supersample and single sample.";return {};
        }
        if(bounded_cast&&original.viewport_samples!=1){
            error="Bounded 1x casting requires the original signed single-sample profile.";return {};
        }
        const auto effective=original.EffectiveSceneShadows();
        if(static_world&&(!effective||effective->strength<=0.F)){
            error=tagged_2x?"Bounded tagged physical 2x requires positive signed base shadow request.":bounded_cast?"Bounded 1x casting requires positive signed base shadow request.":"Reviewed interactive static-world 2x requires positive signed base shadow request.";return {};
        }
        if(actor_cast&&(!effective||!effective->actor_cast)){
            error=tagged_2x?"Bounded tagged physical 2x requires positive signed base actor cast.":bounded_cast?"Bounded 1x casting requires positive signed base actor cast.":"Reviewed interactive world/actor shadow 2x requires positive signed base actor cast.";return {};
        }
        Omission omitted;omitted.selected_id=original.id;omitted.preset_sha256=original.signed_preset_sha256;omitted.ramp_sha256=original.signed_ramp_sha256;
        omitted.runtime_supersample=original.runtime_supersample&&!supersample;omitted.msaa=original.viewport_samples!=1;
        const auto record=[&](std::string id,const NativeSceneShadowStyle& s){
            if(!static_world&&s.strength>0.F){omitted.static_shadows=true;omitted.shadow_channels.push_back(id);}
            if(!actor_cast&&s.actor_cast){omitted.actor_cast=true;omitted.actor_cast_channels.push_back(std::move(id));}
        };
        if(const auto s=original.EffectiveSceneShadows())record("base",*s);
        for(const auto& m:original.scene_moods)record(m.id,m.shadows);
        if(tagged_2x&&(omitted.runtime_supersample||omitted.msaa||omitted.static_shadows||omitted.actor_cast||
            !omitted.shadow_channels.empty()||!omitted.actor_cast_channels.empty())){
            error="Bounded tagged physical 2x requires all requested shadow/supersample channels preserved.";return {};
        }
        if(exact){
            // Only this verified binding can call the private alias issuer.
            // No signed relabelled Copy: the profile really lives inside the
            // same verified byte-closure ownership control block.
            auto source=NativeOwnedFidelityGradeSource::AliasVerifiedClassic(
                std::shared_ptr<const NativeFidelityProfile>(scene->verified_owner,&original),error);
            if(!source)return {};
            if(&source->Profile()!=&original||omitted.runtime_supersample||omitted.msaa||
                omitted.static_shadows||omitted.actor_cast||!omitted.shadow_channels.empty()||!omitted.actor_cast_channels.empty()){
                error="Exact selected Classic profile cannot be omitted or relabelled.";return {};
            }
            error.clear();return Ptr(new NativeReviewedInspectionBinding(std::move(scene),std::move(source),std::move(omitted),policy));
        }
        auto diagnostic=original;
        // Preserve effective actor key BEFORE removing scene shadow state;
        // otherwise the old fallback from IndependentActorKeyLight changes.
        diagnostic.actor_key_light=original.IndependentActorKeyLight();
        diagnostic.id=tagged_2x?"reviewed-bounded-tagged-world-actor-shadows-2x":tagged&&bounded_cast?"reviewed-bounded-tagged-world-actor-shadows-1x":tagged?"reviewed-bounded-tagged-inspection-grade-only-1x":bounded_cast?"reviewed-bounded-inspection-world-actor-shadows-1x":bounded?"reviewed-bounded-inspection-grade-only":actor_cast?"reviewed-inspection-world-actor-shadows-2x":
            static_world?"reviewed-inspection-static-world-2x":
            supersample?"reviewed-inspection-grade-only-2x":"reviewed-inspection-grade-only";
        diagnostic.label="Unsigned reviewed-source inspection";
        diagnostic.signed_preset_sha256.clear();diagnostic.signed_ramp_sha256.clear();
        diagnostic.viewport_samples=1;diagnostic.runtime_supersample=supersample;
        if(actor_cast){
            // Retain every authored base, override and mood shadow field,
            // including casting. This is still an unsigned diagnostic plan.
        }else if(static_world){
            // Preserve exact signed numeric world-shadow styles and override
            // precedence, only omit actor casting. Door semantics stay legacy.
            if(diagnostic.scene_shadows)diagnostic.scene_shadows->actor_cast=false;
            if(diagnostic.scene_shadow_override)diagnostic.scene_shadow_override->actor_cast=false;
            for(auto& mood:diagnostic.scene_moods)mood.shadows.actor_cast=false;
        }else{
            diagnostic.scene_shadows.reset();diagnostic.scene_shadow_override.reset();
            for(auto& mood:diagnostic.scene_moods){mood.shadows.strength=0.F;mood.shadows.actor_cast=false;}
        }
        auto grade=NativeOwnedFidelityGradeSource::Copy(diagnostic,error);
        if(!grade||(bounded_cast?!grade->Technical1xWorldAndActorShadowCompatible():actor_cast?!grade->Technical2xWorldAndActorShadowCompatible():
            static_world?!grade->Technical2xStaticWorldShadowCompatible():
            supersample?!grade->Technical2xNoShadowCompatible():!grade->Technical1xNoShadowCompatible())){error="Unsupported unsigned inspection grade.";return {};}
        std::vector<std::string> slots;
        if(bounded){
            slots.reserve(scene->actors->owners->actors.size());
            slots.push_back("primary");
            for(const auto& actor:scene->actors->owners->actors)if(actor.id!="primary")slots.push_back(actor.id);
            if(slots.size()!=scene->actors->owners->actors.size()){
                error="Invalid actual bounded active slot count.";return {};
            }
        }
        error.clear();return Ptr(new NativeReviewedInspectionBinding(std::move(scene),std::move(grade),std::move(omitted),policy,std::move(slots)));
    }catch(const std::exception& e){error=e.what();return {};}
}
NativeReviewedInspectionBinding::Prepared NativeReviewedInspectionBinding::Prepare(
    std::shared_ptr<const NativeCpuScenePresentation> scene,NativeOwnedGradeSelection channel,
    std::string_view mood,Prepared prior,std::string& error)const
{
    try{
        if(!scene||scene->verified_owner!=bound_->verified_owner||!scene->actors||
            scene->actors->owners!=bound_->actors->owners||scene->actors->actor_snapshot_revision!=bound_->actors->actor_snapshot_revision||
            (prior&&prior->grade_->Source()!=grade_)){
            error="Foreign verified source or actor session epoch.";return {};
        }
        if(policy_==Policy::InteractiveBasicDoorExactSelectedClassic2xValidation&&
            (!UsesExactSignedProfile()||&grade_->Profile()!=&scene->verified_owner->SelectedFidelity())){
            error="Exact selected Classic source profile identity mismatch.";return {};
        }
        const auto& previous=prior?prior->scene_:bound_;
        if(scene->tick<previous->tick||(scene->tick==previous->tick&&scene!=previous)){
            error="Stale or inconsistent verified scene tick.";return {};
        }
        auto doors=Validate(*scene,policy_,error);
        if(!doors)return {};
        if((policy_==Policy::BoundedCpuTaggedGradeOnly1xNoShadows||policy_==Policy::BoundedCpuTaggedGradeOnly1xWorldAndActorShadows||
            policy_==Policy::BoundedCpuTaggedGradeOnly2xWorldAndActorShadows)&&(channel!=NativeOwnedGradeSelection::Base||!mood.empty())){
            error="Bounded tagged physical inspection currently admits Base only.";return {};
        }
        if(policy_==Policy::BoundedCpuGradeOnly1xWorldAndActorShadows&&
            (channel!=NativeOwnedGradeSelection::Base||!mood.empty())){
            error="Bounded 1x casting currently admits Base only.";return {};
        }
        if((policy_==Policy::GradeOnly1xNoShadows||policy_==Policy::BoundedCpuGradeOnly1xNoShadows||
            policy_==Policy::BoundedCpuGradeOnly1xWorldAndActorShadows||policy_==Policy::BoundedCpuTaggedGradeOnly1xNoShadows||
            policy_==Policy::BoundedCpuTaggedGradeOnly1xWorldAndActorShadows||policy_==Policy::BoundedCpuTaggedGradeOnly2xWorldAndActorShadows)&&*scene->world!=*bound_->world){error="Verified basic Door world changed from bound static state.";return {};}
        auto plan=NativeOwnedFidelityGradePlan::Resolve(grade_,channel,mood,prior?prior->grade_:nullptr,error);
        if(!plan)return {};
        error.clear();return Prepared(new Candidate(std::move(scene),std::move(plan),std::move(*doors)));
    }catch(const std::exception& e){error=e.what();return {};}
}
