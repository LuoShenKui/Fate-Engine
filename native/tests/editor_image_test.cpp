#include "native_edit_session.h"
#include "scene_renderer.h"
#include "editor_imgui_renderer.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <cmath>
#include <iostream>
#include <vector>

namespace
{
constexpr bgfx::ViewId panel_view = 4, copy_view = 5;
constexpr int panel_w = 640, panel_h = 400;
using Pixel = std::array<std::uint8_t, 4>;

bool VerifyPreviewLimit(NativeEditSession& edit)
{
    SceneRenderer renderer;
    SceneViewportTarget target;
    if (!renderer.Initialize(edit.Project().geometry,false)) return false;
    if (!edit.Project().anime_ramp) return false;
    renderer.SetAnimeProfile(&*edit.Project().anime_ramp);
    if (!renderer.SetAnimeEnabled(true)) return false;
    renderer.SetOutlineEnabled(true);
    constexpr unsigned width=1300,height=790; // over 1280 x 800 budget, under Vulkan size cap
    const auto requested=renderer.SubmitViewport(target,width,height,true);
    const auto ok=bgfx::isValid(requested) && target.Width()==width && target.Height()==height;
    bgfx::frame();
    bgfx::resetView(SceneRenderer::viewport_view);
    std::cout << "Oversized outline preview fell back to single raster=" << ok << '\n';
    return ok;
}

bool RenderProjectImage(NativeEditSession& edit,int scene_w,int scene_h,bool linear_scene,bool supersample=false)
{
    SceneRenderer renderer;
    SceneViewportTarget scene, panel;
    if (!renderer.Initialize(edit.Project().geometry, false) || edit.Project().bricks.empty() ||
        edit.Project().bricks.front().id != "fate.door.basic" ||
        !renderer.SetDoorPose(PoseFromDoorHinge(edit.Project().bricks.front().position, false)) ||
        !panel.Resize(panel_w, panel_h)) return false;
    if (supersample)
    {
        if (!edit.Project().anime_ramp) return false;
        renderer.SetAnimeProfile(&*edit.Project().anime_ramp);
        if (!renderer.SetAnimeEnabled(true)) return false;
        renderer.SetOutlineEnabled(true);
    }
    const auto color = renderer.SubmitViewport(scene, scene_w, scene_h,supersample);
    const int factor=supersample ? 2 : 1;
    const int raster_w=scene_w*factor,raster_h=scene_h*factor;
    if (!bgfx::isValid(color) || scene.Width()!=raster_w || scene.Height()!=raster_h) return false;

    bgfx::setViewFrameBuffer(panel_view, panel.Framebuffer());
    bgfx::setViewClear(panel_view, BGFX_CLEAR_COLOR, 0x811c51ff);
    ImGui::CreateContext();
    EditorImguiRenderer gui;
    if (!gui.Initialize()) { ImGui::DestroyContext(); return false; }
    auto& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;
    io.DisplaySize = {panel_w, panel_h};
    const auto texture_id = supersample ? EditorImguiRenderer::SupersampledSceneTextureId(color,scene_w,scene_h) :
        EditorImguiRenderer::TextureId(color,linear_scene);
    ImVec2 corner{};
    bool docked = false;
    for (int f = 0; f < 3; ++f)
    {
        ImGui::NewFrame();
        const auto dock_id = ImGui::DockSpaceOverViewport();
        ImGui::SetNextWindowDockID(dock_id, ImGuiCond_Once);
        ImGui::Begin("Fate Scene");
        ImGui::Image(ImTextureRef(texture_id), {static_cast<float>(scene_w), static_cast<float>(scene_h)});
        corner = ImGui::GetItemRectMin();
        docked = ImGui::IsWindowDocked();
        ImGui::End();
        ImGui::Render();
    }

    const bool submitted = gui.Submit(*ImGui::GetDrawData(), panel_view, panel_w, panel_h);
    ImGui::DestroyContext();

    const auto stage = [](int w, int h) {
        return bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::RGBA8,
            BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    };
    const auto scene_read = stage(raster_w, raster_h), panel_read = stage(panel_w, panel_h);
    if (!bgfx::isValid(scene_read) || !bgfx::isValid(panel_read))
    {
        if (bgfx::isValid(scene_read)) bgfx::destroy(scene_read);
        if (bgfx::isValid(panel_read)) bgfx::destroy(panel_read);
        return false;
    }
    bgfx::blit(copy_view, {.handle = scene_read}, {.handle = color});
    bgfx::blit(copy_view, {.handle = panel_read}, {.handle = panel.Color()});
    bgfx::frame();
    std::vector<Pixel> a(raster_w * raster_h), b(panel_w * panel_h);
    const auto ra = bgfx::read({.handle = scene_read}, a.data());
    const auto rb = bgfx::read({.handle = panel_read}, b.data());
    const bool read_ok = ra != UINT32_MAX && rb != UINT32_MAX;
    const auto ready = std::max(ra == UINT32_MAX ? 0U : ra, rb == UINT32_MAX ? 0U : rb);
    while (bgfx::frame() < ready) {}
    bgfx::destroy(scene_read);
    bgfx::destroy(panel_read);
    const int x0 = static_cast<int>(corner.x), y0 = static_cast<int>(corner.y);
    if (!read_ok || !docked || !submitted || x0 < 1 || y0 < 1 || x0 + scene_w > panel_w || y0 + scene_h > panel_h) return false;
    int differences = 0, presentation_changes = 0, mixed = 0, differs_from_point=0, max_error=0;
    const auto encode=[](float v) {
        return v<=0.0031308F ? v*12.92F : 1.055F*std::pow(v,1.F/2.4F)-0.055F;
    };
    for (int y = 0; y < scene_h; ++y)
        for (int x = 0; x < scene_w; ++x)
        {
            const auto at=y*factor*raster_w+x*factor;
            const auto& first=a[at];
            const auto& actual=b[(y0+y)*panel_w+x0+x];
            bool partial=false,wrong=false,not_point=false;
            for (unsigned channel=0;channel<4;++channel)
            {
                unsigned sum=0;
                for (int oy=0;oy<factor;++oy)
                    for (int ox=0;ox<factor;++ox)
                    {
                        const auto v=a[at+oy*raster_w+ox][channel];
                        sum+=v;
                        partial|=v!=first[channel];
                    }
                const float v=float(sum)/(255.F*factor*factor);
                const auto expected=std::lround(255.F*(linear_scene && channel<3 ? encode(v) : v));
                const auto sampled=a[at+(factor-1)*raster_w+factor-1][channel]/255.F;
                const int point=std::lround(255.F*(linear_scene && channel<3 ? encode(sampled) : sampled));
                not_point|=std::abs(int(expected)-point)>1;
                const int error=std::abs(int(actual[channel])-int(expected));
                max_error=std::max(max_error,error);
                wrong|=error>(supersample ? 1 : 0);
            }
            differences+=wrong;
            presentation_changes+=actual!=first;
            mixed+=partial;
            differs_from_point+=not_point;
        }
    const bool known_gap = a[raster_h / 2 * raster_w + raster_w / 2] == Pixel{38,52,69,255};
    std::cout << "Docked Fate texture " << scene_w << 'x' << scene_h << " at " << x0 << ',' << y0
              << "; transfer=" << linear_scene << ", errors=" << differences << ", encoded pixels="
              << presentation_changes << "; known gap=" << known_gap << "; raster scale=" << factor
              << "; mixed display pixels=" << mixed << "; pixels that reject nearest sampling=" << differs_from_point
              << "; maximum RGB/alpha error=" << max_error << '\n';
    const bool font_visible = std::any_of(b.begin(), b.begin() + y0 * panel_w, [](const Pixel& pixel) {
        return pixel[0] >= 200 && pixel[1] >= 200 && pixel[2] >= 200;
    });
    return differences == 0 && known_gap && font_visible && (!supersample || differs_from_point>20) &&
        (linear_scene ? presentation_changes > 300 : presentation_changes == 0);
}
bool VerifyNativeResolve(NativeEditSession& edit,int width,int height,bool outlines=true)
{
    SceneRenderer renderer;
    SceneViewportTarget raster,output;
    if (!renderer.Initialize(edit.Project().geometry,false) || !edit.Project().anime_ramp ||
        edit.Project().bricks.empty() ||
        !renderer.SetDoorPose(PoseFromDoorHinge(edit.Project().bricks.front().position,false))) return false;
    renderer.SetAnimeProfile(&*edit.Project().anime_ramp);
    if (!renderer.SetAnimeEnabled(true)) return false;
    renderer.SetOutlineEnabled(outlines);
    const auto texture=renderer.SubmitResolvedViewport(raster,output,width,height);
    if (!bgfx::isValid(texture) || raster.Width()!=width*2 || raster.Height()!=height*2 ||
        output.Width()!=width || output.Height()!=height) return false;
    const auto stage=[](int w,int h) {
        return bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,
            BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
    };
    const auto high=stage(width*2,height*2), low=stage(width,height);
    if (!bgfx::isValid(high) || !bgfx::isValid(low))
    {
        if (bgfx::isValid(high)) bgfx::destroy(high);
        if (bgfx::isValid(low)) bgfx::destroy(low);
        return false;
    }
    bgfx::blit(SceneRenderer::resolve_view+1,{.handle=high},{.handle=raster.Color()});
    bgfx::blit(SceneRenderer::resolve_view+1,{.handle=low},{.handle=texture});
    bgfx::frame();
    std::vector<Pixel> a(width*height*4),b(width*height);
    const auto ra=bgfx::read({.handle=high},a.data()),rb=bgfx::read({.handle=low},b.data());
    const bool read_ok=ra!=UINT32_MAX && rb!=UINT32_MAX;
    const auto end=std::max(ra==UINT32_MAX?0U:ra,rb==UINT32_MAX?0U:rb);
    while (bgfx::frame()<end) {}
    bgfx::destroy(high);bgfx::destroy(low);
    bgfx::resetView(SceneRenderer::resolve_view);
    bgfx::resetView(SceneRenderer::viewport_view);
    if (!read_ok) return false;
    int max_error=0,mixed=0,nonpoint=0;
    for (int y=0;y<height;++y) for (int x=0;x<width;++x)
    {
        const auto at=y*4*width+2*x;
        bool any_mixed=false, inherited=false;
        for (int c=0;c<4;++c)
        {
            const int sum=int(a[at][c])+a[at+1][c]+a[at+2*width][c]+a[at+2*width+1][c];
            any_mixed|=sum!=4*int(a[at][c]);
            const int expected=(sum+2)/4;
            max_error=std::max(max_error,std::abs(int(b[y*width+x][c])-expected));
            inherited|=std::abs(expected-int(a[at][c]))>1;
        }
        mixed+=any_mixed; nonpoint+=inherited;
    }
    std::cout << "Native linear 2x GPU resolve "<<width<<"x"<<height<<"; mixed="<<mixed
              <<"; not nearest="<<nonpoint<<"; max byte error="<<max_error<<'\n';
    return mixed>20 && nonpoint>20 && max_error<=1;
}

}

int main(int argc, char** argv)
{
    std::string err;
    auto edit = argc == 2 ? NativeEditSession::Open(argv[1], err) : std::nullopt;
    if (!edit) { std::cerr << err << '\n'; return 1; }
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = init.swapChain.height = 0;
    if (!bgfx::init(init)) return 2;
    const auto ok = RenderProjectImage(*edit,143,91,false) && RenderProjectImage(*edit,143,91,true) &&
        RenderProjectImage(*edit,97,137,true) && RenderProjectImage(*edit,143,91,true,true) &&
        RenderProjectImage(*edit,97,137,true,true) && VerifyPreviewLimit(*edit) &&
        VerifyNativeResolve(*edit,143,91) && VerifyNativeResolve(*edit,97,137) &&
        VerifyNativeResolve(*edit,143,91,false);
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::resetView(panel_view);
    bgfx::shutdown();
    return ok ? 0 : 3;
}
