#include "native_reviewed_classic_causal_result.h"
#include "native_verified_physical_scene.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace fate::npr::reviewed_classic {
namespace {
bool KnownMask(std::string_view mood,std::string_view role){
    return (mood=="sunset-backlight"&&(role=="beta"||role=="primary"))||
           (mood=="extreme-dramatic"&&(role=="alpha"||role=="primary"));
}
bool RoleSound(const RoleObservation& r){
    return r.visible>=16&&r.visible<=raw_pixels&&r.core>=16&&r.core<=r.visible&&
        r.same<=r.core&&r.same*100>=r.core*99&&r.positive<=raw_pixels&&r.marginal<=r.positive;
}
bool MaskSound(const MaskChecks& m){
    return m.named_ranges==2&&m.eligible_bounds_compared==14&&m.eligible_bounds_mismatch==0&&
        m.compared_fits==7&&m.fit_mismatch==0&&m.replay_fits==7&&m.replay_fit_mismatch==0&&
        m.replay_images==7&&m.replay_pixels==7*raw_pixels&&m.replay_pixel_mismatch==0&&
        m.common_receiver_pixels>100&&m.common_receiver_pixels<=raw_pixels&&m.receiver_alpha_mismatch==0&&
        std::ranges::all_of(m.alternate_positive,[&](auto n){return n<=m.common_receiver_pixels;})&&
        std::ranges::all_of(m.alternate_marginal,[&](auto n){return n<=m.common_receiver_pixels;});
}
bool OriginalMaskControlsSound(std::string_view mood,const MaskChecks& m){
    const bool dramatic=mood=="extreme-dramatic";
    if(!dramatic&&mood!="sunset-backlight")return false;
    for(unsigned i=0;i<roles.size();++i){
        // Exact original positive role control from the approved actual
        // same-source causal proof. Missing rows remain exact zero/zero.
        const auto expected=KnownMask(mood,roles[i])?0U:(dramatic?5073U:834U);
        if(m.original_positive[i]!=expected||m.original_marginal[i]!=expected||
            m.alternate_marginal[i]>m.alternate_positive[i])return false;
    }
    return true;
}
bool BoundedMonoCamera(const CameraPlacement& c){
    const auto bounded=[](const auto& v){return std::ranges::all_of(v,[](float x){return std::isfinite(x)&&std::abs(x)<=128.F;});};
    return c.follow&&!c.stereo&&bounded(c.eye)&&bounded(c.target);
}
bool CameraSound(const CameraPlacement& c){
    return c.eye==std::array<float,3>{0.F,11.5F,-1.7F}&&
        c.target==std::array<float,3>{-1.5F,1.F,0.F}&&c.follow&&!c.stereo;
}
using Scene=std::shared_ptr<const NativeCpuScenePresentation>;
bool CaptureSound(const Capture& c,const Scene& s,std::string_view actor,std::string_view world,
    bool calibrated=true,unsigned w=width,unsigned h=height){
    const auto logical=std::size_t(w)*h;
    if(!c.prepared||!s||c.prepared->Scene()!=s||!s->verified_owner||!s->actors||!s->world||
        !c.prepared->Grade()||!c.prepared->Grade()->Source()->ExactClassic2xValidationCompatible())return false;
    const auto& p=*c.prepared->Grade();
    if(&p.Source()->Profile()!=&s->verified_owner->SelectedFidelity()||
        p.ActorGrade().mood!=actor||p.SceneGrade().mood!=world||
        (calibrated?!CameraSound(c.camera):!BoundedMonoCamera(c.camera))||
        !c.frame||!c.revision||c.logical_width!=w||c.logical_height!=h||
        c.raster_width!=2*w||c.raster_height!=2*h||
        c.compared_logical_pixels!=logical||c.compared_raw_pixels!=4*logical||
        c.mixed<16||c.mixed>logical||c.nonuniform<16||c.nonuniform>logical||c.max_resolve_error>1||
        !c.static_builds||!std::ranges::all_of(c.caster_builds,[](auto n){return n>0;})||
        !std::ranges::all_of(c.final_garment_vertices,[](auto n){return n>0;})||
        !std::ranges::all_of(c.peer_body_triangles,[](auto n){return n>0;}))return false;
    constexpr std::uint16_t invalid=0xffff;
    std::set<std::uint16_t> maps{c.static_map,c.caster_map[0],c.caster_map[1],c.caster_map[2]};
    if(maps.size()!=4||maps.contains(invalid))return false;
    const auto zero=[](const auto& a){return std::ranges::all_of(a,[](auto n){return n==0;});};
    return zero(c.signed_pairs)&&zero(c.full_body_pairs)&&zero(c.peer_pairs);
}
bool FrameSound(const CastFrame& f){
    return f.outside>100&&f.outside<=raw_pixels&&f.union_mismatch==0&&f.alpha_mismatch==0&&
        std::ranges::all_of(f.role,RoleSound)&&
        std::ranges::all_of(f.role,[&](const auto& r){return r.positive<=f.outside;});
}
bool SceneSound(const Scene& s){
    if(!s||!s->verified_owner||s->technical_owner||!s->interactive_basic_door||!s->actors||!s->world||
        s->verified_owner->ReviewedProjectSha256()!=project_sha||s->verified_owner->RenderAdmissionAllowed()||
        !s->tick||s->actors->tick!=s->tick||!s->actors->owners||s->actors->actors.size()!=roles.size()||
        s->actors->owners->actors.size()!=roles.size()||s->world->doors.size()!=2||!s->world->triggers.empty()||
        s->world->recipe_sha256!=s->actors->owners->recipe_sha256||
        s->world->scene_runtime_sha256!=s->actors->owners->scene_runtime_sha256)return false;
    for(unsigned i=0;i<roles.size();++i)
        if(s->actors->actors[i].receipt.id!=roles[i]||s->actors->owners->actors[i].id!=roles[i])return false;
    return KnownB4DoorRows(*s->world);
}
bool SameEpoch(const Scene& a,const Scene& b){
    return SceneSound(a)&&SceneSound(b)&&a->verified_owner==b->verified_owner&&
        a->actors->owners==b->actors->owners&&a->actors->actor_snapshot_revision==b->actors->actor_snapshot_revision;
}
bool SmokeSound(const SmokeEvidence& e,const Scene& closed,const Scene& open){
    if(!SameEpoch(closed,e.final)||!e.paused_before||e.paused_before!=e.paused_after||
        !SameEpoch(closed,e.paused_before)||e.committed_frames<4||e.resized_frames<2||
        e.resized_frames>e.committed_frames||e.moved_rgb_pixels<16||e.moved_rgb_pixels>logical_pixels||
        *closed->world!=*e.final->world)return false;
    using I=NativeInteractiveDoorTickOutcome::Intent;
    using O=NativeInteractiveDoorTickOutcome::Outcome;
    constexpr std::array<I,6> intents{I::Interact,I::SetUnlocked,I::Interact,I::Interact,I::Interact,I::SetLocked};
    constexpr std::array<bool,6> locked{true,false,false,false,false,true},opened{false,false,true,true,false,false};
    std::uint64_t tick=closed->tick,sequence=0;
    for(unsigned i=0;i<e.door_events.size();++i){
        const auto& s=e.door_events[i];
        if(!SameEpoch(closed,s)||!s->player_door||s->tick<=tick)return false;
        const auto& d=*s->player_door;const auto& world=s->world->doors[0];
        if(d.tick!=s->tick||d.sequence!=sequence+1||d.id!=world.id||d.door!=0||d.intent!=intents[i]||
            d.outcome!=(i==3?O::BlockedByActor:O::RustReply)||bool(d.rust_reply_json)!=(i!=3)||
            world.locked!=locked[i]||world.open!=opened[i])return false;
        tick=s->tick;sequence=d.sequence;
    }
    if(open->tick<e.door_events[2]->tick||open->tick>=e.door_events[4]->tick||e.final->tick<tick)return false;
    const Capture* prior=nullptr;
    for(unsigned i=0;i<e.readbacks.size();++i){
        const auto& c=e.readbacks[i];const auto s=c.prepared?c.prepared->Scene():Scene{};
        if(!SameEpoch(closed,s)||!CaptureSound(c,s,{},{},false,i==3?640U:width,i==3?360U:height)||
            (i==0&&s!=closed)||(i==2&&s!=open)||
            (prior&&(c.frame<=prior->frame||c.revision<=prior->revision)))return false;
        prior=&c;
    }
    return true;
}
bool SameMaps(const Capture& a,const Capture& b){
    return a.static_map==b.static_map&&a.caster_map==b.caster_map;
}
bool RangesSound(const Scene& scene,std::string_view mood){
    const auto& owner=*scene->verified_owner;
    const bool dramatic=mood=="extreme-dramatic";
    if(!dramatic&&mood!="sunset-backlight")return false;
    const auto first=owner.StaticCasterRange(dramatic?"original-street-north":"original-street-south");
    const auto shop=owner.StaticCasterRange("original-street-shop-identity");
    return first&&shop&&first->first_index==(dramatic?660U:14436U)&&first->end_index==(dramatic?14436U:26424U)&&
        shop->first_index==81522&&shop->end_index==86112;
}
}
bool KnownB4DoorRows(const NativeDoorTriggerWorldTable& world){
    if(world.doors.size()!=2||!world.triggers.empty())return false;
    // The exact reviewed B4 fixture has two ordered basic Doors. The
    // interactive target alone may move; the remote control is always closed,
    // unlocked, and at its canonical signed hinge/pose in every observation.
    constexpr std::array<std::string_view,2> ids{"interactive-door","remote-door"};
    constexpr std::array<std::array<float,3>,2> hinges{{{1.9F,-.15F,1.2F},{4.5F,-.15F,2.4F}}};
    for(unsigned i=0;i<ids.size();++i){
        const auto& d=world.doors[i];
        if(d.id!=ids[i]||d.recipe_index!=i||d.door_index!=i||d.hinge!=hinges[i]||
            !d.enabled||!d.has_collision||!d.has_trigger||(d.locked&&d.open)||
            (i==1&&(d.locked||d.open)))return false;
        const auto pose=PoseFromDoorHinge(d.hinge,d.open);
        if(d.center!=pose.center||d.yaw!=pose.yaw)return false;
    }
    return true;
}
Visibility ClassifyRole(std::string_view mood,std::string_view id,const RoleObservation& r,const MaskChecks* mask){
    const auto role=std::ranges::find(roles,id);
    if(role==roles.end()||(!mood.empty()&&std::ranges::find(moods,mood)==moods.end())||!RoleSound(r))return Visibility::Unknown;
    if(r.positive>=16&&r.marginal>=16)return Visibility::DirectVisible;
    if(r.positive||r.marginal||!KnownMask(mood,id)||!mask||!MaskSound(*mask)||!OriginalMaskControlsSound(mood,*mask))return Visibility::Unknown;
    const auto i=std::size_t(role-roles.begin());const auto& m=mask->role[i];
    if(m.restored<16||m.marginal<16||m.marginal>m.restored||m.restored>mask->common_receiver_pixels||
        m.restored!=mask->alternate_positive[i]||m.marginal!=mask->alternate_marginal[i]||
        m.not_already_shaded||m.original_changed||m.alpha_mismatch)return Visibility::Unknown;
    for(unsigned j=0;j<roles.size();++j)
        if(!KnownMask(mood,roles[j])&&(mask->alternate_positive[j]<16||mask->alternate_marginal[j]<16||
            mask->alternate_marginal[j]>mask->alternate_positive[j]||mask->alternate_positive[j]>mask->common_receiver_pixels))return Visibility::Unknown;
    return Visibility::ProvedStaticMasked;
}
std::optional<Receipt> Receipt::Evaluate(const Observation& input,std::string& error){
    const auto reject=[&](std::string why)->std::optional<Receipt>{error=std::move(why);return {};};
    const auto closed=input.base_closed.capture.prepared?input.base_closed.capture.prepared->Scene():Scene{};
    const auto open=input.base_open.capture.prepared?input.base_open.capture.prepared->Scene():Scene{};
    if(!SceneSound(closed)||!SceneSound(open)||closed->tick!=1||open->tick<=closed->tick||
        closed->verified_owner!=open->verified_owner||closed->actors->owners!=open->actors->owners||
        closed->actors->actor_snapshot_revision!=open->actors->actor_snapshot_revision||
        closed->world->doors[0].open||!closed->world->doors[0].locked||!open->world->doors[0].open||open->world->doors[0].locked||
        closed->world->doors[0].center==open->world->doors[0].center||closed->world->doors[0].yaw==open->world->doors[0].yaw)
        return reject("Exact sealed B4 closed/open source and actor epoch required.");
    if(!SmokeSound(input.smoke,closed,open)||!CaptureSound(input.base_closed.capture,closed,{},{})||!CaptureSound(input.base_open.capture,open,{},{})||
        !FrameSound(input.base_closed)||!FrameSound(input.base_open)||input.base_closed.mask||input.base_open.mask||
        !CaptureSound(input.mood_base,closed,{},{})||input.compared_recreated_base_pixels!=raw_pixels||
        input.recreated_base_mismatch||input.caster_cache_hits==0||input.caster_cache_writes<3||input.moved_door_world_pixels<16||input.moved_door_world_pixels>raw_pixels)
        return reject("Base, actual 2x/physical/union/cache or moved Door evidence incomplete.");
    const auto& base=*input.mood_base.prepared->Grade();
    const auto& b0=*input.base_closed.capture.prepared->Grade();
    const auto& b1=*input.base_open.capture.prepared->Grade();
    if(base.ActorGrade()!=b0.ActorGrade()||base.SceneGrade()!=b0.SceneGrade()||
        base.ActorGrade()!=b1.ActorGrade()||base.SceneGrade()!=b1.SceneGrade()||
        !SameMaps(input.base_closed.capture,input.base_open.capture)||
        input.base_closed.capture.static_builds!=1||input.base_open.capture.static_builds!=1)
        return reject("Exact Base grade or immutable static map mismatch.");
    Receipt out;
    out.closed_=input.base_closed.capture.prepared;out.open_=input.base_open.capture.prepared;
    out.project_sha_=closed->verified_owner->ReviewedProjectSha256();
    out.recipe_sha_=closed->world->recipe_sha256;out.runtime_sha_=closed->world->scene_runtime_sha256;
    out.preset_sha_=base.Source()->Profile().signed_preset_sha256;out.ramp_sha_=base.Source()->Profile().signed_ramp_sha256;
    for(unsigned i=0;i<3;++i){
        out.roles_[i]=ClassifyRole({},roles[i],input.base_closed.role[i]);
        out.roles_[3+i]=ClassifyRole({},roles[i],input.base_open.role[i]);
    }
    const Capture* prior=&input.mood_base;
    for(unsigned i=0;i<moods.size();++i){
        const auto& f=input.paired[i];const auto& t=input.transitions[i];const auto id=moods[i];
        if(!CaptureSound(f.capture,closed,id,id)||!FrameSound(f)||
            !CaptureSound(t.actor_only,closed,id,{})||!CaptureSound(t.scene_only,closed,{},id)||
            !CaptureSound(t.reset_from_paired,closed,{},{})||!CaptureSound(t.reset_from_scene,closed,{},{})||
            t.compared_reset_pixels!=raw_pixels||t.reset_paired_mismatch||t.reset_scene_mismatch||
            t.outside<=100||t.outside>raw_pixels||t.world_delta<16||t.world_delta>t.outside||
            t.actor_only_world_mismatch||t.paired_world_mismatch)
            return reject("Incomplete original paired/independent/reset mood evidence.");
        // Captures all from the same resident mood renderer in actual order.
        for(const auto* next:{&t.actor_only,&f.capture,&t.reset_from_paired,&t.scene_only,&t.reset_from_scene}){
            if(next->prepared->Grade()->Source()!=input.mood_base.prepared->Grade()->Source()||
                !SameMaps(input.mood_base,*next)||next->frame<=prior->frame||next->revision<=prior->revision||
                next->static_builds<prior->static_builds||
                (next->prepared->Grade()->SceneGrade().key==prior->prepared->Grade()->SceneGrade().key?
                    next->static_builds!=prior->static_builds:next->static_builds!=prior->static_builds+1))
                return reject("Actual resident mood frame/cache order mismatch.");
            for(unsigned j=0;j<3;++j)if(next->caster_builds[j]<prior->caster_builds[j])return reject("Caster cache counters regressed.");
            prior=next;
        }
        const auto& both=*f.capture.prepared->Grade();const auto& actor=*t.actor_only.prepared->Grade();
        const auto& world=*t.scene_only.prepared->Grade();
        if(actor.ActorGrade()!=both.ActorGrade()||actor.SceneGrade()!=base.SceneGrade()||
            world.ActorGrade()!=base.ActorGrade()||world.SceneGrade()!=both.SceneGrade()||
            t.reset_from_paired.prepared->Grade()->ActorGrade()!=base.ActorGrade()||
            t.reset_from_paired.prepared->Grade()->SceneGrade()!=base.SceneGrade()||
            t.reset_from_scene.prepared->Grade()->ActorGrade()!=base.ActorGrade()||
            t.reset_from_scene.prepared->Grade()->SceneGrade()!=base.SceneGrade())
            return reject("Exact actor/scene channel or Base reset grade mismatch.");
        if(f.mask){
            if(!RangesSound(closed,id)||!OriginalMaskControlsSound(id,*f.mask))
                return reject("Unapproved same-fit blocker intervention or original positive control mismatch.");
            for(unsigned j=0;j<roles.size();++j)
                if(f.mask->original_positive[j]!=f.role[j].positive||f.mask->original_marginal[j]!=f.role[j].marginal)
                    return reject("Same-fit mask controls do not match actual original frame role observations.");
        }
        for(unsigned j=0;j<3;++j){
            if(t.core[j]<16||t.core[j]>raw_pixels||t.scene_same[j]>t.core[j]||t.paired_same[j]>t.core[j]||
                t.scene_same[j]*100<t.core[j]*99||t.paired_same[j]*100<t.core[j]*99||
                !t.actor_delta[j]||t.actor_delta[j]>t.core[j])
                return reject("Actual independent actor/scene pixel isolation failed.");
            out.roles_[6+3*i+j]=ClassifyRole(id,roles[j],f.role[j],f.mask?&*f.mask:nullptr);
        }
    }
    out.strict_direct_=std::ranges::all_of(out.roles_,[](auto s){return s==Visibility::DirectVisible;});
    out.causal_=true;
    for(unsigned i=0;i<6;++i)out.causal_&=out.roles_[i]==Visibility::DirectVisible;
    for(unsigned i=0;i<moods.size();++i)for(unsigned j=0;j<roles.size();++j)
        out.causal_&=out.roles_[6+3*i+j]==(KnownMask(moods[i],roles[j])?Visibility::ProvedStaticMasked:Visibility::DirectVisible);
    error.clear();return out;
}
}
