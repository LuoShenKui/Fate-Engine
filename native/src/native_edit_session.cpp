#include "native_edit_session.h"
#include "native_scene_wind.h"

#include <algorithm>
#include <cmath>
#include <utility>

NativeEditSession::NativeEditSession(NativeProject project)
    : project_(std::move(project)), saved_fidelity_(project_.active_fidelity)
{
    persisted_actor_lights_ = project_.actor_key_light_overrides;
    persisted_face_keys_=project_.face_key_overrides;
    persisted_scene_lights_ = project_.scene_key_light_overrides;
    persisted_scene_shadows_ = project_.scene_shadow_overrides;
    persisted_scene_wind_ = project_.scene_wind_acceleration;
    persisted_static_instances_ = project_.static_instances;
    persisted_player_spawn_ = project_.player_spawn;
    persisted_follow_camera_ = project_.follow_camera;
    persisted_spawn_facing_ = project_.player_spawn_facing_degrees;
    persisted_positions_.reserve(project_.bricks.size());
    for (const auto& brick : project_.bricks)
    {
        persisted_positions_.push_back(brick.position);
    }
}

std::optional<NativeEditSession> NativeEditSession::Open(const char* path, std::string& error)
{
    NativeProjectSource source;
    std::optional<OpenedRevisionSeal> seal;
    auto project = LoadOpenedProjectForRevision(path,error,source,seal);
    if (!project)
    {
        return std::nullopt;
    }
    NativeEditSession session(std::move(*project));
    session.source_ = std::move(source);
    session.opened_revision_seal_=std::move(seal);
    if (!session.CaptureStepTemplates(error)) return std::nullopt;
    return session;
}

NativeEditSession NativeEditSession::StartScreen()
{
    NativeProject project;
    project.recipe_id = "No Project";
    project.empty_scene = true;
    return NativeEditSession(std::move(project));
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
    if (const auto* old = project_.SelectedFidelity(); old && project_.active_fidelity != saved_fidelity_)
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
    if (persisted_actor_lights_ != project_.actor_key_light_overrides ||
        persisted_face_keys_ != project_.face_key_overrides ||
        persisted_scene_lights_ != project_.scene_key_light_overrides ||
        persisted_scene_shadows_ != project_.scene_shadow_overrides ||
        persisted_scene_wind_ != project_.scene_wind_acceleration ||
        persisted_static_instances_ != project_.static_instances ||
        persisted_player_spawn_ != project_.player_spawn || persisted_follow_camera_ != project_.follow_camera ||
        persisted_spawn_facing_ != project_.player_spawn_facing_degrees) return true;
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
        presentation_mood_preview_.clear();
        ResetActorOutlinePreview();
        ResetSceneKeyLightPreview();
        ResetSceneShadowPreview();
        ResetActorKeyLightPreview();
        ResetFaceKeyPreview();
    }
    project_.active_fidelity = preset;
    return true;
}

const NativeFidelityProfile* NativeEditSession::SavedFidelity() const
{
    return source_ && saved_fidelity_ && *saved_fidelity_ < project_.fidelity_profiles.size()
        ? &project_.fidelity_profiles[*saved_fidelity_] : nullptr;
}

