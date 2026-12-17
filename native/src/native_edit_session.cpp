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
    if (!session.CaptureStepTemplates(error)) return std::nullopt;
    return session;
}

std::optional<NativeEditSession> NativeEditSession::ReadReload(std::string& error) const
{
    if (!CanReload())
    {
        error = "Save local Recipe changes before reloading from disk.";
        return std::nullopt;
    }
    const auto path = source_->project_path.u8string();
    auto next = Open(reinterpret_cast<const char*>(path.c_str()),error);
    if (!next) return std::nullopt;
    if (const auto* old = project_.SelectedFidelity())
    {
        const auto& presets = next->project_.fidelity_profiles;
        const auto it = std::ranges::find(presets,old->id,&NativeFidelityProfile::id);
        if (it != presets.end()) next->PreviewFidelity(static_cast<std::size_t>(it-presets.begin()));
    }
    // A disk reload replaces the authoring revision and invalidates old undo
    // indices and selection. The new session is returned without mutating this one.
    return next;
}

bool NativeEditSession::IsDirty() const
{
    if (persisted_positions_.size() != project_.bricks.size() || persisted_templates_ != step_templates_) return true;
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
    if (project_.active_fidelity != preset)
    {
        ResetActorOutlinePreview();
        ResetActorKeyLightPreview();
    }
    project_.active_fidelity = preset;
    return true;
}

bool NativeEditSession::PreviewActorOutline(const ActorOutlineStyle& style)
{
    const auto* profile = project_.SelectedFidelity();
    const auto width = [](float value){ return std::isfinite(value) && value >= 0.F && value <= 6.F; };
    if (!profile || !profile->outlines || !width(style.shadow_pixels) || !width(style.lit_pixels) ||
        !std::ranges::all_of(style.linear_ink,[](float value) {
            return std::isfinite(value) && value >= 0.F && value <= 1.F;
        })) return false;
    actor_outline_preview_ = style;
    return true;
}

bool NativeEditSession::PreviewActorKeyLight(const std::array<float,3>& direction)
{
    const auto [x,y,z]=direction;
    const auto length=std::hypot(x,y,z);
    if (!project_.SelectedFidelity() || !project_.character || !std::isfinite(length) || length<0.001F)
        return false;
    actor_light_preview_=direction;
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
    undo_.push_back(Move{*selected_, brick.position, position});
    brick.position = position;
    redo_.clear();
    return true;
}

bool NativeEditSession::DuplicateSelectedDoor(const std::array<float,3>& position)
{
    if (!selected_ || !source_ || step_templates_.size() != project_.bricks.size() || project_.bricks.size() >= 64 ||
        !std::ranges::all_of(position,[](float value){ return std::isfinite(value); })) return false;
    const auto selected = *selected_;
    auto brick = project_.bricks[selected];
    if (brick.id != "fate.door.basic" || !CanCopyStepTemplate(selected)) return false;
    brick.position = position;
    auto authored=step_templates_[selected];
    authored.force_position=true;
    return AppendDoor(std::move(brick),std::move(authored));
}

bool NativeEditSession::AppendDoor(ProjectBrick brick, StepTemplate authored)
{
    Append add{std::move(brick),std::move(authored),project_.bricks.size(),selected_};
    project_.bricks.push_back(add.brick);
    step_templates_.push_back(add.original_step);
    selected_ = add.step;
    undo_.push_back(std::move(add));
    redo_.clear();
    return true;
}

bool NativeEditSession::CanRemoveSelectedDoor() const
{
    if (!selected_ || !source_ || step_templates_.size()!=project_.bricks.size() ||
        project_.bricks[*selected_].id!="fate.door.basic" || !CanCopyStepTemplate(*selected_)) return false;
    // The original first supported door is the v1 room/Play contract. Later
    // anonymous instances can be removed but explicit future identity cannot.
    return std::ranges::any_of(project_.bricks.begin(),project_.bricks.begin()+*selected_,
        [](const auto& brick){ return brick.locked.has_value(); });
}

void NativeEditSession::EraseDoorStep(std::size_t step)
{
    project_.bricks.erase(project_.bricks.begin()+step);
    step_templates_.erase(step_templates_.begin()+step);
    selected_.reset(); // Do not silently retarget a shifted selection.
}

bool NativeEditSession::RemoveSelectedDoor()
{
    if (!CanRemoveSelectedDoor()) return false;
    const auto step=*selected_;
    undo_.push_back(Remove{project_.bricks[step],step_templates_[step],step});
    EraseDoorStep(step);
    redo_.clear();
    return true;
}

bool NativeEditSession::Undo()
{
    if (undo_.empty()) return false;
    auto& change = undo_.back();
    if (const auto* move = std::get_if<Move>(&change))
    {
        project_.bricks[move->step].position = move->before;
    }
    else if (const auto* add = std::get_if<Append>(&change))
    {
        if (project_.bricks.size() != add->step+1 || step_templates_.size() != project_.bricks.size()) return false;
        EraseDoorStep(add->step);
        selected_ = add->previous_selection;
    }
    else if (const auto* remove = std::get_if<Remove>(&change))
    {
        if (remove->step>project_.bricks.size() || step_templates_.size()!=project_.bricks.size()) return false;
        project_.bricks.insert(project_.bricks.begin()+remove->step,remove->brick);
        step_templates_.insert(step_templates_.begin()+remove->step,remove->original_step);
        selected_=remove->step;
    }
    redo_.push_back(std::move(change));
    undo_.pop_back();
    return true;
}

bool NativeEditSession::Redo()
{
    if (redo_.empty()) return false;
    auto& change = redo_.back();
    if (const auto* move = std::get_if<Move>(&change))
    {
        project_.bricks[move->step].position = move->after;
    }
    else if (const auto* add=std::get_if<Append>(&change))
    {
        if (project_.bricks.size() != add->step || step_templates_.size() != project_.bricks.size()) return false;
        project_.bricks.push_back(add->brick);
        step_templates_.push_back(add->original_step);
        selected_ = add->step;
    }
    else if (const auto* remove=std::get_if<Remove>(&change))
    {
        if (remove->step>=project_.bricks.size() || step_templates_.size()!=project_.bricks.size()) return false;
        EraseDoorStep(remove->step);
    }
    undo_.push_back(std::move(change));
    redo_.pop_back();
    return true;
}

NativeProject NativeEditSession::CreatePlayProject() const
{
    auto result = project_;
    if (actor_outline_preview_ && result.SelectedFidelity())
        result.fidelity_profiles[*result.active_fidelity].actor_outline = *actor_outline_preview_;
    if (actor_light_preview_ && result.SelectedFidelity())
        result.fidelity_profiles[*result.active_fidelity].actor_key_light=actor_light_preview_;
    return result;
}
