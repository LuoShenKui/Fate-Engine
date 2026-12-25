#include "editor_sdl_input.h"

#include <SDL3/SDL_mouse.h>
#include <imgui.h>
#include <cstdint>

namespace
{
ImGuiKey GuiKey(SDL_Keycode key, SDL_Scancode code)
{
    if (key >= SDLK_A && key <= SDLK_Z)
        return static_cast<ImGuiKey>(static_cast<unsigned>(ImGuiKey_A) + key - SDLK_A);
    if (key >= SDLK_0 && key <= SDLK_9)
        return static_cast<ImGuiKey>(static_cast<unsigned>(ImGuiKey_0) + key - SDLK_0);
    switch (code)
    {
        case SDL_SCANCODE_TAB: return ImGuiKey_Tab;
        case SDL_SCANCODE_LEFT: return ImGuiKey_LeftArrow;
        case SDL_SCANCODE_RIGHT: return ImGuiKey_RightArrow;
        case SDL_SCANCODE_UP: return ImGuiKey_UpArrow;
        case SDL_SCANCODE_DOWN: return ImGuiKey_DownArrow;
        case SDL_SCANCODE_PAGEUP: return ImGuiKey_PageUp;
        case SDL_SCANCODE_PAGEDOWN: return ImGuiKey_PageDown;
        case SDL_SCANCODE_HOME: return ImGuiKey_Home;
        case SDL_SCANCODE_END: return ImGuiKey_End;
        case SDL_SCANCODE_INSERT: return ImGuiKey_Insert;
        case SDL_SCANCODE_DELETE: return ImGuiKey_Delete;
        case SDL_SCANCODE_BACKSPACE: return ImGuiKey_Backspace;
        case SDL_SCANCODE_SPACE: return ImGuiKey_Space;
        case SDL_SCANCODE_RETURN: return ImGuiKey_Enter;
        case SDL_SCANCODE_KP_ENTER: return ImGuiKey_KeypadEnter;
        case SDL_SCANCODE_ESCAPE: return ImGuiKey_Escape;
        case SDL_SCANCODE_F6: return ImGuiKey_F6;
        case SDL_SCANCODE_F7: return ImGuiKey_F7;
        case SDL_SCANCODE_LEFTBRACKET: return ImGuiKey_LeftBracket;
        case SDL_SCANCODE_RIGHTBRACKET: return ImGuiKey_RightBracket;
        case SDL_SCANCODE_F8: return ImGuiKey_F8;
        case SDL_SCANCODE_F10: return ImGuiKey_F10;
        case SDL_SCANCODE_F11: return ImGuiKey_F11;
        case SDL_SCANCODE_F12: return ImGuiKey_F12;
        case SDL_SCANCODE_LCTRL: return ImGuiKey_LeftCtrl;
        case SDL_SCANCODE_RCTRL: return ImGuiKey_RightCtrl;
        case SDL_SCANCODE_LSHIFT: return ImGuiKey_LeftShift;
        case SDL_SCANCODE_RSHIFT: return ImGuiKey_RightShift;
        case SDL_SCANCODE_LALT: return ImGuiKey_LeftAlt;
        case SDL_SCANCODE_RALT: return ImGuiKey_RightAlt;
        case SDL_SCANCODE_LGUI: return ImGuiKey_LeftSuper;
        case SDL_SCANCODE_RGUI: return ImGuiKey_RightSuper;
        default: return ImGuiKey_None;
    }
}

int GuiButton(std::uint8_t button)
{
    switch (button)
    {
        case SDL_BUTTON_LEFT: return 0;
        case SDL_BUTTON_RIGHT: return 1;
        case SDL_BUTTON_MIDDLE: return 2;
        case SDL_BUTTON_X1: return 3;
        case SDL_BUTTON_X2: return 4;
        default: return -1;
    }
}
}

bool QueueEditorInput(const SDL_Event& event, SDL_WindowID editor_window)
{
    if (!ImGui::GetCurrentContext() || editor_window == 0) return false;
    auto& io = ImGui::GetIO();
    switch (event.type)
    {
        case SDL_EVENT_MOUSE_MOTION:
            if (event.motion.windowID != editor_window) return false;
            io.AddMousePosEvent(event.motion.x, event.motion.y);
            return true;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
        {
            if (event.button.windowID != editor_window) return false;
            const auto button = GuiButton(event.button.button);
            if (button < 0) return false;
            io.AddMousePosEvent(event.button.x, event.button.y);
            io.AddMouseButtonEvent(button, event.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
            return true;
        }
        case SDL_EVENT_MOUSE_WHEEL:
        {
            if (event.wheel.windowID != editor_window) return false;
            const auto direction = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0F : 1.0F;
            io.AddMouseWheelEvent(event.wheel.x * direction, event.wheel.y * direction);
            return true;
        }
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
        {
            if (event.key.windowID != editor_window) return false;
            io.AddKeyEvent(ImGuiMod_Ctrl, (event.key.mod & SDL_KMOD_CTRL) != 0);
            io.AddKeyEvent(ImGuiMod_Shift, (event.key.mod & SDL_KMOD_SHIFT) != 0);
            io.AddKeyEvent(ImGuiMod_Alt, (event.key.mod & SDL_KMOD_ALT) != 0);
            io.AddKeyEvent(ImGuiMod_Super, (event.key.mod & SDL_KMOD_GUI) != 0);
            const auto key = GuiKey(event.key.key, event.key.scancode);
            if (key != ImGuiKey_None) io.AddKeyEvent(key, event.type == SDL_EVENT_KEY_DOWN);
            return true;
        }
        case SDL_EVENT_TEXT_INPUT:
            if (event.text.windowID != editor_window || !event.text.text) return false;
            io.AddInputCharactersUTF8(event.text.text);
            return true;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            if (event.window.windowID != editor_window) return false;
            io.AddFocusEvent(event.type == SDL_EVENT_WINDOW_FOCUS_GAINED);
            return true;
        default: return false;
    }
}

void SyncEditorTextInput(SDL_Window* window)
{
    if (!window || !ImGui::GetCurrentContext()) return;
    const bool requested = ImGui::GetIO().WantTextInput && (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
    if (requested && !SDL_TextInputActive(window)) SDL_StartTextInput(window);
    else if (!requested && SDL_TextInputActive(window)) SDL_StopTextInput(window);
}
