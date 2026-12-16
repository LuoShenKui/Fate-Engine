#include "editor_workspace.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"

#include <iostream>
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
        EditorWorkspace workspace(std::move(*edit));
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
