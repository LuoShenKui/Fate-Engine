#pragma once

#include "native_project.h"

#include <cstddef>

// Edits the loaded Recipe's projected Brick instances, not the live world or a
// second scene schema. Step indices are valid only for this open session.
class NativeEditSession
{
public:
    explicit NativeEditSession(NativeProject project);

    const NativeProject& Project() const { return project_; }
    std::optional<std::size_t> SelectedStep() const { return selected_; }

    bool SelectStep(std::size_t step);
    bool MoveSelected(const std::array<float, 3>& position);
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

    NativeProject project_;
    std::optional<std::size_t> selected_;
    std::vector<Move> undo_;
    std::vector<Move> redo_;
};
