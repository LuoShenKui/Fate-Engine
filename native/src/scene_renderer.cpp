#include "scene_renderer.h"

#include "scene_geometry.h"
#include "native_window.h"
#include "player_dimensions.h"
#include "stereo_inspection_camera.h"
#include "native_actor_physical_presentation.h"
#include "native_cpu_scene_presentation.h"

#include <bx/math.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <iterator>
#include <limits>
#include <iostream>
#include <unordered_map>
#include <type_traits>
#include <exception>

#ifdef FATE_NATIVE_GEOMETRY_SHADERS
#include "fs_geometry.h"
#include "vs_geometry.h"
#include "fs_static_texture.h"
#include "vs_static_texture.h"
#include "vs_scene_shadow_depth.h"
#include "fs_scene_shadow_depth.h"
#include "vs_scene_shadow_flat.h"
#include "fs_scene_shadow_flat.h"
#include "vs_scene_shadow_texture.h"
#include "fs_scene_shadow_texture.h"
#include "vs_trio_scene_shadow_flat.h"
#include "fs_trio_scene_shadow_flat.h"
#include "vs_trio_scene_shadow_texture.h"
#include "fs_trio_scene_shadow_texture.h"
#include "vs_quad_scene_shadow_flat.h"
#include "fs_quad_scene_shadow_flat.h"
#include "vs_quad_scene_shadow_texture.h"
#include "fs_quad_scene_shadow_texture.h"
#include "fs_outline.h"
#include "vs_outline.h"
#include "vs_motion_smear.h"
#include "fs_motion_smear.h"
#include "vs_sprint_ribbon.h"
#include "fs_sprint_ribbon.h"
#include "vs_scene_resolve.h"
#include "fs_scene_resolve.h"
#endif

bgfx::TextureHandle UploadSceneSrgb(std::span<const std::uint8_t>,std::size_t&,bool,bool);

namespace
{
// SceneRenderer is used on the single graphics submission thread. The
// opt-in synchronous trio diagnostic owns the global bgfx view state.
SceneRenderer* trio_exclusive_owner=nullptr;
unsigned scene_renderer_registrations=0;
constexpr bgfx::ViewId viewport_occluder_view=fate::npr::viewport_depth;
constexpr bgfx::ViewId peer_shadow_view=fate::npr::peer_shadow,scene_shadow_view=fate::npr::scene_shadow,
    actor_shadow_view=fate::npr::actor_shadow;
constexpr bgfx::ViewId probe_view=fate::npr::probe_color,copy_view=fate::npr::probe_copy;
constexpr bgfx::ViewId owned_pair_secondary_view=fate::npr::viewport_peer_depth,
    owned_pair_window_secondary_view=fate::npr::window_peer_depth;
constexpr std::array<bgfx::ViewId,2> stereo_peer_depth_views{fate::npr::stereo_left_peer_depth,fate::npr::stereo_right_peer_depth};
static_assert(NativeWindowOccluderView==fate::npr::window_depth&&NativeWindowSceneView==fate::npr::window_color);
void OrderNativeViews(bool owned_pair)
{
    const auto* caps=bgfx::getCaps();if(!caps)return;
    const auto order=fate::npr::BuildNativePassOrder(caps->limits.maxViews,owned_pair);
    if(order.valid)bgfx::setViewOrder(0,order.count,order.ids.data());
}
void OrderShadowViews(){OrderNativeViews(false);}
void OrderOwnedPairViews(){OrderNativeViews(true);}
constexpr std::uint64_t color_writes = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A;
constexpr std::array<float, 4> outline_color{0.05F, 0.02F, 0.09F, 1.0F};
constexpr std::array<float, 4> floor_color{0.125F, 0.75F, 0.5F, 1.0F};

template<bool Textured=false,class OnTriangle>
bgfx::VertexBufferHandle UploadTriangles(std::span<const float> positions, std::span<const int> indices,
    OnTriangle&& on_triangle)
{
    struct FlatVertex { bx::Vec3 position; bx::Vec3 normal; };
    struct TexturedVertex { bx::Vec3 position; bx::Vec3 normal; std::array<float,2> uv; };
    using Vertex=std::conditional_t<Textured,TexturedVertex,FlatVertex>;
    if (indices.size() > std::numeric_limits<std::uint32_t>::max() / sizeof(Vertex))
    {
        return BGFX_INVALID_HANDLE;
    }
    std::vector<Vertex> vertices;
    vertices.reserve(indices.size());
    const auto point = [&](int index)
    {
        const auto offset = static_cast<std::size_t>(index) * 3;
        return bx::Vec3{positions[offset], positions[offset + 1], positions[offset + 2]};
    };
    for (std::size_t i = 0; i < indices.size(); i += 3)
    {
        const auto a = point(indices[i]);
        const auto b = point(indices[i + 1]);
        const auto c = point(indices[i + 2]);
        const auto cross = bx::cross(bx::sub(b, a), bx::sub(c, a));
        if (bx::dot(cross, cross) > 1e-12F)
        {
            const auto* uv=on_triangle(i,static_cast<std::uint32_t>(vertices.size()));
            const auto normal = bx::normalize(cross);
            if constexpr (Textured)
            {
                constexpr std::array<float,2> none{};
                vertices.insert(vertices.end(), {{a, normal,uv ? uv[0] : none},
                    {b, normal,uv ? uv[1] : none}, {c, normal,uv ? uv[2] : none}});
            }
            else
                vertices.insert(vertices.end(), {{a, normal},{b, normal},{c, normal}});
        }
    }
    if (vertices.empty())
    {
        return BGFX_INVALID_HANDLE;
    }
    bgfx::VertexLayout layout;
    layout.begin().add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float);
    if constexpr (Textured) layout.add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float);
    layout.end();
    return bgfx::createVertexBuffer(bgfx::copy(vertices.data(),
        static_cast<std::uint32_t>(vertices.size() * sizeof(Vertex))), layout);
}
}

SceneRenderer::~SceneRenderer()
{
    // Owned caller must advance and acknowledge any queued producer before
    // destruction. Never secretly advance the graphics frame here.
    if(owned_trio_mode_&&(owned_trio_queued_||owned_trio_window_queued_))std::terminate();
    if (bgfx::isValid(pair_primary_depth_.Framebuffer())) bgfx::resetView(13);
    if (bgfx::isValid(pair_secondary_depth_.Framebuffer())) bgfx::resetView(14);
    if (pair_view_submitted_) bgfx::resetView(actor_pair_scene_view);
    if(owned_pair_view_submitted_)bgfx::resetView(owned_pair_secondary_view);
    if(owned_pair_window_submitted_)bgfx::resetView(owned_pair_window_secondary_view);
    if(stereo_owned_pair_submitted_)for(auto v:stereo_peer_depth_views)bgfx::resetView(v);
    if(owned_pair_view_submitted_||owned_pair_window_submitted_||stereo_owned_pair_submitted_)OrderShadowViews();
    if (bgfx::isValid(window_character_occlusion_.Framebuffer()))
        bgfx::resetView(NativeWindowOccluderView);
    // Both ordinary mono and an owned-pair mono pass bind view 2.
    // Pair-only renderers have never allocated the ordinary depth target.
    if (bgfx::isValid(character_occlusion_.Framebuffer())||bgfx::isValid(owned_pair_primary_depth_.Framebuffer()))
        bgfx::resetView(viewport_occluder_view);
    if(stereo_pair_submitted_)
        for(unsigned i=0;i<2;++i)
        {bgfx::resetView(stereo_scene_views[i]);bgfx::resetView(stereo_occluder_views[i]);}
    if(stereo_composite_submitted_)bgfx::resetView(12);
    // The asynchronous readback must finish before its destination is destroyed.
    while (readback_frame_ != UINT32_MAX && current_frame_ < readback_frame_)
    {
        current_frame_ = bgfx::frame();
    }
    if (bgfx::isValid(scene_shadow_target_.Framebuffer()))
    {
        bgfx::resetView(scene_shadow_view);
        if (bgfx::isValid(actor_shadow_target_.Framebuffer())) bgfx::resetView(actor_shadow_view);
        if (bgfx::isValid(peer_shadow_target_.Framebuffer())) bgfx::resetView(peer_shadow_view);
        bgfx::setViewOrder(0,bgfx::getCaps()->limits.maxViews>actor_shadow_view ?
            actor_shadow_view+1 : scene_shadow_view+1,nullptr);
    }
    for(unsigned i=0;i<3;++i)if(bgfx::isValid(owned_caster_targets_[i].Framebuffer()))bgfx::resetView(fate::npr::owned_trio_cast_views[i]);
    if(bgfx::isValid(owned_caster_targets_[3].Framebuffer()))bgfx::resetView(fate::npr::owned_bounded_cast_views[3]);
    for(auto u:{third_shadow_sampler_,third_shadow_matrix_,third_shadow_map_,fourth_shadow_sampler_,fourth_shadow_matrix_,fourth_shadow_map_})if(bgfx::isValid(u))bgfx::destroy(u);
    for (const auto program : {scene_shadow_depth_program_,scene_shadow_flat_program_,scene_shadow_texture_program_,trio_shadow_flat_program_,trio_shadow_texture_program_,quad_shadow_flat_program_,quad_shadow_texture_program_})
        if (bgfx::isValid(program)) bgfx::destroy(program);
    for (const auto uniform : {scene_shadow_sampler_,scene_shadow_matrix_,scene_shadow_params_,scene_shadow_tint_,scene_shadow_map_,
        actor_shadow_sampler_,actor_shadow_matrix_,actor_shadow_map_,peer_shadow_sampler_,peer_shadow_matrix_,peer_shadow_map_})
        if (bgfx::isValid(uniform)) bgfx::destroy(uniform);
    if (scene_resolve_submitted_) bgfx::resetView(resolve_view);
    if(window_raster_submitted_)
    {
        bgfx::resetView(fate::npr::window_raster_color);
        if(bgfx::isValid(window_raster_occlusion_.Framebuffer()))bgfx::resetView(fate::npr::window_raster_depth);
        if(bgfx::isValid(window_raster_peer_occlusion_.Framebuffer()))bgfx::resetView(fate::npr::window_raster_peer_depth);
    }
    if(window_raster_resolve_submitted_)bgfx::resetView(fate::npr::window_raster_resolve);
    if(window_raster_submitted_&&!bgfx::isValid(scene_shadow_target_.Framebuffer()))
        bgfx::setViewOrder(0,static_cast<std::uint16_t>(std::min<unsigned>(bgfx::getCaps()->limits.maxViews,fate::npr::native_view_limit)),nullptr);
    if (bgfx::isValid(scene_resolve_program_)) bgfx::destroy(scene_resolve_program_);
    if (bgfx::isValid(owned_trio_window_program_)) bgfx::destroy(owned_trio_window_program_);
    if (bgfx::isValid(scene_resolve_sampler_)) bgfx::destroy(scene_resolve_sampler_);
    if (bgfx::isValid(scene_resolve_size_)) bgfx::destroy(scene_resolve_size_);
    if (bgfx::isValid(readback_)) bgfx::destroy(readback_);
    if (bgfx::isValid(program_)) bgfx::destroy(program_);
    if (bgfx::isValid(static_blend_)) bgfx::destroy(static_blend_);
    if (bgfx::isValid(static_texture_program_)) bgfx::destroy(static_texture_program_);
    if (bgfx::isValid(static_albedo_)) bgfx::destroy(static_albedo_);
    for (auto image : static_images_) if (bgfx::isValid(image)) bgfx::destroy(image);
    if (bgfx::isValid(outline_program_)) bgfx::destroy(outline_program_);
    if (bgfx::isValid(ribbon_program_)) bgfx::destroy(ribbon_program_);
    if (bgfx::isValid(smear_program_)) bgfx::destroy(smear_program_);
    for (const auto uniform : {geometry_color_, ramp_colors_, ramp_stops_, ramp_light_, ramp_options_,
        outline_viewport_, outline_ink_, smear_head_, smear_tail_, smear_side_, smear_paint_, actor_effect_exposure_})
    {
        if (bgfx::isValid(uniform)) bgfx::destroy(uniform);
    }
    if (bgfx::isValid(box_vertices_)) bgfx::destroy(box_vertices_);
    if (bgfx::isValid(vertices_)) bgfx::destroy(vertices_);
    if(scene_registration_)--scene_renderer_registrations;
    if(trio_exclusive_owner==this)trio_exclusive_owner=nullptr;
}

