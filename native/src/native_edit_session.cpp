#include "native_edit_session.h"

#include <algorithm>
#include <cmath>
#include <utility>

NativeEditSession::NativeEditSession(NativeProject project) : project_(std::move(project))
{
    persisted_positions_.reserve(project_.bricks.size());
    for (const auto& brick : project_.bricks)
    {
        persisted_positions_.push_back(brick.position);
    }
}

std::optional<NativeEditSession> NativeEditSession::Open(const char* path, std::string& error)
{
    NativeProjectSource source;
    auto project = LoadNativeProject(path, error, &source);
    if (!project)
    {
        return std::nullopt;
    }
    NativeEditSession session(std::move(*project));
    session.source_ = std::move(source);
    return session;
}

bool NativeEditSession::IsDirty() const
{
    for (std::size_t step = 0; step < project_.bricks.size(); ++step)
    {
        if (project_.bricks[step].position != persisted_positions_[step])
        {
            return true;
        }
    }
    return false;
}

bool NativeEditSession::SelectStep(std::size_t step)
{
    if (step >= project_.bricks.size())
    {
        return false;
    }
    selected_ = step;
    return true;
}

bool NativeEditSession::PreviewFidelity(std::size_t preset)
{
    if (preset >= project_.fidelity_profiles.size()) return false;
    project_.active_fidelity = preset;
    return true;
}

bool NativeEditSession::MoveSelected(const std::array<float, 3>& position)
{
    if (!selected_ || !std::ranges::all_of(position, [](float value) { return std::isfinite(value); }))
    {
        return false;
    }
    auto& brick = project_.bricks[*selected_];
    // The v1 loader currently consumes position_meters only for this kind.
    // Don't let the editor present transforms the runtime silently ignores.
    if (brick.id != "fate.door.basic" || brick.position == position)
    {
        return false;
    }
    undo_.push_back({*selected_, brick.position, position});
    brick.position = position;
    redo_.clear();
    return true;
}

bool NativeEditSession::Undo()
{
    if (undo_.empty())
    {
        return false;
    }
    const auto move = undo_.back();
    redo_.push_back(move);
    undo_.pop_back();
    project_.bricks[move.step].position = move.before;
    return true;
}

bool NativeEditSession::Redo()
{
    if (redo_.empty())
    {
        return false;
    }
    const auto move = redo_.back();
    undo_.push_back(move);
    redo_.pop_back();
    project_.bricks[move.step].position = move.after;
    return true;
}

NativeProject NativeEditSession::CreatePlayProject() const
{
    return project_;
}
