#include "native_edit_session.h"
#include "scene_renderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

namespace
{
using Pixel = std::array<std::uint8_t, 4>;
using Image = std::vector<Pixel>;

Image Capture(SceneRenderer& renderer, SceneViewportTarget& target, std::uint16_t width, std::uint16_t height)
{
    const auto color = renderer.SubmitViewport(target, width, height);
    if (!bgfx::isValid(color) || color.idx != target.Color().idx) return {};

    const auto readback = bgfx::createTexture2D(width, height, false, 1, bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    if (!bgfx::isValid(readback)) return {};
    Image pixels(static_cast<std::size_t>(width) * height);
    bgfx::blit(SceneRenderer::viewport_view + 1, {.handle = readback}, {.handle = color});
    bgfx::frame();
    const auto ready = bgfx::read({.handle = readback}, pixels.data());
    if (ready == UINT32_MAX)
    {
        bgfx::destroy(readback);
        return {};
    }
    while (bgfx::frame() < ready) {}
    bgfx::destroy(readback);
    return pixels;
}

bool IsDoor(const Pixel& p)
{
    return p[0] >= 200 && p[1] >= 110 && p[1] <= 150 && p[2] <= 45;
}

bool DoorTranslated(const Image& before, const Image& after, std::uint16_t width)
{
    double previous_x = 0;
    double next_x = 0;
    std::size_t previous_count = 0;
    std::size_t next_count = 0;
    for (std::size_t i = 0; i < before.size(); ++i)
    {
        const bool was_door = IsDoor(before[i]);
        const bool is_door = IsDoor(after[i]);
        if (!was_door && !is_door && before[i] != after[i]) return false;
        if (was_door) { previous_x += i % width; ++previous_count; }
        if (is_door) { next_x += i % width; ++next_count; }
    }
    if (previous_count == 0 || next_count == 0) return false;
    const auto pixels = std::abs(next_x / next_count - previous_x / previous_count);
    std::cout << "door centroid shifted " << pixels << " pixels; non-door pixels unchanged\n";
    return pixels > 4.0;
}

bool HasProjectGeometry(const Image& image, std::uint16_t width, std::uint16_t height)
{
    if (image.size() != static_cast<std::size_t>(width) * height) return false;
    const auto gap = image[(height / 2) * width + width / 2];
    const auto floors = std::count_if(image.begin(), image.end(), [](const Pixel& p) {
        return p[0] <= 40 && p[1] >= 180 && p[2] >= 115;
    });
    const auto doors = std::count_if(image.begin(), image.end(), IsDoor);
    std::cout << width << 'x' << height << " viewport: " << floors << " floor pixels, "
              << doors << " door pixels; center " << int(gap[0]) << ',' << int(gap[1]) << ',' << int(gap[2]) << '\n';
    return gap == Pixel{0x26, 0x34, 0x45, 0xff} && floors > 100 && doors > 6;
}

bool PickMatchesImage(SceneRenderer& renderer, const SceneGeometry& geometry, const Image& image,
    std::uint16_t width, std::uint16_t height, const Image* first_only = nullptr)
{
    std::array<std::size_t, 2> hits{};
    if (image.size() != static_cast<std::size_t>(width) * height) return false;
    for (std::size_t i = 0; i < image.size(); ++i)
    {
        if (!IsDoor(image[i])) continue;
        const auto expected = first_only && !IsDoor((*first_only)[i]) ? 1U : 0U;
        const auto y = (i / width + 0.5F) / height;
        const auto slot = renderer.PickViewportDoor(geometry,width,height,(i % width + 0.5F) / width,
            bgfx::getCaps()->originBottomLeft ? 1.F - y : y);
        if (slot != expected)
        {
            std::cerr << "pick mismatch at " << i % width << ',' << i / width << " expected " << expected
                      << ", got " << int(slot.value_or(99)) << '\n';
            return false;
        }
        ++hits[expected];
    }
    // Center is the fixed background gap in the original fixture; a click
    // there or outside the panel cannot select a door.
    const auto center = image[(height / 2) * width + width / 2];
    if (IsDoor(center) || renderer.PickViewportDoor(geometry,width,height,0.5F,0.5F) ||
        renderer.PickViewportDoor(geometry,width,height,-0.01F,0.5F)) return false;
    std::cout << "Display pixels match viewport door picking: " << hits[0] << "/" << hits[1] << '\n';
    return hits[0] > 0 && (!first_only || hits[1] > 0);
}
bool VerifyRigidOcclusion(const SceneGeometry& original, const std::array<float,3>& hinge)
{
    // An actual GLB-format flattened room triangle patch is submitted to
    // the GPU, in front of otherwise unchanged rendered door positions.
    auto room = original;
    const auto base = static_cast<int>(room.positions.size() / 3);
    const auto x = hinge[0], y = hinge[1] + 2.25F, z = hinge[2];
    room.positions.insert(room.positions.end(),{x,y,z-0.2F, x+1.5F,y,z-0.2F,
        x+1.5F,y,z+0.2F, x,y,z+0.2F});
    room.triangles.insert(room.triangles.end(),{base,base+1,base+2, base,base+2,base+3});
    SceneRenderer renderer;
    SceneViewportTarget target;
    constexpr std::uint16_t w = 143, h = 91;
    if (!renderer.Initialize(room,false) || !renderer.SetDoorPose(PoseFromDoorHinge(hinge,false))) return false;
    const auto blocked = Capture(renderer,target,w,h);
    if (blocked.empty() || std::any_of(blocked.begin(),blocked.end(),IsDoor)) return false;
    renderer.TrimDoorPoses(0);
    const auto without_door = Capture(renderer,target,w,h);
    if (without_door != blocked || !renderer.SetDoorPose(PoseFromDoorHinge(hinge,false))) return false;
    SceneRenderer unblocked_renderer;
    if (!unblocked_renderer.Initialize(original,false) ||
        !unblocked_renderer.SetDoorPose(PoseFromDoorHinge(hinge,false))) return false;
    const auto clear = Capture(unblocked_renderer,target,w,h);
    std::size_t hidden = 0;
    for (std::size_t i = 0; i < clear.size(); ++i)
    {
        if (!IsDoor(clear[i])) continue;
        const auto y_norm = (i / w + 0.5F) / h;
        if (renderer.PickViewportDoor(room,w,h,(i % w + 0.5F) / w,
            bgfx::getCaps()->originBottomLeft ? 1.F - y_norm : y_norm)) return false;
        ++hidden;
    }
    std::cout << "Rigid mesh hides " << hidden << " formerly clickable door pixels.\n";
    return hidden > 6;
}

bool Verify(NativeEditSession& edit)
{
    SceneViewportTarget target;
    SceneRenderer renderer;
    const auto& project = edit.Project();
    const auto door = std::find_if(project.bricks.begin(), project.bricks.end(),
        [](const ProjectBrick& brick) { return brick.id == "fate.door.basic"; });
    if (door == project.bricks.end() || !edit.SelectStep(door - project.bricks.begin()) ||
        !renderer.Initialize(project.geometry, false)) return false;

    const auto original = door->position;
    const auto draw = [&](std::uint16_t w, std::uint16_t h)
    {
        if (!renderer.SetDoorPose(PoseFromDoorHinge(door->position, false))) return Image{};
        return Capture(renderer, target, w, h);
    };

    const auto wide = draw(143, 91);
    const auto previous = target.Framebuffer();
    if (!HasProjectGeometry(wide, 143, 91) || !PickMatchesImage(renderer,project.geometry,wide,143,91) || wide != draw(143, 91) ||
        bgfx::isValid(renderer.SubmitViewport(target, 0, 91)) ||
        target.Framebuffer().idx != previous.idx) return false;

    const auto portrait = draw(97, 137);
    if (target.Framebuffer().idx == previous.idx || !HasProjectGeometry(portrait, 97, 137) || !PickMatchesImage(renderer,project.geometry,portrait,97,137)) return false;
    auto moved = original;
    moved[0] -= 0.9F;
    if (!edit.MoveSelected(moved)) return false;
    const auto changed = draw(97, 137);
    if (!HasProjectGeometry(changed, 97, 137) || !DoorTranslated(portrait, changed, 97)) return false;
    if (!edit.Undo() || draw(97, 137) != portrait) return false;
    return draw(143, 91) == wide && VerifyRigidOcclusion(project.geometry, original);
}
bool VerifyTwoDoors(NativeEditSession& edit,const char* path)
{
    const auto& project = edit.Project();
    if (project.bricks.size() != 2 || !edit.SelectStep(1)) return false;
    SceneRenderer renderer;
    SceneViewportTarget target;
    constexpr std::uint16_t width = 216,height = 144;
    const auto first = project.bricks[0].position, second = project.bricks[1].position;
    if (!renderer.Initialize(project.geometry,false) || !renderer.SetDoorPose(PoseFromDoorHinge(first,false),0)) return false;
    const auto baseline = Capture(renderer,target,width,height);
    if (!renderer.SetDoorPose(PoseFromDoorHinge(second,false),1)) return false;
    const auto before = Capture(renderer,target,width,height);
    if (baseline.empty() || !PickMatchesImage(renderer,project.geometry,before,width,height,&baseline)) return false;
    auto changed = second;
    changed[2] += 0.65F;
    if (!edit.MoveSelected(changed) || !renderer.SetDoorPose(PoseFromDoorHinge(changed,false),1)) return false;
    const auto after = Capture(renderer,target,width,height);
    if (baseline.empty() || before.size() != baseline.size() || after.size() != baseline.size()) return false;
    std::size_t primary = 0, added = 0, changed_pixels = 0;
    for (std::size_t i = 0; i < baseline.size(); ++i)
    {
        if (IsDoor(baseline[i]))
        {
            ++primary;
            if (baseline[i] != before[i] || baseline[i] != after[i]) return false;
        }
        added += IsDoor(before[i]) && !IsDoor(baseline[i]);
        changed_pixels += before[i] != after[i];
    }
    if (primary < 10 || added < 10 || changed_pixels < 10 ||
        !edit.Undo() || !renderer.SetDoorPose(PoseFromDoorHinge(second,false),1) ||
        Capture(renderer,target,width,height) != before || !edit.Redo()) return false;
    std::string error;
    if (!edit.Save(error)) return false;
    const auto reopened = NativeEditSession::Open(path,error);
    if (!reopened || reopened->Project().bricks[0].position != first ||
        reopened->Project().bricks[1].position != changed) return false;
    std::cout << "Two rendered doors: " << primary << " primary pixels unchanged, " << added
              << " second-door pixels, " << changed_pixels << " changed by editing door 1 only.\n";
    return true;
}

}

static bool VerifyCoverage(const NativeProject& project)
{
    SceneRenderer renderer;
    SceneViewportTarget viewport;
    constexpr std::uint16_t w=191,h=127;
    if (project.bricks.empty() || !renderer.Initialize(project.geometry,false) ||
        !renderer.SetDoorPose(PoseFromDoorHinge(project.bricks.front().position,false))) return false;
    renderer.SetCamera({{12.F,13.F,13.F},{4.5F,0.F,4.5F},true});
    const auto basic = Capture(renderer,viewport,w,h);
    renderer.SetViewportSamples(4);
    const auto resolved = Capture(renderer,viewport,w,h);
    if (basic.empty() || resolved.size()!=basic.size() || Capture(renderer,viewport,w,h)!=resolved) return false;
    std::vector<Pixel> flat_palette;
    for (const auto& pixel : basic)
        if (std::ranges::find(flat_palette,pixel) == flat_palette.end()) flat_palette.push_back(pixel);
    std::size_t intermediate=0, away_from_edge=0, changed=0;
    for (std::size_t i=0;i<basic.size();++i)
    {
        if (basic[i]==resolved[i]) continue;
        ++changed;
        if (std::ranges::find(flat_palette,resolved[i]) != flat_palette.end()) continue;
        ++intermediate;
        const int x=i%w,y=i/w;
        bool near_edge=false;
        for (int dy=-1;dy<=1;++dy)
            for (int dx=-1;dx<=1;++dx)
            {
                if (x+dx<0 || x+dx>=w || y+dy<0 || y+dy>=h) continue;
                near_edge |= basic[static_cast<std::size_t>(y+dy)*w+x+dx]!=basic[i];
            }
        away_from_edge += !near_edge;
    }
    renderer.SetViewportSamples(1);
    const bool restored = Capture(renderer,viewport,w,h)==basic;
    std::cout << "Actual scene 4x resolve: " << changed << " changed pixels, " << intermediate
        << " intermediate edge colors, " << away_from_edge << " away from base edges; 1x restored=" << restored << '\n';
    return intermediate>60 && away_from_edge*10<intermediate && restored;
}

int main(int argc, char** argv)
{
    const bool two = argc == 3 && std::string_view(argv[2]) == "--two-door-staged";
    const bool coverage = argc == 3 && std::string_view(argv[2]) == "--coverage";
    if (argc != 2 && !two && !coverage) return 1;
    std::string error;
    auto edit = NativeEditSession::Open(argv[1], error);
    if (!edit)
    {
        std::cerr << error << '\n';
        return 1;
    }

    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = 0;
    init.swapChain.height = 0;
    if (!bgfx::init(init))
    {
        std::cerr << "headless Vulkan could not initialize\n";
        return 1;
    }
    const bool ok = bgfx::getRendererType() == init.type && (coverage ? VerifyCoverage(edit->Project()) : (two ? VerifyTwoDoors(*edit,argv[1]) : Verify(*edit)));
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::shutdown();
    if (!ok) std::cerr << "Fate project viewport pixel or lifecycle verification failed\n";
    if (ok && !two && !coverage) std::cout << "Fate project viewport: wide/portrait, edited door, undo and exact resize round trip\n";
    return ok ? 0 : 1;
}
