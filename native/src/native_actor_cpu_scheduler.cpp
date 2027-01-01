#include "native_actor_cpu_scheduler.h"
#include "native_local_draft_preview_source.h"
#include "native_verified_physical_scene.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <utility>

namespace {
using nlohmann::json;
bool Fail(std::string& error,const char* reason){error=reason;return false;}
// Keep Rust string fields typed and fail closed, including pinned
// nlohmann 3.11's asymmetric scalar comparison overloads.
bool StringEquals(const json& value,std::string_view expected)
{return value.is_string()&&value.get_ref<const json::string_t&>()==expected;}

// Same measured legacy interaction range reference, independent of open
// panel orientation or visual model offset. Selection is not authority.
float PlayerDoorDistance(const std::array<float,3>& feet,const std::array<float,3>& hinge)
{return std::hypot(feet[0]-hinge[0]-door_half_size[0],feet[1]-hinge[1],feet[2]-hinge[2]);}

bool ReadDoorState(const json& state,NativeDoorTriggerWorldTable::Door& row)
{
    if(!state.is_object()||state.size()!=5)return false;
    for(const auto* k:{"enabled","locked","open","has_collision","has_trigger"})if(!state.at(k).is_boolean())return false;
    row.enabled=state.at("enabled").get<bool>();row.locked=state.at("locked").get<bool>();row.open=state.at("open").get<bool>();
    row.has_collision=state.at("has_collision").get<bool>();row.has_trigger=state.at("has_trigger").get<bool>();
    // This physical profile owns ordinary colliders only; disabled or
    // collisionless states must not be silently represented as physical.
    if(!row.enabled||!row.has_collision||!row.has_trigger||(row.locked&&row.open))return false;
    const auto pose=PoseFromDoorHinge(row.hinge,!row.locked&&row.open);
    row.center=pose.center;row.yaw=pose.yaw;return true;
}
bool ReadTriggerState(const json& state,NativeDoorTriggerWorldTable::Trigger& row)
{
    if(!state.is_object()||state.size()!=3)return false;
    for(const auto* k:{"enabled","occupied","has_bounds"})if(!state.at(k).is_boolean())return false;
    row.enabled=state.at("enabled").get<bool>();row.occupied=state.at("occupied").get<bool>();row.has_bounds=state.at("has_bounds").get<bool>();
    return row.has_bounds&&(row.enabled||!row.occupied);
}
}

