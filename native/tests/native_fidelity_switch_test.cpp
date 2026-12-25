#include "native_edit_session.h"
#include "scene_renderer.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
#include <string_view>
#include <vector>

namespace
{
using Pixel = std::array<std::uint8_t,4>;
using Image = std::vector<Pixel>;
constexpr std::uint16_t width = 320, height = 256;

Image Capture(SceneRenderer& scene, SceneViewportTarget& target)
{
    const auto color = scene.SubmitViewport(target,width,height);
    if (!bgfx::isValid(color)) return {};
    const auto read = bgfx::createTexture2D(width,height,false,1,bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
    if (!bgfx::isValid(read)) return {};
    bgfx::blit(SceneRenderer::viewport_view+1,{.handle=read},{.handle=color});
    bgfx::frame();
    Image result(static_cast<std::size_t>(width)*height);
    const auto ready = bgfx::read({.handle=read},result.data());
    if (ready != UINT32_MAX) while (bgfx::frame() < ready) {}
    bgfx::destroy(read);
    return ready == UINT32_MAX ? Image{} : std::move(result);
}

std::size_t Changes(const Image& a, const Image& b)
{
    if (a.size() != b.size()) return 0;
    std::size_t count = 0;
    for (std::size_t i = 0; i < a.size(); ++i) count += a[i] != b[i];
    return count;
}

bool VerifySlotLines(const NativeProject& p)
{
    if (!p.character || !p.SelectedFidelity()) return false;
    unsigned face_enabled = 0;
    for (const auto& m : p.character->materials)
    {
        if (m.name == "F00_000_00_Face_00_SKIN")
        {
            if (m.outline_width_scale != 1.6F) return false;
            ++face_enabled;
        }
        else if (m.outline_width_scale != 0.F) return false;
    }
    if (face_enabled != 1) return false;
    auto no_lines = *p.character;
    auto full_actor = *p.character;
    for (auto& m : no_lines.materials) m.outline_width_scale = 0.F;
    for (auto& m : full_actor.materials) m.outline_width_scale = 1.F;
    const auto center = p.character_position;
    const auto front = p.character->faces_negative_z ? -1.F : 1.F;
    const CameraPlacement view{{center[0]+0.24F,center[1]+1.5F,center[2]+2.45F*front},
        {center[0],center[1]+0.92F,center[2]},true};
    const auto draw = [&](const SkinnedCharacter& actor,bool enable) {
        SceneRenderer renderer;
        SceneViewportTarget target;
        if (!renderer.Initialize(p.geometry,false) || !renderer.SetCharacter(actor,center)) return Image{};
        renderer.ApplyFidelity(*p.SelectedFidelity());
        renderer.SetCamera(view);
        renderer.SetOutlineEnabled(enable);
        return Capture(renderer,target);
    };
    const auto plain = draw(*p.character,false);
    const auto partial = draw(*p.character,true);
    const auto all_off = draw(no_lines,true);
    const auto all_on = draw(full_actor,true);
    const auto face_pixels = Changes(plain,partial);
    const auto full_pixels = Changes(plain,all_on);
    std::cout << "Authored slot silhouette: face only " << face_pixels << " pixels; all defaults "
        << full_pixels << "; zero weights exactly no-line=" << (!plain.empty() && plain == all_off) << '\n';
    return !plain.empty() && plain == all_off && face_pixels > 10 && full_pixels > face_pixels + 100;
}

bool VerifyOutlineAuthoring(const char* path,const NativeProject& painted)
{
    namespace fs=std::filesystem;
    const auto bytes=[](const fs::path& file) {
        std::ifstream stream(file,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream),{});
    };
    const auto folder=fs::path(path).parent_path();
    const auto revision_count=[&]() {
        std::size_t count=0;
        for (const auto& entry : fs::directory_iterator(folder))
            if (entry.path().filename().string().starts_with("outline-weights-")) ++count;
        return count;
    };
    const std::string bangs="F00_000_Hair_00_HAIR_01";
    const std::vector<std::string> use{bangs};
    const auto before=bytes(path), unchanged_profile=bytes(folder/"shino_material_profile.json");
    const auto unchanged_mesh=bytes(folder/"actor-vertex-alpha.vrm");
    std::string error;
    const auto edit=NativeEditSession::Open(path,error);
    if (!edit || before.empty() || unchanged_profile.empty() || unchanged_mesh.empty() ||
        edit->PaintedOutlineMaterialSlots()!=use || revision_count()!=0) return false;
    for (const auto& invalid : {std::vector<std::string>{"missing"},
        std::vector<std::string>{bangs,bangs},std::vector<std::string>{"F00_000_Hair_00_HAIR_02"}})
        if (edit->ConfigureCharacterOutlineWeights(invalid,error)) return false;
    if (edit->ConfigureCharacterOutlineWeights(use,error,
        [](const NativeProject&,std::string& e) { e="test renderer refusal"; return false; }) ||
        bytes(path)!=before || revision_count()!=0) return false;
    const auto written=edit->ConfigureCharacterOutlineWeights(use,error);
    if (!written) { std::cerr << error << '\n'; return false; }
    const auto reopened=NativeEditSession::Open(path,error);
    if (!reopened || !reopened->Project().character || reopened->PaintedOutlineMaterialSlots()!=use)
        return false;
    const auto& project=reopened->Project();
    const auto saved=bytes(path);
    bool all_correct=true;
    for (const auto& slot : project.character->materials)
        all_correct &= slot.use_outline_vertex_alpha==(slot.name==bangs);
    if (!all_correct || saved==before || revision_count()!=1 ||
        project.character_runtime_sha256!=painted.character_runtime_sha256 ||
        project.character_material_sha256==edit->Project().character_material_sha256 ||
        bytes(folder/"shino_material_profile.json")!=unchanged_profile ||
        bytes(folder/"actor-vertex-alpha.vrm")!=unchanged_mesh ||
        reopened->ConfigureCharacterOutlineWeights(use,error) || bytes(path)!=saved ||
        !reopened->SavedExportRevision()) return false;
    std::cout << "Native material authoring: three invalid selections and preflight refusal left no files; "
        "only painted bangs are active after cold reopen; source mesh and previous profile unchanged.\n";
    return true;
}

bool VerifyVertexLines(const NativeProject& original,const NativeProject& painted)
{
    if (!original.character || !painted.character || !painted.SelectedFidelity()) return false;
    constexpr std::string_view bangs = "F00_000_Hair_00_HAIR_01", side = "F00_000_Hair_00_HAIR_02";
    const auto& asset = *painted.character;
    auto keep = asset;
    auto width_zero = asset;
    std::size_t bang_primitives = 0, side_primitives = 0, unpainted_primitives = 0;
    for (const auto& p : asset.primitives)
    {
        if (!p.material) continue;
        const auto& slot = asset.materials[*p.material];
        if (slot.use_outline_vertex_alpha != (slot.name == bangs || slot.name == side)) return false;
        if (slot.name == bangs) ++bang_primitives;
        else if (slot.name == side) ++side_primitives;
        else ++unpainted_primitives;
        const float expected = slot.name == bangs ? 0.F : 1.F;
        for (const auto& vertex : asset.vertex_streams[p.vertex_stream])
            if (vertex.outline_vertex_alpha != expected) return false;
    }
    if (!bang_primitives || !side_primitives || !unpainted_primitives) return false;
    for (auto& m : keep.materials) m.use_outline_vertex_alpha = false;
    for (auto& m : width_zero.materials)
    {
        m.use_outline_vertex_alpha = false;
        if (m.name == bangs) m.outline_width_scale = 0.F;
    }
    const auto center = painted.character_position;
    const auto facing = asset.faces_negative_z ? -1.F : 1.F;
    const auto render = [&](const SkinnedCharacter& actor,bool outline) {
        SceneRenderer renderer;
        SceneViewportTarget target;
        if (!renderer.Initialize(painted.geometry,false) || !renderer.SetCharacter(actor,center)) return Image{};
        renderer.ApplyFidelity(*painted.SelectedFidelity());
        renderer.SetCamera({{center[0]+.42F,center[1]+1.53F,center[2]+1.82F*facing},
            {center[0],center[1]+1.34F,center[2]},true});
        renderer.SetOutlineEnabled(outline);
        return Capture(renderer,target);
    };
    const auto bare = render(*original.character,false);
    const auto base = render(*original.character,true);
    const auto normal = render(keep,true);
    const auto weighted = render(asset,true);
    const auto uniform = render(width_zero,true);
    const auto weighted_bare = render(asset,false);
    const auto removed = Changes(base,weighted);
    const auto left = Changes(bare,weighted);
    std::cout << "Distinct alpha streams including packed sparse on interleaved base: " << bang_primitives
        << " bang / " << side_primitives << " side primitives. Removed " << removed << ", retaining " << left
        << " outline pixels; opt-out exact=" << (base == normal) << ", zero-width exact=" << (weighted == uniform)
        << ", skin/scene exact without outline=" << (bare == weighted_bare) << '\n';
    return !bare.empty() && !base.empty() && base == normal && weighted == uniform &&
        bare == weighted_bare && removed > 12 && left > 25;
}

bool Verify(NativeEditSession& edit, const char* path)
{
    const auto& p = edit.Project();
    if (!p.character || p.bricks.empty() || !edit.SelectStep(0) ||
        p.fidelity_profiles.size() != 3 || !p.SelectedFidelity() ||
        p.SelectedFidelity()->id != "classic-cel") return false;
    const auto spawn = p.player_spawn;
    const auto position = p.bricks.front().position;
    SceneViewportTarget target;
    SceneRenderer renderer;
    if (!renderer.Initialize(p.geometry,false) ||
        !renderer.SetDoorPose(PoseFromDoorHinge(position,false)) ||
        !renderer.SetCharacter(*p.character,p.character_position)) return false;
    const auto center = p.character_position;
    const float facing = p.character->faces_negative_z ? -1.F : 1.F;
    renderer.SetCamera({{center[0],center[1]+1.46F,center[2]+2.4F*facing},
        {center[0],center[1]+0.97F,center[2]},true});
    const auto render = [&](std::size_t index, const char* expected) {
        if (!edit.PreviewFidelity(index) || p.SelectedFidelity()->id != expected) return Image{};
        renderer.ApplyFidelity(*p.SelectedFidelity());
        return Capture(renderer,target);
    };
    const auto a = render(0,"classic-cel");
    const auto b = render(1,"bishoujo");
    const auto c = render(2,"volumetric-anime");
    const auto play = edit.CreatePlayProject();
    if (!play.SelectedFidelity() || play.SelectedFidelity()->id != "volumetric-anime" ||
        play.character != p.character || play.bricks.front().position != position ||
        play.player_spawn != spawn || edit.IsDirty() || edit.SelectedStep() != 0 || edit.PreviewFidelity(3)) return false;
    const auto a_again = render(0,"classic-cel");
    std::string error;
    const auto reloaded = NativeEditSession::Open(path,error);
    if (!reloaded || !reloaded->Project().SelectedFidelity() ||
        reloaded->Project().SelectedFidelity()->id != "classic-cel") return false;
    const auto ab = Changes(a,b), bc = Changes(b,c), ca = Changes(c,a);
    std::cout << "Fidelity same room A/B " << ab << ", B/C " << bc << ", C/A " << ca
        << " changed pixels; A restored=" << (a == a_again) << "; Project default, scene and selection retained.\n";
    if (!(ab > 100 && bc > 100 && ca > 100 && a == a_again)) return false;

    // Use the native actor alone; keep camera, rig, ramp, and all material
    // effects fixed while swapping only the author-supplied outline settings.
    renderer.TrimDoorPoses(0);
    const auto& bold_profile = p.fidelity_profiles[0];
    auto thin_profile = bold_profile;
    thin_profile.actor_outline = p.fidelity_profiles[1].actor_outline;
    auto recolored = thin_profile;
    recolored.actor_outline.linear_ink = bold_profile.actor_outline.linear_ink;
    const ActorOutlineStyle legacy_defaults;
    const auto& unchanged = p.fidelity_profiles[2].actor_outline;
    if (unchanged.shadow_pixels != legacy_defaults.shadow_pixels ||
        unchanged.lit_pixels != legacy_defaults.lit_pixels || unchanged.linear_ink != legacy_defaults.linear_ink)
        return false;
    const auto capture_with = [&](const NativeFidelityProfile& style,bool on) {
        renderer.ApplyFidelity(style);
        renderer.SetOutlineEnabled(on);
        return Capture(renderer,target);
    };
    const auto bare = capture_with(bold_profile,false);
    const auto bold = capture_with(bold_profile,true);
    const auto thin = capture_with(thin_profile,true);
    const auto retint = capture_with(recolored,true);
    if (bare.empty() || bold.size() != bare.size() || thin.size() != bare.size() ||
        retint.size() != bare.size() || capture_with(bold_profile,true) != bold) return false;
    std::size_t outer_bold=0, outer_thin=0, retinted_ink=0, escaped_color_mask=0;
    for (std::size_t i=0; i<bare.size(); ++i)
    {
        outer_bold += bare[i] != bold[i];
        outer_thin += bare[i] != thin[i];
        retinted_ink += thin[i] != retint[i] && thin[i] != bare[i] && retint[i] != bare[i];
        escaped_color_mask += (thin[i] != bare[i]) != (retint[i] != bare[i]);
    }
    std::cout << "Actor outline only: classic " << outer_bold << ", bishoujo " << outer_thin
        << " pixels; recolored " << retinted_ink << ", changed coverage by recolor=" << escaped_color_mask
        << ", bold restoration exact.\n";
    if (!(outer_thin > 25 && outer_bold > outer_thin+50 && retinted_ink > 25 && escaped_color_mask == 0)) return false;
    const auto authored = bold_profile.actor_outline;
    auto preview = thin_profile.actor_outline;
    if (!edit.PreviewActorOutline(preview) || !edit.PreviewFidelity(0) || !edit.ActorOutlinePreview() ||
        p.SelectedFidelity()->actor_outline.shadow_pixels != authored.shadow_pixels || edit.IsDirty()) return false;
    const auto edited_play = edit.CreatePlayProject();
    if (!edited_play.SelectedFidelity() || edited_play.SelectedFidelity()->actor_outline.linear_ink != preview.linear_ink ||
        edited_play.SelectedFidelity()->actor_outline.shadow_pixels != preview.shadow_pixels ||
        capture_with(*edited_play.SelectedFidelity(),true) != thin) return false;
    preview.shadow_pixels = 7.F;
    if (edit.PreviewActorOutline(preview) || edit.ActorOutlinePreview()->shadow_pixels != thin_profile.actor_outline.shadow_pixels ||
        !edit.PreviewFidelity(2) || edit.ActorOutlinePreview() || edit.PreviewActorOutline(thin_profile.actor_outline)) return false;
    if (!edit.PreviewFidelity(0) || capture_with(*p.SelectedFidelity(),true) != bold) return false;
    std::cout << "Temporary outline preview reaches Play without changing signed presets; palette switch restores original.\n";
    return true;
}
}

int main(int argc, char** argv)
{
    const bool slots = argc == 3 && std::string_view(argv[2]) == "--slot-lines";
    const bool vertex_lines = argc == 5 && std::string_view(argv[3]) == "--vertex-lines";
    if (argc != 2 && !slots && !vertex_lines) return 1;
    std::string error;
    auto edit = NativeEditSession::Open(argv[1],error);
    if (!edit) { std::cerr << error << '\n'; return 2; }
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = init.swapChain.height = 0;
    if (!bgfx::init(init)) return 3;
    bool verified = false;
    if (vertex_lines)
    {
        const auto painted = NativeEditSession::Open(argv[2],error);
        if (!painted) std::cerr << error << '\n';
        verified = painted && VerifyVertexLines(edit->Project(),painted->Project()) &&
            VerifyOutlineAuthoring(argv[4],painted->Project());
    }
    else verified = slots ? VerifySlotLines(edit->Project()) : Verify(*edit,argv[1]);
    const bool ok = bgfx::getRendererType() == init.type && verified;
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::shutdown();
    return ok ? 0 : 4;
}