bool SceneRenderer::Initialize(const SceneGeometry& geometry, bool verify_pixels, bool allow_empty)
{
    if(trio_exclusive_owner&&trio_exclusive_owner!=this)return false;
    if(owned_trio_mode_&&(verify_pixels||scene_registration_)){RejectOwnedTrioLegacy();return false;}
    if(trio_diagnostic_&&verify_pixels)return false;
    if(!scene_registration_){scene_registration_=true;++scene_renderer_registrations;}
#ifndef FATE_NATIVE_GEOMETRY_SHADERS
    (void)geometry;
    (void)verify_pixels;
    (void)allow_empty;
    return false;
#else
    const auto create_program = [](const auto& vertex, const auto& fragment)
    {
        const auto vs = bgfx::createShader(bgfx::makeRef(vertex, sizeof(vertex)));
        const auto fs = bgfx::createShader(bgfx::makeRef(fragment, sizeof(fragment)));
        if (!bgfx::isValid(vs) || !bgfx::isValid(fs))
        {
            if (bgfx::isValid(vs)) bgfx::destroy(vs);
            if (bgfx::isValid(fs)) bgfx::destroy(fs);
            return bgfx::ProgramHandle BGFX_INVALID_HANDLE;
        }
        return bgfx::createProgram(vs, fs, true);
    };
    program_ = create_program(vs_geometry, fs_geometry);
    scene_shadow_depth_program_=create_program(vs_scene_shadow_depth,fs_scene_shadow_depth);
    scene_shadow_flat_program_=create_program(vs_scene_shadow_flat,fs_scene_shadow_flat);
    scene_shadow_texture_program_=create_program(vs_scene_shadow_texture,fs_scene_shadow_texture);
    scene_shadow_sampler_=bgfx::createUniform("s_sceneShadowDepth",bgfx::UniformType::Sampler);
    scene_shadow_matrix_=bgfx::createUniform("u_sceneShadowMatrix",bgfx::UniformType::Mat4);
    scene_shadow_params_=bgfx::createUniform("u_sceneShadowParams",bgfx::UniformType::Vec4);
    scene_shadow_tint_=bgfx::createUniform("u_sceneShadowTint",bgfx::UniformType::Vec4);
    scene_shadow_map_=bgfx::createUniform("u_sceneShadowMap",bgfx::UniformType::Vec4);
    actor_shadow_sampler_=bgfx::createUniform("s_actorShadowDepth",bgfx::UniformType::Sampler);
    actor_shadow_matrix_=bgfx::createUniform("u_actorShadowMatrix",bgfx::UniformType::Mat4);
    actor_shadow_map_=bgfx::createUniform("u_actorShadowMap",bgfx::UniformType::Vec4);
    peer_shadow_sampler_=bgfx::createUniform("s_peerShadowDepth",bgfx::UniformType::Sampler);
    peer_shadow_matrix_=bgfx::createUniform("u_peerShadowMatrix",bgfx::UniformType::Mat4);
    peer_shadow_map_=bgfx::createUniform("u_peerShadowMap",bgfx::UniformType::Vec4);
    outline_program_ = create_program(vs_outline, fs_outline);
    ribbon_program_ = create_program(vs_sprint_ribbon, fs_sprint_ribbon);
    actor_effect_exposure_=bgfx::createUniform("u_actorEffectExposure",bgfx::UniformType::Vec4);
    scene_resolve_program_=create_program(vs_scene_resolve,fs_scene_resolve);
    scene_resolve_sampler_=bgfx::createUniform("s_sceneResolve",bgfx::UniformType::Sampler);
    scene_resolve_size_=bgfx::createUniform("u_sceneResolveSize",bgfx::UniformType::Vec4);
    smear_program_ = create_program(vs_motion_smear, fs_motion_smear);
    smear_head_=bgfx::createUniform("u_smearHead",bgfx::UniformType::Vec4);
    smear_tail_=bgfx::createUniform("u_smearTail",bgfx::UniformType::Vec4);
    smear_side_=bgfx::createUniform("u_smearSide",bgfx::UniformType::Vec4);
    smear_paint_=bgfx::createUniform("u_smearPaint",bgfx::UniformType::Vec4);
    outline_viewport_ = bgfx::createUniform("u_outlineViewport", bgfx::UniformType::Vec4);
    outline_ink_ = bgfx::createUniform("u_outlineInk", bgfx::UniformType::Vec4);
    geometry_color_ = bgfx::createUniform("u_geometryColor", bgfx::UniformType::Vec4);

    ramp_colors_ = bgfx::createUniform("u_rampColors", bgfx::UniformType::Vec4, 8);
    ramp_stops_ = bgfx::createUniform("u_rampStops", bgfx::UniformType::Vec4, 7);
    ramp_light_ = bgfx::createUniform("u_rampLight", bgfx::UniformType::Vec4);
    ramp_options_ = bgfx::createUniform("u_rampOptions", bgfx::UniformType::Vec4);
    std::size_t shadow_range_end=0;
    for (const auto& range:geometry.no_scene_shadow)
    {
        if (range.first_index<shadow_range_end || range.first_index>=range.end_index ||
            range.end_index>geometry.triangles.size() || range.first_index%3 || range.end_index%3)
            return false;
        shadow_range_end=range.end_index;
    }
    const bool blank = allow_empty && !verify_pixels && geometry.positions.empty() && geometry.triangles.empty();
    if (!blank)
    {
        std::array<std::unordered_map<const SceneGeometry::EmbeddedImage*,bgfx::TextureHandle>,3> textures;
        if (!geometry.texture_ranges.empty())
        {
            static_texture_program_=create_program(vs_static_texture,fs_static_texture);
            static_albedo_=bgfx::createUniform("s_staticAlbedo",bgfx::UniformType::Sampler);
            static_blend_=bgfx::createUniform("u_staticBlend",bgfx::UniformType::Vec4);
            if (!bgfx::isValid(static_texture_program_) || !bgfx::isValid(static_albedo_) || !bgfx::isValid(static_blend_)) return false;
            std::size_t gpu_budget=128U*1024U*1024U;
            for (const auto& span : geometry.texture_ranges)
            {
                if (!span.image || !span.corners || span.paint.first_index>span.paint.end_index ||
                    span.paint.end_index>geometry.triangles.size() ||
                    span.paint.first_index%3 || span.paint.end_index%3 ||
                    span.corners->size()!=span.paint.end_index-span.paint.first_index) return false;
                auto& cache=textures[span.mipmaps ? (span.paint.blended ? 2 : 1) : 0];
                if (cache.contains(span.image.get())) continue;
                if (textures[0].size()+textures[1].size()+textures[2].size()>=1024) return false;
                const auto uploaded=UploadSceneSrgb(span.image->bytes,gpu_budget,span.mipmaps,span.paint.blended);
                if (!bgfx::isValid(uploaded)) return false;
                cache.emplace(span.image.get(),uploaded);
                static_images_.push_back(uploaded);
            }
        }
        auto range=geometry.color_ranges.begin();
        auto texture=geometry.texture_ranges.begin();
        auto noncaster=geometry.no_scene_shadow.begin();
        const auto paint_triangle=[&](std::size_t index,std::uint32_t vertex) -> const std::array<float,2>* {
                while (range!=geometry.color_ranges.end() && index>=range->end_index) ++range;
                while (texture!=geometry.texture_ranges.end() && index>=texture->paint.end_index) ++texture;
                auto color=floor_color;
                bgfx::TextureHandle image=BGFX_INVALID_HANDLE;
                std::uint32_t sampler=0;
                const std::array<float,2>* uv=nullptr;
                const SceneGeometry::ColorRange* paint=nullptr;
                if (texture!=geometry.texture_ranges.end() && index>=texture->paint.first_index)
                {
                    paint=&texture->paint;
                    image=textures[texture->mipmaps ? (texture->paint.blended ? 2 : 1) : 0].at(texture->image.get());
                    uv=texture->corners->data()+(index-texture->paint.first_index);
                    using Wrap=SceneGeometry::Wrap;
                    if (texture->u==Wrap::Clamp) sampler|=BGFX_SAMPLER_U_CLAMP;
                    if (texture->u==Wrap::Mirror) sampler|=BGFX_SAMPLER_U_MIRROR;
                    if (texture->v==Wrap::Clamp) sampler|=BGFX_SAMPLER_V_CLAMP;
                    if (texture->v==Wrap::Mirror) sampler|=BGFX_SAMPLER_V_MIRROR;
                    if (texture->nearest_min) sampler|=BGFX_SAMPLER_MIN_POINT;
                    if (texture->nearest_mag) sampler|=BGFX_SAMPLER_MAG_POINT;
                    if (texture->nearest_mip) sampler|=BGFX_SAMPLER_MIP_POINT;
                }
                else if (range!=geometry.color_ranges.end() && index>=range->first_index)
                    paint=&*range;
                const bool background=geometry.background && geometry.background->ContainsTriangle(index);
                const bool blend=paint && paint->blended;
                while (noncaster!=geometry.no_scene_shadow.end() && index>=noncaster->end_index) ++noncaster;
                const bool casts_scene_shadow=noncaster==geometry.no_scene_shadow.end() ||
                    index<noncaster->first_index;
                if (!blend && !background && casts_scene_shadow)
                    for (std::size_t c=0;c<3;++c)
                    {
                        const auto p=static_cast<std::size_t>(geometry.triangles[index+c])*3;
                        if (!scene_shadow_bounds_) scene_shadow_bounds_={
                            geometry.positions[p],geometry.positions[p+1],geometry.positions[p+2],
                            geometry.positions[p],geometry.positions[p+1],geometry.positions[p+2]};
                        for (std::size_t axis=0;axis<3;++axis)
                        {
                            (*scene_shadow_bounds_)[axis]=std::min((*scene_shadow_bounds_)[axis],geometry.positions[p+axis]);
                            (*scene_shadow_bounds_)[axis+3]=std::max((*scene_shadow_bounds_)[axis+3],geometry.positions[p+axis]);
                        }
                    }
                if (paint)
                {
                    std::ranges::copy(paint->linear_rgb,color.begin());
                    color[3]=paint->alpha;
                }
                const bool start=static_color_draws_.empty() || static_color_draws_.back().color!=color ||
                    static_color_draws_.back().texture.idx!=image.idx || static_color_draws_.back().sampler!=sampler ||
                    static_color_draws_.back().blended!=blend || static_color_draws_.back().background!=background ||
                    static_color_draws_.back().casts_scene_shadow!=casts_scene_shadow ||
                    (blend && index==paint->first_index);
                if (start)
                    static_color_draws_.push_back({vertex,0,color,image,sampler,blend,background,casts_scene_shadow});
                auto& batch=static_color_draws_.back();
                if (blend)
                    for (std::size_t c=0;c<3;++c)
                    {
                        const auto point=static_cast<std::size_t>(geometry.triangles[index+c])*3;
                        for (std::size_t a=0;a<3;++a) batch.centroid[a]+=geometry.positions[point+a];
                    }
                batch.count+=3;
                return uv;
        };
        vertices_=textures.empty() ? UploadTriangles(geometry.positions,geometry.triangles,paint_triangle)
            : UploadTriangles<true>(geometry.positions,geometry.triangles,paint_triangle);
        for (auto& batch:static_color_draws_)
            if (batch.blended)
                for (auto& axis:batch.centroid) axis/=batch.count;
    }
    if (!bgfx::isValid(program_) || !bgfx::isValid(outline_program_) || (!blank && !bgfx::isValid(vertices_)) ||
        !bgfx::isValid(outline_viewport_) || !bgfx::isValid(outline_ink_) ||
        !bgfx::isValid(geometry_color_) || !bgfx::isValid(ramp_colors_) ||
        !bgfx::isValid(ramp_stops_) || !bgfx::isValid(ramp_light_) || !bgfx::isValid(ramp_options_))
    {
        return false;
    }

    std::array<float, 3> minimum = blank ? std::array{-5.F,0.F,-5.F} :
        std::array{geometry.positions[0],geometry.positions[1],geometry.positions[2]};
    auto maximum = blank ? std::array{5.F,0.F,5.F} : minimum;
    for (std::size_t i = 0; i < geometry.positions.size(); ++i)
    {
        if (geometry.background && geometry.background->ContainsComponent(i)) continue;
        auto& low = minimum[i % 3];
        auto& high = maximum[i % 3];
        low = std::min(low, geometry.positions[i]);
        high = std::max(high, geometry.positions[i]);
    }
    half_extent_ = std::max({maximum[0] - minimum[0], maximum[2] - minimum[2], 1.0F}) * 0.6F;
    const bx::Vec3 center{(minimum[0] + maximum[0]) * 0.5F, minimum[1], (minimum[2] + maximum[2]) * 0.5F};
    far_plane_ = (maximum[1] - minimum[1]) + 2.0F * half_extent_;
    bx::mtxLookAt(view_, {center.x, maximum[1] + half_extent_, center.z}, center, {0, 0, 1});

    bgfx::setViewMode(NativeWindowSceneView, bgfx::ViewMode::Sequential);
    if (!verify_pixels)
    {
        return true;
    }
    if (!probe_target_.Resize(probe_size, probe_size))
    {
        return false;
    }
    readback_ = bgfx::createTexture2D(probe_size, probe_size, false, 1, bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    if (!bgfx::isValid(readback_))
    {
        return false;
    }
    bgfx::setViewFrameBuffer(probe_view, probe_target_.Framebuffer());
    bgfx::setViewMode(probe_view, bgfx::ViewMode::Sequential);
    bgfx::setViewRect(probe_view, 0, 0, probe_size, probe_size);
    bgfx::setViewClear(probe_view, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, scene_clear_color);
    return true;
#endif
}

bool SceneRenderer::InitializeTrioDiagnostic(const SceneGeometry& geometry)
{
    if(scene_registration_||scene_renderer_registrations||trio_exclusive_owner)return false;
    trio_exclusive_owner=this;
    trio_diagnostic_=true;
    return Initialize(geometry,false);
}

std::optional<std::vector<SceneRenderer::TrioPixel>> SceneRenderer::CaptureTrioDiagnostic(
    std::span<const TrioActorSubmission> peers,std::uint16_t width,std::uint16_t height,
    bool primary_reveal,std::string& error)
{
    auto result=CaptureTrioDiagnosticFrame(peers,width,height,primary_reveal,false,error);
    if(!result)return std::nullopt;
    return std::move((*result)[0]);
}

std::optional<SceneRenderer::TrioStereoPixels> SceneRenderer::CaptureTrioStereoDiagnostic(
    std::span<const TrioActorSubmission> peers,std::uint16_t width,std::uint16_t height,
    bool primary_reveal,std::string& error)
{
    return CaptureTrioDiagnosticFrame(peers,width,height,primary_reveal,true,error);
}

std::optional<SceneRenderer::TrioStereoPixels> SceneRenderer::CaptureTrioDiagnosticFrame(
    std::span<const TrioActorSubmission> peers,std::uint16_t width,std::uint16_t height,
    bool primary_reveal,bool stereo,std::string& error)
{
    if(RejectOwnedTrioLegacy())return std::nullopt;
    error.clear();
    const auto reject=[&](std::string message)->std::optional<TrioStereoPixels>{error=std::move(message);return std::nullopt;};
    const auto caps=bgfx::getCaps();
    if(!trio_diagnostic_||trio_exclusive_owner!=this||trio_capture_active_)
        return reject("Trio diagnostic requires its exclusive idle renderer.");
    if(!caps||bgfx::getRendererType()!=bgfx::RendererType::Vulkan||
        !bgfx::isTextureValid(0,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK)||
        !(stereo?fate::npr::BuildTrioStereoPassOrder(caps->limits.maxViews).valid:
                 fate::npr::BuildTrioMonoPassOrder(caps->limits.maxViews).valid)||
        !width||!height||std::uint64_t(width)*height>1280ULL*800||viewport_samples_!=1U||
        runtime_supersample_||!bgfx::isValid(program_))
        return reject("Unsupported trio diagnostic backend, view/texture budget or sample count.");
    if(additional_actor_||motion_smear_||ribbon_size_||(scene_shadow_style_&&scene_shadow_style_->actor_cast)||
        camera_.stereo||!camera_.follow)
        return reject("Trio diagnostic requires a center observer and does not admit owned peers, actor casts or motion effects.");
    if(peers.size()!=2||!draw_character_||!character_.ReadyForTrioMonoDiagnostic())
        return reject("Trio requires exactly three independently published actors.");
    const auto bounded=[](const auto& v,float limit){return std::ranges::all_of(v,[&](float x){
        return std::isfinite(x)&&std::abs(x)<=limit;});};
    // Diagnostic slice contract: local world/camera within ±128 metres,
    // nondegenerate look direction within the actual 120m far plane.
    // Bound before subtracting or entering bx (FLT_MAX is finite but unsafe).
    if(!bounded(camera_.eye,128.F)||!bounded(camera_.target,128.F))
        return reject("Trio camera exceeds bounded diagnostic coordinates.");
    const std::array forward{camera_.target[0]-camera_.eye[0],camera_.target[1]-camera_.eye[1],camera_.target[2]-camera_.eye[2]};
    const auto distance=std::hypot(forward[0],forward[1],forward[2]);
    if(!std::isfinite(distance)||distance<.3F||distance>120.F||std::hypot(forward[0],forward[2])<1e-4F)
        return reject("Invalid trio camera.");
    const auto center=camera_;
    struct RestoreCamera {CameraPlacement& camera;CameraPlacement original;~RestoreCamera(){camera=original;}} restore{camera_,center};
    std::array<CameraPlacement,2> eyes{center,center};
    const unsigned eye_count=stereo?2U:1U;
    if(stereo)
    {
        const auto pair=BuildStereoInspectionEyes(center,.064F,60.F);
        if(!pair)return reject("Invalid trio binocular center observer.");
        eyes=*pair;
    }
    for(unsigned i=0;i<eye_count;++i)
    {
        camera_=eyes[i];
        std::array<float,16> actual_view{},actual_projection{};
        ViewMatrices(width,height,true,actual_view.data(),actual_projection.data());
        if(!bounded(camera_.eye,128.F)||!bounded(camera_.target,128.F)||
            !bounded(actual_view,1e6F)||!bounded(actual_projection,1e6F))
            return reject("Trio camera produced invalid actual eye view/projection matrices.");
    }
    camera_=center;
    const auto valid_root=[&](const std::array<float,3>& root,float yaw){
        if(!bounded(root,128.F)||!std::isfinite(yaw)||std::abs(yaw)>32.F)return false;
        const auto d=std::hypot(root[0]-camera_.eye[0],root[1]-camera_.eye[1],root[2]-camera_.eye[2]);
        if(!std::isfinite(d)||d>120.F)return false;
        std::array<float,16> model{};
        bx::mtxSRT(model.data(),1,1,1,0,yaw,0,root[0],root[1],root[2]);
        return bounded(model,128.F);
    };
    if(!valid_root(character_position_,character_yaw_))
        return reject("Invalid primary actor transform.");
    TrioDrawContext context{};
    context.actors[0]={&character_,character_position_,character_yaw_,1,primary_reveal,nullptr,BGFX_INVALID_HANDLE};
    const auto id_ok=[](std::string_view id){return !id.empty()&&id.size()<=64&&id!="primary"&&
        std::ranges::all_of(id,[](unsigned char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';});};
    if(peers[0].id==peers[1].id||peers[0].actor==peers[1].actor)
        return reject("Trio peers require distinct IDs and independent GPU instances.");
    for(const auto& peer:peers)
    {
        if(!id_ok(peer.id)||peer.owner_slot<2||peer.owner_slot>3||
            context.actors[peer.owner_slot-1].actor||!peer.actor||peer.actor==&character_||
            !peer.actor->ReadyForTrioMonoDiagnostic()||!valid_root(peer.position,peer.yaw))
            return reject("Invalid trio stable owner, independent pose, camera geometry or transform.");
        context.actors[peer.owner_slot-1]={peer.actor,peer.position,peer.yaw,peer.owner_slot,peer.reveal,nullptr,BGFX_INVALID_HANDLE};
    }
    std::array<CharacterGpu::CameraGeometryPlan,3> plans;
    std::array<CharacterGpu::CameraGeometry,3> geometry;
    for(std::size_t i=0;i<context.actors.size();++i)
    {
        const auto& a=context.actors[i];
        if(a.actor->HasAuthoredCameraMorph()&&(!character_camera_morph_enabled_||plain_character_presentation_))
            return reject("Trio authored camera morph cannot be silently disabled.");
        plans[i]=a.actor->PlanCameraGeometry(a.position,a.yaw,camera_.eye,true);
        if(plans[i].Status()==CharacterGpu::CameraPlanStatus::Error)
            return reject("Trio actor camera geometry CPU plan failed.");
    }
    const bool layers=anime_enabled_&&!plain_character_presentation_&&character_face_layers_enabled_&&
        character_transparency_enabled_&&std::ranges::any_of(context.actors,[](const auto& a){return a.actor->HasFaceLayers();});
    const std::array<SceneViewportTarget*,2> colors{&trio_color_,&trio_right_color_};
    const std::array<std::array<SceneViewportTarget,3>*,2> hard_targets{&trio_hard_depth_,&trio_right_hard_depth_};
    // In exclusive stereo eye0 may reuse the idle mono storage, but no
    // simultaneous view may share any framebuffer or sampled attachment.
    std::array<bgfx::FrameBufferHandle,8> framebuffers{};
    std::array<bgfx::TextureHandle,8> sampled{};
    unsigned used=0;
    const auto unique_target=[&](SceneViewportTarget& target,bgfx::TextureHandle texture){
        const auto fb=target.Framebuffer();
        if(!bgfx::isValid(fb)||!bgfx::isValid(texture))return false;
        for(unsigned j=0;j<used;++j)if(framebuffers[j].idx==fb.idx||sampled[j].idx==texture.idx)return false;
        framebuffers[used]=fb;sampled[used++]=texture;return true;
    };
    for(unsigned e=0;e<eye_count;++e)
    {
        auto& color=*colors[e];
        if(!color.Resize(width,height,true,1)||!color.HasStencil()||!unique_target(color,color.Color()))
            return reject("Trio independent color/stencil attachment unavailable or aliased.");
        if(layers)for(auto& target:*hard_targets[e])
        {
            if(!target.Resize(width,height)||!unique_target(target,target.SampledDepth()))
                return reject("Trio independent eye/owner hard depth attachment unavailable or aliased.");
        }
    }
    // All owners planned before a single real backend allocation, and all
    // actor pass bindings use that exact geometry until frame completion.
    if(!CharacterGpu::MaterializeCameraGeometry(plans,geometry))
        return reject("Trio aggregate camera geometry transient budget unavailable.");
    for(std::size_t i=0;i<context.actors.size();++i)
    {
        auto& a=context.actors[i];a.geometry=&geometry[i];
        for(unsigned e=0;e<eye_count;++e)
        {
            const auto& eye=eyes[e];
            const std::array ray{eye.target[0]-eye.eye[0],eye.target[1]-eye.eye[1],eye.target[2]-eye.eye[2]};
            if(!a.actor->CanOrderEyeOverlays(a.position,a.yaw,center.eye,ray,a.geometry))
                return reject("Trio actor-local eye overlay preparation failed.");
        }
    }
    TrioStereoPixels pixels;
    std::array<bgfx::TextureHandle,2> readbacks{bgfx::TextureHandle{bgfx::kInvalidHandle},bgfx::TextureHandle{bgfx::kInvalidHandle}};
    for(unsigned e=0;e<eye_count;++e)pixels[e].resize(std::size_t(width)*height);
    for(unsigned e=0;e<eye_count;++e)
    {
        readbacks[e]=bgfx::createTexture2D(width,height,false,1,bgfx::TextureFormat::RGBA8,
            BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
        if(!bgfx::isValid(readbacks[e]))
        {
            for(auto h:readbacks)if(bgfx::isValid(h))bgfx::destroy(h);
            return reject("Trio readback target unavailable.");
        }
    }
    trio_capture_active_=true;
    ResetEyeOverlaySubmissionFailure();
    // Static shadow producer may reset the global order; install the complete
    // exclusive plan after it, before any actor depth/color submissions.
    bool shadow_ok=true;
    try{SubmitStaticSceneShadow();}
    catch(const std::exception& ex){error=ex.what();shadow_ok=false;}
    actor_shadow_active_=false;peer_shadow_active_=false;
    const auto mono_order=fate::npr::BuildTrioMonoPassOrder(caps->limits.maxViews);
    const auto stereo_order=fate::npr::BuildTrioStereoPassOrder(caps->limits.maxViews);
    const auto view_count=stereo?stereo_order.count:mono_order.count;
    bgfx::setViewOrder(0,view_count,stereo?stereo_order.ids.data():mono_order.ids.data());
    const auto depth_view=[&](unsigned e,unsigned i){return stereo?fate::npr::trio_stereo_depth[e][i]:fate::npr::trio_mono_depth[i];};
    const auto color_view=[&](unsigned e){return stereo?fate::npr::trio_stereo_color[e]:fate::npr::trio_mono_color;};
    const auto read_view=[&](unsigned e){return stereo?fate::npr::trio_stereo_readback[e]:fate::npr::trio_mono_readback;};
    const auto setup=[&](bgfx::ViewId view,SceneViewportTarget& target,bool color){
        bgfx::setViewMode(view,bgfx::ViewMode::Sequential);
        bgfx::setViewFrameBuffer(view,target.Framebuffer());
        bgfx::setViewRect(view,0,0,width,height);
        bgfx::setViewClear(view,color?(BGFX_CLEAR_COLOR|BGFX_CLEAR_DEPTH|BGFX_CLEAR_STENCIL):BGFX_CLEAR_DEPTH,
            scene_clear_color,1.F,0);
        bgfx::touch(view);
    };
    bool ok=shadow_ok&&(!scene_shadow_style_||scene_shadow_active_);
    try
    {
        for(unsigned e=0;e<eye_count&&ok;++e)
        {
            camera_=eyes[e];
            // Independent hard maps per eye; only immutable center-geometry
            // pointers survive across the two eye submissions.
            for(std::size_t i=0;i<context.actors.size();++i)
                context.actors[i].hard_depth=layers?(*hard_targets[e])[i].SampledDepth():bgfx::TextureHandle BGFX_INVALID_HANDLE;
            if(layers)for(unsigned i=0;i<context.actors.size();++i)
            {
                context.excluded_bangs_owner=context.actors[i].owner;
                setup(depth_view(e,i),(*hard_targets[e])[i],false);
                if(!Draw(depth_view(e,i),width,height,false,true,BGFX_INVALID_HANDLE,1.F,nullptr,false,nullptr,&context))
                {ok=false;break;}
            }
            if(ok)
            {
                context.excluded_bangs_owner=0;
                setup(color_view(e),*colors[e],true);
                ok=Draw(color_view(e),width,height,true,false,BGFX_INVALID_HANDLE,1.F,nullptr,false,nullptr,&context);
            }
        }
    }
    catch(const std::exception& ex){error=ex.what();ok=false;}
    camera_=center;
    // Both eye producers and copies are queued into ONE frame. Even a
    // partial failure must drain queued submissions before resetting views;
    // neither eye of a failed pair is published.
    for(unsigned e=0;e<eye_count;++e)
        bgfx::blit(read_view(e),{.handle=readbacks[e]},{.handle=colors[e]->Color()});
    bgfx::frame();
    std::array<std::uint32_t,2> ready{};
    for(unsigned e=0;e<eye_count;++e)ready[e]=bgfx::read({.handle=readbacks[e]},pixels[e].data());
    // Pinned bgfx read queues copy and returns submitFrame+2, including
    // UINT32_MAX at wrap. Keep both destinations and FBOs alive to completion.
    bool complete=false;
    while(!complete)
    {
        const auto frame=bgfx::frame();
        complete=true;
        for(unsigned e=0;e<eye_count;++e)complete&=fate::npr::TrioReadbackFrameReached(frame,ready[e]);
    }
    for(unsigned e=0;e<eye_count;++e)
    {
        bgfx::destroy(readbacks[e]);
        for(unsigned i=0;i<3;++i)bgfx::resetView(depth_view(e,i));
        bgfx::resetView(color_view(e));bgfx::resetView(read_view(e));
    }
    bgfx::setViewOrder(0,view_count,nullptr);
    trio_capture_active_=false;
    if(!ok||eye_overlay_submission_failed_)return reject("Trio draw failed; no partial raster published."+ (error.empty()?std::string{}:" "+error));
    // Clear alpha is opaque; a device-loss callback that leaves the
    // zero-initialized readback untouched must not look like a good raster.
    for(unsigned e=0;e<eye_count;++e)if(std::ranges::none_of(pixels[e],[](const auto& px){return px[3]==255;}))
        return reject("Trio readback did not contain both requested opaque target witnesses.");
    return pixels;
}

bool SceneRenderer::RejectOwnedTrioLegacy()
{
    if(!owned_trio_mode_)return false;
    owned_trio_failed_=true;owned_trio_batch_ready_=false;
    return true;
}
bool SceneRenderer::FreezeOwnedTrioMutation(bool camera_only)
{
    if((owned_trio_technical_grade_source_||owned_trio_reviewed_binding_||owned_local_draft_binding_)&&!camera_only)return RejectOwnedTrioLegacy();
    if(!owned_trio_mode_||(!owned_trio_attempted_&&!owned_trio_failed_))return false;
    return RejectOwnedTrioLegacy();
}

bool SceneRenderer::InitializeOwnedTrioViewport(const SceneGeometry& geometry,std::uint32_t completed_frame)
{
    if(scene_registration_||scene_renderer_registrations||trio_exclusive_owner)return false;
    trio_exclusive_owner=this;owned_trio_mode_=true;
    owned_trio_last_frame_=completed_frame;current_frame_=completed_frame;
    return Initialize(geometry,false);
}
bool SceneRenderer::InitializeOwnedTrioSupersampleTaggedDiagnosticViewport(
    const SceneGeometry& geometry,std::uint32_t completed_frame,std::string& error)
{
    error.clear();
    if(scene_registration_||owned_trio_mode_||scene_renderer_registrations||trio_exclusive_owner||
        bgfx::getRendererType()!=bgfx::RendererType::Vulkan){
        error="Strict tagged 2x requires fresh exclusive dry Vulkan renderer.";return false;}
    owned_trio_supersample_mode_=owned_trio_supersample_tagged_diagnostic_=true;
    if(!InitializeOwnedTrioViewport(geometry,completed_frame)){
        owned_trio_failed_=true;error="Strict tagged 2x actual dry geometry initialization failed.";return false;}
    if(!bgfx::isValid(scene_resolve_program_)||!bgfx::isValid(scene_resolve_sampler_)||!bgfx::isValid(scene_resolve_size_)){
        owned_trio_failed_=true;error="Strict tagged 2x resolve resources unavailable.";return false;}
    return true;
}
namespace
{
using Physical=NativeActorPhysicalPresentation;
struct OrderedPhysicalRows
{
    std::array<const Physical::SealedOwner*,4> owner{};
    std::array<const Physical::ActorPresentation*,4> actor{};
};
bool Digest64(std::string_view value)
{
    return value.size()==64&&std::ranges::all_of(value,[](unsigned char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});
}
bool ValidPhysicalMeasurement(const NativeJoltGarment::StepResult& s,float mapped)
{
    // Existing actual CPU physical fixture gates, applied to both retained
    // exposure and latest live step. No fabricated contact/cage metrics.
    return std::isfinite(s.pin_error)&&s.pin_error>=0.F&&s.pin_error<.002F&&
        std::isfinite(s.max_edge_strain)&&s.max_edge_strain>=0.F&&s.max_edge_strain<.5F&&
        std::isfinite(mapped)&&mapped>=0.F&&mapped<.5F&&
        std::isfinite(s.min_capsule_clearance)&&s.min_capsule_clearance>-.04F&&
        std::isfinite(s.max_displacement)&&s.max_displacement>=0.F&&s.max_displacement<.5F;
}
std::optional<OrderedPhysicalRows> ValidatePhysicalRows(const Physical& snapshot,unsigned count)
{
    if(count<1||count>4||!snapshot.owners||snapshot.owners->actors.size()!=count||snapshot.actors.size()!=count||!snapshot.tick||
        !Digest64(snapshot.owners->scene_runtime_sha256)||!Digest64(snapshot.owners->recipe_sha256)||
        snapshot.tick>std::numeric_limits<std::uint64_t>::max()/2)return std::nullopt;
    OrderedPhysicalRows ordered;
    unsigned next=1;
    std::string_view previous;
    const auto finite=[](float x){return std::isfinite(x)&&std::abs(x)<=128.F;};
    const auto id_ok=[](std::string_view id){
        return !id.empty()&&id.size()<=64&&std::ranges::all_of(id,[](unsigned char c){
            return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';});};
    for(const auto& owner:snapshot.owners->actors)
    {
        if(!id_ok(owner.id)||(!previous.empty()&&previous>=owner.id)||!owner.asset||!owner.locomotion||
            !Digest64(owner.runtime_sha256)||!Digest64(owner.material_sha256)||
            (!owner.identity_sha256.empty()&&!Digest64(owner.identity_sha256))||
            !CharacterGpu::SupportsOwnedPhysicalGarment(*owner.asset))return std::nullopt;
        previous=owner.id;
        const unsigned slot=owner.id=="primary"?0U:next++;
        if(slot>=count||ordered.owner[slot])return std::nullopt;
        const auto& g=owner.asset->garment_contacts.front();
        if(owner.garment_contact!=0||owner.garment_stream!=g.stream||
            owner.garment_vertex_count!=owner.asset->vertex_streams[g.stream].size())return std::nullopt;
        const auto* row=snapshot.Find(owner.id);
        if(!row||!row->raw_cloth||!row->cloth_driver_pose||!row->face||
            row->pose.size()!=owner.asset->bind_world.size()||row->cloth_driver_pose->size()!=row->pose.size()||
            row->raw_cloth->size()!=owner.garment_vertex_count||!row->exposure_tick||row->exposure_tick>snapshot.tick||
            row->cloth_steps_at_exposure!=row->exposure_tick*2||row->live_cloth_steps!=snapshot.tick*2||
            row->receipt.published!=(row->exposure_tick==snapshot.tick)||
            !std::ranges::all_of(row->receipt.origin,finite)||!std::isfinite(row->receipt.yaw)||std::abs(row->receipt.yaw)>32.F||
            !std::isfinite(row->receipt.speed)||row->receipt.speed<0.F||
            !std::ranges::all_of(row->pose,[&](const auto& m){return std::ranges::all_of(m,finite);})||
            !std::ranges::all_of(*row->cloth_driver_pose,[&](const auto& m){return std::ranges::all_of(m,finite);})||
            !std::ranges::all_of(*row->raw_cloth,[](const auto& p){return std::ranges::all_of(p,[](float x){return std::isfinite(x)&&std::abs(x)<100.F;});})||
            !ValidPhysicalMeasurement(row->cloth_step_at_exposure,row->mapped_strain_at_exposure)||
            !ValidPhysicalMeasurement(row->live_cloth_step,row->live_mapped_strain))return std::nullopt;
        ordered.owner[slot]=&owner;ordered.actor[slot]=row;
    }
    for(unsigned i=0;i<count;++i)
    {
        if(!ordered.owner[i]||!ordered.actor[i])return std::nullopt;
        for(unsigned j=0;j<i;++j)
            if(ordered.actor[i]==ordered.actor[j]||ordered.actor[i]->raw_cloth.get()==ordered.actor[j]->raw_cloth.get()||
                ordered.actor[i]->cloth_driver_pose.get()==ordered.actor[j]->cloth_driver_pose.get())return std::nullopt;
    }
    return ordered;
}
}

bool SceneRenderer::InitializeOwnedTrioPhysicalViewport(const SceneGeometry& geometry,std::uint32_t completed_frame)
{
    if(!InitializeOwnedTrioViewport(geometry,completed_frame))return false;
    owned_trio_physical_mode_=true;return true;
}
bool SceneRenderer::BindOwnedTrioPhysicalActors(std::shared_ptr<const NativeActorPhysicalPresentation> snapshot,std::string& error)
{
    if(OwnsCompleteScene()){RejectOwnedTrioLegacy();error="Complete scene forbids actor-only bind.";return false;}
    return BindOwnedTrioPhysicalActorsImpl(std::move(snapshot),error);
}
bool SceneRenderer::BindOwnedTrioPhysicalActorsImpl(std::shared_ptr<const NativeActorPhysicalPresentation> snapshot,std::string& error)
{
    error.clear();
    const auto fail=[&](std::string why){error=std::move(why);owned_trio_physical_poisoned_=owned_trio_failed_=true;return false;};
    if(!owned_trio_physical_mode_)return false;
    if(!snapshot||owned_trio_physical_bound_||draw_character_||std::ranges::any_of(owned_trio_peers_,[](const auto& p){return bool(p);})||
        owned_trio_attempted_||owned_trio_failed_||owned_trio_physical_poisoned_)
        return fail("Physical trio requires fresh owned renderer and complete immutable cohort.");
    try
    {
        const unsigned count=owned_bounded_count_?owned_bounded_count_:3U;
        const auto rows=ValidatePhysicalRows(*snapshot,count);
        if(!rows)return fail("Physical trio signed cohort/cloth preflight failed.");
        if(owned_bounded_tagged_physical_mode_){
            // Binding already verifies the actual assigned source roles and
            // ranks. Retain exact sealed immutable asset pointers for the
            // same tagged raster core as the separate dry diagnostic.
            for(unsigned i=0;i<count;++i){
                const auto& asset=rows->owner[i]->asset;
                if(!asset||std::ranges::any_of(asset->primitives,[](const auto& p){return !p.camera_morphs.empty();})||
                    std::ranges::any_of(asset->materials,[](const auto& m){return m.camera_correction.has_value();}))
                    return fail("Bounded tagged physical authored camera geometry unsupported.");
                owned_tagged_assets_[i]=asset;
            }
        }
        std::array<std::unique_ptr<CharacterGpu>,3> pending;
        std::array<std::string,3> ids;
        for(unsigned i=0;i+1<count;++i)
        {
            pending[i]=std::make_unique<CharacterGpu>();
            if(!pending[i]->Initialize(*rows->owner[i+1]->asset))return fail("Physical peer GPU initialization failed.");
            ids[i]=rows->owner[i+1]->id;
        }
        if(owned_bounded_count_){
            if(!owned_local_draft_binding_&&!owned_trio_reviewed_binding_)return fail("Bounded immutable slot source missing.");
            const auto& slots=owned_local_draft_binding_?owned_local_draft_binding_->slots:owned_trio_reviewed_binding_->BoundedSlotIds();
            if(slots.size()!=count)return fail("Bounded immutable slot count mismatch.");
            for(unsigned i=0;i<count;++i)if(rows->owner[i]->id!=slots[i])return fail("Bounded immutable slot identity mismatch.");
        }
        // Primary is an existing nonmovable GPU owner; on failure retire the
        // whole fresh physical renderer. No prior committed front exists.
        if(!character_.Initialize(*rows->owner[0]->asset))return fail("Physical primary GPU initialization failed.");
        if(owned_bounded_count_){
            const auto unsupported=[&](const CharacterGpu& g){
                return g.HasAuthoredCameraMorph()||(owned_bounded_tagged_physical_mode_?
                    (!g.HasFaceLayers()||!g.HasEyeOverlayStacks()):(g.HasFaceLayers()||g.HasEyeOverlayStacks()));
            };
            if(unsupported(character_)||std::ranges::any_of(pending,[&](const auto& g){return g&&unsupported(*g);}))
                return fail("Bounded renderer actual tagged/ranked state differs from selected route or authored camera geometry unsupported.");
        }
        draw_character_=true;character_represents_player_=true;
        owned_trio_peers_=std::move(pending);owned_trio_ids_=std::move(ids);
        owned_trio_physical_bound_=std::move(snapshot);
        return true;
    }
    catch(const std::exception& ex){return fail(ex.what());}
}

bool SceneRenderer::PublishOwnedTrioPhysicalPresentation(std::shared_ptr<const NativeActorPhysicalPresentation> snapshot,std::string& error)
{
    if(OwnsCompleteScene()){RejectOwnedTrioLegacy();error="Complete scene forbids actor-only publication.";return false;}
    return PublishOwnedTrioPhysicalPresentationImpl(std::move(snapshot),error);
}
bool SceneRenderer::PublishOwnedTrioPhysicalPresentationImpl(std::shared_ptr<const NativeActorPhysicalPresentation> snapshot,std::string& error)
{
    error.clear();
    const auto fail=[&](std::string why){error=std::move(why);owned_trio_physical_poisoned_=owned_trio_failed_=true;
        owned_trio_batch_ready_=false;owned_trio_physical_prepared_.reset();owned_bounded_physical_prepared_.reset();return false;};
    if(!owned_trio_physical_mode_)return false;
    if(!snapshot||!owned_trio_physical_bound_||owned_trio_physical_poisoned_||owned_trio_attempted_||
        owned_trio_failed_||owned_trio_batch_ready_||!draw_character_||
        snapshot->owners!=owned_trio_physical_bound_->owners||
        snapshot->actor_snapshot_revision!=owned_trio_physical_bound_->actor_snapshot_revision)
        return fail("Physical trio requires same sealed cohort and exactly one complete immutable batch; reinitialize on failure.");
    try
    {
        const unsigned count=owned_bounded_count_?owned_bounded_count_:3U;
        const auto rows=ValidatePhysicalRows(*snapshot,count);
        const auto& previous=owned_trio_physical_latest_?owned_trio_physical_latest_:owned_trio_physical_bound_;
        if(!rows||snapshot->tick<previous->tick||(snapshot->tick==previous->tick&&snapshot!=previous))
            return fail("Physical trio stale or inconsistent immutable CPU epoch.");
        const std::array<CharacterGpu*,4> actors{&character_,owned_trio_peers_[0].get(),owned_trio_peers_[1].get(),owned_trio_peers_[2].get()};
        const std::array<std::string_view,4> ids{"primary",owned_trio_ids_[0],owned_trio_ids_[1],owned_trio_ids_[2]};
        std::array<std::vector<CharacterExpressionAmount>,4> expressions;
        // All role/source/held-epoch/mapped-stream/active-expression checks
        // complete before mutating any resident geometry.
        for(unsigned i=0;i<count;++i)
        {
            const auto& row=*rows->actor[i];const auto* old=previous->Find(ids[i]);
            if(!old||!actors[i]||rows->owner[i]->id!=ids[i]||actors[i]->asset_!=rows->owner[i]->asset.get()||
                row.exposure_tick<old->exposure_tick||
                (row.exposure_tick==old->exposure_tick&&
                    (row.raw_cloth!=old->raw_cloth||row.cloth_driver_pose!=old->cloth_driver_pose||row.face!=old->face))||
                (row.exposure_tick>old->exposure_tick&&
                    (row.raw_cloth==old->raw_cloth||row.cloth_driver_pose==old->cloth_driver_pose)))
                return fail("Physical trio wrong source or stale/foreign held exposure.");
            expressions[i].reserve(row.face->size());
            for(const auto& e:*row.face)expressions[i].push_back({e.id,e.weight});
            if(!actors[i]->CanPublishOwnedPhysicalGarment(*row.raw_cloth,expressions[i]))
                return fail("Physical trio invalid mapped stream or expression ownership.");
        }
        auto evidence=owned_bounded_count_?std::shared_ptr<OwnedTrioPhysicalEvidence>{}:std::make_shared<OwnedTrioPhysicalEvidence>();
        auto bounded=owned_bounded_count_?std::make_shared<OwnedBoundedPhysicalEvidence>():std::shared_ptr<OwnedBoundedPhysicalEvidence>{};
        if(evidence)evidence->source=snapshot;
        if(bounded){bounded->source=snapshot;bounded->ids.resize(count);bounded->exposure_ticks.resize(count);
            bounded->garment.resize(count);bounded->peer_body.resize(count*(count-1));}
        std::array<ActorDrawContext,4> prepared{};
        for(unsigned i=0;i<count;++i)
        {
            const auto& row=*rows->actor[i];auto* actor=actors[i];
            // Existing real mapped cloth publication, followed by existing
            // corrected persistent skin/garment upload. No Jolt step here.
            if(!actor->SetGarmentSimulation(0,*row.raw_cloth)||
                !actor->UpdatePoseExpression(row.pose,expressions[i],!row.receipt.published,false,false))
                return fail("Physical trio actual corrected geometry upload failed.");
            const auto pose=actor->SnapshotPublishedPose();
            const auto measured=actor->MeasureOwnedPhysicalGarment(*row.raw_cloth);
            if(!pose||!std::ranges::equal(*pose,row.pose)||!measured)
                return fail("Physical trio actual own signed/full-body garment clearance or pose witness failed.");
            if(bounded){bounded->ids[i]=ids[i];bounded->exposure_ticks[i]=row.exposure_tick;bounded->garment[i]=*measured;}
            else{evidence->ids[i]=ids[i];evidence->exposure_ticks[i]=row.exposure_tick;evidence->garment[i]=*measured;}
            prepared[i]={actor,row.receipt.origin,row.receipt.yaw,i+1,true,nullptr,BGFX_INVALID_HANDLE};
        }
        unsigned n=0;
        for(unsigned i=0;i<count;++i)for(unsigned j=0;j<count;++j)if(i!=j)
        {
            const auto pairs=actors[i]->MeasurePeerGarmentContacts(*actors[j],prepared[i].position,prepared[i].yaw,
                prepared[j].position,prepared[j].yaw);
            if(!pairs||pairs->size()!=1||pairs->front().garment||pairs->front().peer_body||
                !pairs->front().body_triangles||pairs->front().pairs)
                return fail("Physical trio actual directed peer garment/body clearance failed.");
            if(bounded)bounded->peer_body[n++]=pairs->front();else evidence->peer_body[n++]=pairs->front();
        }
        character_position_=prepared[0].position;character_yaw_=prepared[0].yaw;
        if(bounded)owned_bounded_batch_=prepared;
        else std::copy_n(prepared.begin(),3,owned_trio_batch_.begin());
        owned_trio_batch_ready_=true;owned_bounded_physical_prepared_=std::move(bounded);
        owned_trio_physical_latest_=std::move(snapshot);owned_trio_physical_prepared_=std::move(evidence);
        return true;
    }
    catch(const std::exception& ex){return fail(ex.what());}
}

namespace
{
std::optional<std::vector<DoorPose>> TechnicalSceneDoorPoses(const NativeCpuScenePresentation& scene)
{
    if(!scene.tick||!scene.actors||scene.actors->tick!=scene.tick||!scene.actors->owners||!scene.world||
        scene.local_draft_owner||!scene.technical_owner||!scene.technical_owner->geometry||!scene.technical_owner->initial_world)return std::nullopt;
    const auto& initial=*scene.technical_owner->initial_world;
    const auto& table=*scene.world;
    if(initial.recipe_sha256!=scene.actors->owners->recipe_sha256||
        initial.scene_runtime_sha256!=scene.actors->owners->scene_runtime_sha256||
        table.recipe_sha256!=initial.recipe_sha256||table.scene_runtime_sha256!=initial.scene_runtime_sha256||
        table.recipe_id!=initial.recipe_id||table.rust_version!=initial.rust_version||
        table.doors.size()!=initial.doors.size()||table.triggers.size()!=initial.triggers.size()||
        table.doors.size()>64||table.triggers.size()>64)return std::nullopt;
    const auto bounded=[](const auto& v){return std::ranges::all_of(v,[](float x){return std::isfinite(x)&&std::abs(x)<=128.F;});};
    std::array<bool,128> recipe_rows{};
    std::vector<DoorPose> doors;doors.reserve(table.doors.size());
    for(std::size_t i=0;i<table.doors.size();++i)
    {
        const auto& d=table.doors[i];const auto& old=initial.doors[i];
        if(d.recipe_index>=recipe_rows.size()||recipe_rows[d.recipe_index]||d.door_index!=i||
            d.recipe_index!=old.recipe_index||d.door_index!=old.door_index||d.id!=old.id||d.hinge!=old.hinge||
            d.locked!=old.locked||!d.enabled||!d.has_collision||!d.has_trigger||(d.locked&&d.open)||
            !bounded(d.hinge)||!bounded(d.center)||!std::isfinite(d.yaw))return std::nullopt;
        recipe_rows[d.recipe_index]=true;
        const auto pose=PoseFromDoorHinge(d.hinge,d.open);
        if(pose.center!=d.center||pose.yaw!=d.yaw)return std::nullopt;
        doors.push_back(pose);
    }
    for(std::size_t i=0;i<table.triggers.size();++i)
    {
        const auto& t=table.triggers[i];const auto& old=initial.triggers[i];
        if(t.recipe_index>=recipe_rows.size()||recipe_rows[t.recipe_index]||t.recipe_index!=old.recipe_index||
            t.id.empty()||t.id!=old.id||t.enter_door!=old.enter_door||t.leave_door!=old.leave_door||
            t.center!=old.center||t.half_extents!=old.half_extents||t.enabled!=old.enabled||
            !t.has_bounds||(!t.enabled&&t.occupied)||!bounded(t.center)||!bounded(t.half_extents)||
            std::ranges::any_of(t.half_extents,[](float x){return x<=0.F;}))return std::nullopt;
        recipe_rows[t.recipe_index]=true;
    }
    const auto n=table.doors.size()+table.triggers.size();
    for(std::size_t i=0;i<recipe_rows.size();++i)if(recipe_rows[i]!=(i<n))return std::nullopt;
    return doors;
}
}

bool SceneRenderer::InitializeOwnedTrioTechnicalSceneViewport(std::shared_ptr<const NativeCpuScenePresentation> snapshot,
    std::uint32_t completed_frame,std::string& error)
{
    error.clear();
    if(scene_registration_||owned_trio_mode_){error="Technical scene requires a fresh renderer.";return false;}
    try
    {
        if(!snapshot||!TechnicalSceneDoorPoses(*snapshot))
        {error="Technical scene requires complete scheduler-issued world and geometry.";return false;}
        if(!InitializeOwnedTrioPhysicalViewport(*snapshot->technical_owner->geometry,completed_frame))
        {error="Technical scene actual geometry/renderer initialization failed.";return false;}
        owned_trio_technical_scene_mode_=true;
        if(!snapshot->world->doors.empty()&&!EnsureBoxMesh())
        {error="Technical scene actual Door geometry initialization failed.";owned_trio_physical_poisoned_=true;return false;}
        if(!BindOwnedTrioPhysicalActorsImpl(snapshot->actors,error))return false;
        owned_trio_technical_bound_=std::move(snapshot);
        return true;
    }
    catch(const std::exception& ex){error=ex.what();owned_trio_physical_poisoned_=true;return false;}
}

bool SceneRenderer::PublishOwnedTrioTechnicalScene(std::shared_ptr<const NativeCpuScenePresentation> snapshot,std::string& error)
{
    if(owned_trio_technical_grade_source_||owned_trio_reviewed_binding_){RejectOwnedTrioLegacy();error="Complete grade requires matching combined style publication.";return false;}
    return PublishOwnedTrioTechnicalSceneImpl(std::move(snapshot),error);
}
bool SceneRenderer::PublishOwnedTrioTechnicalSceneImpl(std::shared_ptr<const NativeCpuScenePresentation> snapshot,std::string& error)
{
    error.clear();
    const auto fail=[&](std::string why){error=std::move(why);owned_trio_physical_poisoned_=owned_trio_failed_=true;
        owned_trio_batch_ready_=false;owned_trio_physical_prepared_.reset();owned_trio_technical_prepared_.reset();return false;};
    if(!owned_trio_technical_scene_mode_)return false;
    if(!snapshot||!owned_trio_technical_bound_||snapshot->technical_owner!=owned_trio_technical_bound_->technical_owner||
        owned_trio_physical_poisoned_||owned_trio_attempted_||owned_trio_failed_||owned_trio_batch_ready_)
        return fail("Technical scene stale/foreign epoch or incomplete frame.");
    try
    {
        const auto& prior=owned_trio_technical_latest_?owned_trio_technical_latest_:owned_trio_technical_bound_;
        if(snapshot->tick<prior->tick||(snapshot->tick==prior->tick&&snapshot!=prior))
            return fail("Technical scene stale or inconsistent tick.");
        // All world layout/poses prepared before mutating any resident actor.
        auto poses=TechnicalSceneDoorPoses(*snapshot);
        if(!poses||(!poses->empty()&&!bgfx::isValid(box_vertices_)))
            return fail("Technical scene invalid or unavailable Door layout.");
        if(!PublishOwnedTrioPhysicalPresentationImpl(snapshot->actors,error))
            return fail(error);
        // Vector swap and shared_ptr assignments cannot allocate or fail.
        doors_.swap(*poses);
        owned_trio_technical_latest_=snapshot;
        owned_trio_technical_prepared_=std::move(snapshot);
        return true;
    }
    catch(const std::exception& ex){return fail(ex.what());}
}

bool SceneRenderer::EnableOwnedDynamicWorldShadows(std::string& error)
{
    using P=NativeReviewedInspectionBinding::Policy;
    const auto reviewed=owned_trio_reviewed_binding_&&
        (owned_trio_reviewed_binding_->BoundPolicy()==P::InteractiveBasicDoorGradeOnly2xStaticWorldShadows||
         owned_trio_reviewed_binding_->BoundPolicy()==P::InteractiveBasicDoorGradeOnly2xWorldAndActorShadows);
    const auto technical=owned_trio_technical_scene_mode_&&owned_trio_technical_grade_source_;
    if(!owned_trio_mode_||!owned_trio_physical_mode_||!owned_trio_static_shadow_mode_||(!reviewed&&!technical)||
        owned_trio_attempted_||owned_trio_failed_||owned_trio_physical_poisoned_||owned_trio_front_receipt_||
        owned_trio_batch_ready_||owned_trio_window_enabled_||owned_dynamic_shadow_layout_||
        !scene_shadow_bounds_||!bgfx::isValid(box_vertices_)){
        error="Dynamic world shadows require a fresh unsigned complete-scene shadow renderer.";return false;
    }
    try{
        const auto& bound=reviewed?owned_trio_reviewed_binding_->Bound():owned_trio_technical_bound_;
        if(!bound||!bound->world){error="Dynamic world shadow authoritative layout unavailable.";return false;}
        auto layout=NativeDynamicWorldShadowLayout::Build(*bound->world,*scene_shadow_bounds_);
        if(!layout){error="Dynamic world shadow invalid named opaque Door participants or conservative fit.";return false;}
        owned_dynamic_shadow_layout_=std::move(layout);
        error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
bool SceneRenderer::InitializeOwnedTrioTechnicalGradeViewport(std::shared_ptr<const NativeCpuScenePresentation> snapshot,
    const NativeFidelityProfile& profile,std::uint32_t completed_frame,std::string& error)
{
    try{
        auto source=NativeOwnedFidelityGradeSource::Copy(profile,error);
        if(!source)return false;
        if(!source->Technical1xNoShadowCompatible()){
            error="Technical grade requires explicitly unsigned 1x/no-shadow catalog; selected Fidelity not admitted.";return false;}
        if(!InitializeOwnedTrioTechnicalSceneViewport(std::move(snapshot),completed_frame,error))return false;
        owned_trio_technical_grade_source_=std::move(source);return true;
    }catch(const std::exception& ex){error=ex.what();return false;}
}
bool SceneRenderer::InitializeOwnedTrioTechnicalStaticShadowViewport(std::shared_ptr<const NativeCpuScenePresentation> snapshot,
    const NativeFidelityProfile& profile,std::uint32_t completed_frame,std::string& error)
{
    try{
        auto source=NativeOwnedFidelityGradeSource::Copy(profile,error);
        if(!source)return false;
        if(!source->Technical1xStaticShadowCompatible()){
            error="Technical static shadow requires unsigned 1x catalog without actor cast; full Fidelity not admitted.";return false;}
        if(!InitializeOwnedTrioTechnicalSceneViewport(std::move(snapshot),completed_frame,error))return false;
        owned_trio_technical_grade_source_=std::move(source);
        owned_trio_static_shadow_mode_=true;
        if(!EnsureStaticSceneShadowResources()||!scene_shadow_bounds_){
            owned_trio_physical_poisoned_=true;error="Technical static scene-shadow resources or bounds unavailable.";return false;}
        return true;
    }catch(const std::exception& ex){error=ex.what();return false;}
}
bool SceneRenderer::InitializeOwnedTrioTechnicalActorCastViewport(std::shared_ptr<const NativeCpuScenePresentation> snapshot,
    const NativeFidelityProfile& profile,std::uint32_t completed_frame,std::string& error)
{
    return InitializeOwnedTrioTechnicalCasterImpl(std::move(snapshot),profile,completed_frame,error,false);
}
bool SceneRenderer::InitializeOwnedTrioTechnicalSupersampleViewport(std::shared_ptr<const NativeCpuScenePresentation> snapshot,
    const NativeFidelityProfile& profile,std::uint32_t completed_frame,std::string& error)
{
    return InitializeOwnedTrioTechnicalCasterImpl(std::move(snapshot),profile,completed_frame,error,true);
}
bool SceneRenderer::InitializeOwnedTrioTechnicalCasterImpl(std::shared_ptr<const NativeCpuScenePresentation> snapshot,
    const NativeFidelityProfile& profile,std::uint32_t completed_frame,std::string& error,bool supersample)
{
    try{
        auto source=NativeOwnedFidelityGradeSource::Copy(profile,error);
        if(!source||(supersample?!source->Technical2xActorCastCompatible():!source->Technical1xActorCastCompatible())){
            error=supersample?"Technical actor cast requires explicit unsigned 2x single-sample cast catalog; signed Fidelity not admitted.":
                "Technical actor cast requires explicit unsigned 1x cast catalog; signed Fidelity not admitted.";return false;}
        if(!snapshot||!snapshot->actors||!snapshot->actors->owners||
            std::ranges::any_of(snapshot->actors->owners->actors,[](const auto& a){
                return !a.asset||std::ranges::any_of(a.asset->primitives,[](const auto& p){return !p.camera_morphs.empty();});
            })){
            error="Technical actor cast rejects authored camera-dependent caster geometry.";return false;
        }
        if(!InitializeOwnedTrioTechnicalSceneViewport(std::move(snapshot),completed_frame,error))return false;
        owned_trio_technical_grade_source_=std::move(source);owned_trio_static_shadow_mode_=owned_trio_cast_mode_=true;
        owned_trio_supersample_mode_=supersample;
        if(supersample&&(!bgfx::isValid(scene_resolve_program_)||!bgfx::isValid(scene_resolve_sampler_)||!bgfx::isValid(scene_resolve_size_))){
            owned_trio_physical_poisoned_=true;error="Technical strict 2x resolve resources unavailable.";return false;}
        if(!EnsureStaticSceneShadowResources()||!scene_shadow_bounds_||!EnsureOwnedCasterResources()){
            owned_trio_physical_poisoned_=true;error="Technical three-caster resources unavailable.";return false;}
        return true;
    }catch(const std::exception& ex){error=ex.what();return false;}
}
void SceneRenderer::ApplyPreparedTechnicalGrade(const NativeOwnedFidelityGradePlan& plan) noexcept
{
    const auto& profile=plan.Source()->Profile();const auto& actor=plan.ActorGrade();const auto& scene=plan.SceneGrade();
    // Validated immutable complete grade; no legacy fallback or shader changes.
    profile_=&profile.ramp;anime_enabled_=true;outline_enabled_=profile.outlines;
    actor_outline_style_=profile.actor_outline;character_eye_detail_enabled_=profile.eye;
    character_hair_detail_enabled_=profile.hair;character_face_detail_enabled_=profile.face;
    light_direction_=scene.key;light_y_=scene.key[1];environment_tint_linear_=scene.environment_tint;sky_tint_linear_=scene.sky_tint;
    actor_light_direction_=actor.key;actor_light_space_=actor.space;actor_shadow_tint_linear_=actor.shadow_tint;face_key_=actor.face;
    if(owned_trio_static_shadow_mode_){
        scene_shadow_style_=(scene.shadows&&scene.shadows->strength>0.F)?scene.shadows:std::nullopt;
        scene_shadow_active_=actor_shadow_active_=peer_shadow_active_=false;owned_trio_cast_active_=false;
    }
    character_.SetExposure(actor.exposure);
    for(auto& peer:owned_trio_peers_)if(peer)peer->SetExposure(actor.exposure);
}
bool SceneRenderer::PublishOwnedTrioTechnicalGradedScene(std::shared_ptr<const NativeCpuScenePresentation> snapshot,
    NativeOwnedGradeSelection channel,std::string_view mood,std::string& error)
{
    error.clear();
    if(!owned_trio_technical_grade_source_||owned_trio_attempted_||owned_trio_failed_||owned_trio_batch_ready_||
        owned_trio_physical_poisoned_||!owned_trio_peers_[0]||!owned_trio_peers_[1]){
        if(owned_trio_mode_)RejectOwnedTrioLegacy();error="Technical grade requires fresh complete combined frame.";return false;}
    try{
        const auto prior=owned_trio_front_receipt_?owned_trio_front_receipt_->technical_grade:NativeOwnedFidelityGradePlan::Ptr{};
        auto plan=NativeOwnedFidelityGradePlan::Resolve(owned_trio_technical_grade_source_,channel,mood,prior,error);
        if(!plan){RejectOwnedTrioLegacy();return false;}
        if(!PublishOwnedTrioTechnicalSceneImpl(std::move(snapshot),error))return false;
        ApplyPreparedTechnicalGrade(*plan);
        owned_trio_technical_grade_prepared_=std::move(plan);return true;
    }catch(const std::exception& ex){RejectOwnedTrioLegacy();error=ex.what();return false;}
}

bool SceneRenderer::BindOwnedTrioPeers(std::span<const OwnedTrioPeerAsset> peers)
{
    if(!owned_trio_mode_||owned_bounded_count_||owned_trio_physical_mode_||!draw_character_||owned_trio_attempted_||owned_trio_failed_||
        owned_trio_batch_ready_||owned_trio_peers_[0]||owned_trio_peers_[1]||peers.size()!=2||
        !character_.asset_||!character_.asset_->garment_contacts.empty())return false;
    std::array<const OwnedTrioPeerAsset*,2> ordered{};
    const auto valid=[](std::string_view id){return !id.empty()&&id.size()<=64&&id!="primary"&&
        std::ranges::all_of(id,[](unsigned char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';});};
    for(const auto& peer:peers)
    {
        if(!valid(peer.id)||peer.owner_slot<2||peer.owner_slot>3||ordered[peer.owner_slot-2]||
            !peer.asset||!peer.asset->garment_contacts.empty())return false;
        ordered[peer.owner_slot-2]=&peer;
    }
    if(ordered[0]->id==ordered[1]->id)return false;
    std::array<std::unique_ptr<CharacterGpu>,3> pending;
    std::array<std::string,3> ids;
    for(unsigned i=0;i<2;++i)
    {
        pending[i]=std::make_unique<CharacterGpu>();
        if(!pending[i]->Initialize(*ordered[i]->asset))return false;
        ids[i]=ordered[i]->id;
    }
    owned_trio_peers_=std::move(pending);owned_trio_ids_=std::move(ids);
    return true;
}

bool SceneRenderer::PublishOwnedTrioPresentation(std::span<const OwnedTrioPose> poses,std::string& error)
{
    error.clear();
    const auto reject=[&](std::string_view why){error=why;owned_trio_batch_ready_=false;owned_trio_failed_=true;return false;};
    if(!owned_trio_mode_)return false;
    if(owned_bounded_count_){error="Bounded actors require distinct complete presentation.";return false;}
    if(owned_trio_physical_mode_)return reject("Physical trio requires immutable physical snapshot, not dry pose API.");
    if(owned_trio_attempted_||owned_trio_failed_||owned_trio_batch_ready_||!draw_character_||
        !owned_trio_peers_[0]||!owned_trio_peers_[1]||poses.size()!=3)
        return reject("Owned trio requires exactly one complete presentation batch per caller frame.");
    try
    {
    const std::array<CharacterGpu*,3> actors{&character_,owned_trio_peers_[0].get(),owned_trio_peers_[1].get()};
    const std::array<std::string_view,3> ids{"primary",owned_trio_ids_[0],owned_trio_ids_[1]};
    std::array<const OwnedTrioPose*,3> ordered{};
    const auto bounded=[](float x){return std::isfinite(x)&&std::abs(x)<=128.F;};
    // Complete metadata/shape validation precedes the first mutable GPU
    // pose update. Even if a later GPU update fails, the batch is unpublished.
    for(const auto& pose:poses)
    {
        if(pose.owner_slot<1||pose.owner_slot>3)return reject("Owned trio invalid owner slot.");
        const auto i=pose.owner_slot-1;
        if(ordered[i]||pose.id!=ids[i]||!actors[i]->asset_||
            pose.pose.size()!=actors[i]->asset_->bind_world.size()||
            !std::ranges::all_of(pose.position,bounded)||!std::isfinite(pose.yaw)||std::abs(pose.yaw)>32.F||
            !std::ranges::all_of(pose.exposure,[](float x){return std::isfinite(x)&&x>=0.F&&x<=2.F;})||
            !std::ranges::all_of(pose.pose,[&](const auto& m){return std::ranges::all_of(m,bounded);})||
            !actors[i]->BuildExpressionMix(pose.expression))
            return reject("Owned trio invalid named pose, expression or transform.");
        ordered[i]=&pose;
    }
    std::array<ActorDrawContext,3> prepared{};
    for(unsigned i=0;i<3;++i)
    {
        const auto& pose=*ordered[i];auto* actor=actors[i];
        if(!actor->UpdatePoseExpression(pose.pose,pose.expression)||!actor->ReadyForTrioMonoDiagnostic())
            return reject("Owned trio actual GPU pose publication failed; no complete batch.");
        const auto published=actor->SnapshotPublishedPose();
        if(!published||!std::ranges::equal(*published,pose.pose))
            return reject("Owned trio published pose did not match the complete presentation.");
        actor->SetExposure(pose.exposure);
        prepared[i]={actor,pose.position,pose.yaw,i+1,pose.reveal,nullptr,BGFX_INVALID_HANDLE};
    }
    character_position_=prepared[0].position;character_yaw_=prepared[0].yaw;
    owned_trio_batch_=prepared;owned_trio_batch_ready_=true;
    return true;
    }
    catch(const std::exception& ex){return reject(ex.what());}
}

std::optional<SceneRenderer::OwnedTrioViewportReceipt> SceneRenderer::SubmitOwnedTrioViewport(
    std::uint16_t width,std::uint16_t height,std::string& error)
{
    error.clear();
    const auto reject=[&](std::string why)->std::optional<OwnedTrioViewportReceipt>{
        error=std::move(why);owned_trio_failed_=true;owned_trio_batch_ready_=false;return std::nullopt;};
    if(!owned_trio_mode_)return std::nullopt;
    if(owned_bounded_count_){error="Bounded route requires its distinct typed submission.";return std::nullopt;}
    if(owned_trio_technical_grade_source_&&!owned_trio_technical_grade_prepared_)
        return reject("Technical grade lacks complete immutable style plan.");
    if(owned_trio_technical_scene_mode_&&(!owned_trio_technical_prepared_||!owned_trio_physical_prepared_||
        owned_trio_technical_prepared_->actors!=owned_trio_physical_prepared_->source))
        return reject("Technical scene lacks complete paired world/actor preparation.");
    if(owned_trio_reviewed_binding_&&(!owned_trio_reviewed_prepared_||!owned_trio_physical_prepared_||
        owned_trio_reviewed_prepared_->Scene()->actors!=owned_trio_physical_prepared_->source))
        return reject("Reviewed inspection lacks complete same-frame world/actor/grade preparation.");
    if(owned_trio_physical_mode_&&(owned_trio_physical_poisoned_||!owned_trio_physical_prepared_))
        return reject("Physical trio geometry poisoned or no complete physical evidence.");
    if(owned_trio_attempted_||owned_trio_failed_)return reject("Owned trio frame already attempted or poisoned.");
    owned_trio_attempted_=true;
    const auto geometry_failure=[&](std::string why){
        if(owned_trio_physical_mode_)owned_trio_physical_poisoned_=true;
        return reject(std::move(why));};
    try
    {
    const auto caps=bgfx::getCaps();
    if(!owned_trio_batch_ready_||trio_exclusive_owner!=this||!caps||
        bgfx::getRendererType()!=bgfx::RendererType::Vulkan||!bgfx::isValid(program_)||
        !fate::npr::BuildOwnedTrioViewportPassOrder(caps->limits.maxViews).valid||!width||!height||
        width>caps->limits.maxTextureSize||height>caps->limits.maxTextureSize||std::uint64_t(width)*height>1280ULL*800||
        viewport_samples_!=1U||runtime_supersample_||(scene_shadow_style_&&!owned_trio_static_shadow_mode_)||motion_smear_||ribbon_size_||
        camera_.stereo||!camera_.follow||plain_character_presentation_)
        return reject("Owned trio unsupported route/control or incomplete presentation.");
    const bool doubled=owned_trio_supersample_mode_;
    const auto dimensions=doubled?fate::npr::OwnedTrioSupersampleRasterSize(width,height,caps->limits.maxTextureSize,viewport_samples_):
        fate::npr::OwnedTrioRasterSize{width,height,true};
    const bool tagged=owned_trio_supersample_tagged_diagnostic_;
    const bool tagged_scope=tagged&&!owned_trio_physical_mode_&&!OwnsCompleteScene()&&!owned_trio_technical_grade_source_&&
        !owned_trio_static_shadow_mode_&&!owned_trio_cast_mode_&&!scene_shadow_style_&&
        character_face_layers_enabled_&&character_transparency_enabled_;
    // This distinct reviewed partial policy retains the actual signed source's
    // 2x request, optionally retaining legacy immutable world shadows.
    // These source-bound policies are not technical geometry owners, dry
    // tagged routes, or signed full Fidelity admission.
    using ReviewedPolicy=NativeReviewedInspectionBinding::Policy;
    const bool reviewed_common=owned_trio_reviewed_binding_&&owned_trio_reviewed_prepared_&&
        owned_trio_physical_mode_&&!owned_trio_technical_scene_mode_&&!owned_trio_technical_grade_source_&&
        !owned_trio_window_enabled_&&
        !owned_trio_reviewed_binding_->Omitted().runtime_supersample&&!owned_trio_reviewed_binding_->Omitted().msaa;
    const bool reviewed_no_shadows=reviewed_common&&
        owned_trio_reviewed_binding_->BoundPolicy()==ReviewedPolicy::InteractiveBasicDoorGradeOnly2xNoShadows&&
        !owned_trio_static_shadow_mode_&&!owned_trio_cast_mode_&&!scene_shadow_style_&&
        owned_trio_reviewed_prepared_->Grade()->Source()->Technical2xNoShadowCompatible();
    const auto reviewed_style=reviewed_common?owned_trio_reviewed_prepared_->Grade()->SceneGrade().shadows:
        std::optional<NativeSceneShadowStyle>{};
    const auto reviewed_effective_style=reviewed_style&&reviewed_style->strength>0.F?reviewed_style:std::nullopt;
    const bool reviewed_static_world=reviewed_common&&
        owned_trio_reviewed_binding_->BoundPolicy()==ReviewedPolicy::InteractiveBasicDoorGradeOnly2xStaticWorldShadows&&
        owned_trio_static_shadow_mode_&&!owned_trio_cast_mode_&&!owned_trio_reviewed_binding_->Omitted().static_shadows&&
        scene_shadow_style_==reviewed_effective_style&&(!scene_shadow_style_||!scene_shadow_style_->actor_cast)&&
        owned_trio_reviewed_prepared_->Grade()->Source()->Technical2xStaticWorldShadowCompatible();
    const bool reviewed_world_actor=reviewed_common&&
        owned_trio_reviewed_binding_->BoundPolicy()==ReviewedPolicy::InteractiveBasicDoorGradeOnly2xWorldAndActorShadows&&
        owned_trio_static_shadow_mode_&&owned_trio_cast_mode_&&!owned_trio_reviewed_binding_->Omitted().static_shadows&&
        !owned_trio_reviewed_binding_->Omitted().actor_cast&&scene_shadow_style_==reviewed_effective_style&&
        owned_trio_reviewed_prepared_->Grade()->Source()->Technical2xWorldAndActorShadowCompatible();
    // Exact source validation is distinct from every unsigned Copy. A
    // privately minted verified binding+candidate carries original profile
    // ownership; no optional decoder linkage or mutable caller grade here.
    const bool reviewed_exact=reviewed_common&&owned_trio_reviewed_binding_->UsesExactSignedProfile()&&
        owned_trio_reviewed_binding_->BoundPolicy()==ReviewedPolicy::InteractiveBasicDoorExactSelectedClassic2xValidation&&
        owned_trio_static_shadow_mode_&&owned_trio_cast_mode_&&!owned_trio_reviewed_binding_->Omitted().static_shadows&&
        !owned_trio_reviewed_binding_->Omitted().actor_cast&&scene_shadow_style_==reviewed_effective_style&&
        scene_shadow_style_&&scene_shadow_style_->actor_cast&&
        profile_==&owned_trio_reviewed_prepared_->Grade()->Source()->Profile().ramp&&
        owned_trio_reviewed_prepared_->Grade()->Source()->ExactClassic2xValidationCompatible()&&
        outline_enabled_&&!character_eye_detail_enabled_&&!character_hair_detail_enabled_&&!character_face_detail_enabled_;
    const bool reviewed_supersample_scope=reviewed_no_shadows||reviewed_static_world||reviewed_world_actor||reviewed_exact;
    const bool technical_supersample_scope=owned_trio_technical_grade_prepared_&&
        owned_trio_technical_grade_prepared_->Source()->Technical2xActorCastCompatible();
    if(!dimensions.valid||(doubled&&((tagged?!tagged_scope:!(technical_supersample_scope||reviewed_supersample_scope))||
        !anime_enabled_||!fate::npr::BuildOwnedTrioSupersamplePassOrder(caps->limits.maxViews).valid)))
        return reject("Owned strict 2x unsupported dimensions/profile; no 1x fallback.");
    const auto raster_width=dimensions.width,raster_height=dimensions.height;
    const auto bounded=[](const auto& v,float limit){return std::ranges::all_of(v,[&](float x){return std::isfinite(x)&&std::abs(x)<=limit;});};
    if(!bounded(camera_.eye,128.F)||!bounded(camera_.target,128.F))return reject("Owned trio camera domain.");
    if(!bounded(light_direction_,1.F)||!bounded(actor_outline_style_.linear_ink,1.F)||
        !std::isfinite(actor_outline_style_.shadow_pixels)||!std::isfinite(actor_outline_style_.lit_pixels)||
        actor_outline_style_.shadow_pixels<0.F||actor_outline_style_.lit_pixels<0.F||
        actor_outline_style_.shadow_pixels>32.F||actor_outline_style_.lit_pixels>32.F||
        std::ranges::any_of(doors_,[&](const auto& d){return !bounded(d.center,128.F)||!std::isfinite(d.yaw)||std::abs(d.yaw)>32.F;}))
        return reject("Owned trio invalid world/outline control.");
    const std::array forward{camera_.target[0]-camera_.eye[0],camera_.target[1]-camera_.eye[1],camera_.target[2]-camera_.eye[2]};
    const auto distance=std::hypot(forward[0],forward[1],forward[2]);
    if(!std::isfinite(distance)||distance<.3F||distance>120.F||std::hypot(forward[0],forward[2])<1e-4F)
        return reject("Owned trio degenerate camera.");
    std::array<float,16> view{},projection{};
    ViewMatrices(raster_width,raster_height,true,view.data(),projection.data());
    if(!bounded(view,1e6F)||!bounded(projection,1e6F))return reject("Owned trio invalid view/projection.");
    TrioDrawContext context{owned_trio_batch_};
    std::array<CharacterGpu::CameraGeometryPlan,3> plans;
    std::array<CharacterGpu::CameraGeometry,3> geometry;
    for(unsigned i=0;i<3;++i)
    {
        auto& a=context.actors[i];
        if(!a.actor||!a.actor->ReadyForTrioMonoDiagnostic()||
            (a.actor->HasAuthoredCameraMorph()&&!character_camera_morph_enabled_)||
            std::hypot(a.position[0]-camera_.eye[0],a.position[1]-camera_.eye[1],a.position[2]-camera_.eye[2])>120.F)
            return geometry_failure("Owned trio invalid actor or disabled authored camera geometry.");
        if(tagged&&(!a.actor->HasFaceLayers()||a.actor->HasAuthoredCameraMorph()))
            return reject("Strict tagged 2x requires three actually tagged dry owners without authored camera morph.");
        plans[i]=a.actor->PlanCameraGeometry(a.position,a.yaw,camera_.eye,true);
        if(plans[i].Status()==CharacterGpu::CameraPlanStatus::Error)return geometry_failure("Owned trio camera geometry CPU plan failed.");
    }
    const bool layers=anime_enabled_&&character_face_layers_enabled_&&character_transparency_enabled_&&
        std::ranges::any_of(context.actors,[](const auto& a){return a.actor->HasFaceLayers();});
    // Scratch never aliases committed color. Resize only the idle candidate,
    // and never touch the published front on preparation/partial draw failure.
    const unsigned back=owned_trio_front_receipt_?1U-owned_trio_front_:0U;
    auto& target=owned_trio_colors_[back];
    if(!target.Resize(width,height,!doubled,1)||target.HasStencil()==doubled||!bgfx::isValid(target.Color()))
        return reject("Owned trio scratch color/stencil unavailable.");
    auto& raster=doubled?owned_trio_supersample_raster_:target;
    if(doubled&&(!raster.Resize(raster_width,raster_height,true,1)||!raster.HasStencil()))
        return reject("Owned strict 2x raster/stencil unavailable.");
    std::array<bgfx::FrameBufferHandle,10> fbs{};
    std::array<bgfx::TextureHandle,20> textures{};
    unsigned used=0,texture_count=0;
    OwnedTrioRasterWitness raster_witness; raster_witness.frame=owned_trio_last_frame_+1U;
    raster_witness.width=raster_width;raster_witness.height=raster_height;raster_witness.color=raster.Color();
    using Role=OwnedTrioAttachmentRole;
    const auto distinct=[&](SceneViewportTarget& t,bgfx::TextureHandle tex,Role role,std::uint16_t w,std::uint16_t h,bool stencil){
        if(used>=fbs.size()||!bgfx::isValid(t.Framebuffer())||!bgfx::isValid(tex))return false;
        for(unsigned i=0;i<used;++i)if(fbs[i].idx==t.Framebuffer().idx)return false;
        if(doubled){
            const auto c=t.Color(),d=t.DepthAttachment();
            const auto format=t.DepthFormat();
            if(texture_count+2>textures.size()||!bgfx::isValid(c)||!bgfx::isValid(d)||c.idx==d.idx||
                (tex.idx!=c.idx&&tex.idx!=d.idx)||t.ColorFormat()!=bgfx::TextureFormat::RGBA8||t.Width()!=w||t.Height()!=h||t.Samples()!=1||t.HasStencil()!=stencil||
                (stencil?(format!=bgfx::TextureFormat::D32FS8&&format!=bgfx::TextureFormat::D24S8):format!=bgfx::TextureFormat::D32F))
                return false;
            for(unsigned i=0;i<texture_count;++i)if(textures[i].idx==c.idx||textures[i].idx==d.idx)return false;
            textures[texture_count++]=c;textures[texture_count++]=d;
            raster_witness.attachments[raster_witness.count++]={role,t.Framebuffer().idx,c.idx,d.idx,w,h,t.ColorFormat(),format,t.Samples()};
        }else{
            for(unsigned i=0;i<texture_count;++i)if(textures[i].idx==tex.idx)return false;
            textures[texture_count++]=tex;
        }
        fbs[used++]=t.Framebuffer();return true;};
    if(owned_trio_front_receipt_&&!distinct(owned_trio_colors_[owned_trio_front_],owned_trio_front_receipt_->color,
        Role::Front,owned_trio_front_receipt_->width,owned_trio_front_receipt_->height,!doubled))
        return reject("Owned trio committed front resource unavailable.");
    if(!distinct(target,target.Color(),Role::LogicalScratch,width,height,!doubled))return reject("Owned trio aliased scratch target.");
    if(doubled&&!distinct(raster,raster.Color(),Role::Raster,raster_width,raster_height,true))
        return reject("Owned strict 2x raster attachment alias/format.");
    if(layers)for(unsigned i=0;i<3;++i)
    {
        auto& hard=owned_trio_depth_[i];
        const auto role=static_cast<Role>(static_cast<unsigned>(Role::Hard0)+i);
        if(!hard.Resize(raster_width,raster_height)||!distinct(hard,hard.SampledDepth(),role,raster_width,raster_height,false))
            return reject("Owned trio owner hard depth unavailable or aliased.");
        context.actors[i].hard_depth=hard.SampledDepth();
    }
    std::optional<StaticSceneShadowPlan> static_plan;
    std::optional<std::vector<NativeDynamicWorldShadowPose>> dynamic_key;
    if(owned_dynamic_shadow_layout_){
        const auto scene=owned_trio_reviewed_prepared_?owned_trio_reviewed_prepared_->Scene():owned_trio_technical_prepared_;
        if(!scene||!scene->world||!scene_shadow_style_||!owned_trio_static_shadow_mode_)
            return reject("Dynamic world shadows require complete authoritative shadow-enabled frame.");
        dynamic_key=owned_dynamic_shadow_layout_->Poses(*scene->world);
        if(!dynamic_key||dynamic_key->size()!=doors_.size())
            return reject("Dynamic world shadow invalid authoritative participant poses.");
        for(std::size_t i=0;i<doors_.size();++i)
            if((*dynamic_key)[i].center!=doors_[i].center||(*dynamic_key)[i].yaw!=doors_[i].yaw)
                return reject("Dynamic world shadow caster differs from actual visible Door pose.");
    }
    std::array<std::optional<OwnedCasterPlan>,3> caster_plans;
    if(owned_trio_static_shadow_mode_&&scene_shadow_style_){
        if((scene_shadow_style_->actor_cast&&!owned_trio_cast_mode_)||!distinct(scene_shadow_target_,scene_shadow_target_.SampledDepth(),Role::StaticShadow,2048,2048,false))
            return reject("Owned static shadow map missing or aliased.");
        if(scene_shadow_cached_direction_!=light_direction_||
            (owned_dynamic_shadow_layout_&&owned_dynamic_shadow_cached_!=dynamic_key)){
            static_plan=PrepareStaticSceneShadow();
            if(!static_plan)return reject("Owned static scene-shadow preparation failed.");
        }
    }
    if(owned_trio_cast_mode_&&scene_shadow_style_&&scene_shadow_style_->actor_cast){
        for(unsigned i=0;i<3;++i){
            if(!distinct(owned_caster_targets_[i],owned_caster_targets_[i].SampledDepth(),
                static_cast<Role>(static_cast<unsigned>(Role::Caster0)+i),512,512,false))
                return reject("Owned caster map unavailable or aliased.");
            const auto candidate=PrepareOwnedCaster(context.actors[i],i);
            if(!candidate)return geometry_failure("Owned caster invalid actual pose/bounds or unsupported authored camera morph.");
            if(owned_caster_cached_[i]!=candidate->key)caster_plans[i]=candidate;
        }
    }
    // Reserve the resolve stream first. Geometry allocation checks its
    // actual remaining transient bytes (layouts/alignment included) before
    // any bgfx submissions; failure consumes only this frame's scratch.
    std::optional<SceneFullscreenPlan> resolve_plan;
    if(doubled){resolve_plan=PrepareSceneResolve(raster.Color(),width,height);
        if(!resolve_plan)return reject("Owned strict 2x resolve transient budget unavailable.");}
    if(!CharacterGpu::MaterializeCameraGeometry(plans,geometry))
        return reject("Owned trio aggregate transient budget unavailable.");
    for(unsigned i=0;i<3;++i)
    {
        auto& a=context.actors[i];a.geometry=&geometry[i];
        if(!a.actor->CanOrderEyeOverlays(a.position,a.yaw,camera_.eye,forward,a.geometry))
            return geometry_failure("Owned trio actor-local eye rank preparation failed.");
    }
    // Allocate a private candidate ticket before queue: acknowledgement
    // never allocates and an aborted candidate is never exposed to the host.
    OwnedTrioWindowTicketPtr candidate_ticket;
    if(owned_trio_window_enabled_){
        if(doubled||!owned_trio_reviewed_prepared_||!owned_trio_reviewed_binding_)
            return reject("Reviewed 1x window requires exact reviewed scene candidate.");
        candidate_ticket=OwnedTrioWindowTicketPtr(new OwnedTrioWindowTicket(owned_trio_revision_+1,owned_trio_last_frame_+1U,width,height));
    }
    // Frame producer: no bgfx::frame/readTexture, no secondary scene route.
    // Even partial queue remains owned through explicit caller acknowledgement.
    owned_trio_queued_=true;
    eye_overlay_submission_failed_=false;
    const auto order=doubled?fate::npr::BuildOwnedTrioSupersamplePassOrder(caps->limits.maxViews):
        owned_trio_cast_mode_?fate::npr::BuildOwnedTrioCastPassOrder(caps->limits.maxViews):fate::npr::BuildOwnedTrioViewportPassOrder(caps->limits.maxViews);
    bgfx::setViewOrder(0,order.count,order.ids.data());
    const auto setup=[&](bgfx::ViewId id,SceneViewportTarget& t,bool color){
        bgfx::setViewMode(id,bgfx::ViewMode::Sequential);bgfx::setViewFrameBuffer(id,t.Framebuffer());
        bgfx::setViewRect(id,0,0,raster_width,raster_height);
        bgfx::setViewClear(id,color?(BGFX_CLEAR_COLOR|BGFX_CLEAR_DEPTH|BGFX_CLEAR_STENCIL):BGFX_CLEAR_DEPTH,scene_clear_color,1.F,0);
        bgfx::touch(id);
    };
    try
    {
        if(owned_trio_static_shadow_mode_&&scene_shadow_style_){
            if(static_plan){
                // A different light overwrites the one resident map. Its
                // previous cache identity is invalid even if this frame aborts.
                scene_shadow_cached_direction_.reset();
                if(owned_dynamic_shadow_layout_){
                    owned_dynamic_shadow_cached_.reset();owned_dynamic_shadow_pending_=std::move(dynamic_key);
                }
                owned_trio_static_shadow_pending_direction_=light_direction_;
                owned_trio_static_shadow_rebuilt_=true;
                QueueStaticSceneShadow(*static_plan);
            }
            scene_shadow_active_=true;
        }
        if(owned_trio_cast_mode_&&scene_shadow_style_&&scene_shadow_style_->actor_cast){
            for(unsigned i=0;i<3;++i)if(caster_plans[i]){
                owned_caster_cached_[i].reset();owned_caster_pending_[i]=caster_plans[i]->key;owned_caster_rebuilt_[i]=true;
                if(!QueueOwnedCaster(*caster_plans[i],i))return geometry_failure("Owned actual caster submission failed.");
            }
            owned_trio_cast_active_=true;
        }
        if(layers)for(unsigned i=0;i<3;++i)
        {
            const auto id=fate::npr::owned_trio_viewport_depth[i];
            context.excluded_bangs_owner=context.actors[i].owner;
            setup(id,owned_trio_depth_[i],false);
            if(!Draw(id,raster_width,raster_height,false,true,BGFX_INVALID_HANDLE,1.F,nullptr,false,nullptr,&context))
                return geometry_failure("Owned trio hard depth submission failed; prior front retained.");
        }
        context.excluded_bangs_owner=0;
        setup(viewport_view,raster,true);
        if(!Draw(viewport_view,raster_width,raster_height,true,false,BGFX_INVALID_HANDLE,doubled?2.F:1.F,nullptr,false,nullptr,&context)||eye_overlay_submission_failed_)
            return geometry_failure("Owned trio color submission failed; prior front retained.");
        if(doubled){
            owned_trio_resolve_queued_=true;
            QueueSceneResolve(raster.Color(),target.Framebuffer(),fate::npr::owned_trio_resolve,*resolve_plan);
        }
    }
    catch(const std::exception& ex){return geometry_failure(std::string("Owned trio draw failed: ")+ex.what());}
    owned_trio_pending_index_=back;
    owned_trio_pending_receipt_=OwnedTrioViewportReceipt{target.Color(),width,height,owned_trio_revision_+1,owned_trio_last_frame_+1U,
        owned_trio_physical_prepared_,owned_trio_technical_prepared_,owned_trio_technical_grade_prepared_};
    owned_trio_pending_receipt_->raster_width=raster_width;owned_trio_pending_receipt_->raster_height=raster_height;
    owned_trio_pending_receipt_->technical_supersample_active=doubled;
    owned_trio_pending_receipt_->technical_supersample_tagged_diagnostic=tagged;
    if(doubled)owned_trio_pending_raster_=raster_witness;
    if(owned_trio_technical_grade_prepared_)
        for(unsigned i=0;i<3;++i)owned_trio_pending_receipt_->technical_owner_exposure[i]=context.actors[i].actor->Exposure();
    if(owned_trio_reviewed_prepared_){
        owned_trio_pending_receipt_->reviewed_binding=owned_trio_reviewed_binding_;
        owned_trio_pending_receipt_->reviewed_inspection=owned_trio_reviewed_prepared_;
        for(unsigned i=0;i<3;++i)owned_trio_pending_receipt_->reviewed_owner_exposure[i]=context.actors[i].actor->Exposure();
    }
    if(owned_dynamic_shadow_layout_){
        auto& r=*owned_trio_pending_receipt_;
        r.dynamic_world_shadow_active=scene_shadow_active_;
        r.dynamic_world_shadow_door_count=doors_.size();
        r.dynamic_world_shadow_fit=owned_dynamic_shadow_layout_->Bounds();
    }
    if(owned_trio_static_shadow_mode_){
        auto& r=*owned_trio_pending_receipt_;
        r.technical_static_shadow_active=scene_shadow_active_;
        r.technical_static_shadow_rebuilt=owned_trio_static_shadow_rebuilt_;
        r.technical_static_shadow_depth=scene_shadow_target_.SampledDepth().idx;
        r.technical_static_shadow_build_count=static_shadow_builds_;
    }
    if(owned_trio_cast_mode_){
        auto& r=*owned_trio_pending_receipt_;r.technical_actor_cast_active=owned_trio_cast_active_;
        std::copy_n(owned_caster_rebuilt_.begin(),3,r.technical_actor_cast_rebuilt.begin());
        std::copy_n(owned_caster_builds_.begin(),3,r.technical_actor_cast_build_count.begin());
        for(unsigned i=0;i<3;++i)r.technical_actor_cast_depth[i]=owned_caster_targets_[i].SampledDepth().idx;
    }
    owned_trio_pending_window_ticket_=std::move(candidate_ticket);
    return owned_trio_pending_receipt_;
    }
    catch(const std::exception& ex){return geometry_failure(std::string("Owned trio preparation failed: ")+ex.what());}
}

bool SceneRenderer::InitializeOwnedBoundedTaggedDiagnosticViewport(const SceneGeometry& geometry,
    std::span<const OwnedBoundedTaggedAsset> assets,std::uint32_t completed_frame,std::string& error)
{
    error.clear();
    const auto fail=[&](std::string why){error=std::move(why);return false;};
    if(scene_registration_||owned_trio_mode_||assets.empty()||assets.size()>4)
        return fail("Bounded tagged diagnostic requires fresh exclusive renderer and 1..4 actual assets.");
    const auto* caps=bgfx::getCaps();
    if(!caps||bgfx::getRendererType()!=bgfx::RendererType::Vulkan||caps->limits.maxTextureSamplers<5||
        !fate::npr::BuildOwnedBoundedTaggedPassOrder(caps->limits.maxViews,assets.size()).valid)
        return fail("Bounded tagged actual backend view/sampler capacity unavailable.");
    try{
        std::array<const OwnedBoundedTaggedAsset*,4> ordered{};
        for(const auto& a:assets){
            if(!a.owner_slot||a.owner_slot>assets.size()||ordered[a.owner_slot-1]||!a.asset||
                a.id.empty()||a.id.size()>64||!std::ranges::all_of(a.id,[](unsigned char c){return
                    (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';})||
                !a.asset->garment_contacts.empty()||
                std::ranges::any_of(a.asset->primitives,[](const auto& p){return !p.camera_morphs.empty();})||
                std::ranges::any_of(a.asset->materials,[](const auto& m){return m.camera_correction.has_value();}))
                return fail("Bounded tagged invalid slot, garment or authored camera correction.");
            ordered[a.owner_slot-1]=&a;
        }
        if(ordered[0]->id!="primary")return fail("Bounded tagged slot1 must be actual primary.");
        for(unsigned i=1;i<assets.size();++i){
            if(ordered[i]->id=="primary"||(i>1&&ordered[i-1]->id>=ordered[i]->id))
                return fail("Bounded tagged stable peer ID order invalid.");
        }
        for(unsigned i=0;i<assets.size();++i){
            const auto& ms=ordered[i]->asset->materials;
            if(std::ranges::none_of(ms,[](const auto& m){return m.face_layer==FaceLayerRole::BangsOccluder;})||
                std::ranges::none_of(ms,[](const auto& m){return m.face_layer==FaceLayerRole::RevealLine;}))
                return fail("Bounded tagged requires both actual authored face roles on each active asset.");
        }
        if(!InitializeOwnedTrioViewport(geometry,completed_frame))return fail("Bounded tagged actual world initialization failed.");
        owned_bounded_count_=static_cast<unsigned>(assets.size());owned_bounded_tagged_mode_=true;
        for(unsigned i=0;i<assets.size();++i)owned_tagged_assets_[i]=ordered[i]->asset;
        for(unsigned i=1;i<assets.size();++i){
            owned_trio_peers_[i-1]=std::make_unique<CharacterGpu>();owned_trio_ids_[i-1]=ordered[i]->id;
            if(!owned_trio_peers_[i-1]->Initialize(*owned_tagged_assets_[i])||!owned_trio_peers_[i-1]->HasFaceLayers()||
                owned_trio_peers_[i-1]->HasAuthoredCameraMorph()){
                owned_trio_physical_poisoned_=true;return fail("Bounded tagged actual peer GPU roles missing.");
            }
        }
        if(!character_.Initialize(*owned_tagged_assets_[0])||!character_.HasFaceLayers()||character_.HasAuthoredCameraMorph()){
            owned_trio_physical_poisoned_=true;return fail("Bounded tagged actual primary GPU roles missing.");
        }
        draw_character_=true;character_represents_player_=true;return true;
    }catch(const std::exception& e){owned_trio_physical_poisoned_=true;return fail(e.what());}
}
bool SceneRenderer::PublishOwnedBoundedTaggedPresentation(std::span<const OwnedTrioPose> poses,std::string& error)
{
    error.clear();
    const auto reject=[&](std::string why,bool poison=false){
        error=std::move(why);owned_trio_batch_ready_=false;owned_trio_failed_=true;
        if(poison)owned_trio_physical_poisoned_=true;return false;
    };
    if(!owned_bounded_tagged_mode_||owned_bounded_tagged_physical_mode_){error="Dry bounded tagged route not initialized.";return false;}
    if(owned_trio_attempted_||owned_trio_failed_||owned_trio_physical_poisoned_||owned_trio_batch_ready_||
        !draw_character_||poses.size()!=owned_bounded_count_)return reject("Bounded tagged requires one complete active pose batch.");
    try{
        const std::array<CharacterGpu*,4> actors{&character_,owned_trio_peers_[0].get(),owned_trio_peers_[1].get(),owned_trio_peers_[2].get()};
        const std::array<std::string_view,4> ids{"primary",owned_trio_ids_[0],owned_trio_ids_[1],owned_trio_ids_[2]};
        std::array<const OwnedTrioPose*,4> ordered{};
        const auto bounded=[](float x){return std::isfinite(x)&&std::abs(x)<=128.F;};
        for(const auto& pose:poses){
            if(!pose.owner_slot||pose.owner_slot>owned_bounded_count_)return reject("Bounded tagged owner slot invalid.");
            const auto i=pose.owner_slot-1;
            if(ordered[i]||pose.id!=ids[i]||!actors[i]||actors[i]->asset_!=owned_tagged_assets_[i].get()||
                pose.pose.size()!=owned_tagged_assets_[i]->bind_world.size()||
                !std::ranges::all_of(pose.position,bounded)||!std::isfinite(pose.yaw)||std::abs(pose.yaw)>32.F||
                !std::ranges::all_of(pose.exposure,[](float x){return std::isfinite(x)&&x>=0.F&&x<=2.F;})||
                !std::ranges::all_of(pose.pose,[&](const auto& m){return std::ranges::all_of(m,bounded);})||
                !actors[i]->BuildExpressionMix(pose.expression))
                return reject("Bounded tagged invalid named pose, expression or transform.");
            ordered[i]=&pose;
        }
        std::array<ActorDrawContext,4> prepared{};
        for(unsigned i=0;i<owned_bounded_count_;++i){
            const auto& pose=*ordered[i];auto* actor=actors[i];
            if(!actor->UpdatePoseExpression(pose.pose,pose.expression)||!actor->ReadyForTrioMonoDiagnostic()||
                !actor->HasFaceLayers()||actor->HasAuthoredCameraMorph())return reject("Bounded tagged actual pose upload failed.",true);
            const auto published=actor->SnapshotPublishedPose();
            if(!published||!std::ranges::equal(*published,pose.pose))return reject("Bounded tagged pose witness mismatch.",true);
            actor->SetExposure(pose.exposure);
            prepared[i]={actor,pose.position,pose.yaw,i+1,pose.reveal,nullptr,BGFX_INVALID_HANDLE};
        }
        character_position_=prepared[0].position;character_yaw_=prepared[0].yaw;
        owned_bounded_batch_=prepared;owned_trio_batch_ready_=true;return true;
    }catch(const std::exception& e){return reject(e.what(),true);}
}
std::optional<SceneRenderer::OwnedBoundedTaggedViewportReceipt> SceneRenderer::SubmitOwnedBoundedTaggedViewport(
    std::uint16_t width,std::uint16_t height,std::string& error)
{
    if(!owned_bounded_tagged_mode_||owned_bounded_tagged_physical_mode_){error="Dry bounded tagged route not initialized.";return {};}
    try{
        auto receipt=QueueOwnedBoundedTaggedViewport(width,height,error);if(!receipt)return {};
        owned_tagged_pending_=std::move(*receipt);return owned_tagged_pending_;
    }catch(const std::exception& e){RejectOwnedTrioLegacy();error=e.what();return {};}
}
std::optional<SceneRenderer::OwnedBoundedTaggedPhysicalViewportReceipt> SceneRenderer::SubmitOwnedBoundedTaggedPhysicalViewport(
    std::uint16_t width,std::uint16_t height,std::string& error)
{
    if(!owned_bounded_tagged_physical_mode_){error="Physical bounded tagged route not initialized.";return {};}
    const auto reject=[&](std::string why)->std::optional<OwnedBoundedTaggedPhysicalViewportReceipt>{
        RejectOwnedTrioLegacy();error=std::move(why);return {};
    };
    if(!owned_trio_reviewed_binding_||!owned_trio_reviewed_prepared_||!owned_bounded_physical_prepared_||
        owned_trio_reviewed_prepared_->Scene()->actors!=owned_bounded_physical_prepared_->source)
        return reject("Physical bounded tagged complete same-epoch source not prepared.");
    try{
        OwnedBoundedTaggedPhysicalViewportReceipt receipt;
        receipt.physical=owned_bounded_physical_prepared_;
        receipt.reviewed_binding=owned_trio_reviewed_binding_;receipt.reviewed_inspection=owned_trio_reviewed_prepared_;
        receipt.reviewed_owner_exposure.reserve(owned_bounded_count_);
        for(unsigned i=0;i<owned_bounded_count_;++i){
            const auto& a=owned_bounded_batch_[i];
            if(!a.actor)return reject("Physical bounded tagged missing actual resident owner.");
            receipt.reviewed_owner_exposure.push_back(a.actor->Exposure());
        }
        // All extra evidence allocations precede the shared actual queue.
        // Move the raster receipt into its distinct physical pending owner;
        // dry and ordinary reviewed front accessors never expose it.
        if(owned_bounded_shadow_mode_){
            auto& shadows=receipt.shadows.emplace();shadows.actor_cast_rebuilt.resize(owned_bounded_count_);
            shadows.actor_cast_build_count.resize(owned_bounded_count_);shadows.actor_cast_depth.resize(owned_bounded_count_);
            shadows.actor_cast_fit.resize(owned_bounded_count_);
        }
        auto raster=QueueOwnedBoundedTaggedViewport(width,height,error,receipt.shadows?&*receipt.shadows:nullptr);if(!raster)return {};
        static_cast<OwnedBoundedTaggedViewportReceipt&>(receipt)=std::move(*raster);
        receipt.supersample_active=owned_trio_supersample_mode_;
        if(receipt.supersample_active&&!owned_bounded_tagged_pending_raster_)
            return reject("Missing actual bounded tagged 2x queued raster witness.");
        receipt.raster_width=receipt.supersample_active?owned_bounded_tagged_pending_raster_->width:width;
        receipt.raster_height=receipt.supersample_active?owned_bounded_tagged_pending_raster_->height:height;
        owned_tagged_physical_pending_=std::move(receipt);return owned_tagged_physical_pending_;
    }catch(const std::exception& e){return reject(e.what());}
}
std::optional<SceneRenderer::OwnedBoundedTaggedViewportReceipt> SceneRenderer::QueueOwnedBoundedTaggedViewport(
    std::uint16_t width,std::uint16_t height,std::string& error,OwnedBoundedTaggedShadowWitness* shadow_witness)
{
    error.clear();
    const auto reject=[&](std::string why,bool poison=false)->std::optional<OwnedBoundedTaggedViewportReceipt>{
        error=std::move(why);owned_trio_batch_ready_=false;owned_trio_failed_=true;
        if(poison)owned_trio_physical_poisoned_=true;return {};
    };
    if(!owned_bounded_tagged_mode_){error="Bounded tagged route not initialized.";return {};}
    if(owned_trio_attempted_||owned_trio_failed_||owned_trio_physical_poisoned_||!owned_trio_batch_ready_)
        return reject("Bounded tagged complete fresh frame not prepared.");
    owned_trio_attempted_=true;
    try{
        const auto* caps=bgfx::getCaps();
        const bool physical=owned_bounded_tagged_physical_mode_;
        const bool shadows=physical&&owned_bounded_shadow_mode_;
        const bool doubled=owned_trio_supersample_mode_;
        if(doubled&&!shadows)return reject("Strict bounded tagged 2x requires explicit physical combined route.");
        if(shadows!=bool(shadow_witness))return reject("Combined tagged shadow receipt route mismatch.");
        if(physical){
            if(!owned_trio_reviewed_binding_||!owned_trio_reviewed_prepared_||!owned_bounded_physical_prepared_||
                owned_trio_reviewed_prepared_->Scene()->actors!=owned_bounded_physical_prepared_->source||
                (shadows?(!(doubled?owned_trio_reviewed_prepared_->Grade()->Source()->Technical2xWorldAndActorShadowCompatible():
                    owned_trio_reviewed_prepared_->Grade()->Source()->Technical1xWorldAndActorShadowCompatible())||
                    !scene_shadow_style_||scene_shadow_style_!=owned_trio_reviewed_prepared_->Grade()->SceneGrade().shadows||
                    scene_shadow_style_->strength<=0.F||!scene_shadow_style_->actor_cast):
                    !owned_trio_reviewed_prepared_->Grade()->Source()->Technical1xNoShadowCompatible())||
                !owned_trio_reviewed_prepared_->Grade()->ActorGrade().mood.empty()||!owned_trio_reviewed_prepared_->Grade()->SceneGrade().mood.empty()||
                profile_!=&owned_trio_reviewed_prepared_->Grade()->Source()->Profile().ramp||!doors_.empty())
                return reject("Physical bounded tagged exact Base source/grade mismatch.");
        }
        if(!caps||trio_exclusive_owner!=this||bgfx::getRendererType()!=bgfx::RendererType::Vulkan||
            caps->limits.maxTextureSamplers<(shadows?fate::npr::OwnedBoundedTaggedCastSamplerCount(owned_bounded_count_):5U)||!bgfx::isValid(program_)||!width||!height||
            width>caps->limits.maxTextureSize||height>caps->limits.maxTextureSize||std::uint64_t(width)*height>1280ULL*800||
            viewport_samples_!=1U||runtime_supersample_||owned_trio_window_enabled_||
            owned_trio_physical_mode_!=physical||bool(owned_trio_reviewed_binding_)!=physical||owned_trio_technical_grade_source_||
            owned_trio_static_shadow_mode_!=shadows||owned_trio_cast_mode_!=shadows||bool(scene_shadow_style_)!=shadows||scene_shadow_active_||
            actor_shadow_active_||peer_shadow_active_||owned_dynamic_shadow_layout_||motion_smear_||ribbon_size_||
            camera_.stereo||!camera_.follow||plain_character_presentation_||!anime_enabled_||!profile_||
            !character_face_layers_enabled_||!character_transparency_enabled_)
            return reject("Bounded tagged unsupported disabled layers, shadows, controls or raster.");
        const auto dimensions=doubled?fate::npr::OwnedTrioSupersampleRasterSize(width,height,caps->limits.maxTextureSize,viewport_samples_):
            fate::npr::OwnedTrioRasterSize{width,height,true};
        if(!dimensions.valid)return reject("Bounded tagged strict 2x dimensions unavailable; no fallback.");
        const auto raster_width=dimensions.width,raster_height=dimensions.height;
        const auto order=fate::npr::BuildOwnedBoundedTaggedPassOrder(caps->limits.maxViews,owned_bounded_count_);
        const auto combined_order=doubled?fate::npr::BuildOwnedBoundedTaggedCastSupersamplePassOrder(caps->limits.maxViews,owned_bounded_count_):
            fate::npr::BuildOwnedBoundedTaggedCastPassOrder(caps->limits.maxViews,owned_bounded_count_);
        if(shadows?!combined_order.valid:!order.valid)return reject("Bounded tagged exclusive pass schedule unavailable.");
        const auto bounded=[](const auto& v,float limit){return std::ranges::all_of(v,[&](float x){return std::isfinite(x)&&std::abs(x)<=limit;});};
        if(!bounded(camera_.eye,128.F)||!bounded(camera_.target,128.F)||!bounded(light_direction_,1.F)||
            !bounded(actor_outline_style_.linear_ink,1.F)||!std::isfinite(actor_outline_style_.shadow_pixels)||
            !std::isfinite(actor_outline_style_.lit_pixels)||actor_outline_style_.shadow_pixels<0.F||
            actor_outline_style_.lit_pixels<0.F||actor_outline_style_.shadow_pixels>32.F||actor_outline_style_.lit_pixels>32.F||
            std::ranges::any_of(doors_,[&](const auto& d){return !bounded(d.center,128.F)||!std::isfinite(d.yaw)||std::abs(d.yaw)>32.F;}))
            return reject("Bounded tagged camera/world/outline domain.");
        const std::array forward{camera_.target[0]-camera_.eye[0],camera_.target[1]-camera_.eye[1],camera_.target[2]-camera_.eye[2]};
        const auto distance=std::hypot(forward[0],forward[1],forward[2]);
        if(!std::isfinite(distance)||distance<.3F||distance>120.F||std::hypot(forward[0],forward[2])<1e-4F)
            return reject("Bounded tagged degenerate camera.");
        std::array<float,16> view{},projection{};
        ViewMatrices(raster_width,raster_height,true,view.data(),projection.data());
        if(!bounded(view,1e6F)||!bounded(projection,1e6F))return reject("Bounded tagged invalid view/projection.");
        auto prepared=owned_bounded_batch_;auto actors=std::span(prepared).first(owned_bounded_count_);
        for(unsigned i=0;i<actors.size();++i){
            const auto& a=actors[i];
            if(!a.actor||a.owner!=i+1||a.actor->asset_!=owned_tagged_assets_[i].get()||!a.actor->ReadyForTrioMonoDiagnostic()||
                !a.actor->HasFaceLayers()||a.actor->HasAuthoredCameraMorph()||!bounded(a.position,128.F)||
                std::hypot(a.position[0]-camera_.eye[0],a.position[1]-camera_.eye[1],a.position[2]-camera_.eye[2])>120.F)
                return reject("Bounded tagged actual resident geometry not ready.",true);
            for(unsigned j=0;j<i;++j)if(a.actor==actors[j].actor)return reject("Bounded tagged resident alias.",true);
            const auto plan=a.actor->PlanCameraGeometry(a.position,a.yaw,camera_.eye,true);
            if(plan.Status()!=CharacterGpu::CameraPlanStatus::NoActive||plan.VertexCount()!=0||
                !a.actor->CanOrderEyeOverlays(a.position,a.yaw,camera_.eye,forward,nullptr))
                return reject("Bounded tagged strict no-active camera geometry or rank plan failed.",true);
        }
        // Complete typed target preflight. Sample only own D32F map, never
        // stencil/color attachments or current frame producer alias.
        const OwnedBoundedTaggedViewportReceipt* prior=physical?
            (owned_tagged_physical_front_?static_cast<const OwnedBoundedTaggedViewportReceipt*>(&*owned_tagged_physical_front_):nullptr):
            (owned_tagged_front_?&*owned_tagged_front_:nullptr);
        const unsigned back=prior?1U-owned_trio_front_:0U;
        auto& target=owned_trio_colors_[back];
        if(!target.Resize(width,height,!doubled,1)||target.HasStencil()==doubled||target.Samples()!=1)
            return reject("Bounded tagged logical scratch format unavailable.");
        auto& raster=doubled?owned_trio_supersample_raster_:target;
        if(doubled&&(!raster.Resize(raster_width,raster_height,true,1)||!raster.HasStencil()))
            return reject("Bounded tagged strict 2x raster stencil unavailable.");
        using Role=OwnedBoundedTaggedAttachmentRole;
        OwnedBoundedTaggedRasterWitness raster_witness;
        raster_witness.frame=owned_trio_last_frame_+1U;raster_witness.width=raster_width;
        raster_witness.height=raster_height;raster_witness.color=raster.Color();
        std::array<const SceneViewportTarget*,12> seen{};unsigned used=0;
        const auto distinct=[&](const SceneViewportTarget& t,Role role,unsigned w,unsigned h,bool stencil){
            if(used>=seen.size()||!bgfx::isValid(t.Framebuffer())||!bgfx::isValid(t.Color())||
                !bgfx::isValid(t.DepthAttachment())||t.Color().idx==t.DepthAttachment().idx||
                t.ColorFormat()!=bgfx::TextureFormat::RGBA8||t.Samples()!=1||
                (doubled&&(t.Width()!=w||t.Height()!=h||t.HasStencil()!=stencil||
                    (stencil?(t.DepthFormat()!=bgfx::TextureFormat::D32FS8&&t.DepthFormat()!=bgfx::TextureFormat::D24S8):
                    t.DepthFormat()!=bgfx::TextureFormat::D32F))))return false;
            for(unsigned i=0;i<used;++i){
                const auto& a=*seen[i];
                if(a.Framebuffer().idx==t.Framebuffer().idx||a.Color().idx==t.Color().idx||
                    a.Color().idx==t.DepthAttachment().idx||a.DepthAttachment().idx==t.Color().idx||
                    a.DepthAttachment().idx==t.DepthAttachment().idx)return false;
            }
            if(doubled){
                raster_witness.attachments[raster_witness.count++]={role,t.Framebuffer().idx,t.Color().idx,t.DepthAttachment().idx,
                    t.Width(),t.Height(),t.ColorFormat(),t.DepthFormat(),t.Samples()};
            }
            seen[used++]=&t;return true;
        };
        if(prior){
            const auto& front=owned_trio_colors_[owned_trio_front_];
            if(front.Color().idx!=prior->color.idx||front.Width()!=prior->width||
                front.Height()!=prior->height||front.HasStencil()==doubled||!distinct(front,Role::Front,prior->width,prior->height,!doubled))
                return reject("Bounded tagged previous color unavailable.");
        }
        if(!distinct(target,Role::LogicalScratch,width,height,!doubled)||
            (!doubled&&(target.DepthFormat()!=bgfx::TextureFormat::D32FS8&&target.DepthFormat()!=bgfx::TextureFormat::D24S8)))
            return reject("Bounded tagged scratch/stencil alias.");
        if(doubled&&!distinct(raster,Role::Raster,raster_width,raster_height,true))return reject("Bounded tagged strict 2x raster attachment alias.");
        const std::array<SceneViewportTarget*,4> hard{&owned_trio_depth_[0],&owned_trio_depth_[1],&owned_trio_depth_[2],&owned_tagged_fourth_depth_};
        for(unsigned i=0;i<actors.size();++i){
            auto& t=*hard[i];
            if(!t.Resize(raster_width,raster_height)||t.Width()!=raster_width||t.Height()!=raster_height||t.HasStencil()||
                t.DepthFormat()!=bgfx::TextureFormat::D32F||!bgfx::isValid(t.SampledDepth())||
                t.SampledDepth().idx!=t.DepthAttachment().idx||!distinct(t,static_cast<Role>(static_cast<unsigned>(Role::Hard0)+i),raster_width,raster_height,false))
                return reject("Bounded tagged actual owner hard depth unavailable or aliased.");
            actors[i].hard_depth=t.SampledDepth();
        }
        for(unsigned i=actors.size();i<hard.size();++i)if(bgfx::isValid(hard[i]->Framebuffer()))
            return reject("Bounded tagged inactive hard map allocated.");
        // Prepare every actual shadow fit and audit the same attachment set
        // as the tagged hard-depth maps before any view submission. 2 color
        // fronts + static + N actor shadow + N hard targets, maximum 11.
        std::optional<StaticSceneShadowPlan> static_plan;
        std::array<std::optional<OwnedCasterPlan>,4> caster_plans;
        if(shadows){
            if(shadow_witness->actor_cast_rebuilt.size()!=owned_bounded_count_||
                shadow_witness->actor_cast_build_count.size()!=owned_bounded_count_||
                shadow_witness->actor_cast_depth.size()!=owned_bounded_count_||
                shadow_witness->actor_cast_fit.size()!=owned_bounded_count_)return reject("Combined shadow receipt capacity mismatch.");
            const auto map=[&](const SceneViewportTarget& t,unsigned size,Role role){
                return t.Width()==size&&t.Height()==size&&!t.HasStencil()&&t.DepthFormat()==bgfx::TextureFormat::D32F&&
                    bgfx::isValid(t.SampledDepth())&&t.SampledDepth().idx==t.DepthAttachment().idx&&distinct(t,role,size,size,false);
            };
            if(!scene_shadow_bounds_||!map(scene_shadow_target_,2048,Role::StaticShadow)||
                !bgfx::isValid(owned_bounded_count_==4?quad_shadow_flat_program_:owned_bounded_count_==3?trio_shadow_flat_program_:scene_shadow_flat_program_)||
                !bgfx::isValid(owned_bounded_count_==4?quad_shadow_texture_program_:owned_bounded_count_==3?trio_shadow_texture_program_:scene_shadow_texture_program_))
                return reject("Combined actual static or receiver attachment unavailable/aliased.");
            if(scene_shadow_cached_direction_!=light_direction_){
                static_plan=PrepareStaticSceneShadow();if(!static_plan)return reject("Combined actual static fit failed.");
            }else if(!static_shadow_builds_)return reject("Combined completed static cache missing.");
            for(unsigned i=0;i<owned_bounded_count_;++i){
                if(!map(owned_caster_targets_[i],512,static_cast<Role>(static_cast<unsigned>(Role::Caster0)+i)))return reject("Combined actual caster attachment unavailable/aliased.");
                auto candidate=PrepareOwnedCaster(actors[i],i);
                if(!candidate)return reject("Combined actual caster pose fit failed.",true);
                if(owned_caster_cached_[i]!=candidate->key)caster_plans[i]=std::move(candidate);
                else if(!owned_caster_builds_[i])return reject("Combined completed caster cache missing.");
            }
            for(unsigned i=owned_bounded_count_;i<owned_caster_targets_.size();++i)
                if(bgfx::isValid(owned_caster_targets_[i].Framebuffer()))return reject("Combined inactive caster map allocated.");
        }
        OwnedBoundedTaggedViewportReceipt receipt;receipt.color=target.Color();receipt.width=width;receipt.height=height;
        receipt.revision=owned_trio_revision_+1;receipt.frame=owned_trio_last_frame_+1U;
        for(unsigned i=0;i<actors.size();++i){
            receipt.ids.emplace_back(i?owned_trio_ids_[i-1]:"primary");
            receipt.pose_revisions.push_back(actors[i].actor->PoseRevision());receipt.reveal.push_back(actors[i].reveal);
            receipt.hard_depth.push_back(hard[i]->SampledDepth().idx);receipt.hard_framebuffer.push_back(hard[i]->Framebuffer().idx);
        }
        std::optional<SceneFullscreenPlan> resolve_plan;
        if(doubled){
            resolve_plan=PrepareSceneResolve(raster.Color(),width,height);
            if(!resolve_plan)return reject("Bounded tagged strict 2x resolve transient budget unavailable.");
        }
        owned_trio_queued_=true;eye_overlay_submission_failed_=false;
        if(shadows){
            bgfx::setViewOrder(0,combined_order.count,combined_order.ids.data());
            if(static_plan){
                scene_shadow_cached_direction_.reset();
                owned_trio_static_shadow_pending_direction_=light_direction_;owned_trio_static_shadow_rebuilt_=true;
                QueueStaticSceneShadow(*static_plan);
            }
            scene_shadow_active_=true;
            for(unsigned i=0;i<owned_bounded_count_;++i)if(caster_plans[i]){
                owned_caster_cached_[i].reset();owned_caster_pending_[i]=caster_plans[i]->key;owned_caster_rebuilt_[i]=true;
                if(!QueueOwnedCaster(*caster_plans[i],i))return reject("Combined actual caster submission failed.",true);
            }
            owned_trio_cast_active_=true;
        }else bgfx::setViewOrder(0,order.count,order.ids.data());
        const auto setup=[&](bgfx::ViewId id,SceneViewportTarget& t,bool color){
            bgfx::setViewMode(id,bgfx::ViewMode::Sequential);bgfx::setViewFrameBuffer(id,t.Framebuffer());
            bgfx::setViewRect(id,0,0,raster_width,raster_height);
            bgfx::setViewClear(id,color?(BGFX_CLEAR_COLOR|BGFX_CLEAR_DEPTH|BGFX_CLEAR_STENCIL):BGFX_CLEAR_DEPTH,scene_clear_color,1.F,0);
            bgfx::touch(id);
        };
        for(unsigned i=0;i<actors.size();++i){
            const auto id=shadows?fate::npr::owned_bounded_tagged_cast_depth[i]:fate::npr::owned_bounded_tagged_depth[i];setup(id,*hard[i],false);
            if(!Draw(id,raster_width,raster_height,false,true,BGFX_INVALID_HANDLE,1.F,nullptr,false,nullptr,nullptr,actors,i+1))
                return reject("Bounded tagged hard map submission failed.",true);
        }
        setup(viewport_view,raster,true);
        if(!Draw(viewport_view,raster_width,raster_height,true,false,BGFX_INVALID_HANDLE,doubled?2.F:1.F,nullptr,false,nullptr,nullptr,actors,0)||
            eye_overlay_submission_failed_)return reject("Bounded tagged actual color submission failed.",true);
        if(shadows){
            auto& r=*shadow_witness;
            const auto fit=[](const SceneViewportTarget& t,const auto& m,float bias,std::uint64_t builds){
                return OwnedBoundedShadowFit{m,bias,t.Width(),t.Height(),t.DepthFormat(),builds};
            };
            r.static_shadow_active=scene_shadow_active_;r.static_shadow_rebuilt=owned_trio_static_shadow_rebuilt_;
            r.static_shadow_build_count=static_shadow_builds_;r.static_shadow_depth=scene_shadow_target_.SampledDepth().idx;
            r.static_fit=fit(scene_shadow_target_,scene_shadow_transform_,scene_shadow_bias_,static_shadow_builds_);
            r.static_shadow_bounds=scene_shadow_bounds_;r.actor_cast_active=owned_trio_cast_active_;
            for(unsigned i=0;i<owned_bounded_count_;++i){
                r.actor_cast_rebuilt[i]=owned_caster_rebuilt_[i];r.actor_cast_build_count[i]=owned_caster_builds_[i];
                r.actor_cast_depth[i]=owned_caster_targets_[i].SampledDepth().idx;
                r.actor_cast_fit[i]=fit(owned_caster_targets_[i],owned_caster_transform_[i],owned_caster_bias_[i],owned_caster_builds_[i]);
            }
        }
        if(doubled){
            owned_trio_resolve_queued_=true;
            QueueSceneResolve(raster.Color(),target.Framebuffer(),fate::npr::owned_trio_resolve,*resolve_plan);
            owned_bounded_tagged_pending_raster_=raster_witness;
        }
        owned_trio_pending_index_=back;return receipt;
    }catch(const std::exception& e){return reject(e.what(),true);}
}

std::optional<SceneRenderer::OwnedBoundedViewportReceipt> SceneRenderer::SubmitOwnedBoundedViewport(
    std::uint16_t width,std::uint16_t height,std::string& error)
{
    if(owned_local_draft_binding_){error="Local draft requires its distinct viewport API.";return {};}
    return QueueOwnedBoundedViewportImpl(width,height,error);
}
std::optional<SceneRenderer::OwnedBoundedViewportReceipt> SceneRenderer::QueueOwnedBoundedViewportImpl(
    std::uint16_t width,std::uint16_t height,std::string& error)
{
    error.clear();
    const auto reject=[&](std::string why,bool poison=false)->std::optional<OwnedBoundedViewportReceipt>{
        error=std::move(why);owned_trio_failed_=true;owned_trio_batch_ready_=false;
        if(poison)owned_trio_physical_poisoned_=true;return {};
    };
    if(!owned_bounded_count_||owned_bounded_tagged_mode_){error="Reviewed bounded route not initialized.";return {};}
    const bool local=bool(owned_local_draft_binding_);
    if(owned_trio_attempted_||owned_trio_failed_||owned_trio_physical_poisoned_||!owned_trio_batch_ready_||
        !owned_bounded_physical_prepared_||
        (local?(owned_trio_reviewed_binding_||owned_trio_reviewed_prepared_||!owned_local_draft_prepared_||
            owned_local_draft_prepared_->actors!=owned_bounded_physical_prepared_->source||owned_bounded_shadow_mode_||
            owned_trio_window_enabled_):(!owned_trio_reviewed_binding_||!owned_trio_reviewed_prepared_||
            owned_trio_reviewed_prepared_->Scene()->actors!=owned_bounded_physical_prepared_->source)))
        return reject("Bounded exact combined frame not prepared.");
    owned_trio_attempted_=true;
    try{
        const auto* caps=bgfx::getCaps();
        const auto& grade=local?owned_local_draft_binding_->grade:owned_trio_reviewed_prepared_->Grade();
        const bool shadows=owned_bounded_shadow_mode_;
        if(!caps||trio_exclusive_owner!=this||bgfx::getRendererType()!=bgfx::RendererType::Vulkan||
            !bgfx::isValid(program_)||!width||!height||width>caps->limits.maxTextureSize||height>caps->limits.maxTextureSize||
            std::uint64_t(width)*height>1280ULL*800||viewport_samples_!=1U||runtime_supersample_||
            owned_trio_supersample_mode_||(owned_trio_window_enabled_&&shadows)||owned_trio_static_shadow_mode_!=shadows||owned_trio_cast_mode_!=shadows||
            scene_shadow_active_||actor_shadow_active_||peer_shadow_active_||owned_dynamic_shadow_layout_||
            motion_smear_||ribbon_size_||camera_.stereo||!camera_.follow||plain_character_presentation_||!anime_enabled_||
            !doors_.empty()||!grade||profile_!=&grade->Source()->Profile().ramp||
            (shadows?(!grade->Source()->Technical1xWorldAndActorShadowCompatible()||
                !grade->ActorGrade().mood.empty()||!grade->SceneGrade().mood.empty()||!scene_shadow_style_||
                scene_shadow_style_!=grade->SceneGrade().shadows||scene_shadow_style_->strength<=0.F||!scene_shadow_style_->actor_cast):
                (scene_shadow_style_||!grade->Source()->Technical1xNoShadowCompatible())))
            return reject("Bounded unsupported route/control or incomplete grade.");
        const auto order=fate::npr::BuildOwnedTrioViewportPassOrder(caps->limits.maxViews);
        const auto shadow_order=fate::npr::BuildOwnedBoundedCastPassOrder(caps->limits.maxViews,owned_bounded_count_);
        if(shadows?(!shadow_order.valid||caps->limits.maxTextureSamplers<fate::npr::OwnedBoundedCastSamplerCount(owned_bounded_count_)):!order.valid)
            return reject("Bounded exclusive viewport pass schedule or sampler capability unavailable.");
        const auto bounded=[](const auto& v,float limit){return std::ranges::all_of(v,[&](float x){return std::isfinite(x)&&std::abs(x)<=limit;});};
        if(!bounded(camera_.eye,128.F)||!bounded(camera_.target,128.F)||!bounded(light_direction_,1.F)||
            !bounded(actor_outline_style_.linear_ink,1.F)||!std::isfinite(actor_outline_style_.shadow_pixels)||
            !std::isfinite(actor_outline_style_.lit_pixels)||actor_outline_style_.shadow_pixels<0.F||
            actor_outline_style_.lit_pixels<0.F||actor_outline_style_.shadow_pixels>32.F||actor_outline_style_.lit_pixels>32.F)
            return reject("Bounded camera or outline domain.");
        const std::array forward{camera_.target[0]-camera_.eye[0],camera_.target[1]-camera_.eye[1],camera_.target[2]-camera_.eye[2]};
        const auto distance=std::hypot(forward[0],forward[1],forward[2]);
        if(!std::isfinite(distance)||distance<.3F||distance>120.F||std::hypot(forward[0],forward[2])<1e-4F)
            return reject("Bounded degenerate camera.");
        std::array<float,16> view{},projection{};
        ViewMatrices(width,height,true,view.data(),projection.data());
        if(!bounded(view,1e6F)||!bounded(projection,1e6F))return reject("Bounded invalid view/projection.");
        const auto actors=std::span(owned_bounded_batch_).first(owned_bounded_count_);
        for(unsigned i=0;i<actors.size();++i){
            const auto& a=actors[i];
            if(!a.actor||a.owner!=i+1||!a.actor->ReadyForTrioMonoDiagnostic()||a.actor->HasFaceLayers()||
                a.actor->HasEyeOverlayStacks()||a.actor->HasAuthoredCameraMorph()||!bounded(a.position,128.F)||
                std::hypot(a.position[0]-camera_.eye[0],a.position[1]-camera_.eye[1],a.position[2]-camera_.eye[2])>120.F)
                return reject("Bounded invalid resident actor or unsupported authored geometry.",true);
            for(unsigned j=0;j<i;++j)if(a.actor==actors[j].actor)return reject("Bounded actor resident alias.",true);
            const auto plan=a.actor->PlanCameraGeometry(a.position,a.yaw,camera_.eye,true);
            // NoActive is a typed strict precondition, not fallback from
            // Ready/Error or hidden omission of a requested camera morph.
            if(plan.Status()!=CharacterGpu::CameraPlanStatus::NoActive||plan.VertexCount()!=0||
                !a.actor->CanOrderEyeOverlays(a.position,a.yaw,camera_.eye,forward,nullptr))
                return reject("Bounded requires actual no-active untagged camera plan.",true);
        }
        const unsigned back=owned_bounded_front_?1U-owned_trio_front_:0U;
        auto& target=owned_trio_colors_[back];
        if(!target.Resize(width,height,true,1)||!target.HasStencil()||target.Samples()!=1||
            !bgfx::isValid(target.Color())||!bgfx::isValid(target.DepthAttachment())||!bgfx::isValid(target.Framebuffer())||
            target.Color().idx==target.DepthAttachment().idx||target.ColorFormat()!=bgfx::TextureFormat::RGBA8)
            return reject("Bounded scratch color/stencil unavailable.");
        if(owned_bounded_front_){
            const auto& front=owned_trio_colors_[owned_trio_front_];
            if(!bgfx::isValid(front.Color())||!bgfx::isValid(front.DepthAttachment())||!bgfx::isValid(front.Framebuffer())||
                front.Color().idx!=owned_bounded_front_->color.idx||front.Width()!=owned_bounded_front_->width||
                front.Height()!=owned_bounded_front_->height||front.Framebuffer().idx==target.Framebuffer().idx||
                front.Color().idx==target.Color().idx||front.Color().idx==target.DepthAttachment().idx||
                front.DepthAttachment().idx==target.Color().idx||front.DepthAttachment().idx==target.DepthAttachment().idx)
                return reject("Bounded scratch/accepted front attachment alias.");
        }
        std::optional<StaticSceneShadowPlan> static_plan;
        std::array<std::optional<OwnedCasterPlan>,4> caster_plans;
        if(shadows){
            // Distinct actual sampled depth, color attachment and framebuffer
            // ownership, including accepted front and current scratch. No
            // inactive local map allocated or sampled, including N=1.
            std::array<const SceneViewportTarget*,7> seen{};
            unsigned used=0;
            const auto distinct=[&](const SceneViewportTarget& t){
                if(used>=seen.size()||!bgfx::isValid(t.Framebuffer())||!bgfx::isValid(t.Color())||
                    !bgfx::isValid(t.DepthAttachment())||t.Color().idx==t.DepthAttachment().idx||t.Samples()!=1||
                    t.ColorFormat()!=bgfx::TextureFormat::RGBA8)return false;
                for(unsigned i=0;i<used;++i){
                    const auto& a=*seen[i];
                    if(a.Framebuffer().idx==t.Framebuffer().idx||a.Color().idx==t.Color().idx||
                        a.Color().idx==t.DepthAttachment().idx||a.DepthAttachment().idx==t.Color().idx||
                        a.DepthAttachment().idx==t.DepthAttachment().idx)return false;
                }
                seen[used++]=&t;return true;
            };
            const auto map=[&](const SceneViewportTarget& t,unsigned size){
                return t.Width()==size&&t.Height()==size&&!t.HasStencil()&&
                    t.DepthFormat()==bgfx::TextureFormat::D32F&&bgfx::isValid(t.SampledDepth())&&
                    t.SampledDepth().idx==t.DepthAttachment().idx&&distinct(t);
            };
            if((owned_bounded_front_&&!distinct(owned_trio_colors_[owned_trio_front_]))||!distinct(target)||
                !scene_shadow_bounds_||!map(scene_shadow_target_,2048)||
                !bgfx::isValid(owned_bounded_count_==4?quad_shadow_flat_program_:owned_bounded_count_==3?trio_shadow_flat_program_:scene_shadow_flat_program_)||
                !bgfx::isValid(owned_bounded_count_==4?quad_shadow_texture_program_:owned_bounded_count_==3?trio_shadow_texture_program_:scene_shadow_texture_program_))
                return reject("Bounded static or receiver attachment capability unavailable.");
            if(scene_shadow_cached_direction_!=light_direction_){
                static_plan=PrepareStaticSceneShadow();
                if(!static_plan)return reject("Bounded actual static fit failed.");
            }else if(!static_shadow_builds_)return reject("Bounded missing completed static cache.");
            for(unsigned i=0;i<owned_bounded_count_;++i){
                if(!map(owned_caster_targets_[i],512))return reject("Bounded actual local map unavailable or aliased.");
                auto candidate=PrepareOwnedCaster(actors[i],i);
                if(!candidate)return reject("Bounded actual caster pose fit failed.",true);
                if(owned_caster_cached_[i]!=candidate->key)caster_plans[i]=std::move(candidate);
                else if(!owned_caster_builds_[i])return reject("Bounded missing completed local cache.");
            }
            for(unsigned i=owned_bounded_count_;i<owned_caster_targets_.size();++i)
                if(bgfx::isValid(owned_caster_targets_[i].Framebuffer()))return reject("Bounded inactive local map allocated.");
        }
        OwnedBoundedViewportReceipt receipt{target.Color(),width,height,owned_trio_revision_+1,owned_trio_last_frame_+1U,
            owned_bounded_physical_prepared_,owned_trio_reviewed_binding_,owned_trio_reviewed_prepared_,{}};
        receipt.reviewed_owner_exposure.reserve(actors.size());
        for(const auto& a:actors)receipt.reviewed_owner_exposure.push_back(a.actor->Exposure());
        if(shadows){
            receipt.actor_cast_rebuilt.resize(owned_bounded_count_);
            receipt.actor_cast_build_count.resize(owned_bounded_count_);
            receipt.actor_cast_depth.resize(owned_bounded_count_);
            receipt.actor_cast_fit.resize(owned_bounded_count_);
        }
        // All allocations and strict actor checks done before queue; the
        // previous committed color is never a target of this submission.
        OwnedBoundedWindowTicketPtr candidate_ticket;
        if(owned_trio_window_enabled_){
            if(shadows||owned_trio_reviewed_binding_->BoundPolicy()!=NativeReviewedInspectionBinding::Policy::BoundedCpuGradeOnly1xNoShadows)
                return reject("Bounded window requires exact reviewed 1x/no-shadow owner.");
            candidate_ticket=OwnedBoundedWindowTicketPtr(new OwnedBoundedWindowTicket(
                receipt.revision,receipt.frame,width,height));
        }
        owned_bounded_pending_=std::move(receipt);
        owned_bounded_pending_window_ticket_=std::move(candidate_ticket);
        owned_trio_queued_=true;eye_overlay_submission_failed_=false;
        if(shadows){
            bgfx::setViewOrder(0,shadow_order.count,shadow_order.ids.data());
            if(static_plan){
                scene_shadow_cached_direction_.reset();
                owned_trio_static_shadow_pending_direction_=light_direction_;
                owned_trio_static_shadow_rebuilt_=true;
                QueueStaticSceneShadow(*static_plan);
            }
            scene_shadow_active_=true;
            for(unsigned i=0;i<owned_bounded_count_;++i)if(caster_plans[i]){
                owned_caster_cached_[i].reset();
                owned_caster_pending_[i]=caster_plans[i]->key;owned_caster_rebuilt_[i]=true;
                if(!QueueOwnedCaster(*caster_plans[i],i))return reject("Bounded actual local caster submission failed.",true);
            }
            owned_trio_cast_active_=true;
        }else bgfx::setViewOrder(0,order.count,order.ids.data());
        bgfx::setViewMode(viewport_view,bgfx::ViewMode::Sequential);bgfx::setViewFrameBuffer(viewport_view,target.Framebuffer());
        bgfx::setViewRect(viewport_view,0,0,width,height);
        bgfx::setViewClear(viewport_view,BGFX_CLEAR_COLOR|BGFX_CLEAR_DEPTH|BGFX_CLEAR_STENCIL,scene_clear_color,1.F,0);
        bgfx::touch(viewport_view);
        if(!Draw(viewport_view,width,height,true,false,BGFX_INVALID_HANDLE,1.F,nullptr,false,nullptr,nullptr,actors)||
            eye_overlay_submission_failed_)return reject("Bounded actual color submission failed; prior front retained.",true);
        owned_trio_pending_index_=back;
        if(shadows){
            auto& r=*owned_bounded_pending_;
            const auto fit=[](const SceneViewportTarget& t,const auto& m,float bias,std::uint64_t builds){
                return OwnedBoundedShadowFit{m,bias,t.Width(),t.Height(),t.DepthFormat(),builds};
            };
            r.static_shadow_active=scene_shadow_active_;r.static_shadow_rebuilt=owned_trio_static_shadow_rebuilt_;
            r.static_shadow_build_count=static_shadow_builds_;r.static_shadow_depth=scene_shadow_target_.SampledDepth().idx;
            r.static_fit=fit(scene_shadow_target_,scene_shadow_transform_,scene_shadow_bias_,static_shadow_builds_);
            r.static_shadow_bounds=scene_shadow_bounds_;r.actor_cast_active=owned_trio_cast_active_;
            for(unsigned i=0;i<owned_bounded_count_;++i){
                r.actor_cast_rebuilt[i]=owned_caster_rebuilt_[i];r.actor_cast_build_count[i]=owned_caster_builds_[i];
                r.actor_cast_depth[i]=owned_caster_targets_[i].SampledDepth().idx;
                r.actor_cast_fit[i]=fit(owned_caster_targets_[i],owned_caster_transform_[i],owned_caster_bias_[i],owned_caster_builds_[i]);
            }
        }
        return owned_bounded_pending_;
    }catch(const std::exception& ex){return reject(std::string("Bounded preparation failed: ")+ex.what(),true);}
}
std::optional<std::vector<SceneRenderer::OwnedTrioResourceWitness>> SceneRenderer::InspectOwnedBoundedResources()const
{
    if(owned_bounded_tagged_mode_||owned_local_draft_binding_)return {};
    return InspectOwnedBoundedResourcesImpl();
}
std::optional<std::vector<SceneRenderer::OwnedTrioResourceWitness>> SceneRenderer::InspectOwnedBoundedTaggedResources()const
{
    if(!owned_bounded_tagged_mode_||owned_bounded_tagged_physical_mode_)return {};
    return InspectOwnedBoundedResourcesImpl();
}
std::optional<std::vector<SceneRenderer::OwnedTrioResourceWitness>> SceneRenderer::InspectOwnedBoundedTaggedPhysicalResources()const
{
    if(!owned_bounded_tagged_physical_mode_)return {};
    return InspectOwnedBoundedResourcesImpl();
}
std::optional<std::vector<SceneRenderer::OwnedTrioResourceWitness>> SceneRenderer::InspectOwnedBoundedResourcesImpl()const
{
    if(!owned_bounded_count_||!draw_character_)return {};
    const std::array<const CharacterGpu*,4> actors{&character_,owned_trio_peers_[0].get(),owned_trio_peers_[1].get(),owned_trio_peers_[2].get()};
    std::vector<OwnedTrioResourceWitness> out(owned_bounded_count_);
    for(unsigned i=0;i<out.size();++i){
        if(!actors[i])return {};
        const auto& a=*actors[i];auto& w=out[i];w.id=i?owned_trio_ids_[i-1]:"primary";w.owner_slot=i+1;w.pose_revision=a.PoseRevision();
        for(auto h:a.streams_)w.streams.push_back(h.idx);
        for(const auto& d:a.draws_){w.indices.push_back(d.index.idx);w.textures.push_back(d.texture.idx);}
    }
    return out;
}

void SceneRenderer::ResetOwnedTrioViews()
{
    for(auto id:fate::npr::owned_trio_viewport_depth)bgfx::resetView(id);
    if(owned_bounded_tagged_mode_&&owned_bounded_count_==4)
        bgfx::resetView(owned_bounded_shadow_mode_?fate::npr::owned_bounded_tagged_cast_depth[3]:fate::npr::owned_bounded_tagged_depth[3]);
    bgfx::resetView(viewport_view);
    if(owned_trio_resolve_queued_)bgfx::resetView(fate::npr::owned_trio_resolve);
    if(owned_trio_static_shadow_rebuilt_)bgfx::resetView(scene_shadow_view);
    const unsigned count=owned_bounded_shadow_mode_?owned_bounded_count_:3U;
    for(unsigned i=0;i<count;++i)if(owned_caster_rebuilt_[i])bgfx::resetView(fate::npr::owned_bounded_cast_views[i]);
    const unsigned extent=owned_bounded_count_==4?
        (owned_bounded_shadow_mode_&&owned_bounded_tagged_mode_?fate::npr::owned_bounded_tagged_cast_view_limit:
            (owned_bounded_shadow_mode_||owned_bounded_tagged_mode_?fate::npr::owned_bounded_tagged_view_limit:fate::npr::native_view_limit)):
        fate::npr::native_view_limit;
    bgfx::setViewOrder(0,extent,nullptr);
}
bool SceneRenderer::AcknowledgeOwnedTrioFrame(std::uint32_t frame,bool adopt)
{
    return !owned_bounded_count_&&AcknowledgeOwnedFrameImpl(frame,adopt);
}
bool SceneRenderer::AcknowledgeOwnedBoundedFrame(std::uint32_t frame,bool adopt)
{
    return owned_bounded_count_&&!owned_bounded_tagged_mode_&&!owned_local_draft_binding_&&AcknowledgeOwnedFrameImpl(frame,adopt);
}
bool SceneRenderer::AcknowledgeOwnedBoundedTaggedFrame(std::uint32_t frame,bool adopt)
{
    return owned_bounded_tagged_mode_&&!owned_bounded_tagged_physical_mode_&&AcknowledgeOwnedFrameImpl(frame,adopt);
}
bool SceneRenderer::AcknowledgeOwnedBoundedTaggedPhysicalFrame(std::uint32_t frame,bool adopt)
{
    return owned_bounded_tagged_physical_mode_&&AcknowledgeOwnedFrameImpl(frame,adopt);
}
bool SceneRenderer::AcknowledgeOwnedFrameImpl(std::uint32_t frame,bool adopt)
{
    if(!owned_trio_mode_||frame!=owned_trio_last_frame_+1U)return false;
    if(owned_trio_queued_)ResetOwnedTrioViews();
    if(owned_trio_window_queued_){
        // Window already consumed only the old committed front. Its actual
        // completion is independent of candidate approval or failure.
        bgfx::resetView(fate::npr::viewport_resolve);
        if(!owned_trio_queued_)bgfx::setViewOrder(0,fate::npr::native_view_limit,nullptr);
        if(owned_local_draft_binding_)owned_local_draft_window_ack_=owned_local_draft_window_pending_;
        else if(owned_bounded_count_)owned_bounded_acknowledged_window_=owned_bounded_pending_window_;
        else owned_trio_acknowledged_window_=owned_trio_pending_window_;
    }
    owned_trio_pending_window_.reset();owned_bounded_pending_window_.reset();owned_local_draft_window_pending_.reset();owned_trio_window_queued_=false;
    if(adopt&&!owned_trio_failed_&&!owned_trio_physical_poisoned_&&owned_trio_pending_receipt_&&
        (!owned_trio_window_enabled_||owned_trio_pending_window_ticket_))
    {
        owned_trio_front_=owned_trio_pending_index_;
        owned_trio_front_receipt_=owned_trio_pending_receipt_;
        owned_trio_revision_=owned_trio_front_receipt_->revision;
        if(owned_trio_window_enabled_)owned_trio_committed_window_ticket_=owned_trio_pending_window_ticket_;
        if(owned_trio_static_shadow_pending_direction_)
            scene_shadow_cached_direction_=owned_trio_static_shadow_pending_direction_;
        if(owned_dynamic_shadow_pending_)owned_dynamic_shadow_cached_=std::move(owned_dynamic_shadow_pending_);
        for(unsigned i=0;i<3;++i)if(owned_caster_pending_[i])owned_caster_cached_[i]=owned_caster_pending_[i];
    }
    if(adopt&&owned_bounded_count_&&!owned_trio_failed_&&!owned_trio_physical_poisoned_&&owned_bounded_pending_&&
        (!owned_local_draft_binding_||(owned_local_draft_pending_&&owned_local_draft_prepared_&&
            (!owned_local_draft_window_enabled_||owned_local_draft_window_candidate_)))&&
        (!owned_trio_window_enabled_||owned_bounded_pending_window_ticket_)){
        owned_trio_front_=owned_trio_pending_index_;
        // Vector receipt ownership moves; acknowledgement cannot allocate.
        owned_bounded_front_=std::move(owned_bounded_pending_);
        owned_trio_revision_=owned_bounded_front_->revision;
        if(owned_local_draft_binding_){
            owned_local_draft_front_=std::move(owned_local_draft_pending_);
            owned_local_draft_committed_=std::move(owned_local_draft_prepared_);
            if(owned_local_draft_window_enabled_)owned_local_draft_window_ticket_=std::move(owned_local_draft_window_candidate_);
        }
        if(owned_trio_window_enabled_)owned_bounded_committed_window_ticket_=owned_bounded_pending_window_ticket_;
        if(owned_bounded_shadow_mode_){
            if(owned_trio_static_shadow_pending_direction_)scene_shadow_cached_direction_=owned_trio_static_shadow_pending_direction_;
            for(unsigned i=0;i<owned_bounded_count_;++i)if(owned_caster_pending_[i])owned_caster_cached_[i]=owned_caster_pending_[i];
        }
    }
    if(adopt&&owned_bounded_tagged_mode_&&!owned_trio_failed_&&!owned_trio_physical_poisoned_&&owned_tagged_pending_){
        owned_trio_front_=owned_trio_pending_index_;owned_tagged_front_=std::move(owned_tagged_pending_);
        owned_trio_revision_=owned_tagged_front_->revision;
    }
    if(adopt&&owned_bounded_tagged_physical_mode_&&!owned_trio_failed_&&!owned_trio_physical_poisoned_&&owned_tagged_physical_pending_){
        owned_trio_front_=owned_trio_pending_index_;owned_tagged_physical_front_=std::move(owned_tagged_physical_pending_);
        owned_trio_revision_=owned_tagged_physical_front_->revision;
        if(owned_bounded_shadow_mode_){
            if(owned_trio_static_shadow_pending_direction_)scene_shadow_cached_direction_=owned_trio_static_shadow_pending_direction_;
            for(unsigned i=0;i<owned_bounded_count_;++i)if(owned_caster_pending_[i])owned_caster_cached_[i]=owned_caster_pending_[i];
        }
    }
    owned_tagged_physical_pending_.reset();owned_bounded_tagged_pending_raster_.reset();
    owned_tagged_pending_.reset();
    owned_local_draft_pending_.reset();owned_local_draft_prepared_.reset();owned_local_draft_window_candidate_.reset();
    owned_bounded_pending_.reset();owned_bounded_pending_window_ticket_.reset();owned_bounded_physical_prepared_.reset();
    owned_trio_pending_receipt_.reset();owned_trio_physical_prepared_.reset();owned_trio_technical_prepared_.reset();
    owned_trio_technical_grade_prepared_.reset();
    owned_trio_reviewed_prepared_.reset();
    owned_trio_static_shadow_pending_direction_.reset();owned_trio_static_shadow_rebuilt_=false;
    owned_dynamic_shadow_pending_.reset();
    owned_caster_pending_={};owned_caster_rebuilt_={};
    owned_trio_pending_raster_.reset();owned_trio_resolve_queued_=false;owned_trio_pending_window_ticket_.reset();
    owned_trio_attempted_=owned_trio_queued_=owned_trio_failed_=owned_trio_batch_ready_=false;
    eye_overlay_submission_failed_=false;
    owned_trio_last_frame_=current_frame_=frame;
    return true;
}
std::optional<std::array<SceneRenderer::OwnedTrioResourceWitness,3>> SceneRenderer::InspectOwnedTrioResources() const
{
    if(!owned_trio_mode_||owned_bounded_count_||!draw_character_||!owned_trio_peers_[0]||!owned_trio_peers_[1])return std::nullopt;
    const std::array<const CharacterGpu*,3> actors{&character_,owned_trio_peers_[0].get(),owned_trio_peers_[1].get()};
    std::array<OwnedTrioResourceWitness,3> out;
    for(unsigned i=0;i<3;++i)
    {
        const auto& a=*actors[i];auto& w=out[i];
        w.id=i?owned_trio_ids_[i-1]:"primary";w.owner_slot=i+1;w.pose_revision=a.PoseRevision();
        for(auto h:a.streams_)w.streams.push_back(h.idx);
        for(const auto& d:a.draws_){w.indices.push_back(d.index.idx);w.textures.push_back(d.texture.idx);}
    }
    return out;
}

std::optional<SceneRenderer::OwnedTrioTargetWitness> SceneRenderer::InspectOwnedTrioTargets() const
{
    if(!owned_trio_mode_||owned_bounded_count_)return std::nullopt;
    OwnedTrioTargetWitness out{};
    for(unsigned i=0;i<2;++i){out.color[i]=owned_trio_colors_[i].Color().idx;out.framebuffer[i]=owned_trio_colors_[i].Framebuffer().idx;}
    for(unsigned i=0;i<3;++i){out.hard_depth[i]=owned_trio_depth_[i].SampledDepth().idx;out.hard_framebuffer[i]=owned_trio_depth_[i].Framebuffer().idx;}
    return out;
}

bool SceneRenderer::InitializeStaticCharacterInspection(const NativeStaticCharacterInspectionAsset& source,std::string& error)
{
    // No external renderer, actor owner, navigation, physics or Project.
    if(scene_registration_||scene_renderer_registrations||trio_exclusive_owner||owned_trio_mode_||trio_diagnostic_){
        error="exclusive static inspection renderer admission";return false;}
    if(!Initialize(SceneGeometry{},false,true)){error="empty SceneRenderer initialization";return false;}
    character_position_={0.F,0.F,0.F};character_represents_player_=false;
    draw_character_=character_.InitializeStaticInspection(source,error);
    return draw_character_;
}

bool SceneRenderer::SetCharacter(const SkinnedCharacter& asset, std::array<float, 3> position, bool represents_player)
{
    if(character_.static_asset_)return false;
    if(owned_trio_mode_&&(owned_bounded_count_||owned_trio_physical_mode_||draw_character_||owned_trio_attempted_||owned_trio_failed_||!asset.garment_contacts.empty()))
    {RejectOwnedTrioLegacy();return false;}
    motion_smear_.reset();
    character_position_ = position;
    character_represents_player_ = represents_player;
    draw_character_ = character_.Initialize(asset);
    return draw_character_;
}

bool SceneRenderer::SetAdditionalActor(std::string_view actor_id,const SkinnedCharacter& asset,std::array<float,3> position,float yaw)
{
    if(character_.static_asset_)return false;
    if(RejectOwnedTrioLegacy())return false;
    if(trio_diagnostic_||!actor_slots_.CanBindPeer(actor_id,draw_character_)||additional_actor_||!std::isfinite(yaw)||
        !std::ranges::all_of(position,[](float v){return std::isfinite(v);}))return false;
    auto actor=std::make_unique<CharacterGpu>();
    if(!actor->Initialize(asset)||!actor_slots_.BindPeer(actor_id,draw_character_))return false;
    additional_actor_=std::move(actor);
    additional_binding_={additional_actor_.get(),position,yaw,true,true};
    return true;
}
bool SceneRenderer::SetAdditionalActorPose(std::string_view actor_id,std::span<const CharacterMatrix> pose)
{
    if(RejectOwnedTrioLegacy())return false;
    return OwnsPeer(actor_id)&&additional_actor_->Update(pose);
}
bool SceneRenderer::SetAdditionalActorPoseExpression(std::string_view actor_id,std::span<const CharacterMatrix> pose,
    std::span<const CharacterExpressionAmount> mix)
{
    if(RejectOwnedTrioLegacy())return false;
    return OwnsPeer(actor_id)&&additional_actor_->UpdatePoseExpression(pose,mix);
}
bool SceneRenderer::SetAdditionalActorGarmentSimulation(std::string_view actor_id,std::size_t contact,std::span<const std::array<float,3>> positions)
{
    if(RejectOwnedTrioLegacy())return false;
    return OwnsPeer(actor_id)&&additional_actor_->SetGarmentSimulation(contact,positions);
}
bool SceneRenderer::PlaceAdditionalActor(std::string_view actor_id,std::array<float,3> position,float yaw)
{
    if(RejectOwnedTrioLegacy())return false;
    if(!OwnsPeer(actor_id)||!std::isfinite(yaw)||!std::ranges::all_of(position,[](float v){return std::isfinite(v);}))
        return false;
    additional_binding_.position=position;additional_binding_.yaw=yaw;return true;
}
bool SceneRenderer::SetAdditionalActorExposure(std::string_view actor_id,std::array<float,3> rgb)
{
    if(RejectOwnedTrioLegacy())return false;
    if(!OwnsPeer(actor_id)||!std::ranges::all_of(rgb,[](float v){return std::isfinite(v)&&v>=0.F&&v<=2.F;}))return false;
    additional_actor_->SetExposure(rgb);
    return true;
}

void SceneRenderer::PlaceCharacter(std::array<float,3> position, float yaw)
{
    if(RejectOwnedTrioLegacy())return;
    character_position_ = position;
    character_yaw_ = yaw;
}

bool SceneRenderer::SetCharacterPose(std::span<const CharacterMatrix> pose,bool preserve_garment_exposure,bool ordinary_garment_hem)
{
    if(RejectOwnedTrioLegacy())return false;
    return draw_character_ && character_.Update(pose,preserve_garment_exposure,ordinary_garment_hem,plain_character_presentation_);
}

bool SceneRenderer::SetCharacterExpressionMix(std::span<const CharacterExpressionAmount> mix)
{
    if(RejectOwnedTrioLegacy())return false;
    return draw_character_ && character_.SetExpressionMix(mix);
}

bool SceneRenderer::SetCharacterPoseExpression(std::span<const CharacterMatrix> pose,std::span<const CharacterExpressionAmount> mix,
    bool preserve_garment_exposure,bool ordinary_garment_hem)
{
    if(RejectOwnedTrioLegacy())return false;
    return draw_character_ && character_.UpdatePoseExpression(pose,mix,preserve_garment_exposure,ordinary_garment_hem,plain_character_presentation_);
}

bool SceneRenderer::SetMotionSmear(std::optional<NativeSmearExposure::Sample> sample,float half_width,
    std::array<float,4> paint)
{
    if(RejectOwnedTrioLegacy())return false;
    motion_smear_.reset();
    if (!sample) return true;
    if (!draw_character_ || !bgfx::isValid(smear_program_) || !bgfx::isValid(smear_head_) ||
        !bgfx::isValid(smear_tail_) || !bgfx::isValid(smear_side_) || !bgfx::isValid(smear_paint_) ||
        !bgfx::isValid(actor_effect_exposure_) ||
        !std::isfinite(half_width) || half_width<.002F || half_width>.15F ||
        !std::ranges::all_of(paint,[](float t){ return std::isfinite(t) && t>=0.F && t<=1.F; })) return false;
    const auto& [a,b]=*sample;
    if (!std::ranges::all_of(a,[](float t){ return std::isfinite(t); }) ||
        !std::ranges::all_of(b,[](float t){ return std::isfinite(t); })) return false;
    const auto span=std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]);
    if (!std::isfinite(span) || span<.001F || span>.751F) return false;
    motion_smear_=sample;
    smear_width_=half_width;
    smear_color_=paint;
    return true;
}

bool SceneRenderer::SetSprintRibbon(std::span<const NativeRibbonHistory::Vertex> strip)
{
    if(RejectOwnedTrioLegacy())return false;
    ribbon_size_=0;
    if (strip.empty()) return true;
    if (!bgfx::isValid(ribbon_program_) || !bgfx::isValid(actor_effect_exposure_) ||
        strip.size()<4 || strip.size()>ribbon_.size() || strip.size()%2)
        return false;
    const auto unit=[](float v) { return std::isfinite(v) && v>=0.F && v<=1.F; };
    for (const auto& v:strip)
        if (!std::ranges::all_of(v.position,[](float p){return std::isfinite(p);}) ||
            !unit(v.across) || !unit(v.along) || !unit(v.opacity)) return false;
    std::ranges::copy(strip,ribbon_.begin());
    ribbon_size_=static_cast<std::uint32_t>(strip.size());
    return true;
}

void SceneRenderer::SubmitSprintRibbon(bgfx::ViewId view) const
{
    if (!ribbon_size_) return;
    bgfx::VertexLayout layout;
    layout.begin().add(bgfx::Attrib::Position,3,bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0,3,bgfx::AttribType::Float).end();
    if (bgfx::getAvailTransientVertexBuffer(ribbon_size_,layout)<ribbon_size_) return;
    bgfx::TransientVertexBuffer buffer;
    bgfx::allocTransientVertexBuffer(&buffer,ribbon_size_,layout);
    for (std::uint32_t i=0;i<ribbon_size_;++i)
    {
        const auto& v=ribbon_[i];
        const float packed[]{v.position[0],v.position[1],v.position[2],v.along,v.across,v.opacity};
        std::copy_n(reinterpret_cast<const std::uint8_t*>(packed),sizeof(packed),buffer.data+i*layout.getStride());
    }
    bgfx::setVertexBuffer(0,&buffer);
    // Use the current primary actor exposure on each draw, not the exposure
    // at trail creation. The ribbon is a non-emissive artistic motion mark.
    const auto& exposure=character_.Exposure();
    const float grade[]{exposure[0],exposure[1],exposure[2],1.F};
    bgfx::setUniform(actor_effect_exposure_,grade);
    // After opaque depth in a sequential view. Double-sided, no depth or stencil writes.
    bgfx::setState(color_writes | BGFX_STATE_DEPTH_TEST_LESS | BGFX_STATE_BLEND_ALPHA |
        BGFX_STATE_MSAA | BGFX_STATE_PT_TRISTRIP);
    bgfx::submit(view,ribbon_program_);
}

void SceneRenderer::SubmitMotionSmear(bgfx::ViewId view,const std::array<float,3>& eye,bool perspective) const
{
    if (!motion_smear_) return;
    const auto& [a,b]=*motion_smear_;
    const auto axis=bx::Vec3{b[0]-a[0],b[1]-a[1],b[2]-a[2]};
    const auto sight=perspective ? bx::Vec3{eye[0]-a[0],eye[1]-a[1],eye[2]-a[2]} :
        bx::Vec3{0.F,1.F,0.F}; // same top-down direction as the orthographic room view
    const auto across=bx::cross(axis,sight);
    const auto square=bx::dot(across,across);
    // An end-on streak has no area. Do not normalize a near-zero camera cross.
    if (!std::isfinite(square) || square<1.e-9F) return;
    const auto unit=bx::normalize(across);
    bgfx::VertexLayout layout;
    layout.begin().add(bgfx::Attrib::Position,3,bgfx::AttribType::Float).end();
    constexpr float profile[][3]={{0.F,-1.F,0.F},{0.F,1.F,0.F},{1.F,0.F,0.F}};
    if (bgfx::getAvailTransientVertexBuffer(3,layout)<3) return;
    bgfx::TransientVertexBuffer buffer;
    bgfx::allocTransientVertexBuffer(&buffer,3,layout);
    std::copy_n(reinterpret_cast<const std::uint8_t*>(profile),sizeof(profile),buffer.data);
    const float head[]{a[0],a[1],a[2],smear_width_},tail[]{b[0],b[1],b[2],0.F};
    const float side[]{unit.x,unit.y,unit.z,0.F};
    bgfx::setVertexBuffer(0,&buffer);
    bgfx::setUniform(smear_head_,head);
    bgfx::setUniform(smear_tail_,tail);
    bgfx::setUniform(smear_side_,side);
    bgfx::setUniform(smear_paint_,smear_color_.data());
    const auto& exposure=character_.Exposure();
    const float grade[]{exposure[0],exposure[1],exposure[2],1.F};
    bgfx::setUniform(actor_effect_exposure_,grade);
    // Depth-tested against scene and actor. This effect never modifies depth or stencil.
    bgfx::setState(color_writes | (smear_probe_depth_disabled_ ? BGFX_STATE_DEPTH_TEST_ALWAYS : BGFX_STATE_DEPTH_TEST_LESS) |
        BGFX_STATE_BLEND_ALPHA | BGFX_STATE_MSAA);
    bgfx::submit(view,smear_program_);
}

void SceneRenderer::ViewMatrices(int width, int height, bool perspective, float* view, float* projection) const
{
    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    if (perspective)
    {
        bx::mtxLookAt(view, {camera_.eye[0], camera_.eye[1], camera_.eye[2]},
            {camera_.target[0], camera_.target[1], camera_.target[2]});
        if(camera_.stereo && std::isfinite(camera_.stereo->horizontal_shift_tangent) &&
           std::abs(camera_.stereo->horizontal_shift_tangent)<=.2F &&
           std::isfinite(camera_.stereo->vertical_fov_degrees) &&
           camera_.stereo->vertical_fov_degrees>=35.F && camera_.stereo->vertical_fov_degrees<=90.F)
        {
            constexpr float near=.05F;
            const auto hh=near*std::tan(camera_.stereo->vertical_fov_degrees*.00872664625997F);
            const auto hw=hh*aspect,shift=near*camera_.stereo->horizontal_shift_tangent;
            bx::mtxProj(projection,hh,-hh,-hw+shift,hw+shift,near,120.F,bgfx::getCaps()->homogeneousDepth);
        }
        else bx::mtxProj(projection, 55.0F, aspect, 0.05F, 120.0F, bgfx::getCaps()->homogeneousDepth);
    }
    else
    {
        std::copy(std::begin(view_), std::end(view_), view);
        const float half_width = half_extent_ * std::max(aspect, 1.0F);
        const float half_height = half_extent_ * std::max(1.0F / aspect, 1.0F);
        bx::mtxOrtho(projection, -half_width, half_width, -half_height, half_height,
            0.01F, far_plane_, 0, bgfx::getCaps()->homogeneousDepth);
    }
}

std::optional<std::array<float,2>> SceneRenderer::ProjectViewport(std::uint16_t width, std::uint16_t height,
    const std::array<float,3>& world) const
{
    if (!width || !height || !bgfx::isValid(program_)) return std::nullopt;
    float view[16], projection[16], combined[16], clip[4];
    ViewMatrices(width,height,camera_.follow,view,projection);
    bx::mtxMul(combined,view,projection);
    const float point[]{world[0],world[1],world[2],1.F};
    bx::vec4MulMtx(clip,point,combined);
    if (!std::isfinite(clip[0]) || !std::isfinite(clip[1]) ||
        !std::isfinite(clip[2]) || !std::isfinite(clip[3]) || clip[3] <= 0 ||
        clip[2] < (bgfx::getCaps()->homogeneousDepth ? -clip[3] : 0.F) || clip[2] > clip[3])
        return std::nullopt;
    return std::array{0.5F + 0.5F * clip[0] / clip[3], 0.5F - 0.5F * clip[1] / clip[3]};
}

std::optional<std::size_t> SceneRenderer::PickViewportDoor(const SceneGeometry& geometry,
    std::uint16_t width, std::uint16_t height, float x, float y) const
{
    const auto target=PickViewportObject(geometry,{},width,height,x,y);
    return target && target->kind==ViewportPick::Kind::Door ? std::optional{target->index} : std::nullopt;
}

std::optional<SceneRenderer::ViewportPick> SceneRenderer::PickViewportObject(const SceneGeometry& geometry,
    std::span<const std::size_t> static_triangle_starts,
    std::uint16_t width, std::uint16_t height, float x, float y) const
{
    if (OwnsCompleteScene()||!width || !height || !(x >= 0 && x < 1 && y >= 0 && y < 1) ||
        (doors_.empty() && static_triangle_starts.empty()) || !bgfx::isValid(program_))
        return std::nullopt;
    float view[16], projection[16], combined[16], inverse[16];
    ViewMatrices(width, height, camera_.follow, view, projection);
    bx::mtxMul(combined, view, projection);
    bx::mtxInverse(inverse, combined);
    const float clip_x = 2 * x - 1, clip_y = 1 - 2 * y;
    const auto start = bx::mulH({clip_x, clip_y, bgfx::getCaps()->homogeneousDepth ? -1.F : 0.F}, inverse);
    const auto end = bx::mulH({clip_x, clip_y, 1.F}, inverse);
    const auto segment = bx::sub(end, start);
    // Test a finite near-to-far segment in each box's local space. The rigid
    // model matrix is the same transform used by DrawBox.
    float nearest = 1.F;
    std::optional<ViewportPick> picked;
    for (std::size_t i = 0; i < doors_.size(); ++i)
    {
        const auto& pose = doors_[i];
        float model[16], world_to_box[16];
        bx::mtxSRT(model, door_half_size[0], door_half_size[1], door_half_size[2],
            0, pose.yaw, 0, pose.center[0], pose.center[1], pose.center[2]);
        bx::mtxInverse(world_to_box, model);
        const auto local = bx::mulH(start, world_to_box);
        const auto delta = bx::sub(bx::mulH(end, world_to_box), local);
        const float origins[]{local.x, local.y, local.z};
        const float directions[]{delta.x, delta.y, delta.z};
        float lo = -std::numeric_limits<float>::infinity(), hi = std::numeric_limits<float>::infinity();
        for (int axis = 0; axis < 3; ++axis)
        {
            if (std::abs(directions[axis]) < 1e-7F)
            {
                if (std::abs(origins[axis]) > 1.F + 1e-6F) { hi = -std::numeric_limits<float>::infinity(); break; }
                continue;
            }
            const float a = (-1.F - origins[axis]) / directions[axis];
            const float b = (1.F - origins[axis]) / directions[axis];
            lo = std::max(lo, std::min(a,b));
            hi = std::min(hi, std::max(a,b));
        }
        // From inside a box at the near plane, pick its visible exit, not the clipped face.
        if (hi >= std::max(lo, 0.F))
        {
            const auto hit = lo < 0.F ? hi : lo;
            if (hit < nearest) { nearest = hit; picked = ViewportPick{ViewportPick::Kind::Door,i}; }
        }
    }
    if (!picked && static_triangle_starts.empty()) return std::nullopt;

    // GLB triangles use two-sided rendering and draw before the doors. An
    // equal-depth static surface therefore also hides the authoring proxy.
    const auto point = [&](int index) {
        const auto offset = static_cast<std::size_t>(index) * 3;
        return bx::Vec3{geometry.positions[offset], geometry.positions[offset+1], geometry.positions[offset+2]};
    };
    const auto& triangles = geometry.triangles;
    float nearest_triangle=1.F;
    std::optional<std::size_t> triangle_index;
    for (std::size_t i = 0; i + 2 < triangles.size(); i += 3)
    {
        if (geometry.background && geometry.background->ContainsTriangle(i)) continue;
        const auto a = point(triangles[i]);
        const auto ab = bx::sub(point(triangles[i+1]), a);
        const auto ac = bx::sub(point(triangles[i+2]), a);
        if (const auto normal = bx::cross(ab,ac); bx::dot(normal,normal) <= 1e-12F) continue;
        const auto p = bx::cross(segment, ac);
        const float det = bx::dot(ab,p);
        if (std::abs(det) < 1e-8F) continue;
        const auto offset = bx::sub(start,a);
        const float u = bx::dot(offset,p) / det;
        if (u < 0 || u > 1) continue;
        const auto q = bx::cross(offset,ab);
        const float v = bx::dot(segment,q) / det;
        if (v < 0 || u + v > 1) continue;
        const float t = bx::dot(ac,q) / det;
        if (t >= 0 && t <= 1.F && (!triangle_index || t < nearest_triangle))
        {
            nearest_triangle=t;
            triangle_index=i;
        }
    }
    if (!triangle_index || (picked && nearest_triangle > nearest + 1e-6F)) return picked;
    const auto after=std::ranges::upper_bound(static_triangle_starts,*triangle_index);
    if (after==static_triangle_starts.begin()) return std::nullopt;
    return ViewportPick{ViewportPick::Kind::StaticInstance,
        static_cast<std::size_t>(after-static_triangle_starts.begin()-1)};

}

bool SceneRenderer::Draw(bgfx::ViewId view, int width, int height, bool has_stencil,bool hard_depth_only,bgfx::TextureHandle hard_depth,float outline_raster_scale,
    const CharacterGpu::CameraGeometry* geometry,bool include_actor_bangs,const PairDrawContext* pair,const TrioDrawContext* trio,
    std::span<const ActorDrawContext> bounded,unsigned bounded_excluded_owner) const
{
    if(eye_overlay_submission_failed_)return false; // sticky until explicit frame boundary
    const auto state = (hard_depth_only ? 0 : color_writes) | BGFX_STATE_WRITE_Z |
        BGFX_STATE_DEPTH_TEST_LESS | BGFX_STATE_MSAA;
    const bool display_scene = hard_depth_only || view == NativeWindowSceneView || view == viewport_view ||
        view==fate::npr::window_raster_color||view==stereo_scene_views[0]||view==stereo_scene_views[1]||(pair&&view==actor_pair_scene_view)||trio||!bounded.empty();
    const bool perspective = camera_.follow && (display_scene || camera_probe_);
    float camera_view[16], projection[16];
    // Eye projection remains independent; artistic camera-dependent shape and
    // material decisions use one observer origin to avoid binocular rivalry.
    const auto eye = perspective ? (camera_.stereo?camera_.stereo->observer_eye:camera_.eye) : std::array{0.F,1.F,0.F};
    const auto forward = perspective ? std::array{camera_.target[0]-camera_.eye[0],
        camera_.target[1]-camera_.eye[1],camera_.target[2]-camera_.eye[2]} : std::array{0.F,-1.F,0.F};
    const auto reject_order=[&]() {
        if(!eye_overlay_submission_failed_)std::cerr<<"Native eye overlay order rejected; no legacy alpha fallback.\n";
        eye_overlay_submission_failed_=true;
        return false;
    };
    // Adapt original single/pair routes to the same bounded actor stages.
    // Trio supplies explicit slots and per-owner sampled depth.
    std::array<ActorDrawContext,4> list{};
    std::size_t actor_count=0;
    if(!bounded.empty()){
        if(trio||pair||bounded.size()>list.size()||
            (hard_depth_only?(!owned_bounded_tagged_mode_||!bounded_excluded_owner||bounded_excluded_owner>bounded.size()):bounded_excluded_owner!=0))
            return false;
        std::ranges::copy(bounded,list.begin());actor_count=bounded.size();
    }
    else if(trio){std::ranges::copy(trio->actors,list.begin());actor_count=trio->actors.size();}
    else
    {
        if(draw_character_)list[actor_count++]={&character_,character_position_,character_yaw_,1,
            !pair||pair->primary_reveal,geometry,hard_depth};
        if(pair)list[actor_count++]={pair->second->actor,pair->second->position,pair->second->yaw,2,
            pair->second->reveal,pair->geometry,pair->hard_depth};
    }
    const auto actors=std::span(list).first(actor_count);
    const unsigned excluded_owner=!bounded.empty()?bounded_excluded_owner:trio?trio->excluded_bangs_owner:
        (include_actor_bangs?(pair?2U:0U):1U);
    if(!hard_depth_only&&display_scene&&draw_character_&&character_transparency_enabled_)
        for(const auto& a:actors)if(!a.actor->CanOrderEyeOverlays(a.position,a.yaw,eye,forward,a.geometry))
            return reject_order();
    ViewMatrices(width,height,perspective,camera_view,projection);
    bgfx::setViewTransform(view, camera_view, projection);
    const auto submit_static=[&](const StaticColorDrawRange& batch) {
        bgfx::setVertexBuffer(0,vertices_,batch.first,batch.count);
        BindColor(batch.color.data(),"Stone","",nullptr,batch.background);
        const bool textured=!hard_depth_only && bgfx::isValid(batch.texture);
        const bool receive_shadow=scene_shadow_active_ && !hard_depth_only && !batch.blended && !batch.background;
        if (receive_shadow) BindSceneShadow();
        if (textured)
        {
            const std::array blend{batch.blended?1.F:0.F,0.F,0.F,0.F};
            bgfx::setUniform(static_blend_,blend.data());
            bgfx::setTexture(0,static_albedo_,batch.texture,batch.sampler);
        }
        bgfx::setState(batch.blended ? color_writes | BGFX_STATE_DEPTH_TEST_LESS | BGFX_STATE_MSAA |
            BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_SRC_ALPHA,BGFX_STATE_BLEND_INV_SRC_ALPHA,
                BGFX_STATE_BLEND_ONE,BGFX_STATE_BLEND_INV_SRC_ALPHA)
            : batch.background ? color_writes | BGFX_STATE_DEPTH_TEST_LESS | BGFX_STATE_MSAA : state);
        bgfx::submit(view,receive_shadow ? SceneShadowReceiverProgram(textured)
            : (textured ? static_texture_program_ : program_));
    };
    if (bgfx::isValid(vertices_))
    {
        if (perspective && !hard_depth_only)
            for (const auto& batch : static_color_draws_)
                if (batch.background) submit_static(batch);
        for (const auto& batch : static_color_draws_)
            if (!batch.blended && !batch.background) submit_static(batch);
    }
    // Keep the original fixed pixel probe scoped to door 0; presented scene draws each door.
    const auto visible_doors = display_scene ? doors_.size() : std::min<std::size_t>(doors_.size(),1);
    for (std::size_t door = 0; door < visible_doors; ++door)
    {
        float door_color[]{0.875F, 0.5F, 0.125F, 1.0F};
        if (display_scene && door<door_use_feedback_.size())
        {
            const auto& pulse=door_use_feedback_[door];
            if (pulse.remaining>0.F)
            {
                const float fade=pulse.remaining/pulse.duration;
                for (unsigned channel=0;channel<3;++channel)
                    door_color[channel]=std::lerp(door_color[channel],pulse.color[channel],fade);
            }
        }
        DrawBox(view,state,doors_[door],door_half_size,door_color,"Wood",
            owned_dynamic_shadow_layout_&&scene_shadow_active_&&!hard_depth_only);
    }
    struct ActorLighting
    {
        std::array<float,3> direction;
        std::optional<std::array<float,3>> face;
    };
    std::array<ActorLighting,4> lighting{};
    for(std::size_t i=0;i<actor_count;++i)
    {
        auto& l=lighting[i];const auto& a=actors[i];
        l.direction=plain_character_presentation_?light_direction_:actor_light_direction_.value_or(light_direction_);
        if(display_scene&&!plain_character_presentation_)
        {
            float model[16];bx::mtxSRT(model,1,1,1,0,a.yaw,0,0,0,0);
            if(actor_light_direction_&&actor_light_space_!=ActorKeySpace::World)
                l.direction=ResolveActorKeyDirection(actor_light_space_,l.direction,camera_view,model);
            if(face_key_)l.face=ResolveActorKeyDirection(face_key_->space,face_key_->direction,camera_view,model);
        }
    }
    const auto submit_actor=[&](std::size_t i,bool transparent,CharacterGpu::Pass pass) {
        const auto& a=actors[i];const auto& l=lighting[i];
        const std::array settings{1.F/width,1.F/height,bgfx::getCaps()->originBottomLeft ? 1.F : 0.F,1.F};
        const bool styled=!plain_character_presentation_;
        const bool static_mask=a.actor->static_asset_&&a.actor->static_asset_->AuthoredFaceOwnership();
        std::optional<CharacterGpu::StaticFaceOwnershipLight> ownership_light;
        if(styled&&static_mask&&l.face)
            ownership_light=CharacterGpu::StaticFaceOwnershipLight{*l.face,face_key_->tint_linear.value_or(std::array{1.F,1.F,1.F})};
        return a.actor->Submit(view,a.position,a.yaw,eye,forward,transparent,
            styled&&character_eye_detail_enabled_,styled&&character_hair_detail_enabled_,
            styled&&character_face_detail_enabled_,perspective,
            [this,&l,static_mask](const float* color,const char* semantic,const char* region) {
                const bool face=!static_mask&&l.face&&std::string_view(semantic)=="Skin"&&std::string_view(region)=="Face";
                if(face&&face_key_->tint_linear)
                {
                    const auto& t=*face_key_->tint_linear;
                    const float graded[]{color[0]*t[0],color[1]*t[1],color[2]*t[2],color[3]};
                    BindColor(graded,semantic,region,&*l.face);
                }
                else BindColor(color,semantic,region,face?&*l.face:&l.direction);
            },pass,a.hard_depth,settings,a.geometry,styled,a.owner,styled,ownership_light?&*ownership_light:nullptr);
    };
    if(display_scene)
        for(std::size_t i=0;i<actor_count;++i)
            if(!submit_actor(i,false,hard_depth_only?
                (actors[i].owner==excluded_owner?CharacterGpu::Pass::HardDepth:CharacterGpu::Pass::HardDepthAll):
                CharacterGpu::Pass::Color))return reject_order();
    if (player_ && ((display_scene && !character_represents_player_) || (!display_scene && camera_probe_)))
    {
        constexpr float player_color[]{0.85F, 0.32F, 0.88F, 1.0F};
        DrawBox(view, state, *player_, {player_radius, player_half_height, player_radius}, player_color, "Cloth");
    }
    if (hard_depth_only) return true;
    if (anime_enabled_ && outline_enabled_)
    {
        if (display_scene && draw_character_ && has_stencil && !plain_character_presentation_ && actor_outline_review_enabled_)
        {
            const auto outline=[&](std::size_t i,CharacterGpu::OutlinePass pass){
                const auto& a=actors[i];
                a.actor->SubmitOutline(view,a.position,a.yaw,width,height,lighting[i].direction,
                    actor_outline_style_,eye,perspective,outline_raster_scale,a.geometry,pass);
            };
            if(actor_count==1)outline(0,CharacterGpu::OutlinePass::Both);
            else for(const auto pass:{CharacterGpu::OutlinePass::Coverage,CharacterGpu::OutlinePass::Hull})
                for(std::size_t i=0;i<actor_count;++i)outline(i,pass);
        }
        for (std::size_t door = 0; door < visible_doors; ++door)
            DrawOutline(view, width, height, doors_[door], door_half_size,outline_raster_scale);
        if (player_ && display_scene && !character_represents_player_)
        {
            DrawOutline(view, width, height, *player_, {player_radius, player_half_height, player_radius},outline_raster_scale);
        }
    }
    if (display_scene && draw_character_ && character_transparency_enabled_)
    {
        // All owner marking is global before any transparent/reveal pass.
        for(std::size_t i=0;i<actor_count;++i)
            if(bgfx::isValid(actors[i].hard_depth)&&!submit_actor(i,false,CharacterGpu::Pass::BangsStencil))return reject_order();
        std::array<std::size_t,4> order{0,1,2,3};
        const auto depth=[&](std::size_t i){const auto& p=actors[i].position;
            return p[0]*camera_view[2]+p[1]*camera_view[6]+p[2]*camera_view[10];};
        std::stable_sort(order.begin(),order.begin()+actor_count,[&](auto a,auto b){return depth(a)>depth(b);});
        for(std::size_t j=0;j<actor_count;++j)
            if(!submit_actor(order[j],true,CharacterGpu::Pass::Color))return reject_order();
        for(std::size_t i=0;i<actor_count;++i)
            if(actors[i].reveal&&bgfx::isValid(actors[i].hard_depth)&&
                !submit_actor(i,true,CharacterGpu::Pass::Reveal))return reject_order();
    }
    if (bgfx::isValid(vertices_))
    {
        std::vector<const StaticColorDrawRange*> blended;
        for (const auto& batch:static_color_draws_)
            if (batch.blended && batch.color[3]>0.F) blended.push_back(&batch);
        const auto depth=[&](const auto* batch) {
            const auto& p=batch->centroid;
            return p[0]*camera_view[2]+p[1]*camera_view[6]+p[2]*camera_view[10];
        };
        std::stable_sort(blended.begin(),blended.end(),[&](const auto* a,const auto* b) {return depth(a)>depth(b);});
        for (const auto* batch:blended) submit_static(*batch);
    }
    if (display_scene && anime_enabled_ && draw_character_ && !plain_character_presentation_)
    {
        SubmitMotionSmear(view,eye,perspective);
        SubmitSprintRibbon(view);
    }
    return true;
}

void SceneRenderer::DrawBox(bgfx::ViewId view, std::uint64_t state, const DoorPose& pose,
    const std::array<float, 3>& half_size, const float* color, const char* semantic,bool receive_world_shadow) const
{
    float model[16];
    bx::mtxSRT(model, half_size[0], half_size[1], half_size[2], 0, pose.yaw, 0,
        pose.center[0], pose.center[1], pose.center[2]);
    bgfx::setTransform(model);
    bgfx::setVertexBuffer(0, box_vertices_);
    BindColor(color,semantic);
    if(receive_world_shadow)BindSceneShadow();
    bgfx::setState(state);
    bgfx::submit(view,receive_world_shadow?SceneShadowReceiverProgram(false):program_);
}

bool SceneRenderer::SupportsCharacterFaceLayerPreview() const
{
    return viewport_samples_==1U && bgfx::getRendererType()==bgfx::RendererType::Vulkan &&
        anime_enabled_ && character_transparency_enabled_ && HasCharacterFaceLayers();
}

bool SceneRenderer::CanRevealFaceLayers() const
{
    // Fail closed on backends without the validated stencil + sampled depth path.
    return bgfx::getRendererType()==bgfx::RendererType::Vulkan && anime_enabled_ && !plain_character_presentation_ &&
        character_face_layers_enabled_ && character_transparency_enabled_ && HasCharacterFaceLayers();
}

CharacterGpu::CameraGeometry SceneRenderer::BuildCharacterCameraGeometry(
    std::vector<CharacterGpu::CameraMorphEvaluation>* evaluations) const
{
    if (!character_camera_morph_enabled_ || plain_character_presentation_) return {};
    return character_.BuildCameraGeometry(character_position_,character_yaw_,camera_.stereo?camera_.stereo->observer_eye:camera_.eye,camera_.follow,evaluations);
}

void SceneRenderer::Submit(int width, int height, bool draw_window)
{
    if(RejectOwnedTrioLegacy())return;
    if(trio_diagnostic_){additional_submission_failed_=true;return;}
    if(eye_overlay_submission_failed_)return;
    additional_submission_failed_=false;
    SubmitSceneShadow(additional_actor_?&additional_binding_:nullptr);
    bool resolved_window=false;
    if (draw_window && runtime_supersample_ && width>0 && height>0 &&
        width<=65535 && height<=65535 && SupportsRuntimeSupersampling())
    {
        const auto texture=SubmitWindowRasterViewport(window_supersample_target_,width,height);
        if(eye_overlay_submission_failed_)return;
        resolved_window=window_supersample_target_.Width()==unsigned(width)*2 &&
            window_supersample_target_.Height()==unsigned(height)*2 &&
            ResolveScene(texture,BGFX_INVALID_HANDLE,static_cast<std::uint16_t>(width),static_cast<std::uint16_t>(height),
                fate::npr::window_raster_resolve);
    }
    if (draw_window)
    {
        if (resolved_window && (!runtime_supersample_active_ || runtime_resolved_width_!=unsigned(width) ||
            runtime_resolved_height_!=unsigned(height)))
        {
            runtime_supersample_warned_=false;
            runtime_resolved_width_=static_cast<unsigned>(width);
            runtime_resolved_height_=static_cast<unsigned>(height);
            std::cout << "Native runtime 2x linear resolve active: " << width << 'x' << height << '\n';
        }
        runtime_supersample_active_=resolved_window;
    }
    if (draw_window && runtime_supersample_ && !resolved_window && !runtime_supersample_warned_)
    {
        std::cerr << "Runtime 2x resolve unavailable for this viewport; using ordinary stencil scene.\n";
        runtime_supersample_warned_=true;
    }
    if(draw_window&&!resolved_window&&additional_actor_)
    {
        additional_submission_failed_=!SubmitOwnedActorWindow(width,height);
    }
    else if (draw_window && !resolved_window)
    {
        const auto geometry=BuildCharacterCameraGeometry();
        const auto hard=width>0 && height>0 && CanRevealFaceLayers() ?
            SubmitCharacterOccluderDepth(NativeWindowOccluderView,window_character_occlusion_,
                static_cast<std::uint32_t>(width),static_cast<std::uint32_t>(height),&geometry) :
            bgfx::TextureHandle BGFX_INVALID_HANDLE;
        if(!Draw(NativeWindowSceneView,width,height,true,false,hard,1.F,&geometry))return;
    }
    if (bgfx::isValid(probe_target_.Framebuffer()) && !probe_submitted_)
    {
        if(!Draw(probe_view, probe_size, probe_size))return;
        bgfx::blit(copy_view, {.handle = readback_}, {.handle = probe_target_.Color()});
        probe_submitted_ = true;
    }
}

bgfx::TextureHandle SceneRenderer::SubmitCharacterOccluderDepth(bgfx::ViewId earlier_view,
    SceneViewportTarget& target,std::uint32_t width,std::uint32_t height,const CharacterGpu::CameraGeometry* geometry,bool include_actor_bangs)
{
    if(RejectOwnedTrioLegacy())return BGFX_INVALID_HANDLE;
    if (trio_diagnostic_||eye_overlay_submission_failed_||!bgfx::isValid(program_) || !draw_character_ || !target.Resize(width,height)) return BGFX_INVALID_HANDLE;
    const auto depth=target.SampledDepth();
    if (!bgfx::isValid(depth)) return BGFX_INVALID_HANDLE;
    bgfx::setViewName(earlier_view,"Fate hard occluder depth");
    bgfx::setViewMode(earlier_view,bgfx::ViewMode::Sequential);
    bgfx::setViewFrameBuffer(earlier_view,target.Framebuffer());
    bgfx::setViewRect(earlier_view,0,0,target.Width(),target.Height());
    bgfx::setViewClear(earlier_view,BGFX_CLEAR_DEPTH,0,1.F);
    bgfx::touch(earlier_view);
    const auto independent=geometry ? CharacterGpu::CameraGeometry{} :
        BuildCharacterCameraGeometry();
    if(!Draw(earlier_view,target.Width(),target.Height(),false,true,BGFX_INVALID_HANDLE,1.F,geometry ? geometry : &independent,include_actor_bangs))return BGFX_INVALID_HANDLE;
    return depth;
}

bool SceneRenderer::SupportsRuntimeSupersampling() const
{
    return viewport_samples_==1U && bgfx::getRendererType()==bgfx::RendererType::Vulkan && anime_enabled_;
}
bool SceneRenderer::SupportsSupersampledViewport() const
{
    return SupportsRuntimeSupersampling() && outline_enabled_;
}

bgfx::TextureHandle SceneRenderer::SubmitViewport(SceneViewportTarget& target,
    std::uint32_t width, std::uint32_t height,bool supersample_preview,
    std::vector<CharacterGpu::CameraMorphEvaluation>* evaluations,bool runtime_request)
{
    return SubmitViewportRoute(target,width,height,supersample_preview,evaluations,runtime_request,false);
}

bgfx::TextureHandle SceneRenderer::SubmitWindowRasterViewport(SceneViewportTarget& target,
    std::uint32_t width,std::uint32_t height)
{
    return SubmitViewportRoute(target,width,height,true,nullptr,true,true);
}

bgfx::TextureHandle SceneRenderer::SubmitViewportRoute(SceneViewportTarget& target,std::uint32_t width,
    std::uint32_t height,bool supersample_preview,std::vector<CharacterGpu::CameraMorphEvaluation>* evaluations,
    bool runtime_request,bool window_raster)
{
    if(RejectOwnedTrioLegacy())return BGFX_INVALID_HANDLE;
    if(trio_diagnostic_)return BGFX_INVALID_HANDLE;
    if (eye_overlay_submission_failed_||!bgfx::isValid(program_)) return BGFX_INVALID_HANDLE;
    const auto caps=bgfx::getCaps();
    if(!caps||(window_raster&&!fate::npr::SupportsWindowRasterSlots(caps->limits.maxViews)))return BGFX_INVALID_HANDLE;
    const auto cap=caps->limits.maxTextureSize;
    const auto color_view=window_raster?fate::npr::window_raster_color:viewport_view;
    const auto depth_view=window_raster?fate::npr::window_raster_depth:viewport_occluder_view;
    auto& occlusion=window_raster?window_raster_occlusion_:character_occlusion_;

    if(additional_actor_)
    {
        if(caps->limits.maxViews<=actor_shadow_view||!width||!height||width>65535||height>65535)
            return BGFX_INVALID_HANDLE;
        const bool doubled=supersample_preview&&(runtime_request?SupportsRuntimeSupersampling():SupportsSupersampledViewport())&&
            width<=cap/2U&&height<=cap/2U&&std::uint64_t(width)*height<=1280ULL*800;
        if(window_raster&&!doubled)return BGFX_INVALID_HANDLE;
        const auto texture=SubmitActorPairViewportViews(target,static_cast<std::uint16_t>(doubled?width*2:width),
            static_cast<std::uint16_t>(doubled?height*2:height),additional_binding_,true,depth_view,
            window_raster?fate::npr::window_raster_peer_depth:owned_pair_secondary_view,color_view,doubled?2.F:1.F,evaluations);
        additional_submission_failed_=!bgfx::isValid(texture);
        return texture;
    }
    // This is a bounded editor preview, not a global device MSAA setting.
    // Reject oversized requests before multiplication and fall back to 1x.
    constexpr std::uint64_t preview_pixel_budget=1280ULL*800;
    const bool doubled=supersample_preview && (runtime_request ? SupportsRuntimeSupersampling() : SupportsSupersampledViewport()) &&
        width && height && width<=cap/2U && height<=cap/2U &&
        std::uint64_t(width)*height<=preview_pixel_budget &&
        target.Resize(width*2,height*2,draw_character_,1) && (!draw_character_ || target.HasStencil()) &&
        (!CanRevealFaceLayers() || (occlusion.Resize(width*2,height*2) &&
            bgfx::isValid(occlusion.SampledDepth())));
    if(window_raster&&!doubled)return BGFX_INVALID_HANDLE;
    if (!doubled && !target.Resize(width,height,draw_character_,viewport_samples_)) return BGFX_INVALID_HANDLE;
    SubmitSceneShadow();
    if(window_raster){OrderShadowViews();window_raster_submitted_=true;}
    bgfx::setViewName(color_view,window_raster?"Fate dedicated runtime window raster":"Fate scene viewport");
    bgfx::setViewMode(color_view, bgfx::ViewMode::Sequential);
    bgfx::setViewFrameBuffer(color_view, target.Framebuffer());
    bgfx::setViewRect(color_view, 0, 0, target.Width(), target.Height());
    const auto clear = BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH | (target.HasStencil() ? BGFX_CLEAR_STENCIL : 0);
    bgfx::setViewClear(color_view,clear,scene_clear_color,1.F,0);
    bgfx::touch(color_view); // A truly empty scene still needs a cleared frame.
    const auto geometry=BuildCharacterCameraGeometry(evaluations);
    const bool use_layers=CanRevealFaceLayers() && target.HasStencil() && viewport_samples_==1U;
    const auto hard_depth=use_layers ? SubmitCharacterOccluderDepth(depth_view,occlusion,
        target.Width(),target.Height(),&geometry) : bgfx::TextureHandle BGFX_INVALID_HANDLE;
    if(!Draw(color_view,target.Width(),target.Height(),target.HasStencil(),false,hard_depth,doubled ? 2.F : 1.F,&geometry))return BGFX_INVALID_HANDLE;
    return target.Color();
}

bool SceneRenderer::SubmitOwnedActorWindow(int width,int height)
{
    if(RejectOwnedTrioLegacy())return false;
    if(eye_overlay_submission_failed_)return false;
    const auto caps=bgfx::getCaps();
    if(!caps||caps->limits.maxViews<=actor_shadow_view||!additional_actor_||width<=0||height<=0||
       width>65535||height>65535||viewport_samples_!=1U||bgfx::getRendererType()!=bgfx::RendererType::Vulkan||
       std::uint64_t(width)*height>4ULL*1280*800)
        return false;
    const bool layers=anime_enabled_&&!plain_character_presentation_&&character_face_layers_enabled_&&
        character_transparency_enabled_&&(character_.HasFaceLayers()||additional_actor_->HasFaceLayers());
    if(layers&&(!window_character_occlusion_.Resize(width,height)||!owned_pair_window_secondary_depth_.Resize(width,height)||
        !bgfx::isValid(window_character_occlusion_.SampledDepth())||
        !bgfx::isValid(owned_pair_window_secondary_depth_.SampledDepth())))return false;
    SubmitSceneShadow(&additional_binding_);
    if(scene_shadow_style_&&scene_shadow_style_->actor_cast&&!actor_shadow_active_)return false;
    OrderOwnedPairViews();
    const auto a=BuildCharacterCameraGeometry();
    const auto b=character_camera_morph_enabled_&&!plain_character_presentation_?
        additional_actor_->BuildCameraGeometry(additional_binding_.position,additional_binding_.yaw,camera_.stereo?camera_.stereo->observer_eye:camera_.eye,camera_.follow):
        CharacterGpu::CameraGeometry{};
    PairDrawContext pair{&additional_binding_,&b,BGFX_INVALID_HANDLE,true};
    auto setup=[&](bgfx::ViewId view,SceneViewportTarget& depth){
        bgfx::setViewMode(view,bgfx::ViewMode::Sequential);
        bgfx::setViewFrameBuffer(view,depth.Framebuffer());
        bgfx::setViewRect(view,0,0,static_cast<std::uint16_t>(width),static_cast<std::uint16_t>(height));
        bgfx::setViewClear(view,BGFX_CLEAR_DEPTH,0,1.F);bgfx::touch(view);
    };
    if(layers)
    {
        setup(NativeWindowOccluderView,window_character_occlusion_);
        if(!Draw(NativeWindowOccluderView,width,height,false,true,BGFX_INVALID_HANDLE,1.F,&a,false,&pair))return false;
        setup(owned_pair_window_secondary_view,owned_pair_window_secondary_depth_);
        if(!Draw(owned_pair_window_secondary_view,width,height,false,true,BGFX_INVALID_HANDLE,1.F,&a,true,&pair))return false;
        pair.hard_depth=owned_pair_window_secondary_depth_.SampledDepth();
    }
    owned_pair_window_submitted_=true;
    return Draw(NativeWindowSceneView,width,height,true,false,layers?window_character_occlusion_.SampledDepth():
        bgfx::TextureHandle BGFX_INVALID_HANDLE,1.F,&a,false,&pair);
}

bgfx::TextureHandle SceneRenderer::SubmitActorPairViewport(SceneViewportTarget& target,
    std::uint16_t width,std::uint16_t height,const ActorPairSubmission& secondary,bool primary_reveal)
{
    return SubmitActorPairViewportViews(target,width,height,secondary,primary_reveal,13,14,actor_pair_scene_view);
}

bgfx::TextureHandle SceneRenderer::SubmitActorPairViewportViews(SceneViewportTarget& target,
    std::uint16_t width,std::uint16_t height,const ActorPairSubmission& secondary,bool primary_reveal,
    bgfx::ViewId primary_view,bgfx::ViewId secondary_view,bgfx::ViewId scene_view,float raster_scale,
    std::vector<CharacterGpu::CameraMorphEvaluation>* evaluations)
{
    if(RejectOwnedTrioLegacy())return BGFX_INVALID_HANDLE;
    if(trio_diagnostic_)return BGFX_INVALID_HANDLE;
    // Bounded paired mono viewport; unsupported stereo or MSAA behavior is not silently omitted.
    const bool window_raster=scene_view==fate::npr::window_raster_color;
    const bool owned=scene_view==viewport_view||window_raster;
    auto& primary_depth=window_raster?window_raster_occlusion_:(owned?owned_pair_primary_depth_:pair_primary_depth_);
    auto& secondary_depth=window_raster?window_raster_peer_occlusion_:(owned?owned_pair_secondary_depth_:pair_secondary_depth_);
    if(eye_overlay_submission_failed_)return BGFX_INVALID_HANDLE;
    const auto caps=bgfx::getCaps();
    if(!caps||caps->limits.maxViews<=actor_pair_scene_view||!draw_character_||
        !secondary.actor||secondary.actor==&character_||!std::isfinite(secondary.yaw)||
        !std::ranges::all_of(secondary.position,[](float v){return std::isfinite(v);})||
        !width||!height||viewport_samples_!=1U||bgfx::getRendererType()!=bgfx::RendererType::Vulkan||
        !bgfx::isValid(program_)||
        (raster_scale!=1.F&&raster_scale!=2.F)||
        std::uint64_t(width)*height>(raster_scale==2.F?4ULL:1ULL)*1280*800||
        !target.Resize(width,height,true,1)||!target.HasStencil())
        return BGFX_INVALID_HANDLE;
    const bool layers=anime_enabled_&&!plain_character_presentation_&&character_face_layers_enabled_&&
        character_transparency_enabled_&&(character_.HasFaceLayers()||secondary.actor->HasFaceLayers());
    if(layers&&(!primary_depth.Resize(width,height)||!secondary_depth.Resize(width,height)||
        !bgfx::isValid(primary_depth.SampledDepth())||!bgfx::isValid(secondary_depth.SampledDepth())))
        return BGFX_INVALID_HANDLE;
    SubmitSceneShadow(&secondary);
    if(scene_shadow_style_&&scene_shadow_style_->actor_cast&&!actor_shadow_active_)
        return BGFX_INVALID_HANDLE;
    if(owned)OrderOwnedPairViews();
    const auto a=BuildCharacterCameraGeometry(evaluations);
    const auto b=character_camera_morph_enabled_&&!plain_character_presentation_ ?
        secondary.actor->BuildCameraGeometry(secondary.position,secondary.yaw,camera_.stereo?camera_.stereo->observer_eye:camera_.eye,camera_.follow) :
        CharacterGpu::CameraGeometry{};
    PairDrawContext pair{&secondary,&b,BGFX_INVALID_HANDLE,primary_reveal};
    const auto setup=[&](bgfx::ViewId id,SceneViewportTarget& surface,bool color) {
        bgfx::setViewMode(id,bgfx::ViewMode::Sequential);
        bgfx::setViewFrameBuffer(id,surface.Framebuffer());
        bgfx::setViewRect(id,0,0,width,height);
        bgfx::setViewClear(id,color?(BGFX_CLEAR_COLOR|BGFX_CLEAR_DEPTH|BGFX_CLEAR_STENCIL):BGFX_CLEAR_DEPTH,
            scene_clear_color,1.F,0);
        bgfx::touch(id);
    };
    if(layers)
    {
        setup(primary_view,primary_depth,false);
        if(!Draw(primary_view,width,height,false,true,BGFX_INVALID_HANDLE,1.F,&a,false,&pair))return BGFX_INVALID_HANDLE;
        setup(secondary_view,secondary_depth,false);
        if(!Draw(secondary_view,width,height,false,true,BGFX_INVALID_HANDLE,1.F,&a,true,&pair))return BGFX_INVALID_HANDLE;
        pair.hard_depth=secondary_depth.SampledDepth();
    }
    setup(scene_view,target,true);
    if(window_raster)window_raster_submitted_=true;
    else if(owned)owned_pair_view_submitted_=true;
    else pair_view_submitted_=true;
    if(!Draw(scene_view,width,height,true,false,layers?primary_depth.SampledDepth():
        bgfx::TextureHandle BGFX_INVALID_HANDLE,raster_scale,&a,false,&pair))return BGFX_INVALID_HANDLE;
    return target.Color();
}

std::optional<std::array<bgfx::TextureHandle,2>> SceneRenderer::SubmitStereoInspectionPair(
    std::array<SceneViewportTarget,2>& targets,const CameraPlacement& observer,
    std::uint16_t width,std::uint16_t height,float ipd,float raster_scale)
{
    if(RejectOwnedTrioLegacy())return std::nullopt;
    if(trio_diagnostic_)return std::nullopt;
    if(eye_overlay_submission_failed_)return std::nullopt;
    const bool owned=bool(additional_actor_);
    const auto eyes=BuildStereoInspectionEyes(observer,ipd);
    const auto caps=bgfx::getCaps();
    if(!eyes||!caps||caps->limits.maxViews<=stereo_scene_views[1]||!width||!height||
        (raster_scale!=1.F&&raster_scale!=2.F)||!bgfx::isValid(program_)||
        width>caps->limits.maxTextureSize||height>caps->limits.maxTextureSize||
        std::uint64_t(width)*height>4ULL*1280*800)
        return std::nullopt;
    // Allocate both targets and any eye-depth dependencies before enqueuing
    // either eye. The failed request never publishes a partial stereo pair.
    if(owned&&(caps->limits.maxViews<=actor_shadow_view||viewport_samples_!=1U||
        bgfx::getRendererType()!=bgfx::RendererType::Vulkan))return std::nullopt;
    const bool layers=owned ? anime_enabled_&&!plain_character_presentation_&&character_face_layers_enabled_&&
        character_transparency_enabled_&&(character_.HasFaceLayers()||additional_actor_->HasFaceLayers()) :
        CanRevealFaceLayers()&&viewport_samples_==1U;
    for(unsigned i=0;i<2;++i)
    {
        if(!targets[i].Resize(width,height,draw_character_,viewport_samples_))return std::nullopt;
        if(owned&&!targets[i].HasStencil())return std::nullopt;
        if(layers&&(!targets[i].HasStencil()||!stereo_character_occlusion_[i].Resize(width,height)||
            !bgfx::isValid(stereo_character_occlusion_[i].SampledDepth())||
            (owned&&(!stereo_peer_occlusion_[i].Resize(width,height)||
                !bgfx::isValid(stereo_peer_occlusion_[i].SampledDepth())))))return std::nullopt;
    }
    const auto original=camera_;
    camera_=observer;
    SubmitSceneShadow(owned?&additional_binding_:nullptr);
    if(owned&&scene_shadow_style_&&scene_shadow_style_->actor_cast&&!actor_shadow_active_)
    {camera_=original;return std::nullopt;}
    if(owned)OrderOwnedPairViews();
    // Both eyes use the single common observer's artistic corrective mesh.
    // The vertex streams are transient and shared in this one graphics frame.
    const auto geometry=BuildCharacterCameraGeometry();
    // Both roles use the center observer's same corrective geometry for
    // both eyes, just as the existing single-role stereo path does.
    const auto peer_geometry=owned&&character_camera_morph_enabled_&&!plain_character_presentation_?
        additional_actor_->BuildCameraGeometry(additional_binding_.position,additional_binding_.yaw,observer.eye,observer.follow):
        CharacterGpu::CameraGeometry{};
    std::array<bgfx::TextureHandle,2> colors{};
    // View ownership must outlive even a failed latter-eye submission.
    stereo_pair_submitted_=true;stereo_owned_pair_submitted_|=owned;
    for(unsigned i=0;i<2;++i)
    {
        camera_=(*eyes)[i];
        const auto view=stereo_scene_views[i];
        auto& target=targets[i];
        bgfx::setViewName(view,i?"Fate stereo right eye":"Fate stereo left eye");
        bgfx::setViewMode(view,bgfx::ViewMode::Sequential);
        bgfx::setViewFrameBuffer(view,target.Framebuffer());
        bgfx::setViewRect(view,0,0,width,height);
        bgfx::setViewClear(view,BGFX_CLEAR_COLOR|BGFX_CLEAR_DEPTH|(target.HasStencil()?BGFX_CLEAR_STENCIL:0),scene_clear_color,1.F,0);
        bgfx::touch(view);
        if(owned)
        {
            PairDrawContext context{&additional_binding_,&peer_geometry,BGFX_INVALID_HANDLE,true};
            auto setup=[&](bgfx::ViewId depth_view,SceneViewportTarget& depth){
                bgfx::setViewMode(depth_view,bgfx::ViewMode::Sequential);
                bgfx::setViewFrameBuffer(depth_view,depth.Framebuffer());
                bgfx::setViewRect(depth_view,0,0,width,height);
                bgfx::setViewClear(depth_view,BGFX_CLEAR_DEPTH,0,1.F);
                bgfx::touch(depth_view);
            };
            if(layers)
            {
                setup(stereo_occluder_views[i],stereo_character_occlusion_[i]);
                if(!Draw(stereo_occluder_views[i],width,height,false,true,BGFX_INVALID_HANDLE,1.F,&geometry,false,&context)){camera_=original;return std::nullopt;}
                setup(stereo_peer_depth_views[i],stereo_peer_occlusion_[i]);
                if(!Draw(stereo_peer_depth_views[i],width,height,false,true,BGFX_INVALID_HANDLE,1.F,&geometry,true,&context)){camera_=original;return std::nullopt;}
                context.hard_depth=stereo_peer_occlusion_[i].SampledDepth();
            }
            if(!Draw(view,width,height,target.HasStencil(),false,layers?stereo_character_occlusion_[i].SampledDepth():
                bgfx::TextureHandle BGFX_INVALID_HANDLE,raster_scale,&geometry,false,&context)){camera_=original;return std::nullopt;}
        }
        else
        {
            const auto hard_depth=layers?SubmitCharacterOccluderDepth(stereo_occluder_views[i],
                stereo_character_occlusion_[i],width,height,&geometry):bgfx::TextureHandle BGFX_INVALID_HANDLE;
            if(!Draw(view,width,height,target.HasStencil(),false,hard_depth,raster_scale,&geometry)){camera_=original;return std::nullopt;}
        }
        colors[i]=target.Color();
    }
    camera_=original;
    stereo_pair_submitted_=true;
    stereo_owned_pair_submitted_|=owned;
    return colors;
}

bool SceneRenderer::SubmitStereoInspectionWindow(int width,int height,const CameraPlacement& observer)
{
    if(RejectOwnedTrioLegacy())return false;
    if(trio_diagnostic_)return false;
    if(eye_overlay_submission_failed_)return false;
    // This is an inspection preview: two matching 16:9 display panels,
    // bounded independently of desktop dimensions. Use the existing linear
    // 2x resolve shader; no separate material path, readback or CPU copy.
    const auto caps=bgfx::getCaps();
    if(!caps||caps->limits.maxViews<=12||width<64||height<64||width>65535||height>65535||
        !SupportsRuntimeSupersampling()||!bgfx::isValid(scene_resolve_program_)||
        !bgfx::isValid(scene_resolve_sampler_)||!bgfx::isValid(scene_resolve_size_))return false;
    const int eye_width=std::min({width/2,height*16/9,1280});
    const int eye_height=eye_width*9/16;
    if(eye_width<32||eye_height<18)return false;
    struct Vertex {float x,y,z,u,v;};
    bgfx::VertexLayout layout;
    layout.begin().add(bgfx::Attrib::Position,3,bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0,2,bgfx::AttribType::Float).end();
    if(bgfx::getAvailTransientVertexBuffer(12,layout)<12)return false;
    // Allocate common composition geometry before queuing the eyes. If the
    // pair fails, no backbuffer draw was submitted and the mono fallback
    // remains available.
    bgfx::TransientVertexBuffer buffer;
    bgfx::allocTransientVertexBuffer(&buffer,12,layout);
    const auto pair=SubmitStereoInspectionPair(stereo_window_targets_,observer,
        static_cast<std::uint16_t>(eye_width*2),static_cast<std::uint16_t>(eye_height*2),.064F,2.F);
    if(!pair)return false;
    const float top=caps->originBottomLeft?1.F:0.F,bot=caps->originBottomLeft?0.F:1.F;
    const float w=static_cast<float>(eye_width),h=static_cast<float>(eye_height);
    const float origin_x=static_cast<float>((width-2*eye_width)/2),y=static_cast<float>((height-eye_height)/2);
    std::array<Vertex,12> verts{};
    for(unsigned eye=0;eye<2;++eye)
    {
        const float x=origin_x+static_cast<float>(eye)*w;
        const std::array<Vertex,6> quad{{{x,y,0,0,top},{x+w,y,0,1,top},{x+w,y+h,0,1,bot},
            {x,y,0,0,top},{x+w,y+h,0,1,bot},{x,y+h,0,0,bot}}};
        std::copy(quad.begin(),quad.end(),verts.begin()+eye*6);
    }
    std::copy_n(reinterpret_cast<const std::uint8_t*>(verts.data()),sizeof(verts),buffer.data);
    constexpr bgfx::ViewId composite=12;
    float projection[16];
    bx::mtxOrtho(projection,0,static_cast<float>(width),static_cast<float>(height),0,0,1,0,caps->homogeneousDepth);
    bgfx::setViewName(composite,"Fate binocular inspection composition");
    bgfx::setViewMode(composite,bgfx::ViewMode::Sequential);
    bgfx::setViewFrameBuffer(composite,BGFX_INVALID_HANDLE);
    bgfx::setViewRect(composite,0,0,static_cast<std::uint16_t>(width),static_cast<std::uint16_t>(height));
    bgfx::setViewClear(composite,BGFX_CLEAR_COLOR,0x101014ff,1.F);
    bgfx::setViewTransform(composite,nullptr,projection);
    bgfx::touch(composite);
    const float dims[]{w,h,0.F,0.F};
    for(unsigned eye=0;eye<2;++eye)
    {
        bgfx::setUniform(scene_resolve_size_,dims);
        bgfx::setTexture(0,scene_resolve_sampler_,(*pair)[eye],BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP|
            BGFX_SAMPLER_MIN_POINT|BGFX_SAMPLER_MAG_POINT);
        bgfx::setVertexBuffer(0,&buffer,eye*6,6);
        bgfx::setState(BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A);
        bgfx::submit(composite,scene_resolve_program_);
    }
    stereo_composite_submitted_=true;
    return true;
}

std::optional<SceneRenderer::SceneFullscreenPlan> SceneRenderer::PrepareSceneResolve(bgfx::TextureHandle source,
    std::uint16_t width,std::uint16_t height) const
{
    if (!bgfx::isValid(source) || !bgfx::isValid(scene_resolve_program_) ||
        !bgfx::isValid(scene_resolve_sampler_) || !bgfx::isValid(scene_resolve_size_)) return std::nullopt;
    return PrepareSceneFullscreen(width,height);
}
std::optional<SceneRenderer::SceneFullscreenPlan> SceneRenderer::PrepareSceneFullscreen(
    std::uint16_t width,std::uint16_t height) const
{
    if(!width||!height||bgfx::getRendererType()!=bgfx::RendererType::Vulkan||!bgfx::getCaps())return std::nullopt;
    // Same top-left orthographic convention as the existing editor image.
    struct Vertex { float x,y,z,u,v; };
    const float w=width,h=height;
    const bool bottom=bgfx::getCaps()->originBottomLeft;
    const float top=bottom?1.F:0.F, bot=bottom?0.F:1.F;
    const Vertex verts[]{{0,0,0,0,top},{w,0,0,1,top},{w,h,0,1,bot},
        {0,0,0,0,top},{w,h,0,1,bot},{0,h,0,0,bot}};
    bgfx::VertexLayout layout;
    layout.begin().add(bgfx::Attrib::Position,3,bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0,2,bgfx::AttribType::Float).end();
    if (layout.getStride()!=sizeof(Vertex)||bgfx::getAvailTransientVertexBuffer(6,layout)<6) return std::nullopt;
    SceneFullscreenPlan plan;plan.width=width;plan.height=height;
    bgfx::allocTransientVertexBuffer(&plan.buffer,6,layout);
    if(!plan.buffer.data||!bgfx::isValid(plan.buffer.handle)||plan.buffer.size!=sizeof(verts))return std::nullopt;
    std::copy_n(reinterpret_cast<const std::uint8_t*>(verts),sizeof(verts),plan.buffer.data);
    bx::mtxOrtho(plan.projection.data(),0,w,h,0,0,1,0,bgfx::getCaps()->homogeneousDepth);
    return plan;
}
void SceneRenderer::QueueSceneResolve(bgfx::TextureHandle source,bgfx::FrameBufferHandle output,bgfx::ViewId output_view,
    const SceneFullscreenPlan& plan)
{
    const auto width=plan.width,height=plan.height;
    const float w=width,h=height;
    bgfx::setViewName(output_view,"Fate native 2x linear resolve");
    bgfx::setViewMode(output_view,bgfx::ViewMode::Sequential);
    bgfx::setViewFrameBuffer(output_view,output);
    bgfx::setViewRect(output_view,0,0,width,height);
    bgfx::setViewClear(output_view,BGFX_CLEAR_NONE);
    bgfx::setViewTransform(output_view,nullptr,plan.projection.data());
    const float dims[]{w,h,0.F,0.F};
    bgfx::setUniform(scene_resolve_size_,dims);
    bgfx::setTexture(0,scene_resolve_sampler_,source,BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP|
        BGFX_SAMPLER_MIN_POINT|BGFX_SAMPLER_MAG_POINT);
    bgfx::setVertexBuffer(0,&plan.buffer);
    bgfx::setState(BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A);
    bgfx::submit(output_view,scene_resolve_program_);
}
bool SceneRenderer::ResolveScene(bgfx::TextureHandle source,bgfx::FrameBufferHandle output,
    std::uint16_t width,std::uint16_t height,bgfx::ViewId output_view)
{
    if(output_view!=resolve_view&&output_view!=fate::npr::window_raster_resolve)return false;
    auto plan=PrepareSceneResolve(source,width,height);if(!plan)return false;
    QueueSceneResolve(source,output,output_view,*plan);
    if(output_view==fate::npr::window_raster_resolve)window_raster_resolve_submitted_=true;
    else scene_resolve_submitted_=true;
    return true;
}

bgfx::TextureHandle SceneRenderer::SubmitResolvedViewport(SceneViewportTarget& raster,SceneViewportTarget& output,
    std::uint16_t width,std::uint16_t height,std::vector<CharacterGpu::CameraMorphEvaluation>* evaluations)
{
    if(RejectOwnedTrioLegacy())return BGFX_INVALID_HANDLE;
    if(trio_diagnostic_)return BGFX_INVALID_HANDLE;
    // A resolve cannot read the same resource it reallocates/writes. Reject
    // aliasing before either target is touched or any pass is queued.
    if(&raster==&output||!width||!height||!output.Resize(width,height,false,1))return BGFX_INVALID_HANDLE;
    const auto texture=SubmitViewport(raster,width,height,true,evaluations,true);
    if (raster.Width()!=unsigned(width)*2 || raster.Height()!=unsigned(height)*2 ||
        !ResolveScene(texture,output.Framebuffer(),width,height)) return BGFX_INVALID_HANDLE;
    return output.Color();
}

void SceneRenderer::EndFrame(std::uint32_t frame)
{
    if(RejectOwnedTrioLegacy())return;
    current_frame_ = frame;
    if (probe_submitted_ && readback_frame_ == UINT32_MAX)
    {
        readback_frame_ = bgfx::read({.handle = readback_}, pixels_.data());
    }
}

bool SceneRenderer::GapPixelsVerified() const
{
    if (readback_frame_ == UINT32_MAX || current_frame_ < readback_frame_)
    {
        return false;
    }
    const auto index = [](std::size_t x, std::size_t y) { return (y * probe_size + x) * 4; };
    const auto gap = index(probe_size / 2, probe_size / 2);
    const auto floor = index(probe_size / 4, probe_size / 4);
    return pixels_[gap] == 0x26 && pixels_[gap + 1] == 0x34 && pixels_[gap + 2] == 0x45 &&
        pixels_[floor] <= 40 && pixels_[floor + 1] >= 180 && pixels_[floor + 2] >= 115;
}

bool SceneRenderer::EnsureBoxMesh()
{
    if (!bgfx::isValid(box_vertices_))
    {
        static constexpr float box[] = {-1,-1,-1, 1,-1,-1, 1,1,-1, -1,1,-1,
            -1,-1,1, 1,-1,1, 1,1,1, -1,1,1};
        static constexpr int triangles[] = {0,2,1, 0,3,2, 4,5,6, 4,6,7,
            0,7,3, 0,4,7, 1,6,5, 1,2,6, 0,5,4, 0,1,5, 3,6,2, 3,7,6};
        box_vertices_ = UploadTriangles(box,triangles,[](auto,auto) -> const std::array<float,2>* {return nullptr;});
    }
    return bgfx::isValid(box_vertices_);
}

bool SceneRenderer::StartDoorUseFeedback(std::size_t door,bool open,const DoorUseFeedbackStyle& style)
{
    if(OwnsCompleteScene()){RejectOwnedTrioLegacy();return false;}
    if(FreezeOwnedTrioMutation())return false;
    if (door>=doors_.size() || !std::isfinite(style.seconds) || style.seconds<=0.F) return false;
    if (door_use_feedback_.size()<doors_.size()) door_use_feedback_.resize(doors_.size());
    door_use_feedback_[door]={open ? style.open_color : style.close_color,style.seconds,style.seconds};
    return true;
}

void SceneRenderer::AdvanceDoorUseFeedback(float seconds)
{
    if(OwnsCompleteScene()){RejectOwnedTrioLegacy();return;}
    if(FreezeOwnedTrioMutation())return;
    if (!std::isfinite(seconds) || seconds<=0.F) return;
    for (auto& pulse : door_use_feedback_) pulse.remaining=std::max(0.F,pulse.remaining-seconds);
}

std::size_t SceneRenderer::ActiveDoorUseFeedbackCount() const
{
    return std::ranges::count_if(door_use_feedback_,[](const auto& pulse) {return pulse.remaining>0.F;});
}

void SceneRenderer::TrimDoorPoses(std::size_t count)
{
    if(OwnsCompleteScene()){RejectOwnedTrioLegacy();return;}
    if(FreezeOwnedTrioMutation())return;
    if (count < doors_.size()) doors_.resize(count);
    if (count < door_use_feedback_.size()) door_use_feedback_.resize(count);
}

bool SceneRenderer::SetDoorPose(const DoorPose& pose, std::size_t door)
{
    if(OwnsCompleteScene()){RejectOwnedTrioLegacy();return false;}
    if(FreezeOwnedTrioMutation())return false;
    if (door > doors_.size() || !EnsureBoxMesh()) return false;
    if (door == doors_.size()) doors_.push_back(pose);
    else doors_[door] = pose;
    return true;
}

bool SceneRenderer::SetPlayerFeet(const std::array<float, 3>& feet)
{
    if(RejectOwnedTrioLegacy())return false;
    player_ = DoorPose{{feet[0], feet[1] + player_half_height, feet[2]}, 0.0F};
    return EnsureBoxMesh();
}

void SceneRenderer::RestartProbe()
{
    if(RejectOwnedTrioLegacy())return;
    probe_submitted_ = false;
    readback_frame_ = UINT32_MAX;
}

bool SceneRenderer::DoorPixelsVerified(bool open) const
{
    if (readback_frame_ == UINT32_MAX || current_frame_ < readback_frame_)
    {
        return false;
    }
    int min_x = probe_size, min_y = probe_size, max_x = -1, max_y = -1;
    for (int y = 0; y < probe_size; ++y)
    {
        for (int x = 0; x < probe_size; ++x)
        {
            const auto index = (y * probe_size + x) * 4;
            if (pixels_[index] >= 200 && pixels_[index + 1] >= 110 && pixels_[index + 2] <= 45)
            {
                min_x = std::min(min_x, x);
                max_x = std::max(max_x, x);
                min_y = std::min(min_y, y);
                max_y = std::max(max_y, y);
            }
        }
    }
    const auto width = max_x - min_x + 1;
    const auto depth = max_y - min_y + 1;
    return width > 0 && depth > 0 && (open ? depth > 2 * width : width > 2 * depth);
}

void SceneRenderer::SetAnimeProfile(const AnimeRampProfile* profile)
{
    if(FreezeOwnedTrioMutation())return;
    profile_ = profile;
}

void SceneRenderer::ApplyFidelity(const NativeFidelityProfile& profile)
{
    if(RejectOwnedTrioLegacy())return;
    SetAnimeProfile(&profile.ramp);
    actor_outline_style_ = profile.actor_outline;
    SetViewportSamples(profile.viewport_samples);
    runtime_supersample_=profile.runtime_supersample;
    runtime_supersample_warned_=false;
    SetAnimeEnabled(true);
    SetOutlineEnabled(profile.outlines);
    SetCharacterEyeDetailEnabled(profile.eye);
    SetCharacterHairDetailEnabled(profile.hair);
    SetCharacterFaceDetailEnabled(profile.face);
    environment_tint_linear_=sky_tint_linear_={1.F,1.F,1.F};
    SetRampLightDirection(profile.SceneKeyLight());
    if (!SetSceneShadowStyle(profile.EffectiveSceneShadows()))
    {
        SetSceneShadowStyle(std::nullopt);
        std::cerr << "Requested independent scene shadows are unavailable on this renderer.\n";
    }
    ApplyActorMood(profile,{});
}

namespace
{
bool ValidActorExposure(const std::array<float,3>& exposure)
{
    return std::ranges::all_of(exposure,[](float v){return std::isfinite(v)&&v>=0.F&&v<=2.F;});
}
bool ValidFaceKey(const std::optional<NativeFaceKey>& key)
{
    return !key || key->Valid();
}
std::optional<NativeFaceKey> NormalizedFaceKey(std::optional<NativeFaceKey> key)
{
    if (key)
    {
        auto& d=key->direction;
        const auto length=std::hypot(d[0],d[1],d[2]);
        for(auto& v:d)v/=length;
    }
    return key;
}
}

bool SceneRenderer::SetFaceKeyLight(std::optional<NativeFaceKey> key)
{
    if(FreezeOwnedTrioMutation())return false;
    if(!ValidFaceKey(key)||(key&&character_.static_asset_&&!character_.static_asset_->AuthoredFaceOwnership()))return false;
    face_key_=NormalizedFaceKey(key);
    return true;
}

bool SceneRenderer::ApplyActorMood(const NativeFidelityProfile& profile,std::string_view id)
{
    if(RejectOwnedTrioLegacy())return false;
    if (id.empty())
    {
        if ((profile.face_key&&character_.static_asset_&&!character_.static_asset_->AuthoredFaceOwnership())||
            !ValidFaceKey(profile.face_key) || !ValidActorExposure(profile.actor_exposure_linear) || !SetActorKeyLight(profile.IndependentActorKeyLight(),profile.actor_key_space)) return false;
        actor_shadow_tint_linear_=profile.actor_shadow_tint_linear;
        character_.SetExposure(profile.actor_exposure_linear);
        if(additional_actor_)SetAdditionalActorExposure(actor_slots_.PeerId(),profile.actor_exposure_linear);
        face_key_=NormalizedFaceKey(profile.face_key);
        return true;
    }
    const auto mood=std::ranges::find(profile.actor_moods,id,&NativeActorMood::id);
    if (mood==profile.actor_moods.end()) return false;
    const auto face=mood->face_key ? mood->face_key : profile.face_key;
    if ((face&&character_.static_asset_&&!character_.static_asset_->AuthoredFaceOwnership())||
        !ValidFaceKey(face) || !ValidActorExposure(mood->exposure_linear) ||
        !std::ranges::all_of(mood->shadow_tint_linear,[](float v) { return std::isfinite(v) && v>=0.F && v<=2.F; }) ||
        !SetActorKeyLight(mood->key,mood->space)) return false;
    actor_shadow_tint_linear_=mood->shadow_tint_linear;
    character_.SetExposure(mood->exposure_linear);
    if(additional_actor_)SetAdditionalActorExposure(actor_slots_.PeerId(),mood->exposure_linear);
    face_key_=NormalizedFaceKey(face);
    return true;
}

bool SceneRenderer::ApplySceneMood(const NativeFidelityProfile& profile,std::string_view id)
{
    if(RejectOwnedTrioLegacy())return false;
    if (!id.empty() && std::ranges::find(profile.actor_moods,id,&NativeActorMood::id)==profile.actor_moods.end())
        return false;
    const auto mood=std::ranges::find(profile.scene_moods,id,&NativeSceneMood::id);
    const bool authored=mood!=profile.scene_moods.end();
    const auto key=authored ? mood->key : profile.SceneKeyLight();
    const auto shadows=authored ? std::optional{mood->shadows} : profile.EffectiveSceneShadows();
    const auto length=std::hypot(key[0],key[1],key[2]);
    if ((authored && !mood->Valid()) || !std::isfinite(length) || length<.001F ||
        !SetSceneShadowStyle(shadows)) return false;
    SetRampLightDirection(key);
    environment_tint_linear_=authored ? mood->environment_tint_linear : std::array{1.F,1.F,1.F};
    sky_tint_linear_=authored ? mood->sky_tint_linear : std::array{1.F,1.F,1.F};
    return true;
}

bool SceneRenderer::ApplyPresentationMood(const NativeFidelityProfile& profile,std::string_view id)
{
    if(RejectOwnedTrioLegacy())return false;
    // Prevalidate both channels before committing scene and actor state.
    const auto mood=std::ranges::find(profile.actor_moods,id,&NativeActorMood::id);
    if (!id.empty() && mood==profile.actor_moods.end()) return false;
    const auto key=id.empty() ? profile.IndependentActorKeyLight() : std::optional{mood->key};
    const auto tint=id.empty() ? profile.actor_shadow_tint_linear : std::optional{mood->shadow_tint_linear};
    const auto face=id.empty() || !mood->face_key ? profile.face_key : mood->face_key;
    if (!ValidFaceKey(face) || !ValidActorExposure(id.empty()?profile.actor_exposure_linear:mood->exposure_linear)) return false;
    if (key)
    {
        const auto length=std::hypot((*key)[0],(*key)[1],(*key)[2]);
        if (!std::isfinite(length) || length<.001F) return false;
    }
    if (tint && !std::ranges::all_of(*tint,[](float v){return std::isfinite(v) && v>=0.F && v<=2.F;}))
        return false;
    // Legacy actor-only presets are not allowed to redirect a manually
    // chosen scene key; only paired scene presets own environmental mood.
    if (!profile.scene_moods.empty() && !ApplySceneMood(profile,id)) return false;
    return ApplyActorMood(profile,id);
}

bool SceneRenderer::SetAnimeEnabled(bool enabled)
{
    if(FreezeOwnedTrioMutation())return false;
    anime_enabled_ = enabled && profile_ != nullptr;
    return anime_enabled_;
}

void SceneRenderer::SetRampLightY(float y)
{
    if(FreezeOwnedTrioMutation())return;
    light_y_ = std::clamp(y,-1.0F,1.0F);
    light_direction_ = {0.F,light_y_,std::sqrt(1.F-light_y_*light_y_)};
}

bool SceneRenderer::SetRampLightDirection(const std::array<float,3>& direction)
{
    if(FreezeOwnedTrioMutation())return false;
    const auto length = std::hypot(direction[0],direction[1],direction[2]);
    if (!std::isfinite(length) || length < 1.0e-5F) return false;
    light_direction_ = {direction[0]/length,direction[1]/length,direction[2]/length};
    light_y_ = light_direction_[1];
    return true;
}

bool SceneRenderer::SetSceneShadowStyle(std::optional<NativeSceneShadowStyle> style)
{
    if(FreezeOwnedTrioMutation()||(style&&RejectOwnedTrioLegacy()))return false;
    if (!style || style->strength==0.F)
    {
        if (style && !style->Valid()) return false;
        scene_shadow_style_.reset();
        scene_shadow_active_=false;
        actor_shadow_active_=false;peer_shadow_active_=false;
        return true;
    }
    if (!style->Valid()) return false;
    if(!EnsureStaticSceneShadowResources())return false;
    const auto* caps=bgfx::getCaps();
    if (style->actor_cast)
    {
        constexpr std::uint32_t local_size=512;
        if (caps->limits.maxViews<=actor_shadow_view || caps->limits.maxTextureSize<local_size ||
            (draw_character_ && !character_.SupportsCastShadow()) ||
            !actor_shadow_target_.Resize(local_size,local_size) ||
            !bgfx::isValid(actor_shadow_target_.SampledDepth())) return false;
    }
    scene_shadow_style_=style;
    return true;
}

bool SceneRenderer::EnsureStaticSceneShadowResources()
{
    const auto* caps=bgfx::getCaps();
    if (!caps || caps->limits.maxViews<=scene_shadow_view ||
        !bgfx::isValid(scene_shadow_depth_program_) ||
        !bgfx::isValid(scene_shadow_flat_program_) ||
        !bgfx::isValid(scene_shadow_texture_program_) ||
        !bgfx::isValid(scene_shadow_sampler_) || !bgfx::isValid(scene_shadow_matrix_) ||
        !bgfx::isValid(scene_shadow_params_) || !bgfx::isValid(scene_shadow_tint_) ||
        !bgfx::isValid(scene_shadow_map_) || !bgfx::isValid(actor_shadow_sampler_) ||
        !bgfx::isValid(actor_shadow_matrix_) || !bgfx::isValid(actor_shadow_map_) ||
        !bgfx::isValid(peer_shadow_sampler_) || !bgfx::isValid(peer_shadow_matrix_) || !bgfx::isValid(peer_shadow_map_)) return false;
    constexpr std::uint32_t desired=2048;
    const auto size=std::min<std::uint32_t>(desired,caps->limits.maxTextureSize);
    if (size<512 || !scene_shadow_target_.Resize(size,size) ||
        !bgfx::isValid(scene_shadow_target_.SampledDepth())) return false;
    return true;
}

void SceneRenderer::SubmitSceneShadow(const ActorPairSubmission* second)
{
    SubmitStaticSceneShadow();
    SubmitActorShadow(second);
}

std::optional<SceneRenderer::StaticSceneShadowPlan> SceneRenderer::PrepareStaticSceneShadow() const
{
    if(!scene_shadow_bounds_||!bgfx::isValid(vertices_)||!bgfx::isValid(scene_shadow_target_.SampledDepth())||
        !std::ranges::any_of(static_color_draws_,[](const auto& b){return !b.background&&!b.blended&&b.casts_scene_shadow&&b.count;}))
        return std::nullopt;
    const auto& b=owned_dynamic_shadow_layout_?owned_dynamic_shadow_layout_->Bounds():*scene_shadow_bounds_;
    const bx::Vec3 center{(b[0]+b[3])*.5F,(b[1]+b[4])*.5F,(b[2]+b[5])*.5F};
    const float radius=std::max(.5F,std::hypot(b[3]-b[0],b[4]-b[1],b[5]-b[2])*.53F);
    if (!std::isfinite(radius)) return std::nullopt;
    const bx::Vec3 toward{light_direction_[0],light_direction_[1],light_direction_[2]};
    const auto eye=bx::add(center,bx::mul(toward,radius+.5F));
    const bx::Vec3 up=std::abs(toward.y)>.95F ? bx::Vec3{0.F,0.F,1.F} : bx::Vec3{0.F,1.F,0.F};
    StaticSceneShadowPlan plan;
    const float far_depth=2.F*radius+1.F;
    bx::mtxLookAt(plan.view.data(),eye,center,up);
    bx::mtxOrtho(plan.projection.data(),-radius,radius,-radius,radius,.1F,far_depth,0.F,bgfx::getCaps()->homogeneousDepth);
    bx::mtxMul(plan.transform.data(),plan.view.data(),plan.projection.data());
    plan.bias=(.018F+radius*.0015F)/(far_depth-.1F);

    const auto finite=[](const auto& v){return std::ranges::all_of(v,[](float x){return std::isfinite(x);});};
    if(!finite(plan.view)||!finite(plan.projection)||!finite(plan.transform)||!std::isfinite(plan.bias))return std::nullopt;
    return plan;
}
void SceneRenderer::QueueStaticSceneShadow(const StaticSceneShadowPlan& plan)
{
    scene_shadow_transform_=plan.transform;scene_shadow_bias_=plan.bias;
    bgfx::setViewName(scene_shadow_view,"Fate independent scene shadow depth");
    bgfx::setViewFrameBuffer(scene_shadow_view,scene_shadow_target_.Framebuffer());
    bgfx::setViewRect(scene_shadow_view,0,0,scene_shadow_target_.Width(),scene_shadow_target_.Height());
    bgfx::setViewTransform(scene_shadow_view,plan.view.data(),plan.projection.data());
    bgfx::setViewClear(scene_shadow_view,BGFX_CLEAR_DEPTH,0,1.F);
    bgfx::touch(scene_shadow_view);
    for (const auto& batch:static_color_draws_)
    {
        if (batch.background || batch.blended || !batch.casts_scene_shadow) continue;
        bgfx::setVertexBuffer(0,vertices_,batch.first,batch.count);
        bgfx::setState(BGFX_STATE_WRITE_Z|BGFX_STATE_DEPTH_TEST_LESS);
        bgfx::submit(scene_shadow_view,scene_shadow_depth_program_);
    }
    if(owned_dynamic_shadow_layout_){
        // Identical model matrix to DrawBox; same composite map and existing
        // depth shader. No actor geometry or camera input enters this pass.
        for(const auto& door:doors_){
            float model[16];bx::mtxSRT(model,door_half_size[0],door_half_size[1],door_half_size[2],0,door.yaw,0,
                door.center[0],door.center[1],door.center[2]);
            bgfx::setTransform(model);
            bgfx::setVertexBuffer(0,box_vertices_);
            bgfx::setState(BGFX_STATE_WRITE_Z|BGFX_STATE_DEPTH_TEST_LESS);
            bgfx::submit(scene_shadow_view,scene_shadow_depth_program_);
        }
    }
    ++static_shadow_builds_;
}
std::optional<SceneRenderer::LegacyShadowFitWitness> SceneRenderer::InspectLegacyShadowFit()const
{
    if(owned_trio_mode_||trio_diagnostic_||additional_actor_||peer_shadow_active_||
        !scene_shadow_active_||!scene_shadow_style_||!scene_shadow_bounds_||
        scene_shadow_cached_direction_!=light_direction_||!static_shadow_builds_)return {};
    const auto finite=[](const auto& values){
        return std::ranges::all_of(values,[](float value){return std::isfinite(value);});
    };
    const auto map=[&](const SceneViewportTarget& target,const std::array<float,16>& transform,
        float bias,std::uint64_t builds)->std::optional<LegacyShadowMapFit>{
        if(!target.Width()||!target.Height()||target.Samples()!=1||
            !bgfx::isValid(target.SampledDepth())||!finite(transform)||!std::isfinite(bias)||!builds)return {};
        return LegacyShadowMapFit{transform,bias,target.Width(),target.Height(),target.DepthFormat(),builds};
    };
    const auto stat=map(scene_shadow_target_,scene_shadow_transform_,scene_shadow_bias_,static_shadow_builds_);
    if(!stat||!finite(*scene_shadow_bounds_)||!finite(light_direction_))return {};
    LegacyShadowFitWitness witness;
    witness.static_map=*stat;witness.static_bounds=*scene_shadow_bounds_;witness.light=light_direction_;
    if(actor_shadow_active_){
        if(!scene_shadow_style_->actor_cast||!draw_character_||!actor_shadow_cached_||
            actor_shadow_cached_->peer||actor_shadow_cached_->light!=light_direction_||
            actor_shadow_cached_->root!=character_position_||actor_shadow_cached_->yaw!=character_yaw_||
            actor_shadow_cached_->pose!=character_.PoseRevision()||!character_.CastBounds())return {};
        const auto fit=map(actor_shadow_target_,actor_shadow_transform_,actor_shadow_bias_,actor_shadow_builds_);
        if(!fit||!finite(*character_.CastBounds())||!finite(character_position_)||!std::isfinite(character_yaw_))return {};
        witness.actor_map=*fit;witness.actor_bounds=*character_.CastBounds();witness.actor_root=character_position_;
        witness.actor_yaw=character_yaw_;witness.actor_pose_revision=character_.PoseRevision();
    }else if(scene_shadow_style_->actor_cast&&draw_character_)return {};
    return witness;
}

void SceneRenderer::SubmitStaticSceneShadow()
{
    scene_shadow_active_=false;
    if (!scene_shadow_style_ || !scene_shadow_bounds_ || !bgfx::isValid(vertices_)) return;
    if(scene_shadow_cached_direction_==light_direction_){scene_shadow_active_=true;return;}
    const auto plan=PrepareStaticSceneShadow();if(!plan)return;
    OrderShadowViews();QueueStaticSceneShadow(*plan);
    scene_shadow_cached_direction_=light_direction_;scene_shadow_active_=true;
}

void SceneRenderer::SubmitActorShadow(const ActorPairSubmission* second)
{
    actor_shadow_active_=false;peer_shadow_active_=false;
    if (!scene_shadow_active_ || !scene_shadow_style_->actor_cast || !draw_character_ ||
        !character_.CastBounds()) return;
    if (!character_.SupportsCastShadow() || !bgfx::isValid(actor_shadow_target_.SampledDepth()))
    {
        if (!actor_shadow_warned_)
            std::cerr << "Requested character cast shadow is unavailable for this renderer.\n";
        actor_shadow_warned_=true;
        return;
    }
    std::optional<ActorShadowPeerKey> peer;
    if(second)
    {
        if(!second->actor->CastBounds()||!second->actor->SupportsCastShadow())return;
        peer=ActorShadowPeerKey{second->actor,second->position,second->yaw,
            second->actor->PoseRevision(),*second->actor->CastBounds(),second->casts_shadow};
    }
    const auto& b=*character_.CastBounds();
    const bx::Vec3 local_center{(b[0]+b[3])*.5F,(b[1]+b[4])*.5F,(b[2]+b[5])*.5F};
    const float span=std::hypot(b[3]-b[0],b[4]-b[1],b[5]-b[2]);
    if (!std::isfinite(span) || span>100.F) return;
    // Fit a bounded local light volume to the actual posed silhouette.
    // Quantize radius, and snap the x/y light-space center to the texel grid.
    // The cache depends on root, published pose and scene key, not the camera.
    float radius=std::max(1.5F,std::ceil((span*.54F+.08F)*4.F)/4.F);
    float model[16], lv[16], lp[16];
    bx::mtxSRT(model,1,1,1,0,character_yaw_,0,
        character_position_[0],character_position_[1],character_position_[2]);
    auto center=bx::mul(local_center,model);
    // Prefer the existing shared map for nearby actors. For distant
    // casters keep a separate local volume and independent pose cache.
    if(peer)
    {
        const auto& v=peer->bounds;
        const bx::Vec3 local_peer{(v[0]+v[3])*.5F,(v[1]+v[4])*.5F,(v[2]+v[5])*.5F};
        const float peer_span=std::hypot(v[3]-v[0],v[4]-v[1],v[5]-v[2]);
        bx::mtxSRT(model,1,1,1,0,peer->yaw,0,peer->root[0],peer->root[1],peer->root[2]);
        const auto world_peer=bx::mul(local_peer,model);
        const auto delta=bx::sub(world_peer,center);
        const float separation=bx::length(delta);
        if(!std::isfinite(peer_span)||peer_span>100.F||!std::isfinite(separation))return;
        const auto shared_radius=std::max(1.5F,std::ceil((separation*.5F+std::max(span,peer_span)*.54F+.08F)*4.F)/4.F);
        if(separation<=8.F&&shared_radius<=8.F)
        {
            center=bx::add(center,bx::mul(delta,.5F));
            radius=shared_radius;
        }
        else
        {
            if(peer->casts)
            {
                constexpr std::uint32_t size=512;
                if(!peer_shadow_target_.Resize(size,size)||!bgfx::isValid(peer_shadow_target_.SampledDepth()))return;
                const PeerShadowCacheKey peer_key{light_direction_,*peer};
                if(peer_shadow_cached_!=peer_key)
                {
                    const float pr=std::max(1.5F,std::ceil((peer_span*.54F+.08F)*4.F)/4.F);
                    bx::Vec3 pc=world_peer;
                    const bx::Vec3 dir{light_direction_[0],light_direction_[1],light_direction_[2]};
                    const bx::Vec3 up=std::abs(dir.y)>.95F ? bx::Vec3{0.F,0.F,1.F} : bx::Vec3{0.F,1.F,0.F};
                    const auto right=bx::normalize(bx::cross(up,dir));
                    const auto vertical=bx::normalize(bx::cross(dir,right));
                    const float texel=2.F*pr/peer_shadow_target_.Width();
                    for(const auto& axis:{right,vertical})
                    {
                        const float v=bx::dot(pc,axis);
                        pc=bx::add(pc,bx::mul(axis,std::round(v/texel)*texel-v));
                    }
                    const auto eye=bx::add(pc,bx::mul(dir,pr+.5F));
                    const float far_depth=2.F*pr+24.F;
                    bx::mtxLookAt(lv,eye,pc,up);
                    bx::mtxOrtho(lp,-pr,pr,-pr,pr,.1F,far_depth,0.F,bgfx::getCaps()->homogeneousDepth);
                    bx::mtxMul(peer_shadow_transform_.data(),lv,lp);
                    peer_shadow_bias_=(.006F+pr*.001F)/(far_depth-.1F);
                    OrderShadowViews();
                    bgfx::setViewName(peer_shadow_view,"Fate distant posed peer cast depth");
                    bgfx::setViewFrameBuffer(peer_shadow_view,peer_shadow_target_.Framebuffer());
                    bgfx::setViewRect(peer_shadow_view,0,0,peer_shadow_target_.Width(),peer_shadow_target_.Height());
                    bgfx::setViewTransform(peer_shadow_view,lv,lp);
                    bgfx::setViewClear(peer_shadow_view,BGFX_CLEAR_DEPTH,0,1.F);
                    bgfx::touch(peer_shadow_view);
                    if(!peer->instance->SubmitCastShadow(peer_shadow_view,peer->root,peer->yaw))return;
                    peer_shadow_cached_=peer_key;
                    ++peer_shadow_builds_;
                }
                peer_shadow_active_=true;
            }
            // First map is the original single-caster path. Changing peer
            // pose/position cannot invalidate the primary map.
            peer.reset();
        }
    }
    const ActorShadowKey key{light_direction_,character_position_,character_yaw_,character_.PoseRevision(),peer};
    if (actor_shadow_cached_==key)
    {
        actor_shadow_active_=true;
        return;
    }
    const bx::Vec3 toward{light_direction_[0],light_direction_[1],light_direction_[2]};
    const bx::Vec3 up=std::abs(toward.y)>.95F ? bx::Vec3{0.F,0.F,1.F} : bx::Vec3{0.F,1.F,0.F};
    const auto right=bx::normalize(bx::cross(up,toward));
    const auto vertical=bx::normalize(bx::cross(toward,right));
    const float texel=2.F*radius/actor_shadow_target_.Width();
    const auto snap=[&](const bx::Vec3& axis) {
        const float v=bx::dot(center,axis);
        center=bx::add(center,bx::mul(axis,std::round(v/texel)*texel-v));
    };
    snap(right);snap(vertical);
    const auto eye=bx::add(center,bx::mul(toward,radius+.5F));
    // A parallel light ray can reach the environment below or downstream of
    // the caster. A conservative 24 m reach keeps local depth precision:
    // do not claim infinite horizon or giant-world cascades.
    const float far_depth=2.F*radius+24.F;
    bx::mtxLookAt(lv,eye,center,up);
    bx::mtxOrtho(lp,-radius,radius,-radius,radius,.1F,far_depth,0.F,bgfx::getCaps()->homogeneousDepth);
    bx::mtxMul(actor_shadow_transform_.data(),lv,lp);
    actor_shadow_bias_=(.006F+radius*.001F)/(far_depth-.1F);
    OrderShadowViews();
    bgfx::setViewName(actor_shadow_view,"Fate local posed actor cast depth");
    bgfx::setViewFrameBuffer(actor_shadow_view,actor_shadow_target_.Framebuffer());
    bgfx::setViewRect(actor_shadow_view,0,0,actor_shadow_target_.Width(),actor_shadow_target_.Height());
    bgfx::setViewTransform(actor_shadow_view,lv,lp);
    bgfx::setViewClear(actor_shadow_view,BGFX_CLEAR_DEPTH,0,1.F);
    bgfx::touch(actor_shadow_view);
    if (!character_.SubmitCastShadow(actor_shadow_view,character_position_,character_yaw_)) return;
    if(peer&&peer->casts&&!peer->instance->SubmitCastShadow(actor_shadow_view,peer->root,peer->yaw))return;
    actor_shadow_cached_=key;
    ++actor_shadow_builds_;
    actor_shadow_active_=true;
}

bool SceneRenderer::EnsureOwnedCasterResources(unsigned count)
{
#ifndef FATE_NATIVE_GEOMETRY_SHADERS
    return false;
#else
    const auto caps=bgfx::getCaps();
    if(!caps||count<1||count>4||(!owned_bounded_shadow_mode_&&count!=3)||
        (owned_bounded_shadow_mode_&&count!=owned_bounded_count_)||
        caps->limits.maxTextureSamplers<fate::npr::OwnedBoundedCastSamplerCount(count)||caps->limits.maxTextureSize<512||
        !fate::npr::BuildOwnedBoundedCastPassOrder(caps->limits.maxViews,count).valid)return false;
    const auto program=[](const auto& vert,const auto& frag){
        auto vs=bgfx::createShader(bgfx::makeRef(vert,sizeof(vert)));
        auto fs=bgfx::createShader(bgfx::makeRef(frag,sizeof(frag)));
        if(!bgfx::isValid(vs)||!bgfx::isValid(fs)){
            if(bgfx::isValid(vs))bgfx::destroy(vs);
            if(bgfx::isValid(fs))bgfx::destroy(fs);
            return bgfx::ProgramHandle BGFX_INVALID_HANDLE;}
        return bgfx::createProgram(vs,fs,true);
    };
    if(count==3){
        trio_shadow_flat_program_=program(vs_trio_scene_shadow_flat,fs_trio_scene_shadow_flat);
        trio_shadow_texture_program_=program(vs_trio_scene_shadow_texture,fs_trio_scene_shadow_texture);
        if(!bgfx::isValid(trio_shadow_flat_program_)||!bgfx::isValid(trio_shadow_texture_program_))return false;
    }
    if(count>=3){
        third_shadow_sampler_=bgfx::createUniform("s_thirdShadowDepth",bgfx::UniformType::Sampler);
        third_shadow_matrix_=bgfx::createUniform("u_thirdShadowMatrix",bgfx::UniformType::Mat4);
        third_shadow_map_=bgfx::createUniform("u_thirdShadowMap",bgfx::UniformType::Vec4);
        if(!bgfx::isValid(third_shadow_sampler_)||!bgfx::isValid(third_shadow_matrix_)||!bgfx::isValid(third_shadow_map_))return false;
    }
    if(count==4){
        quad_shadow_flat_program_=program(vs_quad_scene_shadow_flat,fs_quad_scene_shadow_flat);
        quad_shadow_texture_program_=program(vs_quad_scene_shadow_texture,fs_quad_scene_shadow_texture);
        fourth_shadow_sampler_=bgfx::createUniform("s_fourthShadowDepth",bgfx::UniformType::Sampler);
        fourth_shadow_matrix_=bgfx::createUniform("u_fourthShadowMatrix",bgfx::UniformType::Mat4);
        fourth_shadow_map_=bgfx::createUniform("u_fourthShadowMap",bgfx::UniformType::Vec4);
        if(!bgfx::isValid(quad_shadow_flat_program_)||!bgfx::isValid(quad_shadow_texture_program_)||
            !bgfx::isValid(fourth_shadow_sampler_)||!bgfx::isValid(fourth_shadow_matrix_)||!bgfx::isValid(fourth_shadow_map_))return false;
    }
    const std::array<const CharacterGpu*,4> actors{&character_,owned_trio_peers_[0].get(),owned_trio_peers_[1].get(),owned_trio_peers_[2].get()};
    for(unsigned i=0;i<count;++i)if(!actors[i]||!actors[i]->SupportsCastShadow()||actors[i]->HasAuthoredCameraMorph()||
        !owned_caster_targets_[i].Resize(512,512)||!bgfx::isValid(owned_caster_targets_[i].SampledDepth()))return false;
    return true;
#endif
}
std::optional<SceneRenderer::OwnedCasterPlan> SceneRenderer::PrepareOwnedCaster(const ActorDrawContext& actor,unsigned slot) const
{
    if(slot>=(owned_bounded_shadow_mode_?owned_bounded_count_:3U)||actor.owner!=slot+1||!actor.actor||!actor.actor->SupportsCastShadow()||
        actor.actor->HasAuthoredCameraMorph()||!actor.actor->CastBounds()||!bgfx::isValid(owned_caster_targets_[slot].SampledDepth()))
        return std::nullopt;
    const auto& b=*actor.actor->CastBounds();
    if(!std::ranges::all_of(b,[](float x){return std::isfinite(x)&&std::abs(x)<=128.F;})||
        b[0]>b[3]||b[1]>b[4]||b[2]>b[5])return std::nullopt;
    const bx::Vec3 local{(b[0]+b[3])*.5F,(b[1]+b[4])*.5F,(b[2]+b[5])*.5F};
    const float span=std::hypot(b[3]-b[0],b[4]-b[1],b[5]-b[2]);
    if(!std::isfinite(span)||span>100.F)return std::nullopt;
    const float radius=std::max(1.5F,std::ceil((span*.54F+.08F)*4.F)/4.F);
    float model[16];bx::mtxSRT(model,1,1,1,0,actor.yaw,0,actor.position[0],actor.position[1],actor.position[2]);
    auto center=bx::mul(local,model);
    const bx::Vec3 toward{light_direction_[0],light_direction_[1],light_direction_[2]};
    const bx::Vec3 up=std::abs(toward.y)>.95F?bx::Vec3{0,0,1}:bx::Vec3{0,1,0};
    const auto right=bx::normalize(bx::cross(up,toward)),vertical=bx::normalize(bx::cross(toward,right));
    const float texel=2.F*radius/owned_caster_targets_[slot].Width();
    for(const auto& axis:{right,vertical}){
        const float v=bx::dot(center,axis);center=bx::add(center,bx::mul(axis,std::round(v/texel)*texel-v));
    }
    const auto eye=bx::add(center,bx::mul(toward,radius+.5F));const float far_depth=2.F*radius+24.F;
    OwnedCasterPlan plan;plan.key={actor.actor,light_direction_,actor.position,actor.yaw,actor.actor->PoseRevision(),b};
    auto& m=plan.matrices;
    bx::mtxLookAt(m.view.data(),eye,center,up);
    bx::mtxOrtho(m.projection.data(),-radius,radius,-radius,radius,.1F,far_depth,0.F,bgfx::getCaps()->homogeneousDepth);
    bx::mtxMul(m.transform.data(),m.view.data(),m.projection.data());
    m.bias=(.006F+radius*.001F)/(far_depth-.1F);
    const auto finite=[](const auto& a){return std::ranges::all_of(a,[](float x){return std::isfinite(x);});};
    if(!finite(m.view)||!finite(m.projection)||!finite(m.transform)||!std::isfinite(m.bias))return std::nullopt;
    return plan;
}
bool SceneRenderer::QueueOwnedCaster(const OwnedCasterPlan& plan,unsigned slot)
{
    const auto id=fate::npr::owned_bounded_cast_views[slot];auto& target=owned_caster_targets_[slot];const auto& m=plan.matrices;
    owned_caster_transform_[slot]=m.transform;owned_caster_bias_[slot]=m.bias;
    bgfx::setViewName(id,"Fate independent owned actor cast depth");
    bgfx::setViewFrameBuffer(id,target.Framebuffer());bgfx::setViewRect(id,0,0,target.Width(),target.Height());
    bgfx::setViewTransform(id,m.view.data(),m.projection.data());bgfx::setViewClear(id,BGFX_CLEAR_DEPTH,0,1.F);
    bgfx::touch(id);
    if(!plan.key.actor->SubmitCastShadow(id,plan.key.root,plan.key.yaw))return false;
    ++owned_caster_builds_[slot];return true;
}

bgfx::ProgramHandle SceneRenderer::SceneShadowReceiverProgram(bool textured)const
{
    if(owned_trio_cast_active_){
        if(owned_bounded_shadow_mode_&&owned_bounded_count_==4)
            return textured?quad_shadow_texture_program_:quad_shadow_flat_program_;
        if(!owned_bounded_shadow_mode_||owned_bounded_count_==3)
            return textured?trio_shadow_texture_program_:trio_shadow_flat_program_;
    }
    return textured?scene_shadow_texture_program_:scene_shadow_flat_program_;
}

void SceneRenderer::BindSceneShadow() const
{
    const auto& style=*scene_shadow_style_;
    const auto* caps=bgfx::getCaps();
    const float params[]={style.strength,scene_shadow_bias_,caps->homogeneousDepth?1.F:0.F,
        caps->originBottomLeft?1.F:0.F};
    const float tint[]={style.tint_linear[0],style.tint_linear[1],style.tint_linear[2],style.softness_texels};
    const float map[]={1.F/scene_shadow_target_.Width(),0.F,0.F,0.F};
    bgfx::setUniform(scene_shadow_matrix_,scene_shadow_transform_.data());
    bgfx::setUniform(scene_shadow_params_,params);
    bgfx::setUniform(scene_shadow_tint_,tint);
    bgfx::setUniform(scene_shadow_map_,map);
    if(owned_trio_cast_active_){
        const std::array samplers{actor_shadow_sampler_,peer_shadow_sampler_,third_shadow_sampler_,fourth_shadow_sampler_};
        const std::array matrices{actor_shadow_matrix_,peer_shadow_matrix_,third_shadow_matrix_,fourth_shadow_matrix_};
        const std::array maps{actor_shadow_map_,peer_shadow_map_,third_shadow_map_,fourth_shadow_map_};
        const unsigned count=owned_bounded_shadow_mode_?owned_bounded_count_:3U;
        constexpr auto flags=BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP|BGFX_SAMPLER_MIN_POINT|BGFX_SAMPLER_MAG_POINT;
        for(unsigned i=0;i<count;++i){
            const float local[]{1.F/owned_caster_targets_[i].Width(),1.F,owned_caster_bias_[i],0.F};
            bgfx::setUniform(matrices[i],owned_caster_transform_[i].data());bgfx::setUniform(maps[i],local);
            bgfx::setTexture(static_cast<std::uint8_t>(2+i),samplers[i],owned_caster_targets_[i].SampledDepth(),flags);
        }
        if(count==1){
            // Existing two-local receiver program with the absent peer
            // disabled. A valid static texture is bound, never sampled;
            // there is no second actor, map allocation or caster submission.
            constexpr float disabled[]{0.F,0.F,0.F,0.F};
            bgfx::setUniform(peer_shadow_matrix_,scene_shadow_transform_.data());bgfx::setUniform(peer_shadow_map_,disabled);
            bgfx::setTexture(3,peer_shadow_sampler_,scene_shadow_target_.SampledDepth(),flags);
        }
        bgfx::setTexture(1,scene_shadow_sampler_,scene_shadow_target_.SampledDepth(),flags);
        return;
    }
    const float local_map[]={actor_shadow_active_ ? 1.F/actor_shadow_target_.Width() : 0.F,
        actor_shadow_active_?1.F:0.F,actor_shadow_bias_,0.F};
    bgfx::setUniform(actor_shadow_matrix_,actor_shadow_transform_.data());
    bgfx::setUniform(actor_shadow_map_,local_map);
    // Disabled actor path still binds a valid read-only texture, but the
    // shader never samples this unit when the actor flag is false.
    bgfx::setTexture(2,actor_shadow_sampler_,actor_shadow_active_ ? actor_shadow_target_.SampledDepth()
        : scene_shadow_target_.SampledDepth(),BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP|
        BGFX_SAMPLER_MIN_POINT|BGFX_SAMPLER_MAG_POINT);
    const float peer_map[]={peer_shadow_active_?1.F/peer_shadow_target_.Width():0.F,
        peer_shadow_active_?1.F:0.F,peer_shadow_bias_,0.F};
    bgfx::setUniform(peer_shadow_matrix_,peer_shadow_transform_.data());
    bgfx::setUniform(peer_shadow_map_,peer_map);
    bgfx::setTexture(3,peer_shadow_sampler_,peer_shadow_active_?peer_shadow_target_.SampledDepth()
        :scene_shadow_target_.SampledDepth(),BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP|
        BGFX_SAMPLER_MIN_POINT|BGFX_SAMPLER_MAG_POINT);
    bgfx::setTexture(1,scene_shadow_sampler_,scene_shadow_target_.SampledDepth(),
        BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP|BGFX_SAMPLER_MIN_POINT|BGFX_SAMPLER_MAG_POINT);
}

bool SceneRenderer::SetActorKeyLight(std::optional<std::array<float,3>> direction,ActorKeySpace space)
{
    if(FreezeOwnedTrioMutation())return false;
    if (!direction) { actor_light_direction_.reset(); actor_light_space_=ActorKeySpace::World; return true; }
    const auto [x,y,z]=*direction;
    const auto length=std::hypot(x,y,z);
    if (!std::isfinite(length) || length<0.001F) return false;
    actor_light_direction_=std::array{x/length,y/length,z/length};
    actor_light_space_=space;
    return true;
}

void SceneRenderer::BindColor(const float* color,const char* semantic,const char* region,
    const std::array<float,3>* actor_direction,bool unlit) const
{
    static const AnimeRamp neutral;
    // The plain character gets a continuous scene-lit diffuse response, not an
    // unlit silhouette or a claim that Fate has switched to a full PBR renderer.
    static const auto smooth=[] {
        AnimeRamp out; out.count=2;
        out.colors[0]={.38F,.38F,.38F,1.F}; out.colors[1]={1.F,1.F,1.F,1.F};
        out.stops[0]={.5F,.5F,0.F,0.F};
        return out;
    }();
    const bool plain_actor=plain_character_presentation_ && actor_direction;
    const auto& ramp = plain_actor ? smooth : anime_enabled_ ? profile_->ForMaterial(semantic,region) : neutral;
    const float options[]{unlit ? 0.F : static_cast<float>(ramp.count), ramp.antialias ? 1.0F : 0.0F, 0, 0};
    const auto& direction=actor_direction ? *actor_direction : light_direction_;
    const float light[]{direction[0],direction[1],direction[2],0};
    // Grade the authored linear base color, not the actor material or alpha.
    // Sky is independently graded because it is an unlit background surface.
    const auto& tint=unlit ? sky_tint_linear_ : environment_tint_linear_;
    const float environment_color[]{color[0]*tint[0],color[1]*tint[1],color[2]*tint[2],color[3]};
    bgfx::setUniform(geometry_color_,actor_direction ? color : environment_color);
    bgfx::setUniform(ramp_light_, light);
    bgfx::setUniform(ramp_options_, options);
    if (actor_direction && !plain_actor && actor_shadow_tint_linear_ && ramp.count>1)
    {
        const auto colors=TintedCharacterShadowBands(ramp,*actor_shadow_tint_linear_);
        bgfx::setUniform(ramp_colors_,colors.data(),8);
    }
    else bgfx::setUniform(ramp_colors_, ramp.colors.data(), 8);
    bgfx::setUniform(ramp_stops_, ramp.stops.data(), 7);
}

bool SceneRenderer::AnimePixelsVerified() const
{
    if (!anime_enabled_ || readback_frame_ == UINT32_MAX || current_frame_ < readback_frame_)
    {
        return false;
    }

    // Interior floor pixels have a constant normal, so derivative-based AA contributes zero here.
    const auto& ramp = profile_->ForMaterial("Stone");
    const float d = light_y_ * 0.5F + 0.5F;
    auto expected = ramp.colors[0];
    for (int i = 0; i < ramp.count - 1; ++i)
    {
        const float edge = ramp.stops[i][0];
        const float width = ramp.stops[i][1];
        float blend = width > 0 ? std::clamp((d - edge + width) / (2 * width), 0.0F, 1.0F)
                                : static_cast<float>(d >= edge);
        blend = blend * blend * (3.0F - 2.0F * blend);
        for (std::size_t channel = 0; channel < 3; ++channel)
        {
            expected[channel] = std::lerp(expected[channel], ramp.colors[i + 1][channel], blend);
        }
    }
    const auto floor = (probe_size / 4 * probe_size + probe_size / 4) * 4;
    const auto gap = (probe_size / 2 * probe_size + probe_size / 2) * 4;
    for (std::size_t channel = 0; channel < 3; ++channel)
    {
        const auto quantized = static_cast<int>(std::lround(255.0F * std::clamp(
            expected[channel] * floor_color[channel], 0.0F, 1.0F)));
        if (std::abs(static_cast<int>(pixels_[floor + channel]) - quantized) > 3)
        {
            return false;
        }
    }
    return pixels_[gap] == 0x26 && pixels_[gap + 1] == 0x34 && pixels_[gap + 2] == 0x45;
}

void SceneRenderer::SetOutlineEnabled(bool enabled)
{
    if(FreezeOwnedTrioMutation())return;
    outline_enabled_ = enabled;
}

bool SceneRenderer::OutlineEnabled() const
{
    return outline_enabled_;
}

void SceneRenderer::DrawOutline(bgfx::ViewId view, int width, int height, const DoorPose& pose,
    const std::array<float, 3>& half_size,float outline_raster_scale) const
{
    float model[16];
    bx::mtxSRT(model, half_size[0], half_size[1], half_size[2], 0, pose.yaw, 0,
        pose.center[0], pose.center[1], pose.center[2]);
    const float viewport[]{static_cast<float>(width), static_cast<float>(height),
        2.5F*outline_raster_scale, 1.75F*outline_raster_scale};
    const float light[]{light_direction_[0],light_direction_[1],light_direction_[2],0};
    bgfx::setTransform(model);
    bgfx::setVertexBuffer(0, box_vertices_);
    bgfx::setUniform(outline_ink_, outline_color.data());
    bgfx::setUniform(outline_viewport_, viewport);
    bgfx::setUniform(ramp_light_, light);
    bgfx::setState(color_writes | BGFX_STATE_DEPTH_TEST_LESS | BGFX_STATE_CULL_CCW | BGFX_STATE_MSAA);
    bgfx::submit(view, outline_program_);
}

bool SceneRenderer::OutlinePixelsVerified(bool visible) const
{
    if (readback_frame_ == UINT32_MAX || current_frame_ < readback_frame_)
    {
        return false;
    }
    int ink_pixels = 0;
    for (std::size_t i = 0; i < pixels_.size(); i += 4)
    {
        if (std::abs(static_cast<int>(pixels_[i]) - 13) <= 2 &&
            std::abs(static_cast<int>(pixels_[i + 1]) - 5) <= 2 &&
            std::abs(static_cast<int>(pixels_[i + 2]) - 23) <= 2)
        {
            ++ink_pixels;
        }
    }
    return visible ? ink_pixels >= 10 && ink_pixels <= 120 : ink_pixels == 0;
}

void SceneRenderer::SetCamera(CameraPlacement camera)
{
    if(FreezeOwnedTrioMutation(true))return;
    camera_ = camera;
}

void SceneRenderer::StartPerspectiveProbe()
{
    if(RejectOwnedTrioLegacy())return;
    camera_probe_ = true;
    SetAnimeEnabled(false);
    RestartProbe();
}

bool SceneRenderer::PerspectivePixelsVerified() const
{
    if (readback_frame_ == UINT32_MAX || current_frame_ < readback_frame_)
    {
        return false;
    }
    int min_x = probe_size, min_y = probe_size, max_x = -1, max_y = -1;
    for (int y = 0; y < probe_size; ++y)
    {
        for (int x = 0; x < probe_size; ++x)
        {
            const auto index = (y * probe_size + x) * 4;
            if (pixels_[index] > 200 && pixels_[index + 1] < 95 && pixels_[index + 2] > 205)
            {
                min_x = std::min(min_x, x);
                max_x = std::max(max_x, x);
                min_y = std::min(min_y, y);
                max_y = std::max(max_y, y);
            }
        }
    }
    const auto width = max_x - min_x + 1;
    const auto height = max_y - min_y + 1;
    return width >= 3 && height > width;
}
