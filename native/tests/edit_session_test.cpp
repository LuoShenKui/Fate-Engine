#include "native_edit_session.h"

#include <iostream>
#include <limits>
#include <utility>

namespace
{
bool Verify(const char* project_path)
{
    std::string error;
    auto project = LoadNativeProject(project_path, error);
    if (!project || project->bricks.size() != 1)
    {
        std::cerr << "expected the locked-room Recipe fixture: " << error << '\n';
        return false;
    }
    // Two instances of the same Brick must be independently addressable.
    project->bricks.push_back(project->bricks.front());
    project->bricks[1].position = {2.0f, 0.0f, 2.0f};
    project->bricks.push_back({"unsupported-fixture-brick", "0.1.0", std::nullopt, {}});
    const auto original = project->bricks[0].position;
    const auto second = project->bricks[1].position;
    NativeEditSession edit(std::move(*project));
    const auto infinity = std::numeric_limits<float>::infinity();
    const std::array<float, 3> first_move{1.0f, 0.0f, 3.0f};
    const std::array<float, 3> second_move{5.5f, 0.0f, 1.5f};
    const auto position = [&](std::size_t step) { return edit.Project().bricks[step].position; };

    if (edit.MoveSelected(first_move) || edit.Undo() || edit.Redo() ||
        !edit.SelectStep(0) || edit.SelectStep(3) || edit.SelectedStep() != 0 ||
        edit.MoveSelected(original) || edit.MoveSelected({infinity, 0.0f, 0.0f}) ||
        !edit.MoveSelected(first_move) || position(0) != first_move || position(1) != second)
    {
        std::cerr << "selection validation or independent transform failed\n";
        return false;
    }

    if (!edit.SelectStep(2) || edit.MoveSelected(first_move) ||
        !edit.SelectStep(1) || !edit.MoveSelected(second_move) ||
        !edit.Undo() || position(1) != second || position(0) != first_move ||
        !edit.Undo() || position(0) != original || edit.Undo() ||
        !edit.Redo() || position(0) != first_move ||
        edit.MoveSelected(second) || !edit.Redo() || position(1) != second_move ||
        !edit.Undo() || !edit.MoveSelected(first_move) || edit.Redo())
    {
        std::cerr << "undo/redo history, validation, or redo invalidation failed\n";
        return false;
    }

    auto play = edit.CreatePlayProject();
    if (play.bricks[0].position != first_move || play.bricks[1].position != first_move ||
        play.recipe_id != edit.Project().recipe_id || play.asset_id != edit.Project().asset_id ||
        play.geometry.positions.empty() || play.geometry.positions != edit.Project().geometry.positions)
    {
        std::cerr << "Play copy did not inherit the edited project\n";
        return false;
    }
    play.bricks[0].position = original;
    play.geometry.positions.front() += 1.0f;
    if (position(0) != first_move || play.geometry.positions.front() == edit.Project().geometry.positions.front())
    {
        std::cerr << "Play copy mutated editor state\n";
        return false;
    }
    return true;
}
}

int main(int argc, char** argv)
{
    return argc == 2 && Verify(argv[1]) ? 0 : 1;
}
