#pragma once

#include <array>
#include <stdexcept>
#include <string_view>

enum class ActorKeySpace { World, Actor, Camera };

inline const char* ActorKeySpaceName(ActorKeySpace space)
{
    switch (space)
    {
    case ActorKeySpace::Actor: return "actor";
    case ActorKeySpace::Camera: return "camera";
    case ActorKeySpace::World: return "world";
    }
    return "world";
}

inline ActorKeySpace ParseActorKeySpace(std::string_view space)
{
    if (space=="world") return ActorKeySpace::World;
    if (space=="actor") return ActorKeySpace::Actor;
    if (space=="camera") return ActorKeySpace::Camera;
    throw std::invalid_argument("Fidelity actor_key_space must be world, actor, or camera.");
}

// Transform a direction, never a point. Both inputs are orthonormal.
// Actor uses the exact model basis; camera +Z points into the scene (bx LH view).
inline std::array<float,3> ResolveActorKeyDirection(ActorKeySpace space,
    const std::array<float,3>& direction,const float* world_to_view,const float* actor_to_world)
{
    const auto [x,y,z]=direction;
    if (space==ActorKeySpace::Camera)
        return {x*world_to_view[0]+y*world_to_view[1]+z*world_to_view[2],
            x*world_to_view[4]+y*world_to_view[5]+z*world_to_view[6],
            x*world_to_view[8]+y*world_to_view[9]+z*world_to_view[10]};
    if (space==ActorKeySpace::Actor)
        return {x*actor_to_world[0]+y*actor_to_world[4]+z*actor_to_world[8],
            x*actor_to_world[1]+y*actor_to_world[5]+z*actor_to_world[9],
            x*actor_to_world[2]+y*actor_to_world[6]+z*actor_to_world[10]};
    return direction;
}