bool NativeActorCpuScheduler::Initialize(std::string& error)
{
    if(initialized_||poisoned_||!coordinator_.ReadyForScheduler(project_,physics_)||
        physics_.SimulationTick()!=0||!physics_.HasExclusiveFixedTickBoundary()||physics_.DoorCount()!=0)
        return Fail(error,"Scheduler requires fresh exclusive physics, coordinator and Door ownership.");
    std::vector<const ProjectBrick*> doors;
    std::map<std::string,const NativeTriggerZone*> triggers;
    std::set<std::string> ids;
    // Same bounded ordinary Door/Trigger profile only. No silently dropped
    // different Brick state; no claim to a general mutable world simulator.
    if(project_.bricks.size()>128U)return Fail(error,"Scheduler bounded Door/Trigger table capacity.");
    for(const auto& brick:project_.bricks){
        if(brick.locked.has_value()==brick.trigger_zone.has_value())
            return Fail(error,"Scheduler requires one supported Door or Trigger per Recipe Brick.");
        if(brick.door_audio)return Fail(error,"Scheduler CPU profile does not support configured Door audio.");
        if(brick.locked.has_value()){
            if(!brick.door_instance_id.empty()&&!ids.insert(brick.door_instance_id).second)
                return Fail(error,"Duplicate stable Door ID.");
            if(!std::ranges::all_of(brick.position,[](float v){return std::isfinite(v);}))
                return Fail(error,"Invalid Door position.");
            doors.push_back(&brick);
        }
        if(brick.trigger_zone){
            const auto& z=*brick.trigger_zone;
            if(z.instance_id.empty()||!ids.insert(z.instance_id).second)
                return Fail(error,"Duplicate or empty stable Trigger ID.");
            triggers.emplace(z.instance_id,&z);
        }
    }
    if(doors.size()>64U||triggers.size()>64U)return Fail(error,"Scheduler bounded Door/Trigger row capacity.");
    if(interactive_basic_door_&&(!verified_owner_||capture_technical_scene_||doors.empty()||!triggers.empty()||
        std::ranges::any_of(doors,[](const auto* door){return door->door_instance_id.empty();})))
        return Fail(error,"Interactive Door requires verified named basic Door source.");
    bool actions=false;
    for(const auto& [id,zone]:triggers)for(const auto* target:{&zone->enter_door,&zone->leave_door}){
        if(target->empty())continue;
        if(std::ranges::none_of(doors,[&](const auto* d){return d->door_instance_id==*target;}))
            return Fail(error,"Trigger action target is not a stable Door ID.");
        actions=true;
    }
    // An opaque presentation token must not claim a different geometry from
    // the actual Jolt static room constructed before scheduler initialization.
    // Run before starting Rust or creating any Door.
    if(local_draft_owner_&&(verified_owner_||capture_technical_scene_||interactive_basic_door_||
        local_draft_owner_->project_.get()!=&project_||!project_.bricks.empty()||!doors.empty()||!triggers.empty()||
        actions||local_draft_owner_->ActorCount()!=project_.additional_actors.size()+1||!physics_.StaticGeometryMatches(project_.geometry)))
        return Fail(error,"Local draft owner differs from exact supported CPU scene binding.");
    if(verified_owner_&&(capture_technical_scene_||verified_owner_->project_.get()!=&project_||
        !triggers.empty()||actions||!std::ranges::all_of(project_.bricks,[](const auto& brick){
            return brick.id=="fate.door.basic"&&brick.version=="0.1.1"&&brick.locked.has_value()&&
                !brick.trigger_zone&&!brick.door_audio;
        })||!physics_.StaticGeometryMatches(project_.geometry)))
        return Fail(error,"Verified scene owner differs from exact supported CPU scene binding.");
    if(capture_technical_scene_&&!physics_.StaticGeometryMatches(project_.geometry))
        return Fail(error,"Technical scene geometry differs from actual static collision room.");
    // Starting Rust and creating real colliders cannot be transactionally
    // undone; a partially initialized bridge must be discarded.
    poisoned_=true;
    try{
        if(!kernel_.Start(project_))return Fail(error,"Scheduler Rust world start failed.");
        doors_=std::move(doors);triggers_=std::move(triggers);has_actions_=actions;
        auto initial=ReadWorldTable(nullptr);
        if(!initial)return Fail(error,"Scheduler actual initial Rust world table invalid.");
        for(const auto& door:initial->doors)
            if(!physics_.SetDoorPose({door.center,door.yaw},door.door_index)||!physics_.DoorPoseMatches({door.center,door.yaw},door.door_index))
                return Fail(error,"Scheduler initial authoritative Door collider failed.");
        initial_world_=std::move(initial);
        if(capture_technical_scene_)
        {
            // Exact flattened geometry, including static placements, with
            // deep-owned shared texture/UV payloads and preserved alias groups.
            auto geometry=std::make_shared<SceneGeometry>(project_.geometry);
            std::map<const SceneGeometry::EmbeddedImage*,std::shared_ptr<const SceneGeometry::EmbeddedImage>> images;
            std::map<const std::vector<std::array<float,2>>*,std::shared_ptr<const std::vector<std::array<float,2>>>> uv;
            for(auto& range:geometry->texture_ranges)
            {
                if(!range.image||!range.corners)return Fail(error,"Technical scene has invalid texture owner.");
                auto& image=images[range.image.get()];
                if(!image)image=std::make_shared<const SceneGeometry::EmbeddedImage>(*range.image);
                auto& corners=uv[range.corners.get()];
                if(!corners)corners=std::make_shared<const std::vector<std::array<float,2>>>(*range.corners);
                range.image=image;range.corners=corners;
            }
            if(!physics_.StaticGeometryMatches(*geometry))
                return Fail(error,"Technical scene captured collision geometry no longer matches actual static room.");
            auto owner=std::shared_ptr<NativeTechnicalSceneOwner>(new NativeTechnicalSceneOwner);
            owner->geometry=std::move(geometry);owner->initial_world=initial_world_;
            technical_owner_=std::move(owner);
        }
        actor_revision_=physics_.ActorSnapshotRevision();
        initialized_=true;poisoned_=false;error.clear();return true;
    }catch(const std::exception& ex){error=ex.what();return false;}
}