bool NativeEditSession::CanSaveFidelityDefault() const
{
    return source_ && !IsDirty() && project_.SelectedFidelity() && SavedFidelity() &&
        project_.active_fidelity != saved_fidelity_;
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

bool NativeEditSession::PreviewPresentationMood(std::string_view id)
{
    const auto* profile=project_.SelectedFidelity();
    if (!profile || (face_key_preview_ && id!=presentation_mood_preview_) || (!id.empty() && (scene_light_preview_ || actor_light_preview_ || scene_shadow_preview_ ||
        std::ranges::find(profile->actor_moods,id,&NativeActorMood::id)==profile->actor_moods.end()))) return false;
    presentation_mood_preview_=id;
    return true;
}

bool NativeEditSession::PreviewSceneKeyLight(const std::array<float,3>& direction)
{
    const auto length=std::hypot(direction[0],direction[1],direction[2]);
    if (!presentation_mood_preview_.empty() || !project_.SelectedFidelity() || project_.empty_scene || !std::isfinite(length) || length<.001F)
        return false;
    scene_light_preview_=direction;
    return true;
}

bool NativeEditSession::CanApplySceneKeyLightPreview() const
{
    const auto* profile=project_.SelectedFidelity();
    return source_ && profile && scene_light_preview_ && profile->SceneKeyLight()!=*scene_light_preview_;
}

void NativeEditSession::SetSceneLight(std::size_t preset,LightDirection direction)
{
    auto& profile=project_.fidelity_profiles[preset];
    if (direction) project_.scene_key_light_overrides.insert_or_assign(profile.id,*direction);
    else project_.scene_key_light_overrides.erase(profile.id);
    profile.scene_key_light_override=direction;
    if (project_.active_fidelity==preset) ResetSceneKeyLightPreview();
}

bool NativeEditSession::CommitSceneLight(LightDirection direction)
{
    const auto* profile=project_.SelectedFidelity();
    if (!source_ || !profile || profile->scene_key_light_override==direction) return false;
    const SceneLight change{*project_.active_fidelity,profile->scene_key_light_override,direction};
    undo_.reserve(undo_.size()+1);
    SetSceneLight(change.preset,direction);
    undo_.push_back(change);
    redo_.clear();
    return true;
}

bool NativeEditSession::ApplySceneKeyLightPreview()
{
    return CanApplySceneKeyLightPreview() && CommitSceneLight(scene_light_preview_);
}

bool NativeEditSession::ClearSceneKeyLightOverride()
{
    return CommitSceneLight(std::nullopt);
}

bool NativeEditSession::PreviewSceneWind(const std::array<float,3>& wind)
{
    if(!HasSource()||project_.empty_scene||!fate::npr::ValidSceneWind(wind))return false;
    scene_wind_preview_=wind;
    return true;
}

bool NativeEditSession::SetSceneWind(std::optional<std::array<float,3>> wind)
{
    if(!HasSource()||project_.empty_scene||(wind&&!fate::npr::ValidSceneWind(*wind))||
        project_.scene_wind_acceleration==wind)return false;
    undo_.push_back(SceneWindEdit{project_.scene_wind_acceleration,wind});
    project_.scene_wind_acceleration=wind;
    ResetSceneWindPreview();
    redo_.clear();
    return true;
}

bool NativeEditSession::PreviewSceneShadowStyle(const NativeSceneShadowStyle& style)
{
    if (!presentation_mood_preview_.empty() || !source_ || !project_.SelectedFidelity() || project_.empty_scene || !style.Valid()) return false;
    scene_shadow_preview_=style;
    return true;
}
bool NativeEditSession::CanApplySceneShadowPreview() const
{
    const auto* profile=project_.SelectedFidelity();
    return source_ && profile && scene_shadow_preview_ &&
        profile->EffectiveSceneShadows()!=scene_shadow_preview_;
}
void NativeEditSession::SetSceneShadow(std::size_t preset,ShadowStyle style)
{
    auto& profile=project_.fidelity_profiles[preset];
    if (style) project_.scene_shadow_overrides.insert_or_assign(profile.id,*style);
    else project_.scene_shadow_overrides.erase(profile.id);
    profile.scene_shadow_override=style;
    if (project_.active_fidelity==preset) ResetSceneShadowPreview();
}
bool NativeEditSession::CommitSceneShadow(ShadowStyle style)
{
    const auto* profile=project_.SelectedFidelity();
    if (!source_ || !profile || profile->scene_shadow_override==style || (style && !style->Valid())) return false;
    const SceneShadowEdit change{*project_.active_fidelity,profile->scene_shadow_override,style};
    undo_.reserve(undo_.size()+1);
    SetSceneShadow(change.preset,style);
    undo_.push_back(change);
    redo_.clear();
    return true;
}
bool NativeEditSession::ApplySceneShadowPreview()
{
    return CanApplySceneShadowPreview() && CommitSceneShadow(scene_shadow_preview_);
}
bool NativeEditSession::ClearSceneShadowOverride()
{
    return CommitSceneShadow(std::nullopt);
}

bool NativeEditSession::PreviewActorKeyLight(const std::array<float,3>& direction,std::optional<ActorKeySpace> space)
{
    const auto [x,y,z]=direction;
    const auto length=std::hypot(x,y,z);
    if (!presentation_mood_preview_.empty() || !project_.SelectedFidelity() || !project_.character || !std::isfinite(length) || length<0.001F)
        return false;
    actor_light_preview_=direction;
    if (space) actor_key_space_preview_=space;
    return true;
}

bool NativeEditSession::CanApplyActorKeyLightPreview() const
{
    const auto* preset = project_.SelectedFidelity();
    return source_ && preset && actor_light_preview_ &&
        (preset->actor_key_light.value_or(preset->key_light)!=*actor_light_preview_ ||
            actor_key_space_preview_.value_or(preset->actor_key_space)!=preset->actor_key_space);
}

void NativeEditSession::SetActorLight(std::size_t preset,LightDirection effective,ActorKeySpace space,
    std::optional<NativeActorKeyOverride> override)
{
    auto& profile = project_.fidelity_profiles[preset];
    if (override) project_.actor_key_light_overrides.insert_or_assign(profile.id,*override);
    else project_.actor_key_light_overrides.erase(profile.id);
    profile.actor_key_light = effective;
    profile.actor_key_space = space;
    if (project_.active_fidelity == preset) ResetActorKeyLightPreview();
}

bool NativeEditSession::ApplyActorKeyLightPreview()
{
    if (!CanApplyActorKeyLightPreview()) return false;
    const auto& profile = *project_.SelectedFidelity();
    const auto found = project_.actor_key_light_overrides.find(profile.id);
    const auto before=found==project_.actor_key_light_overrides.end() ?
        std::optional<NativeActorKeyOverride>{} : std::optional{found->second};
    const auto space=actor_key_space_preview_ ? actor_key_space_preview_ : (before ? before->space : std::nullopt);
    const ActorLight change{*project_.active_fidelity,profile.actor_key_light,profile.actor_key_space,before,
        {*actor_light_preview_,space}};
    undo_.push_back(change);
    SetActorLight(change.preset,change.after.direction,space.value_or(change.before_space),change.after);
    redo_.clear();
    return true;
}

std::optional<NativeFaceKey> NativeEditSession::EffectiveFaceKey() const
{
    const auto* profile=project_.SelectedFidelity();
    if(!profile || !profile->face)return std::nullopt;
    if(!presentation_mood_preview_.empty())
    {
        const auto mood=std::ranges::find(profile->actor_moods,presentation_mood_preview_,&NativeActorMood::id);
        if(mood==profile->actor_moods.end())return std::nullopt;
        if(mood->face_key)return mood->face_key;
    }
    return profile->face_key;
}
bool NativeEditSession::PreviewFaceKey(const NativeFaceKey& key)
{
    const auto* profile=project_.SelectedFidelity();
    if(!source_ || !profile || !profile->face || !project_.character || !key.Valid())return false;
    face_key_preview_=key;
    return true;
}
bool NativeEditSession::CanApplyFaceKeyPreview() const
{
    return source_ && project_.SelectedFidelity() && face_key_preview_ && EffectiveFaceKey()!=face_key_preview_;
}
bool NativeEditSession::HasFaceKeyOverride() const
{
    const auto* profile=project_.SelectedFidelity();
    if(!profile)return false;
    const auto found=project_.face_key_overrides.find(profile->id);
    const auto id=presentation_mood_preview_.empty()?std::string("base"):presentation_mood_preview_;
    return found!=project_.face_key_overrides.end() && found->second.contains(id);
}
void NativeEditSession::SetFaceKeyOverride(std::size_t preset,std::string_view mood_id,std::optional<NativeFaceKey> key)
{
    auto& profile=project_.fidelity_profiles[preset];
    std::optional<NativeFaceKey> value=key;
    const std::string id(mood_id);
    if(key)project_.face_key_overrides[profile.id][id]=*key;
    else
    {
        if(auto found=project_.face_key_overrides.find(profile.id);found!=project_.face_key_overrides.end())
        {
            found->second.erase(id);
            if(found->second.empty())project_.face_key_overrides.erase(found);
        }
        if(auto signed_profile=project_.signed_face_keys.find(profile.id);signed_profile!=project_.signed_face_keys.end())
            if(auto authored=signed_profile->second.find(id);authored!=signed_profile->second.end())value=authored->second;
    }
    if(id=="base")profile.face_key=value;
    else
    {
        auto mood=std::ranges::find(profile.actor_moods,id,&NativeActorMood::id);
        if(mood!=profile.actor_moods.end())mood->face_key=value;
    }
    if(project_.active_fidelity==preset)ResetFaceKeyPreview();
}
bool NativeEditSession::CommitFaceKey(std::optional<NativeFaceKey> key)
{
    const auto* profile=project_.SelectedFidelity();
    if(!source_ || !profile || !profile->face || !project_.character || (key && !key->Valid()))return false;
    const auto id=presentation_mood_preview_.empty()?std::string("base"):presentation_mood_preview_;
    if(id!="base" && std::ranges::find(profile->actor_moods,id,&NativeActorMood::id)==profile->actor_moods.end())return false;
    std::optional<NativeFaceKey> prior;
    if(auto p=project_.face_key_overrides.find(profile->id);p!=project_.face_key_overrides.end())
        if(auto k=p->second.find(id);k!=p->second.end())prior=k->second;
    if(prior==key)return false;
    undo_.push_back(FaceKeyEdit{*project_.active_fidelity,id,prior,key});
    SetFaceKeyOverride(*project_.active_fidelity,id,key);
    redo_.clear();
    return true;
}
bool NativeEditSession::ApplyFaceKeyPreview()
{
    return CanApplyFaceKeyPreview() && CommitFaceKey(face_key_preview_);
}
bool NativeEditSession::ClearFaceKeyOverride()
{
    return HasFaceKeyOverride() && CommitFaceKey(std::nullopt);
}

bool NativeEditSession::SetPlayerSpawnFacing(std::optional<float> degrees)
{
    if (!source_ || project_.empty_scene || !project_.player_spawn ||
        project_.player_spawn_facing_degrees==degrees ||
        (degrees && (!std::isfinite(*degrees) || *degrees < -180.F || *degrees > 180.F))) return false;
    undo_.push_back(SpawnFacingEdit{project_.player_spawn_facing_degrees,degrees});
    project_.player_spawn_facing_degrees=degrees;
    redo_.clear();
    return true;
}

bool NativeEditSession::SetFollowCamera(std::optional<FollowCameraSettings> settings)
{
    if (!source_ || project_.empty_scene || !project_.player_spawn || project_.follow_camera==settings ||
        (settings && !settings->Valid())) return false;
    undo_.push_back(FollowCameraEdit{project_.follow_camera,settings});
    project_.follow_camera=settings;
    redo_.clear();
    return true;
}

bool NativeEditSession::SetPlayerSpawn(const std::array<float,3>& position)
{
    if (!source_ || project_.empty_scene || project_.player_spawn == position ||
        !std::ranges::all_of(position,[](float value) { return std::isfinite(value); })) return false;
    undo_.push_back(SpawnEdit{project_.player_spawn,position});
    project_.player_spawn = position;
    redo_.clear();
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
    return AppendBrick(std::move(brick),std::move(authored));
}

bool NativeEditSession::AppendBrick(ProjectBrick brick, StepTemplate authored)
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

void NativeEditSession::EraseBrickStep(std::size_t step)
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
    EraseBrickStep(step);
    redo_.clear();
    return true;
}

