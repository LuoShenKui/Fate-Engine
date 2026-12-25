#include "editor_sdl_input.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <iostream>

namespace
{
bool VerifyInputPolicy(bool mac_shortcuts)
{
    ImGui::CreateContext();
    ImGui::GetIO().ConfigMacOSXBehaviors = mac_shortcuts;
    auto& events = ImGui::GetCurrentContext()->InputEventsQueue;
    constexpr SDL_WindowID editor = 12;
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = editor;
    event.key.scancode = SDL_SCANCODE_Y;
    event.key.key = SDLK_Z; // A layout can map the physical Y key to Z.
    // The platform shortcut reaches ImGui as its logical Ctrl modifier.
    event.key.mod = mac_shortcuts ? SDL_KMOD_GUI : SDL_KMOD_CTRL;
    const bool accepted_key = QueueEditorInput(event, editor);

    event.key.scancode = SDL_SCANCODE_F6;
    event.key.key = SDLK_F6;
    event.key.mod = SDL_KMOD_NONE;
    const bool accepted_hierarchy = QueueEditorInput(event, editor);

    event = {};
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = editor + 1;
    event.text.text = "\xe6\x9f\xa5"; // 查 (U+67E5).
    const bool rejected_other_window = !QueueEditorInput(event, editor);
    event.text.windowID = editor;
    const bool accepted_text = QueueEditorInput(event, editor);

    event = {};
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.windowID = editor;
    event.button.button = SDL_BUTTON_RIGHT;
    event.button.x = 31.0F;
    event.button.y = 47.0F;
    const bool accepted_click = QueueEditorInput(event, editor);

    event = {};
    event.type = SDL_EVENT_MOUSE_WHEEL;
    event.wheel.windowID = editor;
    event.wheel.direction = SDL_MOUSEWHEEL_FLIPPED;
    event.wheel.y = 2.0F;
    const bool accepted_scroll = QueueEditorInput(event, editor);

    event = {};
    event.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    event.window.windowID = editor;
    const bool accepted_focus = QueueEditorInput(event, editor);

    bool ctrl = false, super = false, undo_key = false, wrong_key = false, hierarchy = false, click = false, point = false, scroll = false, unfocused = false;
    int characters = 0;
    for (const auto& queued : events)
    {
        if (queued.Type == ImGuiInputEventType_Key && queued.Key.Down)
        {
            ctrl |= queued.Key.Key == ImGuiMod_Ctrl;
            super |= queued.Key.Key == ImGuiMod_Super;
            undo_key |= queued.Key.Key == ImGuiKey_Z;
            wrong_key |= queued.Key.Key == ImGuiKey_Y;
            hierarchy |= queued.Key.Key == ImGuiKey_F6;
        }
        if (queued.Type == ImGuiInputEventType_Text && queued.Text.Char == 0x67e5) ++characters;
        if (queued.Type == ImGuiInputEventType_MousePos)
            point |= queued.MousePos.PosX == 31.0F && queued.MousePos.PosY == 47.0F;
        if (queued.Type == ImGuiInputEventType_MouseButton)
            click |= queued.MouseButton.Button == 1 && queued.MouseButton.Down;
        if (queued.Type == ImGuiInputEventType_MouseWheel)
            scroll |= queued.MouseWheel.WheelY == -2.0F;
        if (queued.Type == ImGuiInputEventType_Focus) unfocused |= !queued.AppFocused.Focused;
    }
    const bool ok = accepted_key && rejected_other_window && accepted_text && accepted_click && accepted_scroll &&
        accepted_focus && accepted_hierarchy && hierarchy && ctrl && !super && undo_key && !wrong_key && characters == 1 && click && point && scroll && unfocused;
    ImGui::DestroyContext();
    if (!ok) std::cerr << "SDL editor input failed under "
                       << (mac_shortcuts ? "macOS Cmd" : "standard Ctrl") << " policy\n";
    return ok;
}
}

int main()
{
    const bool standard = VerifyInputPolicy(false);
    const bool mac = VerifyInputPolicy(true);
    if (standard && mac)
        std::cout << "SDL editor input: Ctrl/Cmd+Z, F6, UTF-8/window filtering, click, flipped wheel and focus loss passed\n";
    return standard && mac ? 0 : 1;
}
