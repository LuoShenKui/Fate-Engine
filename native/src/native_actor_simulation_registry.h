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
    explicit NativeActorSimulationRegistry(PhysicsWorld& physics):physics_(&physics) {}
    NativeActorSimulationRegistry(const NativeActorSimulationRegistry&)=delete;
    NativeActorSimulationRegistry& operator=(const NativeActorSimulationRegistry&)=delete;
    ~NativeActorSimulationRegistry()
    {
        // Preserve the original pair destruction order and extend it
        // deterministically: additional IDs (stable order) before primary.
        for(auto& [id,state]:states_)
            if(id!=NativeActorMotionRegistry::PrimaryId)state.cloth.reset();
        if(auto* primary=Find(NativeActorMotionRegistry::PrimaryId))primary->cloth.reset();
    }

    bool Initialize(const NativeProject* project,const NativeActorMotionRegistry& motion)
    {
        if(initialized_||!motion.MatchesProject(project))return false;
        States next;
        for(const auto& id:motion.ActorIds())
        {
            const auto* binding=motion.Binding(id);
            if(!binding||!binding->character||!motion.Find(id)||
                !next.try_emplace(id,*binding,motion.AdditionalBinding(id)).second)return false;
        }
        if(next.size()!=motion.Size()||(project&&project->additional_actors.size()+
            std::size_t(bool(project->character))!=next.size()))return false;
        states_.swap(next);motion_owner_=&motion;multi_cpu_=motion.MultiActorCpu();initialized_=true;return true;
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
        if(!state||!state->additional||state->support_bound||!state->binding.character||
            !state->binding.character_walk_support||
            (multi_cpu_&&(!state->binding.character_route_goal||!state->binding.character_locomotion)))return false;
        state->support_bound=state->support.Bind(*state->binding.character,
            *state->binding.character_walk_support,state->additional->support_sole_material);
        return state->support_bound;
    }
    NativeRoutedSupportPresentation* RoutedSupport(std::string_view id)
    {auto* state=Find(id);return state&&state->support_bound?&state->support:nullptr;}
    const NativeRoutedSupportPresentation* RoutedSupport(std::string_view id) const
    {const auto* state=Find(id);return state&&state->support_bound?&state->support:nullptr;}
    bool MatchesOwners(const NativeActorMotionRegistry& motion,const PhysicsWorld& physics)const
    {return initialized_&&motion_owner_==&motion&&physics_==&physics;}
    std::size_t Size() const {return states_.size();}
private:
    struct State
    {
        State(const NativeActorBinding& source,const NativeActorInstance* instance):binding(source),additional(instance){}
        const NativeActorBinding& binding;
        const NativeActorInstance* additional;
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
    const PhysicsWorld* physics_;
    const NativeActorMotionRegistry* motion_owner_{};
    bool initialized_=false,multi_cpu_=false;
};