bool NativeEditSession::NextUndoIsStaticPropGroup()const
{return !undo_.empty()&&std::holds_alternative<StaticGroupEdit>(undo_.back());}
bool NativeEditSession::NextRedoIsStaticPropGroup()const
{return !redo_.empty()&&std::holds_alternative<StaticGroupEdit>(redo_.back());}

bool NativeEditSession::Undo(std::string* error,const DescriptorPreflight& group_prepare)
{
    if (error) error->clear();
    if (undo_.empty()) return false;
    auto& change = undo_.back();
    if (const auto* move = std::get_if<Move>(&change))
    {
        project_.bricks[move->step].position = move->before;
    }
    else if (const auto* add = std::get_if<Append>(&change))
    {
        if (project_.bricks.size() != add->step+1 || step_templates_.size() != project_.bricks.size()) return false;
        EraseBrickStep(add->step);
        selected_ = add->previous_selection;
    }
    else if (const auto* remove = std::get_if<Remove>(&change))
    {
        if (remove->step>project_.bricks.size() || step_templates_.size()!=project_.bricks.size()) return false;
        project_.bricks.insert(project_.bricks.begin()+remove->step,remove->brick);
        step_templates_.insert(step_templates_.begin()+remove->step,remove->original_step);
        selected_=remove->step;
    }
    else if (const auto* trigger=std::get_if<BrickEdit>(&change))
    {
        if(trigger->step>=project_.bricks.size()||step_templates_.size()!=project_.bricks.size())return false;
        project_.bricks[trigger->step]=trigger->before;
        step_templates_[trigger->step]=trigger->before_template;
        selected_=trigger->step;
    }
    else if (const auto* light = std::get_if<ActorLight>(&change))
        SetActorLight(light->preset,light->before_effective,light->before_space,light->before_override);
    else if(const auto* face=std::get_if<FaceKeyEdit>(&change))
        SetFaceKeyOverride(face->preset,face->mood,face->before);
    else if (const auto* light = std::get_if<SceneLight>(&change))
        SetSceneLight(light->preset,light->before);
    else if (const auto* shadow = std::get_if<SceneShadowEdit>(&change))
        SetSceneShadow(shadow->preset,shadow->before);
    else if(const auto* wind=std::get_if<SceneWindEdit>(&change))
    {project_.scene_wind_acceleration=wind->before;ResetSceneWindPreview();}
    else if (const auto* spawn = std::get_if<SpawnEdit>(&change))
        project_.player_spawn = spawn->before;
    else if (const auto* lens=std::get_if<FollowCameraEdit>(&change))
        project_.follow_camera=lens->before;
    else if (const auto* facing=std::get_if<SpawnFacingEdit>(&change))
        project_.player_spawn_facing_degrees=facing->before;
    else if (const auto* placement=std::get_if<StaticEdit>(&change))
    {
        std::string details;
        if (!ApplyStaticEdit(*placement,true,details))
        {
            if (error) *error=std::move(details);
            return false;
        }
    }
    else if (const auto* group=std::get_if<StaticGroupEdit>(&change))
    {
        // Reserve the opposite history slot before adopting composed geometry.
        try {redo_.reserve(redo_.size()+1);}
        catch(const std::exception& e){if(error)*error=e.what();return false;}
        std::string details;
        if (!ApplyStaticGroupEdit(*group,true,details,false,group_prepare))
        {
            if (error) *error=std::move(details);
            return false;
        }
    }
    redo_.push_back(std::move(change));
    undo_.pop_back();
    return true;
}

