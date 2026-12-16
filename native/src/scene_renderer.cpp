#include "scene_renderer.h"

#include "scene_geometry.h"
#include "player_dimensions.h"

#include <bx/math.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <iterator>
#include <limits>

#ifdef FATE_NATIVE_GEOMETRY_SHADERS
#include "fs_geometry.h"
#include "vs_geometry.h"
#include "fs_outline.h"
#include "vs_outline.h"
#endif

namespace
{
constexpr bgfx::ViewId window_view = 0;
constexpr bgfx::ViewId probe_view = 1;
constexpr bgfx::ViewId copy_view = 2;
constexpr std::uint64_t color_writes = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A;
constexpr std::array<float, 4> outline_color{0.05F, 0.02F, 0.09F, 1.0F};
constexpr std::array<float, 4> floor_color{0.125F, 0.75F, 0.5F, 1.0F};

bgfx::VertexBufferHandle UploadTriangles(std::span<const float> positions, std::span<const int> indices)
{
    struct Vertex { bx::Vec3 position; bx::Vec3 normal; };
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
            const auto normal = bx::normalize(cross);
            vertices.insert(vertices.end(), {{a, normal}, {b, normal}, {c, normal}});
        }
    }
    if (vertices.empty())
    {
        return BGFX_INVALID_HANDLE;
    }
    bgfx::VertexLayout layout;
    layout.begin().add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float).end();
    return bgfx::createVertexBuffer(bgfx::copy(vertices.data(),
        static_cast<std::uint32_t>(vertices.size() * sizeof(Vertex))), layout);
}
}

SceneRenderer::~SceneRenderer()
{
    // The asynchronous readback must finish before its destination is destroyed.
    while (readback_frame_ != UINT32_MAX && current_frame_ < readback_frame_)
    {
        current_frame_ = bgfx::frame();
    }
    if (bgfx::isValid(readback_)) bgfx::destroy(readback_);
    if (bgfx::isValid(program_)) bgfx::destroy(program_);
    if (bgfx::isValid(outline_program_)) bgfx::destroy(outline_program_);
    for (const auto uniform : {geometry_color_, ramp_colors_, ramp_stops_, ramp_light_, ramp_options_, outline_viewport_, outline_ink_})
    {
        if (bgfx::isValid(uniform)) bgfx::destroy(uniform);
    }
    if (bgfx::isValid(box_vertices_)) bgfx::destroy(box_vertices_);
    if (bgfx::isValid(vertices_)) bgfx::destroy(vertices_);
}

