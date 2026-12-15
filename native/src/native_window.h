#pragma once

#include <bgfx/bgfx.h>

struct SDL_Window;

struct NativeWindowHandles
{
    void* native_window = nullptr;
    void* native_display = nullptr;
    bgfx::NativeWindowHandleType::Enum handle_type = bgfx::NativeWindowHandleType::Default;
};

bool GetNativeWindowHandles(SDL_Window* window, NativeWindowHandles& handles);
bgfx::RendererType::Enum GetRequestedRenderer();

void ResizeSwapChain(SDL_Window* window, const NativeWindowHandles& handles, int& width, int& height);