bool NativeEditSession::Redo(std::string* error,const DescriptorPreflight& group_prepare)
{
    if (error) error->clear();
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
        EraseBrickStep(remove->step);
    }
    else if (const auto* trigger=std::get_if<BrickEdit>(&change))
    {
        if(trigger->step>=project_.bricks.size()||step_templates_.size()!=project_.bricks.size())return false;
        project_.bricks[trigger->step]=trigger->after;
        step_templates_[trigger->step]=trigger->after_template;
        selected_=trigger->step;
    }
    else if (const auto* light = std::get_if<ActorLight>(&change))
        SetActorLight(light->preset,light->after.direction,light->after.space.value_or(light->before_space),light->after);
    else if(const auto* face=std::get_if<FaceKeyEdit>(&change))
        SetFaceKeyOverride(face->preset,face->mood,face->after);
    else if (const auto* light = std::get_if<SceneLight>(&change))
        SetSceneLight(light->preset,light->after);
    else if (const auto* shadow = std::get_if<SceneShadowEdit>(&change))
        SetSceneShadow(shadow->preset,shadow->after);
    else if(const auto* wind=std::get_if<SceneWindEdit>(&change))
    {project_.scene_wind_acceleration=wind->after;ResetSceneWindPreview();}
    else if (const auto* spawn = std::get_if<SpawnEdit>(&change))
        project_.player_spawn = spawn->after;
    else if (const auto* lens=std::get_if<FollowCameraEdit>(&change))
        project_.follow_camera=lens->after;
    else if (const auto* facing=std::get_if<SpawnFacingEdit>(&change))
        project_.player_spawn_facing_degrees=facing->after;
    else if (const auto* placement=std::get_if<StaticEdit>(&change))
    {
        std::string details;
        if (!ApplyStaticEdit(*placement,false,details))
        {
            if (error) *error=std::move(details);
            return false;
        }
    }
    else if (const auto* group=std::get_if<StaticGroupEdit>(&change))
    {
        // Reserve the opposite history slot before adopting composed geometry.
        try {undo_.reserve(undo_.size()+1);}
        catch(const std::exception& e){if(error)*error=e.what();return false;}
        std::string details;
        if (!ApplyStaticGroupEdit(*group,false,details,false,group_prepare))
        {
            if (error) *error=std::move(details);
            return false;
        }
    }
    undo_.push_back(std::move(change));
    redo_.pop_back();
    return true;
}

