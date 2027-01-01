#include "native_owned_fidelity_grade.h"
#include "native_project.h"
#include <iostream>
#include <limits>
#include <stdexcept>
namespace {
using S=NativeOwnedFidelityGradeSource;using P=NativeOwnedFidelityGradePlan;using C=NativeOwnedGradeSelection;using V=std::array<float,3>;
void Need(bool ok,const char* m){if(!ok)throw std::runtime_error(m);}
V Unit(V v){const float n=std::hypot(v[0],v[1],v[2]);for(auto& x:v)x/=n;return v;}
struct Mood {const char* id;V actor,shadow,scene,env,sky;float strength,softness;V tint;};
constexpr std::array<Mood,4> moods{{
    {"sunny-afternoon",{.42F,.68F,-.62F},{1.05F,.99F,.92F},{-.45F,.83F,-.33F},{1.07F,1.03F,.93F},{1.F,1.03F,1.12F},.58F,1.1F,{.55F,.69F,.89F}},
    {"sunset-backlight",{-.44F,.28F,.86F},{1.26F,.83F,.77F},{.82F,.34F,-.46F},{1.18F,.88F,.69F},{2.F,.55F,.27F},.74F,1.6F,{.47F,.51F,.78F}},
    {"oppressive-overcast",{.1F,.86F,-.5F},{.76F,.85F,.98F},{-.15F,.96F,.23F},{.87F,.96F,1.04F},{1.83F,.76F,.5F},.24F,2.8F,{.72F,.8F,.89F}},
    {"extreme-dramatic",{.81F,-.39F,-.43F},{.67F,.55F,1.19F},{-.79F,.36F,.49F},{1.09F,.81F,1.02F},{1.15F,.42F,.93F},.87F,.85F,{.39F,.35F,.68F}}
}};
void Verify(const NativeFidelityProfile& p){
    std::string error;auto source=S::Copy(p,error);
    Need(source&&p.id=="classic-cel"&&p.signed_preset_sha256=="a0adb9316d4c21aba81da38e289e1cc88968531e5dbb396dc33aaf01cb63af44"&&
        p.signed_ramp_sha256=="05e072195d2aa222169f11073986995c8dafb342871ec421b4dfd0e35f019489"&&p.outlines&&!p.eye&&!p.hair&&!p.face&&
        p.viewport_samples==1&&p.runtime_supersample&&p.actor_moods.size()==4&&p.scene_moods.size()==4&&
        p.actor_outline.shadow_pixels==2.8F&&p.actor_outline.lit_pixels==1.9F&&p.actor_outline.linear_ink==V{.025F,.016F,.046F}&&
        !source->Technical1xNoShadowCompatible()&&!source->ExactClassic2xValidationCompatible()&& &source->Profile()!=&p,
        "exact original Classic bytes copied for numerical analysis, public Copy cannot issue verified profile authority");
    auto get=[&](C c,std::string_view id={},P::Ptr prior={}){auto r=P::Resolve(source,c,id,prior,error);Need(bool(r),"resolve exact source");return r;};
    auto base=get(C::Base);
    Need(base->ActorGrade().key==Unit({.46F,.35F,-.81F})&&base->ActorGrade().space==ActorKeySpace::Camera&&base->ActorGrade().exposure==V{1,1,1}&&
        base->SceneGrade().key==Unit({-.45F,.83F,-.33F})&&base->SceneGrade().key!=Unit({-.24F,.43F,-.87F})&&
        base->SceneGrade().shadows==NativeSceneShadowStyle{.66F,1.25F,{.52F,.66F,.85F},true},"actual Recipe override versus original independently bound actor key");
    for(const auto& m:moods){
        auto a=get(C::ActorOnly,m.id,base),s=get(C::SceneOnly,m.id,base),pair=get(C::Paired,m.id,base),reset=get(C::Base,{},pair);
        Need(a->ActorGrade().key==Unit(m.actor)&&a->ActorGrade().space==ActorKeySpace::Camera&&a->ActorGrade().shadow_tint==m.shadow&&
            a->SceneGrade()==base->SceneGrade()&&s->ActorGrade()==base->ActorGrade()&&s->SceneGrade().key==Unit(m.scene)&&
            s->SceneGrade().environment_tint==m.env&&s->SceneGrade().sky_tint==m.sky&&s->SceneGrade().shadows==NativeSceneShadowStyle{m.strength,m.softness,m.tint,true}&&
            pair->ActorGrade()==a->ActorGrade()&&pair->SceneGrade()==s->SceneGrade()&&reset->ActorGrade()==base->ActorGrade()&&reset->SceneGrade()==base->SceneGrade(),
            "exact original mood values and independent channels");
        std::cout<<m.id<<" exact resolved values; full render not admitted\n";
    }
    Need(!P::Resolve(S::Copy(p,error),C::ActorOnly,"sunny-afternoon",base,error)&&!P::Resolve(source,C::Base,"sunny-afternoon",base,error)&&
        !P::Resolve(source,C::Paired,"missing",base,error)&&!P::Resolve(source,static_cast<C>(99),{},base,error),"invalid epoch/channel/mood");
    auto d=p;d.signed_preset_sha256.clear();d.signed_ramp_sha256.clear();d.runtime_supersample=false;d.scene_shadows.reset();d.scene_shadow_override.reset();
    for(auto& m:d.scene_moods){m.shadows.strength=0.F;m.shadows.actor_cast=false;}
    auto ds=S::Copy(d,error);Need(ds&&ds->Technical1xNoShadowCompatible(),"explicit unsigned diagnostic only");
    auto caster=p;caster.signed_preset_sha256.clear();caster.signed_ramp_sha256.clear();caster.runtime_supersample=false;
    auto cs=S::Copy(caster,error);Need(cs&&cs->Technical1xActorCastCompatible()&&!cs->Technical1xStaticShadowCompatible()&&
        !source->Technical1xActorCastCompatible(),"explicit unsigned local cast profile only");
    caster.signed_ramp_sha256=p.signed_ramp_sha256;
    auto denied=S::Copy(caster,error);Need(denied&&!denied->Technical1xActorCastCompatible(),"signed ramp identity cast refusal");

    auto d2=p;d2.signed_preset_sha256.clear();d2.signed_ramp_sha256.clear();
    auto d2source=S::Copy(d2,error);
    Need(d2source&&d2source->Technical2xActorCastCompatible()&&!d2source->Technical1xActorCastCompatible()&&
        !source->Technical2xActorCastCompatible(),"strict unsigned 2x versus 1x/signed");
    for(unsigned i=0;i<5;++i){auto bad=d2;switch(i){
        case 0:bad.signed_preset_sha256=p.signed_preset_sha256;break;
        case 1:bad.signed_ramp_sha256=p.signed_ramp_sha256;break;
        case 2:bad.runtime_supersample=false;break;
        case 3:bad.viewport_samples=4;break;
        case 4:bad.scene_shadows.reset();bad.scene_shadow_override.reset();for(auto& m:bad.scene_moods)m.shadows.actor_cast=false;break;}
        const auto denied2=S::Copy(bad,error);
        if(i==3)Need(!denied2,"invalid runtime 2x plus MSAA4 rejected by catalog validation");
        else Need(denied2&&!denied2->Technical2xActorCastCompatible(),"unsupported 2x or signed identity separately refused");}

    auto reviewed_partial=d;reviewed_partial.runtime_supersample=true;
    const auto reviewed_source=S::Copy(reviewed_partial,error);
    Need(reviewed_source&&reviewed_source->Technical2xNoShadowCompatible()&&
        !reviewed_source->Technical1xNoShadowCompatible()&&!reviewed_source->Technical2xActorCastCompatible()&&
        !source->Technical2xNoShadowCompatible()&&!ds->Technical2xNoShadowCompatible(),
        "explicit unsigned 2x/no-shadow catalog distinct from signed, caster and 1x");
    for(unsigned i=0;i<8;++i){auto bad=reviewed_partial;switch(i){
        case 0:bad.signed_preset_sha256=p.signed_preset_sha256;break;
        case 1:bad.signed_ramp_sha256=p.signed_ramp_sha256;break;
        case 2:bad.runtime_supersample=false;break;
        case 3:bad.viewport_samples=4;break;
        case 4:bad.scene_shadows=NativeSceneShadowStyle{.66F,1.25F,{.52F,.66F,.85F},false};break;
        case 5:bad.scene_shadow_override=NativeSceneShadowStyle{.66F,1.25F,{.52F,.66F,.85F},true};break;
        case 6:bad.scene_moods.back().shadows.strength=.1F;break;
        case 7:bad.scene_moods.back().shadows.actor_cast=true;break;}
        const auto invalid=S::Copy(bad,error);
        if(i==3)Need(!invalid,"reviewed partial 2x/MSAA4 invalid catalog");
        else Need(invalid&&!invalid->Technical2xNoShadowCompatible(),"reviewed partial 2x rejects independent signed/shadow/1x catalog");}

    auto static2=p;static2.signed_preset_sha256.clear();static2.signed_ramp_sha256.clear();
    if(static2.scene_shadows)static2.scene_shadows->actor_cast=false;
    if(static2.scene_shadow_override)static2.scene_shadow_override->actor_cast=false;
    for(auto& m:static2.scene_moods)m.shadows.actor_cast=false;
    const auto static2_source=S::Copy(static2,error);
    Need(static2_source&&static2_source->Technical2xStaticWorldShadowCompatible()&&
        !static2_source->Technical2xNoShadowCompatible()&&!static2_source->Technical2xActorCastCompatible()&&
        !source->Technical2xStaticWorldShadowCompatible()&&!reviewed_source->Technical2xStaticWorldShadowCompatible(),
        "distinct unsigned 2x world-only retained static shadows");
    auto check_static=[&](C channel,std::string_view id,const NativeSceneShadowStyle& original){
        auto plan=P::Resolve(static2_source,channel,id,{},error);
        auto expected=original;expected.actor_cast=false;
        Need(plan&&plan->SceneGrade().shadows==expected,"retained exact signed world-shadow style except actor cast");};
    check_static(C::Base,{},*p.EffectiveSceneShadows());
    for(const auto& m:p.scene_moods)check_static(C::Paired,m.id,m.shadows);
    for(unsigned i=0;i<9;++i){auto bad=static2;switch(i){
        case 0:bad.signed_preset_sha256=p.signed_preset_sha256;break;
        case 1:bad.signed_ramp_sha256=p.signed_ramp_sha256;break;
        case 2:bad.runtime_supersample=false;break;
        case 3:bad.viewport_samples=4;break;
        case 4:bad.scene_shadows=NativeSceneShadowStyle{.66F,1.25F,{.52F,.66F,.85F},true};break;
        case 5:bad.scene_shadow_override=NativeSceneShadowStyle{.66F,1.25F,{.52F,.66F,.85F},true};break;
        case 6:bad.scene_moods.back().shadows.actor_cast=true;break;
        case 7:bad.scene_shadow_override=NativeSceneShadowStyle{0.F,1.25F,{.52F,.66F,.85F},false};break;
        case 8:bad.scene_shadows.reset();bad.scene_shadow_override.reset();break;}
        const auto invalid=S::Copy(bad,error);
        if(i==3)Need(!invalid,"static world 2x/MSAA4 invalid catalog");
        else Need(invalid&&!invalid->Technical2xStaticWorldShadowCompatible(),"static world 2x rejects signed/cast/no base/1x catalog");}
    Need(d2source->Technical2xWorldAndActorShadowCompatible()&&!source->Technical2xWorldAndActorShadowCompatible()&&
        !static2_source->Technical2xWorldAndActorShadowCompatible()&&!reviewed_source->Technical2xWorldAndActorShadowCompatible(),
        "reviewed world/actor 2x requires actual positive base cast and distinct unsigned catalog");
    const auto check_full=[&](C channel,std::string_view id,const NativeSceneShadowStyle& expected){
        const auto plan=P::Resolve(d2source,channel,id,{},error);
        Need(plan&&plan->SceneGrade().shadows==expected,"retained entire authored cast shadow style");
    };
    check_full(C::Base,{},*p.EffectiveSceneShadows());
    for(const auto& m:p.scene_moods)check_full(C::Paired,m.id,m.shadows);
    for(unsigned i=0;i<7;++i){auto bad=d2;switch(i){
        case 0:bad.signed_preset_sha256=p.signed_preset_sha256;break;
        case 1:bad.signed_ramp_sha256=p.signed_ramp_sha256;break;
        case 2:bad.runtime_supersample=false;break;
        case 3:bad.viewport_samples=4;break;
        case 4:bad.scene_shadow_override=NativeSceneShadowStyle{.66F,1.25F,{.52F,.66F,.85F},false};break;
        case 5:bad.scene_shadow_override=NativeSceneShadowStyle{0.F,1.25F,{.52F,.66F,.85F},true};break;
        case 6:bad.scene_shadows.reset();bad.scene_shadow_override.reset();break;}
        const auto invalid=S::Copy(bad,error);
        if(i==3)Need(!invalid,"reviewed world/actor 2x/MSAA4 invalid catalog");
        else Need(invalid&&!invalid->Technical2xWorldAndActorShadowCompatible(),
            "reviewed world/actor 2x rejects signed/no positive base/1x even with dormant cast moods");}

    Need(!d2source->ExactClassic2xValidationCompatible()&&!static2_source->ExactClassic2xValidationCompatible()&&
        !reviewed_source->ExactClassic2xValidationCompatible(),"unsigned public Copy cannot become exact verified source");
    auto static_only=d;static_only.scene_shadows=NativeSceneShadowStyle{.66F,1.25F,{.52F,.66F,.85F},false};
    auto ss=S::Copy(static_only,error);
    Need(ss&&ss->Technical1xStaticShadowCompatible()&&!ss->Technical1xNoShadowCompatible()&&
        !source->Technical1xStaticShadowCompatible(),"separate static-only diagnostic, signed full refused");
    for(int i=0;i<5;++i){auto bad=static_only;switch(i){
        case 0:bad.scene_shadows->actor_cast=true;break;
        case 1:bad.scene_moods.back().shadows.actor_cast=true;break;
        case 2:bad.runtime_supersample=true;break;case 3:bad.signed_ramp_sha256=p.signed_ramp_sha256;break;
        case 4:bad.viewport_samples=4;break;}
        auto x=S::Copy(bad,error);Need(x&&!x->Technical1xStaticShadowCompatible(),"static-only unsupported catalog denied");}

    auto o=d;o.actor_key_light=V{0,0,1};o.actor_key_space=ActorKeySpace::Actor;o.scene_key_light_override=V{0,1,0};
    o.scene_shadow_override=NativeSceneShadowStyle{0,.25F,{.7F,.8F,.9F},false};o.face_key=NativeFaceKey{V{1,0,0},ActorKeySpace::World,V{.8F,.7F,.6F}};
    o.actor_exposure_linear={.1F,.2F,.3F};o.actor_moods[0].exposure_linear={0,.5F,1};
    auto os=S::Copy(o,error);auto ob=P::Resolve(os,C::Base,{}, {},error),om=P::Resolve(os,C::ActorOnly,o.actor_moods[0].id,ob,error);
    Need(ob&&om&&ob->ActorGrade().key==V{0,0,1}&&ob->ActorGrade().space==ActorKeySpace::Actor&&ob->ActorGrade().exposure==V{.1F,.2F,.3F}&&
        ob->SceneGrade().key==V{0,1,0}&&ob->SceneGrade().shadows==o.scene_shadow_override&&om->ActorGrade().face==o.face_key&&
        om->ActorGrade().exposure==V{0,.5F,1}&&om->SceneGrade()==ob->SceneGrade(),"explicit effective override and inherited face");
    o.actor_exposure_linear={1,1,1};Need(os->Profile().actor_exposure_linear==V{.1F,.2F,.3F},"immutable source copy");
    auto l=d;l.scene_moods.clear();l.actor_key_light.reset();l.actor_key_space=ActorKeySpace::World;
    auto ls=S::Copy(l,error);auto lb=P::Resolve(ls,C::Base,{}, {},error),lm=P::Resolve(ls,C::Paired,"sunny-afternoon",lb,error);
    Need(lb&&lm&&lb->ActorGrade().key==Unit(l.key_light)&&lm->SceneGrade()==lb->SceneGrade(),"legacy actor-only paired preserves independent scene");
    for(int i=0;i<8;++i){auto b=d;switch(i){
        case 0:b.actor_exposure_linear[0]=std::numeric_limits<float>::quiet_NaN();break;
        case 1:b.actor_moods.push_back(b.actor_moods.front());break;
        case 2:b.scene_moods.push_back(b.scene_moods.front());break;
        case 3:b.actor_moods[0].space=static_cast<ActorKeySpace>(99);break;
        case 4:b.ramp.default_ramp.count=99;break;case 5:b.actor_outline.shadow_pixels=7.F;break;
        case 6:b.scene_key_light_override=V{0,0,0};break;case 7:b.face_key=NativeFaceKey{V{0,0,0}};break;}
        Need(!S::Copy(b,error),"invalid complete catalog refused");}
    for(int i=0;i<6;++i){auto b=d;switch(i){
        case 0:b.runtime_supersample=true;break;case 1:b.viewport_samples=4;break;
        case 2:b.scene_moods.back().shadows.strength=.1F;break;case 3:b.scene_moods.back().shadows.actor_cast=true;break;
        case 4:b.signed_preset_sha256=p.signed_preset_sha256;break;case 5:b.signed_ramp_sha256=p.signed_ramp_sha256;break;}
        auto s=S::Copy(b,error);Need(s&&!s->Technical1xNoShadowCompatible(),"unsupported or signed identity refused independently");}
}
}
int main(int argc,char** argv){if(argc!=2)return 1;std::string error;auto p=LoadNativeProject(argv[1],error);
    if(!p||!p->SelectedFidelity()){std::cerr<<error<<'\n';return 2;}
    try{Verify(*p->SelectedFidelity());}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 3;}return 0;}