std::shared_ptr<const NativeDoorTriggerWorldTable> NativeActorCpuScheduler::ReadWorldTable(const TickEvents* events)
{
    // Read actual complete Rust state once at init and each supported fixed
    // tick, not an inferred state assembled only from potentially missing
    // edges. Compare against previous complete table + exact event receipts
    // to ensure intermediate ordered actions/colliders agree with final state.
    const auto reply=kernel_.Request({{"op","snapshot"}});
    if(!reply.value("ok",false)||!reply.at("snapshot").is_object())return {};
    const auto& s=reply.at("snapshot");
    const unsigned expected_version=triggers_.empty()?1U:has_actions_?3U:2U;
    if(s.size()!=(triggers_.empty()?3U:4U)||!s.at("version").is_number_integer()||
        s.at("version")!=expected_version||!StringEquals(s.at("recipe"),project_.recipe_id)||
        !s.at("doors").is_array()||s.at("doors").size()!=doors_.size()||
        (!triggers_.empty()&&(!s.at("trigger_zones").is_array()||s.at("trigger_zones").size()!=triggers_.size())))return {};
    auto table=std::make_shared<NativeDoorTriggerWorldTable>();
    table->recipe_id=project_.recipe_id;table->recipe_sha256=project_.recipe_sha256;
    table->scene_runtime_sha256=project_.scene_runtime_sha256;table->rust_version=expected_version;
    table->doors.reserve(doors_.size());table->triggers.reserve(triggers_.size());
    json configs=json::array();std::size_t d=0,z=0;
    for(std::size_t i=0;i<project_.bricks.size();++i){
        const auto& brick=project_.bricks[i];
        if(brick.locked.has_value()){
            if(d>=doors_.size()||doors_[d]!=&brick)return {};
            NativeDoorTriggerWorldTable::Door row;row.recipe_index=i;row.door_index=d;
            row.id=brick.door_instance_id;row.hinge=brick.position;
            if(!ReadDoorState(s.at("doors").at(d),row))return {};
            if(!events&&(row.locked!=*brick.locked||row.open))return {};
            table->doors.push_back(std::move(row));++d;
        }else if(brick.trigger_zone){
            const auto& authored=*brick.trigger_zone;
            if(z>=triggers_.size()||!triggers_.contains(authored.instance_id)||triggers_.at(authored.instance_id)!=&authored)return {};
            const auto& node=s.at("trigger_zones").at(z++);
            if(!node.is_object()||node.size()!=2)return {};
            const auto& config=node.at("config");
            // WorldKernel::Start already validates exact authored links.
            // Retain actual configuration and compare full bytes-as-JSON
            // across all future reads, not just occupancy.
            if(!StringEquals(config.at("id"),authored.instance_id)||config.at("enabled")!=authored.enabled||
                config.at("center").get<std::array<float,3>>()!=brick.position||
                config.at("half_extents").get<std::array<float,3>>()!=authored.half_extents)return {};
            configs.push_back(config);
            NativeDoorTriggerWorldTable::Trigger row;
            row.recipe_index=i;row.id=authored.instance_id;row.enter_door=authored.enter_door;row.leave_door=authored.leave_door;
            row.center=brick.position;row.half_extents=authored.half_extents;
            if(!ReadTriggerState(node.at("state"),row)||(!events&&(row.enabled!=authored.enabled||row.occupied)))return {};
            table->triggers.push_back(std::move(row));
        }else return {};
    }
    if(d!=doors_.size()||z!=triggers_.size())return {};
    if(!events){initial_trigger_configs_=std::move(configs);return table;}
    const auto prior=scene_?scene_->world:initial_world_;
    if(!prior||configs!=initial_trigger_configs_)return {};
    NativeDoorTriggerWorldTable expected=*prior;
    for(const auto& edge:events->edges){
        const auto id=edge.at("id").get<std::string>();
        const auto it=std::ranges::find(expected.triggers,id,&NativeDoorTriggerWorldTable::Trigger::id);
        const bool occupied=edge.at("occupied").get<bool>();
        if(it==expected.triggers.end()||it->occupied==occupied||!it->enabled)return {};
        it->occupied=occupied;
    }
    for(const auto& action:events->actions){
        const auto i=action.at("door").get<std::size_t>();
        if(i>=expected.doors.size()||!StringEquals(action.at("target"),expected.doors[i].id)||
            !ReadDoorState(action.at("state"),expected.doors[i]))return {};
    }
    if(events->player_door){
        const auto& request=*events->player_door;
        if(!interactive_basic_door_||request.door>=expected.doors.size()||expected.doors[request.door].id!=request.id)return {};
        if(request.outcome==DoorOutcome::RustReply){
            if(!ReadDoorState(request.rust_reply.at("state"),expected.doors[request.door]))return {};
        }else if(!request.rust_reply.is_null())return {};
    }
    // Layout, final actual Rust state and all world presentation values
    // must match exactly. An omitted edge or action cannot be published.
    if(expected!=*table||!std::ranges::all_of(table->doors,[&](const auto& door){
        return physics_.DoorPoseMatches({door.center,door.yaw},door.door_index);
    }))return {};
    return table;
}

