#include "native_window.h"

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>

#include <cstdint>
#include <iostream>

// Convert the SDL window into the native handles required by bgfx.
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

void ResizeSwapChain(SDL_Window* window,const NativeWindowHandles& handles,int& width,int& height,
    NativeWindowPresentation mode)
{
    int new_width = 0;
    int new_height = 0;
    if (!SDL_GetWindowSizeInPixels(window, &new_width, &new_height) ||
        new_width <= 0 || new_height <= 0 || (new_width == width && new_height == height))
    {
        return;
    }
    width = new_width;
    height = new_height;

    bgfx::SwapChain swap_chain;
    swap_chain.nwh = handles.native_window;
    swap_chain.ndt = handles.native_display;
    swap_chain.width = static_cast<std::uint32_t>(width);
    swap_chain.height = static_cast<std::uint32_t>(height);
    swap_chain.formatDepthStencil = NativeWindowDepthFormat(bgfx::getRendererType());
    swap_chain.flags = NativeWindowSwapChainFlags(mode);
    bgfx::reset(NativeWindowResetFlags,&swap_chain);
    bgfx::setViewRect(NativeWindowSceneView, 0, 0, static_cast<std::uint16_t>(width), static_cast<std::uint16_t>(height));
}
