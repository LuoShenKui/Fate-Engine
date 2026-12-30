#pragma once

#include "character_secondary_clock.h"
#include "native_character_spring_pose.h"
#include "native_project.h"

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

    // Project is immutable and must outlive this registry. Failed validation
    // publishes no states; successful initialization seals the key set.
    bool Initialize(const NativeProject* project)
    {
        if(initialized_)return false;
        States next;
        const NativeActorInstance* peer=nullptr;
        if(project)
        {
            if(project->additional_actors.size()>1||
                (!project->character&&!project->additional_actors.empty()))return false;
            if(project->character)next.try_emplace(std::string(PrimaryId),project->character_pose_hz);
            for(const auto& actor:project->additional_actors)
            {
                if(!actor.binding.character||actor.id.empty()||actor.id.size()>64||actor.id==PrimaryId||
                    !std::ranges::all_of(actor.id,[](unsigned char c){
                        return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';
                    }))return false;
                if(!next.try_emplace(actor.id,actor.binding.character_pose_hz).second)return false;
                peer=&actor;
            }
        }
        states_.swap(next);
        peer_=peer;
        initialized_=true;
        return true;
    }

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
    const NativeActorInstance* PeerBinding() const {return peer_;}

private:
    using States=std::map<std::string,NativeActorMotionState,std::less<>>;
    States states_;
    const NativeActorInstance* peer_{};
    bool initialized_=false;
};