bool NativeActorCpuScheduler::Sample(const std::array<float,3>& feet,unsigned sample,TickEvents& events)
{
    if(sample!=0)return false;
    const auto reply=kernel_.SampleTriggerZones(std::span(&feet,1));
    if(!reply.value("ok",false)||!reply.at("events").is_array()||
        (has_actions_?!reply.at("actions").is_array():reply.contains("actions")))return false;
    // Validate the entire event/action correspondence before changing Jolt.
    // Rust remains authoritative for accepted/denied interaction/state;
    // only explicitly authored stable linked targets can synchronize.
    std::map<std::string,bool> edges;
    for(const auto& edge:reply.at("events")){
        const auto id=edge.at("id").get<std::string>();
        const bool occupied=edge.at("occupied").get<bool>();
        if(!triggers_.contains(id)||edge.at("sample")!=0||
            edge.at("event").at("event")!="OnStateChanged"||!edges.emplace(id,occupied).second)return false;
    }
    std::set<std::string> seen_actions;
    if(has_actions_)for(const auto& a:reply.at("actions")){
        const auto source=a.at("source").get<std::string>(),target=a.at("target").get<std::string>();
        const auto index=a.at("door").get<std::size_t>();
        const auto event=a.at("event").at("event").get<std::string>();
        if(!a.value("ok",false)||a.at("sample")!=0||index>=doors_.size()||
            doors_[index]->door_instance_id!=target||!edges.contains(source)||
            !seen_actions.insert(source).second||(event!="OnUsed"&&event!="OnDenied"))return false;
        const bool enter=edges.at(source);const auto* zone=triggers_.at(source);
        if(a.at("edge")!=(enter?"OnEnter":"OnLeave")||target.empty()||
            target!=(enter?zone->enter_door:zone->leave_door))return false;
        const auto& state=a.at("state");
        if(!state.at("locked").is_boolean()||!state.at("open").is_boolean())return false;
    }
    for(const auto& [id,enter]:edges){
        const auto* z=triggers_.at(id);
        if(!(enter?z->enter_door:z->leave_door).empty()&&!seen_actions.contains(id))return false;
    }
    events.edges=reply.at("events");events.actions=has_actions_?reply.at("actions"):json::array();
    for(const auto& a:events.actions){
        const auto i=a.at("door").get<std::size_t>();
        const auto& state=a.at("state");
        const bool open=!state.at("locked").get<bool>()&&state.at("open").get<bool>();
        // During the actual physics callback so the existing real contact
        // refresh occurs before another substep or coordinator presentation.
        if(!physics_.SetDoorPose(PoseFromDoorHinge(doors_[i]->position,open),i))return false;
    }
    return true;
}


