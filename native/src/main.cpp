#define SDL_MAIN_HANDLED

#include <SDL3/SDL.h>
#include <bgfx/bgfx.h>

#include <cstdint>
#include <cstdlib>
#include <iostream>

namespace
{

// 把 SDL3 创建的窗口转换为 bgfx 所需的平台原生窗口句柄。
// 第一轮支持 Windows HWND、macOS NSWindow 和 Linux X11。
// Linux Wayland 在当前 bgfx 构建中主动拒绝，待后续启用并验收 Wayland 后再开放。
struct NativeWindowHandles
{
    void* native_window = nullptr;
    void* native_display = nullptr;
    bgfx::NativeWindowHandleType::Enum handle_type = bgfx::NativeWindowHandleType::Default;
};

// 读取平台原生窗口句柄；若当前窗口系统不在本轮支持范围内，则返回 false。
bool GetNativeWindowHandles(SDL_Window* window, NativeWindowHandles& handles)
{
    const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
    if (properties == 0)
    {
        std::cerr << "SDL_GetWindowProperties failed: " << SDL_GetError() << '\n';
        return false;
    }

#if defined(_WIN32)
    // Windows：bgfx Direct3D 后端需要 HWND。
    handles.native_window =
        SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);

#elif defined(__APPLE__)
    // macOS：bgfx Metal 后端可以接受 NSWindow 或 NSView。
    handles.native_window =
        SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);

#elif defined(__linux__)
    // 当前第一轮只启用 X11。Wayland 的 surface/display 句柄先明确拒绝，
    // 避免在 bgfx 未启用 Wayland 支持时错误地假装可以运行。
    const void* wayland_surface =
        SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr);

    if (wayland_surface != nullptr)
    {
        std::cerr
            << "This first Native Room build supports Linux X11 only. "
            << "Wayland support is scheduled for a separate verified backend step.\n";
        return false;
    }

    // X11：ndt 是 Display*，nwh 是 X11 Window ID。
    handles.native_display =
        SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);

    const Sint64 x11_window =
        SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);

    if (x11_window != 0)
    {
        handles.native_window =
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(x11_window));
    }
#else
    std::cerr << "This platform has no native-window mapping in the first bootstrap.\n";
    return false;
#endif

    if (handles.native_window == nullptr)
    {
        std::cerr << "SDL3 did not expose the required native window handle.\n";
        return false;
    }

    return true;
}

// 根据当前桌面平台明确选择目标图形后端。
// 失败时退出并报告错误，不允许自动切换到另一个后端后仍报告成功。
bgfx::RendererType::Enum GetRequestedRenderer()
{
#if defined(_WIN32)
    return bgfx::RendererType::Direct3D12;
#elif defined(__APPLE__)
    return bgfx::RendererType::Metal;
#elif defined(__linux__)
    return bgfx::RendererType::Vulkan;
#else
    return bgfx::RendererType::Count;
#endif
}

} // namespace

int main(int, char**)
{
    // SDL_MAIN_HANDLED 表示应用自行提供 main()；SDL3 不需要旧版 SDL_SetMainReady()。
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
    {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return EXIT_FAILURE;
    }

    // 先创建一个普通可缩放桌面窗口；GPU API 由 bgfx 负责初始化。
    SDL_Window* window = SDL_CreateWindow(
        "Fate Native Room - GPU Bootstrap",
        1280,
        720,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY
    );

    if (window == nullptr)
    {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << '\n';
        SDL_Quit();
        return EXIT_FAILURE;
    }

    NativeWindowHandles native_handles;
    if (!GetNativeWindowHandles(window, native_handles))
    {
        SDL_DestroyWindow(window);
        SDL_Quit();
        return EXIT_FAILURE;
    }

    int width = 0;
    int height = 0;
    if (!SDL_GetWindowSizeInPixels(window, &width, &height) || width <= 0 || height <= 0)
    {
        std::cerr << "SDL_GetWindowSizeInPixels returned an invalid size.\n";
        SDL_DestroyWindow(window);
        SDL_Quit();
        return EXIT_FAILURE;
    }

    // 配置 bgfx 的真实平台句柄、目标后端和交换链尺寸。
    bgfx::Init init;
    init.type = GetRequestedRenderer();
    init.platformData.type = native_handles.handle_type;
    init.swapChain.nwh = native_handles.native_window;
    init.swapChain.ndt = native_handles.native_display;
    init.swapChain.width = static_cast<std::uint32_t>(width);
    init.swapChain.height = static_cast<std::uint32_t>(height);
    init.reset = BGFX_RESET_VSYNC;

    if (!bgfx::init(init))
    {
        std::cerr << "bgfx initialization failed for the requested renderer.\n";
        SDL_DestroyWindow(window);
        SDL_Quit();
        return EXIT_FAILURE;
    }

    std::cout << "Fate Native Room GPU bootstrap started.\n";
    std::cout << "Actual renderer: " << bgfx::getRendererName(bgfx::getRendererType()) << '\n';
    std::cout << "Window size: " << width << " x " << height << " pixels\n";

    // 只绘制清屏，不创建假三角形或模拟 GPU 结果。
    // N0 的验收目标是证明 SDL3 原生窗口与真实 bgfx 后端成功建立交换链并 Present。
    bgfx::setViewClear(
        0,
        BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH,
        0x263445FF,
        1.0F,
        0
    );
    bgfx::setViewRect(0, 0, 0, static_cast<std::uint16_t>(width), static_cast<std::uint16_t>(height));

    bool running = true;
    while (running)
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT ||
                event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            {
                running = false;
            }
        }

        int new_width = 0;
        int new_height = 0;
        if (SDL_GetWindowSizeInPixels(window, &new_width, &new_height) &&
            new_width > 0 && new_height > 0 &&
            (new_width != width || new_height != height))
        {
            width = new_width;
            height = new_height;

            // 窗口尺寸变化后重建 bgfx 交换链，并更新视口。
            // 当前锁定的 bgfx API 使用 Reset Flags + SwapChain 描述来更新交换链尺寸。
            bgfx::SwapChain resized_swap_chain;
            // 显式保留初始化时的原生窗口和显示句柄，避免窗口尺寸变化时丢失主交换链目标。
            resized_swap_chain.nwh = native_handles.native_window;
            resized_swap_chain.ndt = native_handles.native_display;
            resized_swap_chain.width = static_cast<std::uint32_t>(width);
            resized_swap_chain.height = static_cast<std::uint32_t>(height);
            bgfx::reset(BGFX_RESET_VSYNC, &resized_swap_chain);
            bgfx::setViewRect(
                0,
                0,
                0,
                static_cast<std::uint16_t>(width),
                static_cast<std::uint16_t>(height)
            );
        }

        // touch() 保证 View 0 每帧提交；frame() 让 bgfx 执行命令并 Present。
        bgfx::touch(0);
        bgfx::frame();
    }

    // 先释放 GPU 资源和交换链，再销毁 SDL 原生窗口。
    bgfx::shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();

    std::cout << "Fate Native Room GPU bootstrap exited cleanly.\n";
    return EXIT_SUCCESS;
}
