#pragma once

#include <filesystem>
#include <optional>
#include <string>

// Only process-independent editor chrome. Project paths, asset filters,
// selections, camera and runtime/Recipe state never belong in this file.
struct EditorDockState
{
    bool dock_initialized{},dock_wide{},hierarchy{},inspector{},presentation_open{};
    bool motion{},outline{},actor_light{},scene_light{},scene_shadows{};
    // 0 = no shared-tab preference, 1 = Inspector, 2 = Presentation.
    int active_side_tab=0;
    bool operator==(const EditorDockState&) const=default;
};

struct EditorLayoutPreferences
{
    int width=1280,height=720;
    EditorDockState dock;
    std::string layout;
    bool operator==(const EditorLayoutPreferences&) const=default;
};

std::optional<EditorLayoutPreferences> ReadEditorLayoutPreferences(const std::filesystem::path& file);
bool WriteEditorLayoutPreferences(const std::filesystem::path& file,const EditorLayoutPreferences& settings);