std::optional<NativeActorCpuScheduler::NearestDoorSelection> NativeActorCpuScheduler::NearestPlayerDoor(
    const std::shared_ptr<const NativeCpuScenePresentation>& expected)const
{
    // Same sealed current owner and completed physical snapshot; never
    // select from live pose/renderer, retained older frame, or foreign epoch.
    if(!interactive_basic_door_||!initialized_||poisoned_||!scene_||expected!=scene_||
        !verified_owner_||scene_->verified_owner!=verified_owner_||!last_||!last_->snapshot||
        last_->snapshot->physical!=scene_->actors||last_->tick!=scene_->tick||
        physics_.CompletedPresentationTick()!=scene_->tick||!scene_->world||scene_->world->doors.size()!=doors_.size())return {};
    const auto* player=last_->snapshot->inputs.Find("primary");
    if(!player||!std::ranges::all_of(player->feet,[](float x){return std::isfinite(x);}))return {};
    std::optional<NearestDoorSelection> nearest;
    for(std::size_t i=0;i<doors_.size();++i){
        const auto& row=scene_->world->doors[i];
        if(!doors_[i]||row.recipe_index!=i||row.door_index!=i||row.id.empty()||row.id!=doors_[i]->door_instance_id||
            row.hinge!=doors_[i]->position||!row.enabled||!row.has_collision||!row.has_trigger)return {};
        const auto distance=PlayerDoorDistance(player->feet,row.hinge);
        if(!std::isfinite(distance))return {};
        // Strict < retains lower signed Recipe index on exact tie.
        if(!nearest||distance<nearest->distance_m)nearest=NearestDoorSelection{row.id,row.recipe_index,distance};
    }
    return nearest;
}