bool SceneRenderer::Initialize(const SceneGeometry& geometry, bool verify_pixels)
{
#ifndef FATE_NATIVE_GEOMETRY_SHADERS
    (void)geometry;
    (void)verify_pixels;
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
    outline_program_ = create_program(vs_outline, fs_outline);
    outline_viewport_ = bgfx::createUniform("u_outlineViewport", bgfx::UniformType::Vec4);
    outline_ink_ = bgfx::createUniform("u_outlineInk", bgfx::UniformType::Vec4);
    geometry_color_ = bgfx::createUniform("u_geometryColor", bgfx::UniformType::Vec4);

    ramp_colors_ = bgfx::createUniform("u_rampColors", bgfx::UniformType::Vec4, 8);
    ramp_stops_ = bgfx::createUniform("u_rampStops", bgfx::UniformType::Vec4, 7);
    ramp_light_ = bgfx::createUniform("u_rampLight", bgfx::UniformType::Vec4);
    ramp_options_ = bgfx::createUniform("u_rampOptions", bgfx::UniformType::Vec4);
    vertices_ = UploadTriangles(geometry.positions, geometry.triangles);
    if (!bgfx::isValid(program_) || !bgfx::isValid(outline_program_) || !bgfx::isValid(vertices_) ||
        !bgfx::isValid(outline_viewport_) || !bgfx::isValid(outline_ink_) ||
        !bgfx::isValid(geometry_color_) || !bgfx::isValid(ramp_colors_) ||
        !bgfx::isValid(ramp_stops_) || !bgfx::isValid(ramp_light_) || !bgfx::isValid(ramp_options_))
    {
        return false;
    }

    std::array<float, 3> minimum{geometry.positions[0], geometry.positions[1], geometry.positions[2]};
    auto maximum = minimum;
    for (std::size_t i = 0; i < geometry.positions.size(); ++i)
    {
        auto& low = minimum[i % 3];
        auto& high = maximum[i % 3];
        low = std::min(low, geometry.positions[i]);
        high = std::max(high, geometry.positions[i]);
    }
    half_extent_ = std::max({maximum[0] - minimum[0], maximum[2] - minimum[2], 1.0F}) * 0.6F;
    const bx::Vec3 center{(minimum[0] + maximum[0]) * 0.5F, minimum[1], (minimum[2] + maximum[2]) * 0.5F};
    far_plane_ = (maximum[1] - minimum[1]) + 2.0F * half_extent_;
    bx::mtxLookAt(view_, {center.x, maximum[1] + half_extent_, center.z}, center, {0, 0, 1});

    bgfx::setViewMode(window_view, bgfx::ViewMode::Sequential);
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

bool SceneRenderer::SetCharacter(const SkinnedCharacter& asset, std::array<float, 3> position, bool represents_player)
{
    character_position_ = position;
    character_represents_player_ = represents_player;
    draw_character_ = character_.Initialize(asset);
    return draw_character_;
}

void SceneRenderer::PlaceCharacter(std::array<float,3> position, float yaw)
{
    character_position_ = position;
    character_yaw_ = yaw;
}

bool SceneRenderer::SetCharacterPose(std::span<const CharacterMatrix> pose)
{
    return draw_character_ && character_.Update(pose);
}

void SceneRenderer::ViewMatrices(int width, int height, bool perspective, float* view, float* projection) const
{
    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    if (perspective)
    {
        bx::mtxLookAt(view, {camera_.eye[0], camera_.eye[1], camera_.eye[2]},
            {camera_.target[0], camera_.target[1], camera_.target[2]});
        bx::mtxProj(projection, 55.0F, aspect, 0.05F, 120.0F, bgfx::getCaps()->homogeneousDepth);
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
    if (!width || !height || !(x >= 0 && x < 1 && y >= 0 && y < 1) ||
        doors_.empty() || !bgfx::isValid(program_)) return std::nullopt;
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
    std::optional<std::size_t> picked;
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
            if (hit < nearest) { nearest = hit; picked = i; }
        }
    }
    if (!picked) return std::nullopt;

    // GLB triangles use two-sided rendering and draw before the doors. An
    // equal-depth static surface therefore also hides the authoring proxy.
    const auto point = [&](int index) {
        const auto offset = static_cast<std::size_t>(index) * 3;
        return bx::Vec3{geometry.positions[offset], geometry.positions[offset+1], geometry.positions[offset+2]};
    };
    const auto& triangles = geometry.triangles;
    for (std::size_t i = 0; i + 2 < triangles.size(); i += 3)
    {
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
        if (t >= 0 && t <= nearest + 1e-6F) return std::nullopt;
    }
    return picked;
}

void SceneRenderer::Draw(bgfx::ViewId view, int width, int height, bool has_stencil) const
{
    constexpr auto state = color_writes | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS | BGFX_STATE_MSAA;
    const bool display_scene = view == window_view || view == viewport_view;
    const bool perspective = camera_.follow && (display_scene || camera_probe_);
    float camera_view[16], projection[16];
    ViewMatrices(width, height, perspective, camera_view, projection);
    bgfx::setViewTransform(view, camera_view, projection);
    bgfx::setVertexBuffer(0, vertices_);
    BindColor(floor_color.data(), "Stone");
    bgfx::setState(state);
    bgfx::submit(view, program_);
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
        DrawBox(view, state, doors_[door], door_half_size, door_color, "Wood");
    }
    const auto eye = perspective ? camera_.eye : std::array{0.F,1.F,0.F};
    const auto forward = perspective ? std::array{camera_.target[0]-camera_.eye[0],
        camera_.target[1]-camera_.eye[1],camera_.target[2]-camera_.eye[2]} : std::array{0.F,-1.F,0.F};
    const auto submit_character = [&](bool transparent) {
        character_.Submit(view, character_position_, character_yaw_, eye, forward, transparent, character_eye_detail_enabled_,character_hair_detail_enabled_,character_face_detail_enabled_,perspective,
            [this](const float* color,const char* semantic,const char* region) { BindColor(color,semantic,region,true); });
    };
    if (display_scene && draw_character_) submit_character(false);
    if (player_ && ((display_scene && !character_represents_player_) || (!display_scene && camera_probe_)))
    {
        constexpr float player_color[]{0.85F, 0.32F, 0.88F, 1.0F};
        DrawBox(view, state, *player_, {player_radius, player_half_height, player_radius}, player_color, "Cloth");
    }
    if (anime_enabled_ && outline_enabled_)
    {
        if (display_scene && draw_character_ && has_stencil)
            character_.SubmitOutline(view,character_position_,character_yaw_,width,height,ActorLightDirection(),actor_outline_style_,eye,perspective);
        for (std::size_t door = 0; door < visible_doors; ++door) DrawOutline(view, width, height, doors_[door], door_half_size);
        if (player_ && display_scene && !character_represents_player_)
        {
            DrawOutline(view, width, height, *player_, {player_radius, player_half_height, player_radius});
        }
    }
    if (display_scene && draw_character_ && character_transparency_enabled_) submit_character(true);
}

