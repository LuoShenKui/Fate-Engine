#include "editor_workspace.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"

#include <iostream>
#include <iterator>
#include <vector>
#include <filesystem>
#include <fstream>
#include <SDL3/SDL_mouse.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <string_view>
#include <utility>

namespace
{
bool VerifyCharacterReload(const char* path,const char* manifest_path,const char* replacement_path)
{
    std::string error;
    auto edit=NativeEditSession::Open(path,error);
    if (!edit || !edit->Project().character || edit->Project().bricks.empty()) return false;
    const auto initial_digest=edit->Project().character_runtime_sha256;
    const auto original_recipe=edit->Project().recipe_sha256;
    const auto door=edit->Project().bricks.front().position;
    const auto read=[](const char* file) {
        std::ifstream input(file,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>());
    };
    const auto write=[&](const std::string& bytes) {
        std::ofstream output(manifest_path,std::ios::binary|std::ios::trunc);
        output << bytes;
        output.close();
        return static_cast<bool>(output);
    };
    const auto old_bytes=read(manifest_path), new_bytes=read(replacement_path);
    if (old_bytes.empty() || new_bytes.empty() || old_bytes==new_bytes) return false;
    ImGui::CreateContext();
    const auto verify=[&] {
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        auto& io=ImGui::GetIO();
        io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;
        io.IniFilename=nullptr;
        io.DisplaySize={720,460};
        constexpr std::uint16_t w=720,h=460;
        SceneViewportTarget composite;
        if (!gui.Initialize() || !workspace.Initialize() || !composite.Resize(w,h)) return false;
        const auto frame=[&](bgfx::TextureHandle readback=BGFX_INVALID_HANDLE) {
            ImGui::NewFrame();
            workspace.Draw();
            ImGui::Render();
            bgfx::setViewFrameBuffer(4,composite.Framebuffer());
            bgfx::setViewClear(4,BGFX_CLEAR_COLOR|BGFX_CLEAR_DEPTH,0x212630ff,1.F,0);
            bgfx::touch(4);
            const bool drawn=gui.Submit(*ImGui::GetDrawData(),4,w,h);
            if (bgfx::isValid(readback)) bgfx::blit(5,{.handle=readback},{.handle=composite.Color()});
            bgfx::frame();
            return drawn;
        };
        const auto press=[&] {
            SDL_Event event{};
            event.type=SDL_EVENT_KEY_DOWN;
            event.key.windowID=1;
            event.key.key=SDLK_F8;
            event.key.scancode=SDL_SCANCODE_F8;
            if (!QueueEditorInput(event,1) || !frame()) return false;
            event.type=SDL_EVENT_KEY_UP;
            return QueueEditorInput(event,1) && frame();
        };
        const auto sample=[&] {
            std::vector<std::uint32_t> pixels;
            const auto rb=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,
                BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
            if (!bgfx::isValid(rb)) return pixels;
            if (frame(rb))
            {
                pixels.resize(w*h);
                const auto ready=bgfx::read({.handle=rb},pixels.data());
                if (ready==UINT32_MAX) pixels.clear();
                else while (bgfx::frame()<ready) {}
            }
            bgfx::destroy(rb);
            return pixels;
        };
        // Start and end each visual snapshot with the same verified reload
        // banner so its text does not shift the docked image rectangle.
        if (!frame() || !frame() || !frame() || !press()) return false;
        const auto before=sample();
        if (before.empty() || !write("not an actor manifest") || !press() ||
            edit->Project().character_runtime_sha256!=initial_digest || !edit->Project().character ||
            edit->IsDirty() || !write(new_bytes)) return false;
        auto moved=door;
        moved[0]+=0.2F;
        if (!edit->SelectStep(0) || !edit->MoveSelected(moved) || !press() || !edit->IsDirty() ||
            edit->Project().character_runtime_sha256!=initial_digest || edit->Project().bricks.front().position!=moved ||
            !edit->Undo() || !press() || edit->IsDirty() || edit->SelectedStep() ||
            edit->Project().character_runtime_sha256==initial_digest || edit->Project().recipe_sha256!=original_recipe ||
            edit->Project().bricks.front().position!=door ||
            edit->CreatePlayProject().character_runtime_sha256!=edit->Project().character_runtime_sha256) return false;
        const auto after=sample();
        if (after.size()!=before.size() || !write(old_bytes) || !press() ||
            edit->Project().character_runtime_sha256!=initial_digest) return false;
        // The successful reload banner is identical in all three snapshots.
        const auto restored=sample();
        std::size_t bump=0;
        for (std::size_t i=0;i<before.size() && i<restored.size();++i)
            bump+=before[i]==restored[i] && before[i]!=after[i];
        std::cout << "Native SDL F8 reload: rejected malformed manifests and kept dirty edits; the same Recipe switched characters and restored, reversible viewport pixels=" << bump << '\n';
        return bump>20;
    };
    const bool ok=verify();
    const bool restored=write(old_bytes);
    ImGui::DestroyContext();
    return ok && restored;
}

bool VerifyOutlineControls(const char* path)
{
    std::string error;
    auto edit = NativeEditSession::Open(path,error);
    if (!edit || !edit->Project().SelectedFidelity()) return false;
    const auto preset = edit->Project().SelectedFidelity()->actor_outline;
    ImGui::CreateContext();
    bool ok = false;
    {
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        auto& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.IniFilename = nullptr;
        io.DisplaySize = {720,460};
        SceneViewportTarget composite;
        if (gui.Initialize() && workspace.Initialize() && composite.Resize(720,460))
        {
            const auto draw = [&] {
                ImGui::NewFrame();
                workspace.Draw();
                ImGui::Render();
                bgfx::setViewFrameBuffer(4,composite.Framebuffer());
                const auto done = gui.Submit(*ImGui::GetDrawData(),4,720,460);
                bgfx::frame();
                return done;
            };
            const auto key = [&](SDL_Keycode code,SDL_Scancode physical,SDL_Keymod modifier) {
                SDL_Event event{};
                event.type = SDL_EVENT_KEY_DOWN;
                event.key.windowID = 1;
                event.key.key = code;
                event.key.scancode = physical;
                event.key.mod = modifier;
                if (!QueueEditorInput(event,1) || !draw()) return false;
                event.type = SDL_EVENT_KEY_UP;
                event.key.mod = SDL_KMOD_NONE;
                return QueueEditorInput(event,1) && draw();
            };
            ok = draw() && draw() && draw() &&
                key(SDLK_RIGHTBRACKET,SDL_SCANCODE_RIGHTBRACKET,SDL_KMOD_ALT) &&
                !edit->ActorOutlinePreview() && key(SDLK_F7,SDL_SCANCODE_F7,SDL_KMOD_NONE) &&
                key(SDLK_RIGHTBRACKET,SDL_SCANCODE_RIGHTBRACKET,SDL_KMOD_ALT) &&
                edit->ActorOutlinePreview() && edit->ActorOutlinePreview()->shadow_pixels == preset.shadow_pixels+0.25F &&
                !edit->IsDirty() && edit->Project().SelectedFidelity()->actor_outline.shadow_pixels == preset.shadow_pixels &&
                edit->CreatePlayProject().SelectedFidelity()->actor_outline.shadow_pixels == preset.shadow_pixels+0.25F;
            if (ok)
            {
                // Closed panel must not accept adjustment; an actual F8 reload
                // then clears the session-only override without touching a preset.
                ok = key(SDLK_F7,SDL_SCANCODE_F7,SDL_KMOD_NONE) &&
                    key(SDLK_LEFTBRACKET,SDL_SCANCODE_LEFTBRACKET,SDL_KMOD_ALT) &&
                    edit->ActorOutlinePreview() && edit->ActorOutlinePreview()->shadow_pixels == preset.shadow_pixels+0.25F &&
                    key(SDLK_F8,SDL_SCANCODE_F8,SDL_KMOD_NONE) && !edit->ActorOutlinePreview() &&
                    edit->CreatePlayProject().SelectedFidelity()->actor_outline.shadow_pixels == preset.shadow_pixels;
            }
        }
    }
    ImGui::DestroyContext();
    if (ok) std::cout << "Real SDL native outline panel: F7 and scoped keys preview line changes; Play copies preview, reloading resets it.\n";
    else std::cerr << "Native outline panel input or reset gate failed.\n";
    return ok;
}

bool VerifyRouteOverlay(const char* path,bool expected)
{
    std::string error;
    auto edit = NativeEditSession::Open(path,error);
    if (!edit || !edit->Project().character_route_goal) return false;
    ImGui::CreateContext();
    bool ok = false;
    {
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        auto& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.IniFilename = nullptr;
        io.DisplaySize = {720,460};
        SceneViewportTarget composite;
        if (gui.Initialize() && workspace.Initialize() && composite.Resize(720,460))
        {
            for (int i = 0; i < 3; ++i)
            {
                ImGui::NewFrame();
                workspace.Draw();
                ImGui::Render();
                bgfx::setViewFrameBuffer(4,composite.Framebuffer());
                ok = gui.Submit(*ImGui::GetDrawData(),4,720,460);
                bgfx::frame();
                if (!ok) break;
            }
            std::size_t count = 0;
            float top = std::numeric_limits<float>::infinity(), bottom = -top;
            for (const auto* list : ImGui::GetDrawData()->CmdLists)
                for (const auto& vertex : list->VtxBuffer)
                    if (vertex.col == IM_COL32(105,247,176,255))
                    {
                        ++count;
                        top = std::min(top,vertex.pos.y);
                        bottom = std::max(bottom,vertex.pos.y);
                    }
            ok = ok && workspace.CanPlay() == expected && !edit->IsDirty() &&
                (expected ? count >= 24 && bottom-top > 15.F : count == 0);
            if (ok) std::cout << "Original editor route overlay vertices: " << count
                << "; Play allowed=" << workspace.CanPlay() << (expected ? "; detour vertices present.\n" : ".\n");
        }
    }
    ImGui::DestroyContext();
    return ok;
}
bool Verify(const char* path, bool check_save)
{
    std::string error;
    auto edit = NativeEditSession::Open(path, error);
    if (!edit || edit->Project().bricks.empty() || !edit->SelectStep(0)) return false;
    const auto initial = edit->Project().bricks[0].position;
    auto moved = initial;
    moved[0] += 0.25F;
    if (!edit->MoveSelected(moved)) return false;

    ImGui::CreateContext();
    bool ok = false;
    {
        EditorImguiRenderer gui;
        EditorWorkspace workspace(*edit);
        auto& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.IniFilename = nullptr;
        io.DisplaySize = {640, 400};
        SceneViewportTarget composite;
        if (gui.Initialize() && workspace.Initialize() && composite.Resize(640, 400))
        {
            const auto draw = [&] {
                ImGui::NewFrame();
                workspace.Draw();
                ImGui::Render();
                bgfx::setViewFrameBuffer(4, composite.Framebuffer());
                const auto submitted = gui.Submit(*ImGui::GetDrawData(), 4, 640, 400);
                bgfx::frame();
                return submitted;
            };
            ok = draw() && draw() && draw() && workspace.Session().IsDirty();
            const auto press = [&](SDL_Keycode key, SDL_Scancode physical) {
                SDL_Event event{};
                event.type = SDL_EVENT_KEY_DOWN;
                event.key.windowID = 1;
                event.key.key = key;
                event.key.scancode = physical;
#ifdef __APPLE__
                event.key.mod = (physical == SDL_SCANCODE_F8 || physical == SDL_SCANCODE_ESCAPE) ? SDL_KMOD_NONE : SDL_KMOD_GUI;
#else
                event.key.mod = (physical == SDL_SCANCODE_F8 || physical == SDL_SCANCODE_ESCAPE) ? SDL_KMOD_NONE : SDL_KMOD_CTRL;
#endif
                if (!QueueEditorInput(event, 1) || !draw()) return false;
                event.type = SDL_EVENT_KEY_UP;
                return QueueEditorInput(event, 1) && draw();
            };
            const auto persisted = [&](const std::array<float, 3>& position) {
                const auto reloaded = NativeEditSession::Open(path, error);
                return reloaded && !reloaded->IsDirty() &&
                    reloaded->Project().bricks[0].position == position;
            };
            ok = ok && press(SDLK_Z, SDL_SCANCODE_Z) &&
                !workspace.Session().IsDirty() && workspace.Session().Project().bricks[0].position == initial;
            ok = ok && press(SDLK_Y, SDL_SCANCODE_Y) &&
                workspace.Session().IsDirty() && workspace.Session().Project().bricks[0].position == moved;
            if (check_save)
            {
                ok = ok && persisted(initial) && press(SDLK_S, SDL_SCANCODE_S) &&
                    !workspace.Session().IsDirty() && persisted(moved);
                ok = ok && press(SDLK_Z, SDL_SCANCODE_Z) &&
                    workspace.Session().IsDirty() && persisted(moved);
                ok = ok && press(SDLK_S, SDL_SCANCODE_S) &&
                    !workspace.Session().IsDirty() && persisted(initial);
            }
            if (ok)
            {
                const auto before_drag = workspace.Session().Project().bricks[0].position;
                const auto cursor = [](bool x_axis) -> std::optional<ImVec2> {
                    const auto color = x_axis ? IM_COL32(250,119,112,255) : IM_COL32(133,190,255,255);
                    const auto white = ImGui::GetFontTexUvWhitePixel();
                    float maximum_x = -std::numeric_limits<float>::infinity();
                    float minimum_x = -maximum_x, minimum_y = minimum_x;
                    float maximum_y = -minimum_y;
                    for (const auto* list : ImGui::GetDrawData()->CmdLists)
                        for (const auto& v : list->VtxBuffer)
                            if (v.col == color && v.uv.x == white.x && v.uv.y == white.y)
                            {
                                maximum_x = std::max(maximum_x,v.pos.x);
                                minimum_x = std::min(minimum_x,v.pos.x);
                                minimum_y = std::min(minimum_y,v.pos.y);
                                maximum_y = std::max(maximum_y,v.pos.y);
                            }
                    if (!std::isfinite(maximum_x)) return std::nullopt;
                    // +X points right and +Z upwards in the top-down editor.
                    if (x_axis) return ImVec2{maximum_x-5.F,(minimum_y+maximum_y)*0.5F};
                    return ImVec2{(minimum_x+maximum_x)*0.5F,minimum_y+5.F};
                };
                const auto mouse = [&](SDL_EventType type,const ImVec2& point) {
                    SDL_Event event{};
                    event.type = type;
                    if (type == SDL_EVENT_MOUSE_MOTION)
                    {
                        event.motion.windowID = 1;
                        event.motion.x = point.x;
                        event.motion.y = point.y;
                    }
                    else
                    {
                        event.button.windowID = 1;
                        event.button.button = SDL_BUTTON_LEFT;
                        event.button.x = point.x;
                        event.button.y = point.y;
                    }
                    return QueueEditorInput(event,1) && draw();
                };
                const auto start = cursor(true);
                if (!start) ok = false;
                else
                {
                    const ImVec2 target{start->x+22.F,start->y};
                    const auto start_drag = [&] {
                        return mouse(SDL_EVENT_MOUSE_MOTION,*start) && mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,*start) &&
                            mouse(SDL_EVENT_MOUSE_MOTION,target) &&
                            workspace.Session().Project().bricks[0].position == before_drag;
                    };
                    ok = start_drag() && press(SDLK_ESCAPE,SDL_SCANCODE_ESCAPE) &&
                        mouse(SDL_EVENT_MOUSE_BUTTON_UP,target) &&
                        workspace.Session().Project().bricks[0].position == before_drag && start_drag() &&
                        mouse(SDL_EVENT_MOUSE_BUTTON_UP,target);
                    const auto after_drag = workspace.Session().Project().bricks[0].position;
                    const auto designed = after_drag[0] > before_drag[0] + 0.1F &&
                        after_drag[1] == before_drag[1] && after_drag[2] == before_drag[2];
                    const bool undo = ok && designed && press(SDLK_Z,SDL_SCANCODE_Z) &&
                        workspace.Session().Project().bricks[0].position == before_drag;
                    const bool redo = undo && press(SDLK_Y,SDL_SCANCODE_Y) &&
                        workspace.Session().Project().bricks[0].position == after_drag;
                    if (!redo) std::cerr << "Gizmo gates: drag=" << ok << ", axis=" << designed
                        << ", undo=" << undo << ", redo=" << redo << ", final X="
                        << workspace.Session().Project().bricks[0].position[0] << ".\n";
                    ok = redo;
                    if (ok) std::cout << "Real SDL editor input: X gizmo preview is transient, Escape cancels, release commits exactly one undo.\n";
                    else std::cerr << "Viewport handle SDL drag failed; X before " << before_drag[0]
                        << ", after " << after_drag[0] << ".\n";
                    if (ok && check_save)
                    {
                        ok = persisted(initial) && press(SDLK_S,SDL_SCANCODE_S) && persisted(after_drag) &&
                            press(SDLK_Z,SDL_SCANCODE_Z) && press(SDLK_S,SDL_SCANCODE_S) && persisted(initial);
                    }
                }
                if (ok)
                {
                    const auto primary = workspace.Session().Project().bricks[0].position;
                    auto sibling = primary;
                    sibling[0] += 1.6F;
                    ok = edit->DuplicateSelectedDoor(sibling) && draw() && draw();
                    const auto z = cursor(false);
                    if (!z) ok = false;
                    else
                    {
                        const ImVec2 target{z->x,z->y-18.F};
                        const auto start_z = [&] {
                            return mouse(SDL_EVENT_MOUSE_MOTION,*z) && mouse(SDL_EVENT_MOUSE_BUTTON_DOWN,*z) &&
                                mouse(SDL_EVENT_MOUSE_MOTION,target) &&
                                edit->Project().bricks[1].position == sibling;
                        };
                        ok = ok && start_z() && mouse(SDL_EVENT_MOUSE_MOTION,{-30,-30}) &&
                            mouse(SDL_EVENT_MOUSE_BUTTON_UP,target) && edit->Project().bricks[1].position == sibling &&
                            start_z() && mouse(SDL_EVENT_MOUSE_BUTTON_UP,target);
                        const auto translated = edit->Project().bricks[1].position;
                        ok = ok && edit->SelectedStep() == 1 && edit->Project().bricks[0].position == primary &&
                            translated[2] > sibling[2]+0.1F && translated[0] == sibling[0] && translated[1] == sibling[1] &&
                            press(SDLK_Z,SDL_SCANCODE_Z) && edit->Project().bricks[1].position == sibling;
                        if (ok && check_save)
                        {
                            const auto persisted_sibling = [&] {
                                const auto reopened = NativeEditSession::Open(path,error);
                                return reopened && reopened->Project().bricks.size() == 2 &&
                                    reopened->Project().bricks[0].position == primary &&
                                    reopened->Project().bricks[1].position == translated;
                            };
                            ok = press(SDLK_Y,SDL_SCANCODE_Y) && press(SDLK_S,SDL_SCANCODE_S) && persisted_sibling() &&
                                press(SDLK_Z,SDL_SCANCODE_Z) && press(SDLK_Z,SDL_SCANCODE_Z) &&
                                press(SDLK_S,SDL_SCANCODE_S);
                            const auto clean = NativeEditSession::Open(path,error);
                            ok = ok && clean && clean->Project().bricks.size() == 1 &&
                                clean->Project().bricks[0].position == primary;
                        }
                        if (!ok) std::cerr << "Second door Z drag, cancellation or persistence failed. Z " << translated[2] << ".\n";
                        else std::cout << "Second door Z handle: leaving cancels, one-step undo and first door are independent.\n";
                    }
                }
            }
            if (ok && check_save)
            {
                const auto authored = workspace.Session().Project().bricks[0].position;
                const auto asset = std::filesystem::path(path).parent_path() / "navigation_ring.glb";
                const auto original_size = std::filesystem::file_size(asset);
                {
                    std::ofstream tamper(asset,std::ios::binary|std::ios::app);
                    tamper.put('x');
                    ok = static_cast<bool>(tamper);
                }
                ok = ok && press(SDLK_F8,SDL_SCANCODE_F8) && workspace.Session().Project().bricks[0].position == authored &&
                    !workspace.Session().IsDirty();
                std::error_code fs_error;
                std::filesystem::resize_file(asset,original_size,fs_error);
                ok = ok && !fs_error;

                // A second editor saves a valid revision while the current
                // session has its own unsaved move. Reload must not lose it.
                auto disk = NativeEditSession::Open(path,error);
                auto external = authored;
                auto dirty = authored;
                external[2] += 0.35F;
                dirty[0] += 0.4F;
                const bool original_guard = ok;
                const bool disk_saved = ok && disk && disk->SelectStep(0) &&
                    disk->MoveSelected(external) && disk->Save(error);
                const bool guarded = disk_saved && edit->SelectStep(0) && edit->MoveSelected(dirty) &&
                    press(SDLK_F8,SDL_SCANCODE_F8) && edit->IsDirty() && edit->Project().bricks[0].position == dirty;
                const bool reloaded = guarded && edit->Undo() && press(SDLK_F8,SDL_SCANCODE_F8) &&
                    !edit->IsDirty() && !edit->SelectedStep() && edit->Project().bricks[0].position == external;
                ok = reloaded && !edit->Undo() && persisted(external);
                if (!ok) std::cerr << "Reload gates: invalid=" << original_guard << ", disk=" << disk_saved
                    << ", dirty=" << guarded << ", clean=" << reloaded << ", position="
                    << edit->Project().bricks[0].position[2] << ", expected=" << external[2]
                    << ", error=" << error << ".\n";
                if (ok) std::cout << "Editor reload: invalid digest and dirty state keep live scene; clean verified disk revision replaces it.\n";
                else std::cerr << "Verified editor reload gate failed.\n";
            }
        }
    }
    ImGui::DestroyContext();
    return ok;
}
}

