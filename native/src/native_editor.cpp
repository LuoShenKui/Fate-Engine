#include "editor_workspace.h"
#include "editor_play.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include "native_window.h"

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <utility>

namespace
{
enum class HostExit { Quit, Play, Error };
HostExit RunEditorLoop(SDL_Window* window, const NativeWindowHandles& handles, int width, int height,
    NativeEditSession& edit, std::string& layout)
{
    ImGui::CreateContext();
    const auto gui_context = std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)>(
        ImGui::GetCurrentContext(), ImGui::DestroyContext);
    auto& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;
    EditorImguiRenderer gui;
    if (!layout.empty()) ImGui::LoadIniSettingsFromMemory(layout.data(), layout.size());
    EditorWorkspace workspace(edit);
    if (!gui.Initialize() || !workspace.Initialize())
    {
        std::cerr << "Editor renderer initialization failed.\n";
        return HostExit::Error;
    }
    bool closing = false;
    auto last = SDL_GetTicksNS();
    const auto id = SDL_GetWindowID(window);
    constexpr bgfx::ViewId panel = 4;
    bgfx::setViewClear(panel, BGFX_CLEAR_COLOR, 0x172332ff);
    while (!closing)
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT ||
                (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && event.window.windowID == id))
            {
                if (workspace.MayClose()) closing = true;
                else workspace.RequestClose();
            }
            QueueEditorInput(event, id);
        }
        if (closing) break;
        int logical_w{}, logical_h{}, pixel_w{}, pixel_h{};
        if (!SDL_GetWindowSize(window, &logical_w, &logical_h) ||
            !SDL_GetWindowSizeInPixels(window, &pixel_w, &pixel_h) ||
            logical_w <= 0 || logical_h <= 0 || pixel_w <= 0 || pixel_h <= 0 ||
            (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED))
        {
            SDL_Delay(20);
            continue;
        }
        if (pixel_w > UINT16_MAX || pixel_h > UINT16_MAX) return HostExit::Error;
        ResizeSwapChain(window,handles,width,height,NativeWindowPresentation::EncodedEditor);
        io.DisplaySize = {float(logical_w), float(logical_h)};
        io.DisplayFramebufferScale = {float(width) / logical_w, float(height) / logical_h};
        const auto now = SDL_GetTicksNS();
        io.DeltaTime = std::clamp(float(now - last) / 1.0e9F, 0.0001F, 0.1F);
        last = now;
        ImGui::NewFrame();
        workspace.Draw();
        ImGui::Render();
        SyncEditorTextInput(window);
        if (!gui.Submit(*ImGui::GetDrawData(), panel, width, height))
        {
            std::cerr << "Editor draw submission failed.\n";
            return HostExit::Error;
        }
        bgfx::frame();
        if (workspace.PlayRequested())
        {
            std::size_t length{};
            const auto* saved = ImGui::SaveIniSettingsToMemory(&length);
            layout.assign(saved, length);
            return HostExit::Play;
        }
        closing = workspace.DiscardRequested();
    }
    return HostExit::Quit;
}
}

namespace
{
HostExit RunEditorWindow(NativeEditSession& edit, std::string& layout)
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::cerr << "Editor video initialization failed: " << SDL_GetError() << '\n';
        return HostExit::Error;
    }
    auto sdl = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>(
        SDL_CreateWindow("Fate Engine Editor", 1280, 720, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY),
        SDL_DestroyWindow);
    NativeWindowHandles handles;
    int width{}, height{};
    if (!sdl || !GetNativeWindowHandles(sdl.get(), handles) ||
        !SDL_GetWindowSizeInPixels(sdl.get(), &width, &height) ||
        width <= 0 || height <= 0 || width > UINT16_MAX || height > UINT16_MAX)
    {
        std::cerr << "Editor window unavailable: " << SDL_GetError() << '\n';
        if (sdl) SDL_DestroyWindow(sdl.release());
        SDL_Quit();
        return HostExit::Error;
    }
    bgfx::Init init;
    init.type = GetRequestedRenderer();
    init.platformData.type = handles.handle_type;
    init.swapChain.nwh = handles.native_window;
    init.swapChain.ndt = handles.native_display;
    init.swapChain.width = width;
    init.swapChain.height = height;
    init.reset = NativeWindowResetFlags(NativeWindowPresentation::EncodedEditor);
    init.swapChain.formatDepthStencil = NativeWindowDepthFormat(init.type);
    const bool initialized = bgfx::init(init);
    const auto result = initialized && bgfx::getRendererType() == init.type
        ? RunEditorLoop(sdl.get(), handles, width, height, edit, layout) : HostExit::Error;
    if (!initialized || bgfx::getRendererType() != init.type)
        std::cerr << "Editor could not initialize the requested graphics backend.\n";
    if (initialized) bgfx::shutdown();
    SDL_DestroyWindow(sdl.release());
    SDL_Quit();
    return result;
}
}

int RunNativeEditor(const char* path)
{
    std::string error;
    auto edit = NativeEditSession::Open(path, error);
    if (!edit) { std::cerr << error << '\n'; return EXIT_FAILURE; }
    std::string layout;
    for (;;)
    {
        switch (RunEditorWindow(*edit, layout))
        {
            case HostExit::Quit: return EXIT_SUCCESS;
            case HostExit::Error: return EXIT_FAILURE;
            case HostExit::Play:
                if (RunEditorPlay(*edit) != EXIT_SUCCESS)
                    std::cerr << "Play stopped with an error; editor changes kept.\n";
                break;
        }
    }
}
