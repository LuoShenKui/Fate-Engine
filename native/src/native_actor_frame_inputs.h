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
        if((primary_player&&primary_route)||(primary_route&&peer_route))return std::nullopt;
        NativeActorFrameInputs frame;
        if(primary_player||primary_route)
        {
            if(!actors.Find(NativeActorMotionRegistry::PrimaryId))return std::nullopt;
            if(primary_player)
            {
                const auto player=physics.ReadPlayerPresentation(NativeActorMotionRegistry::PrimaryId);
                if(!player)return std::nullopt;
                frame.primary_=NativeActorFrameInput{player->feet,player->motion,false,0,
                    player->sprint_applied,player->sprint_sequence,player->turn_drive};
            }
            else
            {
                const auto route=physics.ReadNavigator(NativeActorMotionRegistry::PrimaryId);
                if(!route)return std::nullopt;
                frame.primary_=Route(*route);
            }
        }
        if(peer_route)
        {
            const auto* peer=actors.PeerBinding();
            if(!peer||!actors.Find(peer->id))return std::nullopt;
            const auto route=physics.ReadNavigator(peer->id);
            if(!route)return std::nullopt;
            frame.peer_id_=peer->id;
            frame.peer_=Route(*route);
        }
        return frame;
    }
    const NativeActorFrameInput* Find(std::string_view id) const
    {
        if(id==NativeActorMotionRegistry::PrimaryId)return primary_?&*primary_:nullptr;
        return peer_&&id==peer_id_?&*peer_:nullptr;
    }
private:
    static NativeActorFrameInput Route(const PhysicsWorld::NavigatorSnapshot& r)
    {return {r.feet,r.motion,r.arrived,r.detours,false,0,{}};}
    std::optional<NativeActorFrameInput> primary_,peer_;
    std::string peer_id_;
};