bool NativeActorCpuScheduler::QueuePlayerDoor(std::shared_ptr<const NativeCpuScenePresentation> expected,
    std::uint64_t sequence,std::string_view id,DoorIntent intent,std::string& error)
{
    if(!interactive_basic_door_||!initialized_||poisoned_||!scene_||expected!=scene_||
        !sequence||sequence<=last_door_sequence_||pending_door_||id.empty()||
        (intent!=DoorIntent::Interact&&intent!=DoorIntent::SetLocked&&intent!=DoorIntent::SetUnlocked))
        return Fail(error,"Invalid, stale or already pending interactive verified Door request.");
    const auto it=std::ranges::find_if(doors_,[&](const auto* b){return b->door_instance_id==id;});
    if(it==doors_.end())return Fail(error,"Unknown signed Door ID.");
    pending_door_=PendingDoor{sequence,static_cast<std::size_t>(it-doors_.begin()),intent};
    last_door_sequence_=sequence;error.clear();return true;
}
namespace {
bool SerializedMatches(const json& response,const NativeDoorTriggerWorldTable& expected)
{
    if(!response.is_object()||response.size()!=2||!response.at("ok").is_boolean()||!response.at("ok").get<bool>()||
        !response.at("snapshot").is_object())return false;
    const auto& s=response.at("snapshot");
    if(s.size()!=3||!s.at("version").is_number_integer()||s.at("version")!=1||
       !StringEquals(s.at("recipe"),expected.recipe_id)||!s.at("doors").is_array()||s.at("doors").size()!=expected.doors.size())return false;
    for(std::size_t i=0;i<expected.doors.size();++i){
        auto row=expected.doors[i];if(!ReadDoorState(s.at("doors").at(i),row)||row!=expected.doors[i])return false;
    }
    return true;
}
bool ReplyMatches(const json& reply,const NativeDoorTriggerWorldTable::Door& expected,std::string_view event,std::string_view payload)
{
    if(!reply.is_object()||reply.size()!=3||!reply.at("ok").is_boolean()||!reply.at("ok").get<bool>()||
       !reply.at("event").is_object()||reply.at("event").size()!=2||
       !StringEquals(reply.at("event").at("event"),event)||!StringEquals(reply.at("event").at("payload"),payload))return false;
    auto row=expected;return ReadDoorState(reply.at("state"),row)&&row==expected;
}
}
bool NativeActorCpuScheduler::ApplyPlayerDoor(const PendingDoor& request,const std::array<float,3>& feet,
    TickEvents& events,std::string& error)
{
    if(!interactive_basic_door_||!scene_||!scene_->world||request.door>=doors_.size())return Fail(error,"Interactive Door owner unavailable.");
    const auto& prior=*scene_->world;const auto& old=prior.doors.at(request.door);
    json before;
    bool issued=false;
    const auto fail=[&](std::string why){
        // Serialized Rust snapshot and exact Jolt transforms only, never
        // claim rollback of consumed physical tick or ephemeral Rust state.
        bool restored=false;
        if(issued){
            try{
                const auto r=kernel_.Request({{"op","restore"},{"snapshot",before.at("snapshot")}});
                restored=r.value("ok",false)&&SerializedMatches(kernel_.Request({{"op","snapshot"}}),prior);
                for(const auto& row:prior.doors){
                    const DoorPose pose{row.center,row.yaw};
                    if(!physics_.DoorPoseMatches(pose,row.door_index))
                        if(!physics_.SetDoorPose(pose,row.door_index))restored=false;
                    if(!physics_.DoorPoseMatches(pose,row.door_index))restored=false;
                }
            }catch(const std::exception&){restored=false;}
            why+=restored?"; serialized Rust/Jolt transforms restored (physical tick consumed)":
                "; serialized rollback unavailable/failed (physical tick consumed)";
        }
        error=std::move(why);return false;
    };
    try{
        if(!std::ranges::all_of(feet,[](float v){return std::isfinite(v);}))return fail("Nonfinite actual player feet.");
        const auto distance=PlayerDoorDistance(feet,old.hinge);
        if(!std::isfinite(distance))return fail("Nonfinite measured Door distance.");
        before=kernel_.Request({{"op","snapshot"}});
        if(!SerializedMatches(before,prior)||!std::ranges::all_of(prior.doors,[&](const auto& row){
            return physics_.DoorPoseMatches({row.center,row.yaw},row.door_index);
        }))return fail("Interactive Door prior actual Rust/Jolt state mismatch.");
        PlayerDoorOutcome outcome{request.sequence,old.id,request.door,request.intent,DoorOutcome::RustReply,distance,{}};
        const auto host=[&](DoorOutcome status){outcome.outcome=status;events.player_door=std::move(outcome);return true;};
        auto expected=old;
        std::string event,payload;
        json command;
        if(request.intent==DoorIntent::Interact){
            const std::string prefix="entity_id=door_"+std::to_string(request.door)+",actor_id=player,";
            if(old.locked){event="OnDenied";payload=prefix+"reason=locked";}
            else if(distance>1.5F){event="OnDenied";payload=prefix+"reason=out_of_trigger";}
            else {
                expected.open=!old.open;const auto pose=PoseFromDoorHinge(old.hinge,expected.open);
                const auto clear=physics_.DoorPoseClearOfActors(pose);
                if(!clear)return fail("Interactive Door actual capsule candidate query invalid.");
                if(!*clear)return host(DoorOutcome::BlockedByActor);
                expected.center=pose.center;expected.yaw=pose.yaw;
                event="OnUsed";payload=prefix+(expected.open?"state=Open":"state=Closed");
            }
            command={{"op","interact"},{"door",request.door},{"actor","player"},{"distance_m",distance}};
        }else{
            if(distance>1.5F)return host(DoorOutcome::OutOfRange);
            if(old.open)return host(DoorOutcome::RequiresClosed);
            const bool desired=request.intent==DoorIntent::SetLocked;
            if(old.locked==desired)return host(DoorOutcome::AlreadyInState);
            expected.locked=desired;event="OnStateChanged";payload=desired?"key=locked,value=true":"key=locked,value=false";
            command={{"op","toggle_lock"},{"door",request.door}};
        }
        issued=true;auto reply=kernel_.Request(command);
        if(!ReplyMatches(reply,expected,event,payload))return fail("Interactive Door actual Rust response invalid.");
        auto next=prior;next.doors[request.door]=expected;
        if(!SerializedMatches(kernel_.Request({{"op","snapshot"}}),next))return fail("Interactive Door actual Rust post-state mismatch.");
        if(expected.center!=old.center||expected.yaw!=old.yaw)
            if(!physics_.SetDoorPose({expected.center,expected.yaw},request.door))return fail("Interactive Door actual collider mutation failed.");
        if(!std::ranges::all_of(next.doors,[&](const auto& row){return physics_.DoorPoseMatches({row.center,row.yaw},row.door_index);}))
            return fail("Interactive Door actual collider post-state mismatch.");
        outcome.rust_reply=std::move(reply);events.player_door=std::move(outcome);return true;
    }catch(const std::exception& e){return fail(e.what());}
}

