#pragma once

#include "character_secondary_clock.h"
#include "native_character_spring_pose.h"
#include "native_project.h"
#include "native_scene_feature_motion.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

// Runtime CPU pose ownership. The actor simulation registry owns keyed cloth
// and peer routed support separately to preserve the Jolt registration lifetime.
// The immutable signed project remains the source of actor IDs and bindings.
struct NativeActorMotionState
{
    explicit NativeActorMotionState(int pose_hz) : exposure(pose_hz) {}

    NativeCharacterMotion motion;
    NativeSceneFeatureMotionPlayer scene_features;
    CharacterPoseExposure exposure;
    CharacterSecondaryClock spring_clock;
    NativeCharacterSpringPose spring;
    std::optional<SpringActorFrame> previous_frame;
    float clip_seconds=0.F;
    float yaw=0.F;
    double facial_seconds=0.;
    std::vector<CharacterMatrix> display_pose;
    std::vector<CharacterExpressionAmount> display_face;
    std::vector<fate::npr::ContactVec3> display_cloth;
};

// Build once at session entry and never add/remove/relocate states while a
// preparation callback can hold them. std::map owns noncopyable Ozz states by
// stable actor key. The two-role compatibility boundary is deliberate: a
// later N-actor renderer/navigation implementation must change the admission
// budget explicitly, not silently ignore descriptor entries.
class NativeActorMotionRegistry
{
public:
    static constexpr std::string_view PrimaryId="primary";
    NativeActorMotionRegistry()=default;
    NativeActorMotionRegistry(const NativeActorMotionRegistry&)=delete;
    NativeActorMotionRegistry& operator=(const NativeActorMotionRegistry&)=delete;

    // Project and all bindings are immutable borrowed references which
    // must outlive this sealed registry. This is internal CPU ownership, not
    // admission of a new signed Project schema.
    bool Initialize(const NativeProject* project)
    {return InitializeImpl(project,false);}
    static constexpr std::size_t max_cpu_actors=4;
    bool InitializeForMultiActorCpu(const NativeProject* project)
    {return InitializeImpl(project,true);}
    bool MultiActorCpu() const {return initialized_&&multi_cpu_;}
    bool MatchesProject(const NativeProject* project)const{return initialized_&&source_==project;}
    const NativeActorBinding* Binding(std::string_view id)const
    {
        if(!initialized_||!source_)return nullptr;
        if(id==PrimaryId)return source_->character?source_:nullptr;
        const auto* a=AdditionalBinding(id);return a?&a->binding:nullptr;
    }
    const NativeActorInstance* AdditionalBinding(std::string_view id)const
    {const auto i=additional_.find(id);return i==additional_.end()?nullptr:i->second;}
    const std::vector<std::string>& ActorIds()const{return ids_;}

    NativeActorMotionState* Find(std::string_view id)
    {
        const auto i=states_.find(id);return i==states_.end()?nullptr:&i->second;
    }
    const NativeActorMotionState* Find(std::string_view id) const
    {
        const auto i=states_.find(id);return i==states_.end()?nullptr:&i->second;
    }
    std::size_t Size() const {return states_.size();}
    // Fixed peer descriptor used to bind the existing keyed renderer and
    // navigator resource slots. The loader still allows at most one peer.
    const NativeActorInstance* PeerBinding() const
    {return !multi_cpu_&&additional_.size()==1?additional_.begin()->second:nullptr;}

private:
    using States=std::map<std::string,NativeActorMotionState,std::less<>>;
    using Bindings=std::map<std::string,const NativeActorInstance*,std::less<>>;
    bool InitializeImpl(const NativeProject* project,bool multi)
    {
        if(initialized_)return false;
        States next;Bindings bindings;
        if(project)
        {
            if(project->additional_actors.size()>(multi?max_cpu_actors-1:1)||
                (!project->character&&!project->additional_actors.empty())||
                (multi&&(project->character_route_goal||
                    (project->character&&!CharacterPoseExposure::Accepts(project->character_pose_hz)))))return false;
            if(project->character_scene_features||!project->character_scene_feature_sha256.empty())return false;
            if(project->character)next.try_emplace(std::string(PrimaryId),project->character_pose_hz);
            for(const auto& actor:project->additional_actors)
            {
                if(actor.binding.character_scene_features){
                    const auto& a=actor.binding;
                    if(multi||a.character_binds_player||a.character_route_goal||a.character_locomotion||a.character_motion||
                        a.character_walk_support||a.character_facial_presentation||!a.character_spring_roots.empty()||
                        !actor.support_sole_material.empty()||!a.character_scene_features->MatchesAsset(a.character)||
                        a.character_scene_features->Fingerprint()!=a.character_scene_feature_sha256)return false;
                }else if(!actor.binding.character_scene_feature_sha256.empty())return false;
                if(!actor.binding.character||actor.id.empty()||actor.id.size()>64||actor.id==PrimaryId||
                    (multi&&(actor.binding.character_binds_player||
                        !CharacterPoseExposure::Accepts(actor.binding.character_pose_hz)))||
                    !std::ranges::all_of(actor.id,[](unsigned char c){
                        return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';
                    }))return false;
                if(!next.try_emplace(actor.id,actor.binding.character_pose_hz).second)return false;
                bindings.emplace(actor.id,&actor);
            }
        }
        std::vector<std::string> ids;
        for(const auto& [id,state]:next)ids.push_back(id);
        states_.swap(next);additional_.swap(bindings);ids_.swap(ids);
        source_=project;multi_cpu_=multi;initialized_=true;
        return true;
    }
    States states_;
    Bindings additional_;
    std::vector<std::string> ids_;
    const NativeProject* source_{};
    bool initialized_=false,multi_cpu_=false;
};
