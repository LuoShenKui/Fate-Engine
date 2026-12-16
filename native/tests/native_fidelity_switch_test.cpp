#include "native_edit_session.h"
#include "scene_renderer.h"

#include <array>
#include <iostream>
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
    return ab > 100 && bc > 100 && ca > 100 && a == a_again;
}
}

int main(int argc, char** argv)
{
    if (argc != 2) return 1;
    std::string error;
    auto edit = NativeEditSession::Open(argv[1],error);
    if (!edit) { std::cerr << error << '\n'; return 2; }
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = init.swapChain.height = 0;
    if (!bgfx::init(init)) return 3;
    const bool ok = bgfx::getRendererType() == init.type && Verify(*edit,argv[1]);
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::shutdown();
    return ok ? 0 : 4;
}
