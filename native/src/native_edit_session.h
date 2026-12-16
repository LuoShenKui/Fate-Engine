#pragma once

#include "native_project.h"

#include <cstddef>
#include <variant>

// Edits the loaded Recipe's projected Brick instances, not the live world or a
// second scene schema. Step indices are valid only for this open session.
class NativeEditSession
{
public:
    explicit NativeEditSession(NativeProject project);
    static std::optional<NativeEditSession> Open(const char* path, std::string& error);

    // A detached session may be edited in memory, but has no save target.
    bool Save(std::string& error);
    bool IsDirty() const;
    bool CanReload() const { return source_.has_value() && !IsDirty(); }
    std::optional<NativeEditSession> ReadReload(std::string& error) const;

    const NativeProject& Project() const { return project_; }
    std::optional<std::size_t> SelectedStep() const { return selected_; }

    bool SelectStep(std::size_t step);
    // Session preview, copied into Play, not a mutation of the authored Project default.
    bool PreviewFidelity(std::size_t preset);
    bool PreviewActorOutline(const ActorOutlineStyle& style);
    void ResetActorOutlinePreview() { actor_outline_preview_.reset(); }
    const ActorOutlineStyle* ActorOutlinePreview() const
    {
        return actor_outline_preview_ ? &*actor_outline_preview_ : nullptr;
    }
    bool PreviewActorKeyLight(const std::array<float,3>& direction);
    void ResetActorKeyLightPreview() { actor_light_preview_.reset(); }
    const std::optional<std::array<float,3>>& ActorKeyLightPreview() const { return actor_light_preview_; }
    bool MoveSelected(const std::array<float, 3>& position);
    bool DuplicateSelectedDoor(const std::array<float, 3>& position);
    bool Undo();
    bool Redo();
    NativeProject CreatePlayProject() const;

private:
    struct Move
    {
        std::size_t step;
        std::array<float, 3> before;
        std::array<float, 3> after;
    };

    struct Append
    {
        ProjectBrick brick;
        std::string original_step;
        std::size_t step;
        std::size_t previous_selection;
    };
    using Change = std::variant<Move,Append>;
    bool CaptureStepTemplates(std::string& error);
    bool CanCopyStepTemplate(std::size_t step) const;

    NativeProject project_;
    std::optional<ActorOutlineStyle> actor_outline_preview_;
    std::optional<std::array<float,3>> actor_light_preview_;
    std::optional<NativeProjectSource> source_;
    std::vector<std::array<float, 3>> persisted_positions_;
    std::optional<std::size_t> selected_;
    std::vector<std::string> step_templates_;
    std::vector<Change> undo_;
    std::vector<Change> redo_;
};
