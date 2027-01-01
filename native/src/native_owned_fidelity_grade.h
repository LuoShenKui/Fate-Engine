#pragma once
#include "anime_ramp.h"
#include <memory>
#include <utility>

// Immutable effective source copy, not verified product authority.
class NativeOwnedFidelityGradeSource
{
public:
    using Ptr=std::shared_ptr<const NativeOwnedFidelityGradeSource>;
    static Ptr Copy(const NativeFidelityProfile&,std::string&);
    const NativeFidelityProfile& Profile() const{return profile_;}
    bool Technical1xNoShadowCompatible()const;
    bool Technical2xNoShadowCompatible()const;
    bool Technical2xStaticWorldShadowCompatible()const;
    bool Technical2xWorldAndActorShadowCompatible()const;
    bool Technical1xStaticShadowCompatible()const;
    bool Technical1xActorCastCompatible()const;
    bool Technical2xActorCastCompatible()const;
private:
    NativeOwnedFidelityGradeSource(const NativeOwnedFidelityGradeSource&)=delete;
    explicit NativeOwnedFidelityGradeSource(const NativeFidelityProfile& p):profile_(p){}
    const NativeFidelityProfile profile_;
};
enum class NativeOwnedGradeSelection { Base, ActorOnly, SceneOnly, Paired };
class NativeOwnedFidelityGradePlan
{
public:
    using Ptr=std::shared_ptr<const NativeOwnedFidelityGradePlan>;
    struct Actor {
        std::optional<std::array<float,3>> key,shadow_tint;
        ActorKeySpace space=ActorKeySpace::World;
        std::optional<NativeFaceKey> face;
        std::array<float,3> exposure{1.F,1.F,1.F};
        std::string mood;
        bool operator==(const Actor&)const=default;
    };
    struct Scene {
        std::array<float,3> key{},environment_tint{1.F,1.F,1.F},sky_tint{1.F,1.F,1.F};
        std::optional<NativeSceneShadowStyle> shadows;
        std::string mood;
        bool operator==(const Scene&)const=default;
    };
    // prior is the exact same source's last committed plan, not an aborted draft.
    static Ptr Resolve(NativeOwnedFidelityGradeSource::Ptr,NativeOwnedGradeSelection,std::string_view,Ptr,std::string&);
    const NativeOwnedFidelityGradeSource::Ptr& Source()const{return source_;}
    const Actor& ActorGrade()const{return actor_;}
    const Scene& SceneGrade()const{return scene_;}
private:
    NativeOwnedFidelityGradePlan(const NativeOwnedFidelityGradePlan&)=delete;
    NativeOwnedFidelityGradePlan(NativeOwnedFidelityGradeSource::Ptr source,Actor a,Scene s):
        source_(std::move(source)),actor_(std::move(a)),scene_(std::move(s)){}
    const NativeOwnedFidelityGradeSource::Ptr source_;
    const Actor actor_;
    const Scene scene_;
};
