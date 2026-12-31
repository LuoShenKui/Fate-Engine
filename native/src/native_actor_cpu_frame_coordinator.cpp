#include "native_actor_cpu_frame_coordinator.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace {
using V=std::array<float,3>;
bool Finite(const auto& values){return std::ranges::all_of(values,[](float v){return std::isfinite(v);});}
bool FinitePose(std::span<const CharacterMatrix> pose)
{return !pose.empty()&&std::ranges::all_of(pose,[](const auto& m){return Finite(m);});}
bool FiniteClothStep(const NativeJoltGarment::StepResult& step)
{
    // All actual floating solver metrics, not just the legacy gate subset.
    // No acceptance threshold changes; invalid metrics prevent publication.
    return Finite(std::array{step.pin_error,step.max_displacement,step.max_edge_strain,step.min_capsule_clearance,
        step.worst_edge_rest,step.worst_edge_error,step.reference_edge_strain});
}
bool Fail(std::string& error,std::string_view why){error=why;return false;}
bool SameFace(std::span<const CharacterExpressionAmount> live,
    std::span<const NativeActorCpuFrameCoordinator::OwnedExpression> saved)
{
    return std::ranges::equal(live,saved,[](const auto& x,const auto& y){return x.id==y.id&&x.weight==y.weight;});
}

}

bool NativeActorCpuFrameCoordinator::ValidateBindings(std::string& error)const
{
    if(!motion_.MultiActorCpu()||!motion_.MatchesProject(&project_)||!simulations_.MatchesOwners(motion_,physics_)||
        motion_.Size()<1||motion_.Size()>NativeActorMotionRegistry::max_cpu_actors||motion_.Size()!=simulations_.Size())
        return Fail(error,"Coordinator requires exact sealed opt-in CPU owners.");
    for(const auto& id:motion_.ActorIds()){
        const auto* b=motion_.Binding(id);
        const bool primary=id==NativeActorMotionRegistry::PrimaryId;
        if(!b||!b->character||!b->character_locomotion||!b->character_walk_support||
            !b->character_locomotion->walk_cycle_meters||b->character_motion||
            b->character_clip_smear||b->character_clip_hitstop||b->character_practice_hitstop||b->character_sprint||
            b->character_sprint_smear||b->character_sprint_ribbon||b->character_locomotion->sprint_clip||
            b->character_locomotion->turn_steps||!b->character_locomotion->reviewed_move_visual_root_x_curve.empty()||
            (*b->character_walk_support)[0].contact_pivot||(*b->character_walk_support)[1].contact_pivot||
            !b->character_spring_roots.empty()||b->character_pose_hz_by_state||b->character_move_exposure_refinement.Enabled()||
            b->character_stop_swing_clearance_m||b->character_stop_transition_refinement||b->character_move_swing_refinement||
            b->character_turn_drive||b->character_turn_rate_degrees_per_second||b->character_visual_swing_arc||
            !b->character_art_pose_scale.empty()||!CharacterPoseExposure::Accepts(b->character_pose_hz)||
            (b->character_facial_presentation&&b->character_facial_presentation->UsesMotionExpressions())||
            b->character->garment_contacts.size()!=1||!b->character->garment_contacts[0].jolt_cloth||
            b->character->garment_contacts[0].jolt_follow_presented_pose||b->character->garment_contacts[0].under_layer||
            (primary?(!b->character_binds_player||b->character_route_goal.has_value()):
                (b->character_binds_player||!b->character_route_goal||!motion_.AdditionalBinding(id)||
                    motion_.AdditionalBinding(id)->support_sole_material.empty()))||
            !Finite(b->character_position))
            return Fail(error,"Unsupported actor profile for bounded CPU frame coordination.");
    }
    if(!Finite(project_.scene_wind_acceleration.value_or(V{})))return Fail(error,"Invalid scene wind.");
    return true;
}

