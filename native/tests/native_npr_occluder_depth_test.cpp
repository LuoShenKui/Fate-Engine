#include "scene_viewport_target.h"
#include "scene_geometry.h"
#include "scene_renderer.h"
#include "native_project.h"
#include "stereo_inspection_camera.h"
#include "fs_geometry.h"
#include "fs_npr_depth_probe.h"
#include "vs_geometry.h"

#include <algorithm>
#include <array>
#include <bx/math.h>
#include <cmath>
#include <numbers>
#include <iostream>
#include <fstream>
#include <cstdlib>
#include <string_view>
#include <vector>

namespace
{
constexpr std::uint16_t dimension=32;
using Pixel=std::array<std::uint8_t,4>;

bool Verify()
{
    constexpr bgfx::ViewId hard_view=0,sample_view=1,copy_view=2;
    SceneViewportTarget hard,output,stencil,multisampled;
    if (!hard.Resize(dimension,dimension) || !output.Resize(dimension,dimension) ||
        !bgfx::isValid(hard.SampledDepth())) return false;
    if (stencil.Resize(dimension,dimension,true) && stencil.HasStencil() &&
        bgfx::isValid(stencil.SampledDepth())) return false;
    if (multisampled.Resize(dimension,dimension,false,4) &&
        bgfx::isValid(multisampled.SampledDepth())) return false;
    const auto make_program=[](const auto& fs) {
        return bgfx::createProgram(bgfx::createShader(bgfx::copy(vs_geometry,sizeof(vs_geometry))),
            bgfx::createShader(bgfx::copy(fs,sizeof(fs))),true);
    };
    const auto depth_writer=make_program(fs_geometry), sampler=make_program(fs_npr_depth_probe);
    const auto geometry=bgfx::createUniform("u_geometryColor",bgfx::UniformType::Vec4);
    const auto ramp=bgfx::createUniform("u_rampOptions",bgfx::UniformType::Vec4);
    const auto light=bgfx::createUniform("u_rampLight",bgfx::UniformType::Vec4);
    const auto input=bgfx::createUniform("s_occluderDepth",bgfx::UniformType::Sampler);
    const auto probe=bgfx::createUniform("u_occluderProbe",bgfx::UniformType::Vec4);
    bgfx::VertexLayout layout;
    layout.begin().add(bgfx::Attrib::Position,3,bgfx::AttribType::Float)
        .add(bgfx::Attrib::Normal,3,bgfx::AttribType::Float).end();
    const auto upload=[&](float z) {
        const float v[]{-1,-1,z,0,0,1, 3,-1,z,0,0,1, -1,3,z,0,0,1};
        return bgfx::createVertexBuffer(bgfx::copy(v,sizeof(v)),layout);
    };
    const auto near=upload(0.25F),far=upload(0.75F);
    const auto read=bgfx::createTexture2D(dimension,dimension,false,1,bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
    bool ok=bgfx::isValid(depth_writer) && bgfx::isValid(sampler) && bgfx::isValid(input) &&
        bgfx::isValid(probe) && bgfx::isValid(geometry) && bgfx::isValid(ramp) &&
        bgfx::isValid(light) && bgfx::isValid(near) && bgfx::isValid(far) && bgfx::isValid(read);
    if (ok)
    {
        bgfx::setViewFrameBuffer(hard_view,hard.Framebuffer());
        bgfx::setViewFrameBuffer(sample_view,output.Framebuffer());
        for (const auto view : {hard_view,sample_view})
        {
            bgfx::setViewRect(view,0,0,dimension,dimension);
            bgfx::setViewClear(view,BGFX_CLEAR_COLOR|BGFX_CLEAR_DEPTH,0x000000ff,1.F,0);
            bgfx::setViewMode(view,bgfx::ViewMode::Sequential);
        }
        constexpr float color[]{0,0,0,1}, options[]{0,0,0,0}, key[]{0,0,1,0};
        const auto add_depth=[&](bgfx::VertexBufferHandle mesh,std::uint16_t x,std::uint16_t y,
                                 std::uint16_t w,std::uint16_t h) {
            bgfx::setVertexBuffer(0,mesh);
            bgfx::setScissor(x,y,w,h);
            bgfx::setUniform(geometry,color);
            bgfx::setUniform(ramp,options);
            bgfx::setUniform(light,key);
            bgfx::setState(BGFX_STATE_WRITE_Z|BGFX_STATE_DEPTH_TEST_LESS);
            bgfx::submit(hard_view,depth_writer);
        };
        for (unsigned frame=0;frame<3 && ok;++frame)
        {
            bgfx::touch(hard_view);
            if (frame==0) {add_depth(far,0,0,16,24);add_depth(near,8,0,16,16);}
            if (frame==1) {add_depth(near,8,0,16,16);add_depth(far,0,0,16,24);}
            const float uniforms[]{1.F/dimension,1.F/dimension,bgfx::getCaps()->originBottomLeft ? 1.F : 0.F,0.F};
            bgfx::setTexture(0,input,hard.SampledDepth(),BGFX_SAMPLER_POINT|BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP);
            bgfx::setUniform(probe,uniforms);
            bgfx::setVertexBuffer(0,near);
            bgfx::setState(BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A);
            bgfx::submit(sample_view,sampler);
            bgfx::blit(copy_view,{.handle=read},{.handle=output.Color()});
            bgfx::frame();
            std::array<Pixel,dimension*dimension> pixels{};
            const auto ready=bgfx::read({.handle=read},pixels.data());
            if (ready==UINT32_MAX) {ok=false;break;}
            while (bgfx::frame()<ready) {}
            unsigned nearest=0,behind=0,clear=0,invalid=0;
            for (unsigned y=0;y<dimension;++y)
            {
                for (unsigned x=0;x<dimension;++x)
                {
                    const auto& p=pixels[y*dimension+x];
                    const auto value=frame==2 ? 255 : (x>=8 && x<24 && y<16) ? 64 :
                        (x<16 && y<24) ? 191 : 255;
                    if (p!=Pixel{static_cast<std::uint8_t>(value),static_cast<std::uint8_t>(value),
                                 static_cast<std::uint8_t>(value),255}) ++invalid;
                    nearest+=p[0]==64;behind+=p[0]==191;clear+=p[0]==255;
                }
            }
            std::cout << "Hard depth frame=" << frame << " nearest=" << nearest << ", behind=" << behind
                      << ", clear=" << clear << ", invalid=" << invalid << '\n';
            ok=invalid==0;
        }
        bgfx::resetView(hard_view);
        bgfx::resetView(sample_view);
    }
    if (bgfx::isValid(read)) bgfx::destroy(read);
    for (const auto mesh : {near,far}) if (bgfx::isValid(mesh)) bgfx::destroy(mesh);
    for (const auto u : {geometry,ramp,light,input,probe}) if (bgfx::isValid(u)) bgfx::destroy(u);
    for (const auto shader : {depth_writer,sampler}) if (bgfx::isValid(shader)) bgfx::destroy(shader);
    return ok;
}

bool VerifyScene(const NativeProject& legacy,const NativeProject& marked,std::uint16_t size,bool compose)
{
    if (!legacy.character || !marked.character) return false;
    std::cout << "Character occluder raster " << size << "x" << size << '\n';
    constexpr bgfx::ViewId hard_view=0,sample_view=1,copy_view=2;
    using Image=std::vector<Pixel>;
    const auto program=bgfx::createProgram(bgfx::createShader(bgfx::copy(vs_geometry,sizeof(vs_geometry))),
        bgfx::createShader(bgfx::copy(fs_npr_depth_probe,sizeof(fs_npr_depth_probe))),true);
    const auto input=bgfx::createUniform("s_occluderDepth",bgfx::UniformType::Sampler);
    const auto probe=bgfx::createUniform("u_occluderProbe",bgfx::UniformType::Vec4);
    const auto read=bgfx::createTexture2D(size,size,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
    bgfx::VertexLayout layout;
    layout.begin().add(bgfx::Attrib::Position,3,bgfx::AttribType::Float).add(bgfx::Attrib::Normal,3,bgfx::AttribType::Float).end();
    const float v[]{-1,-1,0.5F,0,0,1, 3,-1,0.5F,0,0,1, -1,3,0.5F,0,0,1};
    const auto quad=bgfx::createVertexBuffer(bgfx::copy(v,sizeof(v)),layout);
    SceneViewportTarget out;
    const bool valid=bgfx::isValid(program) && bgfx::isValid(input) && bgfx::isValid(probe) &&
        bgfx::isValid(read) && bgfx::isValid(quad) && out.Resize(size,size);
    if (valid)
    {
        bgfx::setViewFrameBuffer(sample_view,out.Framebuffer());
        bgfx::setViewRect(sample_view,0,0,size,size);
        bgfx::setViewClear(sample_view,BGFX_CLEAR_COLOR,0x000000ff);
    }
    const auto p=legacy.character_position;
    const float front=legacy.character->faces_negative_z ? -1.F : 1.F;
    const auto setup_geometry=[&](SceneGeometry& geometry,float x,bool wall,float split_depth) {
        if (split_depth>0.F)
        {
            // Plane perpendicular to the actual camera, placed at a known
            // depth between a retained front bang and the opaque face below.
            constexpr float znear=.05F,zfar=120.F;
            const auto metre=znear*zfar/(zfar-split_depth*(zfar-znear));
            const bx::Vec3 eye{p[0]+x,p[1]+1.48F,p[2]+front*.72F};
            const auto f=bx::normalize(bx::sub(bx::Vec3{p[0],p[1]+1.39F,p[2]},eye));
            const auto u=bx::normalize(bx::cross(f,bx::Vec3{0,1,0}));
            const auto v=bx::cross(u,f);
            const auto center=bx::add(eye,bx::mul(f,metre));
            const auto corner=[&](float a,float b){return bx::add(center,bx::add(bx::mul(u,a),bx::mul(v,b)));};
            SceneGeometry occluder;
            for (const auto point : {corner(-1,-1),corner(1,-1),corner(1,1),corner(-1,1)})
                occluder.positions.insert(occluder.positions.end(),{point.x,point.y,point.z});
            occluder.triangles={0,1,2,0,2,3};
            return AppendTranslatedStaticGeometry(geometry,occluder,{0,0,0});
        }
        if (!wall) return true;
        const float z=p[2]+front*.34F;
        const SceneGeometry occluder{{p[0]-1.F,p[1],z,p[0]+1.F,p[1],z,
            p[0]+1.F,p[1]+2.6F,z,p[0]-1.F,p[1]+2.6F,z},{0,1,2,0,2,3}};
        return AppendTranslatedStaticGeometry(geometry,occluder,{0,0,0});
    };
    const auto depth_image=[&](SceneRenderer& renderer,SceneViewportTarget& hard,bool include_actor_bangs=false) -> Image {
        const auto depth=renderer.SubmitCharacterOccluderDepth(hard_view,hard,size,size,nullptr,include_actor_bangs);
        if (!bgfx::isValid(depth)) return {};
        const float settings[]{1.F/size,1.F/size,bgfx::getCaps()->originBottomLeft ? 1.F : 0.F,1.F};
        bgfx::setTexture(0,input,depth,BGFX_SAMPLER_POINT|BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP);
        bgfx::setUniform(probe,settings);
        bgfx::setVertexBuffer(0,quad);
        bgfx::setState(BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A);
        bgfx::submit(sample_view,program);
        bgfx::blit(copy_view,{.handle=read},{.handle=out.Color()});
        bgfx::frame();
        Image pixels(size*size);
        const auto ready=bgfx::read({.handle=read},pixels.data());
        if (ready==UINT32_MAX) return {};
        while (bgfx::frame()<ready) {}
        bgfx::resetView(hard_view);
        return pixels;
    };
    const auto capture=[&](const NativeProject& project,float x,bool wall,float split_depth=0.F,bool include_actor_bangs=false) -> Image {
        SceneGeometry geometry=project.geometry;
        if (!setup_geometry(geometry,x,wall,split_depth)) return {};
        SceneRenderer renderer;
        SceneViewportTarget hard;
        if (!renderer.Initialize(geometry,false) || !renderer.SetCharacter(*project.character,p)) return {};
        renderer.SetCamera({{p[0]+x,p[1]+1.48F,p[2]+front*.72F},{p[0],p[1]+1.39F,p[2]},true});
        return depth_image(renderer,hard,include_actor_bangs);
    };
    const auto color_image=[&](SceneRenderer& renderer,SceneViewportTarget& target,bool reveal) -> Image {
        renderer.SetCharacterFaceLayersEnabled(reveal);
        const bool doubled=size==320;
        if (doubled) renderer.SetOutlineEnabled(true);
        const auto logical=doubled ? size/2 : size;
        const auto color=renderer.SubmitViewport(target,logical,logical,doubled);
        if (!bgfx::isValid(color) || !target.HasStencil() || target.Width()!=size || target.Height()!=size)
            return {};
        bgfx::blit(SceneRenderer::viewport_view+1,{.handle=read},{.handle=color});
        bgfx::frame();
        Image pixels(size*size);
        const auto ready=bgfx::read({.handle=read},pixels.data());
        if (ready==UINT32_MAX) return {};
        while (bgfx::frame()<ready) {}
        bgfx::resetView(SceneRenderer::viewport_view+1);
        bgfx::resetView(SceneRenderer::viewport_view);
        return pixels;
    };
    bool ok=valid;
    for (float x : {-0.12F,0.12F})
    {
        if (!ok) break;
        const auto old=capture(legacy,x,false), newer=capture(marked,x,false);
        const auto closed=capture(legacy,x,true), closed_tagged=capture(marked,x,true);
        const auto full=capture(marked,x,false,0.F,true), full_closed=capture(marked,x,true,0.F,true);
        if (full.empty() || full!=old || full_closed!=closed)
        {
            std::cerr << "Foreign complete hard-depth differs from untagged control at x=" << x << '\n';
            return false;
        }
        std::cout << "Foreign tagged bangs full hard depth equals original, including wall, x=" << x << '\n';
        if (old.empty() || newer.size()!=old.size() || closed.size()!=old.size() || closed_tagged.size()!=old.size()) {ok=false;break;}
        unsigned removed_hair=0,closer_leak=0,wall_coverage=0;
        for (std::size_t i=0;i<old.size();++i)
        {
            const auto code=[](const Pixel& value){return unsigned(value[0])*256+unsigned(value[1]);};
            removed_hair+=code(old[i])<code(newer[i]);
            closer_leak+=code(old[i])>code(newer[i]);
            wall_coverage+=code(closed[i])<code(old[i]);
        }
        std::cout << "Actual character at x=" << x << ": tagged bangs removed at " << removed_hair
                  << ", unexpectedly nearer=" << closer_leak << ", wall depth winners=" << wall_coverage
                  << ", wall isolates output=" << (closed==closed_tagged) << '\n';
        ok=removed_hair>30 && closer_leak==0 && wall_coverage>4000 && closed==closed_tagged;
    }
    const auto render=[&](const NativeProject& project,float x,bool wall,bool reveal,float split_depth=0.F) -> Image {
        SceneGeometry geometry=project.geometry;
        if (!setup_geometry(geometry,x,wall,split_depth)) return {};
        SceneRenderer renderer;
        SceneViewportTarget target;
        if (!renderer.Initialize(geometry,false) || !renderer.SetCharacter(*project.character,p)) return {};
        renderer.SetCamera({{p[0]+x,p[1]+1.48F,p[2]+front*.72F},{p[0],p[1]+1.39F,p[2]},true});
        if (!project.anime_ramp) return {};
        renderer.SetAnimeProfile(&*project.anime_ramp);
        renderer.SetAnimeEnabled(true);
        return color_image(renderer,target,reveal);
    };
    unsigned total_revealed=0,total_interposed=0,total_interposed_leaks=0;
    const auto code=[](const Pixel& value){return unsigned(value[0])*256+unsigned(value[1]);};
    for (float x : {-0.12F,0.12F})
    {
        if (!ok) break;
        const auto no_roles=render(legacy,x,false,true), off=render(marked,x,false,false),
            on=render(marked,x,false,true), wall_off=render(marked,x,true,false),
            wall_on=render(marked,x,true,true);
        const auto solid_depth=capture(legacy,x,false), tagged_depth=capture(marked,x,false);
        if (off.empty() || off!=no_roles || on.size()!=off.size() || wall_off.empty() ||
            solid_depth.size()!=off.size() || tagged_depth.size()!=off.size()) {ok=false;break;}
        unsigned changed=0,leaked=0;
        for (std::size_t i=0;i<off.size();++i)
        {
            if (off[i]==on[i]) continue;
            ++changed;
            leaked+=solid_depth[i]==tagged_depth[i];
        }
        std::cout << "Revealed lines at x=" << x << ": changed " << changed
                  << ", outside visible tagged bangs=" << leaked << ", foreground kept="
                  << (wall_off==wall_on) << '\n';
        total_revealed+=changed;
        ok=leaked==0 && wall_off==wall_on;
        if (!ok) break;
        std::vector<unsigned> levels;
        for (std::size_t i=0;i<on.size();++i)
        {
            if (off[i]==on[i] || code(tagged_depth[i])<code(solid_depth[i])+4) continue;
            const auto level=code(solid_depth[i])+1;
            if (std::ranges::find(levels,level)==levels.end()) levels.push_back(level);
            if (levels.size()==3) break;
        }
        // In the winning region, the hard wall replaces face depth but the
        // main depth is unchanged, so hair still wins the nearest-depth test.
        // In a region behind the bangs there is no stencil-based way to know
        // the wall is present: this isolates the second, sampled-depth test.
        for (unsigned level : levels)
        {
            const float distance=float(level)/65535.F;
            const auto main_with_wall=capture(legacy,x,false,distance);
            const auto hard_with_wall=capture(marked,x,false,distance);
            const auto split_off=render(marked,x,false,false,distance),split_on=render(marked,x,false,true,distance);
            if (main_with_wall.size()!=on.size() || hard_with_wall.size()!=on.size() ||
                split_off.size()!=on.size() || split_on.size()!=on.size()) {ok=false;break;}
            unsigned blocked=0,unexpected=0;
            for (std::size_t i=0;i<on.size();++i)
            {
                if (off[i]==on[i] || code(solid_depth[i])+1!=level || main_with_wall[i]!=solid_depth[i] ||
                    code(hard_with_wall[i])!=level || code(tagged_depth[i])<level+3) continue;
                // Exact wall/hair/main depth separation was checked above.
                if (split_on[i]==split_off[i]) ++blocked;
                else ++unexpected;
            }
            std::cout << "Interposed wall at x=" << x << ", z16=" << level << ": blocked="
                      << blocked << ", leak=" << unexpected << '\n';
            total_interposed+=blocked;
            total_interposed_leaks+=unexpected;
        }
    }
    ok=ok && total_revealed>10 && total_interposed>0 && total_interposed_leaks==0;
    // Keep both sides of the independent depth probe geometrically identical.
    // Only the second actor is allowed to omit its tagged bangs from hard depth.
    auto original_actor=*legacy.character, layered_actor=*marked.character;
    if (compose)
    {
        const auto add_bangs_morph=[](SkinnedCharacter& actor) {
            const auto head=std::ranges::find(actor.node_names,std::string_view("J_Bip_C_Head"));
            if (head==actor.node_names.end()) return false;
            unsigned count=0;
            std::vector<std::optional<std::uint32_t>> shared(actor.vertex_streams.size());
            for (auto& primitive : actor.primitives)
            {
                if (!primitive.material) continue;
                const auto& name=actor.materials[*primitive.material].name;
                if (name!="F00_000_Hair_00_HAIR_01" && name!="F00_000_Hair_00_HAIR_02") continue;
                auto& stream=shared[primitive.vertex_stream];
                if (!stream)
                {
                    stream=static_cast<std::uint32_t>(actor.morph_delta_streams.size());
                    actor.morph_delta_streams.emplace_back(actor.vertex_streams[primitive.vertex_stream].size(),
                        std::array<float,3>{0.010F,0.004F,0.F});
                }
                const auto index=static_cast<std::uint32_t>(primitive.morph_targets.size());
                primitive.morph_targets.push_back({"Bangs coverage diagnostic",0.F,stream,{},{}});
                primitive.camera_morphs={{static_cast<std::uint32_t>(head-actor.node_names.begin()),
                    index,0.F,5.F,75.F,65.F,1.F}};
                ++count;
            }
            unsigned vertices=0;
            for (const auto& prim:actor.primitives)
                if (!prim.camera_morphs.empty()) vertices+=actor.vertex_streams[prim.vertex_stream].size();
            std::cout << "Composition fixture: bound primitives=" << count << ", submitted vertices="
                      << vertices << ", negative front=" << actor.faces_negative_z << '\n';
            // This regression must actually exceed the old per-draw budget.
            return count>1 && vertices>65'536;
        };
        if (!add_bangs_morph(original_actor) || !add_bangs_morph(layered_actor)) ok=false;
    }
    Image static_start;
    for (const bool animated : {false,true})
    {
        if (!ok) break;
        // Reuse the same scene/viewport and hard depth attachments across a
        // full turn; recreating them per sample would hide frame-stale masks.
        SceneRenderer original_renderer,tagged_renderer,neutral_renderer;
        SceneViewportTarget original_depth,tagged_depth,shared_viewport,neutral_viewport;
        ok=marked.anime_ramp && original_renderer.Initialize(legacy.geometry,false) &&
            tagged_renderer.Initialize(marked.geometry,false) &&
            original_renderer.SetCharacter(original_actor,p) && tagged_renderer.SetCharacter(layered_actor,p);
        if (ok && compose)
            ok=neutral_renderer.Initialize(marked.geometry,false) && neutral_renderer.SetCharacter(*marked.character,p);
        if (ok)
        {
            tagged_renderer.SetAnimeProfile(&*marked.anime_ramp);
            tagged_renderer.SetAnimeEnabled(true);
            if (compose)
            {
                neutral_renderer.SetAnimeProfile(&*marked.anime_ramp);
                neutral_renderer.SetAnimeEnabled(true);
            }
        }
        NativeCharacterMotion motion;
        if (animated) ok=ok && marked.character_motion && !marked.character_motion_sha256.empty() &&
            motion.Initialize(*marked.character,*marked.character_motion);
        Image loop_first,loop_first_off;
        unsigned lit_views=0,off_difference=0,changed=0,leak=0,depth_inversion=0,animated_difference=0;
        unsigned composed_views=0, untouched_views=0, morphed_pixels=0;
        bool closure=false;
        for (unsigned i=0;i<=36 && ok;++i)
        {
            if (animated)
            {
                const auto t=(float(i%36)+9.F)/36.F * marked.character_motion->duration_seconds;
                if (!motion.SampleLoop(t) || !original_renderer.SetCharacterPose(motion.WorldPose()) ||
                    !tagged_renderer.SetCharacterPose(motion.WorldPose()) ||
                    (compose && !neutral_renderer.SetCharacterPose(motion.WorldPose()))) {ok=false;break;}
            }
            constexpr float radius=.73F;
            const auto angle=float(i%36)*std::numbers::pi_v<float>/18.F + .165F;
            const float sin_a=std::sin(angle),cos_a=std::cos(angle);
            const CameraPlacement orbit{{p[0]+radius*sin_a,p[1]+1.48F+.08F*sin_a,p[2]+radius*cos_a*front},
                {p[0],p[1]+1.39F,p[2]},true};
            original_renderer.SetCamera(orbit);
            tagged_renderer.SetCamera(orbit);
            const auto with_bangs=depth_image(original_renderer,original_depth);
            const auto without_bangs=depth_image(tagged_renderer,tagged_depth);
            const auto off=color_image(tagged_renderer,shared_viewport,false);
            const auto on=color_image(tagged_renderer,shared_viewport,true);
            const auto restored=color_image(tagged_renderer,shared_viewport,false);
            if (on.size()!=size*size || off.size()!=on.size() || restored.size()!=on.size() ||
                with_bangs.size()!=on.size() || without_bangs.size()!=on.size()) {ok=false;break;}
            unsigned view_changes=0;
            for (std::size_t k=0;k<on.size();++k)
            {
                off_difference+=off[k]!=restored[k];
                depth_inversion+=code(with_bangs[k])>code(without_bangs[k]);
                if (off[k]==on[k]) continue;
                ++view_changes;
                leak+=code(with_bangs[k])>=code(without_bangs[k]);
            }
            changed+=view_changes; lit_views+=view_changes>0;
            if (compose)
            {
                neutral_renderer.SetCamera(orbit);
                const auto neutral=color_image(neutral_renderer,neutral_viewport,true);
                if (neutral.size()!=on.size()) {ok=false;break;}
                unsigned difference=0;
                for (std::size_t k=0;k<on.size();++k) difference+=neutral[k]!=on[k];
                composed_views+=difference>10 && view_changes>0;
                untouched_views+=difference==0;
                morphed_pixels+=difference;
            }
            if (i==0)
            {
                loop_first=on;loop_first_off=off;
                if (!animated) static_start=off;
                if (animated)
                    for (std::size_t k=0;k<off.size();++k) animated_difference+=off[k]!=static_start[k];
            }
            if (i==36) closure=on==loop_first && off==loop_first_off;
        }
        std::cout << "Eye-line 360 orbit (animated=" << animated << "): lit views=" << lit_views
                  << ", changed=" << changed << ", outside shallower tagged bangs=" << leak
                  << ", depth inversions=" << depth_inversion << ", off restoration differences=" << off_difference
                  << ", motion differs from rest=" << animated_difference << ", closure=" << closure << '\n';
        if (compose)
        {
            std::cout << "Bangs BlendShape + eye-line stencil + outline: simultaneously active views="
                      << composed_views << ", neutral exact views=" << untouched_views
                      << ", total changes=" << morphed_pixels << '\n';
            ok=ok && composed_views>=2 && untouched_views>=10 && morphed_pixels>100;
        }
        ok=ok && lit_views>=2 && changed>10 && leak==0 && depth_inversion==0 && off_difference==0 && closure &&
            (!animated || animated_difference>100);
    }
    if (valid) bgfx::resetView(sample_view);
    if (bgfx::isValid(quad)) bgfx::destroy(quad);
    if (bgfx::isValid(read)) bgfx::destroy(read);
    for (const auto u : {input,probe}) if (bgfx::isValid(u)) bgfx::destroy(u);
    if (bgfx::isValid(program)) bgfx::destroy(program);
    return ok;
}


bool VerifyActorPair(const NativeProject& marked)
{
    if(!marked.character||!marked.anime_ramp)return false;
    constexpr std::uint16_t size=320;
    using Image=std::vector<Pixel>;
    SceneRenderer renderer;
    CharacterGpu second;
    SceneViewportTarget target;
    const auto p=marked.character_position;
    if(!renderer.Initialize(marked.geometry,false)||!renderer.SetCharacter(*marked.character,p)||
        !second.Initialize(*marked.character))return false;
    renderer.SetAnimeProfile(&*marked.anime_ramp);
    renderer.SetAnimeEnabled(true);
    renderer.SetOutlineEnabled(true);
    const float front=marked.character->faces_negative_z ? -1.F : 1.F;
    renderer.SetCamera({{p[0],p[1]+1.48F,p[2]+front*.72F},{p[0],p[1]+1.39F,p[2]},true});
    const auto read=bgfx::createTexture2D(size,size,false,1,bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
    if(!bgfx::isValid(read))return false;
    const auto capture=[&](bool first_in_front,bool enable_a,bool enable_b) -> Image {
        auto q=p;q[2]+=front*.20F;
        renderer.PlaceCharacter(first_in_front?q:p,0.F);
        const SceneRenderer::ActorPairSubmission other{&second,first_in_front?p:q,0.F,enable_b};
        auto color=renderer.SubmitActorPairViewport(target,size,size,other,enable_a);
        if(!bgfx::isValid(color))return {};
        bgfx::blit(SceneRenderer::actor_pair_scene_view+1,{.handle=read},{.handle=color});
        bgfx::frame();
        Image pixels(size*size);
        const auto ready=bgfx::read({.handle=read},pixels.data());
        if(ready==UINT32_MAX)return {};
        while(bgfx::frame()<ready){}
        bgfx::resetView(SceneRenderer::actor_pair_scene_view+1);
        return pixels;
    };
    auto count=[](const Image& a,const Image& b){
        if(a.empty()||a.size()!=b.size())return std::size_t(-1);
        std::size_t result=0;
        for(std::size_t i=0;i<a.size();++i)result+=a[i]!=b[i];
        return result;
    };
    bool ok=true;
    for(const bool first_in_front:{false,true})
    {
        const auto off=capture(first_in_front,false,false);
        const auto only_a=capture(first_in_front,true,false);
        const auto only_b=capture(first_in_front,false,true);
        const auto both=capture(first_in_front,true,true);
        const auto again=capture(first_in_front,false,false);
        const auto front_count=count(off,first_in_front?only_a:only_b);
        const auto back_count=count(off,first_in_front?only_b:only_a);
        const auto extra_count=count(first_in_front?only_a:only_b,both);
        const auto restore=count(off,again);
        std::cout<<"Pair first_in_front="<<first_in_front<<" front_reveal="<<front_count
            <<" back_reveal="<<back_count<<" cross_reveal="<<extra_count<<" restored="<<restore<<'\n';
        ok=ok&&front_count>10&&front_count<std::size_t(-1)&&back_count==0&&extra_count==0&&restore==0;
    }
    bgfx::destroy(read);
    return ok;
}


// Exercise the actual GPU owner API, not just the CPU key resolver.
bool RejectWrongPeer(SceneRenderer& renderer,const SkinnedCharacter& asset,
    std::span<const CharacterMatrix> unrelated_pose,std::array<float,3> position,float yaw)
{
    for(const auto id:std::array<std::string_view,3>{"","primary","wrong_actor"})
    {
        if(renderer.ActorRole(id)==NativeRenderActorSlots::Role::Peer||
            renderer.SetAdditionalActorPose(id,unrelated_pose)||
            renderer.SetAdditionalActorPoseExpression(id,unrelated_pose,{})||
            renderer.SetAdditionalActorGarmentSimulation(id,0,{})||
            renderer.PlaceAdditionalActor(id,{55.F,55.F,55.F},1.F)||
            renderer.SetAdditionalActorExposure(id,{0.F,0.F,0.F})||
            renderer.AdditionalActorGarmentContactResults(id))return false;
    }
    return renderer.ActorRole("paired_actor")==NativeRenderActorSlots::Role::Peer&&
        renderer.ActorRole("primary")==NativeRenderActorSlots::Role::Primary&&
        renderer.AdditionalActorGarmentContactResults("paired_actor")&&
        !renderer.SetAdditionalActor("another_peer",asset,position,yaw);
}

bool VerifyDistinctPair(const NativeProject& primary,const NativeProject& other,bool owned=false,bool resolved=false)
{
    const auto* ramp=primary.anime_ramp?&*primary.anime_ramp:
        (primary.SelectedFidelity()?&primary.SelectedFidelity()->ramp:nullptr);
    if(!primary.character||!other.character||!ramp||
        primary.character_runtime_sha256==other.character_runtime_sha256)
    {
        std::cerr<<"Distinct signed inputs: character "<<bool(primary.character)<<"/"<<bool(other.character)
            <<", ramp "<<bool(ramp)<<", equal asset digest "<<(primary.character_runtime_sha256==other.character_runtime_sha256)<<'\n';
        return false;
    }
    const auto* aclip=primary.character_locomotion?&primary.character_locomotion->clips[1]:primary.character_motion.get();
    const auto* bclip=other.character_locomotion?&other.character_locomotion->clips[1]:other.character_motion.get();
    if(!aclip||!bclip){std::cerr<<"Missing signed movement clip "<<bool(aclip)<<"/"<<bool(bclip)<<'\n';return false;}
    constexpr std::uint16_t width=960,height=540;
    using Image=std::vector<Pixel>;
    SceneRenderer renderer;
    CharacterGpu second;
    SceneViewportTarget target,raster;
    NativeCharacterMotion am,bm;
    const auto p=primary.character_position;
    auto ap=p,bp=p;ap[0]-=.64F;bp[0]+=.64F;
    const float front=primary.character->faces_negative_z?-1.F:1.F;
    const float byaw=primary.character->faces_negative_z==other.character->faces_negative_z?0.F:std::numbers::pi_v<float>;
    if(!renderer.Initialize(primary.geometry,false)){std::cerr<<"scene init failed\n";return false;}
    if(!renderer.SetCharacter(*primary.character,ap)){std::cerr<<"primary actor init failed\n";return false;}
    if(owned?!renderer.SetAdditionalActor("paired_actor",*other.character,bp,byaw):!second.Initialize(*other.character))
        {std::cerr<<"second actor init failed\n";return false;}
    if(!am.Initialize(*primary.character,*aclip)||!bm.Initialize(*other.character,*bclip)){std::cerr<<"Ozz motion init failed\n";return false;}
    // Use the actual signed selected style, except the explicitly unsupported
    // multi-actor cast pass. The pair uses one sample and no runtime resolve.
    std::optional<NativeFidelityProfile> pair_fidelity;
    std::array<float,3> base_exposure{1.F,1.F,1.F};
    if(const auto* profile=primary.SelectedFidelity())
    {
        pair_fidelity=*profile;
        if(auto shadow=pair_fidelity->EffectiveSceneShadows())
        {
            shadow->actor_cast=false;
            pair_fidelity->scene_shadow_override=shadow;
        }
        pair_fidelity->viewport_samples=1;
        renderer.ApplyFidelity(*pair_fidelity);
        base_exposure=pair_fidelity->actor_exposure_linear;
        if(owned)renderer.SetAdditionalActorExposure("paired_actor",base_exposure);else second.SetExposure(base_exposure);
    }
    else
    {
        renderer.SetAnimeProfile(ramp);
        renderer.SetAnimeEnabled(true);
        renderer.SetOutlineEnabled(true);
    }
    const auto read=bgfx::createTexture2D(width,height,false,1,bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
    if(!bgfx::isValid(read))return false;
    auto set_a=[&](float t){return am.SampleLoop(t*aclip->duration_seconds)&&renderer.SetCharacterPose(am.WorldPose());};
    auto set_b=[&](float t){return bm.SampleLoop(t*bclip->duration_seconds)&&
        (owned?renderer.SetAdditionalActorPose("paired_actor",bm.WorldPose()):second.Update(bm.WorldPose()));};
    const SceneRenderer::ActorPairSubmission actor{&second,bp,byaw,true};
    auto camera=[&](float radians){
        const float r=3.F;
        renderer.SetCamera({{p[0]+r*std::sin(radians),p[1]+1.55F,p[2]+front*r*std::cos(radians)},
            {p[0],p[1]+.95F,p[2]},true});
    };
    auto capture=[&]()->Image{
        auto color=resolved?renderer.SubmitResolvedViewport(raster,target,width,height):
            (owned?renderer.SubmitViewport(target,width,height,false):renderer.SubmitActorPairViewport(target,width,height,actor,true));
        if(!bgfx::isValid(color)||(resolved&&(raster.Width()!=2*width||raster.Height()!=2*height)))return {};
        const auto copy_view=static_cast<bgfx::ViewId>((resolved?SceneRenderer::resolve_view:
            owned?SceneRenderer::viewport_view:SceneRenderer::actor_pair_scene_view)+1);
        bgfx::blit(copy_view,{.handle=read},{.handle=color});
        bgfx::frame();
        Image pixels(std::size_t(width)*height);
        auto ready=bgfx::read({.handle=read},pixels.data());
        if(ready==UINT32_MAX)return {};
        while(bgfx::frame()<ready){}
        bgfx::resetView(copy_view);
        return pixels;
    };
    auto changes=[&](const Image& a,const Image& b){
        std::array<unsigned,2> counts{};
        if(a.size()!=std::size_t(width)*height||b.size()!=a.size())return std::array<unsigned,2>{UINT32_MAX,UINT32_MAX};
        for(std::size_t i=0;i<a.size();++i)if(a[i]!=b[i])++counts[(i%width)>=width/2];
        return counts;
    };
    camera(0.F);
    bool ok=set_a(.15F)&&set_b(.15F);
    auto baseline=ok?capture():Image{};
    if(owned)ok=ok&&RejectWrongPeer(renderer,*other.character,bm.WorldPose(),bp,byaw)&&capture()==baseline;
    ok=ok&&set_a(.55F);
    const auto first=ok?capture():Image{};
    ok=ok&&set_a(.15F)&&set_b(.55F);
    const auto next=ok?capture():Image{};
    ok=ok&&set_b(.15F);
    const auto restored=ok?capture():Image{};
    if(owned)renderer.SetAdditionalActorExposure("paired_actor",{.60F,.70F,.80F});else second.SetExposure({.60F,.70F,.80F});
    const auto grade=ok?capture():Image{};
    if(owned)renderer.SetAdditionalActorExposure("paired_actor",base_exposure);else second.SetExposure(base_exposure);
    const auto restored_grade=ok?capture():Image{};
    const auto ca=changes(baseline,first),cb=changes(baseline,next),cg=changes(baseline,grade);
    const auto rr=changes(baseline,restored),rg=changes(baseline,restored_grade);
    const unsigned a_half=ca[0]>ca[1]?0:1,b_half=1-a_half;
    std::cout<<"Distinct rig actor A change left/right="<<ca[0]<<"/"<<ca[1]<<", B="<<cb[0]<<"/"<<cb[1]
        <<", B exposure="<<cg[0]<<"/"<<cg[1]<<", restoration="<<rr[0]<<"/"<<rr[1]
        <<", exposure restore="<<rg[0]<<"/"<<rg[1]<<'\n';
    ok=ok&&ca[a_half]>500&&ca[b_half]==0&&cb[b_half]>500&&cb[a_half]==0&&
        cg[b_half]>500&&cg[a_half]==0&&rr[0]==0&&rr[1]==0&&rg[0]==0&&rg[1]==0;
    const char* path=std::getenv("FATE_NATIVE_PAIR_RAW");
    std::ofstream raw;if(path)raw.open(path,std::ios::binary);
    unsigned valid=0;
    for(unsigned i=0;i<12&&ok;++i)
    {
        camera(float(i)*std::numbers::pi_v<float>/6.F);
        ok=set_a(float(i%6)/6.F)&&set_b(float((i+3)%6)/6.F);
        const auto image=ok?capture():Image{};
        ok=ok&&image.size()==std::size_t(width)*height;
        if(ok)
        {
            ++valid;
            if(path)raw.write(reinterpret_cast<const char*>(image.data()),image.size()*sizeof(Pixel));
        }
    }
    if(path)ok=ok&&raw.good();
    std::cout<<"Distinct signed rigs original scene orbit captures="<<valid<<" (30 degree steps, independent Ozz pose samples)\n";
    bgfx::destroy(read);
    return ok&&valid==12;
}


// Both signed roles and both independently owned eye-depth buffers use a
// single graphics frame, compared against two sequential center-observer
// references. No pose/expression publication can occur between eye draws.
bool VerifyOwnedStereo(const NativeProject& primary,const NativeProject& secondary)
{
    if(!primary.character||!secondary.character||!primary.SelectedFidelity())return false;
    const auto* pa=primary.character_locomotion?&primary.character_locomotion->clips[1]:primary.character_motion.get();
    const auto* pb=secondary.character_locomotion?&secondary.character_locomotion->clips[1]:secondary.character_motion.get();
    if(!pa||!pb)return false;
    constexpr std::uint16_t w=960,h=540;
    using Image=std::vector<Pixel>;using Eyes=std::array<Image,2>;
    SceneRenderer r;SceneViewportTarget mono;std::array<SceneViewportTarget,2> targets;
    NativeCharacterMotion a,b;
    auto p=primary.character_position,ap=p,bp=p;ap[0]-=.64F;bp[0]+=.64F;
    const float front=primary.character->faces_negative_z?-1.F:1.F;
    const float yaw=primary.character->faces_negative_z==secondary.character->faces_negative_z?0.F:std::numbers::pi_v<float>;
    if(!r.Initialize(primary.geometry,false)||!r.SetCharacter(*primary.character,ap)||
       !r.SetAdditionalActor("paired_actor",*secondary.character,bp,yaw)||!a.Initialize(*primary.character,*pa)||
       !b.Initialize(*secondary.character,*pb)||!a.SampleLoop(pa->duration_seconds*.15F)||
       !b.SampleLoop(pb->duration_seconds*.40F)||!r.SetCharacterPose(a.WorldPose())||
       !r.SetAdditionalActorPose("paired_actor",b.WorldPose()))return false;
    auto style=*primary.SelectedFidelity();style.viewport_samples=1;r.ApplyFidelity(style);
    r.SetAdditionalActorExposure("paired_actor",style.actor_exposure_linear);
    auto read_one=[&](bgfx::TextureHandle color,bgfx::ViewId view)->Image{
        if(!bgfx::isValid(color))return {};
        const auto read=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
        if(!bgfx::isValid(read))return {};
        bgfx::blit(view,{.handle=read},{.handle=color});
        bgfx::frame();Image image(std::size_t(w)*h);
        const auto ready=bgfx::read({.handle=read},image.data());
        if(ready==UINT32_MAX){bgfx::destroy(read);return {};}
        while(bgfx::frame()<ready){}
        bgfx::destroy(read);bgfx::resetView(view);return image;
    };
    auto read_pair=[&](const CameraPlacement& center)->Eyes{
        const auto last=r.CurrentCamera();
        const auto color=r.SubmitStereoInspectionPair(targets,center,w,h);
        if(!color||r.CurrentCamera().eye!=last.eye||r.CurrentCamera().target!=last.target)return {};
        const auto a=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
        const auto b=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
        if(!bgfx::isValid(a)||!bgfx::isValid(b)){if(bgfx::isValid(a))bgfx::destroy(a);if(bgfx::isValid(b))bgfx::destroy(b);return {};}
        bgfx::blit(12,{.handle=a},{.handle=(*color)[0]});bgfx::blit(13,{.handle=b},{.handle=(*color)[1]});bgfx::frame();
        Eyes images{Image(std::size_t(w)*h),Image(std::size_t(w)*h)};
        const auto ra=bgfx::read({.handle=a},images[0].data()),rb=bgfx::read({.handle=b},images[1].data());
        if(ra==UINT32_MAX||rb==UINT32_MAX){bgfx::destroy(a);bgfx::destroy(b);return {};}
        while(bgfx::frame()<std::max(ra,rb)){}
        bgfx::destroy(a);bgfx::destroy(b);bgfx::resetView(12);bgfx::resetView(13);return images;
    };
    std::ofstream raw;if(const char* f=std::getenv("FATE_NATIVE_PAIR_RAW"))raw.open(f,std::ios::binary);
    const std::array angles{0.F,30.F,45.F,90.F,135.F,180.F,225.F,270.F,315.F,330.F};
    for(float deg:angles)
    {
        const float t=deg*std::numbers::pi_v<float>/180.F;
        CameraPlacement center{{p[0]+2.5F*std::sin(t),p[1]+1.62F,p[2]+front*2.5F*std::cos(t)},{p[0],p[1]+.95F,p[2]},true};
        const auto eyes=BuildStereoInspectionEyes(center);
        if(!eyes||r.SubmitStereoInspectionPair(targets,center,0,h)||r.SubmitStereoInspectionPair(targets,center,w,h,.1F))return false;
        Eyes expected;
        std::array<float,2> near{},far{};
        for(unsigned i=0;i<2;++i)
        {
            r.SetCamera((*eyes)[i]);
            const auto fixation=r.ProjectViewport(w,h,center.target);
            std::array<float,3> np{},fp{};
            for(unsigned j=0;j<3;++j){np[j]=std::lerp(center.eye[j],center.target[j],.65F);fp[j]=std::lerp(center.eye[j],center.target[j],1.4F);}
            auto n=r.ProjectViewport(w,h,np),f=r.ProjectViewport(w,h,fp);
            if(!fixation||!n||!f||std::abs((*fixation)[0]-.5F)>1e-4F)return false;
            near[i]=(*n)[0];far[i]=(*f)[0];
            expected[i]=read_one(r.SubmitViewport(mono,w,h,false),4);
            if(expected[i].empty())return false;
        }
        const auto before=r.ActorShadowBuildCount();
        const auto actual=read_pair(center);
        // Rejected owner updates must preserve both eyes byte-for-byte.
        if(deg==0.F&&!RejectWrongPeer(r,*secondary.character,b.WorldPose(),bp,yaw))return false;
        const auto repeat=read_pair(center);
        std::size_t disparity=0;
        if(!actual[0].empty()&&actual[0].size()==actual[1].size())
            for(std::size_t i=0;i<actual[0].size();++i)disparity+=actual[0][i]!=actual[1][i];
        const bool exact=actual==expected&&actual==repeat;
        std::cout<<"OwnedStereo,"<<deg<<",exact="<<exact<<",disparity="<<disparity<<",near="<<near[0]-near[1]
            <<",far="<<far[0]-far[1]<<",shadow_builds="<<before<<"/"<<r.ActorShadowBuildCount()<<'\n';
        if(!exact||disparity<100||near[0]<=near[1]||far[0]>=far[1]||before!=r.ActorShadowBuildCount())return false;
        if(raw.is_open())for(const auto& im:actual)raw.write(reinterpret_cast<const char*>(im.data()),im.size()*sizeof(Pixel));
    }
    return true;
}

bool VerifyPairCast(const NativeProject& primary,const NativeProject& other,bool far=false)
{
    const auto* profile=primary.SelectedFidelity();
    if(!primary.character||!other.character||!profile||!profile->EffectiveSceneShadows()||
       !profile->EffectiveSceneShadows()->actor_cast)return false;
    const auto* clip=other.character_locomotion?&other.character_locomotion->clips[1]:other.character_motion.get();
    const auto* primary_clip=primary.character_locomotion?&primary.character_locomotion->clips[1]:primary.character_motion.get();
    if(!clip||!primary_clip)return false;
    constexpr std::uint16_t width=960,height=540;
    using Image=std::vector<Pixel>;
    SceneRenderer renderer;CharacterGpu second;SceneViewportTarget target;NativeCharacterMotion motion,primary_motion;
    const auto p=primary.character_position;
    auto a=p,b=p;a[0]-=.64F;b[0]+=far?9.64F:.64F;
    const float front=primary.character->faces_negative_z?-1.F:1.F;
    const float yaw=primary.character->faces_negative_z==other.character->faces_negative_z?0.F:std::numbers::pi_v<float>;
    if(!renderer.Initialize(primary.geometry,false)||!renderer.SetCharacter(*primary.character,a)||
       !second.Initialize(*other.character)||!motion.Initialize(*other.character,*clip)||
       !motion.SampleLoop(clip->duration_seconds*.15F)||!second.Update(motion.WorldPose())||
       !primary_motion.Initialize(*primary.character,*primary_clip)||
       !primary_motion.SampleLoop(primary_clip->duration_seconds*.23F)||
       !renderer.SetCharacterPose(primary_motion.WorldPose()))return false;
    renderer.ApplyFidelity(*profile);
    second.SetExposure(profile->actor_exposure_linear);
    auto camera=[&](float x){renderer.SetCamera({{p[0]+x,p[1]+1.85F,p[2]+front*3.2F},{p[0],p[1]+.75F,p[2]},true});};
    camera(0.F);
    auto read=bgfx::createTexture2D(width,height,false,1,bgfx::TextureFormat::RGBA8,
       BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
    if(!bgfx::isValid(read))return false;
    auto capture=[&](bool cast)->Image{
       const SceneRenderer::ActorPairSubmission actor{&second,b,yaw,true,cast};
       const auto color=renderer.SubmitActorPairViewport(target,width,height,actor,true);
       if(!bgfx::isValid(color)||!renderer.ActorShadowActive())return {};
       bgfx::blit(SceneRenderer::actor_pair_scene_view+1,{.handle=read},{.handle=color});
       bgfx::frame();
       Image pixels(std::size_t(width)*height);
       const auto ready=bgfx::read({.handle=read},pixels.data());
       if(ready==UINT32_MAX)return {};
       while(bgfx::frame()<ready){}
       bgfx::resetView(SceneRenderer::actor_pair_scene_view+1);
       return pixels;
    };
    if(far)
    {
        // Real original scene, two separated signed rigs. At the primary
        // camera toggling distant peer cast must not change nearby pixels;
        // at peer camera its physical cast must appear without rebuilding A.
        const auto nearA=capture(true);
        const auto nearA_nopeer=capture(false);
        const auto nearA_return=capture(true);
        const auto primary_initial=renderer.ActorShadowBuildCount();
        const auto peer_initial=renderer.PeerShadowBuildCount();
        const auto static_initial=renderer.StaticShadowBuildCount();
        auto lookPeer=[&](float x){renderer.SetCamera({{b[0]+x,b[1]+1.85F,b[2]+front*3.2F},{b[0],b[1]+.75F,b[2]},true});};
        lookPeer(0.F);
        const auto peer_on=capture(true);
        const auto peer_off=capture(false);
        const auto peer_restore=capture(true);
        lookPeer(.35F);const auto other_camera=capture(true);
        lookPeer(0.F);const auto peer_return=capture(true);
        const bool pose=motion.SampleLoop(clip->duration_seconds*.63F)&&second.Update(motion.WorldPose());
        const auto peer_pose=pose?capture(true):Image{};
        std::size_t changed=0;
        if(peer_on.size()==peer_off.size())for(std::size_t i=0;i<peer_on.size();++i)changed+=peer_on[i]!=peer_off[i];
        const bool stable_ok=!nearA.empty()&&nearA==nearA_nopeer&&nearA==nearA_return&&
            !peer_on.empty()&&peer_on==peer_restore&&peer_on==peer_return&&changed>100&&
            !other_camera.empty()&&!peer_pose.empty()&&peer_pose!=peer_on&&
            primary_initial==1&&renderer.ActorShadowBuildCount()==1&&
            peer_initial==1&&renderer.PeerShadowBuildCount()==2&&static_initial==1&&renderer.StaticShadowBuildCount()==1;
        std::cout<<"Far pair cast separation="<<b[0]-a[0]<<" primary cache="<<primary_initial<<"/"<<renderer.ActorShadowBuildCount()
            <<" peer cache="<<peer_initial<<"/"<<renderer.PeerShadowBuildCount()<<" peer shadow pixels="<<changed
            <<" primary stable="<<(nearA==nearA_nopeer&&nearA==nearA_return)<<" peer restored="<<(peer_on==peer_restore&&peer_on==peer_return)<<'\n';
        // Cross the strategy boundary twice while the second pose is held.
        // Far strategy must be restored exactly without rebuilding peer map.
        const auto farB=b;
        b[0]=p[0]+.64F;camera(0.F);
        const auto near_transition=capture(true);
        b=farB;lookPeer(0.F);
        const auto far_transition=capture(true);
        const bool transition_ok=!near_transition.empty()&&far_transition==peer_pose&&
            renderer.ActorShadowBuildCount()==3&&renderer.PeerShadowBuildCount()==2&&renderer.StaticShadowBuildCount()==1;
        std::cout<<"Far/near/far exact="<<transition_ok<<" primary="<<renderer.ActorShadowBuildCount()
            <<" peer="<<renderer.PeerShadowBuildCount()<<'\n';
        const bool ok=stable_ok&&transition_ok;
        if(ok)if(const char* raw=std::getenv("FATE_NATIVE_PAIR_RAW"))
        {
            std::ofstream file(raw,std::ios::binary);
            for(const auto* image:{&nearA,&peer_off,&peer_on,&peer_pose,&near_transition,&far_transition})
                file.write(reinterpret_cast<const char*>(image->data()),image->size()*sizeof(Pixel));
        }
        bgfx::destroy(read);return ok;
    }
    const auto both=capture(true);const auto static_count=renderer.StaticShadowBuildCount(),both_count=renderer.ActorShadowBuildCount();
    const auto stable=capture(true);const auto stable_count=renderer.ActorShadowBuildCount();
    camera(.35F);const auto rotated=capture(true);const auto camera_count=renderer.ActorShadowBuildCount();
    camera(0.F);const auto returned=capture(true);
    const auto only=capture(false);const auto only_count=renderer.ActorShadowBuildCount();
    const auto restored=capture(true);const auto restore_count=renderer.ActorShadowBuildCount();
    const bool posed=motion.SampleLoop(clip->duration_seconds*.63F)&&second.Update(motion.WorldPose());
    const auto next=posed?capture(true):Image{};const auto pose_count=renderer.ActorShadowBuildCount();
    std::size_t changed=0;
    if(!both.empty()&&both.size()==only.size())for(std::size_t i=0;i<both.size();++i)changed+=both[i]!=only[i];
    const bool ok=!both.empty()&&stable==both&&returned==both&&restored==both&&!rotated.empty()&&
        !next.empty()&&next!=both&&changed>100&&both_count==1&&stable_count==both_count&&camera_count==both_count&&
        only_count==both_count+1&&restore_count==only_count+1&&pose_count==restore_count+1&&
        renderer.StaticShadowBuildCount()==static_count;
    std::cout<<"Pair cast shadow-only changed="<<changed<<" both/stable/camera/only/restored/pose="
        <<both_count<<"/"<<stable_count<<"/"<<camera_count<<"/"<<only_count<<"/"<<restore_count<<"/"<<pose_count
        <<" restore_exact="<<(restored==both)<<" static_builds="<<static_count<<"/"<<renderer.StaticShadowBuildCount()<<'\n';
    if(ok)if(const char* raw=std::getenv("FATE_NATIVE_PAIR_RAW")){
        std::ofstream file(raw,std::ios::binary);
        file.write(reinterpret_cast<const char*>(only.data()),only.size()*sizeof(Pixel));
        file.write(reinterpret_cast<const char*>(both.data()),both.size()*sizeof(Pixel));
    }
    bgfx::destroy(read);return ok;
}

}

int main(int argc,char** argv)
{
    std::optional<NativeProject> original,tagged;
    const bool doubled=argc==4 && std::string_view(argv[3])=="--double-raster";
    const bool compose=argc==4 && std::string_view(argv[3])=="--camera-morph-orbit";
    const bool pair=argc==4&&std::string_view(argv[3])=="--actor-pair";
    const bool distinct=argc==4&&std::string_view(argv[3])=="--actor-pair-distinct";
    const bool far=argc==4&&std::string_view(argv[3])=="--actor-pair-far-cast";
    const bool pair_cast=far||(argc==4&&std::string_view(argv[3])=="--actor-pair-cast");
    const bool owned=argc==4&&std::string_view(argv[3])=="--actor-pair-owned-viewport";
    const bool resolved=argc==4&&std::string_view(argv[3])=="--actor-pair-owned-resolved";
    const bool stereo=argc==4&&std::string_view(argv[3])=="--actor-pair-owned-stereo";
    if (argc==3 || doubled || compose || pair || distinct || pair_cast || owned || resolved || stereo)
    {
        std::string error;
        original=LoadNativeProject(argv[1],error);
        if (original) tagged=LoadNativeProject(argv[2],error);
        if (!original || !tagged) {std::cerr << error << '\n'; return 3;}
    }
    else if (argc!=1) return 4;
    bgfx::Init init;
    init.type=bgfx::RendererType::Vulkan;
    init.swapChain.width=init.swapChain.height=0;
    if (!bgfx::init(init)) return 1;
    const auto ok=bgfx::getRendererType()==init.type && (stereo?VerifyOwnedStereo(*original,*tagged):pair_cast?VerifyPairCast(*original,*tagged,far):((distinct||owned||resolved)?VerifyDistinctPair(*original,*tagged,owned||resolved,resolved):(pair?VerifyActorPair(*tagged):(original ? VerifyScene(*original,*tagged,doubled || compose ? 320 : 160,compose) : Verify()))));
    bgfx::shutdown();
    return ok ? 0 : 2;
}
