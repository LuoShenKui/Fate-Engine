#include "editor_workspace.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"

#include <iostream>
#include <SDL3/SDL_mouse.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <string_view>
#include <utility>

namespace
{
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
                event.key.mod = SDL_KMOD_GUI;
#else
                event.key.mod = SDL_KMOD_CTRL;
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
                const auto cursor = []() -> std::optional<ImVec2> {
                    constexpr auto red = IM_COL32(250,119,112,255);
                    const auto white = ImGui::GetFontTexUvWhitePixel();
                    float maximum_x = -std::numeric_limits<float>::infinity();
                    float minimum_y = std::numeric_limits<float>::infinity();
                    float maximum_y = -minimum_y;
                    for (const auto* list : ImGui::GetDrawData()->CmdLists)
                        for (const auto& v : list->VtxBuffer)
                            if (v.col == red && v.uv.x == white.x && v.uv.y == white.y)
                            {
                                maximum_x = std::max(maximum_x,v.pos.x);
                                minimum_y = std::min(minimum_y,v.pos.y);
                                maximum_y = std::max(maximum_y,v.pos.y);
                            }
                    if (!std::isfinite(maximum_x)) return std::nullopt;
                    // +X in the editor's top-down Fate camera points to screen right.
                    return ImVec2{maximum_x-5.F,(minimum_y+maximum_y)*0.5F};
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
                const auto start = cursor();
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
    if (argc != 2 && !check_save) return 1;
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = init.swapChain.height = 0;
    if (!bgfx::init(init)) return 2;
    const bool ok = bgfx::getRendererType() == init.type && Verify(argv[1], check_save);
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::resetView(4);
    bgfx::shutdown();
    if (ok) std::cout << (check_save
        ? "Actual editor workspace: SDL shortcuts undo, redo, save and reopen the staged original Recipe.\n"
        : "Actual editor workspace: SDL shortcuts undo and redo the original Recipe door in memory.\n");
    return ok ? 0 : 3;
}