bool NativeActorCpuFrameCoordinator::Initialize(std::string& error)
{
    if(initialized_||poisoned_||physics_.SimulationTick()!=0)return Fail(error,"Coordinator must initialize once before the first tick.");
    if(!ValidateBindings(error))return false;
    const auto initial=NativeActorFrameInputs::CaptureForMultiActorCpu(motion_,physics_);
    if(!initial||initial->Size()!=motion_.Size()||!initial->Find("primary"))
        return Fail(error,"Coordinator initial physical ownership is incomplete.");
    for(const auto& id:motion_.ActorIds()){
        const auto* s=motion_.Find(id);const auto* f=initial->Find(id);
        if(!s||!f||!Finite(f->feet)||!s->motion.WorldPose().empty()||simulations_.Cloth(id)||simulations_.RoutedSupport(id)||
            !s->display_pose.empty()||!s->display_cloth.empty()||!s->display_face.empty()||s->facial_seconds!=0.)
            return Fail(error,"Coordinator requires fresh actor simulation owners.");
    }
    // From this point initialization mutates real solver resources. A
    // partial failure cannot be retried as if nothing happened.
    poisoned_=true;
    try{
        // Copy exact loaded assets and immutable binding identities into a
        // unique cohort token before any real solver initialization.
        auto owners=std::make_shared<OwnerSet>();
        owners->scene_runtime_sha256=project_.scene_runtime_sha256;owners->recipe_sha256=project_.recipe_sha256;
        owners->actors.reserve(motion_.Size());
        for(const auto& id:motion_.ActorIds()){
            const auto* binding=motion_.Binding(id);const auto& garment=binding->character->garment_contacts.front();
            if(garment.stream>=binding->character->vertex_streams.size()||
                binding->character->vertex_streams[garment.stream].empty())
                return Fail(error,"Invalid sealed actor garment stream.");
            owners->actors.push_back({id,binding->character,binding->character_locomotion,
                binding->character_runtime_sha256,binding->character_material_sha256,binding->character_identity_sha256,
                0,garment.stream,binding->character->vertex_streams[garment.stream].size()});
        }
        for(const auto& id:motion_.ActorIds()){
            auto* s=motion_.Find(id);const auto* b=motion_.Binding(id);
            if(!s->motion.InitializeLocomotion(*b->character,*b->character_locomotion)||
                !simulations_.BindCloth(id,0,s->motion.WorldPose()))return Fail(error,"Coordinator Ozz/cloth initialization failed.");
            if(id=="primary")s->yaw=CharacterSpawnFacingYaw(b->character->faces_negative_z,project_.player_spawn_facing_degrees);
            else{
                const auto& goal=*b->character_route_goal;
                s->yaw=CharacterFacingYaw(b->character->faces_negative_z,goal[0]-b->character_position[0],goal[2]-b->character_position[2]);
                if(!simulations_.BindRoutedSupport(id))return Fail(error,"Coordinator routed support initialization failed.");
            }
        }
        for(unsigned i=0;i<2;++i)
            if(!primary_support_[i].Bind(project_.character->node_parents,(*project_.character_walk_support)[i]))
                return Fail(error,"Coordinator primary support initialization failed.");
        if(!NativeSupportSkin::Disjoint(primary_support_[0],primary_support_[1]))return Fail(error,"Overlapping primary support chains.");
        previous_primary_=initial->Find("primary")->feet;
        for(unsigned a=0;a<3;++a)previous_primary_[a]+=project_.character_position[a];
        previous_yaw_=motion_.Find("primary")->yaw;
        sealed_=std::move(owners);initialized_=true;poisoned_=false;error.clear();return true;
    }catch(const std::exception& ex){error=ex.what();return false;}
}

