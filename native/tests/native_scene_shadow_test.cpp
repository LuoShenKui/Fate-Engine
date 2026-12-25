#include "scene_renderer.h"
#include "scene_geometry.h"
#include "native_project.h"
#include "native_character_motion.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

namespace
{
using Pixel=std::array<std::uint8_t,4>;
using Image=std::vector<Pixel>;
constexpr std::uint16_t width=256, height=256;

void Require(bool v,const char* why)
{
    if (!v) throw std::runtime_error(why);
}

void Box(SceneGeometry& g,std::array<float,3> pivot,std::array<float,3> size,
         std::array<float,3> color,bool hidden=false,bool background=false)
{
    const auto a=g.triangles.size(), p=g.positions.size();
    const auto box=BuildStaticCollisionBoxGeometry({pivot,size},{0.F,0.F,0.F},0.F,1.F);
    Require(box && AppendTranslatedStaticGeometry(g,*box,{0,0,0}),"box mesh");
    g.color_ranges.push_back({a,g.triangles.size(),color,hidden?0.F:1.F,hidden});
    if (background) g.background=SceneGeometry::Background{a,g.triangles.size(),p,g.positions.size()};
}

SceneGeometry Geometry(bool textured)
{
    SceneGeometry g;
    g.positions={-4,0,-4,-4,0,4,4,0,4,4,0,-4};
    g.triangles={0,1,2,0,2,3};
    if (textured)
    {
        auto png=std::make_shared<SceneGeometry::EmbeddedImage>();
        png->bytes={137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,2,0,0,0,2,8,2,0,0,0,253,212,154,115,
            0,0,0,22,73,68,65,84,120,156,99,252,255,255,63,3,3,3,19,3,3,3,3,3,3,0,36,6,3,1,252,53,222,
            155,0,0,0,0,73,69,78,68,174,66,96,130};
        using UV=std::array<float,2>;
        auto coords=std::make_shared<std::vector<UV>>(std::initializer_list<UV>{
            {0,0},{0,1},{1,1},{0,0},{1,1},{1,0}});
        g.texture_ranges.push_back({{0,6,{.28F,.74F,.52F}},png,coords,
            SceneGeometry::Wrap::Clamp,SceneGeometry::Wrap::Clamp});
    }
    else g.color_ranges.push_back({0,6,{.28F,.74F,.52F}});
    // A real middle caster above the floor. Same-shaped transparent and
    // presentation-only controls must not create false environment shadows.
    Box(g,{0,1,.85F},{.5F,1.F,.5F},{.64F,.27F,.11F});
    Box(g,{0,1,2.55F},{.5F,1.F,.5F},{.6F,.0F,.6F},true);
    Box(g,{0,2,-2.55F},{.5F,1.F,.5F},{.45F,.65F,.8F},false,true);
    return g;
}

Image Capture(SceneRenderer& renderer,SceneViewportTarget& target)
{
    const auto color=renderer.SubmitViewport(target,width,height);
    Require(bgfx::isValid(color),"render target");
    const auto readback=bgfx::createTexture2D(width,height,false,1,bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
    Require(bgfx::isValid(readback),"readback texture");
    Image image(std::size_t(width)*height);
    bgfx::blit(SceneRenderer::viewport_view+1,{.handle=readback},{.handle=color});
    bgfx::frame();
    const auto ready=bgfx::read({.handle=readback},image.data());
    Require(ready!=UINT32_MAX,"start readback");
    while (bgfx::frame()<ready) {}
    bgfx::destroy(readback);
    return image;
}

Pixel At(const SceneRenderer& renderer,const Image& image,float x,float z)
{
    const auto mapped=renderer.ProjectViewport(width,height,{x,0,z});
    Require(mapped.has_value(),"sample point maps onto receiver");
    auto u=static_cast<unsigned>((*mapped)[0]*width), v=static_cast<unsigned>((*mapped)[1]*height);
    Require(u<width && v<height,"sample within render target");
    return image[v*width+u];
}

void Debug(const char* name,const Pixel& p)
{
    std::cout << name << "=("<<int(p[0])<<','<<int(p[1])<<','<<int(p[2])<<") ";
}

bool Shadowed(const Pixel& off,const Pixel& on)
{
    // Expected authored RGB multiplication (not grayscale occlusion).
    return std::abs(float(on[0])-off[0]*.25F)<=4.F &&
           std::abs(float(on[1])-off[1]*.50F)<=4.F &&
           std::abs(float(on[2])-off[2]*.75F)<=4.F && off[1]>100;
}

void Verify(bool textured)
{
    auto g=Geometry(textured);
    SceneRenderer renderer;
    Require(renderer.Initialize(g,false),"scene renderer");
    SceneViewportTarget target;
    Require(renderer.SetRampLightDirection({1,1,0}),"light direction");
    const auto baseline=Capture(renderer,target);
    const auto pos=At(renderer,baseline,1.5F,.85F),neg=At(renderer,baseline,-1.5F,.85F);
    Require(pos==neg && pos[1]>100,"unshadowed receiver on both sides");
    NativeSceneShadowStyle style{1.F,1.F,{.25F,.5F,.75F}};
    Require(renderer.SetSceneShadowStyle(style),"supported scene shadows");
    const auto west=Capture(renderer,target);
    Require(renderer.SceneShadowsActive(),"shadow map submitted");
    Require(Capture(renderer,target)==west,"static light-space map must be stable across frames");
    const auto west_pos=At(renderer,west,1.5F,.85F),west_neg=At(renderer,west,-1.5F,.85F);
    Debug("base",neg);Debug("west x+",west_pos);Debug("west x-",west_neg);
    Require(Shadowed(neg,west_neg) && west_pos==pos,"caster projects down-light only");
    Require(Shadowed(At(renderer,baseline,-.57F,.85F),At(renderer,west,-.57F,.85F)),
            "cast shadow must remain attached to the physical box contact");
    Require(At(renderer,west,-1.5F,-.85F)==At(renderer,baseline,-1.5F,-.85F),
            "asymmetric caster must not be mirrored across the shadow map");
    // The otherwise identical transparent and background boxes must not darken the receiver.
    for (float z : {-2.55F,2.55F})
        Require(At(renderer,west,-1.6F,z)==At(renderer,baseline,-1.6F,z),"non-caster produced shadow");
    // Direction changed while camera and geometry stay fixed.
    Require(renderer.SetRampLightDirection({-1,1,0}),"reverse light direction");
    const auto east=Capture(renderer,target);
    const auto east_pos=At(renderer,east,1.5F,.85F),east_neg=At(renderer,east,-1.5F,.85F);
    Debug("east x+",east_pos);Debug("east x-",east_neg);std::cout << '\n';
    Require(Shadowed(pos,east_pos) && east_neg==neg,"shadow follows scene light");
    Require(east!=west,"moving light changes cast shadow");
    // Also verify the other axis, including the texture's vertical origin.
    Require(renderer.SetRampLightDirection({0,1,1}),"rotate light into z");
    const auto north=Capture(renderer,target);
    Require(Shadowed(At(renderer,baseline,0,-.65F),At(renderer,north,0,-.65F)) &&
        At(renderer,north,0,2.3F)==At(renderer,baseline,0,2.3F),
        "z-directed or asymmetric shadow map projection incorrect");
    Require(renderer.SetRampLightDirection({-1,1,0}) && Capture(renderer,target)==east,
        "scene key A/B/A map recovers exactly");
    // Independent character light must not redirect environment shadows.
    Require(renderer.SetActorKeyLight(std::array<float,3>{0,1,1}),"independent role light");
    Require(Capture(renderer,target)==east,"role key changed the scene shadow");
    const auto before_invalid=east;
    Require(!renderer.SetSceneShadowStyle(NativeSceneShadowStyle{1.F,4.F,{.25F,.5F,.75F}}) &&
            Capture(renderer,target)==before_invalid,"invalid softness mutated live style");
    Require(renderer.SetSceneShadowStyle(std::nullopt),"disable scene shadows");
    Require(Capture(renderer,target)==baseline && !renderer.SceneShadowsActive(),
            "off must restore original pixels exactly");
    std::cout << (textured?"textured":"flat") << " receiver: directed cast, excluded alpha and sky, independent role key, exact off.\n";
    bgfx::resetView(SceneRenderer::viewport_view);
}

void VerifyInstanceNonCaster(bool textured)
{
    auto geometry=Geometry(textured);
    const auto found=std::ranges::find_if(geometry.color_ranges,[](const auto& paint) {
        return paint.linear_rgb==std::array{.64F,.27F,.11F};
    });
    Require(found!=geometry.color_ranges.end(),"opaque test caster range");
    const auto bounds=SceneGeometry::NoSceneShadowRange{found->first_index,found->end_index};
    SceneRenderer normal,excluded;
    SceneViewportTarget a,b;
    Require(normal.Initialize(geometry,false),"normal scene");
    geometry.no_scene_shadow.push_back(bounds);
    Require(excluded.Initialize(geometry,false),"explicit non-caster scene");
    Require(normal.SetRampLightDirection({1,1,0}) && excluded.SetRampLightDirection({1,1,0}),"same scene light");
    const auto baseline=Capture(normal,a);
    Require(Capture(excluded,b)==baseline,"non-caster must remain visible when shadows are disabled");
    NativeSceneShadowStyle style{1.F,1.F,{.25F,.5F,.75F}};
    Require(normal.SetSceneShadowStyle(style) && excluded.SetSceneShadowStyle(style),"scene shadow preflight");
    const auto shadowed=Capture(normal,a),excluded_shadow=Capture(excluded,b);
    Require(Shadowed(At(normal,baseline,-1.5F,.85F),At(normal,shadowed,-1.5F,.85F)),
        "opaque caster positive control");
    Require(At(excluded,excluded_shadow,-1.5F,.85F)==At(excluded,baseline,-1.5F,.85F),
        "explicit visible non-caster still darkens the receiver");
    Require(excluded.SetSceneShadowStyle(std::nullopt) && Capture(excluded,b)==baseline,
        "explicit non-caster shadow off did not restore exact pixels");
    SceneGeometry bad=geometry;bad.no_scene_shadow[0].first_index+=1;
    SceneRenderer rejected;Require(!rejected.Initialize(bad,false),"misaligned non-caster interval was accepted");
    std::cout << "Explicit visible non-caster: shadow removed, ordinary color remains exact.\n";
}

void VerifyReceiverPlane(bool textured)
{
    auto g=Geometry(textured);
    g.positions.resize(12);g.triangles.resize(6);
    g.color_ranges.resize(textured?0:1);g.background.reset();
    SceneRenderer r;SceneViewportTarget target;
    Require(r.Initialize(g,false),"isolated planar receiver");
    for (const auto light : {std::array<float,3>{1.F,.08F,0.F},{-.8F,.14F,.6F},{.2F,.22F,-1.F}})
    {
        Require(r.SetRampLightDirection(light),"grazing receiver light");
        for (const auto camera : {CameraPlacement{},CameraPlacement{{2.F,2.F,2.F},{0.F,.5F,0.F},true}})
        {
            r.SetCamera(camera);
            Require(r.SetSceneShadowStyle(std::nullopt),"receiver off");
            const auto off=Capture(r,target);
            for (float radius:{0.F,1.F,2.8F,3.F})
            {
                Require(r.SetSceneShadowStyle(NativeSceneShadowStyle{1.F,radius,{.25F,.5F,.75F}}),
                    "receiver shadow setup");
                const auto on=Capture(r,target);
                std::size_t changed=0;
                for(std::size_t i=0;i<on.size();++i) changed+=on[i]!=off[i];
                std::cout<<(textured?"textured":"flat")<<" grazing "
                    <<light[0]<<','<<light[1]<<','<<light[2]<<" kernel "<<radius<<" false-shadow pixels "<<changed<<'\n';
                Require(changed==0,"isolated receiver must never self-shadow");
            }
        }
    }
    bgfx::resetView(SceneRenderer::viewport_view);
}

SkinnedCharacter CastFixture()
{
    SkinnedCharacter a;
    const CharacterMatrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    a.node_names={"body","bangs"};
    a.node_parents={std::nullopt,std::nullopt};
    a.bind_world=a.bind_local={identity,identity};
    a.skins={{{0,identity}},{{1,identity}}};
    CharacterMaterial body{};
    body.name="opaque plate"; body.base_color={.8F,.15F,.1F,1}; body.alpha=CharacterMaterial::Alpha::Opaque;
    CharacterMaterial mask=body;
    mask.name="masked bangs"; mask.alpha=CharacterMaterial::Alpha::Mask;
    mask.alpha_cutoff=.5F; mask.base_texture=0; mask.face_layer=FaceLayerRole::BangsOccluder;
    mask.semantic="Hair";
    CharacterMaterial blend=body;
    blend.name="transparent reveal"; blend.alpha=CharacterMaterial::Alpha::Blend;
    blend.base_color[3]=.7F; blend.face_layer=FaceLayerRole::RevealLine;
    a.materials={body,mask,blend};
    a.images.push_back({"half alpha","image/png",{137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,4,0,0,0,4,8,6,0,0,0,169,241,158,126,0,0,0,26,73,68,65,84,120,156,99,252,255,255,255,127,6,8,96,100,96,96,96,96,98,64,3,132,5,0,6,149,4,5,154,185,196,25,0,0,0,0,73,69,78,68,174,66,96,130}});
    a.textures.push_back({0,33071,33071,9728,9728});
    auto plate=[&](float z0,float z1,float y,std::uint32_t skin,std::uint32_t slot)
    {
        const auto mesh=static_cast<std::uint32_t>(a.vertex_streams.size());
        std::vector<SkinVertex> vertices;
        for (auto pos : {std::array<float,3>{-.35F,y,z0},{-.35F,y,z1},{.35F,y,z1},{.35F,y,z0}})
        {
            SkinVertex v{};
            v.position=pos;v.weights={1,0,0,0};
            v.normal=std::array<float,3>{0,1,0};
            v.uv0=std::array<float,2>{(pos[2]-z0)/(z1-z0),(pos[0]+.35F)/.7F};
            vertices.push_back(v);
        }
        a.vertex_streams.push_back(std::move(vertices));
        a.primitives.push_back({skin,skin,slot,mesh,{0,1,2,0,2,3},{},{}});
    };
    plate(-.4F,.4F,1.1F,0,0);
    plate(1.2F,2.2F,1.F,1,1);
    plate(-2.3F,-1.5F,1.F,0,2);
    return a;
}

void VerifyExpressionSkin()
{
    auto a=CastFixture();
    for (std::size_t i=0;i<a.primitives.size();++i) a.primitives[i].mesh=static_cast<std::uint32_t>(i);
    const auto& p=a.primitives[0];
    constexpr std::array<float,3> shift{0.F,0.F,.8F};
    a.morph_delta_streams.emplace_back(a.vertex_streams[p.vertex_stream].size(),shift);
    a.primitives[0].morph_targets.push_back({"Expression delta",0.F,0,{},{}});
    a.expressions.push_back({"joy",false,{{0,0,1.F}}});
    auto baked=a;
    for (auto& vertex:baked.vertex_streams[p.vertex_stream])
        for (std::size_t axis=0;axis<3;++axis) vertex.position[axis]+=shift[axis];
    auto g=Geometry(false);
    g.positions.resize(12);g.triangles.resize(6);g.color_ranges.resize(1);g.background.reset();
    NativeSceneShadowStyle style{1.F,1.F,{.25F,.5F,.75F},true};
    Image expressed;
    {
        SceneRenderer r;
        SceneViewportTarget target;
        Require(r.Initialize(g,false) && r.SetCharacter(a,{0,0,0}),"expression fixture init");
        Require(r.SetRampLightDirection({1,1,0}) && r.SetSceneShadowStyle(style),"expression light");
        const auto neutral=Capture(r,target);
        const auto joy=std::array{CharacterExpressionAmount{"joy",1.F}};
        Require(r.SetCharacterExpressionMix(joy),"apply authored expression");
        expressed=Capture(r,target);
        Require(expressed!=neutral && r.ActorShadowBuildCount()==2 && r.StaticShadowBuildCount()==1,
            "expression should change color/cast without rebuilding static scene");
        Require(r.SetCharacterExpressionMix(joy) && Capture(r,target)==expressed && r.ActorShadowBuildCount()==2,
            "held expression must not rebuild actor shadow");
        Require(!r.SetCharacterExpressionMix(std::array{CharacterExpressionAmount{"invalid",1.F}}) &&
            Capture(r,target)==expressed,"reject invalid expression without changing rendered state");
        Require(r.SetCharacterExpressionMix({}) && Capture(r,target)==neutral && r.ActorShadowBuildCount()==3,
            "clearing expression restores original exact geometry");
        auto moved=a.bind_world;
        Require(!moved.empty(),"valid expression pose fixture");
        moved[0][12]+=.18F;
        Require(r.SetCharacterExpressionMix(joy) && r.SetCharacterPose(moved),"separate pose/expression reference");
        const auto separate=Capture(r,target);
        Require(separate!=neutral && separate!=expressed && r.ActorShadowBuildCount()==4,"separate reference visibly changes pose");
        Require(r.SetCharacterExpressionMix({}) && r.SetCharacterPose(a.bind_world) &&
            Capture(r,target)==neutral && r.ActorShadowBuildCount()==5,"separate reference restores neutral");
        Require(r.SetCharacterPoseExpression(moved,joy) && Capture(r,target)==separate &&
            r.ActorShadowBuildCount()==6 && r.StaticShadowBuildCount()==1,
            "combined actual pose/expression color and actor cast equals separate publication");
        Require(r.SetCharacterPoseExpression(moved,joy) && Capture(r,target)==separate &&
            r.ActorShadowBuildCount()==6,"combined held publication preserves actor shadow cache");
        Require(!r.SetCharacterPoseExpression(a.bind_world,std::array{CharacterExpressionAmount{"invalid",1.F}}) &&
            Capture(r,target)==separate && r.ActorShadowBuildCount()==6,
            "invalid combined expression does not publish proposed pose");
        Require(r.SetCharacterPoseExpression(a.bind_world,{}) && Capture(r,target)==neutral &&
            r.ActorShadowBuildCount()==7,"combined clearing restores exact original color and cast");
        bgfx::resetView(SceneRenderer::viewport_view);
    }
    {
        SceneRenderer r;
        SceneViewportTarget target;
        Require(r.Initialize(g,false) && r.SetCharacter(baked,{0,0,0}),"baked expression reference init");
        Require(r.SetRampLightDirection({1,1,0}) && r.SetSceneShadowStyle(style),"baked expression light");
        Require(Capture(r,target)==expressed,"authored expression color and actor cast must match baked mesh");
        bgfx::resetView(SceneRenderer::viewport_view);
    }
    std::cout << "Authored expression skin: baked color and cast equivalence, held cache, rejection and exact clear passed.\n";
}

void VerifyActor()
{
    auto g=Geometry(false);
    // Keep only ground and add a separate far static caster. Actor and
    // static depth caches must be independent and their coverage a union.
    g.positions.resize(12);g.triangles.resize(6);g.color_ranges.resize(1);g.background.reset();
    Box(g,{0,1,3.1F},{.5F,1.F,.5F},{.64F,.27F,.11F});
    auto a=CastFixture();
    SceneViewportTarget target;
    SceneRenderer r;
    Require(r.Initialize(g,false) && r.SetCharacter(a,{0,0,0}),"actor shadow fixture init");
    Require(r.SetRampLightDirection({1,1,0}),"scene light");
    NativeSceneShadowStyle off{1.F,1.F,{.25F,.5F,.75F},false},on=off;
    on.actor_cast=true;
    Require(r.SetSceneShadowStyle(off),"static-only control");
    const auto baseline=Capture(r,target);
    Require(r.StaticShadowBuildCount()==1 && r.ActorShadowBuildCount()==0,"separate caches before actor cast");
    Require(r.SetSceneShadowStyle(on),"actor cast enabled");
    const auto both=Capture(r,target);
    Require(r.ActorShadowActive() && r.ActorShadowBuildCount()==1 && r.StaticShadowBuildCount()==1,
            "independent local map allocation");
    Debug("body off",At(r,baseline,-1.1F,0));Debug("body on",At(r,both,-1.1F,0));
    Debug("bangs",At(r,both,-1.F,1.35F));Debug("hole",At(r,both,-1.F,2.05F));std::cout << '\n';
    Require(Shadowed(At(r,baseline,-1.1F,0),At(r,both,-1.1F,0)),
            "actual opaque posed plate must cast down-light");
    Require(Shadowed(At(r,baseline,-1.F,1.35F),At(r,both,-1.F,1.35F)) &&
            At(r,baseline,-1.F,2.05F)==At(r,both,-1.F,2.05F),
            "masked bangs must cast only their authored alpha, including front bangs");
    Require(At(r,baseline,-1.F,-1.9F)==At(r,both,-1.F,-1.9F),"blended reveal must not cast");
    Require(Capture(r,target)==both && r.ActorShadowBuildCount()==1,"held pose/root map is stable");
    r.SetCamera({{2,2,2},{0,.5F,0},true});
    Capture(r,target);
    Require(r.ActorShadowBuildCount()==1 && r.StaticShadowBuildCount()==1,"camera-only orbit recast a world shadow");
    r.SetCamera({});
    Require(Capture(r,target)==both,"round trip camera must restore exact image");
    r.PlaceCharacter({.6F,0,0},0);
    const auto moved=Capture(r,target);
    Require(r.ActorShadowBuildCount()==2 && r.StaticShadowBuildCount()==1 &&
        At(r,moved,-1.1F,0)==At(r,baseline,-1.1F,0) &&
        Shadowed(At(r,baseline,-.5F,0),At(r,moved,-.5F,0)),
        "root movement must shift a held silhouette independently of static map");
    auto pose=a.bind_world;
    pose[1][14]-=.7F;
    Require(r.SetCharacterPose(pose),"publish changed bone pose");
    const auto posed=Capture(r,target);
    Require(r.ActorShadowBuildCount()==3 && r.StaticShadowBuildCount()==1 &&
        Shadowed(At(r,baseline,-.4F,.65F),At(r,posed,-.4F,.65F)) &&
        At(r,posed,-.4F,1.35F)==At(r,baseline,-.4F,1.35F),
        "published skeleton deformation must move the masked shadow");
    Require(r.SetCharacterPose(pose) && Capture(r,target)==posed && r.ActorShadowBuildCount()==3,
            "same published pose must not invalidate the cached shadow");
    Require(r.SetRampLightDirection({-1,1,0}),"reversed scene key");
    const auto east=Capture(r,target);
    Require(r.ActorShadowBuildCount()==4 && r.StaticShadowBuildCount()==2 &&
            Shadowed(At(r,baseline,1.7F,0),At(r,east,1.7F,0)),
            "actor cast must follow scene direction");
    Require(r.SetActorKeyLight(std::array<float,3>{0,1,1}),"independent actor key");
    Require(Capture(r,target)==east && r.ActorShadowBuildCount()==4,"role light must not redirect caste shadow");
    Require(r.SetSceneShadowStyle(off),"turn only actor cast off");
    const auto moved_off=Capture(r,target);
    Require(!r.ActorShadowActive() && moved_off!=east,"dynamic off keeps static shadows");
    Require(r.SetSceneShadowStyle(on) && Capture(r,target)==east && r.ActorShadowBuildCount()==4,
            "dynamic shadow exact restore");
    // Place the body in the existing static shadow and verify already fully
    // dark receivers are not multiplied a second time.
    Require(r.SetRampLightDirection({1,1,0}) && r.SetCharacterPose(a.bind_world),"reset controls");
    r.PlaceCharacter({0,0,3.1F},0);
    Require(r.SetSceneShadowStyle(off),"static overlap control");
    const auto alone=Capture(r,target);
    Require(r.SetSceneShadowStyle(on),"actor overlap");
    const auto unioned=Capture(r,target);
    Require(Shadowed(At(r,baseline,-1.1F,0),At(r,alone,-1.1F,3.1F)) &&
        At(r,alone,-1.1F,3.1F)==At(r,unioned,-1.1F,3.1F),"overlap must use max, not multiply");
    std::cout << "Actor cast: opaque and cutout silhouette, transparent negative, held/camera exact, root and pose move, independent scene key and overlap union passed.\n";
    bgfx::resetView(SceneRenderer::viewport_view);
}

// No external asset dependency: exercise both flat and textured
// receivers, independently cached posed actors and the distance transition.
void VerifyFarActors(bool textured)
{
    auto g=Geometry(textured);
    g.positions.resize(12);g.triangles.resize(6);g.color_ranges.resize(textured?0:1);g.background.reset();
    g.positions={-20,0,-4,-20,0,4,20,0,4,20,0,-4};
    auto a=CastFixture();
    SceneRenderer r;CharacterGpu peer;SceneViewportTarget target;
    Require(r.Initialize(g,false)&&r.SetCharacter(a,{0,0,0})&&peer.Initialize(a),"far actor fixture");
    Require(r.SetRampLightDirection({1,1,0})&&r.SetSceneShadowStyle(NativeSceneShadowStyle{1.F,1.F,{.25F,.5F,.75F},true}),"far actor light");
    std::array<float,3> position{10,0,0};
    const auto camera=[&](float x){r.SetCamera({{x,4,3},{x,.5F,0},true});};
    const auto capture=[&](bool cast){
        const SceneRenderer::ActorPairSubmission actor{&peer,position,0,true,cast};
        const auto color=r.SubmitActorPairViewport(target,width,height,actor,true);
        Require(bgfx::isValid(color)&&r.ActorShadowActive(),"distant actor must render");
        const auto read=bgfx::createTexture2D(width,height,false,1,bgfx::TextureFormat::RGBA8,
            BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
        Require(bgfx::isValid(read),"far cast readback");
        bgfx::blit(SceneRenderer::actor_pair_scene_view+1,{.handle=read},{.handle=color});
        bgfx::frame();Image image(std::size_t(width)*height);
        const auto ready=bgfx::read({.handle=read},image.data());Require(ready!=UINT32_MAX,"far cast read");
        while(bgfx::frame()<ready){}
        bgfx::destroy(read);bgfx::resetView(SceneRenderer::actor_pair_scene_view+1);
        return image;
    };
    camera(0);
    const auto primary=capture(true);
    Require(primary==capture(false)&&primary==capture(true),"peer outside primary frustum must not disturb near image");
    camera(10);
    const auto on=capture(true),off=capture(false);
    Require(on!=off&&capture(true)==on,"peer shadow enable/disable exact restore");
    std::size_t shadowed=0,brighter=0;
    for(std::size_t i=0;i<on.size();++i){
        shadowed+=on[i]!=off[i];
        for(int c=0;c<3;++c)brighter+=on[i][c]>off[i][c]+1;
    }
    Require(shadowed>20&&brighter==0,"peer cast only darkens receiver");
    Require(r.ActorShadowBuildCount()==1&&r.PeerShadowBuildCount()==1&&r.StaticShadowBuildCount()==1,"independent cache held across camera");
    auto pose=a.bind_world;pose[1][14]-=.7F;
    Require(peer.Update(pose),"peer skeleton pose");
    const auto posed=capture(true);
    Require(posed!=on&&r.ActorShadowBuildCount()==1&&r.PeerShadowBuildCount()==2,"peer pose only invalidates peer cache");
    position={1.5F,0,0};camera(0);capture(true);
    position={10,0,0};camera(10);
    Require(capture(true)==posed&&r.ActorShadowBuildCount()==3&&r.PeerShadowBuildCount()==2,"shared/far boundary restores isolated peer map");
    Require(r.SetRampLightDirection({-1,1,0}),"far reversed light");
    const auto east=capture(true);
    Require(east!=posed&&r.ActorShadowBuildCount()==4&&r.PeerShadowBuildCount()==3&&r.StaticShadowBuildCount()==2,"scene direction invalidates both maps once");
    Require(capture(true)==east,"held reversed light");
    std::cout<<(textured?"textured":"flat")<<" far actor cast receiver pixels "<<shadowed<<", independent cache and exact transition passed.\n";
}

// Same real signed street and actor. A static-only pair establishes the
// exact background difference mask. The actor-on pair must not change
// anywhere outside that mask, as only receivers consume the depth map.
void VerifyProject(const char* descriptor,const char* folder)
{
    std::string error;
    const auto loaded=LoadNativeProject(descriptor,error);
    Require(loaded.has_value(),error.c_str());
    const auto& p=*loaded;
    const auto* style=p.SelectedFidelity();
    Require(style && style->scene_shadows && !style->scene_shadows->actor_cast && style->IndependentActorKeyLight() && p.character,
            "signed scene shadow style and independent actor role required");
    const auto path=std::filesystem::path(folder);
    std::filesystem::create_directories(path);
    auto dump=[&](const Image& pixels,const char* stem)
    {
        std::ofstream file(path/(std::string(stem)+".rgba"),std::ios::binary);
        file.write(reinterpret_cast<const char*>(pixels.data()),std::streamsize(pixels.size()*sizeof(Pixel)));
        Require(bool(file),"capture write failed");
    };
    for (const auto origin : {std::array<float,3>{0.F,-.15F,0.F},
        std::array<float,3>{-15.3F,-.15F,3.48F}})
    {
        const std::string loc=origin[0]<-10.F ? "crossing" : "center";
        const CameraPlacement camera{{origin[0]+2.3F,origin[1]+1.92F,origin[2]+3.1F},
             {origin[0],origin[1]+.82F,origin[2]},true};
        auto pair=[&](bool actor)
        {
            SceneViewportTarget target;
            SceneRenderer renderer;
            Require(renderer.Initialize(p.geometry,false),"authored project renderer");
            if (actor) Require(renderer.SetCharacter(*p.character,origin),"signed actor");
            renderer.ApplyFidelity(*style);
            renderer.SetCamera(camera);
            Require(renderer.SetSceneShadowStyle(std::nullopt),"plain scene");
            auto a=Capture(renderer,target);
            Require(renderer.SetSceneShadowStyle(style->scene_shadows),"enable authored scene shadow style");
            auto b=Capture(renderer,target);
            Require(renderer.SceneShadowsActive(),"real scene map submitted");
            Require(Capture(renderer,target)==b,"real scene cached repeat must be exact");
            Require(renderer.SetSceneShadowStyle(std::nullopt) && Capture(renderer,target)==a,"real scene A/B/A restoration");
            bgfx::resetView(SceneRenderer::viewport_view);
            return std::array<Image,2>{std::move(a),std::move(b)};
        };
        const auto world=pair(false);
        const auto role=pair(true);
        std::size_t shadow=0,actor=0,outside=0,actor_preserved=0;
        for (std::size_t i=0;i<world[0].size();++i)
        {
            const auto changed=world[0][i]!=world[1][i];
            const auto is_role=world[0][i]!=role[0][i];
            shadow+=changed; actor+=is_role;
            outside+=!changed && role[0][i]!=role[1][i];
            actor_preserved+=is_role && role[0][i]==role[1][i];
        }
        std::cout << "authored " << loc << ": shadow " << shadow << ", actor " << actor
            << ", role pixels preserved " << actor_preserved << ", changed outside static mask " << outside << '\n';
        Require(shadow>100 && actor>100 && actor_preserved>actor/2 && outside==0,
            "shadow was absent, or independent character rendering changed outside the static mask");
        dump(role[0],(loc+"-off").c_str());dump(role[1],(loc+"-on").c_str());
    }
}
void VerifyActorProject(const char* descriptor,const char* folder)
{
    std::string error;
    const auto loaded=LoadNativeProject(descriptor,error);
    Require(loaded.has_value(),error.c_str());
    const auto& p=*loaded;
    const auto* style=p.SelectedFidelity();
    Require(style && style->EffectiveSceneShadows() && style->EffectiveSceneShadows()->actor_cast &&
        style->IndependentActorKeyLight() && p.character && p.character_locomotion,
        "authored actor cast profile and real walk clip required");
    NativeCharacterMotion motion;
    Require(motion.Initialize(*p.character,p.character_locomotion->clips[1]),"load real walk motion");
    const auto path=std::filesystem::path(folder);
    std::filesystem::create_directories(path);
    auto dump=[&](const Image& pixels,const std::string& stem)
    {
        std::ofstream file(path/(stem+".rgba"),std::ios::binary);
        file.write(reinterpret_cast<const char*>(pixels.data()),std::streamsize(pixels.size()*sizeof(Pixel)));
        Require(bool(file),"write actor capture");
    };
    auto off=*style->EffectiveSceneShadows();off.actor_cast=false;
    auto on=*style->EffectiveSceneShadows();
    const CameraPlacement camera{{1.9F,2.55F,3.25F},{0.F,.36F,0.F},true};
    SceneViewportTarget target;
    SceneRenderer static_only;
    Require(static_only.Initialize(p.geometry,false),"street static renderer");
    static_only.ApplyFidelity(*style);
    static_only.SetCamera(camera);
    const auto world=Capture(static_only,target);
    bgfx::resetView(SceneRenderer::viewport_view);
    // Renderer owns immutable static geometry. One output is captured at a
    // time so the shared reserved map views are never attached twice.
    SceneRenderer r;
    Require(r.Initialize(p.geometry,false) && r.SetCharacter(*p.character,{0,-.15F,0}),"real posed actor renderer");
    r.ApplyFidelity(*style);r.SetCamera(camera);
    std::vector<std::size_t> prior_mask;
    for (int k=0;k<2;++k)
    {
        const auto seconds=motion.WorldPose().empty()?0.F:p.character_locomotion->clips[1].duration_seconds*(k?.59F:.16F);
        Require(motion.SampleLoop(seconds) && r.SetCharacterPose(motion.WorldPose()),"publish real Ozz walk pose");
        r.PlaceCharacter({k?.45F:0.F,-.15F,0.F},0);
        Require(r.SetSceneShadowStyle(off),"static shadow with posed role");
        const auto baseline=Capture(r,target);
        Require(r.SetSceneShadowStyle(on),"actor cast on real street");
        const auto sample=Capture(r,target);
        Require(r.ActorShadowActive() && r.ActorShadowBuildCount()==std::uint64_t(k+1) &&
                r.StaticShadowBuildCount()==1,"real separate dynamic cache");
        std::size_t actor=0,preserved=0,receiver=0,brighter=0;
        std::vector<std::size_t> mask;
        for (std::size_t i=0;i<world.size();++i)
        {
            const bool role=world[i]!=baseline[i];
            actor+=role;preserved+=role && baseline[i]==sample[i];
            if (!role && baseline[i]!=sample[i]) {++receiver;mask.push_back(i);}
            for (int c=0;c<3;++c) brighter+=int(sample[i][c])>int(baseline[i][c])+2;
        }
        std::cout << "real Ozz pose " << k << ": actor " << actor << ", unchanged " << preserved
            << ", scene receiver changed " << receiver << ", brighter channels " << brighter << '\n';
        Require(actor>100 && preserved>=actor*98/100 && receiver>20 && brighter==0,
                "actor cast missing or role shading changed");
        if (k) Require(mask!=prior_mask,"different pose and root must change cast shape/position");
        prior_mask=std::move(mask);
        Require(Capture(r,target)==sample && r.ActorShadowBuildCount()==std::uint64_t(k+1),
                "real held frame and map cache must be exact");
        Require(r.SetSceneShadowStyle(off) && Capture(r,target)==baseline,"real pose A/B/A");
        dump(baseline,"walk"+std::to_string(k)+"-off");
        dump(sample,"walk"+std::to_string(k)+"-on");
        if (style->scene_shadow_override)
        {
            r.ApplyFidelity(*style);
            Require(Capture(r,target)==sample,"saved Recipe shadow does not match explicit renderer style");
            auto signed_profile=*style;
            signed_profile.scene_shadow_override.reset();
            r.ApplyFidelity(signed_profile);
            const auto inherited=Capture(r,target);
            Require(inherited!=sample,"custom Recipe style indistinguishable from signed preset");
            std::size_t preserved_role=0;
            for (std::size_t i=0;i<world.size();++i)
                preserved_role+=world[i]!=baseline[i] && inherited[i]==sample[i];
            Require(preserved_role>=actor*98/100,"override changed role shading");
            r.ApplyFidelity(*style);
            Require(Capture(r,target)==sample,"restoring Recipe override was not pixel exact");
            dump(inherited,"walk"+std::to_string(k)+"-signed");
        }
    }
    bgfx::resetView(SceneRenderer::viewport_view);
}

void VerifySceneMoods(const char* descriptor,const char* folder)
{
    std::string error;
    const auto loaded=LoadNativeProject(descriptor,error);
    Require(loaded.has_value(),error.c_str());
    const auto& p=*loaded;
    Require(p.character && p.character_locomotion && p.fidelity_profiles.size()==3,"real three-style street");
    NativeCharacterMotion motion;
    Require(motion.Initialize(*p.character,p.character_locomotion->clips[1]) &&
        motion.SampleLoop(p.character_locomotion->clips[1].duration_seconds*.16F),"real street walk pose");
    const auto path=std::filesystem::path(folder);
    std::filesystem::create_directories(path);
    auto dump=[&](const Image& pixels,const std::string& stem) {
        std::ofstream file(path/(stem+".rgba"),std::ios::binary);
        file.write(reinterpret_cast<const char*>(pixels.data()),std::streamsize(pixels.size()*sizeof(Pixel)));
        Require(bool(file),"write mood pixels");
    };
    const CameraPlacement camera{{1.9F,2.0F,3.25F},{0.F,1.0F,0.F},true};
    SceneViewportTarget target;
    SceneRenderer world,r;
    Require(world.Initialize(p.geometry,false) && r.Initialize(p.geometry,false) &&
        r.SetCharacter(*p.character,{0,-.15F,0}) && r.SetCharacterPose(motion.WorldPose()),"native street role");
    world.SetCamera(camera);r.SetCamera(camera);
    for (const auto& profile:p.fidelity_profiles)
    {
        Require(profile.actor_moods.size()==4 && profile.scene_moods.size()==4 && profile.IndependentActorKeyLight(),
                "four independently paired scene and actor moods per style");
        world.ApplyFidelity(profile);r.ApplyFidelity(profile);
        const auto base_world=Capture(world,target);
        auto static_shadow=profile.EffectiveSceneShadows();
        Require(static_shadow.has_value(),"street shadow style");
        static_shadow->actor_cast=false;
        Require(r.SetSceneShadowStyle(static_shadow),"role mask without cast");
        const auto role_no_cast=Capture(r,target);
        std::vector<bool> mask(base_world.size());
        for (unsigned y=1;y<height-1;++y)
        for (unsigned x=1;x<width-1;++x)
        {
            bool all=true;
            for (int dy=-1;dy<=1;++dy)
            for (int dx=-1;dx<=1;++dx)
                all &= base_world[(y+dy)*width+x+dx]!=role_no_cast[(y+dy)*width+x+dx];
            mask[y*width+x]=all;
        }
        const auto actor_pixels=std::count(mask.begin(),mask.end(),true);
        Require(actor_pixels>100,"nonempty opaque core role mask");
        r.ApplyFidelity(profile);
        const auto base=Capture(r,target);
        dump(base,profile.id+"-base");
        std::vector<Image> pairs;
        for (const auto& mood:profile.actor_moods)
        {
            world.ApplyFidelity(profile);
            Require(world.ApplyActorMood(profile,mood.id) && Capture(world,target)==base_world,
                "actor-only mood must never change the world");
            Require(world.ApplySceneMood(profile,mood.id),"scene-only world");
            const auto world_mood=Capture(world,target);
            // A character-focused view can have the sky completely hidden by
            // the rooftops. Verify sky independently at a fixed upward gaze.
            world.SetCamera({{0.F,1.6F,0.F},{0.F,7.0F,10.F},true});
            const auto world_sky=Capture(world,target);
            dump(world_sky,profile.id+"-"+mood.id+"-sky");
            auto sky_neutral=profile;
            auto authored=std::ranges::find(sky_neutral.scene_moods,mood.id,&NativeSceneMood::id);
            Require(authored!=sky_neutral.scene_moods.end(),"paired sky mood declared");
            authored->sky_tint_linear={1.F,1.F,1.F};
            Require(world.ApplySceneMood(sky_neutral,mood.id),"isolated neutral sky control");
            const auto world_neutral_sky=Capture(world,target);
            std::size_t sky_pixels=0;
            for (std::size_t i=0;i<world_mood.size();++i) sky_pixels+=world_sky[i]!=world_neutral_sky[i];
            Require(sky_pixels>100,"authored unlit sky not affected");
            Require(world.ApplySceneMood(profile,mood.id) && Capture(world,target)==world_sky,
                "sky-only A/B/A not exact");
            world.SetCamera(camera);
            r.ApplyFidelity(profile);
            Require(r.ApplyActorMood(profile,mood.id),"actor-only role");
            const auto actor_only=Capture(r,target);
            r.ApplyFidelity(profile);
            Require(r.ApplySceneMood(profile,mood.id),"environment-only role");
            const auto scene_only=Capture(r,target);
            Require(r.ApplyPresentationMood(profile,mood.id),"paired mood");
            const auto paired=Capture(r,target);
            std::size_t world_changed=0,sky_and_upper=0,actor_preserved=0,paired_preserved=0;
            for (std::size_t i=0;i<mask.size();++i)
            {
                world_changed+=world_mood[i]!=base_world[i];
                sky_and_upper+=i<width*32 && world_mood[i]!=base_world[i];
                actor_preserved+=mask[i] && scene_only[i]==base[i];
                paired_preserved+=mask[i] && paired[i]==actor_only[i];
            }
            std::cout<<profile.id<<' '<<mood.id<<": world "<<world_changed<<", upper "<<sky_and_upper
                <<", isolated sky "<<sky_pixels<<", core actor "<<actor_pixels<<", scene-only preserves "<<actor_preserved
                <<", paired preserves actor-only "<<paired_preserved<<'\n';
            Require(world_changed>1000 && sky_and_upper>100 &&
                actor_preserved>=actor_pixels*99/100 && paired_preserved>=actor_pixels*99/100,
                "mood did not change whole scene or leaked into independent role");
            Require(std::ranges::none_of(pairs,[&](const auto& img){return img==paired;}),"distinct paired moods");
            pairs.push_back(paired);
            Require(!r.ApplyPresentationMood(profile,"unknown-mood") && Capture(r,target)==paired,
                "unknown mood changed render state");
            r.SetPlainCharacterPresentation(true);
            const auto plain=Capture(r,target);
            Require(plain!=paired,"plain comparison must change character");
            r.SetPlainCharacterPresentation(false);
            Require(Capture(r,target)==paired,"F10-style plain comparison restore exact");
            r.SetCamera({{-1.5F,1.7F,-3.25F},{0.F,1.05F,0.F},true});
            const auto front=Capture(r,target);
            dump(front,profile.id+"-"+mood.id+"-front");
            Require(r.SetSceneShadowStyle(std::nullopt),"isolated no-shadow attribution control");
            dump(Capture(r,target),profile.id+"-"+mood.id+"-front-no-shadow");
            Require(r.ApplyPresentationMood(profile,mood.id) && Capture(r,target)==front,"front shadow restore exact");
            r.SetCamera(camera);
            Require(Capture(r,target)==paired,"front review must not change held mood or pose");
            Require(r.ApplyPresentationMood(profile,{}) && Capture(r,target)==base,"base reset exact");
            dump(paired,profile.id+"-"+mood.id);
            Require(r.ApplyPresentationMood(profile,mood.id) && r.SetSceneShadowStyle(std::nullopt),"paired no-shadow attribution control");
            dump(Capture(r,target),profile.id+"-"+mood.id+"-no-shadow");
            Require(r.ApplyPresentationMood(profile,mood.id) && Capture(r,target)==paired,"paired shadow restore exact");
            Require(r.ApplyPresentationMood(profile,{}),"restore base before next mood");
        }
        world.ApplyFidelity(profile);
        Require(world.ApplySceneMood(profile,profile.actor_moods.back().id),"prepare style switch");
        world.ApplyFidelity(profile);
        Require(Capture(world,target)==base_world,"style selection must clear stale scene mood");
    }
    bgfx::resetView(SceneRenderer::viewport_view);
}

}

int main(int argc,char** argv)
{
    bgfx::Init init;
    init.type=bgfx::RendererType::Vulkan;
    init.swapChain.width=0;
    init.swapChain.height=0;
    if (!bgfx::init(init)) return 1;
    bool ok=false;
    try
    {
        if (argc==2 && std::string_view(argv[1])=="--actor-fixture") {VerifyActor();VerifyExpressionSkin();}
        else if (argc==2 && std::string_view(argv[1])=="--far-actor-fixture"){VerifyFarActors(false);VerifyFarActors(true);}
        else if (argc==4 && std::string_view(argv[1])=="--scene-moods") VerifySceneMoods(argv[2],argv[3]);
        else if (argc==4 && std::string_view(argv[1])=="--actor-project") VerifyActorProject(argv[2],argv[3]);
        else if (argc==4 && std::string_view(argv[1])=="--project") {Verify(false);Verify(true);VerifyProject(argv[2],argv[3]);}
        else if (argc==2 && std::string_view(argv[1])=="--receiver-plane") {VerifyReceiverPlane(false);VerifyReceiverPlane(true);}
        else if (argc==1) {Verify(false);Verify(true);VerifyInstanceNonCaster(false);VerifyInstanceNonCaster(true);}
        else throw std::runtime_error("expected --project descriptor evidence");
        ok=true;
    }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; }
    bgfx::shutdown();
    return ok ? 0 : 1;
}
