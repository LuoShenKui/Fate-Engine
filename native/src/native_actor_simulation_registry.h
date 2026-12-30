#pragma once

#include "native_actor_motion_registry.h"
#include "native_character_cloth.h"
#include "native_routed_support_presentation.h"

class PhysicsWorld;

// Session-local ownership for Jolt garment and autonomous routed support.
// Construct after the owning PhysicsWorld (which registers Jolt), destroy
// after joining publication jobs, and before destroying that PhysicsWorld.
// Immutable signed project and motion registry must outlive this registry.
class NativeActorSimulationRegistry
{
public:
    explicit NativeActorSimulationRegistry(PhysicsWorld&) {}
    NativeActorSimulationRegistry(const NativeActorSimulationRegistry&)=delete;
    NativeActorSimulationRegistry& operator=(const NativeActorSimulationRegistry&)=delete;
    ~NativeActorSimulationRegistry()
    {
        // Preserve the old role-local destruction order explicitly: peer
        // cloth first, then primary, both before global Jolt teardown.
        if(auto* peer=Find(peer_id_))peer->cloth.reset();
        if(auto* primary=Find(NativeActorMotionRegistry::PrimaryId))primary->cloth.reset();
    }

    bool Initialize(const NativeProject* project,const NativeActorMotionRegistry& motion)
    {
        if(initialized_)return false;
        States next;
        if(project&&project->character)
        {
            if(!motion.Find(NativeActorMotionRegistry::PrimaryId))return false;
            next.try_emplace(std::string(NativeActorMotionRegistry::PrimaryId),*project);
        }
        const auto* peer=motion.PeerBinding();
        if(peer)
        {
            if(!project||project->additional_actors.size()!=1||
                peer!=&project->additional_actors[0]||!motion.Find(peer->id)||
                !peer->binding.character||!next.try_emplace(peer->id,peer->binding).second)return false;
        }
        if(next.size()!=motion.Size()||(project&&project->additional_actors.size()!=std::size_t(peer!=nullptr)))return false;
        states_.swap(next);
        if(peer){peer_id_=peer->id;peer_sole_material_=peer->support_sole_material;}
        initialized_=true;
        return true;
    }

    // Construct the existing solver only after finding its exact actor
    // binding; never replace a live solver or publish a failed initialize.
    bool BindCloth(std::string_view id,std::size_t garment_index,std::span<const CharacterMatrix> pose)
    {
        auto* state=Find(id);
        if(!state||state->cloth||!state->binding.character||
            garment_index>=state->binding.character->garment_contacts.size()||
            !state->binding.character->garment_contacts[garment_index].jolt_cloth)return false;
        auto candidate=std::make_unique<NativeCharacterCloth>();
        if(!candidate->Initialize(*state->binding.character,garment_index,pose))return false;
        state->cloth=std::move(candidate);
        return true;
    }
    NativeCharacterCloth* Cloth(std::string_view id)
    {const auto* state=Find(id);return state?state->cloth.get():nullptr;}
    const NativeCharacterCloth* Cloth(std::string_view id) const
    {const auto* state=Find(id);return state?state->cloth.get():nullptr;}

    // Primary's specialized player support stays separate; this is the
    // existing autonomous peer-only support pipeline, not a generic solver.
    bool BindRoutedSupport(std::string_view id)
    {
        auto* state=Find(id);
        if(!state||id!=peer_id_||state->support_bound||!state->binding.character||
            !state->binding.character_walk_support)return false;
        state->support_bound=state->support.Bind(*state->binding.character,
            *state->binding.character_walk_support,peer_sole_material_);
        return state->support_bound;
    }
    NativeRoutedSupportPresentation* RoutedSupport(std::string_view id)
    {auto* state=Find(id);return state&&state->support_bound?&state->support:nullptr;}
    std::size_t Size() const {return states_.size();}
private:
    struct State
    {
        explicit State(const NativeActorBinding& source):binding(source){}
        const NativeActorBinding& binding;
        std::unique_ptr<NativeCharacterCloth> cloth;
        NativeRoutedSupportPresentation support;
        bool support_bound=false;
    };
    using States=std::map<std::string,State,std::less<>>;
    State* Find(std::string_view id)
    {const auto it=states_.find(id);return it==states_.end()?nullptr:&it->second;}
    const State* Find(std::string_view id) const
    {const auto it=states_.find(id);return it==states_.end()?nullptr:&it->second;}
    States states_;
    std::string peer_id_,peer_sole_material_;
    bool initialized_=false;
};