void SceneRenderer::DrawBox(bgfx::ViewId view, std::uint64_t state, const DoorPose& pose,
    const std::array<float, 3>& half_size, const float* color, const char* semantic) const
{
    float model[16];
    bx::mtxSRT(model, half_size[0], half_size[1], half_size[2], 0, pose.yaw, 0,
        pose.center[0], pose.center[1], pose.center[2]);
    bgfx::setTransform(model);
    bgfx::setVertexBuffer(0, box_vertices_);
    BindColor(color, semantic);
    bgfx::setState(state);
    bgfx::submit(view, program_);
}

void SceneRenderer::Submit(int width, int height, bool draw_window)
{
    if (draw_window) Draw(window_view, width, height, true);
    if (bgfx::isValid(probe_target_.Framebuffer()) && !probe_submitted_)
    {
        Draw(probe_view, probe_size, probe_size);
        bgfx::blit(copy_view, {.handle = readback_}, {.handle = probe_target_.Color()});
        probe_submitted_ = true;
    }
}

bgfx::TextureHandle SceneRenderer::SubmitViewport(SceneViewportTarget& target,
    std::uint32_t width, std::uint32_t height)
{
    if (!bgfx::isValid(program_) || !target.Resize(width,height,draw_character_,viewport_samples_))
    {
        return BGFX_INVALID_HANDLE;
    }
    bgfx::setViewName(viewport_view, "Fate scene viewport");
    bgfx::setViewMode(viewport_view, bgfx::ViewMode::Sequential);
    bgfx::setViewFrameBuffer(viewport_view, target.Framebuffer());
    bgfx::setViewRect(viewport_view, 0, 0, target.Width(), target.Height());
    const auto clear = BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH | (target.HasStencil() ? BGFX_CLEAR_STENCIL : 0);
    bgfx::setViewClear(viewport_view,clear,scene_clear_color,1.F,0);
    Draw(viewport_view,target.Width(),target.Height(),target.HasStencil());
    return target.Color();
}

void SceneRenderer::EndFrame(std::uint32_t frame)
{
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
        box_vertices_ = UploadTriangles(box, triangles);
    }
    return bgfx::isValid(box_vertices_);
}

bool SceneRenderer::StartDoorUseFeedback(std::size_t door,bool open,const DoorUseFeedbackStyle& style)
{
    if (door>=doors_.size() || !std::isfinite(style.seconds) || style.seconds<=0.F) return false;
    if (door_use_feedback_.size()<doors_.size()) door_use_feedback_.resize(doors_.size());
    door_use_feedback_[door]={open ? style.open_color : style.close_color,style.seconds,style.seconds};
    return true;
}

void SceneRenderer::AdvanceDoorUseFeedback(float seconds)
{
    if (!std::isfinite(seconds) || seconds<=0.F) return;
    for (auto& pulse : door_use_feedback_) pulse.remaining=std::max(0.F,pulse.remaining-seconds);
}

std::size_t SceneRenderer::ActiveDoorUseFeedbackCount() const
{
    return std::ranges::count_if(door_use_feedback_,[](const auto& pulse) {return pulse.remaining>0.F;});
}