std::optional<NativeActorCpuFrameCoordinator::FrameReceipt> NativeActorCpuFrameCoordinator::Advance(
    std::string& error,const ObservePrepared& observe)
{
    if(!initialized_||poisoned_){error="Coordinator uninitialized or poisoned; rebuild the session.";return {};}
    const auto tick=physics_.CompletedPresentationTick();
    if(!tick||*tick!=published_tick_+1){error="Coordinator requires exactly one new successful physical tick.";return {};}
    const auto inputs=NativeActorFrameInputs::CaptureForMultiActorCpu(motion_,physics_);
    if(!inputs||inputs->Size()!=motion_.Size()||!sealed_||sealed_->actors.size()!=motion_.Size()||
        sealed_->scene_runtime_sha256!=project_.scene_runtime_sha256||sealed_->recipe_sha256!=project_.recipe_sha256||
        bool(latest_)!=bool(published_tick_)||(latest_&&(!latest_->physical||latest_->physical->tick!=published_tick_||latest_->physical->owners!=sealed_))){
        error="Coordinator physical or sealed owner identity changed.";return {};
    }
    constexpr float dt=1.F/60.F;
    std::size_t owner_index=0;
    for(const auto& id:motion_.ActorIds()){
        const auto* f=inputs->Find(id);const auto* s=motion_.Find(id);const auto* cloth=simulations_.Cloth(id);
        const auto* binding=motion_.Binding(id);const auto& owner=sealed_->actors[owner_index++];
        const auto* prior=latest_?latest_->physical->Find(id):nullptr;
        if(owner.id!=id||!binding||binding->character!=owner.asset||binding->character_locomotion!=owner.locomotion||
            binding->character_runtime_sha256!=owner.runtime_sha256||binding->character_material_sha256!=owner.material_sha256||
            binding->character_identity_sha256!=owner.identity_sha256||!cloth||cloth->GarmentIndex()!=owner.garment_contact||
            (latest_&&(!s||!prior||!prior->raw_cloth||!prior->face||!prior->cloth_driver_pose||
                prior->pose!=s->display_pose||*prior->raw_cloth!=s->display_cloth||!SameFace(s->display_face,*prior->face)))){
            error="Coordinator exact sealed binding or previous display identity changed.";return {};
        }
        if(!f||!s||!cloth||!Finite(f->feet)||!std::isfinite(std::hypot(f->motion.world_x,f->motion.world_z))||
            f->sprint_applied||f->sprint_sequence||f->turn_drive||!FinitePose(s->motion.WorldPose())||
            !motion_.Binding(id)||s->motion.WorldPose().size()!=motion_.Binding(id)->character->bind_world.size()||
            !std::isfinite(s->yaw)||!std::isfinite(s->facial_seconds)||cloth->Steps()!=published_tick_*2||
            (id!="primary"&&!simulations_.RoutedSupport(id))){
            error="Coordinator incomplete, unsupported or externally advanced actor frame.";return {};
        }
    }
    struct Pending {
        NativeActorMotionState* state{};
        ActorReceipt receipt;
        std::vector<CharacterMatrix> pose;
        std::vector<V> cloth;
        std::vector<CharacterExpressionAmount> face;
    };
    // All publication values are prepared privately. Any failure after this
    // point poisons the coordinator; live simulation cannot be rolled back.
    // Previously committed display buffers remain unchanged.
    poisoned_=true;
    try{
        std::vector<Pending> pending;pending.reserve(motion_.Size());
        FrameReceipt result{*tick,*inputs,{},{}};result.actors.reserve(motion_.Size());
        auto complete=std::shared_ptr<NativeActorPhysicalPresentation>(new NativeActorPhysicalPresentation);
        auto snapshot=std::make_shared<PresentationSnapshot>();snapshot->inputs=*inputs;
        complete->owners=sealed_;complete->tick=*tick;complete->actor_snapshot_revision=physics_.ActorSnapshotRevision();
        complete->actors.reserve(motion_.Size());
        std::size_t prepared_index=0;
        const auto fail=[&](std::string_view why)->std::optional<FrameReceipt>{error=why;return {};};
        for(const auto& id:motion_.ActorIds()){
            const auto* f=inputs->Find(id);auto* s=motion_.Find(id);auto* cloth=simulations_.Cloth(id);
            const auto* binding=motion_.Binding(id);
            Pending next;next.state=s;next.receipt.id=id;
            ActorPresentation row;
            const auto& owner=sealed_->actors[prepared_index++];
            V origin=f->feet;
            if(id=="primary")for(unsigned a=0;a<3;++a)origin[a]+=project_.character_position[a];
            const float speed=std::hypot(f->motion.world_x,f->motion.world_z);
            if(speed>(id=="primary"?.08F:.05F))s->yaw=CharacterFacingYaw(binding->character->faces_negative_z,f->motion.world_x,f->motion.world_z);
            if(!s->motion.AdvanceLocomotion(dt,speed,f->motion.grounded,false))return fail("Coordinator measured Ozz step failed.");
            const bool publish=s->exposure.PublishThisFrame(1./60.);
            if(publish&&binding->character_facial_presentation)
                next.face=SampleFacialPresentation(*binding->character_facial_presentation,s->facial_seconds);
            s->facial_seconds+=dt;
            if(!cloth->Advance(s->motion.WorldPose(),{origin,s->yaw},dt,project_.scene_wind_acceleration.value_or(V{}))||
                cloth->Steps()!=*tick*2)return fail("Coordinator measured 120Hz cloth step failed.");
            row.live_cloth_steps=cloth->Steps();
            row.live_cloth_step=cloth->LastStep();row.live_mapped_strain=cloth->MappedStrain();
            if(publish){
                next.cloth=cloth->DisplayMesh();
                row.exposure_tick=*tick;row.cloth_steps_at_exposure=row.live_cloth_steps;
                row.cloth_step_at_exposure=row.live_cloth_step;row.mapped_strain_at_exposure=row.live_mapped_strain;
                const auto drive=s->motion.WorldPose();
                row.cloth_driver_pose=std::make_shared<const std::vector<CharacterMatrix>>(drive.begin(),drive.end());
                row.raw_cloth=std::make_shared<const std::vector<V>>(next.cloth);
                std::vector<OwnedExpression> face;face.reserve(next.face.size());
                for(const auto& x:next.face)face.push_back({std::string(x.id),x.weight});
                row.face=std::make_shared<const std::vector<OwnedExpression>>(std::move(face));
            }else{
                // Physics advances, exposure does not. Never recapture the
                // newer live solver or alias mutable legacy display buffers.
                const auto* previous=latest_?latest_->physical->Find(id):nullptr;
                if(!previous)return fail("Coordinator held without an earlier actual exposure.");
                row.exposure_tick=previous->exposure_tick;row.cloth_steps_at_exposure=previous->cloth_steps_at_exposure;
                row.cloth_step_at_exposure=previous->cloth_step_at_exposure;row.mapped_strain_at_exposure=previous->mapped_strain_at_exposure;
                row.cloth_driver_pose=previous->cloth_driver_pose;row.raw_cloth=previous->raw_cloth;row.face=previous->face;
            }
            unsigned supports=0;
            if(auto* support=simulations_.RoutedSupport(id)){
                if(!support->Advance(s->motion.WorldPose(),s->motion.WalkPoseSample(),origin,s->yaw,dt,f->motion.grounded,publish))
                    return fail("Coordinator measured routed support failed.");
                next.pose.assign(support->Pose().begin(),support->Pose().end());supports=support->Changed();
            }else{
                if(publish){primary_base_.assign(s->motion.WorldPose().begin(),s->motion.WorldPose().end());primary_shown_=s->motion.WalkPoseSample();}
                const bool cut=std::hypot(origin[0]-previous_primary_[0],origin[1]-previous_primary_[1],origin[2]-previous_primary_[2])>.35F||
                    std::abs(std::remainder(s->yaw-previous_yaw_,2.F*std::numbers::pi_v<float>))>1.F;
                const float travel=std::hypot(origin[0]-previous_primary_[0],origin[2]-previous_primary_[2]);
                unexposed_=publish||cut?0.F:std::min(.18F,unexposed_+travel);
                const auto sample=s->motion.WalkPoseSample().value_or(CharacterWalkPoseSample{}),
                    shown=primary_shown_.value_or(CharacterWalkPoseSample{});
                const bool eligible=f->motion.grounded&&s->motion.State()==CharacterMotionState::Moving&&
                    sample.state==CharacterMotionState::Moving&&sample.weight>=.95F&&shown.state==CharacterMotionState::Moving&&shown.weight>=.95F;
                next.pose=primary_base_;
                for(auto& support:primary_support_){
                    const auto before=next.pose;
                    const bool applied=support.Apply(next.pose,origin,s->yaw,sample.phase,eligible,cut,
                        s->motion.WorldPose(),std::min(.18F,unexposed_+.015F),HeldSupportTiming{dt,publish});
                    if(!applied&&next.pose!=before)return fail("Coordinator rejected primary support partially mutated pose.");
                    supports+=applied;
                }
                previous_primary_=origin;previous_yaw_=s->yaw;
            }
            const auto& shown_cloth=publish?next.cloth:s->display_cloth;
            if(!FinitePose(next.pose)||next.pose.size()!=owner.asset->bind_world.size()||
                shown_cloth.size()!=owner.garment_vertex_count||!std::ranges::all_of(shown_cloth,[](const auto& v){return Finite(v);})||
                !row.raw_cloth||!row.face||!row.cloth_driver_pose||!FinitePose(*row.cloth_driver_pose)||
                row.cloth_driver_pose->size()!=owner.asset->bind_world.size()||row.raw_cloth->size()!=owner.garment_vertex_count||
                !row.exposure_tick||row.exposure_tick>*tick||row.cloth_steps_at_exposure!=row.exposure_tick*2||
                !FiniteClothStep(row.live_cloth_step)||!FiniteClothStep(row.cloth_step_at_exposure)||
                !std::isfinite(row.live_mapped_strain)||!std::isfinite(row.mapped_strain_at_exposure)||
                !std::ranges::all_of(*row.face,[](const auto& x){return !x.id.empty()&&std::isfinite(x.weight);})||
                !std::ranges::all_of(next.face,[](const auto& x){return std::isfinite(x.weight);}))
                return fail("Coordinator missing or nonfinite pose, cloth or metric publication.");
            next.receipt.origin=origin;next.receipt.yaw=s->yaw;next.receipt.speed=speed;
            next.receipt.published=publish;next.receipt.support_changed=supports;
            row.receipt=next.receipt;row.pose=next.pose;
            complete->actors.push_back(std::move(row));
            result.actors.push_back(next.receipt);pending.push_back(std::move(next));
            if(observe)observe(id,std::as_const(motion_),std::as_const(simulations_));
            if(physics_.CompletedPresentationTick()!=tick)return fail("Physical tick changed during actor preparation.");
        }
        if(complete->actors.size()!=sealed_->actors.size()||physics_.ActorSnapshotRevision()!=complete->actor_snapshot_revision)
            return fail("Coordinator complete snapshot ownership changed.");
        // No mutable alias to the complete snapshot survives publication.
        snapshot->physical=std::move(complete);result.snapshot=std::move(snapshot);
        // All allocations/validation are finished. Swap complete display
        // buffers on the single game thread; no partial frame publication.
        for(auto& next:pending){
            next.state->display_pose.swap(next.pose);
            if(next.receipt.published){
                next.state->display_cloth.swap(next.cloth);
                next.state->display_face.swap(next.face);
            }
        }
        latest_=result.snapshot;published_tick_=*tick;poisoned_=false;error.clear();return result;
    }catch(const std::exception& ex){error=ex.what();return {};}
}
