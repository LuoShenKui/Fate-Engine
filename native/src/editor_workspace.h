#pragma once

#include "native_edit_session.h"
#include "scene_renderer.h"

class EditorWorkspace
{
public:
    explicit EditorWorkspace(NativeEditSession& edit);
    bool Initialize();
    void Draw();
    bool MayClose() const { return !edit_.IsDirty() || discard_; }
    void RequestClose() { close_requested_ = true; }
    bool PlayRequested() const { return play_; }
    bool DiscardRequested() const { return discard_; }
    const NativeEditSession& Session() const { return edit_; }
private:
    NativeEditSession& edit_;
    SceneViewportTarget viewport_;
    SceneRenderer scene_;
    std::optional<std::size_t> visible_door_;
    std::array<float, 3> draft_{};
    std::string status_;
    bool close_requested_ = false;
    bool play_ = false;
    bool discard_ = false;
};
