#include "native_project.h"
#include "scene_renderer.h"

#include <algorithm>
#include <array>
#include <iostream>
#include <vector>

namespace
{
constexpr std::uint16_t width = 320, height = 256;
using Pixel = std::array<std::uint8_t, 4>;
using Image = std::vector<Pixel>;

Image Capture(SceneRenderer& scene, SceneViewportTarget& target)
{
    const auto color = scene.SubmitViewport(target, width, height);
    const auto read = bgfx::createTexture2D(width,height,false,1,bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    if (!bgfx::isValid(color) || !bgfx::isValid(read))
    {
        if (bgfx::isValid(read)) bgfx::destroy(read);
        return {};
    }
    bgfx::blit(SceneRenderer::viewport_view+1,{.handle=read},{.handle=color});
    bgfx::frame();
    Image pixels(static_cast<std::size_t>(width)*height);
    const auto ready = bgfx::read({.handle=read},pixels.data());
    if (ready != UINT32_MAX) while (bgfx::frame() < ready) {}
    bgfx::destroy(read);
    return ready == UINT32_MAX ? Image{} : std::move(pixels);
}

bool Verify(const NativeProject& project)
{
    if (!project.character) return false;
    SceneViewportTarget target;
    SceneRenderer renderer;
    if (!renderer.Initialize(project.geometry,false)) return false;
    if (project.anime_ramp)
    {
        renderer.SetAnimeProfile(&*project.anime_ramp);
        renderer.SetAnimeEnabled(true);
    }
    const auto p = project.character_position;
    renderer.SetCamera({{p[0],p[1]+1.35F,p[2]+3.2F},{p[0],p[1]+0.83F,p[2]},true});
    const auto before = Capture(renderer,target);
    if (before.empty() || !renderer.SetCharacter(*project.character,p)) return false;
    const auto rest = Capture(renderer,target);
    if (rest.size() != before.size()) return false;
    const CameraPlacement back{{p[0],p[1]+1.35F,p[2]+3.2F},{p[0],p[1]+0.83F,p[2]},true};
    const auto front_sign = project.character->faces_negative_z ? -1.F : 1.F;
    renderer.SetCamera({{p[0],p[1]+1.48F,p[2]+front_sign*0.65F},{p[0],p[1]+1.39F,p[2]},true});
    const auto front_full = Capture(renderer,target);
    renderer.SetCharacterDetailsEnabled(false);
    const auto front_base = Capture(renderer,target);
    renderer.SetCharacterDetailsEnabled(true);
    if (front_base.size() != front_full.size()) return false;
    renderer.SetCharacterTransparencyEnabled(false);
    const auto front_solid = Capture(renderer,target);
    renderer.SetCharacterTransparencyEnabled(true);
    renderer.SetCamera(back);
    if (front_full.size() != rest.size() || front_solid.size() != rest.size()) return false;
    NativeCharacterMotion motion;
    if (!project.character_motion || !motion.Initialize(*project.character,*project.character_motion) ||
        !motion.SampleLoop(0.0F) || !renderer.SetCharacterPose(motion.WorldPose())) return false;
    const auto start = Capture(renderer,target);
    if (!motion.SampleLoop(project.character_motion->duration_seconds / 2) || !renderer.SetCharacterPose(motion.WorldPose())) return false;
    const auto altered = Capture(renderer,target);
    if (!motion.SampleLoop(project.character_motion->duration_seconds) || !renderer.SetCharacterPose(motion.WorldPose()) ||
        altered.size() != rest.size() || start.size() != rest.size()) return false;
    const auto restored = Capture(renderer,target);
    SceneRenderer door_only;
    const CameraPlacement camera{{p[0],p[1]+1.35F,p[2]+3.2F},{p[0],p[1]+0.83F,p[2]},true};
    const DoorPose occluder{{p[0]+0.70F, p[1]+0.97F, p[2]+0.31F}, 0.0F};
    if (!door_only.Initialize(project.geometry,false)) return false;
    if (project.anime_ramp)
    {
        door_only.SetAnimeProfile(&*project.anime_ramp);
        door_only.SetAnimeEnabled(true);
    }
    door_only.SetCamera(camera);
    if (!renderer.SetDoorPose(occluder) || !door_only.SetDoorPose(occluder)) return false;
    const auto with_door_actor = Capture(renderer,target);
    const auto with_door_only = Capture(door_only,target);
    if (with_door_actor.size() != rest.size() || with_door_only.size() != rest.size()) return false;
    std::size_t actor_pixels = 0, pose_pixels = 0, exposed = 0, covered = 0, blend_pixels = 0, eye_pixels = 0;
    int eye_peak_delta = 0;
    for (std::size_t i = 0; i < rest.size(); ++i)
    {
        actor_pixels += before[i] != rest[i];
        blend_pixels += front_solid[i] != front_full[i];
        eye_pixels += front_base[i] != front_full[i];
        for (std::size_t channel = 0; channel < 3; ++channel)
            eye_peak_delta = std::max(eye_peak_delta, std::abs(int(front_base[i][channel]) - int(front_full[i][channel])));
        if (front_base[i] != front_full[i] && front_solid[i] == front_full[i]) return false;
        pose_pixels += altered[i] != start[i];
        exposed += with_door_actor[i] != with_door_only[i];
        covered += before[i] != rest[i] && with_door_actor[i] == with_door_only[i];
    }
    std::cout << "Actor changed " << actor_pixels << " pixels, single-joint change " << pose_pixels
        << " pixels, partially occluded=" << covered << ", blend-only=" << blend_pixels << ", eye-only=" << eye_pixels << " peak RGB delta=" << eye_peak_delta << ", still exposed=" << exposed << "; bind return identical=" << (start == restored) << '\n';
    return actor_pixels > 300 && pose_pixels > 30 && covered > 100 && blend_pixels > 5 && eye_pixels > 4 && eye_peak_delta >= 4 && exposed > 100 && exposed < actor_pixels && start == restored;
}
}

int main(int argc,char** argv)
{
    if (argc != 2) return 1;
    std::string error;
    auto project = LoadNativeProject(argv[1],error);
    if (!project) { std::cerr << error << '\n'; return 2; }
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = init.swapChain.height = 0;
    if (!bgfx::init(init)) return 3;
    const auto ok = bgfx::getRendererType() == init.type && Verify(*project);
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::shutdown();
    return ok ? 0 : 4;
}