int main(int argc, char** argv)
{
    const bool check_save = argc == 3 && std::string_view(argv[2]) == "--save-staged-recipe";
    const bool route_overlay = argc == 3 && std::string_view(argv[2]) == "--route-overlay";
    const bool route_invalid = argc == 3 && std::string_view(argv[2]) == "--route-unreachable";
    const bool outline_controls = argc == 3 && std::string_view(argv[2]) == "--outline-controls";
    const bool character_reload=argc==5 && std::string_view(argv[2])=="--character-reload";
    if (argc != 2 && !check_save && !route_overlay && !route_invalid && !outline_controls && !character_reload) return 1;
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = init.swapChain.height = 0;
    if (!bgfx::init(init)) return 2;
    const bool ok = bgfx::getRendererType() == init.type &&
        (character_reload ? VerifyCharacterReload(argv[1],argv[3],argv[4]) :
            outline_controls ? VerifyOutlineControls(argv[1]) :
            ((route_overlay || route_invalid) ? VerifyRouteOverlay(argv[1],route_overlay) : Verify(argv[1],check_save)));
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::resetView(4);
    bgfx::resetView(5);
    bgfx::shutdown();
    if (ok && !route_overlay && !route_invalid && !outline_controls && !character_reload) std::cout << (check_save
        ? "Actual editor workspace: SDL shortcuts undo, redo, save and reopen the staged original Recipe.\n"
        : "Actual editor workspace: SDL shortcuts undo and redo the original Recipe door in memory.\n");
    return ok ? 0 : 3;
}