void SceneRenderer::TrimDoorPoses(std::size_t count)
{
    if (count < doors_.size()) doors_.resize(count);
    if (count < door_use_feedback_.size()) door_use_feedback_.resize(count);
}

bool SceneRenderer::SetDoorPose(const DoorPose& pose, std::size_t door)
{
    if (door > doors_.size() || !EnsureBoxMesh()) return false;
    if (door == doors_.size()) doors_.push_back(pose);
    else doors_[door] = pose;
    return true;
}

bool SceneRenderer::SetPlayerFeet(const std::array<float, 3>& feet)
{
    player_ = DoorPose{{feet[0], feet[1] + player_half_height, feet[2]}, 0.0F};
    return EnsureBoxMesh();
}

void SceneRenderer::RestartProbe()
{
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
    profile_ = profile;
}

void SceneRenderer::ApplyFidelity(const NativeFidelityProfile& profile)
{
    SetAnimeProfile(&profile.ramp);
    actor_outline_style_ = profile.actor_outline;
    SetViewportSamples(profile.viewport_samples);
    SetAnimeEnabled(true);
    SetOutlineEnabled(profile.outlines);
    SetCharacterEyeDetailEnabled(profile.eye);
    SetCharacterHairDetailEnabled(profile.hair);
    SetCharacterFaceDetailEnabled(profile.face);
    SetRampLightDirection(profile.key_light);
    actor_light_direction_.reset();
    SetActorKeyLight(profile.actor_key_light);
}

bool SceneRenderer::SetAnimeEnabled(bool enabled)
{
    anime_enabled_ = enabled && profile_ != nullptr;
    return anime_enabled_;
}

void SceneRenderer::SetRampLightY(float y)
{
    light_y_ = std::clamp(y,-1.0F,1.0F);
    light_direction_ = {0.F,light_y_,std::sqrt(1.F-light_y_*light_y_)};
}

bool SceneRenderer::SetRampLightDirection(const std::array<float,3>& direction)
{
    const auto length = std::hypot(direction[0],direction[1],direction[2]);
    if (!std::isfinite(length) || length < 1.0e-5F) return false;
    light_direction_ = {direction[0]/length,direction[1]/length,direction[2]/length};
    light_y_ = light_direction_[1];
    return true;
}

bool SceneRenderer::SetActorKeyLight(std::optional<std::array<float,3>> direction)
{
    if (!direction) { actor_light_direction_.reset(); return true; }
    const auto [x,y,z]=*direction;
    const auto length=std::hypot(x,y,z);
    if (!std::isfinite(length) || length<0.001F) return false;
    actor_light_direction_=std::array{x/length,y/length,z/length};
    return true;
}

void SceneRenderer::BindColor(const float* color, const char* semantic,const char* region,bool actor) const
{
    static const AnimeRamp neutral;
    const auto& ramp = anime_enabled_ ? profile_->ForMaterial(semantic,region) : neutral;
    const float options[]{static_cast<float>(ramp.count), ramp.antialias ? 1.0F : 0.0F, 0, 0};
    const auto& direction=actor ? ActorLightDirection() : light_direction_;
    const float light[]{direction[0],direction[1],direction[2],0};
    bgfx::setUniform(geometry_color_, color);
    bgfx::setUniform(ramp_light_, light);
    bgfx::setUniform(ramp_options_, options);
    bgfx::setUniform(ramp_colors_, ramp.colors.data(), 8);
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
    outline_enabled_ = enabled;
}

bool SceneRenderer::OutlineEnabled() const
{
    return outline_enabled_;
}

void SceneRenderer::DrawOutline(bgfx::ViewId view, int width, int height, const DoorPose& pose,
    const std::array<float, 3>& half_size) const
{
    float model[16];
    bx::mtxSRT(model, half_size[0], half_size[1], half_size[2], 0, pose.yaw, 0,
        pose.center[0], pose.center[1], pose.center[2]);
    const float viewport[]{static_cast<float>(width), static_cast<float>(height), 2.5F, 1.75F};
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
    camera_ = camera;
}

void SceneRenderer::StartPerspectiveProbe()
{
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
