#include "native_owned_fidelity_grade.h"
#include "artist_material_region.h"
#include <set>
namespace {
using V=std::array<float,3>;
bool Space(ActorKeySpace x){return x==ActorKeySpace::World||x==ActorKeySpace::Actor||x==ActorKeySpace::Camera;}
bool Direction(V v){const auto n=std::hypot(v[0],v[1],v[2]);return std::isfinite(n)&&n>=.001F;}
template<class T>bool Range(const T& v,float max){return std::ranges::all_of(v,[&](float x){return std::isfinite(x)&&x>=0.F&&x<=max;});}
bool Face(const std::optional<NativeFaceKey>& f){return !f||f->Valid();}
bool Shadow(const std::optional<NativeSceneShadowStyle>& s){return !s||s->Valid();}
bool NoShadow(const std::optional<NativeSceneShadowStyle>& s){return !s||(s->strength==0.F&&!s->actor_cast);}
bool Ramp(const AnimeRamp& r){
    if(r.count<1||r.count>8)return false;
    for(int i=0;i<8;++i){const auto& c=r.colors[i];if(!Range(c,4.F)||(i<r.count?c[3]!=1.F:c!=std::array<float,4>{}))return false;}
    float previous=0.F;
    for(int i=0;i<7;++i){const auto& s=r.stops[i];if(!Range(s,1.F)||s[2]!=0.F||s[3]!=0.F)return false;
        if(i<r.count-1){if(s[0]<=previous||s[0]>=1.F||s[1]>.5F)return false;previous=s[0];}
        else if(s!=std::array<float,4>{})return false;}
    return true;
}
bool ValidProfile(const NativeFidelityProfile& p){
    if(p.id.empty()||p.label.empty()||p.ramp.id.empty()||!Ramp(p.ramp.default_ramp)||
        !Direction(p.key_light)||!Direction(p.SceneKeyLight())||!Space(p.actor_key_space)||
        (p.actor_key_light&&!Direction(*p.actor_key_light))||(!p.actor_key_light&&p.actor_key_space!=ActorKeySpace::World)||
        !Face(p.face_key)||!Range(p.actor_exposure_linear,2.F)||(p.actor_shadow_tint_linear&&!Range(*p.actor_shadow_tint_linear,2.F))||
        !Shadow(p.scene_shadows)||!Shadow(p.scene_shadow_override)||(p.viewport_samples!=1&&p.viewport_samples!=4)||
        (p.runtime_supersample&&p.viewport_samples!=1)||!std::isfinite(p.actor_outline.shadow_pixels)||!std::isfinite(p.actor_outline.lit_pixels)||
        p.actor_outline.shadow_pixels<0.F||p.actor_outline.shadow_pixels>6.F||p.actor_outline.lit_pixels<0.F||p.actor_outline.lit_pixels>6.F||
        !Range(p.actor_outline.linear_ink,1.F)||p.actor_moods.size()>12||p.scene_moods.size()>p.actor_moods.size())return false;
    constexpr std::array<std::string_view,11> semantics{"Skin","Hair","Eye","Cloth","Metal","Wood","Stone","Glass","Water","Vegetation","Generic"};
    std::set<std::pair<std::string,std::string>> overrides;
    for(const auto& r:p.ramp.overrides)
        if(!Ramp(r.ramp)||std::ranges::find(semantics,r.semantic)==semantics.end()||
           (r.region=="Face"&&r.semantic!="Skin")||(r.region=="Line"&&r.semantic!="Generic")||
           (!r.region.empty()&&r.region!="Face"&&r.region!="Line"&&r.region!="Accessory"&&!ValidArtistMaterialRegion(r.region))||
           !overrides.emplace(r.semantic,r.region).second)return false;
    std::set<std::string> ids,scenes;
    for(const auto& m:p.actor_moods)
        if(m.id.empty()||m.id=="base"||m.id.size()>32||m.label.empty()||m.label.size()>100||
           !std::ranges::all_of(m.id,[](char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-';})||
           !ids.insert(m.id).second||!Direction(m.key)||!Space(m.space)||!Range(m.shadow_tint_linear,2.F)||
           !Range(m.exposure_linear,2.F)||!Face(m.face_key))return false;
    for(const auto& m:p.scene_moods)if(!ids.contains(m.id)||!scenes.insert(m.id).second||!m.Valid())return false;
    return true;
}
V Normalize(V a){const auto n=std::hypot(a[0],a[1],a[2]);for(auto& x:a)x/=n;return a;}
NativeOwnedFidelityGradePlan::Actor ResolveActor(const NativeFidelityProfile& p,std::string_view id){
    NativeOwnedFidelityGradePlan::Actor a;
    const auto m=std::ranges::find(p.actor_moods,id,&NativeActorMood::id);
    a.key=id.empty()?p.IndependentActorKeyLight():std::optional{m->key};
    a.space=a.key?(id.empty()?p.actor_key_space:m->space):ActorKeySpace::World;
    if(a.key)a.key=Normalize(*a.key);
    a.shadow_tint=id.empty()?p.actor_shadow_tint_linear:std::optional{m->shadow_tint_linear};
    a.face=id.empty()||!m->face_key?p.face_key:m->face_key;
    if(a.face)a.face->direction=Normalize(a.face->direction);
    a.exposure=id.empty()?p.actor_exposure_linear:m->exposure_linear;a.mood=id;return a;
}
NativeOwnedFidelityGradePlan::Scene ResolveScene(const NativeFidelityProfile& p,std::string_view id){
    NativeOwnedFidelityGradePlan::Scene s;
    const auto m=std::ranges::find(p.scene_moods,id,&NativeSceneMood::id);const bool authored=m!=p.scene_moods.end();
    s.key=Normalize(authored?m->key:p.SceneKeyLight());s.shadows=authored?std::optional{m->shadows}:p.EffectiveSceneShadows();
    if(authored){s.environment_tint=m->environment_tint_linear;s.sky_tint=m->sky_tint_linear;s.mood=id;}return s;
}
}
NativeOwnedFidelityGradeSource::Ptr NativeOwnedFidelityGradeSource::Copy(const NativeFidelityProfile& p,std::string& error){
    if(!ValidProfile(p)){error="Invalid complete Fidelity grade profile.";return {};}
    error.clear();return Ptr(new NativeOwnedFidelityGradeSource(p));
}
NativeOwnedFidelityGradeSource::Ptr NativeOwnedFidelityGradeSource::AliasVerifiedClassic(
    std::shared_ptr<const NativeFidelityProfile> profile,std::string& error)
{
    if(!profile||!ValidProfile(*profile)){error="Invalid exact verified Fidelity source.";return {};}
    Ptr source(new NativeOwnedFidelityGradeSource(std::move(profile)));
    if(!source->ExactClassic2xValidationCompatible()){
        error="Exact selected Classic 2x validation profile unsupported.";return {};
    }
    error.clear();return source;
}
bool NativeOwnedFidelityGradeSource::ExactClassic2xValidationCompatible()const{
    const auto effective=profile_.EffectiveSceneShadows();
    constexpr std::array<std::string_view,4> moods{"sunny-afternoon","sunset-backlight","oppressive-overcast","extreme-dramatic"};
    return verified_alias_&&profile_.id=="classic-cel"&&
        profile_.signed_preset_sha256=="a0adb9316d4c21aba81da38e289e1cc88968531e5dbb396dc33aaf01cb63af44"&&
        profile_.signed_ramp_sha256=="05e072195d2aa222169f11073986995c8dafb342871ec421b4dfd0e35f019489"&&
        profile_.runtime_supersample&&profile_.viewport_samples==1&&profile_.outlines&&
        !profile_.eye&&!profile_.hair&&!profile_.face&&
        profile_.actor_outline.shadow_pixels==2.8F&&profile_.actor_outline.lit_pixels==1.9F&&
        profile_.actor_outline.linear_ink==std::array<float,3>{.025F,.016F,.046F}&&
        effective&&effective->strength>0.F&&effective->actor_cast&&
        profile_.actor_moods.size()==moods.size()&&profile_.scene_moods.size()==moods.size()&&
        std::ranges::all_of(moods,[&](std::string_view id){
            return std::ranges::any_of(profile_.actor_moods,[&](const auto& m){return m.id==id;})&&
                std::ranges::any_of(profile_.scene_moods,[&](const auto& m){
                    return m.id==id&&m.shadows.strength>0.F&&m.shadows.actor_cast;
                });
        });
}
bool NativeOwnedFidelityGradeSource::Technical1xNoShadowCompatible()const{
    return profile_.signed_preset_sha256.empty()&&profile_.signed_ramp_sha256.empty()&&profile_.viewport_samples==1&&
      !profile_.runtime_supersample&&NoShadow(profile_.EffectiveSceneShadows())&&
      std::ranges::all_of(profile_.scene_moods,[](const auto& m){return NoShadow(m.shadows);});
}
bool NativeOwnedFidelityGradeSource::Technical2xNoShadowCompatible()const{
    return profile_.signed_preset_sha256.empty()&&profile_.signed_ramp_sha256.empty()&&profile_.viewport_samples==1&&
      profile_.runtime_supersample&&NoShadow(profile_.EffectiveSceneShadows())&&
      std::ranges::all_of(profile_.scene_moods,[](const auto& m){return NoShadow(m.shadows);});
}
bool NativeOwnedFidelityGradeSource::Technical2xStaticWorldShadowCompatible()const{
    const auto effective=profile_.EffectiveSceneShadows();
    // Require an actual positive base shadow request, with no dormant actor
    // casting in either base declaration, its override, or any authored mood.
    return profile_.signed_preset_sha256.empty()&&profile_.signed_ramp_sha256.empty()&&profile_.viewport_samples==1&&
        profile_.runtime_supersample&&effective&&effective->strength>0.F&&
        (!profile_.scene_shadows||!profile_.scene_shadows->actor_cast)&&
        (!profile_.scene_shadow_override||!profile_.scene_shadow_override->actor_cast)&&
        std::ranges::all_of(profile_.scene_moods,[](const auto& m){return !m.shadows.actor_cast;});
}
bool NativeOwnedFidelityGradeSource::Technical2xWorldAndActorShadowCompatible()const{
    // Unlike the older technical caster route, reviewed interactive Base
    // cannot acquire its positive cast request only from a dormant mood.
    const auto effective=profile_.EffectiveSceneShadows();
    return Technical2xActorCastCompatible()&&effective&&effective->strength>0.F&&effective->actor_cast;
}
bool NativeOwnedFidelityGradeSource::Technical1xStaticShadowCompatible()const{
    const auto style=profile_.EffectiveSceneShadows();
    return profile_.signed_preset_sha256.empty()&&profile_.signed_ramp_sha256.empty()&&profile_.viewport_samples==1&&
        !profile_.runtime_supersample&&(!style||!style->actor_cast)&&
        std::ranges::all_of(profile_.scene_moods,[](const auto& m){return !m.shadows.actor_cast;});
}
bool NativeOwnedFidelityGradeSource::Technical1xActorCastCompatible()const{
    const auto style=profile_.EffectiveSceneShadows();
    return profile_.signed_preset_sha256.empty()&&profile_.signed_ramp_sha256.empty()&&profile_.viewport_samples==1&&
        !profile_.runtime_supersample&&((style&&style->actor_cast&&style->strength>0.F)||
        std::ranges::any_of(profile_.scene_moods,[](const auto& m){return m.shadows.actor_cast&&m.shadows.strength>0.F;}));
}
bool NativeOwnedFidelityGradeSource::Technical1xWorldAndActorShadowCompatible()const{
    const auto effective=profile_.EffectiveSceneShadows();
    return Technical1xActorCastCompatible()&&effective&&effective->strength>0.F&&effective->actor_cast;
}
bool NativeOwnedFidelityGradeSource::Technical2xActorCastCompatible()const{
    const auto style=profile_.EffectiveSceneShadows();
    return profile_.signed_preset_sha256.empty()&&profile_.signed_ramp_sha256.empty()&&profile_.viewport_samples==1&&
        profile_.runtime_supersample&&((style&&style->actor_cast&&style->strength>0.F)||
        std::ranges::any_of(profile_.scene_moods,[](const auto& m){return m.shadows.actor_cast&&m.shadows.strength>0.F;}));
}
NativeOwnedFidelityGradePlan::Ptr NativeOwnedFidelityGradePlan::Resolve(NativeOwnedFidelityGradeSource::Ptr source,
 NativeOwnedGradeSelection channel,std::string_view mood,Ptr prior,std::string& error){
    if(!source||(prior&&prior->Source()!=source)||(channel!=NativeOwnedGradeSelection::Base&&channel!=NativeOwnedGradeSelection::ActorOnly&&
        channel!=NativeOwnedGradeSelection::SceneOnly&&channel!=NativeOwnedGradeSelection::Paired)){error="Invalid grade source, epoch or channel.";return {};}
    const auto& p=source->Profile();
    if((channel==NativeOwnedGradeSelection::Base&&!mood.empty())||
        (!mood.empty()&&std::ranges::find(p.actor_moods,mood,&NativeActorMood::id)==p.actor_moods.end())){error="Unknown or invalid Fidelity mood.";return {};}
    auto actor=prior?prior->ActorGrade():ResolveActor(p,{});
    auto scene=prior?prior->SceneGrade():ResolveScene(p,{});
    switch(channel){
    case NativeOwnedGradeSelection::Base:actor=ResolveActor(p,{});scene=ResolveScene(p,{});break;
    case NativeOwnedGradeSelection::ActorOnly:actor=ResolveActor(p,mood);break;
    case NativeOwnedGradeSelection::SceneOnly:scene=ResolveScene(p,mood);break;
    case NativeOwnedGradeSelection::Paired:actor=ResolveActor(p,mood);if(!p.scene_moods.empty())scene=ResolveScene(p,mood);break;}
    error.clear();return Ptr(new NativeOwnedFidelityGradePlan(std::move(source),std::move(actor),std::move(scene)));
}
