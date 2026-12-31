#pragma once

#include "native_actor_motion_registry.h"
#include "physics_world.h"

// Immutable physical presentation inputs. Capture just once, after the fixed
// physics update and before either actor's CPU preparation. No controller or
// simulation ownership is transferred to the render worker.
struct NativeActorFrameInput
{
    std::array<float,3> feet{};
    PlayerMotion motion{};
    bool arrived{};
    std::uint64_t detours{};
    bool sprint_applied{};
    std::uint64_t sprint_sequence{};
    std::optional<NativePlayerTurnDriveSample> turn_drive;
};

class NativeActorFrameInputs
{
public:
    static std::optional<NativeActorFrameInputs> Capture(const NativeActorMotionRegistry& actors,
        const PhysicsWorld& physics,bool primary_player,bool primary_route,bool peer_route)
    {
        if(actors.MultiActorCpu()||(primary_player&&primary_route)||(primary_route&&peer_route))return std::nullopt;
        NativeActorFrameInputs frame;
        if(primary_player||primary_route)
        {
            if(!actors.Find(NativeActorMotionRegistry::PrimaryId))return std::nullopt;
            if(primary_player)
            {
                const auto player=physics.ReadPlayerPresentation(NativeActorMotionRegistry::PrimaryId);
                if(!player)return std::nullopt;
                frame.inputs_.emplace(std::string(NativeActorMotionRegistry::PrimaryId),Player(*player));
            }
            else
            {
                const auto route=physics.ReadNavigator(NativeActorMotionRegistry::PrimaryId);
                if(!route)return std::nullopt;
                frame.inputs_.emplace(std::string(NativeActorMotionRegistry::PrimaryId),Route(*route));
            }
        }
        if(peer_route)
        {
            const auto* peer=actors.PeerBinding();
            if(!peer||!actors.Find(peer->id))return std::nullopt;
            const auto route=physics.ReadNavigator(peer->id);
            if(!route)return std::nullopt;
            frame.inputs_.emplace(peer->id,Route(*route));
        }
        return frame;
    }
    // Opt-in CPU composition: actual physical ownership must match the
    // immutable binding's routed set exactly. Static/clip-only actors have
    // no synthesized physical row. A camera-only physical player is legal
    // but cannot create a primary row without character_binds_player.
    // No production renderer/scheduler uses this until the later multi-actor
    // admission boundary is explicit.
    static std::optional<NativeActorFrameInputs> CaptureForMultiActorCpu(
        const NativeActorMotionRegistry& actors,const PhysicsWorld& physics)
    {
        if(!actors.MultiActorCpu())return std::nullopt;
        NativeActorFrameInputs frame;
        std::size_t routes=0;
        for(const auto& id:actors.ActorIds())
        {
            const auto* binding=actors.Binding(id);
            if(!binding||!actors.Find(id))return std::nullopt;
            if(id==NativeActorMotionRegistry::PrimaryId&&binding->character_binds_player)
            {
                const auto p=physics.ReadPlayerPresentation(id);
                if(!p)return std::nullopt;
                frame.inputs_.emplace(id,Player(*p));
            }
            else if(binding->character_route_goal)
            {
                const auto r=physics.ReadNavigator(id);
                if(!r)return std::nullopt;
                frame.inputs_.emplace(id,Route(*r));++routes;
            }
        }
        if(routes!=physics.NavigatorCount())return std::nullopt;
        return frame;
    }
    const NativeActorFrameInput* Find(std::string_view id) const
    {const auto i=inputs_.find(id);return i==inputs_.end()?nullptr:&i->second;}
    std::size_t Size()const{return inputs_.size();}
private:
    static NativeActorFrameInput Route(const PhysicsWorld::NavigatorSnapshot& r)
    {return {r.feet,r.motion,r.arrived,r.detours,false,0,{}};}
    static NativeActorFrameInput Player(const PhysicsWorld::PlayerPresentationSnapshot& p)
    {return {p.feet,p.motion,false,0,p.sprint_applied,p.sprint_sequence,p.turn_drive};}
    std::map<std::string,NativeActorFrameInput,std::less<>> inputs_;
};