NativeActorCpuScheduler::UpdateResult NativeActorCpuScheduler::Advance(
    double seconds,bool paused,bool hitstop,std::string& error)
{
    UpdateResult result;
    if(!initialized_||poisoned_){error="Scheduler uninitialized or poisoned.";return result;}
    if(!std::isfinite(seconds)||seconds<0.||hitstop){error="Invalid delta or unsupported hitstop.";return result;}
    const auto published=last_?last_->tick:0;
    if(!initial_world_||bool(scene_)!=bool(published)||(scene_&&(scene_->tick!=published||
        scene_->actors!=last_->snapshot->physical||scene_->technical_owner!=technical_owner_||scene_->verified_owner!=verified_owner_||scene_->local_draft_owner!=local_draft_owner_||scene_->interactive_basic_door!=interactive_basic_door_))||
        coordinator_.Poisoned()||coordinator_.PublishedTick()!=published||physics_.SimulationTick()!=published||
        !physics_.HasExclusiveFixedTickBoundary()||(published&&physics_.CompletedPresentationTick()!=published)||
        physics_.DoorCount()!=doors_.size()||physics_.ActorSnapshotRevision()!=actor_revision_){
        poisoned_=true;error="Exclusive owner changed or completed actor tick invalidated.";return result;
    }
    const auto& prior_world=scene_?scene_->world:initial_world_;
    if(!prior_world||!std::ranges::all_of(prior_world->doors,[&](const auto& door){
        return physics_.DoorPoseMatches({door.center,door.yaw},door.door_index);
    })){
        poisoned_=true;error="Actual Jolt Door collider changed outside scheduler ownership.";return result;
    }
    if(paused){result.ok=true;error.clear();return result;}
    try{
        error.clear();result.completed.reserve(4);
        debt_+=std::min(seconds,4.*PhysicsWorld::fixed_step)/PhysicsWorld::fixed_step;
        const auto steps=std::min(4U,static_cast<unsigned>(debt_));
        for(unsigned i=0;i<steps;++i){
            poisoned_=true;
            TickEvents events{physics_.SimulationTick()+1,json::array(),json::array(),{}};
            PhysicsWorld::PlayerTickAction action;
            // Remove the single edge before the attempted tick; failure
            // consumes it and poisons, never retries it on a later tick.
            const auto request=pending_door_;pending_door_.reset();
            if(request)action=[&](const auto& feet,unsigned sample){
                return sample==0&&ApplyPlayerDoor(*request,feet,events,error);
            };
            if(!triggers_.empty())action=[&](const auto& feet,unsigned sample){
                try{return Sample(feet,sample,events);}catch(const std::exception&){return false;}
            };
            if(!physics_.AdvanceOneFixedPresentationTick(action)){
                if(error.empty())error="Scheduler fixed physical/Rust tick failed; rebuild session.";return result;
            }
            // Build/validate complete world and allocate combined scene
            // publication before mutating any coordinator display state.
            auto table=ReadWorldTable(&events);
            if(!table){error="Scheduler actual Rust world snapshot inconsistent with completed tick.";return result;}
            auto candidate=std::shared_ptr<NativeCpuScenePresentation>(new NativeCpuScenePresentation);
            candidate->tick=events.tick;candidate->world=std::move(table);candidate->technical_owner=technical_owner_;candidate->verified_owner=verified_owner_;candidate->local_draft_owner=local_draft_owner_;candidate->interactive_basic_door=interactive_basic_door_;
            if(events.player_door){
                const auto& actual=*events.player_door;
                auto witness=std::make_shared<NativeInteractiveDoorTickOutcome>();
                witness->tick=events.tick;witness->sequence=actual.sequence;witness->id=actual.id;
                witness->door=actual.door;witness->intent=actual.intent;witness->outcome=actual.outcome;
                witness->distance_m=actual.distance_m;
                if(actual.outcome==DoorOutcome::RustReply)witness->rust_reply_json=actual.rust_reply.dump();
                candidate->player_door=std::move(witness);
            }
            auto frame=coordinator_.Advance(error);
            if(!frame)return result;
            if(!frame->snapshot||!frame->snapshot->physical||frame->snapshot->physical->tick!=events.tick||
                (scene_&&frame->snapshot->physical->owners!=scene_->actors->owners)){
                error="Scheduler actual complete actor epoch/tick mismatch.";return result;
            }
            candidate->actors=frame->snapshot->physical;
            events.scene=std::move(candidate);if(local_draft_owner_)events.snapshot=frame->snapshot;
            // Complete frame receipt and ordered events only after every
            // owner succeeded. Earlier ticks are not rolled back if later
            // live simulation fails. Never retry a partly consumed tick.
            last_.swap(frame);scene_=events.scene;
            result.completed.push_back(std::move(events));
            debt_-=1.;poisoned_=false;
        }
        result.ok=true;error.clear();return result;
    }catch(const std::exception& ex){poisoned_=true;error=ex.what();return result;}
}
