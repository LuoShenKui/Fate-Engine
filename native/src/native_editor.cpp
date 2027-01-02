#include "editor_workspace.h"
#include "editor_play.h"
#include "editor_imgui_renderer.h"
#include "editor_sdl_input.h"
#include "native_window.h"
#include "native_npr_pass_schedule.h"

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
struct EditorHostState
{
    std::string layout;
    std::optional<EditorWorkspace::PresentationState> presentation;
    std::optional<EditorDockState> persisted_dock;
    std::filesystem::path preference_file;
    bool captured_project_layout=false;
    int width=1280,height=720;
};
HostExit RunEditorLoop(SDL_Window* window, const NativeWindowHandles& handles, int width, int height,
    NativeEditSession& edit, EditorHostState& state)
{
    ImGui::CreateContext();
    const auto gui_context = std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)>(
        ImGui::GetCurrentContext(), ImGui::DestroyContext);
    auto& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;
    EditorImguiRenderer gui;
    if (!state.layout.empty()) ImGui::LoadIniSettingsFromMemory(state.layout.data(),state.layout.size());
    EditorWorkspace workspace(edit);
    if (!gui.Initialize() || !workspace.Initialize())
    {
        std::cerr << "Editor renderer initialization failed.\n";
        return HostExit::Error;
    }
    if (state.presentation) workspace.RestorePresentation(*state.presentation);
    else if (state.persisted_dock) workspace.RestoreDockState(*state.persisted_dock);
    bool drew_project=false;
    const auto capture=[&] {
        if (!drew_project || !edit.HasSource()) return;
        std::size_t length{};
        const auto* saved=ImGui::SaveIniSettingsToMemory(&length);
        state.layout.assign(saved,length);
        state.presentation=workspace.CapturePresentation();
        state.persisted_dock=static_cast<const EditorDockState&>(*state.presentation);
        state.captured_project_layout=true;
        int w{},h{};
        if (SDL_GetWindowSize(window,&w,&h) && w>0 && h>0)
        {
            state.width=w;
            state.height=h;
        }
    };
    bool closing = false;
    auto last = SDL_GetTicksNS();
    const auto id = SDL_GetWindowID(window);
    // Native static inspection can submit an actual 2x resolve at view 4.
    // The Editor compositor must own the distinct declared consumer slot.
    constexpr bgfx::ViewId panel=fate::npr::comparison_ui;
    static_assert(fate::npr::Before(fate::npr::BuildNativePassOrder(256,false),
        fate::npr::viewport_resolve,panel));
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
        // The optional companion has a real control/reap lifecycle even if
        // this ordinary window is minimized and does not submit a Draw.
        workspace.PollLocalDraftWindow();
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
        if(workspace.StaticInspectionPresented()){
            const auto order=fate::npr::BuildNativePassOrder(bgfx::getCaps()->limits.maxViews,false);
            if(!fate::npr::Before(order,fate::npr::viewport_color,fate::npr::viewport_resolve)||
               !fate::npr::Before(order,fate::npr::viewport_resolve,panel)){
                std::cerr<<"Static inspection native producer/resolve/Editor view order unavailable.\n";
                bgfx::frame();return HostExit::Error;
            }
            bgfx::setViewOrder(0,order.count,order.ids.data());
        }
        bgfx::setViewFrameBuffer(panel,BGFX_INVALID_HANDLE); // actual Editor backbuffer
        if (!gui.Submit(*ImGui::GetDrawData(), panel, width, height))
        {
            std::cerr << "Editor draw submission failed.\n";
            return HostExit::Error;
        }
        const auto completed_frame=bgfx::frame();
        workspace.ProcessEnvironmentRevisionAfterFrame(completed_frame);
        drew_project|=edit.HasSource();
        if (workspace.PlayRequested())
        {
            capture();
            return HostExit::Play;
        }
        closing = workspace.DiscardRequested();
    }
    capture();
    return HostExit::Quit;
}
}

namespace
{
HostExit RunEditorWindow(NativeEditSession& edit, EditorHostState& state)
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::cerr << "Editor video initialization failed: " << SDL_GetError() << '\n';
        return HostExit::Error;
    }
    int window_w=state.width,window_h=state.height;
    SDL_Rect usable{};
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(),&usable) && usable.w>=640 && usable.h>=400)
    {
        window_w=std::min(window_w,usable.w);
        window_h=std::min(window_h,usable.h);
    }
    auto sdl = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>(
        SDL_CreateWindow("Fate Engine Editor", window_w, window_h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY),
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
    init.reset = NativeWindowResetFlags;
    init.swapChain.flags = NativeWindowSwapChainFlags(NativeWindowPresentation::EncodedEditor);
    init.swapChain.formatDepthStencil = NativeWindowDepthFormat(init.type);
    const bool initialized = bgfx::init(init);
    const auto result = initialized && bgfx::getRendererType() == init.type
        ? RunEditorLoop(sdl.get(), handles, width, height, edit, state) : HostExit::Error;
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
    auto edit = path ? NativeEditSession::Open(path, error) :
        std::optional{NativeEditSession::StartScreen()};
    if (!edit) { std::cerr << error << '\n'; return EXIT_FAILURE; }
    EditorHostState state;
    // SDL resolves the platform-specific per-user application preference
    // directory. The project and the working directory are never written.
    if (auto* folder=SDL_GetPrefPath("FateEngine","NativeEditor"))
    {
        try { state.preference_file=std::filesystem::u8path(folder)/"workspace-layout-v1.json"; }
        catch (const std::exception&) {}
        SDL_free(folder);
    }
    if (auto saved=ReadEditorLayoutPreferences(state.preference_file))
    {
        state.layout=std::move(saved->layout);
        state.persisted_dock=saved->dock;
        state.width=saved->width;state.height=saved->height;
    }
    for (;;)
    {
        switch (RunEditorWindow(*edit, state))
        {
            case HostExit::Quit:
                if (state.captured_project_layout && state.persisted_dock && !state.preference_file.empty() &&
                    !WriteEditorLayoutPreferences(state.preference_file,
                        {std::clamp(state.width,640,7680),std::clamp(state.height,400,4320),*state.persisted_dock,state.layout}))
                    std::cerr<<"Editor layout preference could not be saved; Project is unchanged.\n";
                return EXIT_SUCCESS;
            case HostExit::Error: return EXIT_FAILURE;
            case HostExit::Play:
                if (RunEditorPlay(*edit) != EXIT_SUCCESS)
                    std::cerr << "Play stopped with an error; editor changes kept.\n";
                break;
        }
    }
}