NativeProject NativeEditSession::CreatePlayProject() const
{
    auto result = project_;
    result.initial_presentation_mood=presentation_mood_preview_;
    if (actor_outline_preview_ && result.SelectedFidelity())
        result.fidelity_profiles[*result.active_fidelity].actor_outline = *actor_outline_preview_;
    if (scene_light_preview_ && result.SelectedFidelity())
        result.fidelity_profiles[*result.active_fidelity].scene_key_light_override=scene_light_preview_;
    if (scene_shadow_preview_ && result.SelectedFidelity())
        result.fidelity_profiles[*result.active_fidelity].scene_shadow_override=scene_shadow_preview_;
    if(face_key_preview_ && result.SelectedFidelity())
    {
        auto& preset=result.fidelity_profiles[*result.active_fidelity];
        if(presentation_mood_preview_.empty())preset.face_key=face_key_preview_;
        else
        {
            auto mood=std::ranges::find(preset.actor_moods,presentation_mood_preview_,&NativeActorMood::id);
            if(mood!=preset.actor_moods.end())mood->face_key=face_key_preview_;
        }
    }
    if (actor_light_preview_ && result.SelectedFidelity())
    {
        auto& preset=result.fidelity_profiles[*result.active_fidelity];
        preset.actor_key_light=actor_light_preview_;
        if (actor_key_space_preview_) preset.actor_key_space=*actor_key_space_preview_;
    }
    return result;
}
