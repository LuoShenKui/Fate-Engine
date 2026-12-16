#include "editor_workspace.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"

#include <iostream>
#include <utility>

namespace
{
bool Verify(const char* path)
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
            SDL_Event event{};
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.windowID = 1;
            event.key.key = SDLK_Z;
            event.key.scancode = SDL_SCANCODE_Z;
#ifdef __APPLE__
            event.key.mod = SDL_KMOD_GUI;
#else
            event.key.mod = SDL_KMOD_CTRL;
#endif
            ok = ok && QueueEditorInput(event, 1) && draw() &&
                !workspace.Session().IsDirty() && workspace.Session().Project().bricks[0].position == initial;
            event.type = SDL_EVENT_KEY_UP;
            ok = ok && QueueEditorInput(event, 1) && draw();
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.key = SDLK_Y;
            event.key.scancode = SDL_SCANCODE_Y;
            ok = ok && QueueEditorInput(event, 1) && draw() &&
                workspace.Session().IsDirty() && workspace.Session().Project().bricks[0].position == moved;
        }
    }
    ImGui::DestroyContext();
    return ok;
}
}

int main(int argc, char** argv)
{
    if (argc != 2) return 1;
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = init.swapChain.height = 0;
    if (!bgfx::init(init)) return 2;
    const bool ok = bgfx::getRendererType() == init.type && Verify(argv[1]);
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::resetView(4);
    bgfx::shutdown();
    if (ok) std::cout << "Actual editor workspace: SDL shortcuts undo and redo the original Recipe door in memory.\n";
    return ok ? 0 : 3;
}
