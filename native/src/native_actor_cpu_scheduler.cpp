#include "native_actor_cpu_scheduler.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <utility>

namespace {
using nlohmann::json;
bool Fail(std::string& error,const char* reason){error=reason;return false;}
}

bool NativeActorCpuScheduler::Initialize(std::string& error)
{
    if(initialized_||poisoned_||!coordinator_.ReadyForScheduler(project_,physics_)||
        physics_.SimulationTick()!=0||!physics_.HasExclusiveFixedTickBoundary()||physics_.DoorCount()!=0)
        return Fail(error,"Scheduler requires fresh exclusive physics, coordinator and Door ownership.");
    std::vector<const ProjectBrick*> doors;
    std::map<std::string,const NativeTriggerZone*> triggers;
    std::set<std::string> ids;
    for(const auto& brick:project_.bricks){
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
    bool actions=false;
    for(const auto& [id,zone]:triggers)for(const auto* target:{&zone->enter_door,&zone->leave_door}){
        if(target->empty())continue;
        if(std::ranges::none_of(doors,[&](const auto* d){return d->door_instance_id==*target;}))
            return Fail(error,"Trigger action target is not a stable Door ID.");
        actions=true;
    }
    // Starting Rust and creating real colliders cannot be transactionally
    // undone; a partially initialized bridge must be discarded.
    poisoned_=true;
    try{
        if(!kernel_.Start(project_))return Fail(error,"Scheduler Rust world start failed.");
        for(std::size_t i=0;i<doors.size();++i)
            if(!physics_.SetDoorPose(PoseFromDoorHinge(doors[i]->position,false),i))
                return Fail(error,"Scheduler initial Door collider failed.");
        doors_=std::move(doors);triggers_=std::move(triggers);has_actions_=actions;
        actor_revision_=physics_.ActorSnapshotRevision();
        initialized_=true;poisoned_=false;error.clear();return true;
    }catch(const std::exception& ex){error=ex.what();return false;}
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

NativeActorCpuScheduler::UpdateResult NativeActorCpuScheduler::Advance(
    double seconds,bool paused,bool hitstop,std::string& error)
{
    UpdateResult result;
    if(!initialized_||poisoned_){error="Scheduler uninitialized or poisoned.";return result;}
    if(!std::isfinite(seconds)||seconds<0.||hitstop){error="Invalid delta or unsupported hitstop.";return result;}
    const auto published=last_?last_->tick:0;
    if(coordinator_.Poisoned()||coordinator_.PublishedTick()!=published||physics_.SimulationTick()!=published||
        !physics_.HasExclusiveFixedTickBoundary()||(published&&physics_.CompletedPresentationTick()!=published)||
        physics_.DoorCount()!=doors_.size()||physics_.ActorSnapshotRevision()!=actor_revision_){
        poisoned_=true;error="Exclusive owner changed or completed actor tick invalidated.";return result;
    }
    if(paused){result.ok=true;error.clear();return result;}
    try{
        result.completed.reserve(4);
        debt_+=std::min(seconds,4.*PhysicsWorld::fixed_step)/PhysicsWorld::fixed_step;
        const auto steps=std::min(4U,static_cast<unsigned>(debt_));
        for(unsigned i=0;i<steps;++i){
            poisoned_=true;
            TickEvents events{physics_.SimulationTick()+1,json::array(),json::array()};
            PhysicsWorld::PlayerTickAction action;
            if(!triggers_.empty())action=[&](const auto& feet,unsigned sample){
                try{return Sample(feet,sample,events);}catch(const std::exception&){return false;}
            };
            if(!physics_.AdvanceOneFixedPresentationTick(action)){
                error="Scheduler fixed physical/Rust tick failed; rebuild session.";return result;
            }
            auto frame=coordinator_.Advance(error);
            if(!frame)return result;
            // Complete frame receipt and ordered events only after every
            // owner succeeded. Earlier ticks are not rolled back if later
            // live simulation fails. Never retry a partly consumed tick.
            last_.swap(frame);
            result.completed.push_back(std::move(events));
            debt_-=1.;poisoned_=false;
        }
        result.ok=true;error.clear();return result;
    }catch(const std::exception& ex){poisoned_=true;error=ex.what();return result;}
}
