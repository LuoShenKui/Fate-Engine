#pragma once

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_video.h>

// Queue native input into the current ImGui context. Keep quit, resize,
// gameplay controls and window ownership with the host.
bool QueueEditorInput(const SDL_Event& event, SDL_WindowID editor_window);
void SyncEditorTextInput(SDL_Window* window);
