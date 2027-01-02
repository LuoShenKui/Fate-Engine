#include "native_scene_feature_motion.h"
#include "native_impact_frame.h"
#include "actor_hitstop.h"
#include "native_character_spring_pose.h"
#include "native_character_cloth.h"
#include "native_character_identity.h"
#include "editor_workspace.h"
#ifdef FATE_NATIVE_EDITOR_STATIC_CHARACTER_INSPECTION
#include "editor_static_character_inspection.h"
#endif
#include "editor_saved_project_fork.h"
#include "editor_environment_revision_frame.h"
#include <picosha2.h>
#ifdef FATE_NATIVE_EDITOR_LOCAL_DRAFT_CHECK
#include "editor_local_draft_preview.h"
#endif
#ifdef FATE_NATIVE_EDITOR_LOCAL_DRAFT_WINDOW
#include "editor_local_draft_window.h"
#endif
#ifdef FATE_NATIVE_EDITOR_BOUNDED_ACTOR_DRAFT
#include "editor_bounded_actor_draft.h"
#endif
#ifdef FATE_NATIVE_EDITOR_REVIEWED_ACTOR_ROSTER
#include "editor_reviewed_actor_roster.h"
#endif
#ifdef FATE_NATIVE_GENERIC_CREATOR_INSPECTION
#include "editor_generic_creator_inspection.h"
#endif
#include "native_npr_overlay_order.h"
#include "artist_material_region.h"
#include "editor_imgui_renderer.h"
#include <imgui_internal.h>
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <json.hpp>
#include <limits>
#include <utility>
#include <unordered_map>

namespace
{

// Preserve the original compact controls, but calculate label and control
// widths in the actual dock content area (including scrollbars). An unusually
// narrow user-resized panel places the label above the full-width widget.
std::string PresentationField(const char* label,bool detached,float compact_width=0.F)
{
    if (!detached)
    {
        if (compact_width>0.F) ImGui::SetNextItemWidth(compact_width);
        return label;
    }
    const float available=ImGui::GetContentRegionAvail().x;
    const float split=available-ImGui::CalcTextSize(label).x-ImGui::GetStyle().ItemInnerSpacing.x-2.F;
    if (split>=135.F)
    {
        ImGui::SetNextItemWidth(split);
        return label;
    }
    ImGui::TextUnformatted(label);
    ImGui::SetNextItemWidth(-1.F);
    return std::string("##")+label;
}

void PresentationText(const char* text,bool detached,bool disabled=true)
{
    if (!detached)
    {
        if (disabled) ImGui::TextDisabled("%s",text);
        else ImGui::TextUnformatted(text);
        return;
    }
    if (disabled) ImGui::PushStyleColor(ImGuiCol_Text,ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::PushTextWrapPos(0.F);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    if (disabled) ImGui::PopStyleColor();
}

void PresentationSameLine(const char* next_label,bool detached)
{
    const float right=ImGui::GetCursorScreenPos().x+ImGui::GetContentRegionAvail().x;
    const auto& style=ImGui::GetStyle();
    const float required=ImGui::CalcTextSize(next_label).x+2.F*style.FramePadding.x+style.ItemSpacing.x;
    if (!detached || ImGui::GetItemRectMax().x+required<=right) ImGui::SameLine();
}

void DrawSmearBonePicker(const std::vector<std::string>& nodes,std::string& node,std::array<char,97>& filter_buffer)
{
    ImGui::SetNextItemWidth(180.F);
    if (ImGui::BeginCombo("Attachment bone",node.empty() ?
        "Choose a bone" : node.c_str()))
    {
        ImGui::InputTextWithHint("##FilterSmearBone","Filter bone names",filter_buffer.data(),filter_buffer.size());
        const std::string_view filter=filter_buffer.data();
        std::unordered_map<std::string_view,unsigned> counts;
        for (const auto& name:nodes) ++counts[name];
        std::vector<const std::string*> eligible;
        for (const auto& name:nodes)
            if (!name.empty() && name.size()<=256 && name.find(filter)!=std::string::npos && counts.at(name)==1)
                eligible.push_back(&name);
        ImGuiListClipper list;
        list.Begin(static_cast<int>(eligible.size()));
        while (list.Step())
            for (int row=list.DisplayStart;row<list.DisplayEnd;++row)
            {
                const auto& name=*eligible[static_cast<std::size_t>(row)];
                if (ImGui::Selectable(name.c_str(),node==name)) node=name;
            }
        ImGui::EndCombo();
    }
}

std::array<float,3> CharacterPreviewPosition(const NativeProject& project)
{
    auto position = project.character_position;
    if (project.character_binds_player && project.player_spawn)
        for (std::size_t i=0;i<position.size();++i) position[i] += (*project.player_spawn)[i];
    return position;
}

float CharacterPreviewYaw(const NativeProject& project)
{
    // Preserve the legacy editor preview when not authored.
    return project.character_binds_player && project.character && project.player_spawn_facing_degrees ?
        CharacterSpawnFacingYaw(project.character->faces_negative_z,project.player_spawn_facing_degrees) : 0.F;
}

bool PrepareScene(const NativeProject& project, SceneRenderer& scene, std::vector<std::size_t>& editable_doors)
{
    if (!scene.Initialize(project.geometry,false,project.empty_scene) ||
        (project.character && !scene.SetCharacter(*project.character,CharacterPreviewPosition(project),project.character_binds_player))) return false;
    if (project.character && project.character_binds_player && project.player_spawn_facing_degrees)
        scene.PlaceCharacter(CharacterPreviewPosition(project),CharacterPreviewYaw(project));
    for(const auto& entry:project.additional_actors)
    {
        const auto& actor=entry.binding;
        if(!actor.character||!scene.SetAdditionalActor(entry.id,*actor.character,actor.character_position,
            entry.yaw_degrees*.017453292519943295F))return false;
        if(actor.character_scene_features){
            NativeSceneFeatureMotionPlayer features;
            if(!features.Initialize(actor.character_scene_features,actor.character,actor.character_scene_feature_sha256)||
                !features.Publish(0.F,[&](auto pose){
                    if(!scene.SetAdditionalActorPose(entry.id,pose))return false;
                    const auto witness=scene.SnapshotAdditionalActorPublishedPose(entry.id);
                    return witness&&std::ranges::equal(*witness,pose);
                }))return false;
            continue;
        }
        const auto* initial=actor.character_motion.get();
        if(actor.character_route_goal)
        {
            for(std::size_t i=0;i<actor.character->garment_contacts.size();++i)
                if(actor.character->garment_contacts[i].jolt_cloth&&!NativeCharacterCloth::Preflight(*actor.character,i))return false;
            NavigationMesh mesh;
            if(!actor.character_locomotion||!mesh.Bake(project.geometry.CollisionPositions(),project.geometry.CollisionTriangles())||
                mesh.FindAuthoredRoute(actor.character_position,*actor.character_route_goal).empty())return false;
            initial=&actor.character_locomotion->clips[0];
        }
        if(initial)
        {
            NativeCharacterMotion authored;
            if(!authored.Initialize(*actor.character,*initial)||!authored.SampleLoop(0.F)||
                !scene.SetAdditionalActorPose(entry.id,authored.WorldPose()))return false;
        }
    }
    for (std::size_t i = 0; i < project.bricks.size(); ++i)
    {
        if (project.bricks[i].id != "fate.door.basic") continue;
        if (!scene.SetDoorPose(PoseFromDoorHinge(project.bricks[i].position,false),editable_doors.size())) return false;
        editable_doors.push_back(i);
    }
    return true;
}

void ApplyProjectFidelity(const NativeProject& project, SceneRenderer& scene)
{
    if (const auto* preset = project.SelectedFidelity()) scene.ApplyFidelity(*preset);
    else if (project.anime_ramp)
    {
        scene.SetAnimeProfile(&*project.anime_ramp);
        scene.SetAnimeEnabled(true);
        scene.SetOutlineEnabled(true);
    }
}
bool SyncShadowPreview(const NativeEditSession& edit,SceneRenderer& renderer)
{
    const auto* profile=edit.Project().SelectedFidelity();
    if (!profile) return false;
    const auto requested=edit.SceneShadowPreview() ? edit.SceneShadowPreview() : profile->EffectiveSceneShadows();
    if (renderer.SetSceneShadowStyle(requested)) return true;
    renderer.SetSceneShadowStyle(std::nullopt);
    return false;
}
bool SyncKeyPreviews(const NativeEditSession& edit,SceneRenderer& renderer)
{
    const auto* profile=edit.Project().SelectedFidelity();
    if (!profile) return false;
    if (!edit.PresentationMoodPreview().empty())
    {
        const bool mood_ok=renderer.ApplyPresentationMood(*profile,edit.PresentationMoodPreview());
        return mood_ok && (!edit.FaceKeyPreview() || renderer.SetFaceKeyLight(edit.FaceKeyPreview()));
    }
    const auto& scene=edit.SceneKeyLightPreview();
    renderer.SetRampLightDirection(scene.value_or(profile->SceneKeyLight()));
    auto actor=profile->IndependentActorKeyLight();
    if ((scene || edit.SceneShadowPreview()) && !actor) actor=profile->key_light;
    const bool shadow_ok=SyncShadowPreview(edit,renderer);
    if (edit.ActorKeyLightPreview()) actor=edit.ActorKeyLightPreview();
    renderer.SetActorKeyLight(actor,edit.ActorKeySpacePreview().value_or(profile->actor_key_space));
    const bool face_ok=renderer.SetFaceKeyLight(edit.FaceKeyPreview() ? edit.FaceKeyPreview() : profile->face_key);
    return shadow_ok && face_ok;
}

}

bool EditorWorkspace::MayClose() const
{
#ifdef FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER
    if(generic_creator_active_&&generic_creator_&&generic_creator_->HasUnsavedScaleLayer())return false;
#endif
    return !scene_motion_modal_&&!environment_revision_modal_&&!paired_mood_modal_&&!cel_ramp_modal_&&!static_group_modal_&&!static_prop_layout_modal_&&!static_group_pending_&&!local_draft_check_busy_&&!static_inspection_busy_&&!export_.Running()&&(!edit_.IsDirty()||discard_);
}

EditorWorkspace::EditorWorkspace(NativeEditSession& edit)
    : edit_(edit), scene_(std::make_unique<SceneRenderer>()) {}

bool EditorWorkspace::Initialize()
{
    const auto& project = edit_.Project();
    if (!PrepareScene(project,*scene_,editable_doors_)) return false;
    rendered_geometry_revision_=edit_.GeometryRevision();
    if (auto selected = edit_.SelectedStep()) draft_ = project.bricks[*selected].position;
    ApplyProjectFidelity(project,*scene_);
    if (const auto* outline=edit_.ActorOutlinePreview()) scene_->SetActorOutlinePreview(*outline);
    SyncKeyPreviews(edit_,*scene_);
    RefreshRoutePreview();
    return true;
}

EditorWorkspace::PresentationState EditorWorkspace::CapturePresentation() const
{
    PresentationState state;
    state.project=edit_.ProjectFile();
    if (orbit_) state.orbit=PresentationState::Orbit{orbit_->center,orbit_->yaw,orbit_->elevation,orbit_->range};
    state.selected_static=static_selection_;
    state.hierarchy_filter=hierarchy_filter_;
    state.dock_initialized=dock_initialized_;
    state.dock_wide=dock_layout_wide_;
    state.hierarchy=hierarchy_open_;
    state.inspector=inspector_open_;
    state.presentation_open=presentation_open_;
    if (ImGui::GetCurrentContext() && state.dock_wide && state.inspector && state.presentation_open)
    {
        const auto* inspector=ImGui::FindWindowByName("Inspector");
        const auto* panel=ImGui::FindWindowByName("Presentation");
        if (inspector && panel && inspector->DockNode && inspector->DockNode==panel->DockNode)
        {
            const auto selected=inspector->DockNode->SelectedTabId;
            if (selected==inspector->TabId) state.active_side_tab=1;
            else if (selected==panel->TabId) state.active_side_tab=2;
        }
    }
    state.motion=motion_open_;
    state.outline=outline_inspector_open_;
    state.actor_light=actor_light_open_;
    state.scene_light=scene_light_open_;
    state.scene_shadows=scene_shadow_open_;
    state.route=show_route_;
    state.face_layers=preview_face_layers_;
    state.outline_supersample=preview_outline_supersample_;
    return state;
}

bool EditorWorkspace::RestorePresentation(const PresentationState& state)
{
    if (!edit_.HasSource() || state.project!=edit_.ProjectFile()) return false;
    if (state.orbit)
    {
        const auto& o=*state.orbit;
        if (!std::ranges::all_of(o.center,[](float v){return std::isfinite(v);}) ||
            !std::isfinite(o.yaw) || !std::isfinite(o.elevation) ||
            !std::isfinite(o.range) || o.range<=0.F) return false;
        orbit_=OrbitPreview{o.center,o.yaw,o.elevation,o.range,{}};
    }
    else orbit_.reset();
    static_selection_.clear();
    const auto& instances=edit_.Project().static_instances;
    const auto found=std::ranges::find(instances,state.selected_static,&NativeStaticInstance::id);
    if (found!=instances.end())
    {
        static_selection_=found->id;
        FillStaticTransformDraft(*found);
    }
    hierarchy_filter_=state.hierarchy_filter;
    hierarchy_filter_.back()=0;
    RestoreDockState(state);
    show_route_=state.route;
    preview_face_layers_=state.face_layers;
    preview_outline_supersample_=state.outline_supersample;
    return true;
}

void EditorWorkspace::RestoreDockState(const EditorDockState& state)
{
    dock_initialized_=state.dock_initialized;
    dock_layout_wide_=state.dock_wide;
    hierarchy_open_=state.hierarchy;
    inspector_open_=state.inspector;
    presentation_open_=state.presentation_open;
    restore_side_tab_=state.active_side_tab;
    presentation_restore_headers_=true;
    preserved_dock_layout_=state.dock_initialized || state.dock_wide || state.hierarchy || state.inspector;
    responsive_layout_=false;
    motion_open_=state.motion;
    outline_inspector_open_=state.outline;
    actor_light_open_=state.actor_light;
    scene_light_open_=state.scene_light;
    scene_shadow_open_=state.scene_shadows;
    restore_panel_states_=true;
}

bool EditorWorkspace::OpenProject(const std::filesystem::path& path,std::string& error)
{
    if(cel_ramp_modal_){error="Close Cel Ramp Authoring before opening another Project.";return false;}
    if(paired_mood_modal_||paired_mood_pending_){error="Close the reviewed paired Mood Fidelity operation before opening another Project.";return false;}
    if(scene_motion_modal_||scene_motion_pending_){error="Close Scene Motion before opening another Project.";return false;}
    if(static_inspection_busy_||static_inspection_modal_){error="Return to the ordinary Project before opening another.";return false;}
    if (edit_.IsDirty() || drag_ || export_.Running())
    {
        error="Save or undo Recipe changes and finish any export before opening another Project.";
        return false;
    }
    namespace fs=std::filesystem;
    std::error_code ec;
    if (path.empty())
    {
        error="Choose a Project descriptor or folder.";
        return false;
    }
    auto file=fs::canonical(path,ec);
    if (!ec && fs::is_directory(file,ec)) file=fs::canonical(file/"fate.project.json",ec);
    if (ec || !fs::is_regular_file(file,ec) || ec)
    {
        error="Project descriptor not found. A Project folder must contain fate.project.json.";
        return false;
    }
    const auto name=file.u8string();
    auto next=NativeEditSession::Open(reinterpret_cast<const char*>(name.c_str()),error);
    if (!next || !ReplaceProject(std::move(*next),error)) return false;
    // An unrelated Project must never inherit asset selections or unfinished
    // authoring drafts from the prior document. The global dock arrangement stays.
    orbit_.reset();
    hierarchy_filter_.fill(0);
    raw_import_={};
    environment_choices_.clear();
    character_binding_error_.clear();
    primary_revision_history_.reset();
    primary_revision_current_.reset();primary_revision_reviewed_.reset();
    primary_revision_error_.clear();
    character_position_={};
    player_spawn_draft_={};
    follow_camera_draft_={};
    player_facing_draft_={};
    ClearLocalMotionCatalog();
    local_motion_browser_={};
    local_motion_browse_selection_.clear();
    local_motion_file_.fill(0);
    local_motion_slot_=-1;
    locomotion_paths_={};
    locomotion_choices_.clear();
    sprint_motion_path_.fill(0);
    locomotion_speed_=2.2F;
    locomotion_blend_=.15F;
    locomotion_air_one_shot_=false;
    locomotion_transition_override_={};
    locomotion_transition_seconds_={.15F,.15F};
    locomotion_entry_phase_override_=false;
    locomotion_entry_phase_=0.F;
    locomotion_error_.clear();
    motion_open_=false;
    outline_inspector_open_=false;
    actor_light_open_=false;
    scene_light_open_=scene_shadow_open_=false;
    restore_panel_states_=true;
    presentation_restore_headers_=true;
    camera_morph_slots_.clear();
    camera_morph_heads_.clear();
    camera_morph_original_.clear();
    camera_morph_draft_={};
    camera_morph_error_.clear();
    camera_morph_slot_=camera_morph_binding_=0;
    corrective_pitch_slot_.clear();
    corrective_pitch_error_.clear();
    outline_slots_.clear();
    outline_slots_draft_.clear();
    outline_slots_original_.clear();
    outline_material_error_.clear();
    face_layer_draft_={};
    face_layer_error_.clear();
    character_profile_path_.fill(0);
    character_profile_choices_.clear();
    character_profile_error_.clear();
    export_status_.clear();
    error.clear();
    return true;
}

bool EditorWorkspace::ReloadFromDisk(std::string& error)
{
    auto next = edit_.ReadReload(error);
    if (!next) return false;
    return ReplaceProject(std::move(*next),error);
}

bool EditorWorkspace::ReplaceProject(NativeEditSession next,std::string& error)
{
    auto next_scene = std::make_unique<SceneRenderer>();
    std::vector<std::size_t> doors;
    if (!PrepareScene(next.Project(),*next_scene,doors))
    {
        error = "Project rejected: renderer could not prepare the new Scene Asset.";
        return false;
    }
    AdoptPreparedProject(std::move(next),std::move(next_scene),std::move(doors));
    return true;
}

void EditorWorkspace::AdoptPreparedProject(NativeEditSession next,std::unique_ptr<SceneRenderer> next_scene,
    std::vector<std::size_t> doors)
{
    scene_.reset(); // Its borrowed asset/profile storage belongs to the still-live old edit.
    environment_revision_history_.reset(); // A different descriptor/session adoption invalidates this separate revision history.
    environment_revision_frame_accepted_=false;environment_revision_pending_.reset();
    ClearCelRamp();
    paired_mood_modal_=paired_mood_pending_=paired_mood_ack_=paired_mood_accepted_=false;
    paired_mood_reviewed_.reset();paired_mood_profile_.reset();paired_mood_frames_.clear();paired_mood_error_.clear();
    static_prop_layout_modal_=false;static_prop_layout_reviewed_.reset();static_prop_layout_mapping_.clear();
    static_prop_layout_ids_.clear();static_prop_layout_ack_=false;static_prop_layout_mapped_=false;
    static_prop_layout_result_.clear();static_prop_layout_error_.clear();
    edit_ = std::move(next);
    scene_ = std::move(next_scene);
    rendered_geometry_revision_=edit_.GeometryRevision();
    environment_manifest_.fill('\0');
    character_manifest_.fill('\0');
    character_choices_.clear();
    placement_position_={};
    static_selection_.clear();
    additional_selection_.clear();
    trigger_draft_={};
    door_id_draft_={};door_audio_draft_={};
    additional_character_draft_={};
    additional_remove_error_.clear();
    additional_support_actor_.clear();
    additional_support_draft_.reset();
    editable_doors_ = std::move(doors);
    draft_ = {};
    preview_face_layers_ = true;
    preview_outline_supersample_ = false;
    if (orbit_) orbit_->grabbed_panel.reset();
    motion_.reset();
    ClearMotionAudition();
    ResetMotionSpringPreview();
    preview_seconds_=0.F;
    preview_pose_hz_.reset();
    adaptive_pose_draft_loaded_=false;
    pending_motion_expressions_.reset();
    pending_base_face_strength_.reset();
    pending_walk_cycle_meters_.reset();
    pending_move_height_curve_.reset();
    pending_move_swing_arc_.reset();
    pending_walk_support_.reset();
    walk_contact_node_filters_={};
    pending_spring_roots_.reset();
    draft_clip_smear_.reset();
    draft_clip_hitstop_.reset();
    // A staged receipt belongs to one exact opened saved Project revision.
    scene_motion_stage_.reset();scene_motion_error_.clear();

    draft_practice_hitstop_.reset();
    draft_sprint_.reset();
    unassigned_sprint_smear_.reset();
    smear_node_filter_.fill(0);
    spring_ui_choices_.clear();
    last_motion_sample_.reset();
    preview_playing_=false;
    // Bind profile pointers only once their final Project owner is in place.
    ApplyProjectFidelity(edit_.Project(),*scene_);
    RefreshRoutePreview();
}

bool EditorWorkspace::AddSceneCharacter(std::string_view id,const NativeEditSession::SceneCharacterAsset& asset,
    const std::array<float,3>& position,float yaw_degrees,std::string& error)
{
    if(static_inspection_busy_||static_inspection_modal_){error="Return to the ordinary Project before editing actors.";return false;}
    if(drag_||export_.Running()||edit_.IsDirty())
    {error="Finish pending edits or export before adding a scene character.";return false;}
    const std::string selected_id(id);
    const auto placed_position=position;
    auto renderer=std::make_unique<SceneRenderer>();
    std::vector<std::size_t> doors;
    auto next=edit_.BindAdditionalSceneCharacter(selected_id,asset,position,yaw_degrees,error,
        [&](const NativeProject& candidate,std::string& diagnostic){
            if(PrepareScene(candidate,*renderer,doors))return true;
            diagnostic="Could not render the additional CharacterAsset; the saved Project was not changed.";
            return false;
        });
    if(!next)return false;
    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
    additional_selection_=selected_id;
    additional_position_draft_=placed_position;
    additional_yaw_draft_=yaw_degrees;
    additional_route_goal_draft_={};
    hierarchy_open_=inspector_open_=inspector_focus_=true;
    status_="Additional scene character placed and Project saved.";
    return true;
}

bool EditorWorkspace::RemoveSceneCharacter(std::string_view id,std::string& error)
{
    if(static_inspection_busy_||static_inspection_modal_){error="Return to the ordinary Project before editing actors.";return false;}
    if(drag_||export_.Running()||edit_.IsDirty())
    {error="Finish pending edits or export before removing a scene character.";return false;}
    const std::string selected_id(id);
    auto renderer=std::make_unique<SceneRenderer>();
    std::vector<std::size_t> doors;
    auto next=edit_.RemoveAdditionalSceneCharacter(selected_id,error,
        [&](const NativeProject& candidate,std::string& diagnostic){
            if(PrepareScene(candidate,*renderer,doors))return true;
            diagnostic="Could not prepare the scene without this character; the saved Project was not changed.";
            return false;
        });
    if(!next)return false;
    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
    status_="Scene character removed. Cooked source assets retained.";
    return true;
}

const NativeActorBinding* EditorWorkspace::RoutedActor() const
{
    const auto& project=edit_.Project();
    if(project.character_route_goal)return &project;
    // The project contract supports exactly one navigator, so the same
    // existing route overlay can author either the primary or the NPC.
    const auto actor=std::ranges::find_if(project.additional_actors,[](const auto& a){return a.binding.character_route_goal.has_value();});
    return actor==project.additional_actors.end()?nullptr:&actor->binding;
}

void EditorWorkspace::RefreshRoutePreview()
{
    route_preview_.clear();
    const auto& project = edit_.Project();
    if (const auto* actor=RoutedActor())
    {
        NavigationMesh mesh;
        if (mesh.Bake(project.geometry.CollisionPositions(),project.geometry.CollisionTriangles()))
            route_preview_ = mesh.FindAuthoredRoute(actor->character_position,*actor->character_route_goal);
    }
}

CameraPlacement EditorWorkspace::ObservationCamera() const
{
    if (!orbit_) return {};
    const auto& o=*orbit_;
    const auto level=o.range*std::cos(o.elevation);
    return {{o.center[0]+level*std::sin(o.yaw),o.center[1]+o.range*std::sin(o.elevation),
        o.center[2]+level*std::cos(o.yaw)},o.center,true};
}

void EditorWorkspace::ToggleObservationCamera()
{
    if (orbit_) { orbit_.reset(); return; }
    const auto& project=edit_.Project();
    OrbitPreview next;
    if (const auto selected=edit_.SelectedStep(); selected && project.bricks[*selected].id=="fate.door.basic")
        next.center=PoseFromDoorHinge(project.bricks[*selected].position,false).center;
    else if (project.character)
    {
        next.center=CharacterPreviewPosition(project);
        next.center[1]+=0.95F;
        if (project.character->faces_negative_z) next.yaw+=3.141592654F;
    }
    else next.center[1]=0.6F;
    orbit_=next;
}

void EditorWorkspace::ResetMotionSpringPreview()
{
    motion_preview_springs_.reset();
    motion_preview_spring_clock_.Reset();
    motion_preview_spring_exposure_.reset();
    motion_preview_spring_seconds_=0.F;
}

void EditorWorkspace::ClearMotionAudition()
{
    motion_audition_.reset();
    audition_signed_published_pose_.clear();
    audition_signed_motion_.reset();
    audition_candidate_motion_.reset();
    motion_audition_path_.fill(0);
    motion_audition_browser_={};
    motion_audition_selection_.clear();
    motion_audition_error_.clear();
    motion_audition_phase_=0.F;
    motion_audition_candidate_=true;
    motion_audition_popup_open_=false;
}

bool EditorWorkspace::RestoreSignedMotionPreview()
{
    // Exact held, actually submitted matrices from before audition. A spring
    // solver may have advanced even when the viewport stayed at a 12Hz sample.
    return scene_ && !audition_signed_published_pose_.empty() &&
        scene_->SetCharacterPose(audition_signed_published_pose_);
}

void EditorWorkspace::DrawMotionAudition(const CharacterMotionClip& signed_clip,bool locked)
{
    if (motion_audition_) ImGui::SetNextItemOpen(true,ImGuiCond_Always);
    motion_audition_popup_open_=false;
    if (!ImGui::TreeNode("Motion audition A/B (unsigned)")) return;
    ImGui::TextWrapped("Read-only raw poses at the same normalized phase. No binding, root curves, springs, physics, save or Play changes.");
    const auto& project=edit_.Project();
    const bool blocked=locked || preview_playing_ || !edit_.HasSource() || !project.character;
    ImGui::BeginDisabled(blocked);
    ImGui::SetNextItemWidth(250.F);
    ImGui::InputTextWithHint("Motion JSON","Explicit .motion.json path",motion_audition_path_.data(),motion_audition_path_.size());
    ImGui::SameLine();
    if(ImGui::Button("Browse...##audition"))
    {
        motion_audition_browser_={};
        motion_audition_selection_.clear();
        ReadImportDirectory(motion_audition_browser_,edit_.ProjectFolder(),false,true);
        ImGui::OpenPopup("Choose Unsigned Motion");
    }
    if(ImGui::BeginPopupModal("Choose Unsigned Motion",nullptr,ImGuiWindowFlags_AlwaysAutoResize))
    {
        motion_audition_popup_open_=true;
        ImGui::TextUnformatted("Choose an ordinary .motion.json file for raw inspection only.");
        if(const auto selected=DrawImportDirectory(motion_audition_browser_,motion_audition_selection_,false,true))
            motion_audition_selection_=*selected;
        const auto raw=motion_audition_selection_.u8string();
        const bool valid=!raw.empty() && std::u8string_view(raw).ends_with(u8".motion.json") && raw.size()<motion_audition_path_.size();
        ImGui::BeginDisabled(!valid);
        if(ImGui::Button("Use File##audition"))
        {
            motion_audition_path_.fill(0);
            std::ranges::copy(raw,motion_audition_path_.begin());
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if(ImGui::Button("Cancel##audition"))ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::BeginDisabled(!motion_audition_path_[0]);
    if(ImGui::Button("Load unsigned audition"))
    {
        try
        {
            auto candidate=NativeMotionAudition::Open(edit_.ProjectFolder(),
                std::filesystem::u8path(motion_audition_path_.data()),*project.character,motion_audition_error_);
            if(candidate)
            {
                const auto previous_pose=scene_->SnapshotCharacterPublishedPose();
                if(!previous_pose)throw std::runtime_error("No valid currently published signed/unsigned pose to preserve.");
                auto a=std::make_unique<NativeCharacterMotion>();
                auto b=std::make_unique<NativeCharacterMotion>();
                const float phase=motion_audition_ ? motion_audition_phase_ :
                    std::clamp(preview_seconds_/signed_clip.duration_seconds,0.F,1.F);
                if(a->Initialize(*project.character,signed_clip) && b->Initialize(*project.character,candidate->clip) &&
                    a->SampleLoop(NativeMotionAudition::SecondsAtPhase(phase,signed_clip.duration_seconds)) &&
                    b->SampleLoop(NativeMotionAudition::SecondsAtPhase(phase,candidate->clip.duration_seconds)))
                {
                    if(scene_->SetCharacterPose(b->WorldPose()))
                    {
                        if(!motion_audition_)audition_signed_published_pose_=*previous_pose;
                        motion_audition_=std::move(candidate);
                        audition_signed_motion_=std::move(a);
                        audition_candidate_motion_=std::move(b);
                        motion_audition_phase_=phase;
                        motion_audition_candidate_=true;
                        motion_audition_error_.clear();
                    }
                    else
                    {
                        const bool restored=scene_->SetCharacterPose(*previous_pose);
                        motion_audition_error_=restored?"The viewport rejected the unsigned pose. The saved Project is unchanged.":
                            "The viewport rejected the unsigned pose and prior presentation could not be restored.";
                    }
                }
                else motion_audition_error_="The current rig cannot sample this unsigned motion.";
            }
        }
        catch(const std::exception& e){motion_audition_error_=e.what();}
    }
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    if(blocked&&!motion_audition_) ImGui::TextDisabled("Pause normal preview and finish the camera/drag interaction first.");
    if(motion_audition_)
    {
        ImGui::TextUnformatted("Loaded unsigned snapshot (not the editable path above):");
        ImGui::TextWrapped("%s",motion_audition_->source_path_utf8.c_str());
        ImGui::TextWrapped("SHA256 %s",motion_audition_->sha256.c_str());
        ImGui::TextDisabled("%.3fs | %zu tracks",motion_audition_->clip.duration_seconds,
            motion_audition_->clip.tracks.size());
        ImGui::TextWrapped("Decoded from bytes read once. This is not a live file or a lock against concurrent edits. Use Load unsigned audition again to read new bytes.");
        ImGui::BeginDisabled(locked);
        const float previous_phase=motion_audition_phase_;
        const bool previous_candidate=motion_audition_candidate_;
        int chosen=motion_audition_candidate_?1:0;
        bool changed=ImGui::RadioButton("A: bound raw",&chosen,0);
        ImGui::SameLine();
        changed=ImGui::RadioButton("B: unsigned raw",&chosen,1)||changed;
        motion_audition_candidate_=chosen!=0;
        changed=ImGui::SliderFloat("Normalized phase",&motion_audition_phase_,0.F,1.F,"%.3f",ImGuiSliderFlags_AlwaysClamp)||changed;
        if(changed)
        {
            const auto previous_pose=scene_->SnapshotCharacterPublishedPose();
            auto& motion=motion_audition_candidate_?audition_candidate_motion_:audition_signed_motion_;
            const auto duration=motion_audition_candidate_?motion_audition_->clip.duration_seconds:signed_clip.duration_seconds;
            if(!previous_pose || !motion->SampleLoop(NativeMotionAudition::SecondsAtPhase(motion_audition_phase_,duration))||
                !scene_->SetCharacterPose(motion->WorldPose()))
            {
                motion_audition_candidate_=previous_candidate;
                motion_audition_phase_=previous_phase;
                const bool restored=previous_pose && scene_->SetCharacterPose(*previous_pose);
                motion_audition_error_=restored?"The unsigned sample could not be presented.":
                    "The unsigned sample failed and the prior viewport presentation is unavailable.";
            }
        }
        if(ImGui::Button("Close audition"))
        {
            const auto previous_pose=scene_->SnapshotCharacterPublishedPose();
            if(RestoreSignedMotionPreview())ClearMotionAudition();
            else
            {
                if(previous_pose)(void)scene_->SetCharacterPose(*previous_pose);
                motion_audition_error_="The exact prior published signed preview could not be restored.";
            }
        }
        ImGui::EndDisabled();
        ImGui::TextDisabled("Close audition before Play. No unsigned data is written.");
    }
    if(!motion_audition_error_.empty()) ImGui::TextWrapped("%s",motion_audition_error_.c_str());
    ImGui::TreePop();
}

void EditorWorkspace::DrawMotionPreview()
{
    const auto& project=edit_.Project();
    if (!project.character || (!project.character_motion && !project.character_locomotion))
    {
        motion_.reset();
        ClearMotionAudition();
        ResetMotionSpringPreview();
        preview_playing_=false;
        return;
    }
    const bool from_locomotion=project.character_locomotion!=nullptr;
    const auto* clip=from_locomotion ? &project.character_locomotion->clips[motion_preview_role_] :
        project.character_motion.get();
    const float duration=clip->duration_seconds;
    const float last=std::nextafter(duration,0.F);
    const bool camera_grab=orbit_ && orbit_->grabbed_panel;
    const bool locked=drag_.has_value() || camera_grab;
    const bool toggle=ImGui::Shortcut(ImGuiKey_F11,ImGuiInputFlags_RouteGlobal);
    const bool back=ImGui::Shortcut(ImGuiMod_Alt|ImGuiKey_LeftArrow,ImGuiInputFlags_RouteGlobal);
    const bool forward=ImGui::Shortcut(ImGuiMod_Alt|ImGuiKey_RightArrow,ImGuiInputFlags_RouteGlobal);
    if (restore_panel_states_) ImGui::SetNextItemOpen(motion_open_,ImGuiCond_Always);
    if (toggle && !locked && !ImGui::IsAnyItemActive()) ImGui::SetNextItemOpen(true,ImGuiCond_Always);
    motion_open_=ImGui::CollapsingHeader("Character motion preview");
    if (motion_open_) DrawMotionAudition(*clip,locked);
    // The unsigned clip only drives the explicit raw audition viewport. Do
    // not advance, replace or reset the signed preview/spring state here.
    if (motion_audition_ || motion_audition_popup_open_) return;
    const bool toggle_shortcut=toggle && !locked && !ImGui::IsAnyItemActive();
    const auto ensure_motion=[&] {
        if (motion_) return true;
        auto start=std::make_unique<NativeCharacterMotion>();
        if (!start->Initialize(*project.character,*clip))
        {
            status_="Character motion could not initialize.";
            return false;
        }
        motion_=std::move(start);
        return true;
    };
    bool changed=false,seek_requested=false;
    if (toggle_shortcut && ensure_motion())
    {
        preview_playing_=!preview_playing_;
        changed=true;
    }
    if (motion_open_)
    {
        // Keep the scene viewport usable while deeply nested authoring controls
        // are open. The child owns wheel scrolling, not the scene camera.
        // Always balance EndChild even when a save adopts a prepared Project
        // and returns early from this function.
        const float controls_height=std::clamp(ImGui::GetContentRegionAvail().y*.42F,1.F,320.F);
        const bool controls_visible=ImGui::BeginChild("##CharacterMotionControls",{0.F,controls_height},
            ImGuiChildFlags_Borders);
        struct EndMotionChild { ~EndMotionChild() { ImGui::EndChild(); } } end_motion_child;
        if (controls_visible)
        {
        ImGui::BeginDisabled(locked);
        constexpr auto rates=CharacterPoseExposure::Rates;
        const auto chosen=preview_pose_hz_.value_or(project.character_pose_hz);
        int rate=static_cast<int>(std::ranges::find(rates,chosen)-rates.begin());
        const char* options[]{"Continuous","8 fps","12 fps","24 fps","30 fps"};
        static_assert(std::size(options)==rates.size());
        ImGui::SetNextItemWidth(140.F);
        if (ImGui::Combo("Pose cadence",&rate,options,static_cast<int>(rates.size())))
        {
            preview_pose_hz_=rates[static_cast<std::size_t>(rate)];
            motion_preview_spring_exposure_.reset();
            changed=motion_!=nullptr;
            last_motion_sample_.reset();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!edit_.HasSource() || edit_.IsDirty() ||
            !preview_pose_hz_ || *preview_pose_hz_==project.character_pose_hz);
        const bool save_cadence=ImGui::Button("Save cadence to Project");
        ImGui::EndDisabled();
        ImGui::TextDisabled("Pose only. Camera, root movement and input stay continuous.");
        if (save_cadence)
        {
            auto renderer=std::make_unique<SceneRenderer>();
            std::vector<std::size_t> doors;
            std::string error;
            auto next=edit_.ConfigureCharacterPoseExposure(*preview_pose_hz_,error,
                [&](const NativeProject& candidate,std::string& diagnostic) {
                    if (PrepareScene(candidate,*renderer,doors)) return true;
                    diagnostic="The viewport rejected the new Project; pose cadence was not saved.";
                    return false;
                });
            if (next)
            {
                AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                status_="Saved character pose cadence.";
                ImGui::EndDisabled();
                return;
            }
            if (!error.empty()) status_=std::move(error);
        }
        if(from_locomotion&&project.character_pose_hz&&ImGui::TreeNode("Per-state pose cadence"))
        {
            if(!adaptive_pose_draft_loaded_){
                adaptive_pose_enabled_=project.character_pose_hz_by_state.has_value();
                adaptive_pose_swing_refinement_=project.character_move_swing_refinement;
                adaptive_pose_stop_refinement_=project.character_stop_transition_refinement;
                adaptive_pose_start_refinement_=project.character_move_exposure_refinement.startup;
                adaptive_pose_settled_refinement_=project.character_move_exposure_refinement.settled_windows.has_value();
                if(adaptive_pose_settled_refinement_)
                    adaptive_pose_settled_windows_=*project.character_move_exposure_refinement.settled_windows;
                else if(project.character_walk_support)
                {
                    for(unsigned i=0;i<2;++i)
                    {
                        const auto& w=(*project.character_walk_support)[i].window;
                        adaptive_pose_settled_windows_[i]={w.begin,std::min(w.end,w.begin+.1F)};
                    }
                    std::ranges::sort(adaptive_pose_settled_windows_,{},[](const auto& w){return w[0];});
                }
                adaptive_pose_rates_=project.character_pose_hz_by_state.value_or(std::array{
                    project.character_pose_hz,project.character_pose_hz,project.character_pose_hz,project.character_pose_hz});
                adaptive_pose_draft_loaded_=true;
            }
            ImGui::Checkbox("Override cadence by motion state",&adaptive_pose_enabled_);
            ImGui::BeginDisabled(!adaptive_pose_enabled_);
            constexpr std::array labels{"Idle","Moving","Airborne","Sprinting"};
            for(unsigned i=0;i<adaptive_pose_rates_.size();++i){
                int selection=static_cast<int>(std::ranges::find(rates,adaptive_pose_rates_[i])-rates.begin());
                ImGui::SetNextItemWidth(140.F);
                if(ImGui::Combo(labels[i],&selection,options,static_cast<int>(rates.size())))
                    adaptive_pose_rates_[i]=rates[static_cast<std::size_t>(selection)];
            }
            const bool compatible=adaptive_pose_enabled_&&adaptive_pose_rates_[1]==30&&
                project.character_binds_player&&project.character_walk_support&&project.character_locomotion->walk_cycle_meters;
            ImGui::BeginDisabled(!compatible);
            ImGui::Checkbox("Refine unplanted Move swing",&adaptive_pose_swing_refinement_);
            ImGui::EndDisabled();
            const bool stop_compatible=compatible&&adaptive_pose_rates_==std::array<int,4>{12,30,24,30};
            ImGui::BeginDisabled(!stop_compatible);
            ImGui::Checkbox("Refine Move/Sprint to Idle",&adaptive_pose_stop_refinement_);
            ImGui::Checkbox("Refine entry to Move blend",&adaptive_pose_start_refinement_);
            ImGui::Checkbox("Refine settled gait phase windows",&adaptive_pose_settled_refinement_);
            if(adaptive_pose_settled_refinement_)
            {
                ImGui::SetNextItemWidth(200.F);
                ImGui::InputFloat2("First phase range",adaptive_pose_settled_windows_[0].data(),"%.3f");
                ImGui::SetNextItemWidth(200.F);
                ImGui::InputFloat2("Second phase range",adaptive_pose_settled_windows_[1].data(),"%.3f");
            }
            ImGui::EndDisabled();
            ImGui::EndDisabled();
            const auto target=adaptive_pose_enabled_?std::optional<std::array<int,4>>{adaptive_pose_rates_}:std::nullopt;
            const bool refine=compatible&&adaptive_pose_swing_refinement_;
            const bool stop=stop_compatible&&adaptive_pose_stop_refinement_;
            MoveExposureRefinement moving;
            moving.startup=stop_compatible&&adaptive_pose_start_refinement_;
            if(stop_compatible&&adaptive_pose_settled_refinement_)moving.settled_windows=adaptive_pose_settled_windows_;
            if(!ValidMoveExposureRefinement(moving))ImGui::TextDisabled("Enter two ordered, disjoint phase ranges (0..1, max width .25 each).");
            ImGui::TextDisabled("Runtime only: protected stance keeps base cadence; physics/camera unchanged.");
            ImGui::BeginDisabled(!edit_.HasSource()||edit_.IsDirty()||
                !ValidMoveExposureRefinement(moving)||
                (target==project.character_pose_hz_by_state&&refine==project.character_move_swing_refinement&&stop==project.character_stop_transition_refinement&&moving==project.character_move_exposure_refinement));
            const bool save=ImGui::Button("Save state cadence");
            ImGui::EndDisabled();
            if(save){
                auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;std::string error;
                auto next=edit_.ConfigureCharacterStatePoseExposure(target,error,[&](const NativeProject& candidate,std::string& diagnostic){
                    if(PrepareScene(candidate,*renderer,doors))return true;
                    diagnostic="Viewport rejected per-state cadence; no save.";return false;
                },refine,stop,moving);
                if(next){
                    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));status_="Saved per-state pose cadence.";
                    ImGui::TreePop();ImGui::EndDisabled();return;
                }
                if(!error.empty())status_=std::move(error);
            }
            ImGui::TreePop();
        }
        if (from_locomotion && project.character_binds_player && project.character_facial_presentation &&
            project.character_facial_presentation->expression && ImGui::TreeNode("Motion expressions"))
        {
            const auto& face=*project.character_facial_presentation;
            auto values=pending_motion_expressions_.value_or(face.motion_expressions);
            constexpr std::array labels{"Moving","Airborne","Sprinting"};
            ImGui::TextDisabled("Faces blend with the authored body pose. Blink stays on the pose clock.");

            float base_strength=pending_base_face_strength_.value_or(face.expression->weight);
            ImGui::Text("Base / idle expression: %s",face.expression->id.c_str());
            ImGui::SetNextItemWidth(180.F);
            if (ImGui::SliderFloat("Base strength",&base_strength,0.F,1.F,"%.2f"))
                pending_base_face_strength_=base_strength;
            ImGui::BeginDisabled(!edit_.HasSource() || edit_.IsDirty() || base_strength==face.expression->weight ||
                values!=face.motion_expressions);
            const bool save_base=ImGui::Button("Save base expression strength");
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!pending_base_face_strength_ && !pending_motion_expressions_);
            if (ImGui::Button("Reset pending facial edits"))
            {
                pending_base_face_strength_.reset();
                pending_motion_expressions_.reset();
                base_strength=face.expression->weight;
                values=face.motion_expressions;
            }
            ImGui::EndDisabled();
            if (save_base)
            {
                auto renderer=std::make_unique<SceneRenderer>();
                std::vector<std::size_t> doors;
                std::string error;
                auto next=edit_.ConfigureBaseFacialStrength(base_strength,error,
                    [&](const NativeProject& candidate,std::string& diagnostic) {
                        if (PrepareScene(candidate,*renderer,doors)) return true;
                        diagnostic="The viewport rejected the base facial strength; no descriptor was saved.";
                        return false;
                    });
                if (next)
                {
                    ImGui::TreePop();
                    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                    status_="Saved base expression strength. Play to review the native expression.";
                    ImGui::EndDisabled();
                    return;
                }
                if (!error.empty()) status_=std::move(error);
            }

            for (std::size_t i=0;i<values.size();++i)
            {
                ImGui::PushID(static_cast<int>(i));
                bool enabled=values[i].has_value();
                ImGui::BeginDisabled(i==2 && !project.character_locomotion->sprint_clip);
                if (ImGui::Checkbox(labels[i],&enabled))
                {
                    if (enabled) values[i]=CharacterMotionFacialExpression{*face.expression,{}};
                    else values[i].reset();
                    pending_motion_expressions_=values;
                }
                if (auto& setting=values[i]; setting)
                {
                    ImGui::SetNextItemWidth(180.F);
                    if (ImGui::BeginCombo("Expression",setting->expression.id.c_str()))
                    {
                        for (const auto& expression:project.character->expressions)
                        {
                            if (expression.binary || (face.blink && expression.id==face.blink->id)) continue;
                            if (ImGui::Selectable(expression.id.c_str(),setting->expression.id==expression.id))
                            {
                                setting->expression.id=expression.id;
                                setting->preserve_expression.reset();
                                pending_motion_expressions_=values;
                            }
                        }
                        ImGui::EndCombo();
                    }
                    ImGui::SetNextItemWidth(160.F);
                    if (ImGui::SliderFloat("Strength",&setting->expression.weight,0.F,1.F,"%.2f"))
                        pending_motion_expressions_=values;
                    if (face.blink)
                    {
                        ImGui::SetNextItemWidth(180.F);
                        if (ImGui::BeginCombo("Blink preserve",setting->preserve_expression ? setting->preserve_expression->c_str() : "None"))
                        {
                            if (ImGui::Selectable("None",!setting->preserve_expression))
                            {
                                setting->preserve_expression.reset();pending_motion_expressions_=values;
                            }
                            for (const auto& expression:project.character->expressions)
                                if (ValidateCharacterExpressionPreservation(*project.character,setting->expression.id,face.blink->id,expression.id) &&
                                    ImGui::Selectable(expression.id.c_str(),setting->preserve_expression==expression.id))
                                {
                                    setting->preserve_expression=expression.id;pending_motion_expressions_=values;
                                }
                            ImGui::EndCombo();
                        }
                    }
                }
                ImGui::EndDisabled();
                ImGui::PopID();
            }
            ImGui::BeginDisabled(!edit_.HasSource() || edit_.IsDirty() || values==face.motion_expressions ||
                base_strength!=face.expression->weight);
            const bool save_face=ImGui::Button("Save motion expressions to Project");
            ImGui::EndDisabled();
            ImGui::TreePop();
            if (save_face)
            {
                auto renderer=std::make_unique<SceneRenderer>();
                std::vector<std::size_t> doors;
                std::string error;
                auto next=edit_.ConfigureMotionFacialExpressions(values,error,
                    [&](const NativeProject& candidate,std::string& diagnostic) {
                        if (PrepareScene(candidate,*renderer,doors)) return true;
                        diagnostic="The viewport rejected motion expressions; no descriptor was saved.";
                        return false;
                    });
                if (next)
                {
                    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                    status_="Saved motion expressions. Play to see the native state blend.";
                    ImGui::EndDisabled();
                    return;
                }
                if (!error.empty()) status_=std::move(error);
            }
        }
        if (from_locomotion && ImGui::TreeNode("Walk-cycle calibration"))
        {
            const auto saved=project.character_locomotion->walk_cycle_meters;
            auto value=pending_walk_cycle_meters_.value_or(saved);
            bool calibrated=value.has_value();
            if (ImGui::Checkbox("Use measured distance",&calibrated))
            {
                value=calibrated ? std::optional{saved.value_or(1.F)} : std::nullopt;
                pending_walk_cycle_meters_.emplace(value);
            }
            if (value)
            {
                ImGui::SetNextItemWidth(140.F);
                float meters=*value;
                if (ImGui::DragFloat("Meters per walk cycle",&meters,.01F,
                    CharacterLocomotion::min_walk_cycle_meters,CharacterLocomotion::max_walk_cycle_meters,
                    "%.2f",ImGuiSliderFlags_AlwaysClamp))
                {
                    value=meters;
                    pending_walk_cycle_meters_.emplace(value);
                }
            }
            ImGui::TextDisabled("Matches the walk clip to root travel in Play; movement speed is unchanged.");
            ImGui::BeginDisabled(!edit_.HasSource() || edit_.IsDirty() || value==saved);
            const bool save_walk=ImGui::Button("Save walk-cycle distance to Project");
            ImGui::EndDisabled();
            ImGui::TreePop();
            if (save_walk)
            {
                auto renderer=std::make_unique<SceneRenderer>();
                std::vector<std::size_t> doors;
                std::string error;
                auto next=edit_.ConfigureWalkCycleDistance(value,error,
                    [&](const NativeProject& candidate,std::string& diagnostic) {
                        if (PrepareScene(candidate,*renderer,doors)) return true;
                        diagnostic="The viewport rejected the new Project; walk-cycle distance was not saved.";
                        return false;
                    });
                if (next)
                {
                    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                    status_="Saved walk-cycle distance.";
                    ImGui::EndDisabled();
                    return;
                }
                if (!error.empty()) status_=std::move(error);
            }
        }
        if (from_locomotion && ImGui::TreeNode("Move visual height curve"))
        {
            const auto& saved=project.character_locomotion->move_visual_root_y_curve;
            auto keys=pending_move_height_curve_.value_or(saved);
            bool enabled=!keys.empty();
            if (ImGui::Checkbox("Use visual height curve",&enabled))
                keys=enabled ? (saved.empty() ? std::vector<std::array<float,2>>{{0.F,0.F},{.5F,0.F},{1.F,0.F}} : saved)
                    : std::vector<std::array<float,2>>{};
            if (!keys.empty())
            {
                std::optional<std::size_t> remove;
                for (std::size_t i=0;i<keys.size();++i)
                {
                    ImGui::PushID(static_cast<int>(i));
                    const bool bound=i==0 || i+1==keys.size();
                    ImGui::BeginDisabled(bound);
                    ImGui::SetNextItemWidth(80.F);
                    ImGui::DragFloat("Phase",&keys[i][0],.005F,0.F,1.F,"%.3f",ImGuiSliderFlags_AlwaysClamp);
                    ImGui::EndDisabled();
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(90.F);
                    if (ImGui::DragFloat("Height (m)",&keys[i][1],.001F,-.25F,.25F,"%.3f",ImGuiSliderFlags_AlwaysClamp) && bound)
                        keys.front()[1]=keys.back()[1]=keys[i][1];
                    ImGui::SameLine();
                    ImGui::BeginDisabled(bound);
                    if (ImGui::SmallButton("Remove")) remove=i;
                    ImGui::EndDisabled();
                    ImGui::PopID();
                }
                if (remove) keys.erase(keys.begin()+*remove);
                ImGui::BeginDisabled(keys.size()>=32 || !ValidMoveVisualRootYCurve(keys));
                if (ImGui::Button("Add between widest keys"))
                {
                    std::size_t best=1;
                    for (std::size_t i=2;i<keys.size();++i)
                        if (keys[i][0]-keys[i-1][0]>keys[best][0]-keys[best-1][0]) best=i;
                    const auto phase=(keys[best][0]+keys[best-1][0])*.5F;
                    const auto y=SampleMoveVisualRootYCurve(keys,phase);
                    keys.insert(keys.begin()+best,{phase,y});
                }
                ImGui::EndDisabled();
            }
            const bool valid=ValidMoveVisualRootYCurve(keys);
            if (!valid) ImGui::TextWrapped("Keys must be strictly ordered. The first and last heights must match.");
            ImGui::TextDisabled("Only changes the pictured Move pose, not collision or player movement.");
            if (keys!=saved) pending_move_height_curve_=keys;
            else pending_move_height_curve_.reset();
            ImGui::BeginDisabled(!edit_.HasSource() || edit_.IsDirty() || keys==saved || !valid);
            const bool save_height=ImGui::Button("Save Move height curve to Project");
            ImGui::EndDisabled();
            ImGui::TreePop();
            if (save_height)
            {
                auto renderer=std::make_unique<SceneRenderer>();
                std::vector<std::size_t> doors;
                std::string error;
                auto next=edit_.ConfigureMoveVisualRootYCurve(keys,error,
                    [&](const NativeProject& candidate,std::string& diagnostic) {
                        if (PrepareScene(candidate,*renderer,doors)) return true;
                        diagnostic="The viewport rejected the new Project; height curve was not saved.";
                        return false;
                    });
                if (next)
                {
                    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                    status_="Saved Move height curve.";
                    ImGui::EndDisabled();
                    return;
                }
                if (!error.empty()) status_=std::move(error);
            }
        }
        if (from_locomotion && project.character_binds_player && ImGui::TreeNode("Move swing arc"))
        {
            const auto& saved=project.character_visual_swing_arc;
            auto value=pending_move_swing_arc_.value_or(saved);
            bool enabled=value.has_value();
            const bool prerequisites=project.character_walk_support && project.character_pose_hz;
            ImGui::BeginDisabled(!prerequisites && !enabled);
            if (ImGui::Checkbox("Use ordinary-run silhouette correction",&enabled))
                value=enabled ? std::optional{saved.value_or(VisualSwingArcStyle{50.F,62.F})} : std::nullopt;
            ImGui::EndDisabled();
            if (value)
            {
                ImGui::SetNextItemWidth(150.F);
                ImGui::DragFloat("Correction onset (degrees)",&value->onset_degrees,.5F,20.F,75.F,"%.1f",ImGuiSliderFlags_AlwaysClamp);
                ImGui::SetNextItemWidth(150.F);
                ImGui::DragFloat("Swing cap (degrees)",&value->cap_degrees,.5F,22.F,85.F,"%.1f",ImGuiSliderFlags_AlwaysClamp);
                bool rear=value->backward_onset_degrees>0.F;
                if(ImGui::Checkbox("Limit backward swing",&rear)){
                    value->backward_onset_degrees=rear?25.F:0.F;
                    value->backward_cap_degrees=rear?38.F:0.F;
                }
                if(rear){
                    ImGui::SetNextItemWidth(150.F);
                    ImGui::DragFloat("Backward onset (degrees)",&value->backward_onset_degrees,.5F,10.F,60.F,"%.1f",ImGuiSliderFlags_AlwaysClamp);
                    ImGui::SetNextItemWidth(150.F);
                    ImGui::DragFloat("Backward cap (degrees)",&value->backward_cap_degrees,.5F,12.F,75.F,"%.1f",ImGuiSliderFlags_AlwaysClamp);
                }
            }
            const bool valid=!value || (prerequisites && NativeVisualSwingArc::ValidStyle(*value));
            if (!prerequisites) ImGui::TextWrapped("Set authored foot contacts and a stepped pose cadence first.");
            if (value && !valid) ImGui::TextWrapped("Cap must be at least two degrees above onset.");
            ImGui::TextDisabled("Ordinary Move only, after support. Sprint and root motion are unchanged. Applies in Play.");
            if (value!=saved) pending_move_swing_arc_.emplace(value);
            else pending_move_swing_arc_.reset();
            ImGui::BeginDisabled(!edit_.HasSource() || edit_.IsDirty() || value==saved || !valid);
            const bool save_arc=ImGui::Button("Save Move swing arc to Project");
            ImGui::EndDisabled();
            ImGui::TreePop();
            if (save_arc)
            {
                auto renderer=std::make_unique<SceneRenderer>();
                std::vector<std::size_t> doors;
                std::string error;
                auto next=edit_.ConfigureMoveVisualSwingArc(value,error,
                    [&](const NativeProject& candidate,std::string& diagnostic) {
                        if (PrepareScene(candidate,*renderer,doors)) return true;
                        diagnostic="The viewport rejected the new Project; swing arc was not saved.";
                        return false;
                    });
                if (next)
                {
                    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                    status_="Saved Move swing arc.";
                    ImGui::EndDisabled();
                    return;
                }
                if (!error.empty()) status_=std::move(error);
            }
        }
        if (from_locomotion && project.character_binds_player && ImGui::TreeNode("Walk contact markers"))
        {
            const auto& saved=project.character_walk_support;
            auto value=pending_walk_support_.value_or(saved);
            bool enabled=value.has_value();
            bool edited=ImGui::Checkbox("Use authored walk contacts",&enabled);
            constexpr auto unset=std::numeric_limits<std::uint32_t>::max();
            if (edited)
            {
                constexpr SupportSkinChain blank{{unset,unset,unset},{0.F,0.F,.02F},.08F};
                value=enabled ? std::optional{saved.value_or(std::array{blank,blank})} : std::nullopt;
            }
            bool ready=true;
            if (value)
            {
                const auto& rig=*project.character;
                const auto& names=rig.node_names;
                const auto parent=[&](std::size_t i)->std::optional<std::uint32_t> {
                    return i<rig.node_parents.size() ? rig.node_parents[i] : std::nullopt;
                };
                for (std::size_t side=0;side<value->size();++side)
                {
                    auto& contact=(*value)[side];
                    ImGui::PushID(static_cast<int>(side));
                    ImGui::TextUnformatted(side==0 ? "Left foot" : "Right foot");
                    if(contact.contact_pivot)
                    {
                        ImGui::TextWrapped("Reviewed rolling sole pivot v1. Signed Move, rig landmarks and phase window are read-only here.");
                        ImGui::TextDisabled("Phase %.3f – %.3f; correction %.3f m",contact.window.begin,contact.window.end,contact.max_correction_m);
                        ImGui::PopID();continue;
                    }

                    const char* ankle=contact.nodes[2]<names.size() ? names[contact.nodes[2]].c_str() : "Choose an ankle";
                    ImGui::SetNextItemWidth(220.F);
                    if (ImGui::BeginCombo("Ankle node",ankle,ImGuiComboFlags_HeightLarge))
                    {
                        auto& filter_buffer=walk_contact_node_filters_[side];
                        ImGui::InputTextWithHint("##walk-contact-node-filter","Filter ankle nodes",
                            filter_buffer.data(),filter_buffer.size());
                        const std::string_view filter=filter_buffer.data();
                        std::unordered_map<std::string_view,unsigned> counts;
                        for (const auto& name:names) ++counts[name];
                        const auto valid_name=[&](std::size_t index) {
                            return index<names.size() && !names[index].empty() &&
                                names[index].size()<=256 && counts.at(names[index])==1;
                        };
                        std::vector<std::array<std::uint32_t,3>> options;
                        for (std::size_t node=0;node<names.size();++node)
                        {
                            const auto knee=parent(node);
                            const auto hip=knee ? parent(*knee) : std::nullopt;
                            if (!hip || !valid_name(*hip) || !valid_name(*knee) ||
                                !valid_name(node) || names[node].find(filter)==std::string::npos) continue;
                            options.push_back({*hip,*knee,static_cast<std::uint32_t>(node)});
                        }
                        ImGuiListClipper visible;
                        visible.Begin(static_cast<int>(options.size()));
                        while (visible.Step())
                            for (int row=visible.DisplayStart;row<visible.DisplayEnd;++row)
                            {
                                const auto& choice=options[static_cast<std::size_t>(row)];
                                if (ImGui::Selectable(names[choice[2]].c_str(),choice==contact.nodes))
                                {
                                    if (contact.nodes!=choice) contact.contact_offset_m={};
                                    contact.nodes=choice;
                                    edited=true;
                                }
                            }
                        ImGui::EndCombo();
                    }
                    if (contact.nodes[0]<names.size() && contact.nodes[1]<names.size())
                        ImGui::TextDisabled("%s > %s",names[contact.nodes[0]].c_str(),names[contact.nodes[1]].c_str());
                    ImGui::SetNextItemWidth(150.F);
                    edited|=ImGui::DragFloat("Contact start",&contact.window.begin,.005F,0.F,.999F,
                        "%.3f",ImGuiSliderFlags_AlwaysClamp);
                    ImGui::SetNextItemWidth(150.F);
                    edited|=ImGui::DragFloat("Contact end",&contact.window.end,.005F,0.F,.999F,
                        "%.3f",ImGuiSliderFlags_AlwaysClamp);
                    ImGui::SetNextItemWidth(150.F);
                    edited|=ImGui::DragFloat("Fade",&contact.window.fade,.001F,.001F,.49F,
                        "%.3f",ImGuiSliderFlags_AlwaysClamp);
                    ImGui::SetNextItemWidth(150.F);
                    edited|=ImGui::DragFloat("Max correction (m)",&contact.max_correction_m,.001F,.001F,.12F,
                        "%.3f",ImGuiSliderFlags_AlwaysClamp);
                    ImGui::SetNextItemWidth(200.F);
                    edited|=ImGui::DragFloat3("Sole contact (ankle local m)",contact.contact_offset_m.data(),.001F,-.4F,.4F,
                        "%.3f",ImGuiSliderFlags_AlwaysClamp);
                    ImGui::SetNextItemWidth(150.F);
                    edited|=ImGui::DragFloat("Collision knee swivel (degrees)",&contact.max_knee_swivel_degrees,.1F,0.F,12.F,
                        "%.1f",ImGuiSliderFlags_AlwaysClamp);
                    ImGui::SetNextItemWidth(150.F);
                    edited|=ImGui::DragFloat("Planted slip (m/s)",&contact.max_planted_slip_mps,.005F,.06F,.24F,
                        "%.3f",ImGuiSliderFlags_AlwaysClamp);
                    ImGui::SetNextItemWidth(150.F);
                    edited|=ImGui::DragFloat("Support edge slip (m/s)",&contact.max_support_edge_slip_mps,.01F,.24F,3.6F,
                        "%.3f",ImGuiSliderFlags_AlwaysClamp);
                    edited|=ImGui::Checkbox("Resolve spring collision on new pose",&contact.reproject_springs_on_publication);
                    ImGui::TextDisabled("Held hair/skirt poses remain unchanged.");
                    const auto [start,end,fade]=contact.window;
                    const auto length=end>=start ? end-start : 1.F-start+end;
                    ready=ready && contact.nodes[2]!=unset && length>0 && fade<=length*.5F &&
                        std::hypot(contact.contact_offset_m[0],contact.contact_offset_m[1],contact.contact_offset_m[2])<=.4F &&
                        contact.max_planted_slip_mps>=.06F && contact.max_planted_slip_mps<=.24F &&
                        contact.max_support_edge_slip_mps>=.24F && contact.max_support_edge_slip_mps<=3.6F;
                    ImGui::PopID();
                }
            }
            if (edited) pending_walk_support_.emplace(value);
            ImGui::TextDisabled("Start/end are normalized walk-clip phases (0 to 1). Applies in Play.");
            ImGui::BeginDisabled(!ready || !edit_.HasSource() || edit_.IsDirty() || value==saved);
            const bool save_contact=ImGui::Button("Save walk contacts to Project");
            ImGui::EndDisabled();
            ImGui::TreePop();
            if (save_contact)
            {
                auto renderer=std::make_unique<SceneRenderer>();
                std::vector<std::size_t> doors;
                std::string error;
                auto next=edit_.ConfigureWalkSupport(value,error,
                    [&](const NativeProject& candidate,std::string& diagnostic) {
                        if (PrepareScene(candidate,*renderer,doors)) return true;
                        diagnostic="The viewport rejected the new Project; walk contacts were not saved.";
                        return false;
                    });
                if (next)
                {
                    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                    status_="Saved walk contacts.";
                    ImGui::EndDisabled();
                    return;
                }
                if (!error.empty()) status_=std::move(error);
            }
        }
        if (const auto& data=project.character->authored_vrm0_springs;
            data && ImGui::TreeNode("Secondary motion (VRM0)"))
        {
            const auto& current=pending_spring_roots_.value_or(project.character_spring_roots);
            auto selected=current;
            ImGui::TextDisabled("Saved roots preview during clip playback and run in Play.");
            ImGui::TextDisabled("Scrub shows the exact base pose; drag or orbit does not advance springs.");
            if (spring_ui_choices_.empty())
                for (const auto& group:data->bone_groups)
                    for (const auto root:group.roots)
                    {
                        NativeCharacterSpringPose root_probe;
                        const auto& nodes=project.character->node_names;
                        const auto& name=nodes.at(root);
                        spring_ui_choices_.emplace_back(root,!name.empty() && name.size()<=256 &&
                            std::ranges::count(nodes,name)==1 && root_probe.Bind(*project.character,std::span(&root,1)));
                    }
            if (ImGui::BeginChild("##AuthoredSpringRoots",{525.F,160.F},ImGuiChildFlags_Borders))
            {
                for (const auto& [root,supported]:spring_ui_choices_)
                {
                    const auto& name=project.character->node_names.at(root);
                    const auto found=std::ranges::find(selected,root);
                    bool enabled=found!=selected.end();
                    ImGui::PushID(static_cast<int>(root));
                    ImGui::BeginDisabled(!supported);
                    if (ImGui::Checkbox(name.empty() ? "Unnamed authored root" : name.c_str(),&enabled))
                    {
                        if (enabled) selected.push_back(root);
                        else selected.erase(found);
                    }
                    ImGui::EndDisabled();
                    ImGui::PopID();
                }
            }
            ImGui::EndChild();
            ImGui::Text("%zu roots selected",selected.size());
            if (!selected.empty() && ImGui::SmallButton("Clear selection")) selected.clear();
            if (selected!=current) pending_spring_roots_=std::move(selected);
            ImGui::BeginDisabled(!edit_.HasSource() || edit_.IsDirty() || !pending_spring_roots_ ||
                *pending_spring_roots_==project.character_spring_roots);
            const bool save_springs=ImGui::Button("Save spring roots to Project");
            ImGui::EndDisabled();
            ImGui::TreePop();
            if (save_springs)
            {
                auto renderer=std::make_unique<SceneRenderer>();
                std::vector<std::size_t> doors;
                std::string error;
                auto next=edit_.ConfigureCharacterSpringRoots(*pending_spring_roots_,error,
                    [&](const NativeProject& candidate,std::string& diagnostic) {
                        if (PrepareScene(candidate,*renderer,doors)) return true;
                        diagnostic="The viewport rejected the new Project; the spring rig was not saved.";
                        return false;
                    });
                if (next)
                {
                    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                    status_="Saved spring roots. Start clip playback to preview.";
                    ImGui::EndDisabled();
                    return;
                }
                if (!error.empty()) status_=std::move(error);
            }
        }
        if (!from_locomotion && !project.character_binds_player && !project.character_route_goal &&
            ImGui::TreeNode("Smear action marker"))
        {
            const auto half=clip->duration_seconds*.5F;
            if (!draft_clip_smear_)
                draft_clip_smear_=project.character_clip_smear.value_or(
                    NativeClipSmear{"",{},half,{std::min(.18F,half),.5F,.03F,.2F,1.5F}});
            auto& draft=*draft_clip_smear_;
            ImGui::TextDisabled("Marks an action on this clip. Save and enter Play to see the effect.");
            DrawSmearBonePicker(project.character->node_names,draft.attachment_node,smear_node_filter_);
            float at=static_cast<float>(draft.phase_seconds);
            ImGui::SetNextItemWidth(180.F);
            if (ImGui::SliderFloat("Action time (s)",&at,.001F,std::max(.001F,clip->duration_seconds-.001F),"%.3f"))
                draft.phase_seconds=at;
            ImGui::SetNextItemWidth(180.F);
            ImGui::SliderFloat("Effect duration (s)",&draft.action.duration_seconds,1.F/120.F,
                std::clamp(clip->duration_seconds-.001F,1.F/120.F,1.F),"%.3f");
            if (ImGui::TreeNode("Smear tuning"))
            {
                ImGui::DragFloat3("Attachment offset (m)",draft.offset.data(),.01F,-2.F,2.F);
                ImGui::SliderFloat("Minimum speed (m/s)",&draft.action.min_speed_mps,.05F,80.F);
                ImGui::SliderFloat("Shutter (s)",&draft.action.shutter_seconds,1.F/240.F,.08F,"%.3f");
                ImGui::SliderFloat("Maximum stretch (m)",&draft.action.max_stretch_metres,.005F,.75F);
                ImGui::SliderFloat("Discontinuity cutoff (m)",&draft.action.teleport_metres,.20F,10.F);
                ImGui::TreePop();
            }
            const bool can_write=edit_.HasSource() && !edit_.IsDirty();
            ImGui::BeginDisabled(!can_write || draft.attachment_node.empty() ||
                project.character_clip_smear==draft_clip_smear_);
            const bool save_smear=ImGui::Button("Save smear marker");
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!can_write || !project.character_clip_smear);
            const bool clear_smear=ImGui::Button("Remove smear marker");
            ImGui::EndDisabled();
            ImGui::TreePop();
            if (save_smear || clear_smear)
            {
                auto renderer=std::make_unique<SceneRenderer>();
                std::vector<std::size_t> doors;
                std::string error;
                auto next=edit_.ConfigureClipSmear(clear_smear ? std::nullopt : draft_clip_smear_,error,
                    [&](const NativeProject& candidate,std::string& diagnostic) {
                        if (PrepareScene(candidate,*renderer,doors)) return true;
                        diagnostic="The viewport rejected the new Project; the marker was not changed.";
                        return false;
                    });
                if (next)
                {
                    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                    status_=clear_smear ? "Removed smear marker." : "Saved smear marker. Start Play to preview.";
                    ImGui::EndDisabled();
                    return;
                }
                if (!error.empty()) status_=std::move(error);
            }
        }
        if (!from_locomotion && !project.character_binds_player && !project.character_route_goal &&
            ImGui::TreeNode("Hitstop action marker"))
        {
            if (!draft_clip_hitstop_)
                draft_clip_hitstop_=project.character_clip_hitstop.value_or(NativeClipHitstop{clip->duration_seconds*.5,6});
            auto& draft=*draft_clip_hitstop_;
            ImGui::TextDisabled("Holds this actor only. Save and enter Play to preview.");
            float at=static_cast<float>(100.*draft.phase_seconds/clip->duration_seconds);
            ImGui::SetNextItemWidth(180.F);
            if (ImGui::SliderFloat("Time in clip (%)",&at,.1F,99.9F,"%.1f",ImGuiSliderFlags_AlwaysClamp))
                draft.phase_seconds=clip->duration_seconds*(static_cast<double>(at)*.01);
            int ticks=static_cast<int>(draft.duration_ticks);
            ImGui::SetNextItemWidth(180.F);
            if (ImGui::SliderInt("Hold (60 Hz ticks)",&ticks,1,ActorHitstop::max_ticks,"%d",ImGuiSliderFlags_AlwaysClamp))
                draft.duration_ticks=static_cast<unsigned>(ticks);
            const bool can_write=edit_.HasSource() && !edit_.IsDirty();
            ImGui::BeginDisabled(!can_write || project.character_clip_hitstop==draft_clip_hitstop_);
            const bool save=ImGui::Button("Save hitstop marker");
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!can_write || !project.character_clip_hitstop);
            const bool clear=ImGui::Button("Remove hitstop marker");
            ImGui::EndDisabled();
            ImGui::TreePop();
            if (save || clear)
            {
                auto renderer=std::make_unique<SceneRenderer>();
                std::vector<std::size_t> doors;
                std::string error;
                auto next=edit_.ConfigureClipHitstop(clear ? std::nullopt : draft_clip_hitstop_,error,
                    [&](const NativeProject& candidate,std::string& diagnostic) {
                        if (PrepareScene(candidate,*renderer,doors)) return true;
                        diagnostic="The viewport rejected the new Project; the hitstop marker was not changed.";
                        return false;
                    });
                if (next)
                {
                    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                    status_=clear ? "Removed hitstop marker." : "Saved hitstop marker. Enter Play to preview.";
                    ImGui::EndDisabled();
                    return;
                }
                if (!error.empty()) status_=std::move(error);
            }
        }
        if (from_locomotion && project.character_binds_player && project.player_spawn &&
            ImGui::TreeNode("Practice target"))
        {
            if (!draft_practice_hitstop_)
            {
                auto default_center=*project.player_spawn;
                default_center[1]+=1.F;
                default_center[2]+=.9F;
                draft_practice_hitstop_=project.character_practice_hitstop.value_or(
                    NativePracticeHitstop{default_center,6});
            }
            auto& draft=*draft_practice_hitstop_;
            ImGui::TextWrapped("Press J in Play. Place this point in open space in front of a surface, not inside its collider.");
            ImGui::SetNextItemWidth(225.F);
            ImGui::DragFloat3("Target center (m)",draft.target_center.data(),.01F);
            int ticks=static_cast<int>(draft.duration_ticks);
            ImGui::SetNextItemWidth(180.F);
            if (ImGui::SliderInt("Contact hold (60 Hz ticks)",&ticks,0,ActorHitstop::max_ticks,
                "%d",ImGuiSliderFlags_AlwaysClamp))
                draft.duration_ticks=static_cast<unsigned>(ticks);
            ImGui::TextDisabled("0 leaves hit detection on and disables the hold.");
            ImGui::SetNextItemWidth(180.F);
            ImGui::SliderFloat("Impact frame strength",&draft.impact_strength,0.F,NativeImpactFrame::max_strength,
                "%.2f",ImGuiSliderFlags_AlwaysClamp);
            ImGui::TextDisabled("Optional actor-only monochrome pulse. F8 toggles it in Play.");
            const bool can_write=edit_.HasSource() && !edit_.IsDirty();
            ImGui::BeginDisabled(!can_write || project.character_practice_hitstop==draft_practice_hitstop_);
            const bool save=ImGui::Button("Save practice target");
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!can_write || !project.character_practice_hitstop);
            const bool clear=ImGui::Button("Remove practice target");
            ImGui::EndDisabled();
            ImGui::TreePop();
            if (save || clear)
            {
                auto renderer=std::make_unique<SceneRenderer>();
                std::vector<std::size_t> doors;
                std::string error;
                auto next=edit_.ConfigurePracticeHitstop(clear ? std::nullopt : draft_practice_hitstop_,error,
                    [&](const NativeProject& candidate,std::string& diagnostic) {
                        if (PrepareScene(candidate,*renderer,doors)) return true;
                        diagnostic="The viewport rejected the new Project; the practice target was not changed.";
                        return false;
                    });
                if (next)
                {
                    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                    status_=clear ? "Removed practice target." : "Saved practice target. Press J in Play.";
                    ImGui::EndDisabled();
                    return;
                }
                if (!error.empty()) status_=std::move(error);
            }
        }
        if (from_locomotion && project.character_binds_player && ImGui::TreeNode("Player sprint"))
        {
            const auto saved=project.character_sprint ?
                std::optional{NativeSprintSettings{*project.character_sprint,project.character_sprint_smear}} : std::nullopt;
            if (!draft_sprint_) draft_sprint_=saved.value_or(NativeSprintSettings{});
            auto& draft=*draft_sprint_;
            ImGui::TextDisabled("Press Shift in Play while moving on the ground. Settings use 60 Hz logic.");
            int active=static_cast<int>(draft.burst.active_ticks);
            int recovery=static_cast<int>(draft.burst.recovery_ticks);
            if (ImGui::SliderInt("Burst duration (ticks)",&active,2,24)) draft.burst.active_ticks=static_cast<unsigned>(active);
            if (ImGui::SliderInt("Cooldown (ticks)",&recovery,6,180)) draft.burst.recovery_ticks=static_cast<unsigned>(recovery);
            ImGui::SliderFloat("Burst speed (m/s)",&draft.burst.speed_mps,2.21F,9.F,"%.2f");
            bool with_smear=draft.smear.has_value();
            if (ImGui::Checkbox("Sprint smear",&with_smear))
            {
                if (with_smear) draft.smear=unassigned_sprint_smear_.value_or(NativeActionSmear{"",{},{.25F,.1F,.05F,.25F,1.5F}});
                else { unassigned_sprint_smear_=draft.smear; draft.smear.reset(); }
            }
            if (draft.smear)
            {
                DrawSmearBonePicker(project.character->node_names,draft.smear->attachment_node,smear_node_filter_);
                ImGui::SliderFloat("Smear duration (s)",&draft.smear->action.duration_seconds,1.F/120.F,1.F,"%.3f");
                if (ImGui::TreeNode("Sprint smear tuning"))
                {
                    ImGui::DragFloat3("Attachment offset (m)",draft.smear->offset.data(),.01F,-2.F,2.F);
                    ImGui::SliderFloat("Minimum speed (m/s)",&draft.smear->action.min_speed_mps,.05F,80.F);
                    ImGui::SliderFloat("Shutter (s)",&draft.smear->action.shutter_seconds,1.F/240.F,.08F,"%.3f");
                    ImGui::SliderFloat("Maximum stretch (m)",&draft.smear->action.max_stretch_metres,.005F,.75F);
                    ImGui::SliderFloat("Discontinuity cutoff (m)",&draft.smear->action.teleport_metres,.20F,10.F);
                    ImGui::TreePop();
                }
            }
            const bool can_write=edit_.HasSource() && !edit_.IsDirty();
            ImGui::BeginDisabled(!can_write || saved==draft_sprint_ || (draft.smear && draft.smear->attachment_node.empty()));
            const bool save=ImGui::Button("Save sprint to Project");
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!can_write || !saved);
            const bool remove=ImGui::Button("Remove sprint");
            ImGui::EndDisabled();
            ImGui::TreePop();
            if (save || remove)
            {
                auto renderer=std::make_unique<SceneRenderer>();
                std::vector<std::size_t> doors;
                std::string error;
                auto next=edit_.ConfigurePlayerSprint(remove ? std::nullopt : draft_sprint_,error,
                    [&](const NativeProject& candidate,std::string& diagnostic) {
                        if (PrepareScene(candidate,*renderer,doors)) return true;
                        diagnostic="The viewport rejected the new Project; sprint settings were not changed.";
                        return false;
                    });
                if (next)
                {
                    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                    status_=remove ? "Removed sprint." : "Saved sprint. Enter Play and press Shift while moving.";
                    ImGui::EndDisabled();
                    return;
                }
                if (!error.empty()) status_=std::move(error);
            }
        }
        if (from_locomotion)
        {
            static const char* roles[]{"Idle","Move","Air"};
            ImGui::SetNextItemWidth(140.F);
            if (ImGui::Combo("Preview clip",&motion_preview_role_,roles,3))
            {
                motion_.reset();
                ResetMotionSpringPreview();
                last_motion_sample_.reset();
                preview_playing_=false;
                preview_seconds_=0.F;
                scene_->SetCharacterPose(project.character->bind_world);
                ImGui::EndDisabled();
                return;
            }
        }
        if (ImGui::Button(preview_playing_?"Pause motion":"Play motion") && ensure_motion())
        {
            preview_playing_=!preview_playing_;
            changed=true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Bind pose") && motion_)
        {
            preview_seconds_=0.F;
            preview_playing_=false;
            motion_.reset();
            ResetMotionSpringPreview();
            last_motion_sample_.reset();
            if (!scene_->SetCharacterPose(project.character->bind_world))
                status_="Character bind pose could not be restored.";
        }
        ImGui::SetNextItemWidth(245.F);
        if (ImGui::SliderFloat("Seconds",&preview_seconds_,0.F,last,"%.3f s",ImGuiSliderFlags_AlwaysClamp) &&
            ensure_motion())
        {
            preview_playing_=false;
            changed=true;
            seek_requested=true;
        }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Preview only. Alt+Left/Right steps by 1/30 s; F11 plays or pauses.");
        }
    }
    if (motion_ && motion_open_ && !locked && !ImGui::IsAnyItemActive() && back!=forward)
    {
        preview_seconds_=std::clamp(preview_seconds_+(forward ? 1.F : -1.F)/30.F,0.F,last);
        preview_playing_=false;
        changed=true;
        seek_requested=true;
    }
    if (motion_ && !project.character_spring_roots.empty())
    {
        if (seek_requested)
        {
            ResetMotionSpringPreview();
            last_motion_sample_.reset();
            // Fall through to the exact base-only scrub below.
        }
        else if (!locked && preview_playing_)
        {
            bool ok=true;
            const auto cadence=preview_pose_hz_.value_or(project.character_pose_hz);
            if (!motion_preview_spring_exposure_) motion_preview_spring_exposure_.emplace(cadence);
            const bool first=!motion_preview_springs_;
            if (first)
            {
                motion_preview_springs_=std::make_unique<NativeCharacterSpringPose>();
                motion_preview_spring_seconds_=preview_seconds_;
                ok=motion_preview_springs_->Bind(*project.character,project.character_spring_roots,
                    project.character_spring_root_motion_scale,project.character_spring_bend_preference_degrees);
            }
            const auto dt=first ? CharacterSecondaryClock::StepSeconds :
                static_cast<double>(std::clamp(ImGui::GetIO().DeltaTime,0.F,.05F));
            ok=ok && motion_preview_spring_clock_.Advance(dt,[&](float fixed) {
                const auto sample=motion_preview_spring_seconds_;
                motion_preview_spring_seconds_=std::fmod(sample+fixed,duration);
                return motion_->SampleLoop(sample) && motion_preview_springs_->Advance60(motion_->WorldPose());
            });
            const bool publish=motion_preview_spring_exposure_->PublishThisFrame(dt);
            if (ok && publish && !motion_preview_springs_->Pose().empty())
                ok=scene_->SetCharacterPose(motion_preview_springs_->Pose());
            if (ok)
            {
                if (!first) preview_seconds_=std::fmod(preview_seconds_+static_cast<float>(dt),duration);
                last_motion_sample_.reset();
            }
            else
            {
                preview_playing_=false;
                ResetMotionSpringPreview();
                status_="Character spring preview could not be displayed.";
            }
            return;
        }
        else return; // Hold the last composed result while paused; don't replace it with the base pose.
    }
    if (motion_ && preview_playing_ && !locked && !changed)
    {
        const auto seconds=std::clamp(ImGui::GetIO().DeltaTime,0.F,0.05F);
        preview_seconds_=std::fmod(preview_seconds_+seconds,duration);
        changed=true;
    }
    if (motion_ && changed)
    {
        const auto hz=preview_pose_hz_.value_or(project.character_pose_hz);
        // Scrubbing is exact. Only playing the clip holds pose exposures.
        const auto sample=preview_playing_ && hz ?
            std::floor(preview_seconds_*static_cast<float>(hz))/static_cast<float>(hz) : preview_seconds_;
        if (!last_motion_sample_ || *last_motion_sample_!=sample)
        {
            if (!motion_->SampleLoop(sample) || !scene_->SetCharacterPose(motion_->WorldPose()))
            {
                preview_playing_=false;
                status_="Character motion sample could not be displayed.";
            }
            else last_motion_sample_=sample;
        }
    }
}

void EditorWorkspace::DrawActorKeyPreview(const NativeFidelityProfile& active,bool detached)
{
    const bool locked=drag_.has_value() || (orbit_ && orbit_->grabbed_panel);
    const bool panel=detached ? pending_actor_panel_ : ImGui::Shortcut(ImGuiKey_F12,ImGuiInputFlags_RouteGlobal);
    if (detached) pending_actor_panel_=false;
    const bool left=ImGui::Shortcut(ImGuiMod_Alt|ImGuiKey_A,ImGuiInputFlags_RouteGlobal);
    const bool right=ImGui::Shortcut(ImGuiMod_Alt|ImGuiKey_D,ImGuiInputFlags_RouteGlobal);
    if (restore_panel_states_ || (detached && presentation_restore_headers_)) ImGui::SetNextItemOpen(actor_light_open_,ImGuiCond_Always);
    if (panel && !locked && !ImGui::IsAnyItemActive())
        ImGui::SetNextItemOpen(!actor_light_open_,ImGuiCond_Always);
    actor_light_open_=ImGui::CollapsingHeader("Character key-light preview");
    if (!actor_light_open_) return;
    const auto base=active.actor_key_light.value_or(active.key_light);
    const auto current=edit_.ActorKeyLightPreview().value_or(base);
    const auto length=std::hypot(current[0],current[1],current[2]);
    if (!std::isfinite(length) || length<0.001F) return;
    constexpr float radians=0.0174532925199433F;
    float azimuth=std::atan2(current[0],current[2])/radians;
    float elevation=std::asin(std::clamp(current[1]/length,-1.F,1.F))/radians;
    bool changed=!locked && !ImGui::IsAnyItemActive() && left!=right;
    if (changed) azimuth=std::remainder(azimuth+(right ? 15.F : -15.F),360.F);
    ImGui::BeginDisabled(locked);
    changed |= ImGui::SliderFloat(PresentationField("Actor azimuth",detached).c_str(),&azimuth,-180.F,180.F,"%.1f deg");
    changed |= ImGui::SliderFloat(PresentationField("Actor elevation",detached).c_str(),&elevation,-89.F,89.F,"%.1f deg");
    if (changed)
    {
        const float level=std::cos(elevation*radians);
        const std::array adjusted{level*std::sin(azimuth*radians),std::sin(elevation*radians),
            level*std::cos(azimuth*radians)};
        if (edit_.PreviewActorKeyLight(adjusted))
            scene_->SetActorKeyLight(adjusted,edit_.ActorKeySpacePreview().value_or(active.actor_key_space));
    }
    ImGui::BeginDisabled(!edit_.CanApplyActorKeyLightPreview());
    if (ImGui::Button("Apply to Recipe") && edit_.ApplyActorKeyLightPreview())
        status_ = "Character lighting applied. Save to keep it.";
    ImGui::EndDisabled();
    PresentationSameLine("Discard lighting preview",detached);
    if (ImGui::Button("Discard lighting preview"))
    {
        edit_.ResetActorKeyLightPreview();
        SyncKeyPreviews(edit_,*scene_);
    }
    // The compact row preserves the existing viewport area and keyboard preview.
    if (!detached) ImGui::SameLine();
    int space=static_cast<int>(edit_.ActorKeySpacePreview().value_or(active.actor_key_space));
    if (ImGui::Combo(PresentationField("Actor light space",detached,128.F).c_str(),&space,"World\0Character\0Camera\0"))
    {
        const auto direction=edit_.ActorKeyLightPreview().value_or(active.actor_key_light.value_or(active.key_light));
        const auto selected=static_cast<ActorKeySpace>(space);
        if (edit_.PreviewActorKeyLight(direction,selected)) scene_->SetActorKeyLight(direction,selected);
    }
    PresentationText("Only the character. Alt+A/D rotates; F12 toggles controls.",detached);
    ImGui::EndDisabled();
}

void EditorWorkspace::DrawFaceKeyPreview(const NativeFidelityProfile& active,bool detached)
{
    if(!active.face || !ImGui::CollapsingHeader("Face-only key and color grade"))return;
    ImGui::PushID("face-key-light");
    const bool locked=drag_.has_value() || (orbit_ && orbit_->grabbed_panel) || !edit_.HasSource();
    const auto& mood_id=edit_.PresentationMoodPreview();
    const auto mood=std::ranges::find(active.actor_moods,mood_id,&NativeActorMood::id);
    const NativeFaceKey fallback{mood==active.actor_moods.end()?active.actor_key_light.value_or(active.key_light):mood->key,
        mood==active.actor_moods.end()?active.actor_key_space:mood->space};
    auto key=edit_.FaceKeyPreview().value_or(edit_.EffectiveFaceKey().value_or(fallback));
    constexpr float radians=.0174532925199433F;
    const auto len=std::hypot(key.direction[0],key.direction[1],key.direction[2]);
    float azimuth=std::atan2(key.direction[0],key.direction[2])/radians;
    float elevation=std::asin(std::clamp(key.direction[1]/len,-1.F,1.F))/radians;
    auto grade=key.tint_linear.value_or(std::array{1.F,1.F,1.F});
    int space=static_cast<int>(key.space);
    // The artist pane may be narrower than a complete slider label. Use
    // wrapped labels and full-width controls in this panel rather than
    // clipping units or the action needed to save.
    const bool stacked=detached || ImGui::GetContentRegionAvail().x<390.F;
    const auto field=[&](const char* label) {
        if(!stacked)return PresentationField(label,detached);
        ImGui::PushTextWrapPos(0.F);ImGui::TextUnformatted(label);ImGui::PopTextWrapPos();
        ImGui::SetNextItemWidth(-1.F);
        return std::string("##")+label;
    };
    const auto button=[&](const char* label){return ImGui::Button(label,stacked?ImVec2(-1.F,0.F):ImVec2(0.F,0.F));};
    PresentationText(mood==active.actor_moods.end() ? "Editing Base face light." :
        ("Editing face light: "+mood->label).c_str(),true);
    ImGui::BeginDisabled(locked);
    bool angle=ImGui::SliderFloat(field("Face azimuth").c_str(),&azimuth,-180.F,180.F,"%.1f deg");
    angle|=ImGui::SliderFloat(field("Face elevation").c_str(),&elevation,-89.F,89.F,"%.1f deg");
    const bool space_change=ImGui::Combo(field("Face light space").c_str(),&space,"World\0Character\0Camera\0");
    const bool color=ImGui::SliderFloat3(field("Face grade (linear RGB)").c_str(),grade.data(),0.F,2.F,"%.2f");
    if(angle)
    {
        const float horizontal=std::cos(elevation*radians);
        key.direction={horizontal*std::sin(azimuth*radians),std::sin(elevation*radians),horizontal*std::cos(azimuth*radians)};
    }
    if(space_change)key.space=static_cast<ActorKeySpace>(space);
    if(color)key.tint_linear=grade;
    const bool neutral=button("Reset face grade to neutral");
    if(neutral)key.tint_linear.reset();
    if((angle || color || space_change || neutral) && edit_.PreviewFaceKey(key))
        scene_->SetFaceKeyLight(key);
    ImGui::BeginDisabled(!edit_.CanApplyFaceKeyPreview());
    if(button("Apply face light to Recipe") && edit_.ApplyFaceKeyPreview())
    {
        SyncKeyPreviews(edit_,*scene_);
        status_="Face-only mood lighting applied. Save to keep it.";
    }
    ImGui::EndDisabled();
    if(!stacked)PresentationSameLine("Discard face light preview",detached);
    if(button("Discard face light preview"))
    {
        edit_.ResetFaceKeyPreview();
        SyncKeyPreviews(edit_,*scene_);
    }
    ImGui::BeginDisabled(!edit_.HasFaceKeyOverride());
    if(button("Clear Recipe face override") && edit_.ClearFaceKeyOverride())
    {
        SyncKeyPreviews(edit_,*scene_);
        status_="Restored signed face-light default. Save to keep it.";
    }
    ImGui::EndDisabled();
    PresentationText("Only Face/Skin. Body, hair, eyes, outlines and scene keep their own lighting.",true);
    ImGui::EndDisabled();
    ImGui::PopID();
}

void EditorWorkspace::DrawSceneKeyPreview(const NativeFidelityProfile& active,bool detached)
{
    if (restore_panel_states_ || presentation_restore_headers_) ImGui::SetNextItemOpen(scene_light_open_,ImGuiCond_Always);
    scene_light_open_=ImGui::CollapsingHeader("Scene key light");
    if (!scene_light_open_) return;
    ImGui::PushID("scene-key-light");
    ImGui::BeginDisabled(drag_.has_value() || !edit_.HasSource() || edit_.Project().empty_scene);
    const auto current=edit_.SceneKeyLightPreview().value_or(active.SceneKeyLight());
    constexpr float radians=0.0174532925199433F;
    const auto length=std::hypot(current[0],current[1],current[2]);
    float azimuth=std::atan2(current[0],current[2])/radians;
    float elevation=std::asin(std::clamp(current[1]/length,-1.F,1.F))/radians;
    bool changed=ImGui::SliderFloat(PresentationField("Scene azimuth",detached).c_str(),&azimuth,-180.F,180.F,"%.1f deg");
    changed|=ImGui::SliderFloat(PresentationField("Scene elevation",detached).c_str(),&elevation,-89.F,89.F,"%.1f deg");
    if (changed)
    {
        const auto level=std::cos(elevation*radians);
        const std::array direction{level*std::sin(azimuth*radians),std::sin(elevation*radians),
            level*std::cos(azimuth*radians)};
        if (edit_.PreviewSceneKeyLight(direction)) SyncKeyPreviews(edit_,*scene_);
    }
    ImGui::BeginDisabled(!edit_.CanApplySceneKeyLightPreview());
    if (ImGui::Button("Apply scene light") && edit_.ApplySceneKeyLightPreview())
    {
        SyncKeyPreviews(edit_,*scene_);
        status_="Scene lighting applied. Save to keep it.";
    }
    ImGui::EndDisabled();
    PresentationSameLine("Discard scene preview",detached);
    if (ImGui::Button("Discard scene preview"))
    {
        edit_.ResetSceneKeyLightPreview();
        SyncKeyPreviews(edit_,*scene_);
    }
    PresentationSameLine("Restore preset light",detached);
    ImGui::BeginDisabled(!active.scene_key_light_override);
    if (ImGui::Button("Restore preset light") && edit_.ClearSceneKeyLightOverride())
    {
        SyncKeyPreviews(edit_,*scene_);
        status_="Restored the scene preset light. Save to keep it.";
    }
    ImGui::EndDisabled();
    PresentationText("Environment only. Character key direction does not follow this control.",detached);
    ImGui::EndDisabled();
    ImGui::PopID();
}

void EditorWorkspace::DrawSceneShadowPreview(const NativeFidelityProfile& active,bool detached)
{
    if (restore_panel_states_ || presentation_restore_headers_) ImGui::SetNextItemOpen(scene_shadow_open_,ImGuiCond_Always);
    scene_shadow_open_=ImGui::CollapsingHeader("Scene shadows");
    if (!scene_shadow_open_) return;
    ImGui::PushID("scene-shadows");
    ImGui::BeginDisabled(drag_.has_value() || !edit_.HasSource() || edit_.Project().empty_scene);
    const auto effective=edit_.SceneShadowPreview() ? edit_.SceneShadowPreview() : active.EffectiveSceneShadows();
    auto style=effective.value_or(NativeSceneShadowStyle{});
    if (!effective) style.strength=0.F;
    ImGui::TextUnformatted(edit_.SceneShadowPreview() ? "Unsaved preview" :
        active.scene_shadow_override ? "Recipe override" : "Inherited preset");
    bool changed=ImGui::SliderFloat(PresentationField("Strength",detached).c_str(),&style.strength,0.F,1.F,"%.2f");
    changed|=ImGui::SliderFloat(PresentationField("Softness (texels)",detached).c_str(),&style.softness_texels,0.F,3.F,"%.2f");
    changed|=ImGui::ColorEdit3(PresentationField("Tint (linear RGB)",detached).c_str(),style.tint_linear.data(),ImGuiColorEditFlags_Float);
    changed|=ImGui::Checkbox("Character casts shadow",&style.actor_cast);
    if (changed && edit_.PreviewSceneShadowStyle(style))
    {
        if (!SyncKeyPreviews(edit_,*scene_)) status_="Requested scene shadows unavailable on renderer.";
    }
    PresentationText("Strength 0 disables shadows. Character material lighting is independent.",detached);
    ImGui::BeginDisabled(!edit_.CanApplySceneShadowPreview());
    if (ImGui::Button("Apply shadows") && edit_.ApplySceneShadowPreview())
    {
        status_=SyncKeyPreviews(edit_,*scene_) ? "Scene shadows applied. Save to keep them." :
            "Scene shadow override applied but unavailable on this renderer.";
    }
    ImGui::EndDisabled();
    PresentationSameLine("Discard shadow preview",detached);
    ImGui::BeginDisabled(!edit_.SceneShadowPreview());
    if (ImGui::Button("Discard shadow preview"))
    {
        edit_.ResetSceneShadowPreview();
        SyncKeyPreviews(edit_,*scene_);
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!active.scene_shadow_override);
    if (ImGui::Button("Restore preset shadows") && edit_.ClearSceneShadowOverride())
    {
        SyncKeyPreviews(edit_,*scene_);
        status_="Restored preset shadows. Save to keep them.";
    }
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::PopID();
}

void EditorWorkspace::DrawSceneWind(bool detached)
{
    if(!ImGui::CollapsingHeader("Scene wind (hair & cloth)"))return;
    ImGui::PushID("scene-wind");
    ImGui::BeginDisabled(drag_.has_value()||!edit_.HasSource()||edit_.Project().empty_scene);
    const auto current=edit_.Project().scene_wind_acceleration;
    auto wind=edit_.SceneWindPreview().value_or(current.value_or(std::array<float,3>{}));
    if(ImGui::InputFloat3(PresentationField("World acceleration X/Y/Z (m/s2)",detached).c_str(),wind.data(),"%.3f"))
    {
        if(!edit_.PreviewSceneWind(wind))status_="Wind must be finite, magnitude at most 4 m/s2.";
    }
    ImGui::BeginDisabled(!edit_.SceneWindPreview()||edit_.SceneWindPreview()==current);
    if(ImGui::Button("Apply scene wind")&&edit_.SetSceneWind(edit_.SceneWindPreview()))
        status_="Wind applied. Play to see hair and cloth; Save to persist.";
    ImGui::EndDisabled();
    PresentationSameLine("Discard wind draft",detached);
    if(ImGui::Button("Discard wind draft"))edit_.ResetSceneWindPreview();
    ImGui::BeginDisabled(!current);
    if(ImGui::Button("Clear scene wind")&&edit_.SetSceneWind(std::nullopt))
        status_="Calm scene restored. Save to persist.";
    ImGui::EndDisabled();
    PresentationText("World-space stylized force, max 4 m/s2. Takes effect in Play, not static viewport.",detached);
    ImGui::EndDisabled();
    ImGui::PopID();
}

void EditorWorkspace::DrawNewProject(bool show_button,bool requested)
{
    const bool blocked=edit_.IsDirty() || drag_.has_value() || export_.Running();
    ImGui::BeginDisabled(blocked);
    const bool pressed=show_button && ImGui::Button("New Project");
    if (!blocked && (pressed || requested)) ImGui::OpenPopup("Create Empty Project");
    ImGui::EndDisabled();
    if (!ImGui::BeginPopupModal("Create Empty Project",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Choose a new folder inside an existing directory.");
    ImGui::SetNextItemWidth(420.F);
    ImGui::InputText("Project folder",new_project_directory_.data(),new_project_directory_.size());
    ImGui::BeginDisabled(new_project_directory_[0]=='\0' || edit_.IsDirty() || export_.Running());
    if (ImGui::Button("Create"))
    {
        std::string error;
        auto next = NativeEditSession::CreateEmpty(std::filesystem::u8path(new_project_directory_.data()),error);
        if (next && ReplaceProject(std::move(*next),error))
        {
            orbit_.reset();
            new_project_directory_.fill('\0');
            status_ = "Empty project created.";
            ImGui::CloseCurrentPopup();
        }
        else status_ = std::move(error);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    if (!status_.empty()) ImGui::TextWrapped("%s",status_.c_str());
    ImGui::EndPopup();
}

void EditorWorkspace::DrawOpenProject(bool show_button,bool requested)
{
    const bool blocked=edit_.IsDirty() || drag_.has_value() || export_.Running();
    ImGui::BeginDisabled(blocked);
    const bool toolbar_pressed=show_button && ImGui::Button("Open Project");
    if (!blocked && (toolbar_pressed || requested))
    {
        open_project_path_.fill(0);
        project_browser_={};
        project_browse_selection_.clear();
        open_project_error_.clear();
        const auto folder=edit_.ProjectFolder();
        if (!folder.empty())
        {
            const auto bytes=folder.u8string();
            if (bytes.size()<open_project_path_.size()) std::ranges::copy(bytes,open_project_path_.begin());
        }
        ImGui::OpenPopup("Open Existing Project");
    }
    ImGui::EndDisabled();
    if (show_button && blocked && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("Save or undo pending changes and finish any export first.");
    if (!ImGui::BeginPopupModal("Open Existing Project",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Enter a Project descriptor or a folder containing fate.project.json.");
    ImGui::SetNextItemWidth(510.F);
    const bool enter=ImGui::InputText("Project path",open_project_path_.data(),open_project_path_.size(),ImGuiInputTextFlags_EnterReturnsTrue);
    if (ImGui::CollapsingHeader("Browse folders"))
    {
        if (project_browser_.directory.empty())
        {
            std::error_code ec;
            const auto folder=edit_.HasSource() ? edit_.ProjectFolder() : std::filesystem::current_path(ec);
            if (!ec) ReadImportDirectory(project_browser_,folder,false,true);
        }
        const auto fill=[&](const std::filesystem::path& path) {
            const auto bytes=path.u8string();
            if (bytes.size()>=open_project_path_.size()) { open_project_error_="Path is too long.";return; }
            open_project_path_.fill(0);
            std::ranges::copy(bytes,open_project_path_.begin());
        };
        if (const auto selection=DrawImportDirectory(project_browser_,project_browse_selection_,false,true))
        {
            project_browse_selection_=*selection;
            if (!selection->empty()) fill(*selection);
        }
        ImGui::BeginDisabled(project_browser_.directory.empty());
        if (ImGui::Button("Use this folder")) fill(project_browser_.directory);
        ImGui::EndDisabled();
    }
    ImGui::BeginDisabled(blocked || !open_project_path_[0]);
    const bool pressed=ImGui::Button("Open");
    if (!blocked && open_project_path_[0] && (pressed || enter))
    {
        try
        {
            if (OpenProject(std::filesystem::u8path(open_project_path_.data()),open_project_error_))
            {
                status_="Opened the verified Project.";
                ImGui::CloseCurrentPopup();
            }
        }
        catch (const std::exception&) { open_project_error_="Project path could not be opened."; }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    if (!open_project_error_.empty()) ImGui::TextWrapped("%s",open_project_error_.c_str());
    ImGui::EndPopup();
}

std::string EditorWorkspace::EnvironmentRevisionBlockReason()const
{
    if(!edit_.HasSource()||edit_.Project().empty_scene||edit_.IsDirty())return "Use a freshly reopened saved Project with a bound environment.";
    if(SavedProjectForkBusy()||motion_||motion_preview_springs_||audition_signed_motion_||audition_candidate_motion_||
       creator_project_||creator_scene_)
        return "Finish active operations or close/reopen the paused actor preview before replacing the environment.";
    if(!scene_||rendered_geometry_revision_!=edit_.GeometryRevision()||!viewport_.Width()||!viewport_.Height()||!bgfx::isValid(viewport_.Color()))
        return "The ordinary Project viewport must be current first.";
    if(preview_outline_supersample_||viewport_.Samples()!=1||!fate::editor_environment_frame::Supports(viewport_.Width(),viewport_.Height()))
        return "This initial environment revision requires a supported ordinary 1x viewport; disable supersampling or reduce the viewport size.";
    return {};
}

bool EditorWorkspace::ApplyEnvironmentRevision(const NativeEditSession::EnvironmentRevision& current,
    const NativeEditSession::EnvironmentRevision& reviewed,std::uint32_t completed_frame,std::string& error)
{
    if(const auto blocked=EnvironmentRevisionBlockReason();!blocked.empty()){error=blocked;return false;}
    auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
    const auto camera=ObservationCamera();
    SceneViewportTarget accepted;
    auto next=edit_.ReplaceReviewedEnvironment(current,reviewed,error,
        [&](const NativeProject& candidate,std::string& diagnostic){
            if(!PrepareScene(candidate,*renderer,doors)||doors!=editable_doors_){
                diagnostic="Reviewed environment renderer or existing Door inventory refused; Project unchanged.";return false;
            }
            // Exact same ordinary selected Fidelity as before. Check all
            // fallible setup operations rather than trusting ApplyFidelity's
            // legacy visual fallback. This is an Editor viewport preflight,
            // not a claim that every standalone presentation mode ran.
            if(const auto* f=candidate.SelectedFidelity()){
                renderer->ApplyFidelity(*f);
                if(!renderer->SetAnimeEnabled(true)||!renderer->ApplyActorMood(*f,{})||
                   !renderer->SetSceneShadowStyle(f->EffectiveSceneShadows())||
                   !renderer->SetRampLightDirection(f->SceneKeyLight())||
                   renderer->RuntimeSupersampling()!=f->runtime_supersample||
                   (!preview_outline_supersample_&&viewport_.Samples()!=f->viewport_samples)){
                    diagnostic="Selected Fidelity cannot be prepared exactly for the reviewed environment; Project unchanged.";return false;
                }
            }else if(candidate.anime_ramp){
                renderer->SetAnimeProfile(&*candidate.anime_ramp);
                renderer->SetOutlineEnabled(true);
                if(!renderer->SetAnimeEnabled(true)){
                    diagnostic="Existing anime ramp cannot be prepared; Project unchanged.";return false;
                }
            }
            if(preview_outline_supersample_&&!renderer->SupportsSupersampledViewport()){
                diagnostic="Current supersampled Editor preview cannot be retained; Project unchanged.";return false;
            }
            renderer->SetCamera(camera);renderer->SetCharacterFaceLayersEnabled(preview_face_layers_);
            // This callback runs exclusively AFTER the host's prior completed
            // frame, not from ImGui Draw. The original target remains
            // untouched while the temporary candidate owner is still alive.
            if(!fate::editor_environment_frame::Submit(*renderer,accepted,viewport_.Width(),viewport_.Height(),completed_frame,diagnostic)||
               accepted.Width()!=viewport_.Width()||accepted.Height()!=viewport_.Height()||
               accepted.Samples()!=viewport_.Samples()||accepted.HasStencil()!=viewport_.HasStencil()||
               accepted.DepthFormat()!=viewport_.DepthFormat()||
               !bgfx::isValid(accepted.Framebuffer())||!bgfx::isValid(accepted.DepthAttachment())||
               accepted.Framebuffer().idx==viewport_.Framebuffer().idx||accepted.Color().idx==viewport_.Color().idx||
               accepted.DepthAttachment().idx==viewport_.DepthAttachment().idx||
               !fate::editor_environment_frame::Read(*renderer,accepted,completed_frame,diagnostic)){
                if(diagnostic.empty())diagnostic="Candidate actual dimensions, distinct attachments or depth/stencil format differs; Project unchanged.";
                return false;
            }
            return true;
        });
    if(!next)return false;
    // The exact same geometry, actors, Recipe and bindings are verified by
    // the core. Retain every value-only form, selection, camera, dock and
    // existing viewport target instead of AdoptPreparedProject's reset.
    // Paused solver/pose owners are explicitly excluded above.
    scene_.reset();
    edit_=std::move(*next);
    scene_=std::move(renderer);
    editable_doors_=std::move(doors);
    rendered_geometry_revision_=edit_.GeometryRevision();
    viewport_.Swap(accepted); // Same completed candidate target, no recreation after CAS.
    environment_revision_frame_accepted_=true;
    // Only rebind borrowed ramp addresses after final Project ownership;
    // don't redo resource allocation or clear the verified selected settings.
    if(const auto* f=edit_.Project().SelectedFidelity())scene_->SetAnimeProfile(&f->ramp);
    else if(edit_.Project().anime_ramp)scene_->SetAnimeProfile(&*edit_.Project().anime_ramp);
    status_="Reviewed visual environment saved after actual native frame/readback acceptance; previous world checkpoints not migrated.";
    return true;
}

void EditorWorkspace::ProcessEnvironmentRevisionAfterFrame(std::uint32_t completed_frame)
{
    // Prepared descriptor and group-draft transactions share the exclusive completed host-frame boundary.
#ifdef FATE_NATIVE_GENERIC_CREATOR_INSPECTION
    if(generic_creator_active_&&generic_creator_){generic_creator_->ProcessScaleReviewAfterFrame(completed_frame);return;}
#endif
    if(static_group_pending_){ProcessStaticGroupAfterFrame(completed_frame);return;}
    if(scene_motion_preview_clear_||scene_motion_preview_request_){ProcessSceneMotionPreviewAfterFrame(completed_frame);return;}
    if(scene_motion_pending_){ProcessSceneMotionAfterFrame(completed_frame);return;}
    if(cel_ramp_action_!=CelRampAction::None){ProcessCelRampAfterFrame(completed_frame);return;}
    if(paired_mood_pending_){ProcessPairedMoodAfterFrame(completed_frame);return;}
    if(!environment_revision_pending_)return;
    auto pending=std::move(*environment_revision_pending_);environment_revision_pending_.reset();
    const auto* context=ImGui::GetCurrentContext();
    if(!environment_revision_modal_||!context||context->WithinFrameScope){
        environment_revision_error_="Environment revision requires an exclusive completed host frame; Project unchanged.";return;
    }
    if(!ApplyEnvironmentRevision(pending.before,pending.after,completed_frame,environment_revision_error_))return;
    if(pending.action==EnvironmentRevisionAction::Apply)
        environment_revision_history_=EnvironmentRevisionHistory{edit_.ProjectFile(),pending.before,pending.after,false};
    else if(environment_revision_history_)
        environment_revision_history_->undone=pending.action==EnvironmentRevisionAction::Undo;
    environment_revision_current_=edit_.CurrentEnvironmentRevision(environment_revision_error_);
    environment_revision_reviewed_.reset();environment_revision_manifest_.fill(0);
    environment_revision_checkpoint_ack_=false;environment_revision_reversal_ack_=false;
}

bool EditorWorkspace::DrawEnvironmentRevision(bool show_button,bool requested)
{
    const auto blocked=EnvironmentRevisionBlockReason();
    ImGui::BeginDisabled(!blocked.empty());
    const bool open=show_button&&ImGui::Button("Replace Reviewed Environment...");
    ImGui::EndDisabled();
    if(show_button&&!blocked.empty()&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s",blocked.c_str());
    if((requested||open)&&blocked.empty()){
        environment_revision_modal_=true;environment_revision_frame_accepted_=false;
        environment_revision_manifest_.fill(0);environment_revision_choices_.clear();
        environment_revision_reviewed_.reset();environment_revision_checkpoint_ack_=false;environment_revision_reversal_ack_=false;environment_revision_error_.clear();
        environment_revision_current_=edit_.CurrentEnvironmentRevision(environment_revision_error_);
        ImGui::OpenPopup("Reviewed Environment Revision");
    }
    if(!environment_revision_modal_)return false;
    if(!ImGui::BeginPopupModal("Reviewed Environment Revision",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        environment_revision_modal_=false;return true;
    }
    ImGui::TextWrapped("Install a distinct already-prepared Project-local SceneAsset revision. Visual appearance only: exact composed collision, indexed geometry, actors, props, Recipe and Fidelity remain.");
    ImGui::TextWrapped("No automatic world-checkpoint migration. Existing checkpoints identify the previous environment digest and may be incompatible. No checkpoint is overwritten, deleted or migrated.");
    if(environment_revision_current_){
        ImGui::TextWrapped("Current environment manifest SHA-256: %s",environment_revision_current_->manifest_sha256.c_str());
        ImGui::TextWrapped("Current environment GLB SHA-256: %s",environment_revision_current_->runtime_sha256.c_str());
        DrawCookedAssetPicker(environment_revision_manifest_,environment_revision_choices_,
            "Project-relative reviewed SceneAsset manifest","Browse environment revisions","Environment Revision Choices",false);
        const auto selected=std::filesystem::u8path(environment_revision_manifest_.data());
        if(environment_revision_reviewed_&&environment_revision_reviewed_->manifest!=selected){
            environment_revision_reviewed_.reset();environment_revision_checkpoint_ack_=false;
        }
        ImGui::BeginDisabled(!blocked.empty()||environment_revision_manifest_[0]=='\0');
        if(ImGui::Button("Review exact environment candidate")){
            environment_revision_checkpoint_ack_=false;
            environment_revision_reviewed_=edit_.ReviewEnvironmentRevision(selected,environment_revision_error_);
        }
        ImGui::EndDisabled();
        if(environment_revision_reviewed_){
            ImGui::TextUnformatted("Verified complete collision and indexed render geometry are unchanged.");
            ImGui::TextWrapped("Reviewed environment manifest SHA-256: %s",environment_revision_reviewed_->manifest_sha256.c_str());
            ImGui::TextWrapped("Reviewed environment GLB SHA-256: %s",environment_revision_reviewed_->runtime_sha256.c_str());
            ImGui::Checkbox("Acknowledge previous checkpoints are not migrated",&environment_revision_checkpoint_ack_);
            ImGui::BeginDisabled(!blocked.empty()||!environment_revision_checkpoint_ack_||environment_revision_pending_);
            if(ImGui::Button("Apply and Save Environment Revision"))
                environment_revision_pending_=PendingEnvironmentRevision{EnvironmentRevisionAction::Apply,
                    *environment_revision_current_,*environment_revision_reviewed_};
            ImGui::EndDisabled();
        }
    }
    ImGui::Separator();
    ImGui::TextDisabled("Environment revision history for this open Project (separate from Recipe Undo/Redo).");
    const bool history=environment_revision_history_&&environment_revision_history_->project==edit_.ProjectFile();
    if(history){
        ImGui::Checkbox("Acknowledge checkpoint incompatibility for revision reversal",&environment_revision_reversal_ack_);
    }
    ImGui::BeginDisabled(!blocked.empty()||!environment_revision_current_||!history||environment_revision_history_->undone||
        !environment_revision_reversal_ack_||environment_revision_pending_);
    if(ImGui::Button("Undo environment revision")){
        const auto& h=*environment_revision_history_;
        environment_revision_pending_=PendingEnvironmentRevision{EnvironmentRevisionAction::Undo,h.after,h.before};
    }
    ImGui::EndDisabled();ImGui::SameLine();
    ImGui::BeginDisabled(!blocked.empty()||!environment_revision_current_||!history||!environment_revision_history_->undone||
        !environment_revision_reversal_ack_||environment_revision_pending_);
    if(ImGui::Button("Redo environment revision")){
        const auto& h=*environment_revision_history_;
        environment_revision_pending_=PendingEnvironmentRevision{EnvironmentRevisionAction::Redo,h.before,h.after};
    }
    ImGui::EndDisabled();
    if(environment_revision_pending_)ImGui::TextUnformatted("Waiting for the completed host frame and actual candidate native readback.");
    if(environment_revision_frame_accepted_&&bgfx::isValid(viewport_.Color())){
        ImGui::TextUnformatted("Current accepted native candidate frame (verified before Save).");
        const float width=240.F,height=width*viewport_.Height()/viewport_.Width();
        const bool flip=bgfx::getCaps()->originBottomLeft;
        ImGui::Image(ImTextureRef(EditorImguiRenderer::TextureId(viewport_.Color(),true)),{width,height},
            {0,flip?1.F:0.F},{1,flip?0.F:1.F});
    }
    if(!blocked.empty())ImGui::TextWrapped("%s",blocked.c_str());
    if(!environment_revision_error_.empty())ImGui::TextWrapped("%s",environment_revision_error_.c_str());
    if(ImGui::Button("Close")||close_requested_){
        close_requested_=false;environment_revision_modal_=false;environment_revision_reviewed_.reset();
        environment_revision_pending_.reset();
        environment_revision_checkpoint_ack_=false;environment_revision_reversal_ack_=false;ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();return true;
}

std::string EditorWorkspace::PairedMoodBlockReason()const
{
    const auto& project=edit_.Project();
    if(!edit_.HasSource()||project.empty_scene||!project.character||!edit_.SavedFidelity()||edit_.IsDirty())
        return "Open a freshly saved ordinary Project with a character, environment and existing Fidelity.";
    if(SavedProjectForkBusy()||environment_revision_modal_||environment_revision_pending_||
       static_group_modal_||static_group_pending_||static_prop_layout_modal_||scene_motion_modal_||scene_motion_pending_||
       scene_motion_preview_renderer_||scene_motion_preview_clear_||scene_motion_preview_request_||
       motion_||motion_preview_springs_||audition_signed_motion_||audition_candidate_motion_||creator_project_||creator_scene_||
       preview_pose_hz_||draft_clip_smear_||draft_clip_hitstop_)
        return "Finish the active preview, review, drag or export; reopen if necessary.";
    if(environment_revision_history_||primary_revision_history_)
        return "Resolve and reopen after the separate model or environment revision history first.";
    if(edit_.SavedFidelity()!=project.SelectedFidelity()||edit_.ActorOutlinePreview()||edit_.ActorKeyLightPreview()||
       edit_.ActorKeySpacePreview()||edit_.FaceKeyPreview()||edit_.SceneKeyLightPreview()||edit_.SceneShadowPreview()||
       edit_.SceneWindPreview()||!edit_.PresentationMoodPreview().empty())
        return "Restore the saved Base Fidelity and resolve all temporary lighting previews first.";
    if(!scene_||rendered_geometry_revision_!=edit_.GeometryRevision()||!viewport_.Width()||!viewport_.Height()||
       !bgfx::isValid(viewport_.Color())||preview_outline_supersample_||viewport_.Samples()!=1||
       !fate::editor_environment_frame::Supports(viewport_.Width(),viewport_.Height()))
        return "Install requires a current supported ordinary 1x viewport; no silent scale fallback.";
    return {};
}

void EditorWorkspace::ProcessPairedMoodAfterFrame(std::uint32_t completed_frame)
{
    paired_mood_pending_=false;
    const auto* context=ImGui::GetCurrentContext();
    if(!paired_mood_modal_||!context||context->WithinFrameScope||!paired_mood_reviewed_||
       !paired_mood_profile_||!paired_mood_ack_){
        paired_mood_error_="Reviewed paired Mood Fidelity requires an exclusive completed host frame.";return;
    }
    if(const auto blocked=PairedMoodBlockReason();!blocked.empty()){paired_mood_error_=blocked;return;}
    try{
        auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
        const auto camera=ObservationCamera();const auto old_pose=scene_->SnapshotCharacterPublishedPose();
        const auto& peers=edit_.Project().additional_actors;
        const std::string peer_id=peers.empty()?std::string{}:peers.front().id;
        const auto old_peer=peer_id.empty()?std::nullopt:scene_->SnapshotAdditionalActorPublishedPose(peer_id);
        SceneViewportTarget accepted;
        std::vector<PairedMoodFrameWitness> witnesses;witnesses.reserve(5);
        auto next=edit_.InstallReviewedPairedMoodFidelity(*paired_mood_reviewed_,paired_mood_error_,
            [&](const NativeProject& candidate,std::string& diagnostic){
                const auto* f=candidate.SelectedFidelity();
                if(!f||f->viewport_samples!=1||f->runtime_supersample){
                    diagnostic="This initial install requires an authored 1x, non-runtime-supersampled Fidelity; no settings are rewritten.";return false;
                }
                if(!PrepareScene(candidate,*renderer,doors)||doors!=editable_doors_){
                    diagnostic="Actual candidate renderer or existing Door inventory refused; Project unchanged.";return false;
                }
                const auto pose=renderer->SnapshotCharacterPublishedPose();
                const auto peer_pose=peer_id.empty()?std::nullopt:renderer->SnapshotAdditionalActorPublishedPose(peer_id);
                if(!old_pose||!pose||*pose!=*old_pose||(!peer_id.empty()&&(!old_peer||!peer_pose||*peer_pose!=*old_peer))){
                    diagnostic="Current primary/peer published pose cannot be retained exactly; Project unchanged.";return false;
                }
                renderer->ApplyFidelity(*f);
                if(!renderer->SetAnimeEnabled(true)||renderer->RuntimeSupersampling()!=f->runtime_supersample){
                    diagnostic="Exact candidate Base Fidelity could not be prepared; Project unchanged.";return false;
                }
                renderer->SetCamera(camera);renderer->SetCharacterFaceLayersEnabled(preview_face_layers_);
                using Pixel=fate::editor_environment_frame::RgbaPixel;
                std::vector<Pixel> base,pixels;
                const auto frame=[&](std::string_view id,std::vector<Pixel>& readback){
                    diagnostic.clear();
                    if(!renderer->ApplyPresentationMood(*f,id)){
                        diagnostic="Actual paired mood application refused: "+std::string(id.empty()?"Base":id);return false;
                    }
                    if(!fate::editor_environment_frame::Submit(*renderer,accepted,viewport_.Width(),viewport_.Height(),completed_frame,diagnostic)||
                       accepted.Width()!=viewport_.Width()||accepted.Height()!=viewport_.Height()||accepted.Samples()!=1||
                       accepted.HasStencil()!=viewport_.HasStencil()||accepted.DepthFormat()!=viewport_.DepthFormat()||
                       !bgfx::isValid(accepted.Framebuffer())||!bgfx::isValid(accepted.DepthAttachment())||
                       accepted.Framebuffer().idx==viewport_.Framebuffer().idx||accepted.Color().idx==viewport_.Color().idx||
                       accepted.DepthAttachment().idx==viewport_.DepthAttachment().idx||
                       !fate::editor_environment_frame::Read(*renderer,accepted,completed_frame,diagnostic,&readback)){
                        if(diagnostic.empty())diagnostic="Actual paired mood view, attachments or readback refused.";
                        return false;
                    }
                    const auto shadow=std::ranges::find(f->scene_moods,id,&NativeSceneMood::id);
                    const auto requested=shadow==f->scene_moods.end()?f->EffectiveSceneShadows():std::optional{shadow->shadows};
                    const bool active=requested&&requested->strength>0.F;
                    if(renderer->SceneShadowsActive()!=active||renderer->ActorShadowActive()!=(active&&requested->actor_cast)||
                       renderer->SnapshotCharacterPublishedPose()!=pose||
                       (!peer_id.empty()&&renderer->SnapshotAdditionalActorPublishedPose(peer_id)!=peer_pose)){
                        diagnostic="Actual shadow admission or same published pose differs for "+std::string(id.empty()?"Base":id);return false;
                    }
                    return true;
                };
                const auto witness=[&](std::string id,const std::vector<Pixel>& p){
                    const auto* begin=reinterpret_cast<const std::uint8_t*>(p.data());
                    const auto digest=picosha2::hash256_hex_string(begin,begin+p.size()*sizeof(Pixel));
                    std::size_t changed=0;
                    for(std::size_t i=0;i<p.size();++i)if(p[i]!=base[i])++changed;
                    witnesses.push_back({std::move(id),digest,changed});
                };
                if(!frame({},base))return false;
                witness("base",base);
                for(const auto& mood:f->actor_moods){
                    if(!frame(mood.id,pixels)||pixels.size()!=base.size())return false;
                    witness(mood.id,pixels);
                }
                // Return to exactly the initial candidate Base at the same
                // camera and primary pose. The retained front is this actual
                // final completed target, not a recreation after publication.
                if(!frame({},pixels)||pixels!=base){
                    if(diagnostic.empty())diagnostic="Actual candidate did not return to exact Base pixels; Project unchanged.";
                    return false;
                }
                return true;
            });
        if(!next)return;
        scene_.reset();edit_=std::move(*next);scene_=std::move(renderer);editable_doors_=std::move(doors);
        rendered_geometry_revision_=edit_.GeometryRevision();viewport_.Swap(accepted);
        // Rebind only the now-owned ramp; selected settings and completed
        // candidate image remain exact. No second submission after CAS.
        scene_->SetAnimeProfile(&edit_.Project().SelectedFidelity()->ramp);
        paired_mood_frames_=std::move(witnesses);paired_mood_accepted_=true;paired_mood_error_.clear();
        paired_mood_reviewed_.reset();paired_mood_profile_.reset();paired_mood_ack_=false;
        status_="Paired Mood Fidelity installed as Project default after actual Base + four mood readbacks.";
    }catch(const std::exception& ex){paired_mood_error_=ex.what();}
}

bool EditorWorkspace::DrawPairedMoodFidelity(bool show_button,bool requested)
{
    const auto blocked=PairedMoodBlockReason();
    ImGui::BeginDisabled(!blocked.empty());
    const bool open=show_button&&ImGui::Button("Install Reviewed Paired Mood Fidelity...");
    ImGui::EndDisabled();
    if(show_button&&!blocked.empty()&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s",blocked.c_str());
    if((requested||open)&&blocked.empty()){
        paired_mood_modal_=true;paired_mood_accepted_=false;paired_mood_ack_=false;paired_mood_pending_=false;
        paired_mood_reviewed_.reset();paired_mood_profile_.reset();paired_mood_frames_.clear();
        paired_mood_path_.fill(0);paired_mood_sha_.fill(0);paired_mood_error_.clear();
        ImGui::OpenPopup("Reviewed Paired Mood Fidelity");
    }
    if(!paired_mood_modal_)return false;
    // Keep the operator's complete review form in the actual host work area.
    // A short input-only popup must not auto-grow below the display once
    // the reviewed channels appear. Small hosts retain normal outer scrolling.
    const auto* main=ImGui::GetMainViewport();
    const ImVec2 size{std::max(1.F,std::min(720.F,main->WorkSize.x-24.F)),
        std::max(1.F,std::min(810.F,main->WorkSize.y-24.F))};
    ImGui::SetNextWindowPos({main->WorkPos.x+main->WorkSize.x*.5F,main->WorkPos.y+main->WorkSize.y*.5F},
        ImGuiCond_Always,{.5F,.5F});
    ImGui::SetNextWindowSize(size,ImGuiCond_Always);
    if(!ImGui::BeginPopupModal("Reviewed Paired Mood Fidelity",nullptr,
        ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize)){
        paired_mood_modal_=false;paired_mood_pending_=false;return true;
    }
    if(!paired_mood_accepted_){
        ImGui::TextWrapped("Select an existing Project-relative v1 Fidelity preset and enter its separately reviewed SHA-256. No import, copying, signing or automatic approval. This appends a new profile, makes it active and saves it as the Project default; the existing profiles and Recipe remain unchanged.");
        ImGui::TextWrapped("Initial scope is ordinary 1x only. The existing paired renderer must accept Base plus all four moods at the same camera and pose, then return to exact Base before the descriptor is saved. No hardware or standalone rendering claim.");
        const bool changed=ImGui::InputText("Project-relative Fidelity preset",paired_mood_path_.data(),paired_mood_path_.size());
        const bool changed_sha=ImGui::InputText("Reviewed preset SHA-256",paired_mood_sha_.data(),paired_mood_sha_.size());
        if(changed||changed_sha){paired_mood_reviewed_.reset();paired_mood_profile_.reset();paired_mood_ack_=false;paired_mood_error_.clear();}
        ImGui::BeginDisabled(!blocked.empty()||!paired_mood_path_[0]||std::strlen(paired_mood_sha_.data())!=64||paired_mood_pending_);
        if(ImGui::Button("Review exact paired Mood Fidelity")){
            NativeFidelityProfile profile{};paired_mood_ack_=false;paired_mood_profile_.reset();
            paired_mood_reviewed_=edit_.ReviewPairedMoodFidelity(std::filesystem::u8path(paired_mood_path_.data()),
                paired_mood_sha_.data(),paired_mood_error_,&profile);
            if(paired_mood_reviewed_)paired_mood_profile_=std::move(profile);
        }
        ImGui::EndDisabled();
        if(paired_mood_profile_&&paired_mood_reviewed_){
            const auto& profile=*paired_mood_profile_;
            const auto text=[](const std::filesystem::path& p){const auto u=p.generic_u8string();return std::string(u.begin(),u.end());};
            const auto space=[](ActorKeySpace s){return s==ActorKeySpace::Camera?"camera":s==ActorKeySpace::Actor?"actor":"world";};
            const auto vector=[](const char* label,const std::array<float,3>& v){
                ImGui::Text("%s: %.3f, %.3f, %.3f",label,v[0],v[1],v[2]);
            };
            const auto shadow=[&](const std::optional<NativeSceneShadowStyle>& s){
                if(!s){ImGui::TextUnformatted("Scene shadows: absent");return;}
                ImGui::Text("Scene shadow strength %.3f | softness %.3f texels | actor cast %s",s->strength,s->softness_texels,s->actor_cast?"on":"off");
                vector("Scene shadow tint",s->tint_linear);
            };
            const auto face=[&](const std::optional<NativeFaceKey>& key){
                if(!key){ImGui::TextUnformatted("Separate face key: absent");return;}
                ImGui::Text("Face key space: %s",space(key->space));vector("Face key",key->direction);
                if(key->tint_linear)vector("Face key tint",*key->tint_linear);
            };
            ImGui::Text("New Fidelity ID: %s | %s",profile.id.c_str(),profile.label.c_str());
            ImGui::TextWrapped("Preset SHA-256: %s",paired_mood_reviewed_->preset_sha256.c_str());
            ImGui::TextWrapped("Ramp: %s",text(paired_mood_reviewed_->ramp).c_str());
            ImGui::TextWrapped("Ramp SHA-256: %s",paired_mood_reviewed_->ramp_sha256.c_str());
            ImGui::TextWrapped("Channel values below are rounded to three decimals for display. Review and installation use the exact decoded values and pinned bytes.");
            const auto channel_width=std::max(1.F,std::min(640.F,ImGui::GetContentRegionAvail().x));
            const auto channel_height=std::max(1.F,std::min(300.F,size.y*.40F));
            if(ImGui::BeginChild("Exact reviewed paired channels",{channel_width,channel_height},ImGuiChildFlags_Borders)){
            ImGui::SeparatorText("Base");
            ImGui::Text("Outline %s | Eye %s | Hair %s | Face %s",profile.outlines?"on":"off",profile.eye?"on":"off",profile.hair?"on":"off",profile.face?"on":"off");
            ImGui::Text("Viewport samples %u | Runtime supersample %s",profile.viewport_samples,profile.runtime_supersample?"on":"off");
            vector("World key",profile.SceneKeyLight());ImGui::Text("Actor key space: %s",space(profile.actor_key_space));
            if(const auto key=profile.IndependentActorKeyLight())vector("Actor key",*key);
            if(profile.actor_shadow_tint_linear)vector("Actor shadow tint",*profile.actor_shadow_tint_linear);
            vector("Actor exposure",profile.actor_exposure_linear);face(profile.face_key);shadow(profile.EffectiveSceneShadows());
            ImGui::Text("Outline shadow %.3f px | lit %.3f px",profile.actor_outline.shadow_pixels,profile.actor_outline.lit_pixels);
            vector("Outline ink",profile.actor_outline.linear_ink);
            for(const auto& actor:profile.actor_moods){
                ImGui::SeparatorText(actor.id.c_str());ImGui::TextUnformatted(actor.label.c_str());
                ImGui::Text("Actor key space: %s",space(actor.space));vector("Actor key",actor.key);
                vector("Actor shadow tint",actor.shadow_tint_linear);vector("Actor exposure",actor.exposure_linear);
                face(actor.face_key?actor.face_key:profile.face_key);
                const auto world=std::ranges::find(profile.scene_moods,actor.id,&NativeSceneMood::id);
                if(world!=profile.scene_moods.end()){
                    vector("World key",world->key);vector("World environment tint",world->environment_tint_linear);
                    vector("World sky tint",world->sky_tint_linear);shadow(world->shadows);
                }
            }
            }
            ImGui::EndChild();
            const bool unrenderable=profile.viewport_samples!=1||profile.runtime_supersample;
            if(unrenderable)ImGui::TextWrapped("Unsupported initial install raster mode: no automatic downgrade is allowed.");
            ImGui::Checkbox("Confirm exact paired channels and make this the Project default",&paired_mood_ack_);
            ImGui::BeginDisabled(!blocked.empty()||unrenderable||!paired_mood_ack_||paired_mood_pending_);
            if(ImGui::Button("Install and Save Paired Mood Fidelity"))paired_mood_pending_=true;
            ImGui::EndDisabled();
        }
        if(paired_mood_pending_)ImGui::TextUnformatted("Waiting for actual completed native candidate frames before Save.");
        if(!blocked.empty())ImGui::TextWrapped("%s",blocked.c_str());
        if(!paired_mood_error_.empty())ImGui::TextWrapped("%s",paired_mood_error_.c_str());
    }else{
        ImGui::TextUnformatted("Actual Base + four paired mood readbacks accepted. Exact Base restored and saved.");
        for(const auto& row:paired_mood_frames_)
            ImGui::Text("%s | %zu changed pixels from Base",row.id.c_str(),row.changed_pixels);
        ImGui::TextWrapped("Use the existing Emotion preview selector to switch among these moods. The saved preset starts at Base.");
        if(bgfx::isValid(viewport_.Color())){
            const float width=240.F,height=width*viewport_.Height()/viewport_.Width();
            const bool flip=bgfx::getCaps()->originBottomLeft;
            ImGui::Image(ImTextureRef(EditorImguiRenderer::TextureId(viewport_.Color(),true)),{width,height},
                {0,flip?1.F:0.F},{1,flip?0.F:1.F});
        }
    }
    if(ImGui::Button("Close")||close_requested_){
        close_requested_=false;paired_mood_modal_=paired_mood_pending_=paired_mood_ack_=false;
        paired_mood_reviewed_.reset();paired_mood_profile_.reset();ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();return true;
}

std::string EditorWorkspace::CelRampBlockReason()const
{
    // Reuse the existing ordinary completed-viewport and transient editor
    // busy checks. This operator alone may own the modal while processing.
    if(paired_mood_modal_||paired_mood_pending_)return "Close the paired Mood operation.";
    return PairedMoodBlockReason();
}
void EditorWorkspace::ClearCelRamp()
{
    // The ordinary SceneRenderer is never left borrowing a candidate.
    // Only call after the host completed the ImGui frame referencing the
    // private target, or during a separate already-safe Project adoption.
    cel_ramp_modal_=cel_ramp_preview_current_=cel_ramp_saved_=false;
    cel_ramp_action_=CelRampAction::None;
    cel_ramp_profile_.reset();cel_ramp_rows_.clear();cel_ramp_pixels_.clear();
    SceneViewportTarget retired;cel_ramp_target_.Swap(retired);
    cel_ramp_changed_=0;cel_ramp_error_.clear();
}
void EditorWorkspace::ProcessCelRampAfterFrame(std::uint32_t completed_frame)
{
    const auto action=cel_ramp_action_;cel_ramp_action_=CelRampAction::None;
    if(action==CelRampAction::Cancel){ClearCelRamp();return;}
    const auto* context=ImGui::GetCurrentContext();
    if(!cel_ramp_modal_||!context||context->WithinFrameScope||cel_ramp_selected_>=cel_ramp_rows_.size()){
        cel_ramp_preview_current_=false;cel_ramp_error_="Cel Ramp requires an exclusive completed ordinary host frame.";return;
    }
    if(const auto blocked=CelRampBlockReason();!blocked.empty()){cel_ramp_preview_current_=false;cel_ramp_error_=blocked;return;}
    const auto* old=edit_.Project().SelectedFidelity();
    const auto& row=cel_ramp_rows_[cel_ramp_selected_];
    if(!old){cel_ramp_preview_current_=false;return;}
    try{
        using Pixel=fate::editor_environment_frame::RgbaPixel;
        const auto w=viewport_.Width(),h=viewport_.Height();
        const auto camera=ObservationCamera();
        const auto pose=scene_->SnapshotCharacterPublishedPose();
        const auto& peers=edit_.Project().additional_actors;
        const std::string peer=peers.empty()?std::string{}:peers.front().id;
        const auto peer_pose=peer.empty()?std::nullopt:scene_->SnapshotAdditionalActorPublishedPose(peer);
        if(!pose||(!peer.empty()&&!peer_pose)){cel_ramp_error_="Actual ordinary actor pose unavailable.";cel_ramp_preview_current_=false;return;}
        const auto same_camera=[](const CameraPlacement& a,const CameraPlacement& b){
            return a.eye==b.eye&&a.target==b.target&&a.follow==b.follow&&a.stereo.has_value()==b.stereo.has_value()&&
                (!a.stereo||(a.stereo->horizontal_shift_tangent==b.stereo->horizontal_shift_tangent&&
                    a.stereo->vertical_fov_degrees==b.stereo->vertical_fov_degrees&&a.stereo->observer_eye==b.stereo->observer_eye));
        };
        const auto matched_pose=[&](const SceneRenderer& renderer){
            return renderer.SnapshotCharacterPublishedPose()==pose&&
                (peer.empty()||renderer.SnapshotAdditionalActorPublishedPose(peer)==peer_pose);
        };
        if(!same_camera(scene_->CurrentCamera(),camera)||!matched_pose(*scene_)){
            cel_ramp_preview_current_=false;cel_ramp_error_="Actual ordinary camera or published pose differs.";return;
        }
        const auto recheck_source=[&](){
            const auto fresh=edit_.ReviewCelRampTargets(cel_ramp_error_);
            if(!cel_ramp_error_.empty())return false;
            const auto match=std::ranges::any_of(fresh,[&](const auto& r){
                return r.semantic==row.semantic&&r.region==row.region&&r.preset_sha256==row.preset_sha256&&
                    r.ramp_sha256==row.ramp_sha256&&r.project_sha256==row.project_sha256&&
                    r.source_closure_sha256==row.source_closure_sha256&&r.material_slots==row.material_slots&&
                    r.original.count==row.original.count&&r.original.antialias==row.original.antialias&&
                    r.original.colors==row.original.colors&&r.original.stops==row.original.stops;
            });
            if(!match)cel_ramp_error_="Saved Cel Ramp source or exact used material review is stale; reopen.";
            return match;
        };
        const auto capture=[&](SceneRenderer& renderer,SceneViewportTarget& target,std::vector<Pixel>& pixels,std::string& error){
            if(!same_camera(renderer.CurrentCamera(),camera)||!matched_pose(renderer)){
                error="Actual Cel Ramp pre-submission camera or published pose differs.";return false;
            }
            if(!fate::editor_environment_frame::Submit(renderer,target,w,h,completed_frame,error)||
               target.Width()!=w||target.Height()!=h||target.Samples()!=1||
               target.HasStencil()!=viewport_.HasStencil()||target.DepthFormat()!=viewport_.DepthFormat()||
               !bgfx::isValid(target.Framebuffer())||!bgfx::isValid(target.DepthAttachment())||
               target.Framebuffer().idx==viewport_.Framebuffer().idx||target.Color().idx==viewport_.Color().idx||
               target.DepthAttachment().idx==viewport_.DepthAttachment().idx||
               !fate::editor_environment_frame::Read(renderer,target,completed_frame,error,&pixels)||
               !matched_pose(renderer)||!same_camera(renderer.CurrentCamera(),camera)){
                if(error.empty())error="Actual Cel Ramp candidate attachments or exact actor pose unavailable.";
                return false;
            }
            return true;
        };
        if(action==CelRampAction::Preview){
            cel_ramp_preview_current_=false;
            // Pure Preview is not disk authority. Re-derive the complete
            // local source token immediately before actual candidate work.
            if(!recheck_source())return;
            auto proposed=edit_.PreviewCelRamp(row,cel_ramp_draft_,cel_ramp_error_);
            if(!proposed)return;
            std::vector<Pixel> base,pixels;SceneViewportTarget target;
            // Read the retained ordinary front without drawing into it.
            if(!fate::editor_environment_frame::Read(*scene_,viewport_,completed_frame,cel_ramp_error_,&base))return;
            // Stable candidate owner for this complete private GPU epoch.
            // The old ordinary profile is restored before either optional
            // source owner or target can be replaced/destroyed.
            {
                struct Restore{SceneRenderer& scene;const AnimeRampProfile& old;~Restore(){scene.SetAnimeProfile(&old);}} restore{*scene_,old->ramp};
                scene_->SetAnimeProfile(&*proposed);
                if(!capture(*scene_,target,pixels,cel_ramp_error_))return;
            }
            if(base.size()!=pixels.size()){cel_ramp_error_="Cel Ramp actual prior/candidate raster sizes differ.";return;}
            std::size_t changed=0;
            for(std::size_t i=0;i<pixels.size();++i){
                if(base[i][3]!=pixels[i][3]){cel_ramp_error_="Cel Ramp changed actual alpha; prior retained.";return;}
                if(base[i]!=pixels[i])++changed;
            }
            if(changed<16){cel_ramp_error_="No visible Cel Ramp change of at least 16 pixels at this camera; prior retained.";return;}
            // Do not promote a completed image if its exact source was
            // changed during the GPU epoch. Keep the previous preview/front.
            if(!recheck_source())return;
            cel_ramp_target_.Swap(target);cel_ramp_profile_=std::move(proposed);
            cel_ramp_pixels_=std::move(pixels);cel_ramp_changed_=changed;
            cel_ramp_preview_current_=true;cel_ramp_error_.clear();return;
        }
        if(action!=CelRampAction::Save||!cel_ramp_preview_current_||!cel_ramp_profile_||
            !bgfx::isValid(cel_ramp_target_.Color())||cel_ramp_pixels_.empty()){
            cel_ramp_error_="Preview the exact visible current Ramp before saving.";return;
        }
        auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
        SceneViewportTarget accepted;
        auto next=edit_.SaveCelRamp(row,cel_ramp_draft_,cel_ramp_id_.data(),cel_ramp_label_.data(),cel_ramp_error_,
            [&](const NativeProject& candidate,std::string& diagnostic){
                const auto* f=candidate.SelectedFidelity();
                if(!f){diagnostic="Saved candidate Fidelity unavailable.";return false;}
                if(!PrepareScene(candidate,*renderer,doors)){
                    diagnostic="Actual candidate renderer initialization or GPU resource acquisition refused; ordinary front retained.";return false;
                }
                if(doors!=editable_doors_||!matched_pose(*renderer)){
                    diagnostic="Actual saved candidate Door inventory or published actor pose differs; ordinary front retained.";return false;
                }
                // The candidate Project belongs to the transactional core.
                // Restore to a retained local profile on every callback
                // exit, even if the core later rejects the descriptor CAS.
                struct Restore{SceneRenderer& renderer;const AnimeRampProfile& retained;~Restore(){renderer.SetAnimeProfile(&retained);}} restore{*renderer,*cel_ramp_profile_};
                renderer->ApplyFidelity(*f);
                if(!renderer->SetAnimeEnabled(true)||renderer->RuntimeSupersampling()||
                   renderer->SceneShadowsActive()!=scene_->SceneShadowsActive()||
                   renderer->ActorShadowActive()!=scene_->ActorShadowActive()){
                    diagnostic="Exact saved Base capability refused; ordinary front retained.";return false;
                }
                renderer->SetCamera(camera);renderer->SetCharacterFaceLayersEnabled(preview_face_layers_);
                std::vector<Pixel> pixels;
                if(!capture(*renderer,accepted,pixels,diagnostic)||pixels!=cel_ramp_pixels_){
                    if(diagnostic.empty())diagnostic="Actual saved candidate does not reproduce the visible preview; ordinary front retained.";
                    return false;
                }
                return true;
            });
        if(!next)return;
        scene_.reset();edit_=std::move(*next);scene_=std::move(renderer);editable_doors_=std::move(doors);
        rendered_geometry_revision_=edit_.GeometryRevision();viewport_.Swap(accepted);
        scene_->SetAnimeProfile(&edit_.Project().SelectedFidelity()->ramp);
        cel_ramp_saved_=true;cel_ramp_preview_current_=false;
        cel_ramp_profile_.reset();cel_ramp_pixels_.clear();
        SceneViewportTarget retired;cel_ramp_target_.Swap(retired);
        cel_ramp_error_.clear();status_="New local Cel Ramp saved as Project default; exact visible preview reproduced.";
    }catch(const std::exception& e){cel_ramp_error_=e.what();cel_ramp_preview_current_=false;}
}
bool EditorWorkspace::DrawCelRamp(bool show_button,bool requested)
{
    const auto blocked=CelRampBlockReason();
    ImGui::BeginDisabled(!blocked.empty());
    const bool open=show_button&&ImGui::Button("Author Cel Ramp...");
    ImGui::EndDisabled();
    if(show_button&&!blocked.empty()&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))ImGui::SetTooltip("%s",blocked.c_str());
    if((open||requested)&&blocked.empty()){
        cel_ramp_rows_=edit_.ReviewCelRampTargets(cel_ramp_error_);
        cel_ramp_modal_=true;cel_ramp_selected_=0;cel_ramp_saved_=cel_ramp_preview_current_=false;
        cel_ramp_id_.fill(0);cel_ramp_label_.fill(0);
        if(!cel_ramp_rows_.empty())cel_ramp_draft_=cel_ramp_rows_.front().original;
        ImGui::OpenPopup("Native Cel Ramp Authoring");
    }
    if(!cel_ramp_modal_)return false;
    const auto* main=ImGui::GetMainViewport();
    const ImVec2 size{std::max(1.F,std::min(1000.F,main->WorkSize.x-24.F)),std::max(1.F,std::min(800.F,main->WorkSize.y-24.F))};
    ImGui::SetNextWindowPos({main->WorkPos.x+main->WorkSize.x*.5F,main->WorkPos.y+main->WorkSize.y*.5F},ImGuiCond_Always,{.5F,.5F});
    ImGui::SetNextWindowSize(size,ImGuiCond_Always);
    if(!ImGui::BeginPopupModal("Native Cel Ramp Authoring",nullptr,ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize)){
        cel_ramp_action_=CelRampAction::Cancel;return true;
    }
    if(!cel_ramp_saved_){
        ImGui::TextWrapped("Local unsigned derivative. Edit one existing used actor material region in the saved Base; the original preset, geometry and Recipe stay unchanged.");
        if(cel_ramp_rows_.empty())ImGui::TextWrapped("No supported existing exact Skin, Hair or Eye Ramp override is used by this Project.");
        else{
            const auto label=[](const auto& r){return r.semantic+" / "+(r.region.empty()?std::string("Default region"):r.region);};
            if(ImGui::BeginCombo("Material region",label(cel_ramp_rows_[cel_ramp_selected_]).c_str())){
                for(std::size_t k=0;k<cel_ramp_rows_.size();++k)
                    if(ImGui::Selectable(label(cel_ramp_rows_[k]).c_str(),k==cel_ramp_selected_)){
                        cel_ramp_selected_=k;cel_ramp_draft_=cel_ramp_rows_[k].original;cel_ramp_preview_current_=false;
                    }
                ImGui::EndCombo();
            }
            for(const auto& slot:cel_ramp_rows_[cel_ramp_selected_].material_slots)ImGui::TextUnformatted(slot.c_str());
            bool changed=false;
            if(ImGui::BeginChild("Cel band controls",{size.x*.53F,320.F},ImGuiChildFlags_Borders)){
                const int previous=cel_ramp_draft_.count;
                if(ImGui::InputInt("Band count",&cel_ramp_draft_.count)){
                    changed=true;
                    const int now=cel_ramp_draft_.count;
                    if(now>previous&&now>=1&&now<=8&&previous>=1&&previous<=8){
                        for(int i=previous;i<now;++i)cel_ramp_draft_.colors[i]=cel_ramp_draft_.colors[previous-1];
                        // New band count uses explicitly displayed evenly
                        // spaced starting transitions; artist can edit them.
                        for(int i=0;i<now-1;++i)cel_ramp_draft_.stops[i]={float(i+1)/now,.012F,0,0};
                    }
                }
                changed|=ImGui::Checkbox("Antialias transitions",&cel_ramp_draft_.antialias);
                for(int i=0;i<std::clamp(cel_ramp_draft_.count,0,8);++i){
                    const auto prefix="Band "+std::to_string(i+1);
                    const auto& c=cel_ramp_draft_.colors[i];
                    const auto display=[](float x){if(!std::isfinite(x))return 0.F;x=std::clamp(x,0.F,1.F);return x<=.0031308F?12.92F*x:1.055F*std::pow(x,1.F/2.4F)-.055F;};
                    ImGui::ColorButton((prefix+" swatch").c_str(),{display(c[0]),display(c[1]),display(c[2]),1.F},ImGuiColorEditFlags_NoTooltip,{32,18});
                    ImGui::SameLine();ImGui::TextUnformatted(prefix.c_str());
                    for(int channel=0;channel<3;++channel){
                        const auto field=prefix+" "+std::string(1,"RGB"[channel]);
                        changed|=ImGui::InputFloat(field.c_str(),&cel_ramp_draft_.colors[i][channel],0.F,0.F,"%.4f");
                    }
                    if(i+1<cel_ramp_draft_.count){
                        changed|=ImGui::InputFloat((prefix+" transition").c_str(),&cel_ramp_draft_.stops[i][0],0.F,0.F,"%.4f");
                        changed|=ImGui::InputFloat((prefix+" softness").c_str(),&cel_ramp_draft_.stops[i][1],0.F,0.F,"%.4f");
                    }
                }
            }
            ImGui::EndChild();
            ImGui::SameLine();
            if(ImGui::BeginChild("Cel native preview",{0,320.F},ImGuiChildFlags_Borders)){
                const auto& target=bgfx::isValid(cel_ramp_target_.Color())?cel_ramp_target_:viewport_;
                if(bgfx::isValid(target.Color())&&target.Width()&&target.Height()){
                    const float width=std::max(1.F,ImGui::GetContentRegionAvail().x);
                    const bool flip=bgfx::getCaps()->originBottomLeft;
                    ImGui::Image(ImTextureRef(EditorImguiRenderer::TextureId(target.Color(),true)),
                        {width,width*target.Height()/target.Width()},{0,flip?1.F:0.F},{1,flip?0.F:1.F});
                }
                if(cel_ramp_preview_current_)ImGui::Text("%zu actual changed pixels; alpha exact",cel_ramp_changed_);
                else ImGui::TextWrapped("Retained image only; preview the current draft before Save.");
            }
            ImGui::EndChild();
            if(changed)cel_ramp_preview_current_=false;
            if(ImGui::Button("Reset draft")){cel_ramp_draft_=cel_ramp_rows_[cel_ramp_selected_].original;cel_ramp_preview_current_=false;}
            ImGui::SameLine();
            ImGui::BeginDisabled(!blocked.empty()||cel_ramp_action_!=CelRampAction::None);
            if(ImGui::Button("Preview Ramp"))cel_ramp_action_=CelRampAction::Preview;
            ImGui::EndDisabled();
            ImGui::InputText("New local preset ID",cel_ramp_id_.data(),cel_ramp_id_.size());
            ImGui::InputText("New local preset label",cel_ramp_label_.data(),cel_ramp_label_.size());
            ImGui::BeginDisabled(!cel_ramp_preview_current_||!cel_ramp_id_[0]||!cel_ramp_label_[0]||!blocked.empty()||cel_ramp_action_!=CelRampAction::None);
            if(ImGui::Button("Save New Cel Ramp"))cel_ramp_action_=CelRampAction::Save;
            ImGui::EndDisabled();
        }
        if(!cel_ramp_error_.empty())ImGui::TextWrapped("%s",cel_ramp_error_.c_str());
        if(ImGui::Button("Cancel")||close_requested_){close_requested_=false;cel_ramp_action_=CelRampAction::Cancel;ImGui::CloseCurrentPopup();}
    }else{
        ImGui::TextWrapped("New local preset saved. Actual visible Base reproduced; prior preset and Recipe unchanged.");
        if(ImGui::Button("Close")||close_requested_){close_requested_=false;cel_ramp_action_=CelRampAction::Cancel;ImGui::CloseCurrentPopup();}
    }
    ImGui::EndPopup();return true;
}

bool EditorWorkspace::SavedProjectForkBusy() const
{
    return local_draft_check_busy_||static_inspection_busy_||static_inspection_modal_||drag_.has_value()||export_.Running()||play_||close_requested_||discard_||
           creator_open_||generic_creator_active_||motion_audition_.has_value()||
           motion_audition_popup_open_||preview_playing_||(orbit_&&orbit_->grabbed_panel.has_value());
}

bool EditorWorkspace::DrawSavedProjectFork(bool show_button,bool requested)
{
    // Creation-only: do not replace, reset, reload or mutate the active
    // workspace, even on a successful fork. Its private panel drafts remain.
    const auto blocked=SavedProjectForkBlockReason(edit_,SavedProjectForkBusy());
    const bool available=blocked.empty();
    ImGui::BeginDisabled(!available);
    const bool pressed=show_button&&ImGui::Button("Fork Saved Project Revision...");
    ImGui::EndDisabled();
    if(show_button&&!available&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s",blocked.c_str());
    const auto fill=[&](const std::filesystem::path& path){
        const auto bytes=path.u8string();
        if(bytes.size()>=fork_project_directory_.size()){fork_project_error_="Path is too long.";return;}
        fork_project_directory_.fill(0);std::ranges::copy(bytes,fork_project_directory_.begin());
    };
    const auto suggested=[&](const std::filesystem::path& parent){
        auto name=edit_.ProjectFolder().filename();name+=".fork";return parent/name;
    };
    if(available&&(pressed||requested)){
        fork_project_directory_.fill(0);fork_project_error_.clear();fork_project_created_.clear();
        fork_project_acknowledged_=false;fork_project_include_hair_=false;fork_project_hair_review_.reset();
        fork_project_browser_={};fork_project_browse_selection_.clear();
        fill(suggested(edit_.ProjectFolder().parent_path()));
        ImGui::OpenPopup("Fork Saved Project Revision");
    }
    if(!ImGui::BeginPopupModal("Fork Saved Project Revision",nullptr,ImGuiWindowFlags_AlwaysAutoResize))return false;
    ImGui::TextWrapped("Create an independent editable copy of the saved bound Project revision in a new sibling folder. Save and reopen the source before forking. The original project stays open.");
    ImGui::TextWrapped("By default only the saved bound dependencies are considered; an editor catalog requires separate explicit inclusion and review. Unbound assets, local drafts, selections and Undo history are not copied. This is not a whole-folder backup or a standalone game export.");
    if(!fork_project_created_.empty()){
        ImGui::Separator();
        ImGui::TextWrapped("Verified editable fork created. Original workspace and local drafts remain open. After resolving any drafts, use File > Open Project with this exact Project descriptor path.");
        ImGui::TextWrapped("%s",fork_project_created_.c_str());
        if(ImGui::Button("Copy new Project path"))ImGui::SetClipboardText(fork_project_created_.c_str());
        ImGui::SameLine();if(ImGui::Button("Close"))ImGui::CloseCurrentPopup();
        ImGui::EndPopup();return true;
    }
    ImGui::SetNextItemWidth(510.F);
    ImGui::InputText("New sibling folder",fork_project_directory_.data(),fork_project_directory_.size());
    if(ImGui::CollapsingHeader("Browse parent folders")){
        if(fork_project_browser_.directory.empty()&&edit_.HasSource())
            ReadImportDirectory(fork_project_browser_,edit_.ProjectFolder().parent_path(),false,true);
        if(const auto selected=DrawImportDirectory(fork_project_browser_,fork_project_browse_selection_,false,true))
            fork_project_browse_selection_=*selected;
        ImGui::TextWrapped("The selected parent must be the source Project's existing parent. Choose it and edit the proposed new folder name above.");
        ImGui::BeginDisabled(fork_project_browser_.directory.empty());
        if(ImGui::Button("Use browsed parent"))fill(suggested(fork_project_browser_.directory));
        ImGui::EndDisabled();
    }
    ImGui::BeginDisabled(!available);
    if(ImGui::Checkbox("Include reviewed hair catalog##ForkHairCatalog",&fork_project_include_hair_)){
        // Explicit scope change revokes any prior review and acknowledgement.
        fork_project_hair_review_.reset();fork_project_acknowledged_=false;fork_project_error_.clear();
    }
    ImGui::EndDisabled();
    if(fork_project_include_hair_){
        ImGui::TextWrapped("Optional: include the saved original direct hair catalog and every actual reviewed member dependency, including inactive variants. Other editor catalogs and unbound assets are excluded; unsupported catalog combinations are refused. Review does not change this Project, select hair or sign assets.");
        ImGui::BeginDisabled(!available);
        if(ImGui::Button("Review complete hair catalog")){
            fork_project_acknowledged_=false;fork_project_hair_review_.reset();
            try {
                fork_project_hair_review_=ReviewSavedHairCatalogForFork(edit_,fork_project_include_hair_,
                    SavedProjectForkBusy(),fork_project_error_);
            }catch(const std::exception& e){fork_project_error_=e.what();}
        }
        ImGui::EndDisabled();
        if(fork_project_hair_review_){
            const auto& r=*fork_project_hair_review_;
            ImGui::Text("Verified hair members: %zu; complete bound + catalog files: %zu",r.members.size(),r.dependencies.size());
            ImGui::TextWrapped("Exact review: %s",r.review_sha256.c_str());
            ImGui::TextWrapped("Creation will independently rederive this exact complete review. Changes require a new explicit review.");
        }else ImGui::TextWrapped("Review required before creation with this optional catalog.");
    }else ImGui::TextWrapped("Bound-only scope: no editor-only catalog or unbound asset library is copied.");
    ImGui::Checkbox(fork_project_include_hair_?
        "I understand saved bound assets and this exact reviewed hair catalog are copied; local drafts stay in the original.##ForkScopeAcknowledgement":
        "I understand only saved bound assets are copied; current local drafts stay in the original.##ForkScopeAcknowledgement",
        &fork_project_acknowledged_);
    if(!blocked.empty())ImGui::TextWrapped("%s",blocked.c_str());
    ImGui::BeginDisabled(!available||!fork_project_acknowledged_||!fork_project_directory_[0]||
                         (fork_project_include_hair_&&!fork_project_hair_review_));
    if(ImGui::Button("Create verified fork")){
        try {
            const auto destination=std::filesystem::u8path(fork_project_directory_.data());
            auto next=fork_project_include_hair_?
                PrepareSavedProjectForkWithReviewedHairCatalog(edit_,destination,true,fork_project_acknowledged_,
                    SavedProjectForkBusy(),fork_project_hair_review_?&*fork_project_hair_review_:nullptr,fork_project_error_):
                PrepareSavedProjectFork(edit_,destination,fork_project_acknowledged_,SavedProjectForkBusy(),fork_project_error_);
            if(next){
                const auto bytes=next->ProjectFile().u8string();
                fork_project_created_=std::string(bytes.begin(),bytes.end());
                fork_project_error_.clear();
                // Destroy the independently verified, unopened destination
                // session. Opening it in the editor is a later explicit choice.
            }else if(fork_project_include_hair_){
                // Any refusal (including a retained published partial outcome)
                // requires explicit re-review before another attempt.
                fork_project_hair_review_.reset();fork_project_acknowledged_=false;
            }
        }catch(const std::exception& e){
            fork_project_error_=e.what();
            if(fork_project_include_hair_){fork_project_hair_review_.reset();fork_project_acknowledged_=false;}
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();
    if(!fork_project_error_.empty())ImGui::TextWrapped("%s",fork_project_error_.c_str());
    ImGui::EndPopup();return true;
}

#ifdef FATE_NATIVE_EDITOR_BOUNDED_ACTOR_DRAFT
bool EditorWorkspace::DrawBoundedActorDraft(bool show_button,bool create_requested,bool edit_requested)
{
    const bool busy=SavedProjectForkBusy();
    const auto create_blocked=BoundedActorDraftBlockReason(edit_,busy);
    const bool create_available=create_blocked.empty();
    ImGui::BeginDisabled(!create_available);
    const bool pressed=show_button&&ImGui::Button("Create Bounded Actor Project Draft...");
    ImGui::EndDisabled();
    if(show_button&&!create_available&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s",create_blocked.c_str());
    if(show_button&&ImGui::GetItemRectMax().x+290.F<=ImGui::GetWindowPos().x+ImGui::GetWindowContentRegionMax().x)ImGui::SameLine();
    ImGui::BeginDisabled(busy);
    const bool edit_pressed=show_button&&ImGui::Button("Edit Unreviewed Bounded Actor Draft...");
    ImGui::EndDisabled();
    const bool start_edit=!busy&&(edit_pressed||edit_requested);
    const bool start_create=create_available&&(pressed||create_requested);
    if(start_edit||start_create){
        bounded_draft_edit_mode_=start_edit;bounded_draft_source_path_.fill(0);bounded_draft_session_.reset();
        bounded_draft_directory_.fill(0);bounded_draft_peers_.clear();bounded_draft_sole_choices_.clear();
        bounded_draft_error_.clear();bounded_draft_sole_error_.clear();bounded_draft_acknowledged_=false;
        bounded_draft_created_.reset();
        local_draft_check_status_.clear();local_draft_window_status_.clear();
        if(!start_edit){
            auto name=edit_.ProjectFolder().filename();name+=".bounded-draft";
            const auto destination=(edit_.ProjectFolder().parent_path()/name).u8string();
            if(destination.size()<bounded_draft_directory_.size())
                std::ranges::copy(destination,bounded_draft_directory_.begin());
            else bounded_draft_error_="Suggested sibling path is too long. Enter a fresh absolute sibling path.";
        }
        ImGui::OpenPopup(start_edit?"Edit Unreviewed Bounded Actor Draft":"Create Bounded Actor Project Draft");
    }
    const bool editing=bounded_draft_edit_mode_;
    const bool available=editing?!busy:create_available;
    const std::string blocked=editing?(busy?"Finish the active editor operation before editing a draft.":""):create_blocked;
    if(!ImGui::BeginPopupModal(editing?"Edit Unreviewed Bounded Actor Draft":"Create Bounded Actor Project Draft",nullptr,ImGuiWindowFlags_AlwaysAutoResize))return false;
    ImGui::TextWrapped(editing?
        "Edit a local UNREVIEWED bounded Project v2 draft and save a new independent sibling revision. The primary, scene and signed source templates remain fixed; only routed peer rows may change. The ordinary editor stays open. No signing, review or launch.":
        "Create a separate UNREVIEWED Project v2 candidate from this saved bound V1 player and up to three routed copies of its existing cooked asset. This does not assign different assets, change the open Project, sign, review, or launch it.");
    if(editing&&!bounded_draft_session_){
        ImGui::SetNextItemWidth(540.F);
        if(ImGui::InputText("Local unreviewed draft descriptor",bounded_draft_source_path_.data(),bounded_draft_source_path_.size()))
            bounded_draft_error_.clear();
        ImGui::TextWrapped("Select the existing local bounded.draft.project.json. Opening checks its exact dependency closure without granting external review or ordinary Project admission.");
        ImGui::BeginDisabled(!available||!bounded_draft_source_path_[0]);
        if(ImGui::Button("Open unreviewed draft for editing")){
            try{
                const auto path=std::filesystem::u8path(bounded_draft_source_path_.data());
                auto session=NativeBoundedActorDraftSession::Open(path,bounded_draft_error_);
                if(session){
                    // Prepare all local form rows before publishing the UI
                    // state; the active V1 session is never replaced.
                    std::vector<BoundedDraftPeerForm> rows;
                    for(const auto& e:session->Rows()){
                        if(e.id.size()>=BoundedDraftPeerForm{}.id.size())throw std::runtime_error("Draft peer ID exceeds editor capacity.");
                        BoundedDraftPeerForm row;
                        std::ranges::copy(e.id,row.id.begin());
                        row.template_id=e.template_id;row.start=e.start;row.goal=e.goal;
                        row.sole=e.support_sole_material;
                        row.start_confirmed=row.goal_confirmed=row.template_confirmed=true;
                        rows.push_back(std::move(row));
                    }
                    const auto folder=session->ProjectFile().parent_path();
                    auto name=folder.filename();name+=".revision";
                    const auto destination=(folder.parent_path()/name).u8string();
                    if(destination.size()>=bounded_draft_directory_.size())throw std::runtime_error("Suggested sibling path is too long.");
                    bounded_draft_directory_.fill(0);std::ranges::copy(destination,bounded_draft_directory_.begin());
                    bounded_draft_peers_=std::move(rows);bounded_draft_session_=std::move(*session);
                    bounded_draft_acknowledged_=false;bounded_draft_error_.clear();
                }
            }catch(const std::exception& e){bounded_draft_error_=e.what();}
        }
        ImGui::EndDisabled();
        ImGui::SameLine();if(ImGui::Button("Cancel draft"))ImGui::CloseCurrentPopup();
        if(!bounded_draft_error_.empty())ImGui::TextWrapped("%s",bounded_draft_error_.c_str());
        ImGui::EndPopup();return true;
    }
    if(bounded_draft_created_){
        const auto& d=*bounded_draft_created_;
        const auto bytes=d.project.u8string();const std::string path(bytes.begin(),bytes.end());
        ImGui::Separator();
        ImGui::TextWrapped("UNREVIEWED draft created and validated as a candidate. Separate external review is still required; no Play or production admission.");
        ImGui::TextWrapped("Candidate descriptor: %s",path.c_str());
        ImGui::TextWrapped("UNREVIEWED candidate content SHA256: %s",d.candidate_sha256.c_str());
        ImGui::TextWrapped(d.source_is_v1?"Saved source V1 SHA256: %s":"UNREVIEWED source draft content SHA256: %s",d.source_sha256.c_str());
        ImGui::Text("Actors: %zu; exact bound dependency files: %zu",d.actor_ids.size(),d.dependency_count);
        if(ImGui::Button("Copy candidate path"))ImGui::SetClipboardText(path.c_str());
        ImGui::SameLine();
        if(ImGui::Button("Copy unreviewed fingerprint"))ImGui::SetClipboardText(d.candidate_sha256.c_str());
#ifdef FATE_NATIVE_EDITOR_LOCAL_DRAFT_CHECK
        ImGui::TextWrapped("Optional finite offscreen check of this exact saved fingerprint. No preview window, review, signing or Play.");
        ImGui::BeginDisabled(local_draft_check_busy_||SavedProjectForkBusy()||edit_.IsDirty());
        if(ImGui::Button("Run Offscreen Local Draft Preview Check")){
            if(!local_draft_check_)local_draft_check_=std::make_shared<EditorLocalDraftPreview>();
            local_draft_check_busy_=local_draft_check_->Start(d.project,d.candidate_sha256,d.actor_ids.size(),local_draft_check_status_);
        }
        ImGui::EndDisabled();
        if(local_draft_check_busy_&&local_draft_check_&&local_draft_check_->Running()&&ImGui::Button("Discard result (wait for orderly shutdown)"))
            local_draft_check_->DiscardResult(local_draft_check_status_);
        if(!local_draft_check_status_.empty())ImGui::TextWrapped("%s",local_draft_check_status_.c_str());
#endif
#ifdef FATE_NATIVE_EDITOR_LOCAL_DRAFT_WINDOW
        ImGui::TextWrapped("Optional independent live local draft window. No review, signing, or Play. The ordinary editor remains occupied until shutdown and reap.");
        ImGui::BeginDisabled(local_draft_check_busy_||SavedProjectForkBusy()||edit_.IsDirty());
        if(ImGui::Button("Open Local Draft Preview Window")){
            if(!local_draft_window_)local_draft_window_=std::make_shared<EditorLocalDraftWindow>();
            local_draft_check_busy_=local_draft_window_->Start(d.project,d.candidate_sha256,d.actor_ids.size(),local_draft_window_status_);
        }
        ImGui::EndDisabled();
        if(local_draft_window_&&local_draft_window_->Running()&&ImGui::Button("Stop local preview window"))
            local_draft_window_->Stop(local_draft_window_status_);
        if(!local_draft_window_status_.empty())ImGui::TextWrapped("%s",local_draft_window_status_.c_str());
#endif
        ImGui::BeginDisabled(local_draft_check_busy_);
        if(ImGui::Button("Close draft")){bounded_draft_created_.reset();bounded_draft_session_.reset();local_draft_check_status_.clear();local_draft_window_status_.clear();ImGui::CloseCurrentPopup();}
        ImGui::EndDisabled();
        ImGui::EndPopup();return true;
    }
    const auto& p=edit_.Project();
    if(editing){
        const auto& session=*bounded_draft_session_;
        const auto bytes=session.ProjectFile().u8string();const std::string path(bytes.begin(),bytes.end());
        ImGui::TextWrapped("Opened local draft: %s",path.c_str());
        ImGui::TextWrapped("UNREVIEWED source draft content SHA256: %s",session.CandidateSha256().c_str());
        ImGui::Text("Source templates: %zu; bound dependency files: %zu",session.Templates().size(),session.DependencyCount());
        ImGui::TextWrapped("The primary still uses its source template. Choose only existing source templates and their inspected sole materials for routed peers; unused template dependencies may be omitted from the new draft.");
    }else if(p.player_spawn){
        ImGui::Text("Saved player world spawn (m): %.3f, %.3f, %.3f",(*p.player_spawn)[0],(*p.player_spawn)[1],(*p.player_spawn)[2]);
        ImGui::Text("Saved player local model offset (m): %.3f, %.3f, %.3f",p.character_position[0],p.character_position[1],p.character_position[2]);
        ImGui::TextWrapped("Shared cooked GLB SHA256: %s",p.character_runtime_sha256.c_str());
        ImGui::TextWrapped("Shared signed material SHA256: %s",p.character_material_sha256.c_str());
    }
    ImGui::SetNextItemWidth(540.F);
    if(ImGui::InputText("New absolute sibling folder",bounded_draft_directory_.data(),bounded_draft_directory_.size()))
        bounded_draft_acknowledged_=false;
    ImGui::TextWrapped("Only a fresh sibling of the source Project folder is allowed. Bound dependencies only; unrelated assets and local editor drafts are not copied. Peer positions are world metres, with heading derived from the route.");
    ImGui::Text("Actor count: %zu (one player + %zu routed peers)",bounded_draft_peers_.size()+1,bounded_draft_peers_.size());
    ImGui::BeginDisabled(!available||bounded_draft_peers_.size()>=3);
    if(ImGui::Button("Add routed peer")){bounded_draft_peers_.emplace_back();bounded_draft_acknowledged_=false;}
    ImGui::EndDisabled();
    if(!editing){
    ImGui::SameLine();
    ImGui::BeginDisabled(!available||bounded_draft_peers_.empty());
    if(ImGui::Button("Inspect saved sole materials")){
        bounded_draft_sole_choices_=InspectBoundedDraftSoleChoices(p,bounded_draft_sole_error_);
        for(auto& row:bounded_draft_peers_)
            if(std::ranges::find(bounded_draft_sole_choices_,row.sole)==bounded_draft_sole_choices_.end())row.sole.clear();
        bounded_draft_acknowledged_=false;
    }
    ImGui::EndDisabled();
    if(!bounded_draft_sole_error_.empty())ImGui::TextWrapped("%s",bounded_draft_sole_error_.c_str());
    else if(!bounded_draft_sole_choices_.empty())ImGui::Text("Inspected signed sole materials: %zu",bounded_draft_sole_choices_.size());
    }
    const auto find_template=[&](std::string_view id)->const NativeBoundedActorDraftTemplate*{
        if(!editing||!bounded_draft_session_)return nullptr;
        const auto& templates=bounded_draft_session_->Templates();
        const auto match=std::ranges::find_if(templates,[&](const auto& t){return t.id==id;});
        return match==templates.end()?nullptr:&*match;
    };
    if(!bounded_draft_peers_.empty()){
        std::optional<std::size_t> remove;
        if(ImGui::BeginChild("Routed peer drafts",{640.F,360.F},ImGuiChildFlags_Borders)){
            for(std::size_t i=0;i<bounded_draft_peers_.size();++i){
                auto& row=bounded_draft_peers_[i];
                ImGui::PushID(static_cast<int>(i));
                ImGui::Separator();ImGui::Text("Routed peer %zu",i+1);
                ImGui::SameLine();if(ImGui::Button("Remove peer"))remove=i;
                ImGui::SetNextItemWidth(300.F);
                if(ImGui::InputTextWithHint("Stable peer ID","lowercase a-z, 0-9, -, _",row.id.data(),row.id.size())){
                    bounded_draft_acknowledged_=false;
                    if(editing)row.start_confirmed=row.goal_confirmed=row.template_confirmed=false;
                }
                if(editing){
                    ImGui::SetNextItemWidth(380.F);
                    if(ImGui::BeginCombo("Existing source template",row.template_id.empty()?"Choose source template":row.template_id.c_str())){
                        for(const auto& choice:bounded_draft_session_->Templates()){
                            if(ImGui::Selectable(choice.id.c_str(),row.template_id==choice.id)&&row.template_id!=choice.id){
                                row.template_id=choice.id;row.sole.clear();
                                row.start_confirmed=row.goal_confirmed=row.template_confirmed=false;
                                bounded_draft_acknowledged_=false;
                            }
                        }
                        ImGui::EndCombo();
                    }
                    if(const auto* templ=find_template(row.template_id)){
                        ImGui::TextWrapped("Template manifest: %s",templ->manifest.c_str());
                        if(ImGui::TreeNode("Exact source template provenance")){
                            ImGui::TextWrapped("Manifest SHA256: %s",templ->manifest_sha256.c_str());
                            ImGui::TextWrapped("GLB SHA256: %s",templ->runtime_sha256.c_str());
                            ImGui::TextWrapped("Material SHA256: %s",templ->material_sha256.c_str());
                            ImGui::TextWrapped("Idle / Move / Air SHA256: %s / %s / %s",templ->motion_sha256[0].c_str(),
                                templ->motion_sha256[1].c_str(),templ->motion_sha256[2].c_str());
                            ImGui::TreePop();
                        }
                    }
                }
                ImGui::SetNextItemWidth(300.F);
                if(ImGui::InputFloat3("World start XYZ (m)",row.start.data(),"%.3f")){
                    row.start_confirmed=false;bounded_draft_acknowledged_=false;
                    if(editing)row.template_confirmed=false;
                }
                if(ImGui::Checkbox("Confirm start world position",&row.start_confirmed))bounded_draft_acknowledged_=false;
                ImGui::SetNextItemWidth(300.F);
                if(ImGui::InputFloat3("World goal XYZ (m)",row.goal.data(),"%.3f")){
                    row.goal_confirmed=false;bounded_draft_acknowledged_=false;
                    if(editing)row.template_confirmed=false;
                }
                if(ImGui::Checkbox("Confirm goal world position",&row.goal_confirmed))bounded_draft_acknowledged_=false;
                const auto* templ=find_template(row.template_id);
                const std::vector<std::string> empty_choices;
                const auto& choices=editing?(templ?templ->sole_choices:empty_choices):bounded_draft_sole_choices_;
                ImGui::SetNextItemWidth(380.F);
                ImGui::BeginDisabled(editing&&!templ);
                if(ImGui::BeginCombo("Inspected sole material",row.sole.empty()?"Choose an inspected material":"Material selected (see exact name below)")){
                    for(std::size_t slot=0;slot<choices.size();++slot){
                        const auto& choice=choices[slot];ImGui::PushID(static_cast<int>(slot));
                        if(ImGui::Selectable("Choose##SignedSole",row.sole==choice,0,{70.F,0.F})){
                            if(editing&&row.sole!=choice)row.start_confirmed=row.goal_confirmed=row.template_confirmed=false;
                            row.sole=choice;bounded_draft_acknowledged_=false;
                        }
                        ImGui::SameLine();ImGui::TextUnformatted(choice.c_str());
                        ImGui::PopID();
                    }
                    ImGui::EndCombo();
                }
                ImGui::EndDisabled();
                if(!row.sole.empty())ImGui::TextWrapped("Exact sole material: %s",row.sole.c_str());
                if(editing){
                    ImGui::BeginDisabled(!templ||std::ranges::find(choices,row.sole)==choices.end());
                    if(ImGui::Checkbox("Confirm source template and sole",&row.template_confirmed))bounded_draft_acknowledged_=false;
                    ImGui::EndDisabled();
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        if(remove){bounded_draft_peers_.erase(bounded_draft_peers_.begin()+static_cast<std::ptrdiff_t>(*remove));bounded_draft_acknowledged_=false;}
    }
    std::vector<NativeBoundedActorDraftPeer> peers;
    std::vector<NativeBoundedActorDraftEditPeer> edited_peers;
    std::vector<std::string> allowed_soles=editing?std::vector<std::string>{}:bounded_draft_sole_choices_;
    bool confirmed=true,templates_ready=true;
    for(const auto& row:bounded_draft_peers_){
        confirmed=confirmed&&row.start_confirmed&&row.goal_confirmed;
        peers.push_back({row.id.data(),row.start,row.goal,row.sole});
        if(editing){
            const auto* templ=find_template(row.template_id);
            if(!row.template_confirmed||!templ||std::ranges::find(templ->sole_choices,row.sole)==templ->sole_choices.end())
                templates_ready=false;
            else allowed_soles.push_back(row.sole);
            edited_peers.push_back({row.id.data(),row.template_id,row.start,row.goal,row.sole});
        }
    }
    std::string readiness;
    const bool routes_ready=BoundedDraftRowsReady(peers,confirmed,allowed_soles,readiness);
    const bool rows_ready=routes_ready&&templates_ready;
    if(editing&&!templates_ready)readiness="Select and confirm an existing source template and its inspected sole material for each peer.";
    if(!rows_ready)ImGui::TextWrapped("%s",readiness.c_str());
    if(!blocked.empty())ImGui::TextWrapped("%s",blocked.c_str());
    ImGui::Checkbox(editing?"I understand Save As creates an UNREVIEWED revision; the opened draft and current editor stay unchanged.":
        "I understand this is an UNREVIEWED draft of saved bound assets; the current editor stays open.",&bounded_draft_acknowledged_);
    ImGui::BeginDisabled(!available||!rows_ready||!bounded_draft_acknowledged_||!bounded_draft_directory_[0]);
    if(ImGui::Button(editing?"Save as new unreviewed draft":"Create unreviewed draft")){
        try{
            // Exact native saved closure/strict candidate decoder remains the
            // authority. No adoption, reviewer digest, subprocess or runtime.
            const auto dest=std::filesystem::u8path(bounded_draft_directory_.data());
            if(editing){
                auto result=bounded_draft_session_->SaveAs(dest,edited_peers,bounded_draft_error_);
                if(result&&result->RequiresExternalReview())
                    bounded_draft_created_=BoundedDraftResult{std::move(result->project),std::move(result->candidate_sha256),
                        std::move(result->source_draft_sha256),std::move(result->actor_ids),result->dependency_count,false};
            }else{
                auto result=edit_.CreateBoundedActorProjectDraft(dest,peers,bounded_draft_error_);
                if(result&&result->RequiresExternalReview())
                    bounded_draft_created_=BoundedDraftResult{std::move(result->project),std::move(result->candidate_sha256),
                        std::move(result->source_v1_sha256),std::move(result->actor_ids),result->dependency_count,true};
            }
        }catch(const std::exception& e){bounded_draft_error_=e.what();}
        bounded_draft_acknowledged_=false;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();if(ImGui::Button("Cancel draft")){bounded_draft_session_.reset();ImGui::CloseCurrentPopup();}
    if(!bounded_draft_error_.empty())ImGui::TextWrapped("%s",bounded_draft_error_.c_str());
    ImGui::EndPopup();return true;
}
#endif

#ifdef FATE_NATIVE_EDITOR_REVIEWED_ACTOR_ROSTER
bool EditorWorkspace::DrawReviewedActorRoster(bool show_button,bool requested)
{
    const bool available=!SavedProjectForkBusy();
    ImGui::BeginDisabled(!available);
    const bool pressed=show_button&&ImGui::Button("Review 1-4 Actor Project...");
    ImGui::EndDisabled();
    if(available&&(pressed||requested)){
        reviewed_roster_path_.fill(0);reviewed_roster_sha_.fill(0);
        reviewed_roster_.reset();reviewed_roster_error_.clear();
        ImGui::OpenPopup("Review 1-4 Actor Project");
    }
    if(!ImGui::BeginPopupModal("Review 1-4 Actor Project",nullptr,ImGuiWindowFlags_AlwaysAutoResize))return false;
    ImGui::TextWrapped("Review an independently reviewed Project v2 (humanoid-routed-physical-cpu-bounded). This does not convert or change the open Project, sign assets, or play a scene.");
    ImGui::SetNextItemWidth(520.F);
    const bool changed_path=ImGui::InputText("External Project descriptor",reviewed_roster_path_.data(),reviewed_roster_path_.size());
    ImGui::SetNextItemWidth(520.F);
    const bool changed_sha=ImGui::InputText("Externally reviewed SHA256",reviewed_roster_sha_.data(),reviewed_roster_sha_.size());
    if(changed_path||changed_sha){reviewed_roster_.reset();reviewed_roster_error_.clear();}
    ImGui::BeginDisabled(!available||!reviewed_roster_path_[0]||!reviewed_roster_sha_[0]);
    if(ImGui::Button("Verify signed closure and roster")){
        reviewed_roster_.reset();
        reviewed_roster_=ReviewEditorActorRoster(reviewed_roster_path_.data(),reviewed_roster_sha_.data(),reviewed_roster_error_);
    }
    ImGui::EndDisabled();
    if(!reviewed_roster_error_.empty())ImGui::TextWrapped("Review refused: %s",reviewed_roster_error_.c_str());
    if(reviewed_roster_){
        const auto rows=reviewed_roster_->ActorRoster();
        ImGui::Text("Verified closure: %zu actors; selected Fidelity: %s",rows.size(),reviewed_roster_->SelectedFidelity().id.c_str());
        ImGui::TextWrapped("This is a retained review snapshot. Reverify after ANY source change. Physics ticks, rendering, window and launch readiness were not tested here.");
        if(ImGui::BeginChild("Actor roster rows",{610.F,280.F},ImGuiChildFlags_Borders)){
            for(const auto& a:rows){
                ImGui::Separator();
                ImGui::Text("%s (%s)",a.id.c_str(),a.primary?"player":"routed peer");
                ImGui::Text("World start: %.3f, %.3f, %.3f",a.world_start[0],a.world_start[1],a.world_start[2]);
                if(a.primary)ImGui::Text("Model offset: %.3f, %.3f, %.3f",a.model_offset[0],a.model_offset[1],a.model_offset[2]);
                if(a.route_goal)ImGui::Text("Route goal: %.3f, %.3f, %.3f",(*a.route_goal)[0],(*a.route_goal)[1],(*a.route_goal)[2]);
                ImGui::TextWrapped("GLB SHA256: %s",a.runtime_sha256.c_str());
                ImGui::TextWrapped("Material SHA256: %s",a.material_sha256.c_str());
            }
        }
        ImGui::EndChild();
        ImGui::TextWrapped("Separate reviewed Native Player acceptance requires the same exact descriptor and reviewed SHA, a doorless profile, and a build with explicit reviewed Player support. It independently rechecks dependencies and CPU/renderer capability. Not ordinary Play Project or whole Fidelity admission.");
        if(ImGui::Button("Copy descriptor path"))ImGui::SetClipboardText(reviewed_roster_path_.data());
        ImGui::SameLine();
        if(ImGui::Button("Copy reviewed SHA256"))ImGui::SetClipboardText(reviewed_roster_->ReviewedProjectSha256().c_str());
    }
    if(ImGui::Button("Close roster review")){reviewed_roster_.reset();ImGui::CloseCurrentPopup();}
    ImGui::EndPopup();return true;
}
#endif

void EditorWorkspace::RawAssetImport::SelectFile(const std::filesystem::path& path)
{
    if (selected==path) return;
    selected=path;
    name.fill('\0');
    author.fill('\0');
    source.fill('\0');
    license.fill('\0');
    commercial=redistribution=derivatives=false;
    attribution=true;
    error.clear();
    // Placement is a scene draft, but provenance and permissions belong to the selected file.
    if (!path.empty())
    {
        const auto stem=path.stem().u8string();
        if (stem.size()<name.size()) std::ranges::copy(stem,name.begin());
    }
}

bool EditorWorkspace::ReadImportDirectory(ImportDirectory& form,const std::filesystem::path& directory,bool character,bool project_files,std::string_view suffix)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    const auto current=fs::canonical(directory,ec);
    const auto utf8=current.u8string();
    if (ec || utf8.size()>=form.folder.size())
    {
        form.error="The folder could not be opened.";
        return false;
    }
    fs::directory_iterator entry(current,ec), end;
    if (ec)
    {
        form.error="The folder could not be read.";
        return false;
    }
    std::vector<ImportDirectory::Choice> choices;
    constexpr std::size_t scan_limit=4096;
    std::size_t scanned=0;
    for (; entry!=end && !ec && scanned<scan_limit; entry.increment(ec),++scanned)
    {
        std::error_code status_error;
        const auto status=suffix.empty()?entry->status(status_error):entry->symlink_status(status_error);
        if (status_error) continue;
        const auto path=entry->path();
        const bool folder=fs::is_directory(status);
        const auto label=path.filename().u8string();
        const bool matches=suffix.empty()?(project_files ? path.extension()==".json" : NativeEditSession::AcceptsRawAssetFile(path,character)):
            std::string_view(reinterpret_cast<const char*>(label.data()),label.size()).ends_with(suffix);
        if(!folder&&!(fs::is_regular_file(status)&&matches))continue;
        choices.push_back({path,std::string(label.begin(),label.end()),folder});
    }
    std::ranges::sort(choices,[](const auto& a,const auto& b){
        if (a.directory!=b.directory) return a.directory;
        return a.label<b.label;
    });
    form.directory=current;
    form.choices=std::move(choices);
    form.folder.fill('\0');
    std::ranges::copy(utf8,form.folder.begin());
    form.error=ec ? "Only part of this folder could be read." :
        (entry!=end ? "Large folder: showing the first 4096 entries scanned." : "");
    return true;
}

std::optional<std::filesystem::path> EditorWorkspace::DrawImportDirectory(ImportDirectory& form,
    const std::filesystem::path& selected,bool character,bool project_files,std::string_view suffix)
{
    ImGui::SetNextItemWidth(440.F);
    const bool folder_enter=ImGui::InputText("##ImportFolder",form.folder.data(),form.folder.size(),ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    std::optional<std::filesystem::path> selection;
    const auto navigate=[&](const std::filesystem::path& folder) {
        if (ReadImportDirectory(form,folder,character,project_files,suffix)) selection.emplace();
    };
    if (ImGui::Button("Go") || folder_enter)
    {
        try { navigate(std::filesystem::u8path(form.folder.data())); }
        catch (const std::exception&) { form.error="The folder path could not be opened."; }
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(form.directory.empty() || form.directory==form.directory.root_path());
    if (ImGui::Button("Up")) navigate(form.directory.parent_path());
    ImGui::EndDisabled();
    std::optional<std::filesystem::path> open_folder;
    if (ImGui::BeginChild("ImportFolderEntries",{520,160},ImGuiChildFlags_Borders))
    {
        ImGuiListClipper clip;
        clip.Begin(static_cast<int>(form.choices.size()));
        while (clip.Step())
            for (int i=clip.DisplayStart; i<clip.DisplayEnd; ++i)
            {
                const auto& choice=form.choices[i];
                ImGui::PushID(i);
                if (ImGui::Selectable("##entry",!selection && selected==choice.path))
                {
                    if (choice.directory) open_folder=choice.path;
                    else selection=choice.path;
                }
                // Draw the literal filename (including any "##") without using it as an ImGui ID.
                const auto label=choice.directory ? "[Folder] " + choice.label : choice.label;
                auto position=ImGui::GetItemRectMin();
                position.x+=ImGui::GetStyle().ItemSpacing.x;
                position.y+=(ImGui::GetItemRectSize().y-ImGui::GetTextLineHeight())*.5F;
                ImGui::GetWindowDrawList()->AddText(position,ImGui::GetColorU32(ImGuiCol_Text),label.c_str());
                ImGui::PopID();
            }
    }
    ImGui::EndChild();
    if (open_folder) navigate(*open_folder);
    if (!form.error.empty()) ImGui::TextWrapped("%s",form.error.c_str());
    return selection;
}

void EditorWorkspace::DrawRawAssetImport(ImportRole role)
{
    const bool character=role==ImportRole::Character;
    const bool prop=role==ImportRole::StaticProp;
    const auto* label=character ? "Import Character..." : (prop ? "Import Prop GLB..." : "Import GLB...");
    const auto* popup=character ? "Import Raw Character" : (prop ? "Import Static Prop" : "Import Static Environment");
    const bool blocked=edit_.IsDirty() || drag_.has_value() || export_.Running();
    ImGui::BeginDisabled(blocked);
    if (ImGui::Button(label))
    {
        raw_import_={};
        ReadImportDirectory(raw_import_.browser,edit_.ProjectFolder(),character);
        ImGui::OpenPopup(popup);
    }
    ImGui::EndDisabled();
    if (edit_.IsDirty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("Save your Recipe edits before importing an asset.");
    if (!ImGui::BeginPopupModal(popup,nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    auto& form=raw_import_;
    ImGui::TextUnformatted(character ? "Choose a self-contained skinned GLB or VRM. This places one scene character." :
        (prop ? "Choose a static GLB to place as a new instance." : "Choose a static GLB for this empty project."));
    if (const auto selected=DrawImportDirectory(form.browser,form.selected,character))
        form.SelectFile(*selected);
    if (!form.selected.empty())
    {
        const auto file=form.selected.filename().u8string();
        ImGui::Text("Selected: %s",reinterpret_cast<const char*>(file.c_str()));
    }
    ImGui::PushItemWidth(380.F);
    ImGui::BeginDisabled(form.selected.empty());
    ImGui::InputText("Asset name",form.name.data(),form.name.size());
    ImGui::InputText("Author",form.author.data(),form.author.size());
    ImGui::InputText("Source",form.source.data(),form.source.size());
    ImGui::InputText("License ID",form.license.data(),form.license.size());
    ImGui::EndDisabled();
    if (character || prop) ImGui::InputFloat3("Position XYZ (metres)",form.position.data(),"%.3f");
    ImGui::PopItemWidth();
    ImGui::BeginDisabled(form.selected.empty());
    ImGui::Checkbox("Commercial use", &form.commercial);
    ImGui::SameLine(); ImGui::Checkbox("Redistribution", &form.redistribution);
    ImGui::SameLine(); ImGui::Checkbox("Derivatives", &form.derivatives);
    ImGui::Checkbox("Attribution required", &form.attribution);
    ImGui::EndDisabled();
    ImGui::BeginDisabled(blocked || form.selected.empty() || !form.name[0] || !form.author[0] ||
        !form.source[0] || !form.license[0]);
    if (ImGui::Button(prop ? "Import and Place" : "Import and Save"))
    {
        NativeEditSession::AssetImportMetadata metadata{form.name.data(),form.author.data(),
            form.source.data(),form.license.data(),form.commercial,form.redistribution,form.derivatives,form.attribution};
        std::string error;
        if (character)
        {
            auto renderer=std::make_unique<SceneRenderer>();
            std::vector<std::size_t> doors;
            auto next=edit_.ImportFirstCharacter(form.selected,metadata,form.position,error,
                [&](const NativeProject& candidate,std::string& diagnostic) {
                    if (PrepareScene(candidate,*renderer,doors)) return true;
                    diagnostic="Could not render the imported character. The saved project was not changed.";
                    return false;
                });
            if (next)
            {
                AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                orbit_.reset();
                status_="Raw character imported, placed and saved.";
                form={};
                ImGui::CloseCurrentPopup();
            }
            else form.error=std::move(error);
        }
        else if (prop)
        {
            if (edit_.ImportStaticProp(form.selected,metadata,form.position,error))
            {
                const auto& placed=edit_.Project().static_instances.back();
                static_selection_=placed.id;
                hierarchy_open_=inspector_open_=true;
                inspector_focus_=true;
                if (SyncStaticGeometry()) status_="Imported and placed " + placed.id + ". Use Undo or Save.";
                form={};
                ImGui::CloseCurrentPopup();
            }
            else form.error=std::move(error);
        }
        else
        {
            auto next=edit_.ImportFirstEnvironment(form.selected,metadata,error);
            if (next)
            {
                if (ReplaceProject(std::move(*next),error))
                {
                    orbit_.reset();
                    status_="Static environment imported and saved.";
                }
                else status_="Import saved, but viewport failed; reload after resolving the rendering error. " + error;
                form={};
                ImGui::CloseCurrentPopup();
            }
            else form.error=std::move(error);
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel"))
    {
        form={};
        ImGui::CloseCurrentPopup();
    }
    if (!form.error.empty()) ImGui::TextWrapped("%s",form.error.c_str());
    ImGui::EndPopup();
}

void EditorWorkspace::DrawSceneAssetPicker()
{
    DrawCookedAssetPicker(environment_manifest_,environment_choices_,"Project-relative Scene Asset manifest",
        "Browse Scene Assets","Scene Asset Choices",false);
}

void EditorWorkspace::DrawCookedAssetPicker(std::array<char,1024>& manifest,
    std::vector<std::string>& choices,const char* hint,const char* browse,const char* popup,bool characters_only,const char* field_label)
{
    ImGui::SetNextItemWidth(370.F);
    ImGui::InputTextWithHint(field_label,hint,manifest.data(),manifest.size());
    ImGui::SameLine();
    if (ImGui::Button(browse))
    {
        namespace fs = std::filesystem;
        const auto root=edit_.ProjectFolder();
        choices.clear();
        std::error_code ec;
        fs::recursive_directory_iterator entry(root,fs::directory_options::skip_permission_denied,ec), end;
        // Bounded discovery; explicit relative paths also work outside the browser's limits.
        for (int visited=0; !ec && entry!=end && visited<4096 && choices.size()<128;
            entry.increment(ec),++visited)
        {
            if (entry.depth()>=7) entry.disable_recursion_pending();
            std::error_code status;
            if (!fs::is_regular_file(entry->symlink_status(status))) continue;
            const auto path=entry->path().lexically_relative(root).generic_u8string();
            if (!path.ends_with(u8".asset.json") || path.size()>=manifest.size()) continue;
            if (characters_only)
            {
                constexpr std::size_t max_bytes=64*1024;
                const auto size=entry->file_size(status);
                if (status || size>max_bytes) continue;
                std::ifstream stream(entry->path(),std::ios::binary);
                std::string bytes(static_cast<std::size_t>(size),'\0');
                if (!stream.read(bytes.data(),static_cast<std::streamsize>(bytes.size())) ||
                    stream.peek()!=std::char_traits<char>::eof()) continue;
                const auto json=nlohmann::json::parse(bytes,nullptr,false);
                if (!json.is_object() || !json.contains("asset") || !json["asset"].is_object() ||
                    !json["asset"].contains("type") || json["asset"]["type"]!="CharacterAsset") continue;
            }
            choices.emplace_back(path.begin(),path.end());
        }
        std::ranges::sort(choices);
        ImGui::OpenPopup(popup);
    }
    if (ImGui::BeginPopup(popup))
    {
        if (choices.empty())
            ImGui::TextDisabled(characters_only ? "No cooked CharacterAsset manifests found in the project." :
                "Copy a cooked .asset.json and its GLB into this project folder.");
        for (const auto& item : choices)
            if (ImGui::Selectable(item.c_str()))
            {
                manifest.fill('\0');
                std::ranges::copy(item,manifest.begin());
            }
        ImGui::EndPopup();
    }
}

void EditorWorkspace::DrawCookedAssetInspector(bool show_button,bool requested)
{
    if(!edit_.HasSource())return;
    const bool open=show_button&&ImGui::Button("Inspect Cooked Asset...");
    if(open||requested){
        inspected_asset_manifest_.fill('\0');inspected_asset_choices_.clear();inspected_asset_.reset();
        inspected_asset_error_.clear();inspected_asset_project_=edit_.ProjectFile();inspected_asset_query_.clear();
        ImGui::OpenPopup("Cooked Asset Inspection");
    }
    ImGui::SetNextWindowSizeConstraints(ImVec2(560.F,340.F),ImVec2(900.F,650.F));
    if(!ImGui::BeginPopupModal("Cooked Asset Inspection",nullptr,ImGuiWindowFlags_AlwaysAutoResize))return;
    ImGui::TextWrapped("Read-only saved-file snapshot. Select an existing cooked manifest to verify its GLB and see actual saved uses and consumed dependencies. No import, signing, art review or Apply.");
    if(edit_.IsDirty())ImGui::TextDisabled("Unsaved Recipe edits are not included.");
    DrawCookedAssetPicker(inspected_asset_manifest_,inspected_asset_choices_,"Project-relative .asset.json manifest",
        "Browse cooked assets","Asset Inspection Choices",false);
    const auto chosen=std::filesystem::u8path(inspected_asset_manifest_.data());
    if(inspected_asset_project_!=edit_.ProjectFile()||(!inspected_asset_query_.empty()&&inspected_asset_query_!=chosen)){
        inspected_asset_.reset();inspected_asset_error_.clear();inspected_asset_project_=edit_.ProjectFile();inspected_asset_query_.clear();
    }
    ImGui::BeginDisabled(inspected_asset_manifest_[0]=='\0');
    if(ImGui::Button("Inspect saved asset")){
        inspected_asset_error_.clear();inspected_asset_=InspectNativeCookedAsset(edit_.ProjectFile(),chosen,inspected_asset_error_);
        inspected_asset_project_=edit_.ProjectFile();inspected_asset_query_=chosen;
    }
    ImGui::EndDisabled();
    if(!inspected_asset_error_.empty())ImGui::TextWrapped("Inspection refused: %s",inspected_asset_error_.c_str());
    if(inspected_asset_){
        ImGui::BeginChild("Cooked asset dependency snapshot",ImVec2(620.F,380.F),ImGuiChildFlags_Borders);
        const auto& a=*inspected_asset_;
        ImGui::Separator();ImGui::TextWrapped("%s | %s",a.name.c_str(),a.type.c_str());
        ImGui::TextWrapped("Asset ID: %s",a.asset_id.c_str());ImGui::TextWrapped("Declared license: %s",a.license.c_str());
        if(!a.author.empty())ImGui::TextWrapped("Declared author: %s",a.author.c_str());
        if(!a.provenance.empty())ImGui::TextWrapped("Declared source: %s",a.provenance.c_str());
        ImGui::TextDisabled("Manifest metadata is declared, not independently approved.");
        ImGui::TextUnformatted("Manifest SHA-256 (observed):");ImGui::TextWrapped("%s",a.manifest_sha256.c_str());
        ImGui::TextUnformatted("Runtime GLB SHA-256 (matched):");ImGui::TextWrapped("%s",a.runtime_sha256.c_str());
        ImGui::TextUnformatted("Payload integrity and native GLB decode passed.");
        if(a.character_geometry){
            const auto& g=*a.character_geometry;
            ImGui::Text("Decoded skin joint nodes: %u",g.joint_nodes);
            const char* ownership="Eye ownership: unknown (no verified original role mapping).";
            switch(g.eye_ownership){
                case NativeEyeOwnership::RigidHeadOnly: ownership="Independent eye-joint gaze blocked: both original eye surfaces rigid Head.";break;
                case NativeEyeOwnership::DistinctRigidHeadDescendants: ownership="Distinct rigid eye owners observed; gaze pivots, limits and runtime not verified.";break;
                case NativeEyeOwnership::MixedOrUnverified: ownership="Eye ownership mixed/unverified; independent gaze not established.";break;
                case NativeEyeOwnership::Unmapped: break;
            }
            ImGui::TextWrapped("%s",ownership);
            if(g.eyes[0].referenced_vertices||g.eyes[1].referenced_vertices)
                ImGui::TextWrapped("Left %u indexed vertices: %s | Right %u: %s",
                    g.eyes[0].referenced_vertices,g.eyes[0].rigid_owner.empty()?"unverified":g.eyes[0].rigid_owner.c_str(),
                    g.eyes[1].referenced_vertices,g.eyes[1].rigid_owner.empty()?"unverified":g.eyes[1].rigid_owner.c_str());
            ImGui::TextDisabled("Geometry ownership only; not gaze or art acceptance.");
        }
        const auto rows=[](const auto& list){for(const auto& f:list){
            ImGui::BulletText("%s (%llu bytes)",f.role.c_str(),static_cast<unsigned long long>(f.bytes));
            ImGui::TextWrapped("%s",f.relative_path.c_str());ImGui::TextWrapped("SHA-256: %s",f.sha256.c_str());
        }};
        if(ImGui::TreeNode("Cooked payload files")){rows(a.asset_files);ImGui::TreePop();}
        if(a.saved_uses.empty())ImGui::TextWrapped("Unbound in saved Project. Bare asset only; appearance, identity and motion profiles are not inferred or reviewed.");
        else {
            ImGui::Text("Saved uses: %zu",a.saved_uses.size());
            for(std::size_t i=0;i<a.saved_uses.size();++i){const auto& use=a.saved_uses[i];ImGui::PushID(static_cast<int>(i));
                ImGui::TextWrapped("%s | %s | %s",use.id.c_str(),use.kind.c_str(),use.verified?"selected scope verified":"selected scope refused");
                if(!use.error.empty())ImGui::TextWrapped("%s",use.error.c_str());
                if(use.verified_material_roles){
                    const auto& roles=*use.verified_material_roles;
                    ImGui::Text("Verified material roles: %u face fields, %u bangs, %u reveal lines",roles.used_face_fields,roles.used_bangs_occluders,roles.used_reveal_lines);
                    if(roles.eyes.empty())ImGui::TextDisabled("No used signed Eye material slot.");
                    for(const auto& eye:roles.eyes){
                        ImGui::TextWrapped("%s: %s; %s",eye.name.c_str(),
                            eye.positive_catchlight_material_requirements?"catchlight material rule met":"positive catchlight blocked by material rule",
                            eye.reveal_line_material_requirements?"reveal-line material rule met":"reveal-line material rule not met");
                    }
                    ImGui::TextDisabled("Material requirements only; not a rendered effect or geometry approval.");
                }
                if(ImGui::TreeNodeEx("Consumed dependency files",ImGuiTreeNodeFlags_DefaultOpen)){rows(use.dependencies);ImGui::TreePop();}
                ImGui::PopID();
            }
        }
        if(ImGui::TreeNode("Saved snapshot digests")){ImGui::TextWrapped("Project: %s",a.project_sha256.c_str());ImGui::TextWrapped("Recipe: %s",a.recipe_sha256.c_str());ImGui::TreePop();}
        ImGui::TextDisabled("Click Inspect again to refresh. Does not attest whole-scene compatibility or loaded viewport state.");
        ImGui::EndChild();
    }
    if(ImGui::Button("Close"))ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void EditorWorkspace::DrawAssignPlayer()
{
    const auto& project = edit_.Project();
    if (!edit_.HasSource() || project.empty_scene || !project.character) return;
    if (project.character_binds_player)
    {
        ImGui::TextDisabled("Player avatar assigned");
        return;
    }
    const bool blocked = !project.player_spawn || project.character_route_goal ||
        edit_.IsDirty() || drag_.has_value() || export_.Running();
    ImGui::BeginDisabled(blocked);
    if (ImGui::Button("Assign Player Avatar"))
    {
        character_binding_error_.clear();
        ImGui::OpenPopup("Assign Scene Character to Player");
    }
    ImGui::EndDisabled();
    if (blocked && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip(project.character_route_goal ? "This scene actor already has a navigation route." :
            "Set and save a player spawn and finish pending edits first.");
    if (!ImGui::BeginPopupModal("Assign Scene Character to Player",nullptr,ImGuiWindowFlags_AlwaysAutoResize))
        return;
    ImGui::TextUnformatted("Move this actor to the saved player spawn and control it in Play.");
    ImGui::TextDisabled("Saves the Project assignment, not the Recipe or model. Does not add animation.");
    ImGui::BeginDisabled(blocked);
    if (ImGui::Button("Assign and Save Project"))
    {
        auto renderer = std::make_unique<SceneRenderer>();
        std::vector<std::size_t> doors;
        auto next = edit_.AssignCharacterToPlayer(character_binding_error_,
            [&](const NativeProject& candidate,std::string& error) {
                if (PrepareScene(candidate,*renderer,doors)) return true;
                error = "Could not render the player avatar. The saved project was not changed.";
                return false;
            });
        if (next)
        {
            AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
            orbit_.reset();
            status_ = "Player avatar assigned and Project saved.";
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    if (!character_binding_error_.empty()) ImGui::TextWrapped("%s",character_binding_error_.c_str());
    ImGui::EndPopup();
}

void EditorWorkspace::ClearLocalMotionCatalog()
{
    ClearSceneMotionPreview();
    scene_motion_stage_.reset();scene_motion_error_.clear();
    local_motion_source_.reset();
    local_motion_clip_=-1;
    local_motion_status_.clear();
}

void EditorWorkspace::DrawLocalMotionFilePicker(bool blocked)
{
    constexpr auto* popup="Choose Motion GLB";
    if (ImGui::Button("Browse...##motion-glb"))
    {
        local_motion_browser_={};
        local_motion_browse_selection_.clear();
        const auto directory=edit_.ProjectFolder();
        try
        {
            const auto current=std::filesystem::u8path(local_motion_file_.data());
            if (current.is_absolute() &&
                ReadImportDirectory(local_motion_browser_,current.parent_path(),false))
            {
                const auto normalized=local_motion_browser_.directory/current.filename();
                const auto match=std::ranges::find_if(local_motion_browser_.choices,[&](const auto& choice) {
                    return !choice.directory && choice.path==normalized;
                });
                if (match!=local_motion_browser_.choices.end()) local_motion_browse_selection_=match->path;
            }
            else ReadImportDirectory(local_motion_browser_,directory,false);
        }
        catch (const std::exception&) { ReadImportDirectory(local_motion_browser_,directory,false); }
        ImGui::OpenPopup(popup);
    }
    if (!ImGui::BeginPopupModal(popup,nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Select a .glb file, then use Read Clips to inspect it.");
    ImGui::BeginDisabled(blocked);
    if (const auto selected=DrawImportDirectory(local_motion_browser_,local_motion_browse_selection_,false))
        local_motion_browse_selection_=*selected;
    const auto path=local_motion_browse_selection_.u8string();
    const bool too_long=path.size()>=local_motion_file_.size();
    ImGui::BeginDisabled(path.empty() || too_long);
    if (ImGui::Button("Use File"))
    {
        if (std::u8string_view(path)!=std::u8string_view(reinterpret_cast<const char8_t*>(local_motion_file_.data())))
        {
            local_motion_file_.fill('\0');
            std::ranges::copy(path,local_motion_file_.begin());
            ClearLocalMotionCatalog();
        }
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel##motion-glb")) ImGui::CloseCurrentPopup();
    if (too_long) ImGui::TextUnformatted("The selected path is too long.");
    ImGui::EndPopup();
}

void EditorWorkspace::DrawLocalMotionImport(bool blocked, bool allow_sprint,bool scene_clip)
{
    if (!ImGui::CollapsingHeader("Import Motion GLB",scene_clip?ImGuiTreeNodeFlags_DefaultOpen:0)) return;
    ImGui::TextUnformatted(scene_clip?"Same-skeleton GLB, rotation tracks only. Stage a clip without binding.":
        "Same-skeleton GLB, rotation tracks only. Stage a clip, then validate and save its slot.");
    ImGui::BeginDisabled(blocked);
    ImGui::SetNextItemWidth(330.F);
    if (ImGui::InputTextWithHint("##motion-glb-path","Absolute path to a local .glb",local_motion_file_.data(),
        local_motion_file_.size()))
        ClearLocalMotionCatalog();
    ImGui::SameLine();
    DrawLocalMotionFilePicker(blocked);
    ImGui::SameLine();
    ImGui::BeginDisabled(!local_motion_file_[0]);
    if (ImGui::Button("Read Clips"))
    {
        ClearSceneMotionPreview();scene_motion_stage_.reset();scene_motion_error_.clear();
        local_motion_source_.reset();
        local_motion_clip_=-1;
        try
        {
            const auto path=std::filesystem::u8path(local_motion_file_.data());
            if (!path.is_absolute()) local_motion_status_="Enter an absolute path to the source GLB.";
            else local_motion_source_=NativeGlbMotionSource::Open(path,local_motion_status_);
        }
        catch (const std::exception& ex) { local_motion_status_=ex.what(); }
    }
    ImGui::EndDisabled();
    if (local_motion_source_)
    {
        const auto& names=local_motion_source_->ClipNames();
        if (ImGui::BeginListBox("Clip", {365.F, ImGui::GetTextLineHeightWithSpacing()*4.5F}))
        {
            for (int i=0; i<static_cast<int>(names.size()); ++i)
            {
                ImGui::PushID(i);
                if (ImGui::Selectable("##motion-clip", local_motion_clip_==i))
                {
                    if(local_motion_clip_!=i){ClearSceneMotionPreview();scene_motion_stage_.reset();scene_motion_error_.clear();}
                    local_motion_clip_=i;
                }
                auto position=ImGui::GetItemRectMin();
                position.x+=ImGui::GetStyle().ItemSpacing.x;
                position.y+=(ImGui::GetItemRectSize().y-ImGui::GetTextLineHeight())*.5F;
                const auto title=std::to_string(i+1)+". "+names[static_cast<std::size_t>(i)];
                ImGui::GetWindowDrawList()->AddText(position,ImGui::GetColorU32(ImGuiCol_Text),title.c_str());
                ImGui::PopID();
            }
            ImGui::EndListBox();
        }
        if(scene_clip)
        {
            ImGui::BeginDisabled(local_motion_clip_<0);
            if(ImGui::Button("Preview Selected Clip"))RequestSceneMotionPreview(0.F);
            ImGui::SameLine();
            if(ImGui::Button("Stage Scene Clip"))
            {
                scene_motion_error_.clear();
                scene_motion_stage_=edit_.StageSceneGlbMotion(*local_motion_source_,
                    static_cast<std::size_t>(local_motion_clip_),local_motion_status_);
                if(scene_motion_stage_)local_motion_status_="Staged immutable motion asset. Project binding is unchanged.";
            }
            ImGui::EndDisabled();
        }
        else
        {
            const char* roles[]={"Idle","Move","Air","Sprint"};
            const int role_count=allow_sprint ? 4 : 3;
            if (local_motion_slot_>=role_count) local_motion_slot_=-1;
            ImGui::SetNextItemWidth(150.F);
            ImGui::Combo("Destination slot",&local_motion_slot_,roles,role_count);
            ImGui::BeginDisabled(local_motion_clip_<0 || local_motion_slot_<0);
            if (ImGui::Button("Stage Clip for Slot"))
            {
                const auto relative=edit_.StagePlayerGlbMotion(*local_motion_source_,
                    static_cast<std::size_t>(local_motion_clip_),local_motion_status_);
                if (relative)
                {
                    const auto path=relative->generic_string(); // The staged path is digest-named ASCII.
                    auto& buffer=local_motion_slot_==3 ? sprint_motion_path_ :
                        locomotion_paths_[static_cast<std::size_t>(local_motion_slot_)];
                    buffer.fill('\0');
                    std::ranges::copy(path,buffer.begin());
                    if (std::ranges::find(locomotion_choices_,path)==locomotion_choices_.end())
                        locomotion_choices_.push_back(path);
                    local_motion_status_=std::string("Staged for ")+roles[local_motion_slot_]+". Project is not saved yet.";
                }
            }
            ImGui::EndDisabled();
        }
    }
    ImGui::EndDisabled();
    if (!local_motion_status_.empty()) ImGui::TextWrapped("%s",local_motion_status_.c_str());
    ImGui::Separator();
}

bool EditorWorkspace::SceneMotionAvailable() const
{
    const auto& p=edit_.Project();
    return edit_.HasSource()&&!p.empty_scene&&p.character&&!p.character_binds_player&&
        !p.character_route_goal&&!p.character_locomotion&&p.additional_actors.empty();
}
bool EditorWorkspace::SceneMotionBusy() const
{
    return SavedProjectForkBusy()||static_group_modal_||static_group_pending_||static_prop_layout_modal_||
        environment_revision_modal_||environment_revision_pending_.has_value()||
        !SceneMotionFrameBlockReason().empty();
}
std::string EditorWorkspace::SceneMotionFrameBlockReason() const
{
    if(motion_||motion_preview_springs_||audition_signed_motion_||audition_candidate_motion_||
        creator_project_||creator_scene_||preview_pose_hz_||draft_clip_smear_||draft_clip_hitstop_)
        return "Close/reopen the paused animation or unsaved clip-specific forms before binding a different clip.";
    if(environment_revision_history_||primary_revision_history_)
        return "Close/reopen after resolving separate saved revision history; Scene Motion does not discard it.";
    if(!scene_||rendered_geometry_revision_!=edit_.GeometryRevision()||!viewport_.Width()||!viewport_.Height()||
        !bgfx::isValid(viewport_.Color()))
        return "The ordinary Project viewport must be current first.";
    if(preview_outline_supersample_||viewport_.Samples()!=1||
        !fate::editor_environment_frame::Supports(viewport_.Width(),viewport_.Height()))
        return "This initial Scene Motion binding requires a supported ordinary 1x viewport.";
    return {};
}
void EditorWorkspace::ClearSceneMotionPreview()
{
    scene_motion_preview_request_.reset();
    scene_motion_preview_error_.clear();
    // An ImGui frame may already reference the accepted preview texture.
    // Retire it only at the completed host-frame boundary, never in Draw.
    if(scene_motion_preview_renderer_)scene_motion_preview_clear_=true;
    else{scene_motion_preview_digest_.clear();scene_motion_preview_row_=-1;
        scene_motion_preview_phase_=scene_motion_preview_phase_draft_=0.F;}
}
void EditorWorkspace::RequestSceneMotionPreview(float phase)
{
    if(!local_motion_source_||local_motion_clip_<0||!std::isfinite(phase)||phase<0.F||phase>1.F)return;
    scene_motion_preview_request_=SceneMotionPreviewRequest{
        static_cast<std::size_t>(local_motion_clip_),local_motion_source_->Sha256(),phase};
    scene_motion_preview_error_.clear();
}
void EditorWorkspace::ProcessSceneMotionPreviewAfterFrame(std::uint32_t completed_frame)
{
    const auto* context=ImGui::GetCurrentContext();
    if(!context||context->WithinFrameScope){
        scene_motion_preview_request_.reset();
        scene_motion_preview_error_="Audition requires an exclusive completed host frame.";
        return;
    }
    if(scene_motion_preview_clear_){
        scene_motion_preview_request_.reset();
        scene_motion_preview_renderer_.reset();
        SceneViewportTarget retired;scene_motion_preview_target_.Swap(retired);
        scene_motion_preview_clear_=false;scene_motion_preview_digest_.clear();scene_motion_preview_row_=-1;
        scene_motion_preview_phase_=scene_motion_preview_phase_draft_=0.F;
        return;
    }
    if(!scene_motion_preview_request_)return;
    auto request=std::move(*scene_motion_preview_request_);scene_motion_preview_request_.reset();
    if(!scene_motion_modal_||scene_motion_accepted_||scene_motion_pending_||SceneMotionBusy()||
        !local_motion_source_||local_motion_clip_<0||request.row!=static_cast<std::size_t>(local_motion_clip_)||
        request.digest!=local_motion_source_->Sha256()){
        scene_motion_preview_error_="Actual selected immutable clip or saved workspace is no longer current. Project unchanged.";return;
    }
    try{
        const auto clip=edit_.PreviewSceneGlbMotion(*local_motion_source_,request.row,scene_motion_preview_error_);
        if(!clip)return; // Includes the full exact current consumed closure.
        const auto& p=edit_.Project();
        auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
        SceneViewportTarget accepted;
        if(!PrepareScene(p,*renderer,doors)||doors!=editable_doors_){
            scene_motion_preview_error_="Audition candidate renderer or Door inventory refused; Project unchanged.";return;
        }
        if(const auto* f=p.SelectedFidelity()){
            renderer->ApplyFidelity(*f);
            if(!renderer->SetAnimeEnabled(true)||!renderer->ApplyActorMood(*f,{})||
                !renderer->SetSceneShadowStyle(f->EffectiveSceneShadows())||
                !renderer->SetRampLightDirection(f->SceneKeyLight())||
                renderer->RuntimeSupersampling()!=f->runtime_supersample||viewport_.Samples()!=f->viewport_samples){
                scene_motion_preview_error_="Audition selected Fidelity refused; Project unchanged.";return;
            }
        }else if(p.anime_ramp){
            renderer->SetAnimeProfile(&*p.anime_ramp);renderer->SetOutlineEnabled(true);
            if(!renderer->SetAnimeEnabled(true)){scene_motion_preview_error_="Audition anime ramp refused.";return;}
        }
        NativeCharacterMotion sampler;
        const auto seconds=NativeMotionAudition::SecondsAtPhase(request.phase,clip->duration_seconds);
        if(!sampler.Initialize(*p.character,*clip)||!sampler.SampleLoop(seconds)||!renderer->SetCharacterPose(sampler.WorldPose())){
            scene_motion_preview_error_="Actual selected audition pose refused; Project unchanged.";return;
        }
        const auto pose=renderer->SnapshotCharacterPublishedPose();
        if(!pose||!std::ranges::equal(*pose,sampler.WorldPose())){
            scene_motion_preview_error_="Actual selected audition pose differs; Project unchanged.";return;
        }
        renderer->SetCamera(ObservationCamera());renderer->SetCharacterFaceLayersEnabled(preview_face_layers_);
        const auto distinct=[&](const SceneViewportTarget& other){
            return accepted.Color().idx!=other.Color().idx&&accepted.Framebuffer().idx!=other.Framebuffer().idx&&
                accepted.DepthAttachment().idx!=other.DepthAttachment().idx;
        };
        auto& diagnostic=scene_motion_preview_error_;
        if(!fate::editor_environment_frame::Submit(*renderer,accepted,viewport_.Width(),viewport_.Height(),completed_frame,diagnostic)||
            accepted.Width()!=viewport_.Width()||accepted.Height()!=viewport_.Height()||accepted.Samples()!=viewport_.Samples()||
            accepted.HasStencil()!=viewport_.HasStencil()||accepted.DepthFormat()!=viewport_.DepthFormat()||
            !bgfx::isValid(accepted.Framebuffer())||!bgfx::isValid(accepted.DepthAttachment())||!distinct(viewport_)||
            (scene_motion_preview_renderer_&&!distinct(scene_motion_preview_target_))||
            !fate::editor_environment_frame::Read(*renderer,accepted,completed_frame,diagnostic)){
            if(diagnostic.empty())diagnostic="Audition actual distinct target or readback refused; Project unchanged.";
            return;
        }
        // Recheck the same immutable selection/current disk seal after the
        // actual native frame. The previously accepted targets are retained.
        if(!edit_.PreviewSceneGlbMotion(*local_motion_source_,request.row,diagnostic))return;
        scene_motion_preview_renderer_=std::move(renderer);
        scene_motion_preview_target_.Swap(accepted);
        scene_motion_preview_digest_=std::move(request.digest);scene_motion_preview_row_=static_cast<int>(request.row);
        scene_motion_preview_phase_=scene_motion_preview_phase_draft_=request.phase;
        diagnostic.clear();
    }catch(const std::exception& ex){scene_motion_preview_error_=ex.what();}
}
void EditorWorkspace::ProcessSceneMotionAfterFrame(std::uint32_t completed_frame)
{
    if(!scene_motion_pending_)return;
    scene_motion_pending_=false;
    const auto* context=ImGui::GetCurrentContext();
    if(!scene_motion_modal_||!context||context->WithinFrameScope||!scene_motion_stage_||SceneMotionBusy()||
        scene_motion_preview_renderer_||scene_motion_preview_request_||scene_motion_preview_clear_){
        scene_motion_error_="Scene Motion requires an exclusive completed host frame and a current Stage receipt; Project unchanged.";return;
    }
    auto renderer=std::make_unique<SceneRenderer>();
    std::vector<std::size_t> doors;
    SceneViewportTarget accepted;
    const auto camera=ObservationCamera();
    auto next=edit_.ConfigureSceneClip(*scene_motion_stage_,scene_motion_error_,
        [&](const NativeProject& candidate,std::string& diagnostic){
            if(!PrepareScene(candidate,*renderer,doors)||doors!=editable_doors_){
                diagnostic="Scene Motion candidate renderer or Door inventory refused; Project unchanged.";return false;
            }
            if(const auto* f=candidate.SelectedFidelity()){
                renderer->ApplyFidelity(*f);
                if(!renderer->SetAnimeEnabled(true)||!renderer->ApplyActorMood(*f,{})||
                    !renderer->SetSceneShadowStyle(f->EffectiveSceneShadows())||
                    !renderer->SetRampLightDirection(f->SceneKeyLight())||
                    renderer->RuntimeSupersampling()!=f->runtime_supersample||viewport_.Samples()!=f->viewport_samples){
                    diagnostic="Selected Fidelity cannot be prepared exactly; Project unchanged.";return false;
                }
            }else if(candidate.anime_ramp){
                renderer->SetAnimeProfile(&*candidate.anime_ramp);renderer->SetOutlineEnabled(true);
                if(!renderer->SetAnimeEnabled(true)){diagnostic="Existing anime ramp refused; Project unchanged.";return false;}
            }
            NativeCharacterMotion sampler;
            if(!candidate.character||!candidate.character_motion||
                !sampler.Initialize(*candidate.character,*candidate.character_motion)||!sampler.SampleLoop(0.F)||
                !renderer->SetCharacterPose(sampler.WorldPose())){
                diagnostic="Actual selected scene clip first pose refused; Project unchanged.";return false;
            }
            const auto pose=renderer->SnapshotCharacterPublishedPose();
            if(!pose||!std::ranges::equal(*pose,sampler.WorldPose())){
                diagnostic="Actual selected scene clip first pose differs; Project unchanged.";return false;
            }
            renderer->SetCamera(camera);renderer->SetCharacterFaceLayersEnabled(preview_face_layers_);
            if(!fate::editor_environment_frame::Submit(*renderer,accepted,viewport_.Width(),viewport_.Height(),completed_frame,diagnostic)||
                accepted.Width()!=viewport_.Width()||accepted.Height()!=viewport_.Height()||
                accepted.Samples()!=viewport_.Samples()||accepted.HasStencil()!=viewport_.HasStencil()||
                accepted.DepthFormat()!=viewport_.DepthFormat()||!bgfx::isValid(accepted.Framebuffer())||
                !bgfx::isValid(accepted.DepthAttachment())||accepted.Framebuffer().idx==viewport_.Framebuffer().idx||
                accepted.Color().idx==viewport_.Color().idx||accepted.DepthAttachment().idx==viewport_.DepthAttachment().idx||
                !fate::editor_environment_frame::Read(*renderer,accepted,completed_frame,diagnostic)){
                if(diagnostic.empty())diagnostic="Scene Motion candidate actual attachments differ; Project unchanged.";
                return false;
            }
            return true;
        });
    if(!next)return;
    // Same Project, same actor/rest/geometry/Recipe. Never invoke the wholesale
    // unrelated-document reset: retain Inspector forms, selection, camera,
    // presentation and dock state. Borrowed profile addresses are rebound
    // only after moving the exact accepted Project owner.
    scene_.reset();edit_=std::move(*next);scene_=std::move(renderer);
    editable_doors_=std::move(doors);rendered_geometry_revision_=edit_.GeometryRevision();
    viewport_.Swap(accepted);
    if(const auto* f=edit_.Project().SelectedFidelity())scene_->SetAnimeProfile(&f->ramp);
    else if(edit_.Project().anime_ramp)scene_->SetAnimeProfile(&*edit_.Project().anime_ramp);
    preview_seconds_=0.F;last_motion_sample_.reset();
    scene_motion_stage_.reset();scene_motion_accepted_=true;
    status_="Verified scene clip bound and Project saved after actual native pose, frame and readback acceptance.";
}
bool EditorWorkspace::DrawSceneMotionBinding(bool show_button,bool requested)
{
    const bool available=SceneMotionAvailable();
    const bool busy=SceneMotionBusy();
    ImGui::BeginDisabled(!available||busy);
    const bool open=show_button&&available&&ImGui::Button("Scene Motion...");
    ImGui::EndDisabled();
    if(show_button&&available&&busy&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s",SceneMotionFrameBlockReason().empty()?"Pause motion/audition and finish camera, edits, export or other review first.":SceneMotionFrameBlockReason().c_str());
    if((open||requested)&&available&&!busy)
    {
        ClearLocalMotionCatalog();scene_motion_accepted_=false;local_motion_file_.fill(0);local_motion_slot_=-1;
        local_motion_browser_={};local_motion_browse_selection_.clear();
        ImGui::OpenPopup("Bind Scene Motion");
    }
    scene_motion_modal_=ImGui::BeginPopupModal("Bind Scene Motion",nullptr,ImGuiWindowFlags_AlwaysAutoResize);
    if(!scene_motion_modal_){if(scene_motion_preview_renderer_||scene_motion_preview_request_)ClearSceneMotionPreview();return false;}
    if(scene_motion_accepted_){
        ImGui::TextUnformatted("Current accepted native candidate frame (verified before Save)");
        if(bgfx::isValid(viewport_.Color()))
            {
                const float width=240.F,height=width*viewport_.Height()/viewport_.Width();
                const bool flip=bgfx::getCaps()->originBottomLeft;
                ImGui::Image(ImTextureRef(EditorImguiRenderer::TextureId(viewport_.Color(),true)),{width,height},
                    {0,flip?1.F:0.F},{1,flip?0.F:1.F});
            }
        if(ImGui::Button("Close")||close_requested_){
            close_requested_=false;ClearLocalMotionCatalog();scene_motion_accepted_=false;ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();return true;
    }
    const auto& p=edit_.Project();
    if(p.character_motion)
    {
        ImGui::Text("Saved standalone clip: %.3fs",p.character_motion->duration_seconds);
        ImGui::TextWrapped("SHA256 %s",p.character_motion_sha256.c_str());
    }
    else ImGui::TextUnformatted("No standalone scene clip is bound.");
    const auto* blocker=edit_.SceneMotionAuthoringBlocker();
    const bool blocked=busy||!available||blocker!=nullptr||scene_motion_pending_;
    if(blocker)ImGui::TextWrapped("%s",blocker);
    if(busy){
        const auto reason=SceneMotionFrameBlockReason();
        ImGui::TextWrapped("%s",reason.empty()?"Finish pending presentation or another editor action before staging or binding.":reason.c_str());
    }
    const bool preview_busy=scene_motion_preview_renderer_||scene_motion_preview_request_||scene_motion_preview_clear_;
    DrawLocalMotionImport(blocked||preview_busy,false,true);
    if(scene_motion_preview_renderer_&&!scene_motion_preview_clear_){
        ImGui::TextUnformatted("Read-only imported clip audition (no Stage or saved Bind)");
        ImGui::Text("Actual accepted row %d | phase %.3f",scene_motion_preview_row_+1,scene_motion_preview_phase_);
        ImGui::TextWrapped("Snapshot SHA256 %s",scene_motion_preview_digest_.c_str());
        ImGui::BeginDisabled(blocked||scene_motion_preview_request_.has_value());
        ImGui::SetNextItemWidth(250.F);
        ImGui::SliderFloat("Audition phase",&scene_motion_preview_phase_draft_,0.F,1.F,"%.3f",ImGuiSliderFlags_AlwaysClamp);
        if(ImGui::Button("Sample Preview Phase"))RequestSceneMotionPreview(scene_motion_preview_phase_draft_);
        ImGui::EndDisabled();
        ImGui::SameLine();
        if(ImGui::Button("Close Preview"))ClearSceneMotionPreview();
        if(!scene_motion_preview_clear_){
            const auto& target=scene_motion_preview_target_;
            const float width=240.F,height=width*target.Height()/target.Width();
            const bool flip=bgfx::getCaps()->originBottomLeft;
            ImGui::Image(ImTextureRef(EditorImguiRenderer::TextureId(target.Color(),true)),{width,height},
                {0,flip?1.F:0.F},{1,flip?0.F:1.F});
        }
    }
    if(scene_motion_preview_request_)ImGui::TextUnformatted("Waiting for actual selected pose and native readback.");
    if(!scene_motion_preview_error_.empty())ImGui::TextWrapped("%s",scene_motion_preview_error_.c_str());
    const bool markers=p.character_clip_hitstop||p.character_clip_smear;
    if(markers)
        ImGui::TextWrapped("Clear saved hitstop and smear markers explicitly in Character motion preview, then reopen and stage again. Binding will not retime or clear them.");
    if(scene_motion_stage_)
    {
        const auto path=scene_motion_stage_->RelativePath().generic_string();
        ImGui::TextWrapped("Staged: %s",path.c_str());
        ImGui::TextWrapped("SHA256 %s",scene_motion_stage_->Sha256().c_str());
    }
    const bool same=scene_motion_stage_&&p.character_motion_sha256==scene_motion_stage_->Sha256();
    ImGui::BeginDisabled(blocked||preview_busy||markers||!scene_motion_stage_||same);
    const bool bind=ImGui::Button("Validate and Bind Scene Clip");
    ImGui::EndDisabled();
    if(bind)scene_motion_pending_=true;
    if(scene_motion_pending_)ImGui::TextUnformatted("Waiting for the completed host frame and actual candidate native readback.");
    ImGui::SameLine();
    if(ImGui::Button("Cancel")||close_requested_)
    {
        close_requested_=false;scene_motion_pending_=false;ClearLocalMotionCatalog();ImGui::CloseCurrentPopup();
    }
    if(!scene_motion_error_.empty())ImGui::TextWrapped("%s",scene_motion_error_.c_str());
    ImGui::EndPopup();return true;
}

void EditorWorkspace::DrawPlayerTurnAuthoring()
{
    const auto& project=edit_.Project();
    if(!project.character_locomotion||!project.character_binds_player||!edit_.HasSource())return;
    const bool blocked=edit_.IsDirty()||drag_.has_value()||export_.Running();
    ImGui::BeginDisabled(blocked);
    if(ImGui::Button("Player Turning"))
    {
        turn_motion_paths_={};turn_motion_choices_.clear();turn_authoring_error_.clear();
        const auto saved=edit_.PlayerTurnAuthoring();
        turn_rate_enabled_=saved&&saved->rate;turn_drive_enabled_=saved&&saved->drive;turn_pair_enabled_=saved&&saved->clips;
        turn_rate_=turn_rate_enabled_?*saved->rate:900.F;
        turn_hold_=turn_drive_enabled_?saved->drive->hold_angle_degrees:90.F;
        turn_release_=turn_drive_enabled_?saved->drive->release_angle_degrees:15.F;
        if(turn_pair_enabled_)for(unsigned i=0;i<2;++i)
        {
            const auto path=(*saved->clips)[i].generic_u8string();
            if(path.size()<turn_motion_paths_[i].size())std::ranges::copy(path,turn_motion_paths_[i].begin());
            else turn_authoring_error_="Saved motion path is too long. Nothing was changed.";
        }
        namespace fs=std::filesystem;
        const auto root=edit_.ProjectFolder();std::error_code ec;
        fs::recursive_directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end;
        for(int visited=0;!ec&&it!=end&&visited<4096&&turn_motion_choices_.size()<128;it.increment(ec),++visited)
        {
            if(it.depth()>=7)it.disable_recursion_pending();
            std::error_code status;if(!fs::is_regular_file(it->symlink_status(status)))continue;
            const auto name=it->path().lexically_relative(root).generic_u8string();
            if(name.ends_with(u8".motion.json")&&name.size()<turn_motion_paths_[0].size())
                turn_motion_choices_.emplace_back(name.begin(),name.end());
        }
        std::ranges::sort(turn_motion_choices_);
        ImGui::OpenPopup("Player Turn Authoring");
    }
    ImGui::EndDisabled();
    if(!ImGui::BeginPopupModal("Player Turn Authoring",nullptr,ImGuiWindowFlags_AlwaysAutoResize))return;
    ImGui::TextWrapped("Optional fixed-tick heading and paired directional one-shots. Clear the pair before changing its authored drive policy.");
    ImGui::Checkbox("Bounded presentation heading",&turn_rate_enabled_);
    ImGui::BeginDisabled(!turn_rate_enabled_);
    ImGui::SetNextItemWidth(150.F);ImGui::InputFloat("Degrees per second",&turn_rate_,30.F,90.F,"%.0f");
    ImGui::Checkbox("Fixed-step turn drive",&turn_drive_enabled_);
    ImGui::BeginDisabled(!turn_drive_enabled_);
    ImGui::SetNextItemWidth(150.F);ImGui::InputFloat("Hold angle",&turn_hold_,1.F,5.F,"%.1f");
    ImGui::SetNextItemWidth(150.F);ImGui::InputFloat("Release angle",&turn_release_,1.F,5.F,"%.1f");
    ImGui::Checkbox("Bind both directional clips",&turn_pair_enabled_);
    ImGui::BeginDisabled(!turn_pair_enabled_);
    const std::array<const char*,2> names{"Positive world yaw","Negative world yaw"};
    for(unsigned i=0;i<2;++i)
    {
        ImGui::PushID(static_cast<int>(i));auto& path=turn_motion_paths_[i];
        ImGui::SetNextItemWidth(340.F);
        ImGui::InputTextWithHint(names[i],"Project-relative .motion.json",path.data(),path.size());
        ImGui::SameLine();if(ImGui::Button("Browse"))ImGui::OpenPopup("Directional motion files");
        ImGui::SetNextWindowSizeConstraints(ImVec2(340,0),ImVec2(700,350));
        if(ImGui::BeginPopup("Directional motion files"))
        {
            if(turn_motion_choices_.empty())ImGui::TextDisabled("No Project-local .motion.json files.");
            for(const auto& file:turn_motion_choices_)if(ImGui::Selectable(file.c_str()))
            {path.fill('\0');std::ranges::copy(file,path.begin());}
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    ImGui::EndDisabled();ImGui::EndDisabled();ImGui::EndDisabled();
    const bool pair=turn_rate_enabled_&&turn_drive_enabled_&&turn_pair_enabled_;
    ImGui::BeginDisabled(blocked||(pair&&(!turn_motion_paths_[0][0]||!turn_motion_paths_[1][0])));
    if(ImGui::Button("Validate and Save Turning"))
    {
        NativeEditSession::PlayerTurnSettings settings;
        if(turn_rate_enabled_)settings.rate=turn_rate_;
        if(turn_rate_enabled_&&turn_drive_enabled_)settings.drive=NativePlayerTurnDriveProfile{turn_rate_,turn_hold_,turn_release_};
        if(pair)settings.clips=std::array{std::filesystem::u8path(turn_motion_paths_[0].data()),
            std::filesystem::u8path(turn_motion_paths_[1].data())};
        auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
        auto next=edit_.ConfigurePlayerTurn(settings,turn_authoring_error_,[&](const NativeProject& candidate,std::string& error){
            if(PrepareScene(candidate,*renderer,doors))return true;
            error="Turn binding could not render the player. No saved change.";return false;
        });
        if(next)
        {
            AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
            status_="Player turn policy and directional motion binding saved.";
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndDisabled();ImGui::SameLine();if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();
    if(!turn_authoring_error_.empty())ImGui::TextWrapped("%s",turn_authoring_error_.c_str());
    ImGui::EndPopup();
}

void EditorWorkspace::DrawLocomotionBinding()
{
    const auto& project=edit_.Project();
    if (!edit_.HasSource() || !project.character_binds_player || project.character_motion) return;
    DrawPlayerTurnAuthoring();
    const bool blocked=edit_.IsDirty() || drag_.has_value() || export_.Running();
    ImGui::BeginDisabled(blocked);
    if (ImGui::Button("Player Motions"))
    {
        local_motion_file_={};
        local_motion_source_.reset();
        local_motion_clip_=local_motion_slot_=-1;
        local_motion_status_.clear();
        locomotion_paths_={};
        sprint_motion_path_={};
        locomotion_choices_.clear();
        locomotion_error_.clear();
        if (const auto saved=edit_.PlayerMotionPaths())
        {
            const auto prefill=[&](const std::string& path,auto& buffer)
            {
                if (path.size()<buffer.size()) std::ranges::copy(path,buffer.begin());
                else locomotion_error_="A saved motion path is too long for this form. It was not changed.";
            };
            for (std::size_t i=0;i<locomotion_paths_.size();++i)
                prefill(saved->locomotion[i],locomotion_paths_[i]);
            prefill(saved->sprint,sprint_motion_path_);
        }
        locomotion_speed_=project.character_locomotion ? project.character_locomotion->move_speed_mps : 2.2F;
        locomotion_blend_=project.character_locomotion ? project.character_locomotion->blend_seconds : 0.15F;
        locomotion_air_one_shot_=project.character_locomotion && project.character_locomotion->air_one_shot;
        const auto transition=project.character_locomotion ? project.character_locomotion->transition_blend :
            CharacterLocomotionTransitionBlend{};
        locomotion_transition_override_={transition.idle_to_move_seconds.has_value(),transition.move_to_idle_seconds.has_value()};
        locomotion_transition_seconds_={transition.idle_to_move_seconds.value_or(locomotion_blend_),
            transition.move_to_idle_seconds.value_or(locomotion_blend_)};
        locomotion_entry_phase_override_=transition.idle_to_move_phase.has_value();
        locomotion_entry_phase_=transition.idle_to_move_phase.value_or(0.F);
        namespace fs=std::filesystem;
        const auto root=edit_.ProjectFolder();
        std::error_code ec;
        fs::recursive_directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end;
        for (int visited=0; !ec && it!=end && visited<4096 && locomotion_choices_.size()<128;
            it.increment(ec),++visited)
        {
            if (it.depth()>=7) it.disable_recursion_pending();
            std::error_code status;
            if (!fs::is_regular_file(it->symlink_status(status))) continue;
            const auto name=it->path().lexically_relative(root).generic_u8string();
            if (!name.ends_with(u8".motion.json") || name.size()>=locomotion_paths_[0].size()) continue;
            locomotion_choices_.emplace_back(name.begin(),name.end());
        }
        std::ranges::sort(locomotion_choices_);
        ImGui::OpenPopup("Bind Player Motion Set");
    }
    ImGui::EndDisabled();
    if (!ImGui::BeginPopupModal("Bind Player Motion Set",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (project.character_locomotion)
        ImGui::TextUnformatted("Saved clips are filled in. Change only the slots you need, then validate and save.");
    ImGui::TextUnformatted("Choose cooked .motion.json files inside this Project. Clips must match the avatar skeleton.");
    DrawLocalMotionImport(blocked, project.character_sprint && project.character_locomotion);
    const std::array<const char*,3> roles{"Idle","Move","Air"};
    for (std::size_t i=0;i<roles.size();++i)
    {
        ImGui::PushID(static_cast<int>(i));
        auto& path=locomotion_paths_[i];
        ImGui::SetNextItemWidth(330.F);
        ImGui::InputTextWithHint(roles[i],"Project-relative motion JSON",path.data(),path.size());
        ImGui::SameLine();
        if (ImGui::Button("Browse")) ImGui::OpenPopup("Motion files");
        if (ImGui::BeginPopup("Motion files"))
        {
            if (locomotion_choices_.empty()) ImGui::TextDisabled("No local .motion.json files found.");
            for (const auto& choice:locomotion_choices_)
                if (ImGui::Selectable(choice.c_str()))
                {
                    path.fill('\0');
                    std::ranges::copy(choice,path.begin());
                }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    ImGui::SetNextItemWidth(140.F);
    ImGui::InputFloat("Move speed (m/s)",&locomotion_speed_,0.1F,0.5F,"%.2f");
    ImGui::SetNextItemWidth(140.F);
    ImGui::InputFloat("Blend (seconds)",&locomotion_blend_,0.01F,0.1F,"%.2f");
    ImGui::Checkbox("Restart Air clip on takeoff (one-shot)",&locomotion_air_one_shot_);
    const std::array<const char*,2> transition_names{"Override start blend","Override stop blend"};
    for (std::size_t i=0;i<transition_names.size();++i)
    {
        ImGui::PushID(static_cast<int>(i)+100);
        ImGui::Checkbox(transition_names[i],&locomotion_transition_override_[i]);
        ImGui::SameLine();
        ImGui::BeginDisabled(!locomotion_transition_override_[i]);
        ImGui::SetNextItemWidth(105.F);
        ImGui::InputFloat("seconds##transition",&locomotion_transition_seconds_[i],0.F,0.F,"%.3f");
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    ImGui::Checkbox("Override Move entry phase",&locomotion_entry_phase_override_);
    ImGui::SameLine();
    ImGui::BeginDisabled(!locomotion_entry_phase_override_);
    ImGui::SetNextItemWidth(105.F);
    ImGui::InputFloat("phase (0..<1)",&locomotion_entry_phase_,0.F,0.F,"%.3f");
    ImGui::EndDisabled();
    ImGui::BeginDisabled(blocked || std::ranges::any_of(locomotion_paths_,[](const auto& p) { return !p[0]; }));
    if (ImGui::Button("Validate and Save Motions"))
    {
        auto renderer=std::make_unique<SceneRenderer>();
        std::vector<std::size_t> doors;
        std::array<std::filesystem::path,3> paths;
        for (std::size_t i=0;i<paths.size();++i) paths[i]=std::filesystem::u8path(locomotion_paths_[i].data());
        auto next=edit_.ConfigurePlayerLocomotion(paths,locomotion_speed_,locomotion_blend_,locomotion_error_,
            [&](const NativeProject& candidate,std::string& error) {
                if (PrepareScene(candidate,*renderer,doors)) return true;
                error="Could not render the motion-ready avatar. The saved project was not changed.";
                return false;
            },locomotion_air_one_shot_,CharacterLocomotionTransitionBlend{
                locomotion_transition_override_[0] ? std::optional{locomotion_transition_seconds_[0]} : std::nullopt,
                locomotion_transition_override_[1] ? std::optional{locomotion_transition_seconds_[1]} : std::nullopt,
                locomotion_entry_phase_override_ ? std::optional{locomotion_entry_phase_} : std::nullopt});
        if (next)
        {
            AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
            status_="Player motion set verified and Project saved.";
            local_motion_source_.reset();
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) { local_motion_source_.reset(); ImGui::CloseCurrentPopup(); }
    const auto& sprint_project=edit_.Project();
    if (sprint_project.character_sprint && sprint_project.character_locomotion)
    {
        ImGui::Separator();
        ImGui::TextUnformatted("Sprint action clip");
        const bool has_clip=sprint_project.character_locomotion->sprint_clip.has_value();
        ImGui::TextDisabled(has_clip ? "An authored sprint clip is bound." : "Uses the ordinary movement pose until a clip is bound.");
        ImGui::SetNextItemWidth(330.F);
        ImGui::InputTextWithHint("Sprint clip","Project-relative motion JSON",
            sprint_motion_path_.data(),sprint_motion_path_.size());
        ImGui::SameLine();
        if (ImGui::Button("Browse##sprint-action")) ImGui::OpenPopup("Sprint motion files");
        if (ImGui::BeginPopup("Sprint motion files"))
        {
            if (locomotion_choices_.empty()) ImGui::TextDisabled("No local .motion.json files found.");
            for (const auto& choice:locomotion_choices_)
                if (ImGui::Selectable(choice.c_str()))
                {
                    sprint_motion_path_.fill('\0');
                    std::ranges::copy(choice,sprint_motion_path_.begin());
                }
            ImGui::EndPopup();
        }
        ImGui::BeginDisabled(blocked || !sprint_motion_path_[0]);
        const bool save_clip=ImGui::Button("Bind Sprint Clip");
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(blocked || !has_clip);
        const bool clear_clip=ImGui::Button("Clear Sprint Clip");
        ImGui::EndDisabled();
        if (save_clip || clear_clip)
        {
            auto renderer=std::make_unique<SceneRenderer>();
            std::vector<std::size_t> doors;
            const auto path=clear_clip ? std::optional<std::filesystem::path>{} :
                std::optional{std::filesystem::u8path(sprint_motion_path_.data())};
            auto next=edit_.ConfigurePlayerSprintMotion(path,locomotion_error_,
                [&](const NativeProject& candidate,std::string& error) {
                    if (PrepareScene(candidate,*renderer,doors)) return true;
                    error="Could not render the updated player. The saved Project was not changed.";
                    return false;
                });
            if (next)
            {
                AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                local_motion_source_.reset();
                status_=clear_clip ? "Sprint clip cleared." : "Sprint clip verified and Project saved.";
                ImGui::CloseCurrentPopup();
            }
        }
    }
    if (!locomotion_error_.empty()) ImGui::TextWrapped("%s",locomotion_error_.c_str());
    ImGui::EndPopup();
}

void EditorWorkspace::DrawPlayerSpawn()
{
    if (!edit_.HasSource() || edit_.Project().empty_scene) return;
    const auto& project = edit_.Project();
    if (ImGui::Button("Player Spawn"))
    {
        player_spawn_draft_ = project.player_spawn.value_or(
            project.character ? project.character_position : std::array<float,3>{});
        ImGui::OpenPopup("Edit Player Spawn");
    }
    if (!ImGui::BeginPopupModal("Edit Player Spawn",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Set the starting position of the player's feet on walkable ground.");
    ImGui::SetNextItemWidth(320.F);
    ImGui::InputFloat3("Spawn XYZ (metres)",player_spawn_draft_.data(),"%.3f");
    ImGui::BeginDisabled(project.player_spawn==player_spawn_draft_);
    if (ImGui::Button("Apply"))
    {
        if (edit_.SetPlayerSpawn(player_spawn_draft_))
        {
            if (project.character_binds_player)
            {
                scene_->PlaceCharacter(CharacterPreviewPosition(project),CharacterPreviewYaw(project));
                orbit_.reset();
            }
            status_="Player spawn applied. Save the Recipe to keep it.";
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void EditorWorkspace::DrawPlayerFacing()
{
    if (!edit_.HasSource() || !edit_.Project().player_spawn || edit_.Project().empty_scene) return;
    const auto& project=edit_.Project();
    const auto& current=project.player_spawn_facing_degrees;
    if (ImGui::Button("Player Facing"))
    {
        player_facing_draft_=current.value_or(0.F);
        ImGui::OpenPopup("Player Starting Facing");
    }
    if (!ImGui::BeginPopupModal("Player Starting Facing",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("World bearing: +Z = 0, +X = 90. Independent of the camera.");
    ImGui::SetNextItemWidth(160.F);
    ImGui::InputFloat("Facing (degrees)",&player_facing_draft_,1.F,10.F,"%.3f");
    ImGui::TextDisabled("Range -180..180. Movement takes over once the player moves.");
    const auto apply=[&](std::optional<float> heading) {
        if (!edit_.SetPlayerSpawnFacing(heading)) return;
        if (project.character_binds_player && project.character)
            scene_->PlaceCharacter(CharacterPreviewPosition(project),CharacterPreviewYaw(project));
        status_=heading ? "Player facing applied. Save the Recipe to keep it." :
            "Player facing override removed. Save the Recipe to keep it.";
        ImGui::CloseCurrentPopup();
    };
    ImGui::BeginDisabled(!std::isfinite(player_facing_draft_) || player_facing_draft_<-180.F ||
        player_facing_draft_>180.F || current==player_facing_draft_);
    if (ImGui::Button("Apply")) apply(player_facing_draft_);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!current);
    if (ImGui::Button("Use engine default")) apply(std::nullopt);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void EditorWorkspace::DrawFollowCamera()
{
    if (!edit_.HasSource() || !edit_.Project().player_spawn || edit_.Project().empty_scene) return;
    const auto& current=edit_.Project().follow_camera;
    if (ImGui::Button("Follow Camera"))
    {
        follow_camera_draft_=current.value_or(FollowCameraSettings{});
        ImGui::OpenPopup("Starting Follow Camera");
    }
    if (!ImGui::BeginPopupModal("Starting Follow Camera",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Starting lens for Play and exported games. Orbit and zoom remain free.");
    ImGui::SetNextItemWidth(160.F);
    ImGui::InputFloat("Yaw (degrees)",&follow_camera_draft_.yaw_degrees,1.F,10.F,"%.3f");
    ImGui::SetNextItemWidth(160.F);
    ImGui::InputFloat("Pitch (degrees)",&follow_camera_draft_.pitch_degrees,1.F,5.F,"%.3f");
    ImGui::SetNextItemWidth(160.F);
    ImGui::InputFloat("Boom (metres)",&follow_camera_draft_.boom_meters,.1F,.5F,"%.3f");
    ImGui::SetNextItemWidth(160.F);
    ImGui::InputFloat("Face focus height (metres)",&follow_camera_draft_.face_focus_height_meters,.05F,.2F,"%.2f");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Height above player feet for V face inspection; choose from the actual character. Default 1.50 m.");
    ImGui::TextDisabled("Face focus %.2f..%.2f",FollowCameraSettings::min_face_focus_height,
        FollowCameraSettings::max_face_focus_height);
    ImGui::Checkbox("Avoid routed actor camera overlap",&follow_camera_draft_.avoid_peer_obstruction);
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Shorten the follow-camera boom against the routed actor's physical capsule; preserve free orbit and existing actor positions.");
    bool body_framing=follow_camera_draft_.body_framing.has_value();
    if (ImGui::Checkbox("Custom body framing",&body_framing))
    {
        if (body_framing) follow_camera_draft_.body_framing=FollowCameraSettings::BodyFraming{};
        else follow_camera_draft_.body_framing.reset();
    }
    if (auto& body=follow_camera_draft_.body_framing; body)
    {
        ImGui::SetNextItemWidth(160.F);
        ImGui::InputFloat("Body target height (metres)",&body->focus_height_meters,.05F,.2F,"%.2f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Height above player feet at the starting boom. Independent of V face inspection.");
        ImGui::SetNextItemWidth(160.F);
        ImGui::InputFloat("Body target lead (metres)",&body->lead_meters,.05F,.2F,"%.2f");
        ImGui::TextDisabled("Body target %.2f..%.2f; lead 0..%.2f; starting boom > %.2f",
            FollowCameraSettings::BodyFraming::min_height,FollowCameraSettings::BodyFraming::max_height,
            FollowCameraSettings::BodyFraming::max_lead,FollowCameraSettings::near_distance);
    }
    ImGui::TextDisabled("Yaw -180..180; pitch %.3f..%.3f; boom %.2f..%.2f",
        FollowCameraSettings::min_pitch/FollowCameraSettings::rad,
        FollowCameraSettings::max_pitch/FollowCameraSettings::rad,
        FollowCameraSettings::near_distance,FollowCameraSettings::far_distance);
    ImGui::BeginDisabled(!follow_camera_draft_.Valid() || current==follow_camera_draft_);
    if (ImGui::Button("Apply") && edit_.SetFollowCamera(follow_camera_draft_))
    {
        status_="Follow camera applied. Play to preview; Save the Recipe to keep it.";
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!current);
    if (ImGui::Button("Use engine default") && edit_.SetFollowCamera(std::nullopt))
    {
        status_="Follow camera override removed. Save the Recipe to keep it.";
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

bool EditorWorkspace::ApplyPrimaryCharacterRevision(
    const NativeEditSession::PrimaryCharacterRevision& expected,const NativeEditSession::PrimaryCharacterRevision& reviewed,
    std::string& error)
{
    if(static_inspection_busy_||static_inspection_modal_){error="Return to the ordinary Project before editing actors.";return false;}
    if(edit_.IsDirty()||drag_||export_.Running()){
        error="Save Recipe edits and finish active operations before replacing a model.";return false;
    }
    auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
    auto next=edit_.ReplaceReviewedPrimaryCharacter(expected,reviewed,error,
        [&](const NativeProject& candidate,std::string& diagnostic){
            if(PrepareScene(candidate,*renderer,doors))return true;
            diagnostic="Could not render reviewed model. Saved Project unchanged.";return false;
        });
    if(!next)return false;
    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
    status_="Verified primary model revision saved. Technical binding only, not art approval.";
    return true;
}
bool EditorWorkspace::ReplacePrimaryCharacterRevision(
    const NativeEditSession::PrimaryCharacterRevision& expected,const NativeEditSession::PrimaryCharacterRevision& reviewed,
    std::string& error)
{
    const auto project=edit_.ProjectFile();
    if(!ApplyPrimaryCharacterRevision(expected,reviewed,error))return false;
    primary_revision_history_=PrimaryRevisionHistory{project,expected,reviewed,false};
    return true;
}
bool EditorWorkspace::UndoPrimaryCharacterRevision(std::string& error)
{
    if(!primary_revision_history_||primary_revision_history_->undone||primary_revision_history_->project!=edit_.ProjectFile()){
        error="No model revision to undo in this open Project.";return false;
    }
    auto& h=*primary_revision_history_;
    if(!ApplyPrimaryCharacterRevision(h.after,h.before,error))return false;
    h.undone=true;status_="Previous reviewed primary model restored; other Project links unchanged.";return true;
}
bool EditorWorkspace::RedoPrimaryCharacterRevision(std::string& error)
{
    if(!primary_revision_history_||!primary_revision_history_->undone||primary_revision_history_->project!=edit_.ProjectFile()){
        error="No model revision to redo in this open Project.";return false;
    }
    auto& h=*primary_revision_history_;
    if(!ApplyPrimaryCharacterRevision(h.before,h.after,error))return false;
    h.undone=false;status_="Reviewed replacement restored; other Project links unchanged.";return true;
}
void EditorWorkspace::DrawPrimaryCharacterRevision(bool show_button,bool requested)
{
    if(!edit_.HasSource()||edit_.Project().empty_scene||!edit_.Project().character)return;
    const bool blocked=edit_.IsDirty()||drag_.has_value()||export_.Running();
    ImGui::BeginDisabled(blocked);
    const bool open=show_button&&ImGui::Button("Replace primary model");
    ImGui::EndDisabled();
    if((open||requested)&&!blocked){
        primary_revision_manifest_.fill('\0');primary_revision_reviewed_.reset();primary_revision_choices_.clear();
        primary_revision_error_.clear();
        primary_revision_current_=edit_.CurrentPrimaryCharacterRevision(primary_revision_error_);
        ImGui::OpenPopup("Reviewed Primary Model");
    }
    if(!ImGui::BeginPopupModal("Reviewed Primary Model",nullptr,ImGuiWindowFlags_AlwaysAutoResize))return;
    ImGui::TextUnformatted("Install a reviewed, prepared original CharacterAsset already inside this Project.");
    ImGui::TextWrapped("Asset binding only. Existing signed profiles, motion, scene and Recipe are retained; incompatible revisions are rejected. This does not sign or approve art.");
    if(primary_revision_current_){
        ImGui::TextUnformatted("Current native payload SHA-256:");ImGui::TextWrapped("%s",primary_revision_current_->runtime_sha256.c_str());
        DrawCookedAssetPicker(primary_revision_manifest_,primary_revision_choices_,"Project-relative reviewed CharacterAsset manifest",
            "Browse approved revisions","Primary Revision Choices",true);
        const auto selected=std::filesystem::u8path(primary_revision_manifest_.data());
        if(primary_revision_reviewed_&&primary_revision_reviewed_->manifest!=selected)primary_revision_reviewed_.reset();
        ImGui::BeginDisabled(blocked||primary_revision_manifest_[0]=='\0');
        if(ImGui::Button("Review exact candidate")){
            primary_revision_error_.clear();
            primary_revision_reviewed_=edit_.ReviewPrimaryCharacterRevision(selected,primary_revision_error_);
        }
        ImGui::EndDisabled();
        if(primary_revision_reviewed_){
            ImGui::TextWrapped("Reviewed manifest: %s",primary_revision_reviewed_->manifest_sha256.c_str());
            ImGui::TextWrapped("Reviewed native payload: %s",primary_revision_reviewed_->runtime_sha256.c_str());
            const bool same=primary_revision_current_->runtime_sha256==primary_revision_reviewed_->runtime_sha256;
            ImGui::BeginDisabled(blocked||same);
            if(ImGui::Button("Apply reviewed model revision")&&ReplacePrimaryCharacterRevision(*primary_revision_current_,*primary_revision_reviewed_,primary_revision_error_)){
                primary_revision_current_=edit_.CurrentPrimaryCharacterRevision(primary_revision_error_);
                primary_revision_reviewed_.reset();primary_revision_manifest_.fill('\0');
            }
            ImGui::EndDisabled();
        }
    }
    const bool history=primary_revision_history_&&primary_revision_history_->project==edit_.ProjectFile();
    ImGui::Separator();ImGui::TextDisabled("Model revision history (this open editor session; Recipe undo stays separate).");
    ImGui::BeginDisabled(blocked||!history||primary_revision_history_->undone);
    if(ImGui::Button("Undo model replacement")&&UndoPrimaryCharacterRevision(primary_revision_error_)){
        primary_revision_current_=edit_.CurrentPrimaryCharacterRevision(primary_revision_error_);primary_revision_reviewed_.reset();primary_revision_manifest_.fill('\0');
    }
    ImGui::EndDisabled();ImGui::SameLine();
    ImGui::BeginDisabled(blocked||!history||!primary_revision_history_->undone);
    if(ImGui::Button("Redo model replacement")&&RedoPrimaryCharacterRevision(primary_revision_error_)){
        primary_revision_current_=edit_.CurrentPrimaryCharacterRevision(primary_revision_error_);primary_revision_reviewed_.reset();primary_revision_manifest_.fill('\0');
    }
    ImGui::EndDisabled();
    if(!primary_revision_error_.empty())ImGui::TextWrapped("%s",primary_revision_error_.c_str());
    if(ImGui::Button("Close"))ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void EditorWorkspace::DrawFirstCharacter()
{
    if (!edit_.HasSource() || edit_.Project().empty_scene || edit_.Project().character) return;
    const bool blocked=edit_.IsDirty() || drag_.has_value() || export_.Running();
    ImGui::BeginDisabled(blocked);
    if (ImGui::Button("Add Character"))
    {
        character_manifest_.fill('\0');
        character_position_={};
        character_binding_error_.clear();
        ImGui::OpenPopup("Bind First Character");
    }
    ImGui::EndDisabled();
    if (edit_.IsDirty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("Save your Recipe edits before adding a character.");
    if (!ImGui::BeginPopupModal("Bind First Character",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Choose a prepared CharacterAsset in this project. For raw GLB/VRM, use Import Character.");
    DrawCookedAssetPicker(character_manifest_,character_choices_,"Project-relative CharacterAsset manifest",
        "Browse Character Assets","Character Asset Choices",true);
    ImGui::SetNextItemWidth(320.F);
    ImGui::InputFloat3("Position XYZ (metres)",character_position_.data(),"%.3f");
    ImGui::TextDisabled("Places a scene character and saves the Project descriptor, not the Recipe.");
    ImGui::BeginDisabled(blocked || character_manifest_[0]=='\0');
    if (ImGui::Button("Bind Character"))
    {
        auto renderer=std::make_unique<SceneRenderer>();
        std::vector<std::size_t> doors;
        auto next=edit_.BindFirstCharacter(std::filesystem::u8path(character_manifest_.data()),
            character_position_,character_binding_error_,
            [&](const NativeProject& candidate,std::string& error) {
                if (PrepareScene(candidate,*renderer,doors)) return true;
                error="Could not render the cooked character. The saved project was not changed.";
                return false;
            });
        if (next)
        {
            AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
            orbit_.reset();
            status_="Verified scene character placed and saved.";
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    if (!character_binding_error_.empty()) ImGui::TextWrapped("%s",character_binding_error_.c_str());
    ImGui::EndPopup();
}

void EditorWorkspace::DrawAdditionalSceneCharacter(bool show_button,bool requested)
{
    const auto& project=edit_.Project();
    if(!edit_.HasSource()||project.empty_scene||!project.character||!project.additional_actors.empty())return;
    const bool blocked=edit_.IsDirty()||drag_.has_value()||export_.Running();
    ImGui::BeginDisabled(blocked);
    const bool open=show_button&&ImGui::Button("Add Scene Character");
    ImGui::EndDisabled();
    if(show_button&&blocked&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("Save your Recipe and finish any export before adding a scene character.");
    if((open||requested)&&!blocked)
    {
        additional_character_draft_={};
        auto& draft=additional_character_draft_;
        constexpr std::string_view suggested="scene_2";
        std::ranges::copy(suggested,draft.id.begin());
        draft.position=CharacterPreviewPosition(project);
        draft.position[0]=std::clamp(draft.position[0]+2.F,-12048.F,12048.F);
        ImGui::OpenPopup("Bind Additional Scene Character");
    }
    if(!ImGui::BeginPopupModal("Bind Additional Scene Character",nullptr,ImGuiWindowFlags_AlwaysAutoResize))return;
    auto& draft=additional_character_draft_;
    ImGui::TextWrapped("Place one cooked scene actor alongside the primary character. It does not become the player.");
    DrawCookedAssetPicker(draft.manifest,draft.choices,"Project-relative CharacterAsset manifest",
        "Browse Scene Characters","Scene Character Choices",true);
    ImGui::SetNextItemWidth(320.F);
    ImGui::InputTextWithHint("Scene ID","lowercase a-z, 0-9, -, _",draft.id.data(),draft.id.size());
    ImGui::SetNextItemWidth(320.F);
    ImGui::InputFloat3("Position XYZ (metres)",draft.position.data(),"%.3f");
    ImGui::SetNextItemWidth(180.F);
    ImGui::InputFloat("Yaw (degrees)",&draft.yaw,5.F,15.F,"%.1f");
    if(ImGui::CollapsingHeader("Optional reviewed appearance profiles"))
    {
        ImGui::TextWrapped("Supply both the project-relative profile file and its SHA-256 from the reviewed asset receipt. Leave both blank for no profile.");
        const auto fields=[](const char* title,SignedProfileDraft& profile){
            ImGui::PushID(title);
            ImGui::TextUnformatted(title);
            ImGui::SetNextItemWidth(420.F);
            ImGui::InputTextWithHint("##Path","Relative profile .json",profile.path.data(),profile.path.size());
            ImGui::SetNextItemWidth(420.F);
            ImGui::InputTextWithHint("##SHA256","Expected 64-character SHA-256",profile.sha256.data(),profile.sha256.size());
            ImGui::PopID();
        };
        fields("Material profile",draft.material);
        fields("Identity profile",draft.identity);
    }
    const auto profile_ready=[](const SignedProfileDraft& profile){
        const std::string_view path=profile.path.data(),digest=profile.sha256.data();
        return (path.empty()&&digest.empty())||(!path.empty()&&digest.size()==64&&
            std::ranges::all_of(digest,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');}));
    };
    const std::string_view id=draft.id.data();
    const bool valid_id=!id.empty()&&id!="primary"&&std::ranges::all_of(id,[](unsigned char c){
        return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';});
    const bool valid_transform=std::ranges::all_of(draft.position,[](float v){return std::isfinite(v)&&std::abs(v)<=12048.F;})&&
        std::isfinite(draft.yaw)&&draft.yaw>=-180.F&&draft.yaw<=180.F;
    const bool ready=draft.manifest[0]!='\0'&&valid_id&&valid_transform&&profile_ready(draft.material)&&profile_ready(draft.identity);
    ImGui::TextDisabled("Saves the Project descriptor only; source files and Recipe are unchanged.");
    ImGui::BeginDisabled(blocked||!ready);
    if(ImGui::Button("Bind and Save Project"))
    {
        const auto profile=[](const SignedProfileDraft& p)->std::optional<NativeEditSession::SignedActorProfile>{
            if(!p.path[0])return std::nullopt;
            return NativeEditSession::SignedActorProfile{std::filesystem::u8path(p.path.data()),p.sha256.data()};
        };
        const NativeEditSession::SceneCharacterAsset asset{std::filesystem::u8path(draft.manifest.data()),
            profile(draft.material),profile(draft.identity)};
        if(AddSceneCharacter(id,asset,draft.position,draft.yaw,draft.error))
            ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if(ImGui::Button("Cancel")){additional_character_draft_={};ImGui::CloseCurrentPopup();}
    if(!draft.error.empty())ImGui::TextWrapped("%s",draft.error.c_str());
    ImGui::EndPopup();
}

void EditorWorkspace::DrawRemoveAdditionalSceneCharacter(std::string_view id)
{
    const bool blocked=edit_.IsDirty()||drag_.has_value()||export_.Running();
    ImGui::Separator();
    ImGui::BeginDisabled(blocked);
    if(ImGui::Button("Remove Scene Character..."))
    {
        additional_remove_error_.clear();
        ImGui::OpenPopup("Remove Additional Scene Character");
    }
    ImGui::EndDisabled();
    if(!ImGui::BeginPopupModal("Remove Additional Scene Character",nullptr,ImGuiWindowFlags_AlwaysAutoResize))return;
    ImGui::Text("Remove scene actor '%s' from this Project?",std::string(id).c_str());
    ImGui::TextWrapped("Only the binding is removed. Cooked GLB, material and identity files remain available for reuse.");
    ImGui::BeginDisabled(blocked);
    if(ImGui::Button("Remove and Save Project"))
        if(RemoveSceneCharacter(id,additional_remove_error_))ImGui::CloseCurrentPopup();
    ImGui::EndDisabled();
    ImGui::SameLine();
    if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();
    if(!additional_remove_error_.empty())ImGui::TextWrapped("%s",additional_remove_error_.c_str());
    ImGui::EndPopup();
}

bool EditorWorkspace::SyncStaticGeometry()
{
    if (rendered_geometry_revision_==edit_.GeometryRevision()) return true;
    std::optional<std::vector<CharacterMatrix>> audition_pose;
    if (motion_audition_)
    {
        if(scene_)audition_pose=scene_->SnapshotCharacterPublishedPose();
        if(!audition_pose)
        {
            status_="The current audition pose cannot be preserved across placement rebuild; close audition or retry.";
            return false;
        }
    }
    auto renderer=std::make_unique<SceneRenderer>();
    std::vector<std::size_t> doors;
    const auto& project=edit_.Project();
    if (!PrepareScene(project,*renderer,doors))
    {
        status_="Placement changed, but the updated viewport could not be built. Retry or undo.";
        return false;
    }
    ApplyProjectFidelity(project,*renderer);
    if (const auto* outline=edit_.ActorOutlinePreview()) renderer->SetActorOutlinePreview(*outline);
    SyncKeyPreviews(edit_,*renderer);
    // A fresh static renderer starts at bind pose. Preserve actual audition
    // matrices before swapping viewport ownership; never resample a clip or
    // advance the paused signed/spring preview to reconstruct its state.
    if(audition_pose && !renderer->SetCharacterPose(*audition_pose))
    {
        status_="Placement changed but the new viewport rejected the held audition pose. Retry or undo.";
        return false;
    }
    scene_=std::move(renderer);
    editable_doors_=std::move(doors);
    rendered_geometry_revision_=edit_.GeometryRevision();
    RefreshRoutePreview();
    return true;
}

std::string EditorWorkspace::StaticGroupBlockReason(bool creating,bool need_frame)const
{
    if(!edit_.HasSource()||edit_.Project().empty_scene||(creating&&edit_.IsDirty()))
        return "Use a saved Project and committed static props; save and reopen if needed.";
    if(SavedProjectForkBusy()||environment_revision_modal_||environment_revision_pending_||scene_motion_modal_||scene_motion_pending_||
       motion_||motion_preview_springs_||audition_signed_motion_||audition_candidate_motion_||creator_project_||creator_scene_)
        return "Finish the active preview, drag, export or other review first.";
    if(edit_.SavedFidelity()!=edit_.Project().SelectedFidelity()||edit_.ActorOutlinePreview()||edit_.ActorKeyLightPreview()||edit_.ActorKeySpacePreview()||
       edit_.FaceKeyPreview()||edit_.SceneKeyLightPreview()||edit_.SceneShadowPreview()||
       edit_.SceneWindPreview()||!edit_.PresentationMoodPreview().empty())
        return "Resolve active presentation previews before duplicating or changing group history.";
    if(need_frame&&(!scene_||rendered_geometry_revision_!=edit_.GeometryRevision()||!viewport_.Width()||!viewport_.Height()||
       !bgfx::isValid(viewport_.Color())||preview_outline_supersample_||viewport_.Samples()!=1||
       !fate::editor_environment_frame::Supports(viewport_.Width(),viewport_.Height())))
        return "Static prop group requires a current supported ordinary 1x viewport.";
    return {};
}

void EditorWorkspace::ProcessStaticGroupAfterFrame(std::uint32_t completed_frame)
{
    auto pending=std::move(*static_group_pending_);static_group_pending_.reset();
    const bool placing=pending.action==StaticGroupAction::PlaceLayout;
    const bool creating=pending.action==StaticGroupAction::Duplicate||placing;
    const auto report=[&](std::string error){
        if(placing)static_prop_layout_error_=error;else if(creating)static_group_error_=error;
        status_=std::move(error);
    };
    const auto* context=ImGui::GetCurrentContext();
    if(!context||context->WithinFrameScope||(creating&&!placing&&!static_group_modal_)||
       (placing&&(!static_prop_layout_modal_||!pending.layout))||
       pending.project!=edit_.ProjectFile()||pending.geometry_revision!=edit_.GeometryRevision()||
       (pending.action==StaticGroupAction::Undo&&!edit_.NextUndoIsStaticPropGroup())||
       (pending.action==StaticGroupAction::Redo&&!edit_.NextRedoIsStaticPropGroup())){
        report("Static group request is stale or lacks a completed host frame. Recipe unchanged.");return;
    }
    if(const auto blocked=StaticGroupBlockReason(creating);!blocked.empty()){report(blocked);return;}
    bool committed=false;
    try{
        auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
        const auto camera=ObservationCamera();
        SceneViewportTarget accepted;
        const auto prepare=[&](const NativeProject& candidate,std::string& diagnostic){
            if(!PrepareScene(candidate,*renderer,doors)||doors!=editable_doors_){
                diagnostic="Static group candidate renderer or Door inventory refused. Recipe unchanged.";return false;
            }
            if(const auto* f=candidate.SelectedFidelity()){
                renderer->ApplyFidelity(*f);
                if(!renderer->SetAnimeEnabled(true)||!renderer->ApplyActorMood(*f,{})||
                   !renderer->SetSceneShadowStyle(f->EffectiveSceneShadows())||
                   !renderer->SetRampLightDirection(f->SceneKeyLight())||
                   renderer->RuntimeSupersampling()!=f->runtime_supersample||viewport_.Samples()!=f->viewport_samples){
                    diagnostic="Static group candidate selected Fidelity could not be prepared. Recipe unchanged.";return false;
                }
            }else if(candidate.anime_ramp){
                renderer->SetAnimeProfile(&*candidate.anime_ramp);renderer->SetOutlineEnabled(true);
                if(!renderer->SetAnimeEnabled(true)){
                    diagnostic="Static group candidate ramp could not be prepared. Recipe unchanged.";return false;
                }
            }
            renderer->SetCamera(camera);renderer->SetCharacterFaceLayersEnabled(preview_face_layers_);
            if(!fate::editor_environment_frame::Submit(*renderer,accepted,viewport_.Width(),viewport_.Height(),completed_frame,diagnostic)||
               accepted.Width()!=viewport_.Width()||accepted.Height()!=viewport_.Height()||
               accepted.Samples()!=viewport_.Samples()||accepted.HasStencil()!=viewport_.HasStencil()||
               accepted.DepthFormat()!=viewport_.DepthFormat()||
               !bgfx::isValid(accepted.Framebuffer())||!bgfx::isValid(accepted.DepthAttachment())||
               accepted.Framebuffer().idx==viewport_.Framebuffer().idx||accepted.Color().idx==viewport_.Color().idx||
               accepted.DepthAttachment().idx==viewport_.DepthAttachment().idx||
               !fate::editor_environment_frame::Read(*renderer,accepted,completed_frame,diagnostic)){
                if(diagnostic.empty())diagnostic="Static group candidate native view attachments or readback refused.";
                return false;
            }
            return true;
        };
        std::string error;
        if(placing){
            if(!edit_.PlaceStaticPropLayout(*pending.layout,pending.layout_mapping,pending.translation,pending.geometry_revision,error,prepare)){
                static_prop_layout_ack_=false;static_prop_layout_mapped_=false;
                report(error.empty()?"Static prop layout candidate refused. Recipe unchanged.":error+" Recipe and history unchanged.");return;
            }
        }else if(creating){
            if(!edit_.DuplicateStaticPropGroup(pending.ids,pending.translation,pending.geometry_revision,error,prepare)){
                report(error.empty()?"Static group candidate refused. Recipe unchanged.":error+" Recipe and history unchanged.");return;
            }
        }else if(!(pending.action==StaticGroupAction::Undo?edit_.Undo(&error,prepare):edit_.Redo(&error,prepare))){
            report(error.empty()?"Static group history candidate refused. Recipe unchanged.":error+" Recipe and history unchanged.");return;
        }
        committed=true;
        // Core has completed revalidating the sealed source after the actual
        // candidate frame. Adopt the same target and prepared owner only now.
        scene_.reset();scene_=std::move(renderer);editable_doors_=std::move(doors);
        rendered_geometry_revision_=edit_.GeometryRevision();viewport_.Swap(accepted);
        if(const auto* f=edit_.Project().SelectedFidelity())scene_->SetAnimeProfile(&f->ramp);
        else if(edit_.Project().anime_ramp)scene_->SetAnimeProfile(&*edit_.Project().anime_ramp);
        if(!static_selection_.empty()&&std::ranges::find(edit_.Project().static_instances,static_selection_,&NativeStaticInstance::id)==edit_.Project().static_instances.end())
            static_selection_.clear(); // Only an explicitly undone copied ID can disappear.
        // Other rows were untouched, so an existing Inspector draft is not
        // silently reset on the new geometry revision.
        static_inspector_revision_=edit_.GeometryRevision();
        if(placing){
            static_prop_layout_ack_=false;static_prop_layout_mapped_=false;
            static_prop_layout_result_="Static prop layout draft accepted after actual native frame. Use Undo or Save Recipe.";
            static_prop_layout_error_.clear();status_=static_prop_layout_result_;
        }else if(creating){
            static_group_ids_.clear();static_group_ack_=false;
            static_group_error_="Static group draft accepted after actual native frame. Use Undo or Save Recipe.";
            status_=static_group_error_;
        }else status_="Static group history accepted after actual native frame.";
        RefreshRoutePreview();
    }catch(const std::exception& e){
        // Core performs fallible validation and preflight before its commit.
        // If post-adoption presentation bookkeeping fails, never say rollback.
        report(std::string(committed?"Static group draft committed; subsequent workspace update failed: ":"Static group refused before commit: ")+e.what());
    }
}

bool EditorWorkspace::DrawStaticPropGroup(bool show_button,bool requested)
{
    const auto blocked=StaticGroupBlockReason(true);
    ImGui::BeginDisabled(!blocked.empty());
    const bool open=show_button&&ImGui::Button("Duplicate Static Prop Group...");
    ImGui::EndDisabled();
    if(show_button&&!blocked.empty()&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s",blocked.c_str());
    if((requested||open)&&blocked.empty()){
        static_group_modal_=true;static_group_ids_.clear();static_group_translation_={};
        static_group_revision_=edit_.GeometryRevision();static_group_project_=edit_.ProjectFile();
        static_group_error_.clear();static_group_ack_=false;ImGui::OpenPopup("Duplicate Static Prop Group");
    }
    if(!static_group_modal_)return false;
    if(!ImGui::BeginPopupModal("Duplicate Static Prop Group",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        static_group_modal_=false;return true;
    }
    if(close_requested_&&!static_group_pending_){
        close_requested_=false;static_group_modal_=false;static_group_ids_.clear();static_group_ack_=false;
        ImGui::CloseCurrentPopup();ImGui::EndPopup();return true;
    }
    ImGui::TextWrapped("Copy 2 to 8 committed ordinary props using their exact local immutable assets, transforms and collision settings. One unsaved Recipe draft and one Undo. No assets copied.");
    ImGui::TextWrapped("World translation in metres. Initial local bound +/-1000m, no backgrounds, manual boxes or collision partitions.");
    const bool fresh=static_group_project_==edit_.ProjectFile()&&static_group_revision_==edit_.GeometryRevision();
    const bool can_edit=blocked.empty()&&fresh&&!static_group_pending_;
    ImGui::BeginDisabled(!can_edit);
    ImGui::BeginChild("##StaticGroupRows",{440.F,190.F},ImGuiChildFlags_Borders);
    for(const auto& row:edit_.Project().static_instances){
        const bool supported=!row.presentation_background&&!row.collision_partition&&!row.collision_box;
        const auto it=std::ranges::find(static_group_ids_,row.id);bool selected=it!=static_group_ids_.end();
        ImGui::BeginDisabled(!supported||(!selected&&static_group_ids_.size()>=8));
        if(ImGui::Checkbox(row.id.c_str(),&selected)){
            if(selected)static_group_ids_.push_back(row.id);else static_group_ids_.erase(it);
            static_group_ack_=false;
        }
        ImGui::SameLine();ImGui::TextDisabled("%s | %.2f, %.2f, %.2f",supported?(row.mesh_collision?"mesh":"visual only"):"unsupported",
            row.position[0],row.position[1],row.position[2]);
        ImGui::EndDisabled();
    }
    ImGui::EndChild();
    ImGui::Text("%zu selected of 2 to 8",static_group_ids_.size());
    const char* names[]{"World X (m)","World Y (m)","World Z (m)"};
    for(unsigned axis=0;axis<3;++axis)
        if(ImGui::InputFloat(names[axis],&static_group_translation_[axis],0.F,0.F,"%.4f"))static_group_ack_=false;
    ImGui::Checkbox("Confirm exact selected props and world translation",&static_group_ack_);
    const bool valid=static_group_ids_.size()>=2&&edit_.Project().static_instances.size()+static_group_ids_.size()<=64&&
        std::ranges::all_of(static_group_translation_,[](float x){return std::isfinite(x)&&std::abs(x)<=1000.F;})&&
        static_group_translation_!=std::array<float,3>{};
    ImGui::BeginDisabled(!valid||!static_group_ack_);
    if(ImGui::Button("Duplicate selected props")){
        static_group_pending_=PendingStaticGroup{StaticGroupAction::Duplicate,static_group_revision_,static_group_project_,static_group_ids_,static_group_translation_};
    }
    ImGui::EndDisabled();ImGui::EndDisabled();
    if(!static_group_error_.empty())ImGui::TextWrapped("%s",static_group_error_.c_str());
    if(!blocked.empty())ImGui::TextDisabled("%s",blocked.c_str());
    if(!fresh&&static_group_error_.empty())ImGui::TextDisabled("Selection is stale. Close and reopen this tool.");
    ImGui::BeginDisabled(static_group_pending_.has_value());
    if(ImGui::Button("Close")){
        static_group_modal_=false;static_group_ids_.clear();static_group_ack_=false;ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();ImGui::EndPopup();return true;
}

bool EditorWorkspace::DrawStaticPropLayout(bool show_button,bool save_requested,bool place_requested)
{
    const auto save_block=StaticGroupBlockReason(true,false),place_block=StaticGroupBlockReason(true);
    if(show_button){
        ImGui::BeginDisabled(!save_block.empty());
        save_requested|=ImGui::Button("Save Prop Layout...");
        ImGui::EndDisabled();ImGui::SameLine();
        ImGui::BeginDisabled(!place_block.empty());
        place_requested|=ImGui::Button("Place Prop Layout...");
        ImGui::EndDisabled();
    }
    if((save_requested&&save_block.empty())||(place_requested&&place_block.empty())){
        static_prop_layout_modal_=true;static_prop_layout_saving_=save_requested;
        static_prop_layout_project_=edit_.ProjectFile();static_prop_layout_revision_=edit_.GeometryRevision();
        static_prop_layout_ids_.clear();static_prop_layout_path_.fill(0);static_prop_layout_sha_.fill(0);
        static_prop_layout_reviewed_.reset();static_prop_layout_mapping_.clear();static_prop_layout_anchor_={};
        static_prop_layout_result_.clear();static_prop_layout_error_.clear();
        static_prop_layout_ack_=false;static_prop_layout_mapped_=false;
        static_layout_browser_={};static_layout_browse_selection_.clear();
        ImGui::OpenPopup("Static Prop Layout");
    }
    if(!static_prop_layout_modal_)return false;
    if(!ImGui::BeginPopupModal("Static Prop Layout",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        static_prop_layout_modal_=false;return true;
    }
    const auto close=[&]{
        static_prop_layout_modal_=false;static_prop_layout_reviewed_.reset();static_prop_layout_mapping_.clear();
        static_prop_layout_ids_.clear();static_prop_layout_ack_=false;static_prop_layout_mapped_=false;
        ImGui::CloseCurrentPopup();
    };
    if(close_requested_&&!static_group_pending_){close_requested_=false;close();ImGui::EndPopup();return true;}
    const bool fresh=static_prop_layout_project_==edit_.ProjectFile()&&static_prop_layout_revision_==edit_.GeometryRevision();
    const auto& blocked=static_prop_layout_saving_?save_block:place_block;
    const bool can_edit=fresh&&blocked.empty()&&!static_group_pending_&&static_prop_layout_result_.empty();
    if(static_prop_layout_saving_){
        ImGui::TextWrapped("Save 2 to 8 committed ordinary props as a reusable unsigned local arrangement. First selected row in Recipe order is the anchor. No asset bytes, source paths, or changes to this Project.");
        ImGui::BeginDisabled(!can_edit);
        ImGui::BeginChild("##LayoutSaveRows",{500.F,185.F},ImGuiChildFlags_Borders);
        for(const auto& row:edit_.Project().static_instances){
            const bool supported=!row.presentation_background&&!row.collision_partition&&!row.collision_box;
            const auto found=std::ranges::find(static_prop_layout_ids_,row.id);bool selected=found!=static_prop_layout_ids_.end();
            ImGui::BeginDisabled(!supported||(!selected&&static_prop_layout_ids_.size()>=8));
            if(ImGui::Checkbox(row.id.c_str(),&selected)){
                if(selected)static_prop_layout_ids_.push_back(row.id);else static_prop_layout_ids_.erase(found);
                static_prop_layout_ack_=false;
            }
            ImGui::SameLine();ImGui::TextDisabled("%s | %.2f, %.2f, %.2f",supported?"ordinary prop":"unsupported",
                row.position[0],row.position[1],row.position[2]);
            ImGui::EndDisabled();
        }
        ImGui::EndChild();
        ImGui::Text("%zu selected of 2 to 8",static_prop_layout_ids_.size());
        ImGui::SetNextItemWidth(510.F);
        if(ImGui::InputText("New layout file",static_prop_layout_path_.data(),static_prop_layout_path_.size()))static_prop_layout_ack_=false;
        ImGui::TextDisabled("Fresh absolute .fate-prop-layout.json outside the source Project.");
        ImGui::Checkbox("Confirm save selected props to new unsigned layout",&static_prop_layout_ack_);
        ImGui::BeginDisabled(static_prop_layout_ids_.size()<2||!static_prop_layout_ack_||!static_prop_layout_path_[0]);
        if(ImGui::Button("Save selected prop layout")){
            try{
                const auto digest=edit_.SaveStaticPropLayout(static_prop_layout_ids_,static_prop_layout_revision_,
                    std::filesystem::u8path(static_prop_layout_path_.data()),static_prop_layout_error_);
                if(digest){
                    static_prop_layout_sha_.fill(0);std::ranges::copy(*digest,static_prop_layout_sha_.begin());
                    static_prop_layout_result_="Unsigned static prop layout saved. Source Project unchanged.";
                    status_=static_prop_layout_result_;
                }
            }catch(const std::exception& e){static_prop_layout_error_=e.what();}
        }
        ImGui::EndDisabled();ImGui::EndDisabled();
        if(!static_prop_layout_result_.empty()){
            ImGui::TextWrapped("%s",static_prop_layout_path_.data());
            ImGui::TextWrapped("Layout SHA-256: %s",static_prop_layout_sha_.data());
            if(ImGui::Button("Copy layout SHA-256"))ImGui::SetClipboardText(static_prop_layout_sha_.data());
        }
    }else{
        ImGui::TextWrapped("Open an explicitly pinned unsigned local arrangement; map each asset to an already installed exact Project-local cooked SceneAsset. No asset copies or signing. Choose a world anchor and create one unsaved Recipe draft.");
        const auto reset_review=[&]{
            static_prop_layout_reviewed_.reset();static_prop_layout_mapping_.clear();static_prop_layout_ack_=false;
            static_prop_layout_mapped_=false;static_prop_layout_error_.clear();
        };
        ImGui::BeginDisabled(!can_edit);
        ImGui::SetNextItemWidth(510.F);
        if(ImGui::InputText("Layout marker path",static_prop_layout_path_.data(),static_prop_layout_path_.size()))reset_review();
        ImGui::SameLine();
        if(ImGui::Button("Browse layout file...")){
            static_layout_browser_={};static_layout_browse_selection_.clear();
            try{
                const auto path=std::filesystem::u8path(static_prop_layout_path_.data());
                const auto directory=path.is_absolute()?path.parent_path():edit_.ProjectFolder().parent_path();
                ReadImportDirectory(static_layout_browser_,directory,false,false,".fate-prop-layout.json");
            }catch(const std::exception& e){static_layout_browser_.error=e.what();}
            ImGui::OpenPopup("Browse Prop Layout");
        }
        if(ImGui::BeginPopupModal("Browse Prop Layout",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
            if(const auto chosen=DrawImportDirectory(static_layout_browser_,static_layout_browse_selection_,false,false,".fate-prop-layout.json"))
                static_layout_browse_selection_=*chosen;
            const auto selected=static_layout_browse_selection_.u8string();
            ImGui::BeginDisabled(selected.empty()||selected.size()>=static_prop_layout_path_.size());
            if(ImGui::Button("Use layout file")){
                const std::string bytes(selected.begin(),selected.end());
                if(bytes!=static_prop_layout_path_.data()){
                    static_prop_layout_path_.fill(0);std::ranges::copy(bytes,static_prop_layout_path_.begin());reset_review();
                }
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndDisabled();ImGui::SameLine();
            if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        ImGui::SetNextItemWidth(510.F);
        if(ImGui::InputText("Expected layout SHA-256",static_prop_layout_sha_.data(),static_prop_layout_sha_.size()))reset_review();
        ImGui::BeginDisabled(!static_prop_layout_path_[0]||std::string_view(static_prop_layout_sha_.data()).size()!=64);
        if(ImGui::Button("Review exact layout marker")){
            reset_review();
            try{
                const auto path=std::filesystem::u8path(static_prop_layout_path_.data());
                const auto rel=path.lexically_relative(edit_.ProjectFolder());
                if(rel.empty()||*rel.begin()!="..")static_prop_layout_error_="Choose a layout marker outside the target Project.";
                else static_prop_layout_reviewed_=NativeEditSession::OpenStaticPropLayout(path,static_prop_layout_sha_.data(),static_prop_layout_error_);
                if(static_prop_layout_reviewed_)static_prop_layout_mapping_.resize(static_prop_layout_reviewed_->Slots().size());
            }catch(const std::exception& e){static_prop_layout_error_=e.what();}
        }
        ImGui::EndDisabled();
        if(static_prop_layout_reviewed_){
            const auto& layout=*static_prop_layout_reviewed_;
            ImGui::Text("Verified layout: %zu rows / %zu immutable asset slots",layout.Rows().size(),layout.Slots().size());
            ImGui::BeginChild("##LayoutMappingRows",{660.F,245.F},ImGuiChildFlags_Borders);
            for(std::size_t i=0;i<layout.Slots().size();++i){
                auto& form=static_prop_layout_mapping_[i];const auto& slot=layout.Slots()[i];
                ImGui::SeparatorText(("Slot "+std::to_string(i+1)+" | "+slot.asset_id).c_str());
                ImGui::TextWrapped("Manifest SHA-256: %s",slot.manifest_sha256.c_str());
                ImGui::TextWrapped("Runtime SHA-256: %s",slot.runtime_sha256.c_str());
                const auto old=form.manifest;
                const auto label="Installed manifest slot "+std::to_string(i+1);
                const auto browse="Browse slot "+std::to_string(i+1),popup="Installed SceneAsset slot "+std::to_string(i+1);
                DrawCookedAssetPicker(form.manifest,form.choices,"Project-relative installed SceneAsset",browse.c_str(),popup.c_str(),false,label.c_str());
                if(old!=form.manifest){static_prop_layout_mapped_=false;static_prop_layout_ack_=false;}
            }
            ImGui::EndChild();
            const bool all_mapped=std::ranges::all_of(static_prop_layout_mapping_,[](const auto& x){return x.manifest[0]!=0;});
            ImGui::BeginDisabled(!all_mapped);
            if(ImGui::Button("Verify installed mappings")){
                static_prop_layout_ack_=false;static_prop_layout_mapped_=false;static_prop_layout_error_.clear();
                bool valid=true;
                for(std::size_t i=0;i<layout.Slots().size();++i){
                    try{
                        const auto pin=edit_.ReviewStaticAssetRevision(std::filesystem::u8path(static_prop_layout_mapping_[i].manifest.data()),static_prop_layout_error_);
                        if(!pin||pin->manifest_sha256!=layout.Slots()[i].manifest_sha256||pin->runtime_sha256!=layout.Slots()[i].runtime_sha256){
                            static_prop_layout_error_="Slot "+std::to_string(i+1)+" must map to the exact installed asset bytes. "+static_prop_layout_error_;
                            valid=false;break;
                        }
                    }catch(const std::exception& e){static_prop_layout_error_=e.what();valid=false;break;}
                }
                static_prop_layout_mapped_=valid;
            }
            ImGui::EndDisabled();
            if(static_prop_layout_mapped_)ImGui::TextUnformatted("Exact installed asset mappings verified.");
            else ImGui::TextDisabled("Map every slot explicitly. Install missing cooked assets separately.");
            const char* anchors[]{"Anchor X (m)","Anchor Y (m)","Anchor Z (m)"};
            for(unsigned axis=0;axis<3;++axis)
                if(ImGui::InputFloat(anchors[axis],&static_prop_layout_anchor_[axis],0.F,0.F,"%.4f"))static_prop_layout_ack_=false;
            // Explicit reviewed rows, not blind slot-count confirmation.
            // The displayed world result uses the same float placement
            // addition as the core; exact decoded closure/corners are still
            // independently revalidated before the candidate frame.
            bool preview_inside_bound=true;
            ImGui::BeginChild("##ReviewedLayoutRows",{660.F,220.F},ImGuiChildFlags_Borders);
            for(std::size_t i=0;i<layout.Rows().size();++i){
                const auto& row=layout.Rows()[i];
                const auto& slot=layout.Slots().at(row.slot);
                std::array<float,3> world{};
                for(unsigned axis=0;axis<3;++axis)world[axis]=row.offset[axis]+static_prop_layout_anchor_[axis];
                preview_inside_bound&=std::ranges::all_of(world,[](float x){return std::isfinite(x)&&std::abs(x)<=1000.F;});
                ImGui::SeparatorText(("Row "+std::to_string(i+1)+" | Slot "+std::to_string(row.slot+1)+" | "+slot.asset_id).c_str());
                const auto& mapped=static_prop_layout_mapping_.at(row.slot).manifest;
                ImGui::TextWrapped("Mapped: %s",mapped[0]?mapped.data():"not mapped");
                ImGui::Text("Offset (m): %.4f, %.4f, %.4f | World (m): %.4f, %.4f, %.4f",
                    row.offset[0],row.offset[1],row.offset[2],world[0],world[1],world[2]);
                ImGui::Text("Yaw %.2f | Scale %.4f | %s | %s",row.yaw,row.scale,
                    row.mesh_collision?"mesh collision":"visual only",row.casts_scene_shadow?"casts shadow":"no shadow cast");
                if(row.color)ImGui::Text("Linear RGB: %.4f, %.4f, %.4f",(*row.color)[0],(*row.color)[1],(*row.color)[2]);
                else ImGui::TextUnformatted("Linear RGB: authored asset default");
            }
            ImGui::EndChild();
            if(!preview_inside_bound)ImGui::TextDisabled("A target row is outside the +/-1000m placement bound.");
            ImGui::Checkbox("Confirm exact layout, mappings and world anchor",&static_prop_layout_ack_);
            const bool valid=preview_inside_bound&&static_prop_layout_mapped_&&static_prop_layout_ack_&&edit_.Project().static_instances.size()+layout.Rows().size()<=64&&
                std::ranges::all_of(static_prop_layout_anchor_,[](float x){return std::isfinite(x)&&std::abs(x)<=1000.F;});
            ImGui::BeginDisabled(!valid);
            if(ImGui::Button("Place reviewed prop layout")){
                try{
                    PendingStaticGroup pending{StaticGroupAction::PlaceLayout,static_prop_layout_revision_,static_prop_layout_project_,{},static_prop_layout_anchor_};
                    pending.layout=layout;
                    for(std::size_t i=0;i<static_prop_layout_mapping_.size();++i)
                        pending.layout_mapping.push_back({i,std::filesystem::u8path(static_prop_layout_mapping_[i].manifest.data())});
                    static_group_pending_=std::move(pending);
                }catch(const std::exception& e){static_prop_layout_error_=e.what();}
            }
            ImGui::EndDisabled();
        }
        ImGui::EndDisabled();
    }
    if(!static_prop_layout_result_.empty())ImGui::TextWrapped("%s",static_prop_layout_result_.c_str());
    if(!static_prop_layout_error_.empty())ImGui::TextWrapped("%s",static_prop_layout_error_.c_str());
    if(!blocked.empty()&&static_prop_layout_result_.empty())ImGui::TextDisabled("%s",blocked.c_str());
    if(!fresh&&static_prop_layout_result_.empty())ImGui::TextDisabled("Layout form is stale. Reopen the tool.");
    ImGui::BeginDisabled(static_group_pending_.has_value());
    if(ImGui::Button("Close"))close();
    ImGui::EndDisabled();ImGui::EndPopup();return true;
}

bool EditorWorkspace::DrawStaticRevision(const NativeStaticInstance& instance)
{
    const bool blocked=edit_.IsDirty()||drag_.has_value()||export_.Running()||instance.collision_box||instance.collision_partition||instance.presentation_background;
    ImGui::BeginDisabled(blocked);
    if(ImGui::Button("Replace Reviewed Static Asset...")){
        static_revision_id_=instance.id;static_revision_project_=edit_.ProjectFile();static_revision_error_.clear();
        static_revision_manifest_.fill('\0');static_revision_choices_.clear();static_revision_new_.reset();
        static_revision_old_=edit_.CurrentStaticAssetRevision(instance.id,static_revision_error_);
        ImGui::OpenPopup("Reviewed Static Asset Replacement");
    }
    ImGui::EndDisabled();
    if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)&&blocked)ImGui::SetTooltip("Use a saved ordinary static instance. Box, partition and background require separate collision review.");
    if(!ImGui::BeginPopupModal("Reviewed Static Asset Replacement",nullptr,ImGuiWindowFlags_AlwaysAutoResize))return false;
    bool applied=false;
    ImGui::TextWrapped("Replace only %s, preserving ID, transform, color, shadow and collision mode. Mesh bounds must match. Apply stages a Recipe edit; Save publishes it. No asset files are rewritten.",static_revision_id_.c_str());
    const auto unchanged=static_revision_project_==edit_.ProjectFile()&&static_revision_id_==instance.id&&!blocked;
    if(!unchanged)ImGui::TextDisabled("Selection or saved state changed; close and review again.");
    const auto show=[](const char* label,const auto& r){if(r){ImGui::TextUnformatted(label);ImGui::TextWrapped("%s",r->manifest.generic_string().c_str());ImGui::TextWrapped("Manifest SHA-256: %s",r->manifest_sha256.c_str());ImGui::TextWrapped("GLB SHA-256: %s",r->runtime_sha256.c_str());}};
    show("Current revision",static_revision_old_);
    ImGui::BeginDisabled(!unchanged||!static_revision_old_);
    DrawCookedAssetPicker(static_revision_manifest_,static_revision_choices_,"Project-relative reviewed SceneAsset manifest","Browse replacement assets","Static revision choices",false);
    const auto chosen=std::filesystem::u8path(static_revision_manifest_.data());if(static_revision_new_&&static_revision_new_->manifest!=chosen)static_revision_new_.reset();
    if(ImGui::Button("Review candidate hashes"))static_revision_new_=edit_.ReviewStaticAssetRevision(chosen,static_revision_error_);
    show("Candidate revision (observed hashes; Apply runs full loader)",static_revision_new_);
    ImGui::BeginDisabled(!static_revision_new_||!static_revision_old_||static_revision_new_==static_revision_old_);
    if(ImGui::Button("Apply reviewed static replacement")){
        if(edit_.ReplaceReviewedStaticAsset(static_revision_id_,*static_revision_old_,*static_revision_new_,static_revision_error_)){
            applied=true;ImGui::CloseCurrentPopup();if(SyncStaticGeometry())status_="Reviewed static replacement staged. Use Undo or Save.";
        }
    }
    ImGui::EndDisabled();ImGui::EndDisabled();
    if(!static_revision_error_.empty())ImGui::TextWrapped("%s",static_revision_error_.c_str());
    if(ImGui::Button("Close"))ImGui::CloseCurrentPopup();
    ImGui::EndPopup();return applied;
}

void EditorWorkspace::DrawStaticPlacement()
{
    if (!edit_.HasSource() || edit_.Project().empty_scene) return;
    ImGui::BeginDisabled(drag_.has_value());
    if (ImGui::Button("Place Static Asset")) ImGui::OpenPopup("Static Scene Placement");
    ImGui::EndDisabled();
    if (!ImGui::BeginPopupModal("Static Scene Placement",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    DrawRawAssetImport(ImportRole::StaticProp);
    ImGui::SeparatorText("Already imported");
    ImGui::TextUnformatted("Choose a verified asset and its position in meters.");
    DrawSceneAssetPicker();
    ImGui::SetNextItemWidth(370.F);
    ImGui::InputFloat3("Placement XYZ",placement_position_.data(),"%.2f");
    const auto count=edit_.Project().static_instances.size();
    ImGui::Text("%zu static placements",count);
    ImGui::BeginDisabled(!environment_manifest_[0] || count>=64);
    if (ImGui::Button("Add Placement"))
    {
        std::string error;
        if (edit_.PlaceStaticInstance(std::filesystem::u8path(environment_manifest_.data()),placement_position_,error))
        {
            const auto& placed=edit_.Project().static_instances.back();
            if (SyncStaticGeometry()) status_="Placed " + placed.id + ". Use Undo or Save.";
            ImGui::CloseCurrentPopup();
        }
        else status_=std::move(error);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    if (!status_.empty()) ImGui::TextWrapped("%s",status_.c_str());
    ImGui::EndPopup();
}

void EditorWorkspace::FillStaticTransformDraft(const NativeStaticInstance& instance)
{
    static_edit_position_=instance.position;
    static_edit_yaw_=instance.yaw_degrees;
    static_edit_scale_=instance.uniform_scale;
    static_edit_box_=instance.collision_box.value_or(StaticCollisionBox{});
    static_edit_color_=instance.base_color_linear.value_or(std::array{0.125F,0.75F,0.5F});
    static_inspector_revision_=edit_.GeometryRevision();
}

void EditorWorkspace::DrawFaceLayerMaterialEditor()
{
    if (!edit_.HasSource() || !edit_.Project().character) return;
    namespace fs=std::filesystem;
    const bool blocked=edit_.IsDirty() || drag_.has_value();
    ImGui::BeginDisabled(blocked);
    if (ImGui::Button("Bind character material profile"))
    {
        character_profile_path_.fill('\0');
        character_profile_choices_.clear();
        character_profile_error_.clear();
        const auto root=edit_.ProjectFolder();
        std::error_code ec;
        const fs::recursive_directory_iterator end;
        fs::recursive_directory_iterator it(root,fs::directory_options::skip_permission_denied,ec);
        for (unsigned seen=0; !ec && it!=end && seen<4096 && character_profile_choices_.size()<128;
            it.increment(ec),++seen)
        {
            if (it.depth()>=7) it.disable_recursion_pending();
            std::error_code status;
            if (!fs::is_regular_file(it->symlink_status(status))) continue;
            const auto name=it->path().lexically_relative(root).generic_u8string();
            if (!name.ends_with(u8".material.json") || name.size()>=character_profile_path_.size()) continue;
            character_profile_choices_.emplace_back(name.begin(),name.end());
        }
        std::ranges::sort(character_profile_choices_);
        ImGui::OpenPopup("Character material profile");
    }
    ImGui::EndDisabled();
    if (ImGui::BeginPopupModal("Character material profile",nullptr,ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("Choose an authored profile already inside the Project folder.");
        ImGui::SetNextItemWidth(420.F);
        ImGui::InputTextWithHint("Profile","Project-relative JSON",character_profile_path_.data(),
                                 character_profile_path_.size());
        ImGui::SameLine();
        if (ImGui::Button("Browse")) ImGui::OpenPopup("Material profiles");
        if (ImGui::BeginPopup("Material profiles"))
        {
            if (character_profile_choices_.empty()) ImGui::TextDisabled("No local .material.json files found.");
            for (const auto& name:character_profile_choices_)
                if (ImGui::Selectable(name.c_str()))
                {
                    character_profile_path_.fill('\0');
                    std::ranges::copy(name,character_profile_path_.begin());
                }
            ImGui::EndPopup();
        }
        ImGui::BeginDisabled(blocked || !character_profile_path_[0]);
        if (ImGui::Button("Validate and bind profile"))
        {
            auto renderer=std::make_unique<SceneRenderer>();
            std::vector<std::size_t> doors;
            const std::string_view path(character_profile_path_.data());
            const std::u8string unicode_path(path.begin(),path.end());
            auto next=edit_.BindCharacterMaterialProfile(fs::path(unicode_path),character_profile_error_,
                [&](const NativeProject& candidate,std::string& error) {
                    if (PrepareScene(candidate,*renderer,doors)) return true;
                    error="The viewport could not load the profile; the Project was not changed.";
                    return false;
                });
            if (next)
            {
                AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                status_="Character material profile verified and Project saved.";
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        if (!character_profile_error_.empty()) ImGui::TextWrapped("%s",character_profile_error_.c_str());
        ImGui::EndPopup();
    }
    const auto& project=edit_.Project();
    if (project.character_material_sha256.empty()) return;
    const auto& slots=project.character->materials;
    ImGui::BeginDisabled(edit_.IsDirty() || drag_.has_value());
    if (ImGui::Button("Edit eye-line materials"))
    {
        face_layer_draft_={};
        face_layer_error_.clear();
        for (const auto& slot : slots)
        {
            if (slot.face_layer==FaceLayerRole::BangsOccluder) face_layer_draft_.bangs.push_back(slot.name);
            if (slot.face_layer==FaceLayerRole::RevealLine) face_layer_draft_.lines.push_back(slot.name);
        }
        ImGui::OpenPopup("Eye-line material roles");
    }
    ImGui::EndDisabled();
    if (!ImGui::BeginPopupModal("Eye-line material roles",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Only matching slots from the current character profile are shown.");
    ImGui::TextUnformatted("Choose both roles, or clear both. Apply saves a new material revision.");
    const auto options=[&](const char* title,FaceLayerRole role,std::vector<std::string>& selected) {
        ImGui::SeparatorText(title);
        ImGui::PushID(title);
        unsigned count=0;
        for (const auto& slot : slots)
        {
            if (!CanUseCharacterFaceLayerRole(slot,role)) continue;
            ++count;
            ImGui::PushID(slot.name.c_str());
            const auto it=std::ranges::find(selected,slot.name);
            bool checked=it!=selected.end();
            if (ImGui::Checkbox("##UseSlot",&checked))
            {
                if (checked) selected.push_back(slot.name);
                else selected.erase(it);
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(slot.name.c_str());
            ImGui::PopID();
        }
        if (!count) ImGui::TextDisabled("No matching material slots.");
        ImGui::PopID();
    };
    ImGui::BeginChild("##EyeLineMaterialSlots",{525.F,270.F},ImGuiChildFlags_Borders);
    options("Front bangs · cutout Hair",FaceLayerRole::BangsOccluder,face_layer_draft_.bangs);
    options("Reveal lines · blended Eye or Line",FaceLayerRole::RevealLine,face_layer_draft_.lines);
    ImGui::EndChild();
    if (!face_layer_error_.empty()) ImGui::TextWrapped("%s",face_layer_error_.c_str());
    ImGui::BeginDisabled(face_layer_draft_.bangs.empty()!=face_layer_draft_.lines.empty() || edit_.IsDirty());
    if (ImGui::Button("Apply material roles"))
    {
        auto renderer=std::make_unique<SceneRenderer>();
        std::vector<std::size_t> doors;
        auto next=edit_.ConfigureCharacterFaceLayers(face_layer_draft_,face_layer_error_,
            [&](const NativeProject& candidate,std::string& error) {
                if (PrepareScene(candidate,*renderer,doors)) return true;
                error="The viewport could not load the material revision; the Project was not changed.";
                return false;
            });
        if (next)
        {
            AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
            status_="Saved the character material role revision. Alt+E compares the eye-line effect.";
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void EditorWorkspace::DrawCharacterBaseColorEditor()
{
    if (!edit_.HasSource() || !edit_.Project().character || edit_.Project().character_material_sha256.empty()) return;
    const auto& materials=edit_.Project().character->materials;
    const auto load=[&](const CharacterMaterial& material) {
        color_material_slot_=material.name;
        color_material_enabled_=material.authored_base_rgb.has_value();
        std::copy_n(material.base_color.begin(),3,color_material_draft_.begin());
        artist_region_draft_.fill('\0');
        if (material.region.empty() || ValidArtistMaterialRegion(material.region))
            std::copy(material.region.begin(),material.region.end(),artist_region_draft_.begin());
    };
    ImGui::BeginDisabled(edit_.IsDirty() || drag_.has_value() || materials.empty());
    if (ImGui::Button("Edit character base color"))
    {
        load(materials.front());
        color_material_error_.clear();
        ImGui::OpenPopup("Character base color");
    }
    ImGui::EndDisabled();
    if (!ImGui::BeginPopupModal("Character base color",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Edit signed linear RGB; imported texture and alpha stay unchanged.");
    if (ImGui::BeginCombo("Material slot",color_material_slot_.c_str()))
    {
        for (const auto& material:materials)
            if (ImGui::Selectable(material.name.c_str(),material.name==color_material_slot_)) load(material);
        ImGui::EndCombo();
    }
    const auto selected=std::ranges::find(materials,color_material_slot_,&CharacterMaterial::name);
    if (selected!=materials.end())
    {
        ImGui::Text("Semantic: %s / %s",selected->semantic.c_str(),selected->region.c_str());
        ImGui::Text("Imported alpha (read only): %.3f",selected->base_color[3]);
        ImGui::Checkbox("Override imported base RGB",&color_material_enabled_);
        ImGui::BeginDisabled(!color_material_enabled_);
        ImGui::ColorEdit3("Linear RGB",color_material_draft_.data(),
            ImGuiColorEditFlags_Float | ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_InputRGB);
        ImGui::EndDisabled();
        const auto proposed=color_material_enabled_ ? std::optional{color_material_draft_} : std::nullopt;
        ImGui::BeginDisabled(edit_.IsDirty() || drag_.has_value() || proposed==selected->authored_base_rgb);
        if (ImGui::Button("Apply color revision"))
        {
            auto renderer=std::make_unique<SceneRenderer>();
            std::vector<std::size_t> doors;
            auto next=edit_.ConfigureCharacterBaseColor(color_material_slot_,proposed,color_material_error_,
                [&](const NativeProject& candidate,std::string& error) {
                    if (PrepareScene(candidate,*renderer,doors)) return true;
                    error="The viewport could not load the color revision; the Project was not changed.";
                    return false;
                });
            if (next)
            {
                AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                status_="Saved character color revision; original imported asset and alpha are unchanged.";
                ImGui::CloseCurrentPopup();
                // Adopting the project invalidates the old selected material
                // iterator. Do not draw the region or color widgets from it.
                ImGui::EndDisabled();
                ImGui::EndPopup();
                return;
            }
        }
        ImGui::EndDisabled();
        ImGui::SeparatorText("Artist material group");
        const bool region_editable=selected->region.empty()||ValidArtistMaterialRegion(selected->region);
        if (!region_editable)
            ImGui::TextWrapped("Built-in semantic region is protected.");
        else
        {
            ImGui::TextWrapped("An explicit Artist.name can select a signed material Ramp override. Empty uses the semantic default.");
            ImGui::SetNextItemWidth(285.F);
            ImGui::InputText("Artist region",artist_region_draft_.data(),artist_region_draft_.size());
            const std::string proposed_region{artist_region_draft_.data()};
            const bool valid_region=proposed_region.empty()||ValidArtistMaterialRegion(proposed_region);
            if (!valid_region)
                ImGui::TextColored(ImVec4(1.F,.55F,.45F,1.F),"Invalid: use Artist.Name (ASCII letters, digits, _ or -).");
            else if (proposed_region.empty())
                ImGui::TextUnformatted("Semantic default (no artist group)");
            else if (const auto* fidelity=edit_.Project().SelectedFidelity())
            {
                const bool exact=std::ranges::any_of(fidelity->ramp.overrides,[&](const auto& entry){
                    return entry.semantic==selected->semantic && entry.region==proposed_region;
                });
                ImGui::TextUnformatted(exact?"Exact signed Ramp override":"Semantic/default Ramp fallback");
            }
            ImGui::BeginDisabled(edit_.IsDirty()||drag_.has_value()||
                proposed_region==selected->region||!valid_region);
            if (ImGui::Button("Apply artist region"))
            {
                auto renderer=std::make_unique<SceneRenderer>();
                std::vector<std::size_t> doors;
                auto next=edit_.ConfigureCharacterArtistRegion(color_material_slot_,proposed_region,color_material_error_,
                    [&](const NativeProject& candidate,std::string& error) {
                        if (PrepareScene(candidate,*renderer,doors)) return true;
                        error="The viewport could not load the artist material region; the Project was not changed.";
                        return false;
                    });
                if(next)
                {
                    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                    status_="Saved signed artist region; original asset, texture, alpha and semantic are unchanged.";
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::EndDisabled();
        }
    }
    if (!color_material_error_.empty()) ImGui::TextWrapped("%s",color_material_error_.c_str());
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void EditorWorkspace::DrawCharacterEyeOverlayEditor(bool show_button,bool requested)
{
    if(!edit_.HasSource()||!edit_.Project().character||edit_.Project().character_material_sha256.empty())return;
    const bool blocked=edit_.IsDirty()||drag_.has_value()||export_.Running();
    ImGui::BeginDisabled(blocked);
    const bool open=show_button&&ImGui::Button("Edit eye overlay order");
    ImGui::EndDisabled();
    if((open||requested)&&!blocked)
    {
        eye_overlay_original_=edit_.CurrentCharacterEyeOverlayDraft();
        eye_overlay_rows_.clear();eye_overlay_error_.clear();
        for(auto& slot:edit_.CharacterEyeOverlayRows())
        {
            EyeOverlayEditorRow row;
            row.source=std::move(slot);
            if(row.source.current)
            {
                row.enabled=true;
                const auto& group=row.source.current->group;
                std::copy_n(group.begin(),std::min(group.size(),row.group.size()-1),row.group.begin());
                row.rank=row.source.current->rank;
            }
            eye_overlay_rows_.push_back(std::move(row));
        }
        ImGui::OpenPopup("Eye overlay order");
    }
    if(!ImGui::BeginPopupModal("Eye overlay order",nullptr,ImGuiWindowFlags_AlwaysAutoResize))return;
    ImGui::TextWrapped("Primary character only. A ranked group draws back-to-front by rank (0 first). Give at least two eligible material slots the same group and distinct ranks. Ordinary alpha, depth and reveal/stencil are unchanged.");
    ImGui::Text("Bound runtime asset: %.12s",eye_overlay_original_.asset_sha256.c_str());
    ImGui::TextUnformatted(eye_overlay_original_.ranked.empty()?"Current: ordinary v1":"Current: explicit v2");
    ImGui::BeginChild("Eye material rows",ImVec2(600.F,390.F),true);
    for(std::size_t i=0;i<eye_overlay_rows_.size();++i)
    {
        auto& row=eye_overlay_rows_[i];
        ImGui::PushID(static_cast<int>(i));
        ImGui::Text("%s (%s / %s)",row.source.slot.c_str(),row.source.semantic.c_str(),row.source.region.c_str());
        if(!row.source.owner)ImGui::TextWrapped("%s",row.source.eligibility.c_str());
        else
        {
            ImGui::TextDisabled("One primitive, indexed UV0, eligible textured alpha blend");
            ImGui::Checkbox("Ranked",&row.enabled);ImGui::SameLine();
            ImGui::BeginDisabled(!row.enabled);
            ImGui::SetNextItemWidth(220.F);
            ImGui::InputTextWithHint("Group","Explicit group (e.g. Eye.L)",row.group.data(),row.group.size());
            ImGui::SameLine();
            ImGui::SetNextItemWidth(80.F);
            // Pinned ImGui defaults scalar keyboard edits to deferred
            // commit. This draft must validate the visible rank in the same
            // frame, including when the next click is Apply.
            ImGui::PushItemFlag(ImGuiItemFlags_LiveEditOnInputScalar,true);
            ImGui::InputInt("Rank",&row.rank,0);
            ImGui::PopItemFlag();
            ImGui::EndDisabled();
        }
        ImGui::Separator();ImGui::PopID();
    }
    ImGui::EndChild();
    if(ImGui::Button("Reset draft to saved order"))
    {
        for(auto& row:eye_overlay_rows_)
        {
            row.enabled=row.source.current.has_value();row.group.fill('\0');row.rank=0;
            if(row.source.current)
            {
                const auto& group=row.source.current->group;
                std::copy_n(group.begin(),std::min(group.size(),row.group.size()-1),row.group.begin());
                row.rank=row.source.current->rank;
            }
        }
        eye_overlay_error_.clear();
    }
    ImGui::SameLine();
    if(ImGui::Button("Clear all ranking (draft v1)"))
    {
        for(auto& row:eye_overlay_rows_)row.enabled=false;
        eye_overlay_error_.clear();
    }
    auto proposed=eye_overlay_original_;proposed.ranked.clear();
    for(const auto& row:eye_overlay_rows_)if(row.enabled)
        proposed.ranked.emplace_back(row.source.slot,CharacterEyeOverlayStack{row.group.data(),row.rank});
    // Cheap UI shape validation; exact UV, owner and signed disk closure
    // are independently checked by the API on Apply.
    std::vector<fate::npr::OverlayDrawOrder> records;
    bool valid=proposed.asset_sha256==edit_.Project().character_runtime_sha256&&
        proposed.profile_sha256==edit_.Project().character_material_sha256;
    for(const auto& [slot,stack]:proposed.ranked)
    {
        const auto row=std::ranges::find_if(eye_overlay_rows_,[&](const auto& item){return item.source.slot==slot;});
        if(row==eye_overlay_rows_.end()||!row->source.owner){valid=false;break;}
        records.push_back({*row->source.owner,0.F,stack.group,stack.rank});
    }
    valid=valid&&fate::npr::OrderActorOverlayDraws(records).has_value();
    // Display the actual committed draft values, independently of temporary
    // text-widget buffers/focus. This gives artists explicit confirmation
    // of the named group and rank that will be validated on Apply.
    ImGui::Text("Draft ranked slots: %zu",proposed.ranked.size());
    constexpr std::size_t summary_limit=6;
    for(std::size_t i=0;i<std::min(summary_limit,proposed.ranked.size());++i)
    {
        const auto& [slot,stack]=proposed.ranked[i];
        ImGui::TextWrapped("Draft %s | group=%s | rank=%d",slot.c_str(),stack.group.c_str(),stack.rank);
    }
    if(proposed.ranked.size()>summary_limit)ImGui::TextDisabled("%zu additional ranked slots (see material rows)",proposed.ranked.size()-summary_limit);
    ImGui::TextUnformatted(valid?"Draft order valid":"Draft order invalid");
    if(!valid)ImGui::TextWrapped("Use the exact open profile, valid group names, at least two owners per group and unique ranks 0–15.");
    ImGui::TextWrapped("Apply creates an immutable, verified sibling profile and saves the Project link. Cancel/reset affects only this draft. A saved revision is not a scene Undo step; its previous profile remains immutable. To restore ordinary order, clear all ranking and apply a new revision.");
    ImGui::BeginDisabled(!valid||blocked||proposed==eye_overlay_original_);
    if(ImGui::Button(proposed.ranked.empty()?"Apply ordinary v1 revision":"Apply explicit v2 revision"))
    {
        auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
        auto next=edit_.ConfigureCharacterEyeOverlayDraft(proposed,eye_overlay_error_,
            [&](const NativeProject& candidate,std::string& error){
                if(PrepareScene(candidate,*renderer,doors))return true;
                error="The viewport could not load the eye overlay revision; Project unchanged.";return false;
            });
        if(next)
        {
            AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
            status_="Saved explicit eye overlay material revision; previous profile and character asset unchanged.";
            ImGui::CloseCurrentPopup();ImGui::EndDisabled();ImGui::EndPopup();return;
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();
    if(!eye_overlay_error_.empty())ImGui::TextWrapped("%s",eye_overlay_error_.c_str());
    ImGui::EndPopup();
}

void EditorWorkspace::DrawCharacterRampNormalGuideEditor()
{
    if(!edit_.HasSource()||!edit_.Project().character||edit_.Project().character_material_sha256.empty())return;
    const auto eligible=edit_.CharacterRampNormalGuideSlots();
    const auto load=[&](const std::string& slot) {
        ramp_guide_slot_=slot;
        const auto saved=edit_.CurrentCharacterRampNormalGuide(slot);
        ramp_guide_enabled_=saved.has_value();
        ramp_guide_draft_=saved.value_or(NativeEditSession::RampNormalGuideSetting{});
        ramp_guide_error_.clear();
    };
    ImGui::BeginDisabled(edit_.IsDirty()||drag_.has_value()||eligible.empty());
    if(ImGui::Button("Edit ramp normal guide"))
    {
        load(eligible.front());ImGui::OpenPopup("Ramp normal guide");
    }
    ImGui::EndDisabled();
    if(!ImGui::BeginPopupModal("Ramp normal guide",nullptr,ImGuiWindowFlags_AlwaysAutoResize))return;
    ImGui::TextWrapped("Guide the selected material's cel ramp without changing its geometric normals, outlines, or hair highlights.");
    ImGui::SetNextItemWidth(285.F);
    if(ImGui::BeginCombo("Material slot",ramp_guide_slot_.c_str()))
    {
        for(const auto& slot:eligible)if(ImGui::Selectable(slot.c_str(),slot==ramp_guide_slot_))load(slot);
        ImGui::EndCombo();
    }
    if(std::ranges::find(eligible,ramp_guide_slot_)!=eligible.end())
    {
        const auto& actor=*edit_.Project().character;
        const auto slot=std::ranges::find(actor.materials,ramp_guide_slot_,&CharacterMaterial::name);
        if(slot!=actor.materials.end())ImGui::Text("Semantic: %s / %s",slot->semantic.c_str(),slot->region.c_str());
        ImGui::Checkbox("Enable diffuse ramp guide",&ramp_guide_enabled_);
        ImGui::BeginDisabled(!ramp_guide_enabled_);
        ImGui::SetNextItemWidth(285.F);
        ImGui::SliderFloat3("Local direction",ramp_guide_draft_.direction.data(),-1.F,1.F,"%.3f");
        ImGui::SetNextItemWidth(285.F);
        ImGui::SliderFloat("Strength",&ramp_guide_draft_.strength,0.F,1.F,"%.3f");
        ImGui::SetNextItemWidth(285.F);
        const auto nodes=edit_.CharacterRampNormalGuideNodes();
        if(ImGui::BeginCombo("Direction space",ramp_guide_draft_.node.empty()?"Actor local":ramp_guide_draft_.node.c_str()))
        {
            if(ImGui::Selectable("Actor local (no rig node)",ramp_guide_draft_.node.empty()))ramp_guide_draft_.node.clear();
            ImGui::Separator();
            ImGuiListClipper clip;
            clip.Begin(static_cast<int>(nodes.size()));
            while(clip.Step())for(int i=clip.DisplayStart;i<clip.DisplayEnd;++i)
            {
                ImGui::PushID(i);
                if(ImGui::Selectable(nodes[i].c_str(),nodes[i]==ramp_guide_draft_.node))ramp_guide_draft_.node=nodes[i];
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        if(ImGui::Button("Reset to geometric shading"))
        {
            // Draft only. Apply below is the sole persistent operation.
            ramp_guide_enabled_=false;ramp_guide_draft_=NativeEditSession::RampNormalGuideSetting{};
        }
        const bool zero=ramp_guide_draft_.strength==0.F;
        const auto proposed=ramp_guide_enabled_&&!zero?std::optional{ramp_guide_draft_}:std::nullopt;
        const auto previous=edit_.CurrentCharacterRampNormalGuide(ramp_guide_slot_);
        CharacterRampNormalGuide decoded{ramp_guide_draft_.direction,ramp_guide_draft_.strength,{}};
        bool valid=!proposed||ValidRampNormalGuide(decoded);
        if(proposed&&!ramp_guide_draft_.node.empty())
        {
            const auto node=std::ranges::find(actor.node_names,ramp_guide_draft_.node);
            valid=valid&&node!=actor.node_names.end()&&std::ranges::find(nodes,ramp_guide_draft_.node)!=nodes.end();
            if(valid)
            {
                decoded.node=static_cast<std::uint32_t>(node-actor.node_names.begin());
                constexpr std::array<float,16> identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
                auto active=decoded;active.strength=1.F;
                valid=ResolveRampNormalGuide(active,identity.data(),actor.bind_world)[3]>0.F;
            }
        }
        if(!valid)ImGui::TextColored(ImVec4(1.F,.55F,.45F,1.F),"Choose a valid nonzero direction, strength in [0,1] and valid rig node.");
        else if(!proposed)ImGui::TextUnformatted("No guide: normal geometry supplies the diffuse ramp.");
        ImGui::TextWrapped("All three NPR styles use their own palette. Only the guide binding is saved; strength zero removes it.");
        ImGui::BeginDisabled(edit_.IsDirty()||drag_.has_value()||!valid||proposed==previous);
        if(ImGui::Button("Apply ramp guide revision"))
        {
            auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
            auto next=edit_.ConfigureCharacterRampNormalGuide(ramp_guide_slot_,proposed,ramp_guide_error_,
                [&](const NativeProject& candidate,std::string& error){
                    if(PrepareScene(candidate,*renderer,doors))return true;
                    error="The viewport could not load the ramp guide revision; the Project was not changed.";return false;
                });
            if(next)
            {
                AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                status_="Saved signed ramp normal guide revision; original asset and outline normals unchanged.";
                ImGui::CloseCurrentPopup();
                ImGui::EndDisabled();ImGui::EndPopup();return;
            }
        }
        ImGui::EndDisabled();
    }
    if(!ramp_guide_error_.empty())ImGui::TextWrapped("%s",ramp_guide_error_.c_str());
    ImGui::SameLine();if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void EditorWorkspace::DrawCharacterFacePaintedShadowEditor()
{
    if (!edit_.HasSource() || !edit_.Project().character || edit_.Project().character_material_sha256.empty()) return;
    const auto& materials=edit_.Project().character->materials;
    const auto eligible=[](const CharacterMaterial& material) {
        return material.semantic=="Skin" && material.region=="Face" && material.face_field.has_value();
    };
    const auto load=[&](const CharacterMaterial& material) {
        face_paint_slot_=material.name;
        face_paint_enabled_=material.face_field->painted_shadow.has_value();
        face_paint_draft_=material.face_field->painted_shadow.value_or(CharacterFacePaintedShadow{0.F,{.55F,.08F,0.F}});
    };
    const auto first=std::ranges::find_if(materials,eligible);
    ImGui::BeginDisabled(edit_.IsDirty() || drag_.has_value() || first==materials.end());
    if (ImGui::Button("Edit painted face shadow"))
    {
        load(*first);
        face_paint_error_.clear();
        ImGui::OpenPopup("Painted face shadow");
    }
    ImGui::EndDisabled();
    if (!ImGui::BeginPopupModal("Painted face shadow",nullptr,ImGuiWindowFlags_AlwaysAutoResize))return;
    ImGui::TextUnformatted("Use the signed Face atlas blue channel. Red/green directional SDF stay unchanged.");
    if (ImGui::BeginCombo("Face material",face_paint_slot_.c_str()))
    {
        for (const auto& material:materials)
            if(eligible(material)&&ImGui::Selectable(material.name.c_str(),material.name==face_paint_slot_))load(material);
        ImGui::EndCombo();
    }
    const auto selected=std::ranges::find(materials,face_paint_slot_,&CharacterMaterial::name);
    if(selected!=materials.end()&&eligible(*selected))
    {
        ImGui::Checkbox("Enable painted shadow",&face_paint_enabled_);
        ImGui::BeginDisabled(!face_paint_enabled_);
        ImGui::SliderFloat("Strength",&face_paint_draft_.strength,0.F,1.F,"%.3f");
        ImGui::ColorEdit3("Linear shadow multiplier",face_paint_draft_.tint_linear.data(),
            ImGuiColorEditFlags_Float|ImGuiColorEditFlags_DisplayRGB|ImGuiColorEditFlags_InputRGB);
        ImGui::EndDisabled();
        const auto proposed=face_paint_enabled_?std::optional{face_paint_draft_}:std::nullopt;
        ImGui::BeginDisabled(edit_.IsDirty()||drag_.has_value()||proposed==selected->face_field->painted_shadow);
        if(ImGui::Button("Apply face shadow revision"))
        {
            auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
            auto next=edit_.ConfigureCharacterFacePaintedShadow(face_paint_slot_,proposed,face_paint_error_,
                [&](const NativeProject& candidate,std::string& error) {
                    if(PrepareScene(candidate,*renderer,doors))return true;
                    error="The viewport could not load the face shadow revision; the Project was not changed.";return false;
                });
            if(next)
            {
                AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                status_="Saved painted face shadow revision; signed atlas and directional field unchanged.";
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndDisabled();
    }
    if(!face_paint_error_.empty())ImGui::TextWrapped("%s",face_paint_error_.c_str());
    ImGui::SameLine();
    if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void EditorWorkspace::DrawCharacterGarmentSolverEditor()
{
    if (!edit_.HasSource() || !edit_.Project().character || edit_.Project().character_material_sha256.empty()) return;
    const auto& actor=*edit_.Project().character;
    if (actor.garment_contacts.empty()) return;
    const auto load=[&](const CharacterGarmentContact& binding) {
        garment_solver_slot_=actor.materials.at(binding.material_slot).name;
        garment_solver_physical_=binding.jolt_cloth;
        garment_solver_excursion_=binding.jolt_max_skin_distance_metres;
        garment_fabric_=binding.jolt_fabric_material;
        garment_waist_guide_=!binding.jolt_waist_follow_nodes.empty();
        garment_cage_path_.fill(0);
        const auto index=static_cast<std::size_t>(&binding-actor.garment_contacts.data());
        garment_waist_suggestion_=NativeCharacterCloth::SuggestWaistGuideNodes(actor,index);
        if(garment_waist_guide_){
            std::vector<std::string> saved;
            for(auto n:binding.jolt_waist_follow_nodes)saved.push_back(actor.node_names.at(n));
            garment_waist_suggestion_=std::move(saved);
        }
    };
    ImGui::BeginDisabled(edit_.IsDirty() || drag_.has_value());
    if (ImGui::Button("Edit garment solver"))
    {
        load(actor.garment_contacts.front());
        garment_solver_error_.clear();
        ImGui::OpenPopup("Garment solver");
    }
    ImGui::EndDisabled();
    if (!ImGui::BeginPopupModal("Garment solver",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Select the solver for an existing garment collision binding.");
    if (ImGui::BeginCombo("Cloth material",garment_solver_slot_.c_str()))
    {
        for (const auto& binding:actor.garment_contacts)
        {
            const auto& name=actor.materials.at(binding.material_slot).name;
            if (ImGui::Selectable(name.c_str(),name==garment_solver_slot_)) load(binding);
        }
        ImGui::EndCombo();
    }
    const auto selected=std::ranges::find_if(actor.garment_contacts,[&](const auto& binding) {
        return actor.materials.at(binding.material_slot).name==garment_solver_slot_;
    });
    if (selected!=actor.garment_contacts.end())
    {
        ImGui::TextUnformatted("Jolt Soft Body: 120 Hz; independent of the presentation cadence.");
        ImGui::TextUnformatted("Legacy: spring bones and authored surface clearance.");
        ImGui::Checkbox("Use Jolt Soft Body",&garment_solver_physical_);
        ImGui::BeginDisabled(!garment_solver_physical_);
        ImGui::SliderFloat("Maximum fabric excursion (m)",&garment_solver_excursion_,.04F,.25F,"%.3f");
        if(ImGui::TreeNode("Physical fabric material"))
        {
            ImGui::TextDisabled("Higher compliance = easier deformation; collision and solver quality unchanged.");
            ImGui::DragFloat("Stretch compliance",&garment_fabric_.stretch_compliance,.0000001F,0.F,.001F,"%.8f",ImGuiSliderFlags_AlwaysClamp);
            ImGui::DragFloat("Shear compliance",&garment_fabric_.shear_compliance,.0000001F,0.F,.001F,"%.8f",ImGuiSliderFlags_AlwaysClamp);
            ImGui::DragFloat("Bend compliance",&garment_fabric_.bend_compliance,.00001F,0.F,.01F,"%.6f",ImGuiSliderFlags_AlwaysClamp);
            ImGui::SliderFloat("Surface friction",&garment_fabric_.friction,0.F,1.F,"%.3f");
            ImGui::SliderFloat("Velocity damping",&garment_fabric_.damping,0.F,2.F,"%.3f");
            if(ImGui::Button("Reset fabric material"))garment_fabric_=JoltFabricMaterial{};
            ImGui::TreePop();
        }
        ImGui::BeginDisabled(selected->jolt_authored_cage.has_value() || (!garment_waist_suggestion_ && selected->jolt_waist_follow_nodes.empty()));
        ImGui::Checkbox("Follow authored waist skin",&garment_waist_guide_);
        ImGui::EndDisabled();
        if (selected->jolt_authored_cage) ImGui::TextDisabled("Automatic waist guide retained but inactive for explicit cage pins.");
        if (garment_waist_guide_ && !selected->jolt_authored_cage)
        {
            if(garment_waist_suggestion_)
                for(const auto& name:*garment_waist_suggestion_) ImGui::BulletText("%s",name.c_str());
            else ImGui::TextDisabled("Existing signed guide retained.");
        }
        else if(!garment_waist_suggestion_) ImGui::TextDisabled("This rig has no supported automatic waist guide.");
        ImGui::EndDisabled();
        const bool excursion_changed=garment_solver_physical_ &&
            garment_solver_excursion_!=selected->jolt_max_skin_distance_metres;
        const bool fabric_changed=garment_solver_physical_&&garment_fabric_!=selected->jolt_fabric_material;
        const bool waist_changed=garment_solver_physical_ &&
            garment_waist_guide_!=!selected->jolt_waist_follow_nodes.empty();
        std::optional<std::vector<std::string>> waist_nodes;
        if(waist_changed)waist_nodes=garment_waist_guide_?garment_waist_suggestion_:std::optional<std::vector<std::string>>{std::vector<std::string>{}};
        ImGui::BeginDisabled(edit_.IsDirty() || drag_.has_value() ||
            (garment_solver_physical_==selected->jolt_cloth && !excursion_changed && !waist_changed && !fabric_changed));
        if (ImGui::Button("Apply garment solver"))
        {
            auto renderer=std::make_unique<SceneRenderer>();
            std::vector<std::size_t> doors;
            auto next=edit_.ConfigureCharacterGarmentSolver(garment_solver_slot_,garment_solver_physical_,garment_solver_error_,
                [&](const NativeProject& candidate,std::string& error) {
                    if (!candidate.character) return false;
                    for (std::size_t i=0;i<candidate.character->garment_contacts.size();++i)
                    {
                        if (!candidate.character->garment_contacts[i].jolt_cloth) continue;
                        if (!NativeCharacterCloth::Preflight(*candidate.character,i))
                        {
                            error="Jolt could not initialize the signed garment. Original Project kept.";
                            return false;
                        }
                    }
                    if (PrepareScene(candidate,*renderer,doors)) return true;
                    error="The viewport could not load the garment revision; original Project kept.";
                    return false;
                },excursion_changed?std::optional<float>{garment_solver_excursion_}:std::nullopt,waist_nodes,
                fabric_changed?std::optional<JoltFabricMaterial>{garment_fabric_}:std::nullopt);
            if (next)
            {
                AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                status_="Saved garment solver revision. Use Play to inspect simulated cloth.";
                ImGui::CloseCurrentPopup();
                ImGui::EndDisabled();ImGui::EndPopup();return;
            }
        }
        ImGui::EndDisabled();
        ImGui::Separator();
        if(selected->jolt_authored_cage)
        {
            const auto& cage=*selected->jolt_authored_cage;
            ImGui::Text("Authored cage: %zu vertices, %zu triangles, %zu explicit pins",
                cage.vertices.size(),cage.triangles.size()/3,cage.pins.size());
            if(cage.authored_mapping)ImGui::Text("DCC correspondence: %zu patches, %zu source coordinates",
                cage.authored_mapping->patches.size(),cage.authored_mapping->coordinates.size());
            else if(cage.periodic_grid)ImGui::Text("Periodic grid: %u x %u (authored)",(*cage.periodic_grid)[0],(*cage.periodic_grid)[1]);
            else ImGui::TextDisabled("Automatic triangle mapping: deformation validation required.");
        }
        else ImGui::TextUnformatted("Automatic skirt cage");
        ImGui::InputText("Cage JSON (Project relative)",garment_cage_path_.data(),garment_cage_path_.size());
        auto change_cage=[&](const std::optional<std::filesystem::path>& source){
            auto renderer=std::make_unique<SceneRenderer>();
            std::vector<std::size_t> doors;
            auto next=edit_.ConfigureCharacterGarmentCage(garment_solver_slot_,source,garment_solver_error_,
                [&](const NativeProject& candidate,std::string& diagnostic){
                    if(!candidate.character)return false;
                    for(std::size_t i=0;i<candidate.character->garment_contacts.size();++i)
                        if(candidate.character->garment_contacts[i].jolt_cloth&&!NativeCharacterCloth::Preflight(*candidate.character,i))
                        {diagnostic="Jolt cannot initialize authored cage. Original Project kept.";return false;}
                    if(PrepareScene(candidate,*renderer,doors))return true;
                    diagnostic="Viewport rejected authored cage. Original Project kept.";return false;
                });
            if(!next)return false;
            AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
            status_="Saved signed authored cage revision; use Play to inspect it.";
            ImGui::CloseCurrentPopup();return true;
        };
        ImGui::BeginDisabled(edit_.IsDirty()||drag_.has_value()||!selected->jolt_cloth||!garment_cage_path_[0]);
        const bool imported=ImGui::Button("Import authored cage");
        ImGui::EndDisabled();
        if(imported&&change_cage(std::filesystem::u8path(garment_cage_path_.data()))) {ImGui::EndPopup();return;}
        ImGui::BeginDisabled(edit_.IsDirty()||drag_.has_value()||!selected->jolt_authored_cage);
        const bool cleared=ImGui::Button("Restore automatic cage");
        ImGui::EndDisabled();
        if(cleared&&change_cage(std::nullopt)) {ImGui::EndPopup();return;}
    }
    if (!garment_solver_error_.empty()) ImGui::TextWrapped("%s",garment_solver_error_.c_str());
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void EditorWorkspace::DrawCharacterHairStyleEditor()
{
    if (!edit_.HasSource() || !edit_.Project().character || edit_.Project().character_material_sha256.empty()) return;
    const auto& materials=edit_.Project().character->materials;
    const auto eligible=[](const CharacterMaterial& material) {
        return material.semantic=="Hair" && material.hair_image.has_value();
    };
    const auto load=[&](const CharacterMaterial& material) {
        hair_style_slot_=material.name;
        hair_style_draft_=NativeEditSession::CurrentHairBandStyle(material);
    };
    const auto first=std::ranges::find_if(materials,eligible);
    ImGui::BeginDisabled(edit_.IsDirty() || drag_.has_value() || first==materials.end());
    if (ImGui::Button("Edit painted hair highlight"))
    {
        load(*first);
        hair_style_error_.clear();
        ImGui::OpenPopup("Painted hair highlight");
    }
    ImGui::EndDisabled();
    if (!ImGui::BeginPopupModal("Painted hair highlight",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Shape and tint the authored UV highlight; keep the original image and alpha.");
    if (ImGui::BeginCombo("Hair material",hair_style_slot_.c_str()))
    {
        for (const auto& material:materials)
            if (eligible(material) && ImGui::Selectable(material.name.c_str(),material.name==hair_style_slot_)) load(material);
        ImGui::EndCombo();
    }
    const auto selected=std::ranges::find(materials,hair_style_slot_,&CharacterMaterial::name);
    if (selected!=materials.end() && eligible(*selected))
    {
        auto& band=hair_style_draft_.band;
        ImGui::SliderFloat("Band center",&band[0],0.F,1.F);
        if (ImGui::SliderFloat("Band width",&band[1],.001F,1.F))
            band[2]=std::min(band[2],band[1]);
        ImGui::SliderFloat("Edge softness",&band[2],0.F,band[1]);
        ImGui::SliderFloat("Highlight strength",&band[3],0.F,1.F);
        ImGui::SliderFloat("View response",&hair_style_draft_.view_response,0.F,1.F);
        ImGui::TextUnformatted("Zero: painted stable band. One: directional response.");
        ImGui::Checkbox("Filter painted mask at distance",&hair_style_draft_.mask_mips);
        ImGui::ColorEdit3("Linear highlight tint",hair_style_draft_.tint.data(),
            ImGuiColorEditFlags_Float | ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_InputRGB);
        if (ImGui::Button("Reset draft")) load(*selected);
        ImGui::BeginDisabled(edit_.IsDirty() || drag_.has_value() ||
            hair_style_draft_==NativeEditSession::CurrentHairBandStyle(*selected));
        if (ImGui::Button("Apply hair revision"))
        {
            auto renderer=std::make_unique<SceneRenderer>();
            std::vector<std::size_t> doors;
            auto next=edit_.ConfigureCharacterHairStyle(hair_style_slot_,hair_style_draft_,hair_style_error_,
                [&](const NativeProject& candidate,std::string& error) {
                    if (PrepareScene(candidate,*renderer,doors)) return true;
                    error="The viewport could not load the hair revision; the Project was not changed.";
                    return false;
                });
            if (next)
            {
                AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                status_="Saved painted hair highlight revision; image, texture and alpha unchanged.";
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndDisabled();
    }
    if (!hair_style_error_.empty()) ImGui::TextWrapped("%s",hair_style_error_.c_str());
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void EditorWorkspace::DrawOutlineMaterialEditor()
{
    const auto& project=edit_.Project();
    if (!project.character || project.character_material_sha256.empty()) return;
    ImGui::BeginDisabled(edit_.IsDirty() || drag_.has_value());
    if (ImGui::Button("Edit outline materials"))
    {
        outline_material_error_.clear();
        outline_slots_=edit_.PaintedOutlineMaterialSlots();
        outline_slots_original_.clear();
        for (const auto& slot : project.character->materials)
            if (slot.use_outline_vertex_alpha) outline_slots_original_.push_back(slot.name);
        std::ranges::sort(outline_slots_original_);
        outline_slots_draft_=outline_slots_original_;
        ImGui::OpenPopup("Painted outline widths");
    }
    ImGui::EndDisabled();
    if (!ImGui::BeginPopupModal("Painted outline widths",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Use the model's painted vertex alpha as a line-width multiplier.");
    ImGui::TextUnformatted("Zero removes the outline. One keeps its full width. Surface opacity is unchanged.");
    ImGui::BeginChild("##OutlineMaterialSlots",{525.F,200.F},ImGuiChildFlags_Borders);
    if (outline_slots_.empty()) ImGui::TextDisabled("No material slots with painted outline widths.");
    for (const auto& slot : outline_slots_)
    {
        ImGui::PushID(slot.c_str());
        auto it=std::ranges::lower_bound(outline_slots_draft_,slot);
        bool use=it!=outline_slots_draft_.end() && *it==slot;
        if (ImGui::Checkbox("##UseVertexAlpha",&use))
        {
            if (use) outline_slots_draft_.insert(it,slot);
            else outline_slots_draft_.erase(it);
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(slot.c_str());
        ImGui::PopID();
    }
    ImGui::EndChild();
    if (!outline_material_error_.empty()) ImGui::TextWrapped("%s",outline_material_error_.c_str());
    ImGui::BeginDisabled(edit_.IsDirty() || outline_slots_draft_==outline_slots_original_);
    if (ImGui::Button("Apply outline weights"))
    {
        auto renderer=std::make_unique<SceneRenderer>();
        std::vector<std::size_t> doors;
        auto next=edit_.ConfigureCharacterOutlineWeights(outline_slots_draft_,outline_material_error_,
            [&](const NativeProject& candidate,std::string& error) {
                if (PrepareScene(candidate,*renderer,doors)) return true;
                error="The viewport could not load the material revision; the Project was not changed.";
                return false;
            });
        if (next)
        {
            AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
            status_="Saved painted outline widths in a new character material revision.";
            ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void EditorWorkspace::DrawCorrectivePitchEditor()
{
    const auto& project=edit_.Project();
    if (!project.character || project.character_material_sha256.empty()) return;
    const auto& slots=project.character->materials;
    const auto selectable=[](const CharacterMaterial& m){return m.camera_correction.has_value();};
    const auto first=std::ranges::find_if(slots,selectable);
    if (first==slots.end()) return;
    const auto load=[&](const CharacterMaterial& m) {
        corrective_pitch_slot_=m.name;
        corrective_pitch_enabled_=m.camera_correction->pitch.has_value();
        corrective_pitch_draft_=m.camera_correction->pitch.value_or(CharacterCorrectionPitch{1.F,1.F});
        corrective_pitch_error_.clear();
    };
    ImGui::BeginDisabled(edit_.IsDirty() || drag_.has_value());
    if (ImGui::Button("Edit camera pitch correction"))
    {
        load(*first);
        ImGui::OpenPopup("Camera pitch correction");
    }
    ImGui::EndDisabled();
    if (!ImGui::BeginPopupModal("Camera pitch correction",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (ImGui::BeginCombo("Face corrective material",corrective_pitch_slot_.c_str()))
    {
        for (const auto& m : slots)
            if (selectable(m) && ImGui::Selectable(m.name.c_str(),m.name==corrective_pitch_slot_)) load(m);
        ImGui::EndCombo();
    }
    const auto chosen=std::ranges::find_if(slots,[&](const CharacterMaterial& m){
        return selectable(m) && m.name==corrective_pitch_slot_;
    });
    if (chosen!=slots.end())
    {
        const auto& corrective=*chosen->camera_correction;
        const auto abs_displacement=std::max(std::abs(corrective.positive_metres),std::abs(corrective.negative_metres));
        const auto limit=abs_displacement>0.F ? std::min(1.5F,0.008F/abs_displacement) : 1.5F;
        ImGui::TextUnformatted("Level views stay the same. Strength fades out near vertical views.");
        ImGui::Checkbox("Use separate above and below strengths",&corrective_pitch_enabled_);
        ImGui::BeginDisabled(!corrective_pitch_enabled_);
        ImGui::SetNextItemWidth(170.F);
        ImGui::SliderFloat("Above the face",&corrective_pitch_draft_.above_scale,0.F,limit,"%.2fx",
            ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetNextItemWidth(170.F);
        ImGui::SliderFloat("Below the face",&corrective_pitch_draft_.below_scale,0.F,limit,"%.2fx",
            ImGuiSliderFlags_AlwaysClamp);
        ImGui::EndDisabled();
        if (!corrective_pitch_error_.empty()) ImGui::TextWrapped("%s",corrective_pitch_error_.c_str());
        const std::optional<CharacterCorrectionPitch> pitch=corrective_pitch_enabled_ ?
            std::optional{corrective_pitch_draft_} : std::nullopt;
        ImGui::BeginDisabled(edit_.IsDirty() || pitch==corrective.pitch);
        if (ImGui::Button("Apply camera pitch"))
        {
            auto renderer=std::make_unique<SceneRenderer>();
            std::vector<std::size_t> doors;
            auto next=edit_.ConfigureCharacterCorrectivePitch(corrective_pitch_slot_,pitch,corrective_pitch_error_,
                [&](const NativeProject& candidate,std::string& error) {
                    if (PrepareScene(candidate,*renderer,doors)) return true;
                    error="The viewport could not load the face correction; the Project was not changed.";
                    return false;
                });
            if (next)
            {
                AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                status_="Saved the face pitch correction to a new character material revision.";
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
    }
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

// Dedicated creator uses the original renderer, but submits exactly one
// viewport per frame. The private draft never replaces edit_ or scene_.
bool EditorWorkspace::OpenCharacterCreator()
{
    if(edit_.IsDirty()||export_.Running()||drag_){creator_error_="Save other edits and finish export before opening Creator.";return false;}
    auto controls=edit_.CharacterIdentityControls(creator_error_);
    if(!controls||controls->empty())return false;
    creator_saved_=creator_draft_=std::move(*controls);creator_previewed_.clear();creator_attempted_.clear();
    creator_bind_pose_=false;creator_yaw_=edit_.Project().character->faces_negative_z?3.141592654F:0.F;
    creator_pitch_=0.F;creator_range_=.85F;
    creator_open_=true;
    if(!RebuildCharacterCreatorPreview()){creator_open_=false;return false;}
    return true;
}

void EditorWorkspace::CloseCharacterCreator()
{
    // Renderer borrows the asset/lighting storage of the owned draft.
    creator_scene_.reset();creator_project_.reset();creator_open_=false;
    creator_saved_.clear();creator_draft_.clear();creator_previewed_.clear();creator_attempted_.clear();creator_error_.clear();creator_cloth_key_.clear();creator_cloth_exposures_.clear();
}

bool EditorWorkspace::RebuildCharacterCreatorPreview()
{
    creator_last_preview_=ImGui::GetTime();creator_attempted_=creator_draft_;
    auto candidate=edit_.PreviewCharacterIdentity(creator_draft_,creator_error_);
    if(!candidate)return false;
    auto owned=std::make_unique<NativeProject>(std::move(*candidate));
    auto renderer=std::make_unique<SceneRenderer>();
    // Blank, independently lit stage. No duplicate street or game physics;
    // inspect the same cooked character and authored NPR material.
    if(!renderer->Initialize(SceneGeometry{},false,true)||!renderer->SetCharacter(*owned->character,{0.F,0.F,0.F},false))
    {creator_error_="Could not prepare the actual character renderer; previous draft is retained.";return false;}
    ApplyProjectFidelity(*owned,*renderer);
    const auto& asset=*owned->character;std::span<const CharacterMatrix> pose=asset.bind_world;
    NativeCharacterMotion motion;
    const auto* idle=!creator_bind_pose_?(owned->character_locomotion?&owned->character_locomotion->clips[0]:owned->character_motion.get()):nullptr;
    if(idle&&(!motion.Initialize(asset,*idle)||!motion.SampleLoop(0.F)))
    {creator_error_="Authored pose failed to prepare; previous draft is retained.";return false;}
    // Same signed 120 Hz Jolt solver as gameplay, sampled on a fixed quarter
    // second idle interval. Face-only identity edits cannot alter signed
    // garment/body streams; prove this before reusing the settled exposure.
    const auto cloth_key=owned->character_runtime_sha256+"|"+owned->character_material_sha256+"|"+owned->character_motion_sha256+"|"+(creator_bind_pose_?"bind":"idle");
    const auto& saved_asset=*edit_.Project().character;
    for(const auto& binding:asset.garment_contacts)if(binding.jolt_cloth)
    {
        if(binding.stream>=saved_asset.vertex_streams.size()||binding.stream>=asset.vertex_streams.size())
        {creator_error_="Signed garment stream unavailable.";return false;}
        const auto& a=asset.vertex_streams[binding.stream];const auto& b=saved_asset.vertex_streams[binding.stream];
        if(a.size()!=b.size()||!std::equal(a.begin(),a.end(),b.begin(),[](const SkinVertex& l,const SkinVertex& r){return l.position==r.position&&l.joints==r.joints&&l.weights==r.weights;}))
        {creator_error_="Identity alters a physical garment stream; refit is required.";return false;}
    }
    if(creator_cloth_key_!=cloth_key)
    {
        struct Registration
        {
            bool owns=false;
            Registration(){if(!JPH::Factory::sInstance){JPH::RegisterDefaultAllocator();JPH::Factory::sInstance=new JPH::Factory;JPH::RegisterTypes();owns=true;}}
            ~Registration(){if(owns){JPH::UnregisterTypes();delete JPH::Factory::sInstance;JPH::Factory::sInstance=nullptr;}}
        } registration;
        decltype(creator_cloth_exposures_) exposures;
        for(std::size_t i=0;i<asset.garment_contacts.size();++i)if(asset.garment_contacts[i].jolt_cloth)
        {
            if(idle&&!motion.SampleLoop(0.F)){creator_error_="Idle sampling failed.";return false;}
            NativeCharacterCloth cloth;
            if(!cloth.Initialize(asset,i,idle?motion.WorldPose():asset.bind_world))
            {creator_error_="Physical garment preview initialization failed.";return false;}
            for(unsigned tick=1;tick<=30;++tick)
            {
                if((idle&&!motion.SampleLoop(tick/120.F))||!cloth.Advance(idle?motion.WorldPose():asset.bind_world,{{0,0,0},0},1.F/120.F)||
                    cloth.LastStep().pin_error>.002F||cloth.LastStep().max_edge_strain>=.5F||cloth.MappedStrain()>=.5F)
                {creator_error_="Physical garment preview exceeded the signed strain or pin limit.";return false;}
            }
            if(cloth.Steps()!=30){creator_error_="Physical garment preview cadence mismatch.";return false;}
            exposures.emplace_back(i,cloth.DisplayMesh());
        }
        creator_cloth_key_=cloth_key;creator_cloth_exposures_=std::move(exposures);
    }
    if(idle){if(!motion.SampleLoop(.25F)){creator_error_="Idle pose sampling failed.";return false;}pose=motion.WorldPose();}
    for(const auto& [index,positions]:creator_cloth_exposures_)
        if(!renderer->SetCharacterGarmentSimulation(index,positions)){creator_error_="Physical garment exposure could not be published.";return false;}
    if(!renderer->SetCharacterPose(pose))
    {creator_error_="Authored pose failed to prepare; previous draft is retained.";return false;}
    for(const auto& contact:renderer->CharacterGarmentContactResults())if(contact.remaining_pairs)
    {creator_error_="Physical garment has unresolved body contact.";return false;}
    for(const auto& layer:renderer->CharacterGarmentLayerResults())if(layer&&
        (!layer->accepted||layer->missing||layer->upper_pairs_after||layer->body_pairs_after||layer->flipped||layer->area_outside||layer->body_repair_remaining||
            layer->max_edge_strain_after>=.5F||layer->outer_body_after>layer->outer_body_before||layer->outer_flipped||layer->outer_area_outside||layer->outer_edge_after>=.5F||layer->max_outward>.040001F))
    {creator_error_="Physical garment presentation failed the signed geometry gate.";return false;}
    std::optional<std::uint32_t> head;bool ambiguous=false;
    for(const auto& m:asset.materials)if(m.face_field){if(head&&*head!=m.face_field->head)ambiguous=true;head=m.face_field->head;}
    if(!head||ambiguous||*head>=pose.size()){creator_error_="A unique signed face/head anchor is required.";return false;}
    const auto& h=pose[*head];creator_head_center_={h[12],h[13]+.05F,h[14]};
    creator_scene_.reset();creator_project_.reset();creator_project_=std::move(owned);creator_scene_=std::move(renderer);
    creator_previewed_=creator_draft_;creator_error_.clear();return true;
}

void EditorWorkspace::DrawCharacterCreatorWorkspace()
{
    const auto* viewport=ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos,ImGuiCond_Always);
    ImGui::SetNextWindowSize(viewport->WorkSize,ImGuiCond_Always);
    ImGui::SetNextWindowViewport(viewport->ID);
    constexpr auto flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_NoSavedSettings;
    bool exit=false;
    if(ImGui::Begin("Fate Character Creator",nullptr,flags))
    {
        ImGui::TextUnformatted("Fate Character Creator");ImGui::SameLine();
        ImGui::TextDisabled("Signed anime identity / private draft");ImGui::SameLine();
        if(ImGui::Button("Cancel and return"))exit=true;
        ImGui::Separator();
        const float panel_width=std::clamp(ImGui::GetContentRegionAvail().x*.30F,240.F,360.F);
        const float stage_width=std::max(160.F,ImGui::GetContentRegionAvail().x-panel_width-ImGui::GetStyle().ItemSpacing.x);
        ImGui::BeginChild("Character stage",{stage_width,0},ImGuiChildFlags_Borders);
        const float front=edit_.Project().character->faces_negative_z?3.141592654F:0.F;
        if(ImGui::Button("Front")){creator_yaw_=front;creator_pitch_=0;};ImGui::SameLine();
        if(ImGui::Button("3/4")){creator_yaw_=front+.785398163F;creator_pitch_=0;};ImGui::SameLine();
        if(ImGui::Button("Side")){creator_yaw_=front+1.570796327F;creator_pitch_=0;};ImGui::SameLine();
        if(ImGui::Button("Rear")){creator_yaw_=front+3.141592654F;creator_pitch_=0;};ImGui::SameLine();
        if(ImGui::Button("Face"))creator_range_=.85F;ImGui::SameLine();if(ImGui::Button("Full body"))creator_range_=2.25F;
        if(ImGui::Checkbox("Bind pose",&creator_bind_pose_))
        {if(!RebuildCharacterCreatorPreview())creator_bind_pose_=!creator_bind_pose_;}
        ImGui::SameLine();ImGui::TextDisabled("Right-drag orbit / scroll zoom");
        ImGui::TextDisabled("Authored pose / static 120 Hz cloth sample (not gameplay).");
        if(creator_scene_)
        {
            auto center=creator_head_center_;if(creator_range_>1.7F)center[1]=.90F;
            const float level=creator_range_*std::cos(creator_pitch_);
            creator_scene_->SetCamera({{center[0]+level*std::sin(creator_yaw_),center[1]+creator_range_*std::sin(creator_pitch_),center[2]+level*std::cos(creator_yaw_)},center,true});
            const auto size=ImGui::GetContentRegionAvail();const auto scale=ImGui::GetIO().DisplayFramebufferScale;
            const auto lim=bgfx::getCaps()->limits.maxTextureSize;
            if(size.x>1&&size.y>1)
            {
                const auto w=static_cast<std::uint32_t>(std::clamp(size.x*scale.x,1.F,float(lim)));
                const auto h=static_cast<std::uint32_t>(std::clamp(size.y*scale.y,1.F,float(lim)));
                const auto texture=creator_scene_->SubmitViewport(creator_viewport_,w,h,false);
                if(bgfx::isValid(texture))
                {
                    ImGui::InvisibleButton("Creator orbit",size,ImGuiButtonFlags_MouseButtonRight);
                    const auto lo=ImGui::GetItemRectMin(),hi=ImGui::GetItemRectMax();const auto flip=bgfx::getCaps()->originBottomLeft;
                    ImGui::GetWindowDrawList()->AddImage(ImTextureRef(EditorImguiRenderer::TextureId(texture,true)),lo,hi,{0,flip?1.F:0.F},{1,flip?0.F:1.F});
                    const auto& io=ImGui::GetIO();
                    if(ImGui::IsItemActive()&&ImGui::IsMouseDown(ImGuiMouseButton_Right))
                    {creator_yaw_=std::remainder(creator_yaw_-io.MouseDelta.x*.009F,6.283185307F);creator_pitch_=std::clamp(creator_pitch_+io.MouseDelta.y*.009F,-1.25F,1.25F);}
                    if(ImGui::IsItemHovered()&&io.MouseWheel!=0)creator_range_=std::clamp(creator_range_*std::exp(-std::clamp(io.MouseWheel,-2.F,2.F)*.14F),.65F,6.F);
                }
            }
        }
        ImGui::EndChild();ImGui::SameLine();
        ImGui::BeginChild("Identity parameters",{0,0},ImGuiChildFlags_Borders);
        ImGui::SeparatorText("Face identity");
        ImGui::TextWrapped("Draft changes update this private preview. Scene, saved Project, Play and Export are unchanged until Commit.");
        bool moved=false;
        const auto has=[&](std::string_view key){return std::ranges::any_of(creator_draft_,[&](const auto& c){return c.target==key;});};
        const auto set=[&](std::string_view key,float value){for(auto& c:creator_draft_)if(c.target==key)c.weight=value;};
        const auto controls=[&](int group){
            for(std::size_t i=0;i<creator_draft_.size();++i)
            {
                auto& c=creator_draft_[i];const int kind=IsBodyGirthIdentity(c.target)?2:IsProceduralAppearanceIdentity(c.target)?1:0;if(kind!=group)continue;
                ImGui::PushID(static_cast<int>(i));
                const auto label=c.target=="FATE_ID_OriginalEyeOpen"?"Original open eye":
                    c.target=="FATE_ID_OriginalEyeSharp"?"Original sharp eye":
                    c.target==FaceWidthIdentityTarget?"Face width (natural to slender)":
                    c.target==EyeAlmondIdentityTarget?"Eyes (natural to almond)":
                    c.target==HairChestnutIdentityTarget?"Hair - chestnut":
                    c.target==HairSilverIdentityTarget?"Hair - silver":
                    c.target==IrisTealIdentityTarget?"Iris - teal":
                    c.target==IrisVioletIdentityTarget?"Iris - violet":nullptr;
                ImGui::TextUnformatted(label?label:c.target.substr(std::string("FATE_ID_").size()).c_str());
                ImGui::SetNextItemWidth(-1);
                if(ImGui::SliderFloat("##weight",&c.weight,0.F,1.F,"%.3f",ImGuiSliderFlags_AlwaysClamp))
                {
                    moved=true;
                    // The native contract rejects two endpoints in one group.
                    // Switching an endpoint here automatically clears its peer.
                    if(IsBodyGirthIdentity(c.target)&&creator_range_<1.7F)creator_range_=2.25F;
                    if(c.weight>0.F)
                    {
                        if(c.target=="FATE_ID_OriginalEyeOpen")set("FATE_ID_OriginalEyeSharp",0.F);
                        else if(c.target=="FATE_ID_OriginalEyeSharp")set("FATE_ID_OriginalEyeOpen",0.F);
                        else if(c.target==HairChestnutIdentityTarget)set(HairSilverIdentityTarget,0.F);
                        else if(c.target==HairSilverIdentityTarget)set(HairChestnutIdentityTarget,0.F);
                        else if(c.target==IrisTealIdentityTarget)set(IrisVioletIdentityTarget,0.F);
                        else if(c.target==IrisVioletIdentityTarget)set(IrisTealIdentityTarget,0.F);
                    }
                }
                ImGui::PopID();
            }
        };
        controls(0);
        const auto draft_preset=[&](bool almond){
            set(FaceWidthIdentityTarget,almond?1.F:0.F);
            set("FATE_ID_ChinLength",almond?.5F:0.F);
            set(EyeAlmondIdentityTarget,almond?1.F:0.F);
            moved=true;
        };
        if(has(EyeAlmondIdentityTarget)&&has(FaceWidthIdentityTarget)&&has("FATE_ID_ChinLength"))
        {
            ImGui::SeparatorText("Face presets (editable)");
            if(ImGui::Button("Slender almond",{-1,0}))draft_preset(true);
            if(ImGui::Button("Soft natural",{-1,0}))draft_preset(false);
        }
        if(has(HairChestnutIdentityTarget)&&has(HairSilverIdentityTarget)&&has(IrisTealIdentityTarget)&&has(IrisVioletIdentityTarget))
        {
            ImGui::SeparatorText("Appearance (editable)");
            controls(1);
            const auto look=[&](int style){
                set(HairChestnutIdentityTarget,style==1?1.F:0.F);
                set(IrisTealIdentityTarget,style==1?1.F:0.F);
                set(HairSilverIdentityTarget,style==2?1.F:0.F);
                set(IrisVioletIdentityTarget,style==2?1.F:0.F);
                moved=true;
            };
            if(ImGui::Button("Chestnut / teal",{-1,0}))look(1);
            if(ImGui::Button("Silver / violet",{-1,0}))look(2);
            if(ImGui::Button("Original colors",{-1,0}))look(0);
        }
        if(has("FATE_ID_BodyWaist")&&has("FATE_ID_BodyShoulder")&&has("FATE_ID_BodyLegBuild"))
        {
            ImGui::SeparatorText("Body girth (fitted outfit)");
            controls(2);
        }
        std::string family_error;
        if(auto families=edit_.CharacterOriginalBaseFamilies(family_error);families&&!families->empty())
        {
            ImGui::SeparatorText("Original base face");
            ImGui::TextDisabled("Keeps hairstyle, pigments, and saved shape values.");
            ImGui::BeginDisabled(creator_draft_!=creator_saved_);
            const auto active=std::ranges::find_if(*families,[](const auto& f){return f.active;});
            const bool separated=active!=families->end()&&std::ranges::any_of(*families,[](const auto& f){return f.silhouette=="narrow";});
            bool switched=false;
            const auto choose=[&](const auto& family,const std::string& label,const char* status)
            {
                ImGui::PushID(family.id.c_str());ImGui::BeginDisabled(family.active||switched);
                if(ImGui::Button(label.c_str(),{-1,0}))
                {
                    auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
                    auto next=edit_.ConfigureOriginalBaseFamily(family.id,creator_error_,[&](const NativeProject& c,std::string& e){
                        if(PrepareScene(c,*renderer,doors))return true;e="Original base render preparation failed; Project unchanged.";return false;});
                    if(next)
                    {
                        const auto yaw=creator_yaw_,pitch=creator_pitch_,range=creator_range_;
                        AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                        identity_undo_.clear();identity_redo_.clear();switched=true;
                        if(OpenCharacterCreator()){creator_yaw_=yaw;creator_pitch_=pitch;creator_range_=range;status_=status;}
                    }
                }
                ImGui::EndDisabled();ImGui::PopID();
            };
            if(separated)
            {
                ImGui::PushID("face-family");
                for(const auto& regular:*families)if(regular.silhouette=="regular"){
                    const auto target=std::ranges::find_if(*families,[&](const auto& f){return f.face==regular.face&&f.silhouette==active->silhouette;});
                    if(target!=families->end())choose(*target,regular.label+(target->active?" (active)":"##face"),"Original face committed.");
                }
                ImGui::PopID();
                ImGui::SeparatorText("Original body silhouette");
                ImGui::PushID("body-silhouette");
                for(const auto& target:*families)if(target.face==active->face){
                    const std::string label=target.silhouette=="narrow"?"Narrow shoulders":"Regular shoulders";
                    choose(target,label+(target.active?" (active)":"##body"),"Original body silhouette committed.");
                }
                ImGui::PopID();
            }
            else for(const auto& family:*families)
                choose(family,family.label+(family.active?" (active)":"##base-family"),"Original base face committed.");
            ImGui::EndDisabled();
        }
        else if(!family_error.empty())ImGui::TextWrapped("%s",family_error.c_str());
        std::string height_error;
        if(auto heights=edit_.CharacterOriginalHeights(height_error);heights&&!heights->empty()){
            ImGui::SeparatorText("Original stature");
            ImGui::TextDisabled("Refits the original skeleton, outfit physics and motion.");
            ImGui::BeginDisabled(creator_draft_!=creator_saved_);
            bool switched=false;
            for(const auto& height:*heights){
                ImGui::PushID(height.id.c_str());ImGui::BeginDisabled(height.active||switched);
                auto label=height.label+(height.active?" (active)":"##stature");
                if(ImGui::Button(label.c_str(),{-1,0})){
                    auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
                    auto next=edit_.ConfigureOriginalHeight(height.id,creator_error_,[&](const NativeProject& c,std::string& e){
                        if(PrepareScene(c,*renderer,doors))return true;e="Original height render preparation failed; Project unchanged.";return false;});
                    if(next){
                        const auto yaw=creator_yaw_,pitch=creator_pitch_,range=creator_range_;
                        AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                        identity_undo_.clear();identity_redo_.clear();switched=true;
                        if(OpenCharacterCreator()){creator_yaw_=yaw;creator_pitch_=pitch;creator_range_=range;status_="Original height and signed physical template committed.";}
                    }
                }
                ImGui::EndDisabled();ImGui::PopID();
            }
            ImGui::EndDisabled();
        }
        else if(!height_error.empty())ImGui::TextWrapped("%s",height_error.c_str());

        std::string motion_error;
        if(auto motions=edit_.CharacterOriginalMotions(motion_error);motions&&!motions->empty()){
            ImGui::SeparatorText("Original action style");
            ImGui::TextDisabled("Used by the next playable character cook.");
            ImGui::BeginDisabled(creator_draft_!=creator_saved_);
            bool switched=false;
            for(const auto& motion:*motions){
                ImGui::PushID(motion.id.c_str());ImGui::BeginDisabled(motion.active||switched);
                auto label=motion.label+(motion.active?" (active)":"##actstyle");
                if(ImGui::Button(label.c_str(),{-1,0})){
                    auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
                    auto next=edit_.ConfigureOriginalMotion(motion.id,creator_error_,[&](const NativeProject& c,std::string& e){
                        if(PrepareScene(c,*renderer,doors))return true;e="Original action render preparation failed; Project unchanged.";return false;});
                    if(next){
                        const auto yaw=creator_yaw_,pitch=creator_pitch_,range=creator_range_;
                        AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                        switched=true;
                        if(OpenCharacterCreator()){creator_yaw_=yaw;creator_pitch_=pitch;creator_range_=range;status_="Original action style committed.";}
                    }
                }
                ImGui::EndDisabled();ImGui::PopID();
            }
            ImGui::EndDisabled();
        }
        else if(!motion_error.empty())ImGui::TextWrapped("%s",motion_error.c_str());

        // Original Fate iris atlas uses a protected blue chroma domain.
        // The choice is actor-local and survives hair changes and physical
        // cooking; the saved geometry controls and source texture stay exact.
        if(has("FATE_ID_OriginalEyeOpen")&&has("FATE_ID_OriginalEyeSharp"))
        {
            ImGui::SeparatorText("Original iris color");
            auto current=std::ranges::find(edit_.Project().character->materials,std::string("Fate_Eye_Surface"),&CharacterMaterial::name);
            const auto selected=current==edit_.Project().character->materials.end()?std::optional<CharacterIrisPalette>{}:current->texture_palette;
            using Hue=CharacterIrisPalette::Hue;
            const std::array<std::pair<const char*,std::optional<CharacterIrisPalette>>,4> choices{{
                {"Blue",std::nullopt},{"Teal",CharacterIrisPalette{Hue::OriginalTeal,1.F}},
                {"Violet",CharacterIrisPalette{Hue::OriginalViolet,1.F}},{"Amber",CharacterIrisPalette{Hue::OriginalAmber,1.F}}}};
            ImGui::BeginDisabled(creator_draft_!=creator_saved_);
            for(std::size_t i=0;i<choices.size();++i)
            {
                if(i)ImGui::SameLine();
                const auto& [label,palette]=choices[i];
                ImGui::BeginDisabled(selected==palette);
                if(ImGui::Button(label))
                {
                    auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
                    auto next=edit_.ConfigureOriginalIrisPalette(palette,creator_error_,[&](const NativeProject& c,std::string& e){
                        if(PrepareScene(c,*renderer,doors))return true;e="Original iris render preparation failed; Project unchanged.";return false;});
                    if(next)
                    {
                        const auto yaw=creator_yaw_,pitch=creator_pitch_,range=creator_range_;
                        AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                        if(OpenCharacterCreator()){creator_yaw_=yaw;creator_pitch_=pitch;creator_range_=range;status_="Original iris palette committed.";}
                    }
                }
                ImGui::EndDisabled();
            }
            ImGui::EndDisabled();
        }
        if(has("FATE_ID_OriginalEyeOpen")&&has("FATE_ID_OriginalEyeSharp"))
        {
            ImGui::SeparatorText("Original hair pigment");
            const auto hair=std::ranges::find(edit_.Project().character->materials,std::string("Fate_Hair_Base"),&CharacterMaterial::name);
            const auto selected=hair==edit_.Project().character->materials.end()?std::optional<CharacterTexturePalette>{}:hair->texture_palette;
            using Hue=CharacterTexturePalette::Hue;
            const std::array<std::pair<const char*,std::optional<CharacterTexturePalette>>,4> choices{{
                {"Brown",std::nullopt},{"Black",CharacterTexturePalette{Hue::OriginalHairBlack,1.F}},
                {"Honey",CharacterTexturePalette{Hue::OriginalHairHoney,1.F}},{"Silver",CharacterTexturePalette{Hue::OriginalHairSilver,1.F}}}};
            ImGui::BeginDisabled(creator_draft_!=creator_saved_);
            for(std::size_t i=0;i<choices.size();++i)
            {
                if(i)ImGui::SameLine();
                const auto& [label,palette]=choices[i];ImGui::BeginDisabled(selected==palette);
                if(ImGui::Button(label))
                {
                    auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
                    auto next=edit_.ConfigureOriginalHairPalette(palette,creator_error_,[&](const NativeProject& c,std::string& e){
                        if(PrepareScene(c,*renderer,doors))return true;e="Original hair render preparation failed; Project unchanged.";return false;});
                    if(next){
                        const auto yaw=creator_yaw_,pitch=creator_pitch_,range=creator_range_;
                        AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                        if(OpenCharacterCreator()){creator_yaw_=yaw;creator_pitch_=pitch;creator_range_=range;status_="Original hair pigment committed.";}
                    }
                }
                ImGui::EndDisabled();
            }
            ImGui::EndDisabled();
        }
        if(has("FATE_ID_BodyWaist")&&has("FATE_ID_OriginalEyeOpen"))
        {
            ImGui::SeparatorText("Original skin tone");
            const auto body=std::ranges::find(edit_.Project().character->materials,std::string("Fate_BaseBody_Neutral"),&CharacterMaterial::name);
            const auto selected=body==edit_.Project().character->materials.end()?std::optional<CharacterTexturePalette>{}:body->texture_palette;
            using Hue=CharacterTexturePalette::Hue;
            const std::array<std::pair<const char*,std::optional<CharacterTexturePalette>>,3> choices{{
                {"Fair",std::nullopt},{"Warm",CharacterTexturePalette{Hue::OriginalSkinWarm,1.F}},
                {"Bronze",CharacterTexturePalette{Hue::OriginalSkinBronze,1.F}}}};
            ImGui::BeginDisabled(creator_draft_!=creator_saved_);
            for(std::size_t i=0;i<choices.size();++i){
                if(i)ImGui::SameLine();
                const auto& [label,palette]=choices[i];ImGui::BeginDisabled(selected==palette);
                if(ImGui::Button(label)){
                    auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
                    auto next=edit_.ConfigureOriginalSkinPalette(palette,creator_error_,[&](const NativeProject& c,std::string& e){
                        if(PrepareScene(c,*renderer,doors))return true;e="Original skin render preparation failed; Project unchanged.";return false;});
                    if(next){
                        const auto yaw=creator_yaw_,pitch=creator_pitch_,range=creator_range_;
                        AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                        if(OpenCharacterCreator()){creator_yaw_=yaw;creator_pitch_=pitch;creator_range_=range;status_="Original skin tone committed.";}
                    }
                }
                ImGui::EndDisabled();
            }
            ImGui::EndDisabled();
        }
        std::string module_error;
        if(auto modules=edit_.CharacterHairModules(module_error);modules&&!modules->empty())
        {
            ImGui::SeparatorText("Original hair modules");
            ImGui::TextDisabled("Apply a signed hairstyle (saved body and face preserved).");
            ImGui::BeginDisabled(creator_draft_!=creator_saved_);
            for(const auto& module:*modules)
            {
                ImGui::PushID(module.id.c_str());
                ImGui::BeginDisabled(module.active);
                const auto label=module.label+(module.active?" (active)":"##apply-hair");
                if(ImGui::Button(label.c_str(),{-1,0}))
                {
                    auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
                    auto next=edit_.ConfigureCharacterHairModule(module.id,creator_error_,[&](const NativeProject& c,std::string& e){
                        if(PrepareScene(c,*renderer,doors))return true;e="Hair module render preparation failed; Project unchanged.";return false;});
                    if(next){
                        const auto yaw=creator_yaw_,pitch=creator_pitch_,range=creator_range_;
                        AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                        identity_undo_.clear();identity_redo_.clear();
                        if(OpenCharacterCreator()){creator_yaw_=yaw;creator_pitch_=pitch;creator_range_=range;status_="Signed original hair module committed.";}
                    }
                }
                ImGui::EndDisabled();ImGui::PopID();
            }
            ImGui::EndDisabled();
        }
        else if(!module_error.empty())ImGui::TextWrapped("%s",module_error.c_str());
        const bool dirty=creator_draft_!=creator_saved_;
        const bool settled=creator_draft_==creator_previewed_;
        // Coalesce input events; submit the newest candidate only. A failed
        // guard leaves the last valid preview visible and blocks Commit.
        if(!settled&&creator_draft_!=creator_attempted_&&(moved||!ImGui::IsAnyItemActive())&&ImGui::GetTime()-creator_last_preview_>.12)RebuildCharacterCreatorPreview();
        ImGui::Separator();ImGui::TextUnformatted(dirty?"Unsaved identity draft":"Saved identity");
        if(!creator_error_.empty())ImGui::TextWrapped("%s",creator_error_.c_str());
        ImGui::BeginDisabled(!dirty||creator_draft_!=creator_previewed_);
        if(ImGui::Button("Commit identity",{-1,0}))
        {
            auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
            auto next=edit_.ConfigureCharacterIdentity(creator_draft_,creator_error_,[&](const NativeProject& candidate,std::string& e){
                if(PrepareScene(candidate,*renderer,doors))return true;e="Original scene preparation failed. Draft not saved.";return false;});
            if(next)
            {
                const auto old=creator_saved_;AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                creator_saved_=creator_draft_;identity_saved_=identity_draft_=creator_saved_;
                identity_editor_key_=edit_.ProjectFile().generic_string()+"|"+edit_.Project().character_runtime_sha256+"|"+edit_.Project().character_identity_sha256;
                if(identity_undo_.size()>=16)identity_undo_.erase(identity_undo_.begin());identity_undo_.push_back(old);identity_redo_.clear();
                status_="Character identity committed from Creator";
            }
        }
        ImGui::EndDisabled();
        if(edit_.HasOriginalCharacterCookTemplate())
        {
            ImGui::BeginDisabled(dirty||!settled||edit_.IsDirty());
            if(ImGui::Button("Cook playable character",{-1,0}))
            {
                if(auto cooked=edit_.CookOriginalCharacter(creator_error_))
                    status_="Original playable Project generated: "+cooked->generic_string();
            }
            if(ImGui::Button("Cook playable character + native blink",{-1,0}))
            {
                if(auto cooked=edit_.CookOriginalCharacterAnimated(creator_error_))
                    status_="Original playable Project generated: "+cooked->generic_string();
            }
            ImGui::EndDisabled();
            ImGui::TextWrapped("Cook creates a separate signed playable Project with the original physical template. It never changes the editable identity.");
            if(status_.starts_with("Original playable Project generated:"))
                ImGui::TextWrapped("%s",status_.c_str());
        }
        if(ImGui::Button("Reset draft to saved",{-1,0})){creator_draft_=creator_saved_;RebuildCharacterCreatorPreview();}
        if(ImGui::Button("Neutral draft",{-1,0})){for(auto& c:creator_draft_)c.weight=0.F;RebuildCharacterCreatorPreview();}
        ImGui::TextWrapped("Only controls authored on this signed base model are available. Pose, camera and draft preview are editor-only.");
        ImGui::EndChild();
    }
    ImGui::End();if(exit)CloseCharacterCreator();
}

void EditorWorkspace::DrawCharacterIdentityEditor()
{
    if(!edit_.HasSource()||!edit_.Project().character)return;
    if(!ImGui::CollapsingHeader("Character Creator / Identity"))return;
    const auto key=[&]{return edit_.ProjectFile().generic_string()+"|"+edit_.Project().character_runtime_sha256+"|"+edit_.Project().character_identity_sha256;};
    if(identity_editor_key_!=key())
    {
        identity_editor_key_=key();identity_saved_.clear();identity_draft_.clear();identity_undo_.clear();identity_redo_.clear();
        if(auto loaded=edit_.CharacterIdentityControls(identity_editor_error_))identity_saved_=identity_draft_=std::move(*loaded);
    }
    if(identity_saved_.empty())
    {
        ImGui::TextWrapped("This character has no authored identity controls. Import a compatible Fate identity-ready asset.");
        if(!identity_editor_error_.empty())ImGui::TextWrapped("%s",identity_editor_error_.c_str());
        return;
    }
    if(ImGui::Button("Open Character Creator"))
    {if(!OpenCharacterCreator())identity_editor_error_=creator_error_;}
    ImGui::TextWrapped("Neutral face shape, independent of expression and camera BlendShapes. Apply verifies the real mesh and saves a new revision.");
    ImGui::BeginDisabled(edit_.IsDirty());
    for(std::size_t i=0;i<identity_draft_.size();++i)
    {
        auto& c=identity_draft_[i];ImGui::PushID(static_cast<int>(i));
        const auto label=c.target.substr(std::string("FATE_ID_").size())+" (mesh "+std::to_string(c.mesh)+")";
        ImGui::SetNextItemWidth(165.F);ImGui::SliderFloat(label.c_str(),&c.weight,0.F,1.F,"%.3f",ImGuiSliderFlags_AlwaysClamp);
        ImGui::PopID();
    }
    const auto dirty=identity_draft_!=identity_saved_;
    auto transaction=[&](const IdentityControls& values){
        auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
        auto next=edit_.ConfigureCharacterIdentity(values,identity_editor_error_,[&](const NativeProject& candidate,std::string& error){
            if(PrepareScene(candidate,*renderer,doors))return true;
            error="Character identity preview rejected; original Project is unchanged.";return false;
        });
        if(!next)return false;
        AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
        identity_saved_=identity_draft_=values;identity_editor_key_=key();status_="Character identity saved and viewport prepared.";return true;
    };
    auto remember=[](auto& stack,const auto& entry){if(stack.size()>=16)stack.erase(stack.begin());stack.push_back(entry);};
    ImGui::BeginDisabled(!dirty);
    if(ImGui::Button("Apply and save identity"))
    {
        const auto previous=identity_saved_,candidate=identity_draft_;
        if(transaction(candidate)){remember(identity_undo_,previous);identity_redo_.clear();}
    }
    ImGui::SameLine();if(ImGui::Button("Discard draft"))identity_draft_=identity_saved_;
    ImGui::EndDisabled();
    if(ImGui::Button("Reset controls to neutral"))for(auto& c:identity_draft_)c.weight=0.F;
    ImGui::BeginDisabled(dirty||identity_undo_.empty());
    if(ImGui::Button("Undo identity"))
    {
        const auto previous=identity_saved_,candidate=identity_undo_.back();
        if(transaction(candidate)){identity_undo_.pop_back();remember(identity_redo_,previous);}
    }
    ImGui::EndDisabled();ImGui::SameLine();
    ImGui::BeginDisabled(dirty||identity_redo_.empty());
    if(ImGui::Button("Redo identity"))
    {
        const auto previous=identity_saved_,candidate=identity_redo_.back();
        if(transaction(candidate)){identity_redo_.pop_back();remember(identity_undo_,previous);}
    }
    ImGui::EndDisabled();ImGui::EndDisabled();
    const auto& project=edit_.Project();
    std::optional<std::uint32_t> head;
    bool ambiguous=false;
    for(const auto& m:project.character->materials)if(m.face_field)
    {
        if(head&&*head!=m.face_field->head)ambiguous=true;
        head=m.face_field->head;
    }
    const auto focus=[&](float angle){
        if(!head||ambiguous||*head>=project.character->bind_world.size())return;
        const auto& h=project.character->bind_world[*head];
        const float yaw=CharacterPreviewYaw(project),c=std::cos(yaw),s=std::sin(yaw);
        OrbitPreview next;next.center=CharacterPreviewPosition(project);
        next.center[0]+=c*h[12]-s*h[14];next.center[1]+=h[13]+.05F;next.center[2]+=s*h[12]+c*h[14];
        const float forward=project.character_binds_player&&project.player_spawn_facing_degrees ?
            *project.player_spawn_facing_degrees*.01745329252F : project.character->faces_negative_z?3.141592654F:0.F;
        next.yaw=forward+angle;next.elevation=0.F;next.range=.8F;orbit_=next;
    };
    ImGui::SeparatorText("Character view");
    ImGui::BeginDisabled(!head||ambiguous||*head>=project.character->bind_world.size());
    if(ImGui::Button("Face front"))focus(0.F);ImGui::SameLine();
    if(ImGui::Button("Face side"))focus(1.570796327F);ImGui::SameLine();
    if(ImGui::Button("Face rear"))focus(3.141592654F);
    ImGui::EndDisabled();
    if(!identity_editor_error_.empty())ImGui::TextWrapped("%s",identity_editor_error_.c_str());
}

void EditorWorkspace::DrawCameraMorphEditor()
{
    const auto& project=edit_.Project();
    if (!project.character || project.character_material_sha256.empty()) return;
    const auto& actor=*project.character;
    if (!std::ranges::any_of(actor.primitives,[](const auto& p){return !p.morph_targets.empty();})) return;
    const auto select_binding=[&](std::size_t choice) {
        camera_morph_binding_=choice;
        const auto& [slot,targets]=camera_morph_slots_[camera_morph_slot_];
        const bool exists=choice<camera_morph_original_.size();
        camera_morph_enabled_=exists;
        camera_morph_draft_=exists ? camera_morph_original_[choice] : NativeEditSession::CameraMorphSetting{};
        if (!exists)
        {
            const auto free=std::ranges::find_if(targets,[&](const auto& t) {
                return std::ranges::find(camera_morph_original_,t,&NativeEditSession::CameraMorphSetting::target)==camera_morph_original_.end();
            });
            if (free!=targets.end()) camera_morph_draft_.target=*free;
            const auto m=std::ranges::find(actor.materials,slot,&CharacterMaterial::name);
            if (m!=actor.materials.end() && m->face_field)
                camera_morph_draft_.head=actor.node_names.at(m->face_field->head);
        }
        camera_morph_error_.clear();
    };
    const auto load=[&](std::size_t choice) {
        camera_morph_slot_=choice;
        camera_morph_original_=edit_.CurrentCharacterCameraMorphs(camera_morph_slots_[choice].first);
        select_binding(0);
    };
    ImGui::BeginDisabled(edit_.IsDirty() || drag_.has_value());
    if (ImGui::Button("Edit camera BlendShape"))
    {
        camera_morph_slots_.clear();
        camera_morph_heads_.clear();
        for (const auto& m : actor.materials)
        {
            auto targets=edit_.CharacterCameraMorphTargets(m.name);
            if (!targets.empty()) camera_morph_slots_.emplace_back(m.name,std::move(targets));
        }
        std::unordered_map<std::string_view,unsigned> frequencies;
        for (const auto& name : actor.node_names) if (!name.empty()) ++frequencies[name];
        for (const auto& name : actor.node_names)
            if (!name.empty() && frequencies[name]==1) camera_morph_heads_.push_back(name);
        if (!camera_morph_slots_.empty())
        {
            const auto configured=std::ranges::find_if(camera_morph_slots_,[&](const auto& row) {
                return !edit_.CurrentCharacterCameraMorphs(row.first).empty();
            });
            load(configured==camera_morph_slots_.end()?0U:static_cast<std::size_t>(configured-camera_morph_slots_.begin()));
        }
        ImGui::OpenPopup("Camera BlendShape");
    }
    ImGui::EndDisabled();
    if (!ImGui::BeginPopupModal("Camera BlendShape",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    if (camera_morph_slots_.empty())
        ImGui::TextWrapped("No material slot has a named position BlendShape on all its primitives.");
    else
    {
        if (ImGui::BeginCombo("Material slot",camera_morph_slots_[camera_morph_slot_].first.c_str()))
        {
            for (std::size_t i=0;i<camera_morph_slots_.size();++i)
                if (ImGui::Selectable(camera_morph_slots_[i].first.c_str(),i==camera_morph_slot_)) load(i);
            ImGui::EndCombo();
        }
        const auto& [slot,targets]=camera_morph_slots_[camera_morph_slot_];
        const auto count=camera_morph_original_.size();
        if (ImGui::BeginCombo("Binding",camera_morph_binding_<count ?
            camera_morph_original_[camera_morph_binding_].target.c_str() : "Add binding"))
        {
            for (std::size_t i=0;i<count;++i)
                if (ImGui::Selectable(camera_morph_original_[i].target.c_str(),i==camera_morph_binding_)) select_binding(i);
            if (count<MaxCameraMorphsPerMaterial && count<targets.size() &&
                ImGui::Selectable("Add binding",camera_morph_binding_==count)) select_binding(count);
            ImGui::EndCombo();
        }
        auto& draft=camera_morph_draft_;
        ImGui::Checkbox("Drive this BlendShape from the camera",&camera_morph_enabled_);
        ImGui::BeginDisabled(!camera_morph_enabled_);
        const auto choose=[](const char* label,const std::vector<std::string>& options,std::string& current) {
            if (!ImGui::BeginCombo(label,current.empty()?"Select":current.c_str())) return;
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(options.size()));
            while (clipper.Step())
                for (int i=clipper.DisplayStart;i<clipper.DisplayEnd;++i)
                {
                    const auto& option=options[static_cast<std::size_t>(i)];
                    ImGui::PushID(i);
                    if (ImGui::Selectable(option.c_str(),option==current)) current=option;
                    ImGui::PopID();
                }
            ImGui::EndCombo();
        };
        choose("Authored target",targets,draft.target);
        choose("Head or reference joint",camera_morph_heads_,draft.head);
        const auto slider=[](const char* name,float& value,float lo,float hi,const char* format) {
            ImGui::SetNextItemWidth(165.F);
            ImGui::SliderFloat(name,&value,lo,hi,format,ImGuiSliderFlags_AlwaysClamp);
        };
        slider("Yaw center",draft.yaw_degrees,-180.F,180.F,"%.0f deg");
        slider("Pitch center",draft.pitch_degrees,-90.F,90.F,"%.0f deg");
        slider("Yaw extent",draft.yaw_radius_degrees,1.F,90.F,"%.0f deg");
        slider("Pitch extent",draft.pitch_radius_degrees,1.F,90.F,"%.0f deg");
        draft.yaw_core_degrees=std::min(draft.yaw_core_degrees,draft.yaw_radius_degrees-1.F);
        draft.pitch_core_degrees=std::min(draft.pitch_core_degrees,draft.pitch_radius_degrees-1.F);
        slider("Yaw full-weight core",draft.yaw_core_degrees,0.F,draft.yaw_radius_degrees-1.F,"%.1f deg");
        slider("Pitch full-weight core",draft.pitch_core_degrees,0.F,draft.pitch_radius_degrees-1.F,"%.1f deg");
        slider("Peak weight",draft.peak_weight,.01F,1.F,"%.2f");
        ImGui::TextWrapped("Core holds the authored corrective at full strength; the outer extent fades it smoothly.");
        ImGui::TextWrapped("Angles are relative to the posed joint. The original mesh is unchanged.");
        ImGui::EndDisabled();
        if (!camera_morph_error_.empty()) ImGui::TextWrapped("%s",camera_morph_error_.c_str());
        auto change=camera_morph_original_;
        if (camera_morph_binding_<change.size())
        {
            if (camera_morph_enabled_) change[camera_morph_binding_]=draft;
            else change.erase(change.begin()+static_cast<std::ptrdiff_t>(camera_morph_binding_));
        }
        else if (camera_morph_enabled_) change.push_back(draft);
        ImGui::BeginDisabled(edit_.IsDirty() || change==camera_morph_original_ ||
            (camera_morph_enabled_ && (draft.target.empty() || draft.head.empty())));
        if (ImGui::Button("Apply camera BlendShape"))
        {
            auto renderer=std::make_unique<SceneRenderer>();
            std::vector<std::size_t> doors;
            auto next=edit_.ConfigureCharacterCameraMorphs(slot,change,camera_morph_error_,
                [&](const NativeProject& candidate,std::string& error) {
                    if (PrepareScene(candidate,*renderer,doors)) return true;
                    error="The viewport rejected this binding; the Project was not changed.";
                    return false;
                });
            if (next)
            {
                AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                status_="Saved camera BlendShape to a new character material revision.";
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
    }
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void EditorWorkspace::FillTriggerDraft(const ProjectBrick& brick,std::size_t step)
{
    trigger_draft_={};
    trigger_draft_.step=step;
    trigger_draft_.committed=brick;
    const auto& zone=*brick.trigger_zone;
    std::copy(zone.instance_id.begin(),zone.instance_id.end(),trigger_draft_.id.begin());
    trigger_draft_.position=brick.position;
    trigger_draft_.half_extents=zone.half_extents;
    trigger_draft_.enabled=zone.enabled;
    trigger_draft_.enter_door=zone.enter_door;trigger_draft_.leave_door=zone.leave_door;
}

void EditorWorkspace::DrawTriggerInspector()
{
    const auto& project=edit_.Project();
    if(!trigger_draft_.adding)
    {
        const auto step=edit_.SelectedStep();
        if(!step||*step>=project.bricks.size()||!project.bricks[*step].trigger_zone)return;
        const auto& brick=project.bricks[*step];
        const auto& zone=*brick.trigger_zone;
        const auto& committed=trigger_draft_.committed;
        if(trigger_draft_.step!=step||!committed||!committed->trigger_zone||committed->position!=brick.position||
            committed->trigger_zone->instance_id!=zone.instance_id||
            committed->trigger_zone->half_extents!=zone.half_extents||committed->trigger_zone->enabled!=zone.enabled||
            committed->trigger_zone->enter_door!=zone.enter_door||committed->trigger_zone->leave_door!=zone.leave_door)
            FillTriggerDraft(brick,*step);
    }
    auto& draft=trigger_draft_;
    ImGui::SeparatorText(draft.adding?"New TriggerZone draft":"TriggerZone");
    ImGui::TextWrapped("Signed proximity Brick. Player-feet volume only; no physical collider.");
    ImGui::InputText("Trigger ID",draft.id.data(),draft.id.size());
    ImGui::InputFloat3("Trigger center (m)",draft.position.data(),"%.2f");
    ImGui::InputFloat3("Trigger half extents (m)",draft.half_extents.data(),"%.2f");
    ImGui::Checkbox("Trigger enabled",&draft.enabled);
    const auto select_door=[&](const char* label,std::string& target)
    {
        if(ImGui::BeginCombo(label,target.empty()?"None":target.c_str()))
        {
            if(ImGui::Selectable("None",target.empty()))target.clear();
            for(const auto& door:project.bricks)
                if(door.locked&&!door.door_instance_id.empty()&&
                    ImGui::Selectable(door.door_instance_id.c_str(),target==door.door_instance_id))
                    target=door.door_instance_id;
            ImGui::EndCombo();
        }
    };
    if(std::ranges::any_of(project.bricks,[](const auto& b){return b.locked&&!b.door_instance_id.empty();}))
    {
        select_door("OnEnter: Interact",draft.enter_door);
        select_door("OnLeave: Interact",draft.leave_door);
        ImGui::TextWrapped("Uses ordinary Door interaction: locked and out-of-range actions are denied.");
    }
    ImGui::TextWrapped("Apply validates and commits the Recipe draft. Save writes it to disk.");
    if(ImGui::Button("Apply trigger draft"))
    {
        const NativeTriggerZone zone{draft.id.data(),draft.half_extents,draft.enabled,draft.enter_door,draft.leave_door};
        std::string error;
        const bool changed=draft.adding?edit_.AddTriggerZone(zone,draft.position,error):
            edit_.ConfigureSelectedTriggerZone(zone,draft.position,error);
        if(changed)
        {
            const auto step=*edit_.SelectedStep();
            FillTriggerDraft(edit_.Project().bricks[step],step);
            status_="TriggerZone draft applied. Undo or Save.";
            return;
        }
        status_=std::move(error);
    }
    ImGui::SameLine();
    if(ImGui::Button(draft.adding?"Cancel trigger draft":"Revert trigger draft"))
    {
        if(draft.adding)draft={};
        else
        {
            const auto step=*edit_.SelectedStep();
            FillTriggerDraft(edit_.Project().bricks[step],step);
        }
        return;
    }
    if(!draft.adding&&ImGui::Button("Remove TriggerZone"))
    {
        std::string error;
        if(edit_.RemoveSelectedTriggerZone(error))
        {
            draft={};
            status_="TriggerZone removed. Undo restores it; Save writes the Recipe.";
        }
        else status_=std::move(error);
    }
}

void EditorWorkspace::DrawSceneHierarchy()
{
    if (!hierarchy_open_ || !edit_.HasSource()) return;
    const auto& area=ImGui::GetMainViewport()->WorkPos;
    if (!dock_layout_wide_)
    {
        ImGui::SetNextWindowSize({250.F,300.F},ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos({area.x+8.F,area.y+38.F},ImGuiCond_FirstUseEver);
    }
    if (ImGui::Begin("Scene Hierarchy",&hierarchy_open_))
    {
        const auto& project=edit_.Project();
        const auto& instances=project.static_instances;
        ImGui::BeginDisabled(drag_.has_value());
        if (!project.empty_scene)
        {
            ImGui::TextDisabled("Environment (root)");
            if (project.character)
                ImGui::TextDisabled("%s",project.character_binds_player ? "Character (player)" : "Character");
            for(const auto& actor:project.additional_actors)
            {
                const auto label="Character ("+actor.id+")";
                if(ImGui::Selectable(label.c_str(),additional_selection_==actor.id))
                {
                    trigger_draft_={};
                    additional_selection_=actor.id;
                    additional_position_draft_=actor.binding.character_position;
                    additional_yaw_draft_=actor.yaw_degrees;
                    additional_route_goal_draft_=actor.binding.character_route_goal.value_or(std::array<float,3>{});
                    static_selection_.clear();
                    inspector_open_=true;inspector_focus_=true;
                }
            }
        }
        else ImGui::TextDisabled("Empty scene");
        for (const auto step : editable_doors_)
        {
            const auto name="Door Brick · step " + std::to_string(step+1);
            if (ImGui::Selectable(name.c_str(),static_selection_.empty() && edit_.SelectedStep()==step) &&
                edit_.SelectStep(step))
            {
                trigger_draft_={};door_id_draft_={};
                additional_selection_.clear();
                static_selection_.clear();
                draft_=project.bricks[step].position;
                inspector_open_=true;
                inspector_focus_=true;
            }
        }
        ImGui::SeparatorText("Trigger zones");
        ImGui::BeginDisabled(edit_.IsDirty());
        if(ImGui::Button("Install TriggerZone Brick"))
        {
            std::string error;
            auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
            auto next=edit_.InstallTriggerZoneBrick(error,[&](const NativeProject& candidate,std::string& diagnostic) {
                if(PrepareScene(candidate,*renderer,doors))return true;
                diagnostic="Could not prepare installed Brick scene.";return false;
            });
            if(next)
            {
                AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                status_="Canonical TriggerZone Brick installed; original lock retained.";
                ImGui::EndDisabled();ImGui::EndDisabled();ImGui::End();return;
            }
            status_=std::move(error);
        }
        ImGui::EndDisabled();
        ImGui::BeginDisabled(project.empty_scene||!project.player_spawn);
        if(ImGui::Button("Add TriggerZone"))
        {
            trigger_draft_={};trigger_draft_.adding=true;
            trigger_draft_.position=*project.player_spawn;
            trigger_draft_.position[1]+=.5F;trigger_draft_.position[2]+=.8F;
            std::string id;
            for(unsigned n=1;n<=65;++n)
            {
                id="trigger_"+std::to_string(n);
                if(std::ranges::none_of(project.bricks,[&](const auto& b){return b.trigger_zone&&b.trigger_zone->instance_id==id;}))break;
            }
            std::copy(id.begin(),id.end(),trigger_draft_.id.begin());
            static_selection_.clear();additional_selection_.clear();
            inspector_open_=true;inspector_focus_=true;
        }
        ImGui::EndDisabled();
        for(std::size_t step=0;step<project.bricks.size();++step)
        {
            const auto& brick=project.bricks[step];
            if(!brick.trigger_zone)continue;
            const auto label="TriggerZone ("+brick.trigger_zone->instance_id+")";
            if(ImGui::Selectable(label.c_str(),!trigger_draft_.adding&&additional_selection_.empty()&&
                static_selection_.empty()&&edit_.SelectedStep()==step)&&edit_.SelectStep(step))
            {
                static_selection_.clear();additional_selection_.clear();
                FillTriggerDraft(brick,step);
                inspector_open_=true;inspector_focus_=true;
            }
        }
        ImGui::SeparatorText("Static instances");
        ImGui::SetNextItemWidth(-1.F);
        ImGui::InputTextWithHint("##FilterInstances","Filter instances",hierarchy_filter_.data(),hierarchy_filter_.size());
        const std::string_view filter=hierarchy_filter_.data();
        unsigned visible=0;
        for (const auto& instance : instances)
        {
            if (!filter.empty() && instance.id.find(filter)==std::string::npos) continue;
            ++visible;
            ImGui::PushID(instance.id.c_str());
            if (ImGui::Selectable(instance.id.c_str(),instance.id==static_selection_))
            {
                trigger_draft_={};
                additional_selection_.clear();
                static_selection_=instance.id;
                FillStaticTransformDraft(instance);
                inspector_open_=true;
                inspector_focus_=true;
            }
            ImGui::PopID();
        }
        ImGui::TextDisabled("%u / %zu instances",visible,instances.size());
        ImGui::EndDisabled();
    }
    ImGui::End();
}

void EditorWorkspace::DrawDoorIdentityInspector(std::size_t step)
{
    const auto& id=edit_.Project().bricks[step].door_instance_id;
    auto& draft=door_id_draft_;
    const auto reset=[&] {
        draft={};draft.step=step;draft.committed=id;
        std::copy(id.begin(),id.end(),draft.value.begin());
    };
    if(draft.step!=step||draft.committed!=id)reset();
    ImGui::SeparatorText("Door identity");
    ImGui::TextWrapped(id.empty()?"Anonymous Door. Assign an explicit ID to use it as a TriggerZone target.":
        "Stable Door ID. Remove TriggerZone references before renaming.");
    ImGui::InputText("Door ID",draft.value.data(),draft.value.size());
    if(ImGui::Button("Apply Door ID"))
    {
        std::string error;
        if(edit_.SetSelectedDoorInstanceId(draft.value.data(),error))
        {
            draft={};status_="Door ID applied. Use Undo or Save.";return;
        }
        status_=std::move(error);
    }
    ImGui::SameLine();
    if(ImGui::Button("Revert Door ID"))reset();
}

void EditorWorkspace::DrawDoorAudioInspector(std::size_t step)
{
    const auto& id=edit_.Project().bricks[step].door_instance_id;
    const auto committed=edit_.SelectedDoorAudioBinding();
    auto& draft=door_audio_draft_;
    const auto reset=[&]{
        draft={};draft.step=step;draft.door_id=id;draft.committed=committed;
        if(committed&&committed->manifest.size()<draft.value.size())
            std::copy(committed->manifest.begin(),committed->manifest.end(),draft.value.begin());
    };
    if(draft.step!=step||draft.door_id!=id||draft.committed!=committed)reset();
    ImGui::SeparatorText("Door audio");
    if(committed){
        ImGui::TextWrapped("Bound AudioAsset: %s",committed->manifest.c_str());
        ImGui::TextWrapped("SHA-256: %s",committed->sha256.c_str());
    }else ImGui::TextUnformatted("Built-in open/close cue");
    ImGui::TextWrapped("Explicit Project-relative manifest. Apply validates the exact reviewed bytes; no sound is played.");
    if(id.empty()){ImGui::TextDisabled("Assign a stable Door ID to bind an AudioAsset.");return;}
    // Keep the visible label and edit frame inside narrow Inspector docks.
    ImGui::TextUnformatted("Door audio manifest");
    ImGui::SetNextItemWidth(-1.F);
    ImGui::InputText("##Door audio manifest",draft.value.data(),draft.value.size());
    if(ImGui::Button("Apply Door audio"))
    {
        std::string error;
        if(edit_.SetSelectedDoorAudio(std::string(draft.value.data()),error)){
            draft={};status_="Door audio applied. Use Undo or Save.";return;
        }
        status_=std::move(error);
    }
    ImGui::BeginDisabled(!committed);
    if(ImGui::Button("Clear Door audio"))
    {
        std::string error;
        if(edit_.SetSelectedDoorAudio(std::nullopt,error)){
            draft={};status_="Door uses built-in cue. Use Undo or Save.";
        }else status_=std::move(error);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if(ImGui::Button("Revert Door audio draft"))reset();
}

void EditorWorkspace::DrawInspector()
{
    if (!inspector_open_ || !edit_.HasSource()) return;
    if (!dock_layout_wide_)
    {
        const auto* viewport=ImGui::GetMainViewport();
        ImGui::SetNextWindowSize({330.F,420.F},ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos({viewport->WorkPos.x+std::max(0.F,viewport->WorkSize.x-342.F),
            viewport->WorkPos.y+38.F},ImGuiCond_FirstUseEver);
    }
    if (inspector_focus_) ImGui::SetNextWindowFocus();
    inspector_focus_=false;
    if (ImGui::Begin("Inspector",&inspector_open_))
    {
        const auto& project=edit_.Project();
        const auto& instances=project.static_instances;
        ImGui::BeginDisabled(drag_.has_value());
        const auto trigger_step=edit_.SelectedStep();
        if(trigger_draft_.adding||(additional_selection_.empty()&&static_selection_.empty()&&trigger_step&&
            *trigger_step<project.bricks.size()&&project.bricks[*trigger_step].trigger_zone))
        {
            DrawTriggerInspector();
            if(!status_.empty())ImGui::TextWrapped("%s",status_.c_str());
            ImGui::EndDisabled();ImGui::End();return;
        }
        const auto actor=std::ranges::find(project.additional_actors,additional_selection_,&NativeActorInstance::id);
        if(actor!=project.additional_actors.end())
        {
            ImGui::SeparatorText("Scene character placement");
            ImGui::TextUnformatted(actor->id.c_str());
            ImGui::InputFloat3("Position (m)",additional_position_draft_.data(),"%.2f");
            ImGui::InputFloat("Yaw (deg)",&additional_yaw_draft_,5.F,15.F,"%.1f");
            ImGui::TextDisabled(actor->binding.character_route_goal?"Scene anchored, routed locomotion.":"Scene anchored, standalone authored motion.");
            ImGui::BeginDisabled(edit_.IsDirty()||actor->binding.character_motion||
                actor->binding.character_locomotion||actor->binding.character_route_goal);
            if(ImGui::Button("Snap draft Y to ground"))
            {
                std::string error;
                const auto snap=edit_.SuggestAdditionalActorGroundPlacement(actor->id,additional_position_draft_,error);
                if(snap)
                {
                    additional_position_draft_=*snap;
                    status_="Draft Y snapped to the walkable collision surface. Apply actor placement to save.";
                }
                else status_=std::move(error);
            }
            ImGui::EndDisabled();
            const bool changed=additional_position_draft_!=actor->binding.character_position||
                additional_yaw_draft_!=actor->yaw_degrees;
            bool replaced=false;
            ImGui::BeginDisabled(edit_.IsDirty()||!changed);
            if(ImGui::Button("Apply actor placement"))
            {
                const auto id=actor->id;std::string error;
                auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
                auto next=edit_.ConfigureAdditionalActorPlacement(id,additional_position_draft_,additional_yaw_draft_,error,
                    [&](const NativeProject& candidate,std::string& diagnostic){
                        if(PrepareScene(candidate,*renderer,doors))return true;
                        diagnostic="Could not prepare additional actor placement; descriptor unchanged.";return false;
                    });
                if(next)
                {
                    AdoptPreparedProject(std::move(*next),std::move(renderer),std::move(doors));
                    additional_selection_=id;
                    const auto selected=std::ranges::find(edit_.Project().additional_actors,id,&NativeActorInstance::id);
                    if(selected!=edit_.Project().additional_actors.end())
                    {
                        additional_position_draft_=selected->binding.character_position;
                        additional_yaw_draft_=selected->yaw_degrees;
                        additional_route_goal_draft_=selected->binding.character_route_goal.value_or(std::array<float,3>{});
                    }
                    replaced=true;
                    status_="Additional actor placement saved.";
                }
                else status_=std::move(error);
            }
            ImGui::EndDisabled();
            // Placement may have adopted a new Project; never dereference
            // the old actor iterator after that transaction.
            if(!replaced&&actor->binding.character_route_goal)
            {
                ImGui::SeparatorText("Navigation route");
                ImGui::InputFloat3("Goal (m)",additional_route_goal_draft_.data(),"%.2f");
                ImGui::TextDisabled("Goal must be reachable on the committed navigation mesh.");
                ImGui::BeginDisabled(edit_.IsDirty()||changed||additional_route_goal_draft_==*actor->binding.character_route_goal);
                if(ImGui::Button("Apply route goal"))
                {
                    const auto id=actor->id;std::string error;
                    auto prepared_renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
                    auto next=edit_.ConfigureAdditionalActorRouteGoal(id,additional_route_goal_draft_,error,
                        [&](const NativeProject& candidate,std::string& diagnostic){
                            if(PrepareScene(candidate,*prepared_renderer,doors))return true;
                            diagnostic="Could not prepare changed NPC route; descriptor unchanged.";return false;
                        });
                    if(next)
                    {
                        AdoptPreparedProject(std::move(*next),std::move(prepared_renderer),std::move(doors));
                        additional_selection_=id;
                        const auto selected=std::ranges::find(edit_.Project().additional_actors,id,&NativeActorInstance::id);
                        if(selected!=edit_.Project().additional_actors.end())
                        {
                            additional_position_draft_=selected->binding.character_position;
                            additional_yaw_draft_=selected->yaw_degrees;
                            additional_route_goal_draft_=*selected->binding.character_route_goal;
                        }
                        replaced=true;
                        status_="Additional actor route goal saved.";
                    }
                    else status_=std::move(error);
                }
                ImGui::EndDisabled();
            }
            if(!replaced&&actor->binding.character_walk_support&&actor->binding.character_locomotion&&
                actor->binding.character_locomotion->walk_cycle_meters&&!actor->support_sole_material.empty())
            {
                const auto& committed=*actor->binding.character_walk_support;
                const float committed_stride=*actor->binding.character_locomotion->walk_cycle_meters;
                if(additional_support_actor_!=actor->id||!additional_support_draft_)
                {
                    additional_support_actor_=actor->id;
                    additional_support_stride_=committed_stride;
                    additional_support_draft_=committed;
                }
                ImGui::SeparatorText("Signed routed foot support");
                ImGui::TextWrapped("Sole: %s",actor->support_sole_material.c_str());
                ImGui::TextWrapped("Physical route and signed contact identity stay unchanged.");
                const auto tune_width=std::min(164.F,ImGui::GetContentRegionAvail().x*.52F);
                ImGui::SetNextItemWidth(tune_width);
                ImGui::InputFloat("Stride (m)",&additional_support_stride_,.05F,.2F,"%.3f");
                for(size_t side=0;side<2;++side)
                {
                    ImGui::PushID(static_cast<int>(side));
                    auto& c=(*additional_support_draft_)[side];
                    ImGui::TextUnformatted(side==0?"Left foot":"Right foot");
                    std::array<float,3> phase{c.window.begin,c.window.end,c.window.fade};
                    ImGui::TextUnformatted("Phase: begin / end / fade");
                    ImGui::SetNextItemWidth(-1.F);
                    if(ImGui::InputFloat3("##phase",phase.data(),"%.3f"))
                        c.window={phase[0],phase[1],phase[2]};
                    ImGui::SetNextItemWidth(tune_width);
                    ImGui::InputFloat("Correction (m)",&c.max_correction_m,.005F,.01F,"%.3f");
                    ImGui::SetNextItemWidth(tune_width);
                    ImGui::InputFloat("Plant slip (m/s)",&c.max_planted_slip_mps,.01F,.03F,"%.3f");
                    ImGui::SetNextItemWidth(tune_width);
                    ImGui::InputFloat("Edge slip (m/s)",&c.max_support_edge_slip_mps,.05F,.2F,"%.3f");
                    ImGui::PopID();
                }
                const bool support_changed=additional_support_stride_!=committed_stride||*additional_support_draft_!=committed;
                ImGui::BeginDisabled(!support_changed);
                if(ImGui::Button("Revert support draft"))
                {additional_support_stride_=committed_stride;additional_support_draft_=committed;}
                ImGui::EndDisabled();
                ImGui::BeginDisabled(edit_.IsDirty()||changed||!support_changed);
                if(ImGui::Button("Apply routed support tuning"))
                {
                    const auto id=actor->id;std::string error;
                    auto prepared_renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
                    auto next=edit_.ConfigureAdditionalActorSupportTuning(id,additional_support_stride_,*additional_support_draft_,error,
                        [&](const NativeProject& candidate,std::string& diagnostic){
                            if(PrepareScene(candidate,*prepared_renderer,doors))return true;
                            diagnostic="Could not prepare routed support candidate; descriptor unchanged.";return false;
                        });
                    if(next)
                    {
                        AdoptPreparedProject(std::move(*next),std::move(prepared_renderer),std::move(doors));
                        additional_selection_=id;additional_support_draft_.reset();
                        replaced=true;
                        status_="Routed support tuning saved.";
                    }
                    else status_=std::move(error);
                }
                ImGui::EndDisabled();
            }
            else if(!replaced){additional_support_actor_.clear();additional_support_draft_.reset();}
            if(!replaced)DrawRemoveAdditionalSceneCharacter(actor->id);
            ImGui::EndDisabled();
            ImGui::End();
            return; // Never edit the primary actor's material via secondary selection.
        }
        const auto current=std::ranges::find(instances,static_selection_,&NativeStaticInstance::id);
        if (current!=instances.end())
        {
            if (static_inspector_revision_!=edit_.GeometryRevision())
            {
                FillStaticTransformDraft(*current);
            }
            ImGui::SeparatorText("Instance properties");
            ImGui::TextWrapped("%s",current->id.c_str());
            ImGui::TextDisabled("Position (m): X, Y, Z");
            ImGui::TextWrapped("%s",current->manifest.c_str());
            if(DrawStaticRevision(*current)){ImGui::EndDisabled();ImGui::End();return;}
            ImGui::SetNextItemWidth(-1.F);
            ImGui::InputFloat3("##InstancePosition",static_edit_position_.data(),"%.2f");
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Position in metres (X, Y, Z)");
            ImGui::SetNextItemWidth(140.F);
            ImGui::InputFloat("Yaw (degrees)",&static_edit_yaw_,0.F,0.F,"%.2f");
            ImGui::SetNextItemWidth(140.F);
            ImGui::InputFloat("Uniform scale",&static_edit_scale_,0.F,0.F,"%.3f");
            ImGui::BeginDisabled(static_edit_position_==current->position &&
                static_edit_yaw_==current->yaw_degrees && static_edit_scale_==current->uniform_scale);
            const bool move=ImGui::Button("Apply Transform");
            ImGui::EndDisabled();
            ImGui::SameLine();
            const bool remove=ImGui::Button("Remove Instance");
            if (move || remove)
            {
                std::string error;
                const auto id=static_selection_;
                if (move ? edit_.TransformStaticInstance(id,static_edit_position_,static_edit_yaw_,static_edit_scale_,error) :
                           edit_.RemoveStaticInstance(id,error))
                {
                    if (SyncStaticGeometry()) status_=(move ? "Transformed " : "Removed ") + id + ". Use Undo or Save.";
                    if (remove) static_selection_.clear();
                }
                else if (!error.empty()) status_=std::move(error);
            }
            ImGui::BeginDisabled(move || remove || current->presentation_background || edit_.Project().static_instances.size()>=64);
            const bool duplicate=ImGui::Button("Duplicate Instance");
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Copy the current scene instance, offset +1 m on X. No asset files are copied.");
            ImGui::EndDisabled();
            if (duplicate)
            {
                std::string error;
                if (auto id=edit_.DuplicateStaticInstance(static_selection_,error))
                {
                    static_selection_=*id;
                    FillStaticTransformDraft(edit_.Project().static_instances.back());
                    if (SyncStaticGeometry()) status_="Duplicated as " + *id + ". Use Undo or Save.";
                }
                else if (!error.empty()) status_=std::move(error);
            }
            bool collision_changed=false;
            if (!move && !remove && !duplicate && !current->presentation_background)
            {
                bool casts=current->casts_scene_shadow;
                if (ImGui::Checkbox("Cast Scene Shadow",&casts))
                {
                    collision_changed=true; // The shared geometry revision invalidates current.
                    std::string error;
                    if (edit_.SetStaticInstanceSceneShadowCasting(static_selection_,casts,error))
                    {
                        if (SyncStaticGeometry()) status_="Updated scene shadow casting. Use Undo or Save.";
                    }
                    else if (!error.empty()) status_=std::move(error);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Only casts scene light shadows. Color, hard depth, picking and collision stay unchanged.");
            }
            if (!move && !remove && !duplicate && !collision_changed && current->presentation_background)
                ImGui::TextDisabled("Presentation background: visible in Play; no picking or collision.");
            if (!move && !remove && !duplicate && !collision_changed && current->collision_partition)
                ImGui::TextDisabled("Independent mesh collider: stays separate from the base room.");
            if (!move && !remove && !duplicate && !collision_changed && !current->presentation_background && !current->collision_partition)
            {
                const auto apply_collision=[&](bool enabled,std::optional<StaticCollisionBox> box) {
                    collision_changed=true;
                    std::string error;
                    if (edit_.SetStaticInstanceCollision(static_selection_,enabled,box,error))
                    {
                        if (SyncStaticGeometry()) status_=box ? "Box proxy applied. Use Undo or Save."
                            : enabled ? "Mesh collision enabled. Use Undo or Save."
                            : "Visual only: no collision or navigation obstacle. Use Undo or Save.";
                    }
                    else if (!error.empty()) status_=std::move(error);
                };
                const auto mode=current->collision_box ? "Box proxy" : current->mesh_collision ? "Mesh" : "Visual only";
                bool open_box=false;
                if (ImGui::BeginCombo("Collision",mode))
                {
                    if (ImGui::Selectable("Mesh",!current->collision_box && current->mesh_collision))
                        apply_collision(true,std::nullopt);
                    if (!collision_changed && ImGui::Selectable("Visual only",!current->mesh_collision))
                        apply_collision(false,std::nullopt);
                    if (!collision_changed && ImGui::Selectable("Box proxy",current->collision_box.has_value()))
                        open_box=true;
                    ImGui::EndCombo();
                }
                if (open_box) ImGui::SetNextItemOpen(true);
                if (!collision_changed && ImGui::CollapsingHeader("Box Collision Proxy"))
                {
                    ImGui::TextDisabled("Local space in metres, before instance yaw and scale.");
                    const auto offset=static_cast<std::size_t>(current-instances.begin());
                    const auto& fits=edit_.Project().static_box_fits;
                    const bool can_fit=offset<fits.size() && fits[offset].has_value();
                    ImGui::BeginDisabled(!can_fit);
                    if (ImGui::Button("Fit Box to Mesh")) static_edit_box_=*fits[offset];
                    ImGui::EndDisabled();
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                        ImGui::SetTooltip(can_fit ? "Fill the draft from the verified mesh. Use Apply Box Proxy to commit."
                            : "The mesh bounds do not fit the supported proxy limits.");
                    ImGui::InputFloat3("Box center",static_edit_box_.center.data(),"%.2f");
                    ImGui::InputFloat3("Box half sizes",static_edit_box_.half_extents.data(),"%.2f");
                    ImGui::BeginDisabled(current->collision_box==std::optional{static_edit_box_});
                    if (ImGui::Button("Apply Box Proxy")) apply_collision(true,static_edit_box_);
                    ImGui::EndDisabled();
                }
            }
            if (!move && !remove && !duplicate && !collision_changed && ImGui::CollapsingHeader("Base Color"))
            {
                ImGui::TextDisabled("Opaque color under the existing scene light (linear RGB).");
                ImGui::SetNextItemWidth(-1.F);
                ImGui::ColorEdit3("##StaticBaseColor",static_edit_color_.data(),ImGuiColorEditFlags_Float);
                ImGui::BeginDisabled(static_edit_color_==current->base_color_linear.value_or(
                    std::array{0.125F,0.75F,0.5F}));
                const bool apply_color=ImGui::Button("Apply Color");
                ImGui::EndDisabled();
                ImGui::SameLine();
                ImGui::BeginDisabled(!current->base_color_linear);
                const bool clear_color=ImGui::Button("Use Default");
                ImGui::EndDisabled();
                if (apply_color || clear_color)
                {
                    std::string error;
                    const auto color=apply_color ? std::optional{static_edit_color_} : std::nullopt;
                    if (edit_.SetStaticInstanceBaseColor(static_selection_,color,error))
                    {
                        if (SyncStaticGeometry()) status_="Updated base color. Use Undo or Save.";
                    }
                    else if (!error.empty()) status_=std::move(error);
                }
            }
        }
        else
        {
            if (!static_selection_.empty()) static_selection_.clear();
            if (const auto step=edit_.SelectedStep();step&&*step<project.bricks.size()&&project.bricks[*step].locked)
            {
                DrawDoorIdentityInspector(*step);
                DrawDoorAudioInspector(*step);
                ImGui::TextDisabled("Door: use the scene's transform controls.");
                if(!status_.empty())ImGui::TextWrapped("%s",status_.c_str());
            }
            else ImGui::TextDisabled("Select an instance in the hierarchy or viewport.");
        }
        ImGui::EndDisabled();
        ImGui::SeparatorText("Character authoring");
        DrawCharacterIdentityEditor();
        DrawFaceLayerMaterialEditor();
        DrawCharacterBaseColorEditor();
        DrawCharacterRampNormalGuideEditor();
        DrawCharacterFacePaintedShadowEditor();
        DrawCharacterGarmentSolverEditor();
        DrawCharacterHairStyleEditor();
        DrawOutlineMaterialEditor();
        DrawCorrectivePitchEditor();
        DrawCameraMorphEditor();
    }
    ImGui::End();
}

void EditorWorkspace::DrawFirstEnvironment()
{
    if (!edit_.Project().empty_scene || !edit_.HasSource()) return;
    DrawSceneAssetPicker();
    ImGui::SameLine();
    ImGui::BeginDisabled(environment_manifest_[0]=='\0');
    if (ImGui::Button("Bind First Environment"))
    {
        std::string error;
        auto next = edit_.BindFirstEnvironment(std::filesystem::u8path(environment_manifest_.data()),error);
        if (next)
        {
            if (ReplaceProject(std::move(*next),error))
            {
                orbit_.reset();
                environment_manifest_.fill('\0');
                status_ = "Verified Scene Asset bound and saved.";
            }
            else status_ = "Binding saved, but viewport failed; reload after resolving the rendering error. " + error;
        }
        else status_ = std::move(error);
    }
    ImGui::EndDisabled();
}

void EditorWorkspace::DrawExport(bool show_button,bool requested)
{
    const bool eligible=edit_.CanExport() && !drag_;
    ImGui::BeginDisabled(!eligible || export_.Running());
    const bool open=show_button && ImGui::Button("Export Project");
    ImGui::EndDisabled();
    if (show_button && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s",eligible ? "Export the saved Project as a standalone bundle." :
            "Bind an environment and save the Recipe before exporting.");
    if (eligible && !export_.Running() && (open || requested))
    {
        const auto project=edit_.ProjectFolder();
        auto destination=project;
        destination+=" - Build";
        const auto fill=[](auto& buffer,const std::filesystem::path& path) {
            const auto bytes=path.u8string();
            buffer.fill('\0');
            if (bytes.size()<buffer.size()) std::ranges::copy(bytes,buffer.begin());
        };
        fill(export_root_,project);
        fill(export_destination_,destination);
        export_status_.clear();
        ImGui::OpenPopup("Standalone Export");
    }
    ImGui::SetNextWindowSize(ImVec2(680,0),ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Standalone Export",nullptr,ImGuiWindowFlags_AlwaysAutoResize)) return;
    const bool running=export_.Running();
    ImGui::TextUnformatted("Exports the saved Recipe. Preview changes are not included.");
    ImGui::BeginDisabled(running);
    ImGui::SetNextItemWidth(460);
    ImGui::InputText("Project root",export_root_.data(),export_root_.size());
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Use the Project folder unless this Project refers to assets in a shared parent.");
    ImGui::SetNextItemWidth(460);
    ImGui::InputText("New output folder",export_destination_.data(),export_destination_.size());
    ImGui::BeginDisabled(!eligible || export_root_[0]=='\0' || export_destination_[0]=='\0');
    if (ImGui::Button("Build Standalone"))
        export_.Start(edit_,std::filesystem::u8path(export_root_.data()),
            std::filesystem::u8path(export_destination_.data()),export_status_);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Close") && !export_.Running()) ImGui::CloseCurrentPopup();
    ImGui::EndDisabled();
    if (!export_status_.empty()) ImGui::TextWrapped("%s",export_status_.c_str());
    ImGui::EndPopup();
}

void EditorWorkspace::DrawPresentationSettings(bool detached)
{
    const auto& project=edit_.Project();
    if (const auto* preset = project.SelectedFidelity())
    {
        if (ImGui::BeginCombo(PresentationField("Fidelity preview",detached,265.F).c_str(),preset->label.c_str()))
        {
            for (std::size_t n = 0; n < project.fidelity_profiles.size(); ++n)
            {
                ImGui::PushID(static_cast<int>(n));
                const auto& candidate = project.fidelity_profiles[n];
                if (ImGui::Selectable(candidate.label.c_str(),project.active_fidelity == n) &&
                    edit_.PreviewFidelity(n))
                {
                    scene_->ApplyFidelity(candidate);
                    if (const auto* preview = edit_.ActorOutlinePreview()) scene_->SetActorOutlinePreview(*preview);
                    SyncKeyPreviews(edit_,*scene_);
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Applies to this edit session and its Play run. Export uses the saved preset.");
        if (const auto* saved=edit_.SavedFidelity())
        {
            PresentationText((std::string("Project default: ")+saved->label).c_str(),detached,false);
            if (!detached) ImGui::SameLine();
            ImGui::BeginDisabled(drag_.has_value() || !edit_.CanSaveFidelityDefault());
            if (ImGui::Button(detached ? "Save as project default" : "Set preview as Project default"))
            {
                std::string error;
                status_=edit_.SaveFidelityDefault(error) ?
                    "Project default saved. Temporary lighting and outline previews were not saved." : error;
            }
            ImGui::EndDisabled();
        }
        const bool toggle_outline_panel = detached ? pending_outline_panel_ : ImGui::Shortcut(ImGuiKey_F7,ImGuiInputFlags_RouteGlobal);
        if (detached) pending_outline_panel_=false;
        const bool wider = ImGui::Shortcut(ImGuiMod_Alt|ImGuiKey_RightBracket,ImGuiInputFlags_RouteGlobal);
        const bool narrower = ImGui::Shortcut(ImGuiMod_Alt|ImGuiKey_LeftBracket,ImGuiInputFlags_RouteGlobal);
        if (restore_panel_states_ || (detached && presentation_restore_headers_)) ImGui::SetNextItemOpen(outline_inspector_open_,ImGuiCond_Always);
        if (toggle_outline_panel && !ImGui::IsAnyItemActive() && !drag_)
            ImGui::SetNextItemOpen(!outline_inspector_open_,ImGuiCond_Always);
        outline_inspector_open_ = ImGui::CollapsingHeader("Character outline preview");
        if (outline_inspector_open_)
        {
            const auto& active = *project.SelectedFidelity();
            auto style = edit_.ActorOutlinePreview() ? *edit_.ActorOutlinePreview() : active.actor_outline;
            PresentationText("Session and Play only. Saved presets are unchanged.",detached,false);
            PresentationText("Alt+[ / Alt+] trims both widths",detached);
            const bool blocked = !active.outlines || drag_.has_value();
            bool changed = !blocked && !ImGui::IsAnyItemActive() && wider != narrower;
            if (changed)
            {
                const auto step = wider ? 0.25F : -0.25F;
                style.lit_pixels = std::clamp(style.lit_pixels+step,0.F,6.F);
                style.shadow_pixels = std::clamp(style.shadow_pixels+step,0.F,6.F);
            }
            ImGui::BeginDisabled(blocked);
            changed |= ImGui::SliderFloat(PresentationField("Lit width (px)",detached).c_str(),&style.lit_pixels,0.F,6.F,"%.2f");
            changed |= ImGui::SliderFloat(PresentationField("Shadow width (px)",detached).c_str(),&style.shadow_pixels,0.F,6.F,"%.2f");
            changed |= ImGui::ColorEdit3(PresentationField("Ink (linear RGB)",detached).c_str(),style.linear_ink.data(),ImGuiColorEditFlags_Float);
            if (changed && edit_.PreviewActorOutline(style)) scene_->SetActorOutlinePreview(style);
            if (ImGui::Button("Reset to preset"))
            {
                edit_.ResetActorOutlinePreview();
                scene_->SetActorOutlinePreview(active.actor_outline);
            }
            ImGui::EndDisabled();
        }
    }
    if (const auto* active=project.SelectedFidelity())
    {
        if (!active->actor_moods.empty())
        {
            const auto& id=edit_.PresentationMoodPreview();
            const auto mood=std::ranges::find(active->actor_moods,id,&NativeActorMood::id);
            ImGui::BeginDisabled(drag_.has_value() || edit_.SceneKeyLightPreview() ||
                edit_.SceneShadowPreview() || edit_.ActorKeyLightPreview() || edit_.FaceKeyPreview());
            if (ImGui::BeginCombo(PresentationField("Emotion preview",detached,265.F).c_str(),mood==active->actor_moods.end() ? "Base" : mood->label.c_str()))
            {
                const auto choose=[&](std::string_view selected) {
                    const auto old=edit_.PresentationMoodPreview();
                    if (!edit_.PreviewPresentationMood(selected)) return;
                    if (!scene_->ApplyPresentationMood(*active,selected))
                    {
                        edit_.PreviewPresentationMood(old);
                        status_="Requested emotion preview is unavailable on this renderer.";
                    }
                    else if (selected.empty()) SyncKeyPreviews(edit_,*scene_);
                };
                if (ImGui::Selectable("Base",id.empty())) choose({});
                for (const auto& candidate:active->actor_moods)
                    if (ImGui::Selectable(candidate.label.c_str(),id==candidate.id)) choose(candidate.id);
                ImGui::EndCombo();
            }
            ImGui::EndDisabled();
            if (!id.empty()) PresentationText("Face light can be edited for this emotion; return to Base for body and scene lighting.",detached);
        }
        if (project.character) DrawFaceKeyPreview(*active,detached);
        ImGui::BeginDisabled(!edit_.PresentationMoodPreview().empty());
        if (project.character) DrawActorKeyPreview(*active,detached);
        DrawSceneKeyPreview(*active,detached);
        DrawSceneShadowPreview(*active,detached);
        DrawSceneWind(detached);
        ImGui::EndDisabled();
    }
    if (detached) presentation_restore_headers_=false;
}

void EditorWorkspace::ConfigureWorkspaceDock(unsigned int dock)
{
    const auto size=ImGui::GetMainViewport()->WorkSize;
    if (!edit_.HasSource()) return;
    if (preserved_dock_layout_ && !request_layout_reset_) return;
    preserved_dock_layout_=false;
    const int desired=size.x<900.F || size.y<500.F ? 0 : size.x>=1500.F && size.y>=600.F ? 2 : 1;
    if (dock_initialized_ && !request_layout_reset_)
    {
        if (!responsive_layout_ || dock_layout_mode_==desired) return;
        // A deliberate user undock/close is authoritative; the adaptive
        // default changes only when its own three panels remain in place.
        if (dock_layout_mode_!=0)
        {
            const auto* scene=ImGui::FindWindowByName("Fate Scene");
            const auto* hierarchy=ImGui::FindWindowByName("Scene Hierarchy");
            const auto* inspector=ImGui::FindWindowByName("Inspector");
            const auto* presentation=ImGui::FindWindowByName("Presentation");
            if (!hierarchy_open_ || !inspector_open_ || !presentation_open_ || !scene || !hierarchy || !inspector || !presentation ||
                scene->DockId!=scene_dock_ || hierarchy->DockId!=hierarchy_dock_ || inspector->DockId!=inspector_dock_ ||
                presentation->DockId!=inspector_dock_)
            {
                responsive_layout_=false;
                return;
            }
        }
    }
    else if (!request_layout_reset_)
    {
        const auto* existing=ImGui::DockBuilderGetNode(dock);
        // Preserve any workspace layout restored after Play.
        if (existing && existing->IsSplitNode())
        {
            dock_initialized_=dock_layout_wide_=true;
            hierarchy_open_=inspector_open_=true;
            responsive_layout_=false;
            return;
        }
        if (desired==0) return; // first narrow startup retains the compact controls
    }
    request_layout_reset_=false;
    dock_initialized_=responsive_layout_=true;
    dock_layout_mode_=desired;
    if (dock_layout_wide_!=(desired!=0)) { restore_panel_states_=true;presentation_restore_headers_=true; }
    dock_layout_wide_=desired!=0;
    ImGui::DockBuilderRemoveNode(dock);
    ImGui::DockBuilderAddNode(dock,ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock,size);
    ImGuiID center=dock,hierarchy=0,inspector=0;
    if (dock_layout_wide_)
    {
        if (desired==2)
        {
            ImGui::DockBuilderSplitNode(center,ImGuiDir_Left,.17F,&hierarchy,&center);
            ImGui::DockBuilderSplitNode(center,ImGuiDir_Right,.28F,&inspector,&center);
        }
        else
        {
            ImGuiID side=0;
            ImGui::DockBuilderSplitNode(center,ImGuiDir_Right,.29F,&side,&center);
            ImGui::DockBuilderSplitNode(side,ImGuiDir_Up,.43F,&hierarchy,&inspector);
        }
        ImGui::DockBuilderDockWindow("Scene Hierarchy",hierarchy);
        ImGui::DockBuilderDockWindow("Inspector",inspector);
        ImGui::DockBuilderDockWindow("Presentation",inspector);
        presentation_open_=true;
        hierarchy_open_=inspector_open_=true;
    }
    else hierarchy_open_=inspector_open_=false;
    ImGui::DockBuilderDockWindow("Fate Scene",center);
    ImGui::DockBuilderFinish(dock);
    scene_dock_=center;hierarchy_dock_=hierarchy;inspector_dock_=inspector;
}

void EditorWorkspace::PollLocalDraftWindow()
{
#ifdef FATE_NATIVE_EDITOR_LOCAL_DRAFT_WINDOW
    if(local_draft_window_&&local_draft_window_->Running()){
        if(close_requested_){local_draft_window_->Stop(local_draft_window_status_);close_requested_=false;}
        local_draft_window_->Poll(local_draft_window_status_);
        local_draft_check_busy_=local_draft_window_->Running();
    }
#endif
}
#ifdef FATE_NATIVE_EDITOR_STATIC_CHARACTER_INSPECTION
std::string EditorWorkspace::StaticInspectionBlockReason()const
{
    const auto& p=edit_.Project();
    if(!edit_.HasSource()||edit_.IsDirty())return "Use a clean saved ordinary Project.";
    if(p.character||!p.additional_actors.empty())return "Static inspection initially requires a character-free Project, so no actor pose or cloth preview is retired.";
    if(std::ranges::any_of(p.bricks,[](const auto& b){return b.door_audio.has_value();}))
        return "This initial static inspection cannot suspend a Project with bound Door audio.";
    const auto& audio=door_audio_draft_;
    if(audio.step&&std::string_view(audio.value.data())!=(audio.committed?std::string_view(audio.committed->manifest):std::string_view{}))
        return "Apply or revert the Door audio draft before static inspection.";
    if(local_draft_check_busy_||drag_||export_.Running()||play_||close_requested_||discard_||
       creator_open_||generic_creator_active_||motion_audition_||motion_audition_popup_open_||
       preview_playing_||(orbit_&&orbit_->grabbed_panel))
        return "Finish the active preview, drag, Play, export or other editor operation first.";
    if(!scene_||rendered_geometry_revision_!=edit_.GeometryRevision())
        return "The ordinary scene renderer must be current before static inspection.";
    return {};
}
bool EditorWorkspace::DrawStaticSculptFields(std::string_view blocked)
{
    const auto reset=[&]{static_sculpt_metadata_.reset();static_sculpt_confirmed_=false;static_inspection_error_.clear();};
    ImGui::TextWrapped("Unsigned local sculpt pair: same saved source, neutral and saved relative-key weight. Metadata only until explicit confirmation of all paths and exact pins.");
    ImGui::SetNextItemWidth(620.F);bool changed=ImGui::InputText("Absolute artist-sculpt-comparison.json",static_sculpt_marker_.data(),static_sculpt_marker_.size());
    ImGui::SetNextItemWidth(620.F);changed|=ImGui::InputText("Expected sculpt comparison SHA-256",static_sculpt_sha_.data(),static_sculpt_sha_.size());
    if(changed)reset();
    ImGui::BeginDisabled(!blocked.empty()||!static_sculpt_marker_[0]||!static_sculpt_sha_[0]);
    if(ImGui::Button("Read sculpt comparison metadata only")){
        reset();try{static_sculpt_metadata_=ReadNativeStaticSculptComparisonMetadata(std::filesystem::u8path(static_sculpt_marker_.data()),static_sculpt_sha_.data(),static_inspection_error_);}
        catch(const std::exception& e){static_inspection_error_=e.what();}
    }ImGui::EndDisabled();
    if(static_sculpt_metadata_){
        const auto& m=*static_sculpt_metadata_;
        ImGui::TextWrapped("Pinned sculpt metadata only (external files not yet read): %s",m.MarkerSha256().c_str());
        if(ImGui::BeginChild("Sculpt comparison locked metadata",{700.F,270.F},ImGuiChildFlags_Borders)){
            const auto show=[](const char* label,const auto& row){ImGui::TextWrapped("%s: %s (%llu bytes)",label,row.path.string().c_str(),static_cast<unsigned long long>(row.bytes));ImGui::TextWrapped("SHA-256: %s",row.sha256.c_str());};
            show("Saved Blender source",m.Source());show("Explicit measured request",m.Request());show("Explicit frame input",m.FrameInput());
            ImGui::TextWrapped("Relative key %s | saved weight %.4f | coordinates SHA-256 %s",m.Key().name.c_str(),m.Key().weight,m.Key().coordinates_sha256.c_str());
            ImGui::Text("Metric pivot (native Y-up meters): %.4f, %.4f, %.4f",m.Pivot()[0],m.Pivot()[1],m.Pivot()[2]);
            ImGui::Text("Metric radius: %.4f m | Front %s",m.Radius(),m.Front().c_str());
            for(unsigned state=0;state<2;++state)for(const auto& role:m.Roles()[state]){
                ImGui::TextWrapped("%s | %s | object %s | material %s",state?"Posed":"Neutral",role.role.c_str(),role.object.c_str(),role.material.c_str());
                ImGui::TextWrapped("Raw SHA-256 %s | evaluated SHA-256 %s | pigment SHA-256 %s",role.raw_sha256.c_str(),role.evaluated_sha256.c_str(),role.png_sha256.c_str());
            }
            for(const auto& member:m.Files()){ImGui::TextWrapped("%s (%llu bytes)",(m.Marker().parent_path()/member.name).string().c_str(),static_cast<unsigned long long>(member.bytes));ImGui::TextWrapped("SHA-256: %s",member.sha256.c_str());}
        }ImGui::EndChild();
        ImGui::TextWrapped("Both static states are independently decoded; DCC protection/contact assertions are pinned, not recomputed. No v1 revision, FaceLight, morph/rig, stage, signing, Play or art approval.");
        ImGui::Checkbox("Confirm displayed sculpt dependencies and exact marker",&static_sculpt_confirmed_);
    }
    if(!blocked.empty())ImGui::TextWrapped("%.*s",static_cast<int>(blocked.size()),blocked.data());
    return blocked.empty()&&static_sculpt_metadata_&&static_sculpt_confirmed_;
}
bool EditorWorkspace::DrawStaticRevisionFields(std::string_view blocked)
{
    const auto reset_revision=[&]{
        static_inspection_metadata_.reset();static_inspection_revision_confirmed_=false;static_inspection_error_.clear();
    };
    ImGui::TextWrapped("Private unsigned artist revision. Read the exact marker metadata first. External saved source and request are not read until you explicitly confirm the displayed paths.");
    ImGui::SetNextItemWidth(620.F);
    bool changed=ImGui::InputText("Absolute artist-revision.json",static_inspection_marker_.data(),static_inspection_marker_.size());
    ImGui::SetNextItemWidth(620.F);
    changed|=ImGui::InputText("Expected revision SHA-256",static_inspection_marker_sha_.data(),static_inspection_marker_sha_.size());
    if(changed)reset_revision();
    ImGui::BeginDisabled(!blocked.empty()||!static_inspection_marker_[0]||!static_inspection_marker_sha_[0]);
    if(ImGui::Button("Read pinned revision metadata")){
        reset_revision();
        try{
            static_inspection_metadata_=ReadNativeStaticCharacterRevisionMetadata(
                std::filesystem::u8path(static_inspection_marker_.data()),static_inspection_marker_sha_.data(),static_inspection_error_);
        }catch(const std::exception& e){static_inspection_error_=e.what();}
    }
    ImGui::EndDisabled();
    if(static_inspection_metadata_){
        const auto& m=*static_inspection_metadata_;
        const auto source=m.Source().path.generic_u8string(),request=m.Request().path.generic_u8string();
        ImGui::TextUnformatted("Pinned metadata only (external files not yet read)");
        if(ImGui::BeginChild("Artist revision locked metadata",{700.F,270.F},ImGuiChildFlags_Borders)){
            ImGui::TextWrapped("Saved Blender source: %s",reinterpret_cast<const char*>(source.c_str()));
            ImGui::TextWrapped("Source SHA-256: %s",m.Source().sha256.c_str());
            ImGui::TextWrapped("Explicit request: %s",reinterpret_cast<const char*>(request.c_str()));
            ImGui::TextWrapped("Request SHA-256: %s",m.Request().sha256.c_str());
            ImGui::Text("Metric pivot (native Y-up meters): %.4f, %.4f, %.4f",m.Pivot()[0],m.Pivot()[1],m.Pivot()[2]);
            ImGui::Text("Metric radius: %.4f m | Front %s",m.Radius(),m.Front().c_str());
            for(const auto& role:m.Roles())ImGui::TextWrapped("%s | object %s | material %s",role.role.c_str(),role.object.c_str(),role.material.c_str());
            for(const auto& member:m.Files()){
                ImGui::TextWrapped("%s (%zu bytes)",member.name.c_str(),static_cast<std::size_t>(member.bytes));
                ImGui::TextWrapped("SHA-256: %s",member.sha256.c_str());
            }
        }
        ImGui::EndChild();
        ImGui::TextWrapped("The roles, metric frame and dependency pins are locked to this marker. Verification hashes the displayed local inputs; it never opens Blender, executes scripts, signs or approves art.");
        ImGui::Checkbox("Confirm displayed local paths and exact revision closure",&static_inspection_revision_confirmed_);
    }
    if(!blocked.empty())ImGui::TextWrapped("%.*s",static_cast<int>(blocked.size()),blocked.data());
    return blocked.empty()&&static_inspection_metadata_&&static_inspection_revision_confirmed_;
}
bool EditorWorkspace::DrawStaticComparisonModal()
{
    if(!ImGui::BeginPopupModal("Compare Artist Revision B",nullptr,ImGuiWindowFlags_AlwaysAutoResize))return false;
    const auto& inspection=*static_inspection_;
    ImGui::TextWrapped("B must use exactly A's native metric pivot, radius and front. Same camera, raster and unsigned NPR style; no simultaneous renderer or Project adoption.");
    const bool available=inspection.State()==EditorStaticCharacterInspection::Phase::Active&&inspection.RevisionA()&&!inspection.ShowingB()&&!inspection.RevisionB();
    const bool ready=DrawStaticRevisionFields(available?std::string_view{}:std::string_view("Return to retained A before reviewing B."));
    ImGui::BeginDisabled(!ready);
    if(ImGui::Button("Verify and compare B")){
        if(static_inspection_->RequestComparison(edit_,static_inspection_metadata_,static_inspection_azimuth_,
            static_cast<unsigned>(static_inspection_scale_),static_inspection_error_)){
            static_inspection_metadata_.reset();static_inspection_revision_confirmed_=false;ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndDisabled();ImGui::SameLine();
    if(ImGui::Button("Cancel comparison")){
        static_inspection_metadata_.reset();static_inspection_revision_confirmed_=false;static_inspection_error_.clear();ImGui::CloseCurrentPopup();
    }
    if(!static_inspection_error_.empty())ImGui::TextWrapped("Comparison B refused: %s",static_inspection_error_.c_str());
    ImGui::EndPopup();return true;
}
bool EditorWorkspace::DrawStaticInspectionOpen(bool show_button,bool requested)
{
    const auto blocked=StaticInspectionBlockReason();
    ImGui::BeginDisabled(!blocked.empty());
    const bool clicked=show_button&&ImGui::Button("Inspect Local Static Character...");
    ImGui::EndDisabled();
    if(show_button&&!blocked.empty()&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s",blocked.c_str());
    if((clicked||requested)&&blocked.empty()){
        static_inspection_path_.fill(0);static_inspection_sha_.fill(0);
        for(auto& role:static_inspection_roles_)role.fill(0);
        static_inspection_pivot_={};static_inspection_radius_=.65F;static_inspection_front_=1;
        static_inspection_metric_confirmed_=false;static_inspection_error_.clear();
        static_inspection_revision_mode_=false;static_inspection_revision_confirmed_=false;
        static_sculpt_mode_=static_sculpt_confirmed_=false;static_sculpt_metadata_.reset();static_sculpt_marker_.fill(0);static_sculpt_sha_.fill(0);
        static_inspection_marker_.fill(0);static_inspection_marker_sha_.fill(0);static_inspection_metadata_.reset();
        ImGui::OpenPopup("Local Static Character Inspection");static_inspection_modal_=true;
    }
    if(!ImGui::BeginPopupModal("Local Static Character Inspection",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        static_inspection_modal_=false;static_inspection_metadata_.reset();static_inspection_revision_confirmed_=false;static_sculpt_metadata_.reset();static_sculpt_confirmed_=false;return false;
    }
    static_inspection_modal_=true;
    const auto reset_revision=[&]{
        static_inspection_metadata_.reset();static_inspection_revision_confirmed_=false;static_inspection_error_.clear();
    };
    if(ImGui::RadioButton("Manual GLB",!static_inspection_revision_mode_&&!static_sculpt_mode_)&&(static_inspection_revision_mode_||static_sculpt_mode_)){
        static_inspection_revision_mode_=false;static_sculpt_mode_=false;static_sculpt_metadata_.reset();static_sculpt_confirmed_=false;reset_revision();
        static_inspection_path_.fill(0);static_inspection_sha_.fill(0);
        for(auto& role:static_inspection_roles_)role.fill(0);
        static_inspection_pivot_={};static_inspection_radius_=.65F;static_inspection_front_=1;static_inspection_metric_confirmed_=false;
    }
    ImGui::SameLine();
    if(ImGui::RadioButton("Artist revision manifest",static_inspection_revision_mode_)&&!static_inspection_revision_mode_){
        static_inspection_revision_mode_=true;static_sculpt_mode_=false;static_sculpt_metadata_.reset();static_sculpt_confirmed_=false;reset_revision();
        static_inspection_marker_.fill(0);static_inspection_marker_sha_.fill(0);
    }
    ImGui::SameLine();
    if(ImGui::RadioButton("Sculpt snapshot comparison",static_sculpt_mode_)&&!static_sculpt_mode_){
        static_sculpt_mode_=true;static_inspection_revision_mode_=false;reset_revision();
        static_sculpt_metadata_.reset();static_sculpt_confirmed_=false;static_sculpt_marker_.fill(0);static_sculpt_sha_.fill(0);
    }
    if(static_sculpt_mode_){
        const bool ready=DrawStaticSculptFields(blocked);
        ImGui::BeginDisabled(!ready);
        if(ImGui::Button("Verify and inspect sculpt comparison")){
            try{
                if(!static_inspection_)static_inspection_=std::make_shared<EditorStaticCharacterInspection>();
                if(static_inspection_->RequestSculptComparison(edit_,false,static_sculpt_metadata_,static_sculpt_sha_.data(),static_inspection_error_)){
                    static_inspection_busy_=true;static_inspection_modal_=false;static_inspection_scale_=1;static_inspection_azimuth_=0.F;
                    static_sculpt_metadata_.reset();static_sculpt_confirmed_=false;ImGui::CloseCurrentPopup();
                }
            }catch(const std::exception& e){static_inspection_error_=e.what();}
        }ImGui::EndDisabled();
    }else if(static_inspection_revision_mode_){
        const bool ready=DrawStaticRevisionFields(blocked);
        ImGui::BeginDisabled(!ready);
        if(ImGui::Button("Verify and inspect artist revision")){
            try{
                if(!static_inspection_)static_inspection_=std::make_shared<EditorStaticCharacterInspection>();
                if(static_inspection_->RequestRevision(edit_,false,static_inspection_metadata_,static_inspection_error_)){
                    static_inspection_busy_=true;static_inspection_modal_=false;
                    static_inspection_scale_=1;static_inspection_azimuth_=0.F;
                    static_inspection_metadata_.reset();static_inspection_revision_confirmed_=false;
                    ImGui::CloseCurrentPopup();
                }
            }catch(const std::exception& e){static_inspection_error_=e.what();}
        }
        ImGui::EndDisabled();
    }else{
        ImGui::TextWrapped("Read-only unsigned head surface. Provide an exact local embedded GLB content SHA-256, three distinct material names and explicit metric head framing. No rig, Project binding, signing, Play, physics or art approval.");
        ImGui::SetNextItemWidth(620.F);bool changed=ImGui::InputText("Absolute local GLB",static_inspection_path_.data(),static_inspection_path_.size());
        ImGui::SetNextItemWidth(620.F);changed|=ImGui::InputText("Expected GLB SHA-256",static_inspection_sha_.data(),static_inspection_sha_.size());
        constexpr std::array labels{"Skin material","Left eye material","Right eye material"};
        for(unsigned i=0;i<3;++i){ImGui::SetNextItemWidth(620.F);changed|=ImGui::InputText(labels[i],static_inspection_roles_[i].data(),static_inspection_roles_[i].size());}
        changed|=ImGui::InputFloat3("Head pivot (world meters)",static_inspection_pivot_.data(),"%.4f");
        changed|=ImGui::InputFloat("Head camera radius (meters)",&static_inspection_radius_,.05F,.1F,"%.4f");
        changed|=ImGui::RadioButton("Front +Z",&static_inspection_front_,1);ImGui::SameLine();
        changed|=ImGui::RadioButton("Front -Z",&static_inspection_front_,-1);
        if(changed)static_inspection_metric_confirmed_=false;
        ImGui::Checkbox("Confirm exact metric pivot, radius and front direction",&static_inspection_metric_confirmed_);
        if(!blocked.empty())ImGui::TextWrapped("%s",blocked.c_str());
        ImGui::BeginDisabled(!blocked.empty()||!static_inspection_metric_confirmed_||!static_inspection_path_[0]||
            !static_inspection_sha_[0]||std::ranges::any_of(static_inspection_roles_,[](const auto& r){return !r[0];}));
        if(ImGui::Button("Verify and inspect unsigned static source")){
            try{
                if(!static_inspection_)static_inspection_=std::make_shared<EditorStaticCharacterInspection>();
                const std::array<std::string,3> names{static_inspection_roles_[0].data(),static_inspection_roles_[1].data(),static_inspection_roles_[2].data()};
                if(static_inspection_->Request(edit_,false,std::filesystem::u8path(static_inspection_path_.data()),
                    static_inspection_sha_.data(),names,static_inspection_pivot_,static_inspection_radius_,
                    static_inspection_front_>0?"+z":"-z",static_inspection_error_)){
                    static_inspection_busy_=true;static_inspection_modal_=false;
                    static_inspection_scale_=1;static_inspection_azimuth_=0.F;ImGui::CloseCurrentPopup();
                }
            }catch(const std::exception& e){static_inspection_error_=e.what();}
        }
        ImGui::EndDisabled();
    }
    ImGui::SameLine();
    if(ImGui::Button("Cancel")){static_inspection_modal_=false;reset_revision();static_sculpt_metadata_.reset();static_sculpt_confirmed_=false;ImGui::CloseCurrentPopup();}
    if(!static_inspection_error_.empty())ImGui::TextWrapped("Static inspection refused: %s",static_inspection_error_.c_str());
    ImGui::EndPopup();return true; // no ordinary actions behind the modal
}
bool EditorWorkspace::DrawStaticCompanionModal()
{
    if(!ImGui::BeginPopupModal("Review Face Companion",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        static_companion_metadata_.reset();static_companion_confirmed_=false;return false;
    }
    auto& inspection=*static_inspection_;
    const auto reset=[&](){static_companion_metadata_.reset();static_companion_confirmed_=false;static_companion_error_.clear();};
    ImGui::TextUnformatted("Select a separate unsigned companion for the retained typed revision A.");
    ImGui::TextUnformatted("Metadata reads only the selected marker. Explicit verification reads the displayed dependencies.");
    ImGui::SetNextItemWidth(620.F);bool changed=ImGui::InputText("Absolute artist-face-companion.json",static_companion_marker_.data(),static_companion_marker_.size());
    ImGui::SetNextItemWidth(620.F);changed|=ImGui::InputText("Expected companion SHA-256",static_companion_sha_.data(),static_companion_sha_.size());
    if(changed)reset();
    const bool eligible=inspection.State()==EditorStaticCharacterInspection::Phase::Active&&inspection.RevisionA()&&!inspection.ShowingB()&&!inspection.RevisionB()&&!inspection.Companion();
    ImGui::BeginDisabled(!eligible||!static_companion_marker_[0]||!static_companion_sha_[0]);
    if(ImGui::Button("Read companion metadata only")){
        reset();try{static_companion_metadata_=ReadNativeStaticFaceCompanionMetadata(inspection.RevisionAMetadata(),
            std::filesystem::u8path(static_companion_marker_.data()),static_companion_sha_.data(),static_companion_error_);}catch(const std::exception& e){static_companion_error_=e.what();}
    }
    ImGui::EndDisabled();
    if(static_companion_metadata_){
        const auto& m=*static_companion_metadata_;
        ImGui::TextWrapped("Exact selected base marker SHA-256: %s",m.Base().MarkerSha256().c_str());
        ImGui::TextWrapped("Actual marked indexed geometry mask SHA-256: %s",m.GeometryMaskSha256().c_str());
        ImGui::TextWrapped("Skin material: %s",m.SkinMaterial().c_str());
        if(ImGui::BeginChild("Face companion explicit dependencies",{650.F,260.F},ImGuiChildFlags_Borders)){
            const auto show=[](const NativeStaticFaceCompanionMetadata::Dependency& d){ImGui::TextWrapped("%s (%llu bytes)",d.role.c_str(),static_cast<unsigned long long>(d.bytes));ImGui::TextWrapped("%s",d.path.string().c_str());ImGui::TextWrapped("SHA-256: %s",d.sha256.c_str());};
            ImGui::TextUnformatted("Previously selected exact base closure, reverified for this companion:");
            ImGui::TextWrapped("Base marker: %s",m.Base().Marker().string().c_str());
            ImGui::TextWrapped("Base saved source: %s | SHA-256: %s",m.Base().Source().path.string().c_str(),m.Base().Source().sha256.c_str());
            ImGui::TextWrapped("Base request: %s | SHA-256: %s",m.Base().Request().path.string().c_str(),m.Base().Request().sha256.c_str());
            for(const auto& member:m.Base().Files())ImGui::TextWrapped("%s | SHA-256: %s",(m.Base().Marker().parent_path()/member.name).string().c_str(),member.sha256.c_str());
            for(const auto& dep:m.ScalarDependencies())show(dep);
            if(m.FaceLightProfile())show(*m.FaceLightProfile());else ImGui::TextUnformatted("No authored FaceLight profile selected.");
        }ImGui::EndChild();
        ImGui::Checkbox("Confirm displayed companion dependencies and exact marker",&static_companion_confirmed_);
    }
    ImGui::BeginDisabled(!eligible||!static_companion_metadata_||!static_companion_confirmed_);
    if(ImGui::Button("Verify and retain companion (keep showing A)")){
        if(inspection.RequestCompanion(edit_,static_companion_metadata_,static_companion_sha_.data(),static_companion_error_)){
            reset();ImGui::CloseCurrentPopup();
        }
    }
    ImGui::EndDisabled();ImGui::SameLine();
    if(ImGui::Button("Cancel face companion")){reset();ImGui::CloseCurrentPopup();}
    if(!static_companion_error_.empty())ImGui::TextWrapped("Companion refused: %s",static_companion_error_.c_str());
    ImGui::EndPopup();return true;
}
void EditorWorkspace::DrawStaticInspectionMode()
{
    using Phase=EditorStaticCharacterInspection::Phase;
    auto& inspection=*static_inspection_;
    static_inspection_presented_.reset();
    // Preserve normal dock windows and all their local value state. No
    // ordinary viewport submission or ordinary menu/shortcut dispatch.
    ImGui::DockSpaceOverViewport(0,nullptr,ImGuiDockNodeFlags_KeepAliveOnly);
    if(close_requested_){
        close_requested_=false;
        if(inspection.State()==Phase::PendingEnter||inspection.State()==Phase::Active||
           inspection.State()==Phase::PendingCompareSwitch||inspection.State()==Phase::CompareCandidate||
           inspection.State()==Phase::PendingCompareRecovery||inspection.State()==Phase::CompareRecoveryBlocked){
            inspection.RequestReturn();
            if(!inspection.Busy()){static_inspection_busy_=false;return;}
            return; // restore NEXT Draw, never retire a just-submitted texture
        }
    }
    if(inspection.State()==Phase::PendingEnter){
        const auto blocked=StaticInspectionBlockReason();
        if(!inspection.Enter(edit_,!blocked.empty(),scene_,static_inspection_error_)&&!inspection.Busy()){
            static_inspection_busy_=false;status_=static_inspection_error_;return;
        }
        // Whether entry succeeded or failed after renderer retirement, the
        // current transition owns this Draw. Never dispatch ordinary work.
        return;
    }
    if(inspection.State()==Phase::PendingCompareSwitch||inspection.State()==Phase::PendingCompareRecovery){
        inspection.PrepareComparison(edit_,static_inspection_error_);return;
    }
    if(inspection.State()==Phase::PendingRestore||(inspection.State()==Phase::RestoreBlocked&&static_inspection_retry_)){
        static_inspection_retry_=false;
        const auto prepare=[&](std::string& error)->std::unique_ptr<SceneRenderer>{
            auto renderer=std::make_unique<SceneRenderer>();std::vector<std::size_t> doors;
            const auto& project=edit_.Project();
            if(rendered_geometry_revision_!=edit_.GeometryRevision()||
               !PrepareScene(project,*renderer,doors)||doors!=editable_doors_){
                error="Could not prepare the same ordinary scene and Door inventory.";return {};
            }
            ApplyProjectFidelity(project,*renderer);
            if(const auto* outline=edit_.ActorOutlinePreview())renderer->SetActorOutlinePreview(*outline);
            if(project.SelectedFidelity()&&!SyncKeyPreviews(edit_,*renderer)){
                error="Could not restore the ordinary selected lighting/shadow previews.";return {};
            }
            renderer->SetCamera(ObservationCamera());
            renderer->SetCharacterFaceLayersEnabled(preview_face_layers_);
            return renderer;
        };
        const auto prior_error=static_inspection_error_;
        if(inspection.Restore(edit_,scene_,prepare,static_inspection_error_)){
            static_inspection_busy_=false;static_companion_metadata_.reset();static_companion_confirmed_=false;static_companion_error_.clear();status_=prior_error.empty()?"Returned to the unchanged ordinary Project.":prior_error;
        }
        return;
    }
    const auto* main=ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(main->WorkPos,ImGuiCond_Always);ImGui::SetNextWindowSize(main->WorkSize,ImGuiCond_Always);
    ImGui::SetNextWindowViewport(main->ID);
    constexpr auto flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_NoSavedSettings;
    if(ImGui::Begin("Fate Creator - Local Static Character",nullptr,flags)){
        ImGui::TextUnformatted("Fate Creator | Unsigned local static character");ImGui::SameLine();
        if(inspection.State()==Phase::RestoreBlocked){
            ImGui::TextWrapped("Ordinary viewport restore refused: %s",static_inspection_error_.c_str());
            if(ImGui::Button("Retry ordinary viewport restore")){
                // Actual attempt is dispatched on the next Draw.
                static_inspection_retry_=true;
            }
            if(!edit_.IsDirty()&&!export_.Running()&&ImGui::Button("Quit editor without restoring viewport"))
                discard_=true;
        }else if(inspection.State()==Phase::CompareRecoveryBlocked){
            ImGui::TextWrapped("%s",(inspection.CompanionTransition()?inspection.CompanionStatus():inspection.ComparisonStatus()).c_str());
            ImGui::TextDisabled("No static viewport available; original Project remains retained.");
            if(ImGui::Button("Retry prior retained revision"))inspection.RetryComparison();
            ImGui::SameLine();if(ImGui::Button("Return to ordinary Project"))inspection.RequestReturn();
        }else if(inspection.State()==Phase::Active||inspection.State()==Phase::CompareCandidate){
            const bool back=ImGui::Button("Return to ordinary Project");
            const bool candidate=inspection.State()==Phase::CompareCandidate;
            ImGui::TextDisabled("Unreviewed static surface | No rig, physics, Play, signing or art acceptance");
            if(back)inspection.RequestReturn();
            else{
                bool comparing_modal=false;
                if(inspection.SculptComparison()){
                    ImGui::TextUnformatted(candidate?"Preparing sculpt snapshot at locked camera/raster":inspection.ShowingSculptPosed()?"Showing retained saved-weight sculpt snapshot":"Showing retained neutral sculpt snapshot");
                    ImGui::BeginDisabled(candidate||!inspection.ShowingSculptPosed());
                    if(ImGui::Button("Show neutral sculpt"))inspection.RequestSculptSlot(edit_,false,static_inspection_azimuth_,static_inspection_scale_,static_inspection_error_);
                    ImGui::EndDisabled();ImGui::SameLine();
                    ImGui::BeginDisabled(candidate||inspection.ShowingSculptPosed());
                    if(ImGui::Button("Show saved-weight sculpt"))inspection.RequestSculptSlot(edit_,true,static_inspection_azimuth_,static_inspection_scale_,static_inspection_error_);
                    ImGui::EndDisabled();
                    ImGui::TextUnformatted(inspection.ComparisonStatus().empty()?"Verified immutable local pair; no relative-key runtime.":inspection.ComparisonStatus().c_str());
                }else if(inspection.RevisionA()){
                    using Display=EditorStaticCharacterInspection::CompanionDisplay;
                    const auto face_display=inspection.ShowingCompanion();
                    ImGui::TextUnformatted(candidate?(inspection.CompanionTransition()?"Preparing companion at locked camera/raster":"Preparing comparison at locked camera/raster"):
                        face_display==Display::MarkedOff?"Showing retained marked A, FaceLight off":face_display==Display::MarkedKey?"Showing retained marked A, authored FaceLight":
                        inspection.ShowingB()?"Showing retained revision B":"Showing retained revision A");
                    ImGui::BeginDisabled(candidate||inspection.ShowingB()||inspection.RevisionB()||inspection.Companion());
                    if(ImGui::Button("Review comparison B...")){
                        static_inspection_marker_.fill(0);static_inspection_marker_sha_.fill(0);
                        static_inspection_metadata_.reset();static_inspection_revision_confirmed_=false;static_inspection_error_.clear();
                        ImGui::OpenPopup("Compare Artist Revision B");
                    }
                    ImGui::EndDisabled();ImGui::SameLine();
                    ImGui::BeginDisabled(candidate||!inspection.ShowingB());
                    if(ImGui::Button("Show A"))inspection.RequestCompareSlot(edit_,false,static_inspection_azimuth_,static_inspection_scale_,static_inspection_error_);
                    ImGui::EndDisabled();ImGui::SameLine();
                    ImGui::BeginDisabled(candidate||inspection.ShowingB()||!inspection.RevisionB());
                    if(ImGui::Button("Show B"))inspection.RequestCompareSlot(edit_,true,static_inspection_azimuth_,static_inspection_scale_,static_inspection_error_);
                    ImGui::EndDisabled();ImGui::SameLine();
                    ImGui::BeginDisabled(candidate||inspection.ShowingB()||!inspection.RevisionB());
                    if(ImGui::Button("Clear B"))inspection.ClearComparison(static_inspection_error_);
                    ImGui::EndDisabled();
                    // One fixed-height status line so switching never
                    // changes logical target dimensions due to text wrap.
                    ImGui::TextUnformatted(inspection.ComparisonStatus().empty()?"Retained local snapshots, not live disk.":inspection.ComparisonStatus().c_str());
                    if(ImGui::IsItemHovered()&&!inspection.ComparisonStatus().empty())ImGui::SetTooltip("%s",inspection.ComparisonStatus().c_str());
                    comparing_modal=DrawStaticComparisonModal();
                    // Fixed-height companion controls even when absent, so
                    // A/B and companion switches preserve actual stage dimensions.
                    ImGui::BeginDisabled(candidate||inspection.ShowingB()||inspection.RevisionB()||inspection.Companion()||comparing_modal);
                    if(ImGui::Button("Review face companion...")){
                        static_companion_marker_.fill(0);static_companion_sha_.fill(0);static_companion_metadata_.reset();static_companion_confirmed_=false;static_companion_error_.clear();
                        ImGui::OpenPopup("Review Face Companion");
                    }
                    ImGui::EndDisabled();ImGui::SameLine();
                    const bool face_busy=candidate||!inspection.Companion()||inspection.ShowingB()||inspection.RevisionB()||comparing_modal;
                    ImGui::BeginDisabled(face_busy||face_display==Display::Base);
                    if(ImGui::Button("Show unmarked A"))inspection.RequestCompanionDisplay(edit_,Display::Base,static_inspection_azimuth_,static_inspection_scale_,static_inspection_error_);
                    ImGui::EndDisabled();ImGui::SameLine();
                    ImGui::BeginDisabled(face_busy||face_display==Display::MarkedOff);
                    if(ImGui::Button("Show marked off"))inspection.RequestCompanionDisplay(edit_,Display::MarkedOff,static_inspection_azimuth_,static_inspection_scale_,static_inspection_error_);
                    ImGui::EndDisabled();ImGui::SameLine();
                    ImGui::BeginDisabled(face_busy||face_display!=Display::MarkedOff||!inspection.Companion()||!inspection.Companion()->FaceKey());
                    if(ImGui::Button("Apply authored FaceLight"))inspection.RequestCompanionDisplay(edit_,Display::MarkedKey,static_inspection_azimuth_,static_inspection_scale_,static_inspection_error_);
                    ImGui::EndDisabled();ImGui::SameLine();
                    ImGui::BeginDisabled(face_busy||face_display!=Display::Base);
                    if(ImGui::Button("Clear face companion"))inspection.ClearCompanion(static_inspection_error_);
                    ImGui::EndDisabled();
                    ImGui::TextUnformatted(inspection.CompanionStatus().empty()?"Optional explicit face companion; no implicit lighting.":inspection.CompanionStatus().c_str());
                    if(ImGui::IsItemHovered()&&!inspection.CompanionStatus().empty())ImGui::SetTooltip("%s",inspection.CompanionStatus().c_str());
                    comparing_modal=DrawStaticCompanionModal()||comparing_modal;
                }
                ImGui::BeginDisabled(candidate||comparing_modal||inspection.State()!=Phase::Active);
                constexpr float angles[]{0,45,90,135,180,-135,-90,-45};
                constexpr const char* labels[]{"Front","45 degrees","Right side","Rear 45","Rear","Rear -45","Left side","-45 degrees"};
                for(unsigned i=0;i<8;++i){if(i)ImGui::SameLine();if(ImGui::Button(labels[i]))static_inspection_azimuth_=angles[i];}
                ImGui::SetNextItemWidth(250.F);ImGui::SliderFloat("Azimuth",&static_inspection_azimuth_,-180.F,180.F,"%.1f");
                ImGui::RadioButton("1x native raster",&static_inspection_scale_,1);ImGui::SameLine();
                ImGui::RadioButton("2x native resolved raster",&static_inspection_scale_,2);
                ImGui::EndDisabled();
                ImGui::TextUnformatted("Fixed unsigned NPR pigment and authored-normal lighting.");
                const auto available=ImGui::GetContentRegionAvail();
                const float info_width=std::clamp(available.x*.32F,240.F,420.F);
                const float stage_width=std::max(120.F,available.x-info_width-ImGui::GetStyle().ItemSpacing.x);
                if(ImGui::BeginChild("Static character inspection stage",{stage_width,0},ImGuiChildFlags_Borders)){
                    const auto area=ImGui::GetContentRegionAvail();const auto pixel=ImGui::GetIO().DisplayFramebufferScale;
                    // Keep the same 4:3 metric camera aspect as the accepted
                    // native CLI, fit the image within the available panel.
                    const float display_w=std::min(area.x,area.y*4.F/3.F);
                    const float display_h=display_w*.75F;
                    if(display_w>8.F&&display_h>6.F&&pixel.x>0.F&&pixel.y>0.F){
                        const float pixels=std::min({display_w*pixel.x,display_h*pixel.y*4.F/3.F,1064.F});
                        const unsigned w=4U*static_cast<unsigned>(std::max(0.F,pixels)/4.F),h=w*3U/4U;
                        const auto locked=candidate?inspection.LockedComparisonFrame():std::optional<EditorStaticCharacterInspection::ComparisonFrame>{};
                        // Pending switch owns the next Draw; never try to
                        // submit a second route or report a stale handle.
                        std::optional<EditorStaticCharacterInspection::Frame> frame;
                        std::string raster_error;
                        if(inspection.State()==Phase::Active||candidate)
                            frame=inspection.Submit(locked?locked->width:static_cast<std::uint16_t>(w),
                                locked?locked->height:static_cast<std::uint16_t>(h),locked?locked->azimuth:static_inspection_azimuth_,
                                locked?locked->scale:static_cast<unsigned>(static_inspection_scale_),raster_error);
                        if(!comparing_modal&&!raster_error.empty())static_inspection_error_=raster_error;
                        else if(!comparing_modal&&frame)static_inspection_error_.clear();
                        if(frame){
                            static_inspection_presented_=StaticInspectionPresentation{frame->color,frame->raster_color,
                                frame->width,frame->height,frame->raster_width,frame->raster_height,frame->raster_scale};
                            const auto flip=bgfx::getCaps()->originBottomLeft;
                            ImGui::Image(ImTextureRef(EditorImguiRenderer::TextureId(frame->color,true)),{display_w,display_h},
                                {0,flip?1.F:0.F},{1,flip?0.F:1.F});
                        }
                    }
                    if(!static_inspection_error_.empty())ImGui::TextWrapped("Static viewport refused: %s",static_inspection_error_.c_str());
                }
                ImGui::EndChild();ImGui::SameLine();
                if(ImGui::BeginChild("Static character source information",{0,0},ImGuiChildFlags_Borders)){
                    const auto& asset=*inspection.Asset();const auto& f=*inspection.Framing();
                    if(const auto* sculpt=inspection.SculptComparison()){
                        const auto& m=sculpt->Metadata();
                        ImGui::TextWrapped("Sculpt comparison closure: %s",m.MarkerSha256().c_str());
                        ImGui::TextWrapped("Saved source SHA-256: %s",m.Source().sha256.c_str());
                        ImGui::TextWrapped("Relative key %s | saved weight %.4f",m.Key().name.c_str(),m.Key().weight);
                        ImGui::Text("Actual changed selected Skin source vertices: %zu",sculpt->ChangedSkinSourceVertices());
                        ImGui::TextDisabled("DCC assertions pinned only; no native contact recomputation.");
                    }else if(const auto* revision=inspection.Revision()){
                        const auto& m=revision->Metadata();
                        ImGui::TextWrapped("Artist revision closure verified at entry; retained unsigned snapshot, not live disk.");
                        ImGui::TextWrapped("Revision marker SHA-256: %s",m.MarkerSha256().c_str());
                        ImGui::TextWrapped("Saved Blender source SHA-256: %s",m.Source().sha256.c_str());
                        ImGui::TextWrapped("Explicit request SHA-256: %s",m.Request().sha256.c_str());
                        ImGui::TextDisabled("No Blender execution, signing, Project binding or art approval.");
                    }else ImGui::TextDisabled("Manual GLB inspection (no artist revision provenance).");
                    if(const auto* companion=inspection.Companion()){
                        ImGui::TextWrapped("Retained unsigned face companion: %s",companion->Metadata().MarkerSha256().c_str());
                        ImGui::TextWrapped("Indexed geometry-mask SHA-256: %s",companion->Metadata().GeometryMaskSha256().c_str());
                        if(companion->FaceKey())ImGui::TextWrapped("Explicit optional FaceLight SHA-256: %s",companion->FaceLightSha256().c_str());
                        else ImGui::TextDisabled("No authored FaceLight in this companion.");
                        ImGui::TextDisabled("Local byte/corner closure only; no DCC interpolation or artistic approval.");
                    }
                    ImGui::TextWrapped("Source content SHA-256: %s",asset.SourceSha256().c_str());
                    ImGui::Text("Metric pivot: %.4f, %.4f, %.4f m",f.pivot[0],f.pivot[1],f.pivot[2]);
                    ImGui::Text("Radius: %.4f m | Front %s",f.radius,f.front>0?"+Z":"-Z");
                    ImGui::Text("Extent: %.4f x %.4f x %.4f m",f.high[0]-f.low[0],f.high[1]-f.low[1],f.high[2]-f.low[2]);
                    if(static_inspection_presented_){const auto& v=*static_inspection_presented_;
                        ImGui::Text("Actual raster %u x %u (%ux)",v.raster_width,v.raster_height,v.raster_scale);
                        ImGui::Text("Displayed logical %u x %u",v.width,v.height);}
                    for(const auto& surface:asset.Surfaces()){
                        const auto name=surface.role==NativeStaticCharacterInspectionAsset::Role::Skin?"Skin":
                            surface.role==NativeStaticCharacterInspectionAsset::Role::LeftEye?"Left eye":"Right eye";
                        ImGui::SeparatorText(name);
                        ImGui::TextWrapped("Material: %s",surface.material_name.c_str());
                        ImGui::TextWrapped("Node: %s",surface.node_name.c_str());
                        ImGui::Text("%zu vertices | %zu triangles",surface.vertices.size(),surface.indices.size()/3);
                    }
                }ImGui::EndChild();
            }
        }
    }
    ImGui::End();
}
#endif

void EditorWorkspace::Draw()
{
    export_.Poll(export_status_);
    if(static_group_pending_&&!static_group_modal_&&!static_prop_layout_modal_){
        ImGui::DockSpaceOverViewport(0,nullptr,ImGuiDockNodeFlags_KeepAliveOnly);
        ImGui::Begin("Fate Scene");ImGui::TextUnformatted("Preparing static group history after the completed native host frame.");ImGui::End();
        return;
    }
#ifdef FATE_NATIVE_EDITOR_STATIC_CHARACTER_INSPECTION
    if(static_inspection_busy_){DrawStaticInspectionMode();return;}
#endif
#ifdef FATE_NATIVE_EDITOR_LOCAL_DRAFT_CHECK
    if(local_draft_check_busy_){
        // The existing result modal exclusively owns input until the finite
        // restricted child has exited. Preserve ordinary editor and all form
        // state: no menu commands, shortcuts, stage updates or implicit Play.
#ifdef FATE_NATIVE_EDITOR_LOCAL_DRAFT_WINDOW
        if(local_draft_window_&&local_draft_window_->Running()){
            PollLocalDraftWindow();
        }else
#endif
        {
            if(close_requested_){local_draft_check_->DiscardResult(local_draft_check_status_);close_requested_=false;}
            local_draft_check_->Poll(local_draft_check_status_);
            local_draft_check_busy_=local_draft_check_->Running();
        }
        ImGui::DockSpaceOverViewport(0,nullptr,ImGuiDockNodeFlags_KeepAliveOnly);
        ImGui::Begin("Fate Scene");
        DrawBoundedActorDraft(false,false,false);
        ImGui::End();
        return;
    }
#endif
#ifdef FATE_NATIVE_GENERIC_CREATOR_INSPECTION
    if(generic_creator_active_){
#if defined(FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER) || defined(FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW)
        if(close_requested_){
            close_requested_=false;
            generic_creator_->RequestEditorClose();
        }
#endif
        if(generic_creator_->DrawInspection()){
#if defined(FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER) || defined(FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW)
            const bool close_editor=generic_creator_->EditorCloseConfirmed();
#endif
            generic_creator_.reset();generic_creator_active_=false;
#if defined(FATE_NATIVE_EDITOR_GENERIC_SCALE_LAYER) || defined(FATE_NATIVE_EDITOR_GENERIC_FEATURE_PREVIEW)
            // Local discard confirms only local scale inputs. If ordinary
            // edits somehow exist, their own separate close guard still owns
            // the decision; never silently discard them.
            if(close_editor){
                if(!edit_.IsDirty()&&!export_.Running())discard_=true;
                else close_requested_=true;
            }
#endif
        }
        return; // Never submit both views in one Draw.
    }
#endif
    if(cel_ramp_modal_){
        ImGui::DockSpaceOverViewport(0,nullptr,ImGuiDockNodeFlags_KeepAliveOnly);
        ImGui::Begin("Fate Scene");DrawCelRamp(false,false);ImGui::End();return;
    }
    if(paired_mood_modal_||paired_mood_pending_){
        ImGui::DockSpaceOverViewport(0,nullptr,ImGuiDockNodeFlags_KeepAliveOnly);
        ImGui::Begin("Fate Scene");DrawPairedMoodFidelity(false,false);ImGui::End();return;
    }
    if(creator_open_){DrawCharacterCreatorWorkspace();return;}
    struct MenuCommands { bool new_project{},open_project{},fork_project{},reload{},save{},export_project{},undo{},redo{},orbit{},play{},add_scene_character{},replace_primary_model{},scene_motion{},replace_environment{},paired_mood{},cel_ramp{},duplicate_static_group{},save_prop_layout{},place_prop_layout{},edit_eye_overlay{},inspect_cooked_asset{},inspect_generic_rig{},inspect_static_character{},review_actor_roster{},create_bounded_actor_draft{},edit_bounded_actor_draft{}; } menu;
    const auto display=ImGui::GetMainViewport()->Size;
    const bool use_menu=edit_.HasSource() && (dock_layout_wide_ || (display.x>=900.F && display.y>=520.F));
    if (use_menu && ImGui::BeginMainMenuBar())
    {
        const bool can_switch=!edit_.IsDirty() && !drag_ && !export_.Running();
        const bool can_edit=!drag_ && edit_.HasSource();
#ifdef __APPLE__
        constexpr auto save_hint="Cmd+S",undo_hint="Cmd+Z",redo_hint="Cmd+Y";
#else
        constexpr auto save_hint="Ctrl+S",undo_hint="Ctrl+Z",redo_hint="Ctrl+Y";
#endif
        if (ImGui::BeginMenu("File"))
        {
            menu.new_project=ImGui::MenuItem("New Project...",nullptr,false,can_switch);
            menu.open_project=ImGui::MenuItem("Open Project...",nullptr,false,can_switch);
            const auto fork_block=SavedProjectForkBlockReason(edit_,SavedProjectForkBusy());
            menu.fork_project=ImGui::MenuItem("Fork Saved Project Revision...",nullptr,false,fork_block.empty());
            if(!fork_block.empty()&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("%s",fork_block.c_str());
#ifdef FATE_NATIVE_EDITOR_BOUNDED_ACTOR_DRAFT
            const auto draft_block=BoundedActorDraftBlockReason(edit_,SavedProjectForkBusy());
            menu.create_bounded_actor_draft=ImGui::MenuItem("Create Bounded Actor Project Draft...",nullptr,false,draft_block.empty());
            if(!draft_block.empty()&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("%s",draft_block.c_str());
            menu.edit_bounded_actor_draft=ImGui::MenuItem("Edit Unreviewed Bounded Actor Draft...",nullptr,false,!SavedProjectForkBusy());
#endif
            const auto environment_block=EnvironmentRevisionBlockReason();
            if(!edit_.Project().empty_scene){
                menu.replace_environment=ImGui::MenuItem("Replace Reviewed Environment...",nullptr,false,environment_block.empty());
                if(!environment_block.empty()&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                    ImGui::SetTooltip("%s",environment_block.c_str());
            }
            if(!edit_.Project().empty_scene){
                const auto mood_block=PairedMoodBlockReason();
                menu.paired_mood=ImGui::MenuItem("Install Reviewed Paired Mood Fidelity...",nullptr,false,mood_block.empty());
                menu.cel_ramp=ImGui::MenuItem("Author Cel Ramp...",nullptr,false,CelRampBlockReason().empty());

                if(!mood_block.empty()&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                    ImGui::SetTooltip("%s",mood_block.c_str());
            }
            menu.reload=ImGui::MenuItem("Reload from Disk","F8",false,can_switch && edit_.CanReload());
            ImGui::Separator();
            menu.save=ImGui::MenuItem("Save Recipe",save_hint,false,can_edit);
            menu.export_project=ImGui::MenuItem("Export Standalone...",nullptr,false,edit_.CanExport() && !drag_ && !export_.Running());
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit"))
        {
            menu.undo=ImGui::MenuItem("Undo",undo_hint,false,can_edit);
            menu.redo=ImGui::MenuItem("Redo",redo_hint,false,can_edit);
            const auto group_block=StaticGroupBlockReason(true);
            menu.duplicate_static_group=ImGui::MenuItem("Duplicate Static Prop Group...",nullptr,false,group_block.empty());
            if(!group_block.empty()&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("%s",group_block.c_str());
            const auto layout_save_block=StaticGroupBlockReason(true,false);
            menu.save_prop_layout=ImGui::MenuItem("Save Prop Layout...",nullptr,false,layout_save_block.empty());
            menu.place_prop_layout=ImGui::MenuItem("Place Prop Layout...",nullptr,false,group_block.empty());
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("View"))
        {
            menu.inspect_cooked_asset=ImGui::MenuItem("Inspect Cooked Asset...",nullptr,false,!drag_);
#ifdef FATE_NATIVE_EDITOR_STATIC_CHARACTER_INSPECTION
            const auto static_block=StaticInspectionBlockReason();
            menu.inspect_static_character=ImGui::MenuItem("Inspect Local Static Character...",nullptr,false,static_block.empty());
            if(!static_block.empty()&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("%s",static_block.c_str());
#endif
#ifdef FATE_NATIVE_GENERIC_CREATOR_INSPECTION
            menu.inspect_generic_rig=ImGui::MenuItem("Inspect Reviewed Generic Rig...",nullptr,false,
                can_switch&&!motion_audition_&&!motion_audition_popup_open_);
#endif
            ImGui::MenuItem("Scene Hierarchy",nullptr,&hierarchy_open_);
            if (ImGui::MenuItem("Inspector",nullptr,inspector_open_)) { inspector_open_=true;inspector_focus_=true; }
            if (ImGui::MenuItem("Presentation",nullptr,presentation_open_)) { presentation_open_=true;presentation_focus_=true; }
            ImGui::Separator();
            menu.orbit=ImGui::MenuItem("Orbit Camera","F10",orbit_.has_value(),!drag_);
            if (ImGui::MenuItem("Reset Layout")) request_layout_reset_=true;
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Run"))
        {
            menu.play=ImGui::MenuItem("Play Project",nullptr,false,CanPlay());
#ifdef FATE_NATIVE_EDITOR_REVIEWED_ACTOR_ROSTER
            menu.review_actor_roster=ImGui::MenuItem("Review 1-4 Actor Project...",nullptr,false,!SavedProjectForkBusy());
#endif
            ImGui::EndMenu();
        }
        if(ImGui::BeginMenu("Actor"))
        {
            const auto& project=edit_.Project();
            menu.add_scene_character=ImGui::MenuItem("Add Scene Character...",nullptr,false,
                can_switch&&!project.empty_scene&&project.character&&project.additional_actors.empty());
            menu.replace_primary_model=ImGui::MenuItem("Replace Reviewed Primary Model...",nullptr,false,
                can_switch&&!project.empty_scene&&project.character);
            if(SceneMotionAvailable())
                menu.scene_motion=ImGui::MenuItem("Scene Motion...",nullptr,false,!SceneMotionBusy());
            menu.edit_eye_overlay=ImGui::MenuItem("Edit Eye Overlay Order...",nullptr,false,
                can_switch&&!project.empty_scene&&project.character&&!project.character_material_sha256.empty());
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
    const auto dock = ImGui::DockSpaceOverViewport();
    ConfigureWorkspaceDock(dock);
    if (!dock_layout_wide_) ImGui::SetNextWindowDockID(dock, ImGuiCond_Once);
    bool viewport_drawn=false;
    if (ImGui::Begin("Fate Scene"))
    {
        const auto toolbar_next=[&](float width) {
            if (!dock_initialized_ || ImGui::GetItemRectMax().x+width+ImGui::GetStyle().ItemSpacing.x<=
                ImGui::GetWindowPos().x+ImGui::GetWindowContentRegionMax().x) ImGui::SameLine();
        };
        if(edit_.HasSource()&&!edit_.Project().empty_scene){
            if(DrawEnvironmentRevision(!use_menu,menu.replace_environment)){ImGui::End();return;}
            if(!use_menu)toolbar_next(100.F);
            if(DrawPairedMoodFidelity(!use_menu,menu.paired_mood)){ImGui::End();return;}
            if(!use_menu)toolbar_next(100.F);
            if(DrawCelRamp(!use_menu,menu.cel_ramp)){ImGui::End();return;}

            if(!use_menu)toolbar_next(100.F);
        }
        if(SceneMotionAvailable()||scene_motion_modal_)
        {
            if(DrawSceneMotionBinding(!use_menu,menu.scene_motion)){ImGui::End();return;}
            if(!use_menu)toolbar_next(115.F);
        }
        if(edit_.HasSource()&&!edit_.Project().empty_scene){
            if(DrawStaticPropGroup(!use_menu,menu.duplicate_static_group)){ImGui::End();return;}
            if(!use_menu)toolbar_next(132.F);
            if(DrawStaticPropLayout(!use_menu,menu.save_prop_layout,menu.place_prop_layout)){ImGui::End();return;}
            if(!use_menu)toolbar_next(132.F);
        }
        DrawNewProject(!use_menu,menu.new_project);
        if (!use_menu) toolbar_next(100.F);
        DrawOpenProject(!use_menu,menu.open_project);
        if (!use_menu) toolbar_next(240.F);
        if(edit_.HasSource()&&DrawSavedProjectFork(!use_menu,menu.fork_project)){
            ImGui::End();return; // Modal owns input, not underlying editor shortcuts.
        }
#ifdef FATE_NATIVE_EDITOR_BOUNDED_ACTOR_DRAFT
        if(!use_menu)toolbar_next(260.F);
        if(DrawBoundedActorDraft(!use_menu,menu.create_bounded_actor_draft,menu.edit_bounded_actor_draft)){
            ImGui::End();return; // modal owns input
        }
#endif
#ifdef FATE_NATIVE_EDITOR_STATIC_CHARACTER_INSPECTION
        if(!use_menu)toolbar_next(240.F);
        if(DrawStaticInspectionOpen(!use_menu,menu.inspect_static_character)){ImGui::End();return;}
#endif
#ifdef FATE_NATIVE_GENERIC_CREATOR_INSPECTION
        if(!generic_creator_)generic_creator_=std::make_shared<EditorGenericCreatorInspection>();
        if(!use_menu)toolbar_next(200.F);
        generic_creator_->DrawOpen(!use_menu,menu.inspect_generic_rig,
            !edit_.IsDirty()&&!drag_&&!export_.Running()&&!motion_audition_&&!motion_audition_popup_open_);
        if(generic_creator_->Active()){
            generic_creator_active_=true;
            // The previous draw's viewport remains the last ordinary
            // frame. Do not process ordinary shortcuts or draw a new one.
            ImGui::End();return;
        }
#endif
#ifdef FATE_NATIVE_EDITOR_REVIEWED_ACTOR_ROSTER
        if(!use_menu)toolbar_next(200.F);
        if(DrawReviewedActorRoster(!use_menu,menu.review_actor_roster)){
            ImGui::End();return; // Do not dispatch underlying ordinary shortcuts.
        }
#endif
        if (!use_menu) toolbar_next(120.F);
        const bool reload_key = ImGui::Shortcut(ImGuiKey_F8,ImGuiInputFlags_RouteGlobal);
        ImGui::BeginDisabled(drag_.has_value() || !edit_.CanReload());
        const bool reload_button = !use_menu && ImGui::Button("Reload from disk");
        ImGui::EndDisabled();
        if (!drag_ && (reload_button || menu.reload || (reload_key && !ImGui::IsAnyItemActive())))
        {
            std::string error;
            status_ = ReloadFromDisk(error) ? "Reloaded the verified Project." : error;
        }
        if (edit_.Project().empty_scene && edit_.HasSource() && !edit_.IsDirty())
            DrawRawAssetImport(ImportRole::Environment);
        DrawFirstEnvironment();
        if(edit_.HasSource()){if(!use_menu)toolbar_next(170.F);DrawCookedAssetInspector(!use_menu,menu.inspect_cooked_asset);}
        if (edit_.HasSource() && !edit_.Project().empty_scene) { if (!use_menu) toolbar_next(140.F); DrawStaticPlacement(); }
        if (!use_menu && edit_.HasSource() && (dock_initialized_ || edit_.Project().character || !edit_.Project().static_instances.empty()))
        {
            toolbar_next(120.F);
            if (ImGui::Button("Scene Hierarchy")) hierarchy_open_=!hierarchy_open_;
            if (dock_layout_wide_ || dock_initialized_ || preserved_dock_layout_)
            {
                toolbar_next(90.F);
                if (ImGui::Button("Inspector"))
                {
                    if (dock_layout_wide_) { inspector_open_=true;inspector_focus_=true; }
                    else inspector_open_=!inspector_open_;
                }
                if (dock_layout_wide_)
                {
                    toolbar_next(112.F);
                    if (ImGui::Button("Presentation")) { presentation_open_=true;presentation_focus_=true; }
                }
                toolbar_next(96.F);
                if (ImGui::Button("Reset layout")) request_layout_reset_=true;
            }
        }
        if (edit_.HasSource() && ImGui::Shortcut(ImGuiKey_F6,ImGuiInputFlags_RouteGlobal) &&
            !ImGui::IsAnyItemActive())
        {
            hierarchy_open_=!hierarchy_open_;
            if (dock_layout_wide_) inspector_open_=hierarchy_open_;
        }
        if (edit_.HasSource() && !edit_.Project().empty_scene && !edit_.Project().character)
        {
            ImGui::SameLine();
            DrawFirstCharacter();
            ImGui::SameLine();
            DrawRawAssetImport(ImportRole::Character);
        }
        if(edit_.HasSource()&&!edit_.Project().empty_scene&&edit_.Project().character&&edit_.Project().additional_actors.empty())
        {
            if(!use_menu)toolbar_next(160.F);
            DrawAdditionalSceneCharacter(!use_menu,menu.add_scene_character);
        }
        if(edit_.HasSource()&&!edit_.Project().empty_scene&&edit_.Project().character)
        {
            if(!use_menu)toolbar_next(170.F);
            DrawPrimaryCharacterRevision(!use_menu,menu.replace_primary_model);
            if(!use_menu)toolbar_next(180.F);
            DrawCharacterEyeOverlayEditor(!use_menu,menu.edit_eye_overlay);
        }
        const auto& project = edit_.Project();
        if (rendered_geometry_revision_!=edit_.GeometryRevision())
        {
            ImGui::SameLine();
            if (ImGui::Button("Retry viewport") && SyncStaticGeometry()) status_="Viewport refreshed.";
        }
        const bool toggle_view=ImGui::Shortcut(ImGuiKey_F10,ImGuiInputFlags_RouteGlobal);
        toolbar_next(138.F);
        ImGui::BeginDisabled(drag_.has_value());
        const bool switch_camera=ImGui::Button(orbit_?"Orthographic##ObservationCamera":"Orbit view##ObservationCamera",{138,0});
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("F10. Orbit view: right-drag inside the scene; wheel zooms.");
        if (!drag_ && (switch_camera || menu.orbit || (toggle_view && !ImGui::IsAnyItemActive())))
            ToggleObservationCamera();
        ImGui::TextUnformatted(project.recipe_id.c_str());
        if (edit_.HasSource() && ImGui::IsItemHovered())
        {
            const auto folder=edit_.ProjectFolder().u8string();
            ImGui::SetTooltip("%s",reinterpret_cast<const char*>(folder.c_str()));
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(edit_.IsDirty() ? "Unsaved" : (edit_.HasSource() ? "Saved" : "Not opened"));
        ImGui::SameLine(); // Do not shrink the viewport or move previously measured overlays.
        const bool can_antialias=scene_->SupportsSupersampledViewport();
        ImGui::BeginDisabled(!can_antialias || drag_.has_value());
        ImGui::Checkbox("Smooth outlines (2x preview)",&preview_outline_supersample_);
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s",can_antialias ?
                "Editor-only preview. Large panels use the normal resolution. Save, Play and Export are unchanged." :
                "Requires Vulkan, anime outlines and single-sample depth.");
        if (project.empty_scene)
            ImGui::TextDisabled("Empty scene. Play needs a runtime-ready project.");
        if (!dock_layout_wide_)
        {
            // A compact viewport must remain a viewport even with the character
            // presentation controls open. Bound this content area rather than
            // globally compressing controls or letting it swallow the scene.
            presentation_restore_headers_=false;
            const float max_settings_height=std::clamp(ImGui::GetIO().DisplaySize.y*.21F,64.F,128.F);
            ImGui::SetNextWindowSizeConstraints({0,0},{FLT_MAX,max_settings_height});
            if (ImGui::BeginChild("CompactPresentationSettings",{0,0},ImGuiChildFlags_AutoResizeY))
                DrawPresentationSettings(false);
            ImGui::EndChild();
        }
        else
        {
            const bool outline_key=ImGui::Shortcut(ImGuiKey_F7,ImGuiInputFlags_RouteGlobal);
            const bool actor_key=ImGui::Shortcut(ImGuiKey_F12,ImGuiInputFlags_RouteGlobal);
            if (!drag_ && !ImGui::IsAnyItemActive() && (outline_key || actor_key))
            {
                presentation_open_=true;
                presentation_focus_=true;
                pending_outline_panel_|=outline_key;
                pending_actor_panel_|=actor_key;
            }
            if (presentation_open_ && edit_.HasSource())
            {
                if (presentation_focus_) ImGui::SetNextWindowFocus();
                presentation_focus_=false;
                if (ImGui::Begin("Presentation",&presentation_open_)) DrawPresentationSettings(true);
                ImGui::End();
            }
        }
        const auto resync = [&] {
            trigger_draft_={};
            if (project.character_binds_player) scene_->PlaceCharacter(CharacterPreviewPosition(project),CharacterPreviewYaw(project));
            if (const auto selected = edit_.SelectedStep()) draft_ = project.bricks[*selected].position;
            SyncKeyPreviews(edit_,*scene_);
        };
#ifdef __APPLE__
        constexpr auto shortcut_modifier = ImGuiMod_Super;
#else
        constexpr auto shortcut_modifier = ImGuiMod_Ctrl;
#endif
        if (drag_ && (ImGui::IsKeyPressed(ImGuiKey_Escape) || !ImGui::IsWindowFocused() ||
            (drag_->static_id.empty() ? edit_.SelectedStep()!=drag_->step :
                (static_selection_!=drag_->static_id || drag_->geometry_revision!=edit_.GeometryRevision()))))
            drag_.reset();
        const auto shortcut = [&](ImGuiKeyChord key) {
            // Register before the disabled group each frame, including on
            // mouse release, so the next frame can route an immediate undo.
            const bool pressed = ImGui::Shortcut(key, ImGuiInputFlags_RouteGlobal);
            return !drag_ && !ImGui::IsAnyItemActive() && pressed;
        };
        const bool undo = shortcut(shortcut_modifier | ImGuiKey_Z);
        const bool redo = shortcut(shortcut_modifier | ImGuiKey_Y);
        const bool save = shortcut(shortcut_modifier | ImGuiKey_S);
        const bool remove=shortcut(shortcut_modifier | ImGuiKey_Delete);
        const bool add_door=shortcut(shortcut_modifier | ImGuiMod_Shift | ImGuiKey_N);
        ImGui::BeginDisabled(drag_.has_value() || !edit_.HasSource());
        if (ImGui::Button("Undo") || undo || menu.undo)
        {
            std::string error;
            if(edit_.NextUndoIsStaticPropGroup()){
                if(const auto blocked=StaticGroupBlockReason(false);!blocked.empty())status_=blocked;
                else static_group_pending_=PendingStaticGroup{StaticGroupAction::Undo,edit_.GeometryRevision(),edit_.ProjectFile(),{},{}};
                ImGui::EndDisabled();ImGui::End();return;
            }
            if (edit_.Undo(&error)) { resync(); SyncStaticGeometry(); }
            else if (!error.empty()) status_=std::move(error);
        }
        ImGui::SameLine();
        if (ImGui::Button("Redo") || redo || menu.redo)
        {
            std::string error;
            if(edit_.NextRedoIsStaticPropGroup()){
                if(const auto blocked=StaticGroupBlockReason(false);!blocked.empty())status_=blocked;
                else static_group_pending_=PendingStaticGroup{StaticGroupAction::Redo,edit_.GeometryRevision(),edit_.ProjectFile(),{},{}};
                ImGui::EndDisabled();ImGui::End();return;
            }
            if (edit_.Redo(&error)) { resync(); SyncStaticGeometry(); }
            else if (!error.empty()) status_=std::move(error);
        }
        ImGui::SameLine();
        if (ImGui::Button("Save") || save || menu.save)
        {
            std::string error;
            status_ = edit_.Save(error) ? "Recipe saved." : error;
        }
        if (!use_menu) ImGui::SameLine();
        DrawExport(!use_menu,menu.export_project);
        ImGui::SameLine();
        const bool has_route=RoutedActor()!=nullptr;
        const bool invalid_route = has_route && route_preview_.empty();
        ImGui::BeginDisabled(!CanPlay());
        if ((ImGui::Button("Play") || menu.play) && CanPlay()) play_ = true;
        ImGui::EndDisabled();
        if (has_route)
        {
            ImGui::SameLine();
            if (invalid_route) ImGui::TextUnformatted("Route unreachable");
            else ImGui::Checkbox("Show static route",&show_route_);
        }
        ImGui::SameLine();
        if (ImGui::Button("Add door") || add_door)
        {
            const auto first = std::ranges::find(project.bricks, "fate.door.basic", &ProjectBrick::id);
            bool added=false;
            if (first!=project.bricks.end() && project.bricks.size()<64)
            {
                auto position=first->position;
                for (std::size_t slot=1;slot<=project.bricks.size();++slot)
                {
                    position[0]=first->position[0]-1.6F*static_cast<float>(slot);
                    if (!std::isfinite(position[0]) || position[0]==first->position[0]) break;
                    if (std::ranges::none_of(project.bricks,[&](const ProjectBrick& b) {
                        return b.id=="fate.door.basic" && std::abs(b.position[0]-position[0])<1.5F &&
                            std::abs(b.position[1]-position[1])<2.F &&
                            std::abs(b.position[2]-position[2])<1.5F;
                    }))
                    {
                        added=edit_.AddDoor(position);
                        break;
                    }
                }
            }
            if (added) resync();
            status_=added ? "New unlocked door added to the Recipe." : "Could not place a new door.";
        }
        toolbar_next(100.F);
        DrawPlayerSpawn();
        if (project.player_spawn) { toolbar_next(100.F); DrawPlayerFacing(); toolbar_next(108.F); DrawFollowCamera(); }
        if (project.character) { toolbar_next(165.F); DrawAssignPlayer(); }
        if (project.character_binds_player && !project.character_motion)
        {
            toolbar_next(110.F);
            DrawLocomotionBinding();
        }
        editable_doors_.clear();
        for (std::size_t step = 0; step < project.bricks.size(); ++step)
            if (project.bricks[step].id == "fate.door.basic") editable_doors_.push_back(step);
        for (const auto step : editable_doors_)
        {
            const auto label = "Door Brick · step " + std::to_string(step + 1);
            if (ImGui::Selectable(label.c_str(),static_selection_.empty() && edit_.SelectedStep() == step) &&
                edit_.SelectStep(step)) { additional_selection_.clear(); static_selection_.clear(); resync(); }
        }
        if (auto step = edit_.SelectedStep(); static_selection_.empty() && step &&
            std::ranges::find(editable_doors_,*step) != editable_doors_.end())
        {
            ImGui::SetNextItemWidth(240);
            ImGui::InputFloat3("Position (m)",draft_.data());
            ImGui::SameLine();
            if (ImGui::Button("Apply"))
                status_ = edit_.MoveSelected(draft_) ? "" : "No supported position change.";
            ImGui::SameLine();
            if (ImGui::Button("Duplicate door"))
            {
                auto offset = project.bricks[*step].position;
                offset[0] += 1.6F;
                if (edit_.DuplicateSelectedDoor(offset))
                {
                    editable_doors_.push_back(*edit_.SelectedStep());
                    resync();
                    status_ = "Door duplicated. Save to write the appended Recipe step.";
                }
                else status_ = "Could not duplicate this door.";
            }
            const bool removable=edit_.CanRemoveSelectedDoor();
            ImGui::BeginDisabled(!removable);
            if (const bool button=ImGui::Button("Remove door"); removable && (button || remove) &&
                edit_.RemoveSelectedDoor())
            {
                editable_doors_.clear();
                for (std::size_t i=0;i<project.bricks.size();++i)
                    if (project.bricks[i].id=="fate.door.basic") editable_doors_.push_back(i);
                draft_={};
                status_="Door instance removed. Undo restores it; Save writes the Recipe.";
            }
            ImGui::EndDisabled();
            if (!removable && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("The primary room door and explicitly identified instances are protected.");
        }
        ImGui::EndDisabled();
        scene_->TrimDoorPoses(editable_doors_.size());
        for (std::size_t i = 0; i < editable_doors_.size(); ++i)
        {
            const auto step = editable_doors_[i];
            const auto& position = drag_ && drag_->static_id.empty() && drag_->step==step ?
                drag_->preview : project.bricks[step].position;
            if (!scene_->SetDoorPose(PoseFromDoorHinge(position,false),i)) status_ = "Door geometry upload failed.";
        }
        if (project.character && (project.character_motion || project.character_locomotion)) DrawMotionPreview();
        if (scene_->HasCharacterFaceLayers())
        {
            const auto toggle=ImGui::Shortcut(ImGuiMod_Alt|ImGuiKey_E,ImGuiInputFlags_RouteGlobal);
            const bool available=scene_->SupportsCharacterFaceLayerPreview();
            ImGui::BeginDisabled(!available || drag_.has_value());
            ImGui::Checkbox("Eye lines through bangs (preview)",&preview_face_layers_);
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("%s",available ?
                    "Alt+E for A/B in this viewport. Save, Play and Export are unchanged." :
                    "Requires a Vulkan 1x viewport with anime shading and character transparency.");
            if (available && toggle && !drag_ && !ImGui::IsAnyItemActive())
                preview_face_layers_=!preview_face_layers_;
        }
        scene_->SetCharacterFaceLayersEnabled(preview_face_layers_);
        // Status feedback must not resize the scene image/camera projection.
        // Reserve exactly one text row even before the first edit, clip its
        // visual summary to that row, and expose the complete message on hover.
        const auto status_width=std::max(1.F,ImGui::GetContentRegionAvail().x);
        ImGui::Dummy({status_width,ImGui::GetTextLineHeight()});
        const auto status_min=ImGui::GetItemRectMin();
        const auto status_max=ImGui::GetItemRectMax();
        const auto status_summary=status_.empty()?std::string("Ready"):
            status_.substr(0,status_.find_first_of("\r\n"));
        auto* status_draw=ImGui::GetWindowDrawList();
        status_draw->PushClipRect(status_min,status_max,true);
        status_draw->AddText(status_min,ImGui::GetColorU32(ImGuiCol_Text),
            status_summary.c_str());
        status_draw->PopClipRect();
        if(!status_.empty()&&ImGui::BeginItemTooltip())
        {
            ImGui::PushTextWrapPos(ImGui::GetFontSize()*35.F);
            ImGui::TextUnformatted(status_.c_str());
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
        const auto size = ImGui::GetContentRegionAvail();
        const auto scale = ImGui::GetIO().DisplayFramebufferScale;
        const auto limit = bgfx::getCaps()->limits.maxTextureSize;
        if (size.x > 1 && size.y > 1)
        {
            const auto w = static_cast<std::uint32_t>(std::clamp(size.x * scale.x, 1.0F, float(limit)));
            const auto h = static_cast<std::uint32_t>(std::clamp(size.y * scale.y, 1.0F, float(limit)));
            scene_->SetCamera(ObservationCamera());
            const auto texture = rendered_geometry_revision_==edit_.GeometryRevision() ?
                scene_->SubmitViewport(viewport_, w, h, preview_outline_supersample_) : bgfx::TextureHandle BGFX_INVALID_HANDLE;
            if (bgfx::isValid(texture))
            {
                const bool flip = bgfx::getCaps()->originBottomLeft;
                // Claim this press as a viewport item; otherwise ImGui can
                // interpret a drag on the display-only image as window movement.
                ImGui::InvisibleButton("##FateViewport",size,ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight);
                viewport_drawn=true;
                const auto mouse = ImGui::GetMousePos();
                const auto corner = ImGui::GetItemRectMin();
                const auto end = ImGui::GetItemRectMax();
                const bool doubled=viewport_.Width()==2*w && viewport_.Height()==2*h;
                const auto image=doubled ? EditorImguiRenderer::SupersampledSceneTextureId(texture,
                    static_cast<std::uint16_t>(w),static_cast<std::uint16_t>(h)) :
                    EditorImguiRenderer::TextureId(texture,true);
                ImGui::GetWindowDrawList()->AddImage(ImTextureRef(image),
                    corner,end,{0, flip ? 1.0F : 0.0F},{1, flip ? 0.0F : 1.0F});
                const std::array panel{corner.x,corner.y,end.x,end.y};
                const bool inside = mouse.x >= corner.x && mouse.y >= corner.y &&
                    mouse.x < end.x && mouse.y < end.y;
                const bool focused=ImGui::IsWindowFocused();
                const bool hovered=inside && ImGui::IsItemHovered();
                const bool clicked=ImGui::IsItemClicked(ImGuiMouseButton_Left) &&
                    !(orbit_ && orbit_->grabbed_panel);
                if (orbit_)
                {
                    auto& o=*orbit_;
                    auto& io=ImGui::GetIO();
                    if (o.grabbed_panel && (!inside || *o.grabbed_panel!=panel || !focused ||
                            !ImGui::IsMouseDown(ImGuiMouseButton_Right) || ImGui::IsKeyPressed(ImGuiKey_Escape)))
                        o.grabbed_panel.reset();
                    if (!drag_ && hovered && focused && ImGui::IsItemClicked(ImGuiMouseButton_Right))
                        o.grabbed_panel=panel;
                    else if (o.grabbed_panel)
                    {
                        o.yaw=std::remainder(o.yaw-io.MouseDelta.x*0.009F,6.283185307F);
                        o.elevation=std::clamp(o.elevation+io.MouseDelta.y*0.009F,-0.10F,1.30F);
                    }
                    if (!drag_ && hovered && focused && io.MouseWheel!=0.F)
                        o.range=std::clamp(o.range*std::exp(-std::clamp(io.MouseWheel,-2.F,2.F)*0.14F),0.8F,18.F);
                    // Apply the update on the following draw so overlays and
                    // hit tests below still use the exact submitted matrices.
                }
                bool consumed = drag_.has_value();
                if (drag_)
                {
                    if (!inside || drag_->panel != panel)
                        drag_.reset(); // Leaving or resizing the viewport cancels without editing the Recipe.
                    else
                    {
                        const auto& d = *drag_;
                        const auto delta_x = mouse.x - d.mouse_start[0], delta_y = mouse.y - d.mouse_start[1];
                        const auto fx = d.pixels_per_metre[0], fy = d.pixels_per_metre[1];
                        drag_->preview[d.axis] = d.original[d.axis] + (delta_x*fx + delta_y*fy)/(fx*fx + fy*fy);
                        if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
                        {
                            if (d.static_id.empty())
                            {
                                if (edit_.MoveSelected(d.preview)) resync();
                            }
                            else
                            {
                                std::string error;
                                if (edit_.MoveStaticInstance(d.static_id,d.preview,error))
                                {
                                    if (SyncStaticGeometry()) status_="Moved " + d.static_id + ". Use Undo or Save.";
                                }
                                else if (!error.empty()) status_=std::move(error);
                            }
                            drag_.reset();
                        }
                        else if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) drag_.reset();
                    }
                }
                const auto project_to_screen = [&](const std::array<float,3>& point) -> std::optional<ImVec2> {
                    const auto p = scene_->ProjectViewport(viewport_.Width(),viewport_.Height(),point);
                    if (!p) return std::nullopt;
                    return ImVec2{corner.x + (*p)[0] * size.x, corner.y + (*p)[1] * size.y};
                };
                const auto draw_translation_axes = [&](const std::array<float,3>& world,
                    const std::array<float,3>& authored,std::size_t step,std::string_view static_id) {
                    const auto center=project_to_screen(world);
                    if (!center) return;
                    auto* draw=ImGui::GetWindowDrawList();
                    draw->PushClipRect(corner,end,true);
                    for (const auto axis : {std::size_t{0},std::size_t{2}})
                    {
                        auto point=world;
                        point[axis]+=1.F;
                        const auto tip=project_to_screen(point);
                        if (!tip) continue;
                        const auto dx=tip->x-center->x,dy=tip->y-center->y;
                        const auto length=std::hypot(dx,dy);
                        if (length<1.F) continue;
                        const ImVec2 handle{center->x+36.F*dx/length,center->y+36.F*dy/length};
                        const bool over=std::hypot(mouse.x-handle.x,mouse.y-handle.y)<=9.F;
                        const auto tint=axis==0 ? IM_COL32(250,119,112,255) : IM_COL32(133,190,255,255);
                        draw->AddLine(*center,handle,tint,2.F);
                        draw->AddCircleFilled(handle,over ? 8.F : 6.F,tint);
                        draw->AddText({handle.x+7.F,handle.y-8.F},tint,axis==0 ? "X" : "Z");
                        if (!consumed && clicked && over)
                        {
                            drag_=AxisDrag{step,axis,authored,authored,{mouse.x,mouse.y},{dx,dy},panel,
                                std::string(static_id),edit_.GeometryRevision()};
                            consumed=true;
                        }
                    }
                    draw->PopClipRect();
                };
                if (const auto selected=std::ranges::find(project.static_instances,static_selection_,
                        &NativeStaticInstance::id); selected!=project.static_instances.end())
                {
                    const auto ghost=drag_ && drag_->static_id==selected->id;
                    const auto& position=ghost ? drag_->preview : selected->position;
                    if (const auto marker=project_to_screen(position))
                    {
                        auto* draw=ImGui::GetWindowDrawList();
                        constexpr auto tint=IM_COL32(255,206,120,255);
                        draw->PushClipRect(corner,end,true);
                        if (ghost)
                            if (const auto from=project_to_screen(selected->position))
                                draw->AddLine(*from,*marker,tint,2.F);
                        draw->AddCircle(*marker,9.F,tint,16,2.F);
                        const auto label=ghost ? selected->id+" (preview)" : selected->id;
                        draw->AddText({marker->x+13.F,marker->y-9.F},tint,label.c_str());
                        draw->PopClipRect();
                    }
                    if (selected->collision_box)
                        if (const auto box=BuildStaticCollisionBoxGeometry(*selected->collision_box,position,
                                selected->yaw_degrees,selected->uniform_scale))
                        {
                            auto* draw=ImGui::GetWindowDrawList();
                            draw->PushClipRect(corner,end,true);
                            for (unsigned vertex=0;vertex<8;++vertex)
                                for (const unsigned axis : {1U,2U,4U})
                                {
                                    if (vertex&axis) continue;
                                    const auto p=project_to_screen({box->positions[3*vertex],box->positions[3*vertex+1],
                                        box->positions[3*vertex+2]});
                                    const auto opposite=3*(vertex|axis);
                                    const auto q=project_to_screen({box->positions[opposite],box->positions[opposite+1],
                                        box->positions[opposite+2]});
                                    if (p && q) draw->AddLine(*p,*q,IM_COL32(90,237,220,255),1.5F);
                                }
                            draw->PopClipRect();
                        }
                    draw_translation_axes(position,selected->position,0,selected->id);
                }
                for(std::size_t step=0;step<project.bricks.size();++step)
                {
                    const auto& brick=project.bricks[step];
                    if(!brick.trigger_zone)continue;
                    const auto& zone=*brick.trigger_zone;
                    const bool selected=!trigger_draft_.adding&&static_selection_.empty()&&additional_selection_.empty()&&edit_.SelectedStep()==step;
                    const auto tint=selected?IM_COL32(255,206,120,255):
                        zone.enabled?IM_COL32(90,237,150,220):IM_COL32(148,148,148,180);
                    auto* draw=ImGui::GetWindowDrawList();
                    draw->PushClipRect(corner,end,true);
                    std::array<std::optional<ImVec2>,8> points;
                    for(unsigned v=0;v<8;++v)
                    {
                        auto p=brick.position;
                        for(unsigned axis=0;axis<3;++axis)
                            p[axis]+=(v&(1U<<axis)?1.F:-1.F)*zone.half_extents[axis];
                        points[v]=project_to_screen(p);
                    }
                    for(unsigned v=0;v<8;++v)
                        for(unsigned bit:{1U,2U,4U})
                            if(!(v&bit)&&points[v]&&points[v|bit])draw->AddLine(*points[v],*points[v|bit],tint,selected?2.F:1.5F);
                    if(const auto center=project_to_screen(brick.position))
                        draw->AddText(*center,tint,zone.instance_id.c_str());
                    draw->PopClipRect();
                }
                if (project.character_practice_hitstop)
                {
                    if (const auto marker=project_to_screen(project.character_practice_hitstop->target_center))
                    {
                        auto* draw=ImGui::GetWindowDrawList();
                        constexpr auto tint=IM_COL32(255,167,93,255);
                        draw->PushClipRect(corner,end,true);
                        draw->AddCircle(*marker,10.F,tint,16,2.F);
                        draw->AddLine({marker->x-5.F,marker->y},{marker->x+5.F,marker->y},tint,1.5F);
                        draw->AddLine({marker->x,marker->y-5.F},{marker->x,marker->y+5.F},tint,1.5F);
                        draw->AddText({marker->x+13.F,marker->y-8.F},tint,"Practice target");
                        draw->PopClipRect();
                    }
                }
                if (show_route_ && !route_preview_.empty())
                {
                    auto* draw = ImGui::GetWindowDrawList();
                    draw->PushClipRect(corner,end,true);
                    constexpr auto path_tint = IM_COL32(105,247,176,255);
                    std::optional<ImVec2> previous;
                    for (const auto& point : route_preview_)
                    {
                        const auto marker = project_to_screen(point);
                        if (previous && marker) draw->AddLine(*previous,*marker,path_tint,2.F);
                        if (marker) draw->AddCircleFilled(*marker,4.F,path_tint);
                        previous = marker;
                    }
                    draw->PopClipRect();
                }
                if (const auto step = edit_.SelectedStep(); step &&
                    static_selection_.empty() &&
                    std::ranges::find(editable_doors_,*step) != editable_doors_.end())
                {
                    const auto& authored = project.bricks[*step].position;
                    const auto& display = drag_ ? drag_->preview : authored;
                    draw_translation_axes(PoseFromDoorHinge(display,false).center,authored,*step,{});
                }
                if (clicked && !consumed)
                {
                    if (const auto target = scene_->PickViewportObject(project.geometry,project.static_triangle_starts,
                        viewport_.Width(),viewport_.Height(),(mouse.x-corner.x)/size.x,(mouse.y-corner.y)/size.y))
                    {
                        if (target->kind==SceneRenderer::ViewportPick::Kind::Door && target->index<editable_doors_.size() &&
                            edit_.SelectStep(editable_doors_[target->index]))
                        {
                            static_selection_.clear();
                            resync();
                        }
                        else if (target->kind==SceneRenderer::ViewportPick::Kind::StaticInstance &&
                                 target->index<project.static_instances.size())
                        {
                            const auto& instance=project.static_instances[target->index];
                            trigger_draft_={};
                            additional_selection_.clear();
                            static_selection_=instance.id;
                            FillStaticTransformDraft(instance);
                            hierarchy_open_=inspector_open_=true;
                            inspector_focus_=true;
                        }
                    }
                }
            }
            else {
                if(environment_revision_frame_accepted_){
                    status_="Saved environment passed its first native frame, but a later viewport submission failed; retry the viewport or use reviewed revision history.";
                    environment_revision_frame_accepted_=false;
                }
                ImGui::TextUnformatted("Scene viewport unavailable.");
            }
        }
        restore_panel_states_=false;
    }
    ImGui::End();
    DrawSceneHierarchy();
    DrawInspector();
    // ImGui can focus the last appearing docked window when rebuilding the
    // renderer/context, even if the ini selected a different tab. Restore
    // the shared-side tab only after both panels have been submitted.
    if (restore_side_tab_ && edit_.HasSource())
    {
        const auto* tab=restore_side_tab_==1 && inspector_open_ ? "Inspector" :
            restore_side_tab_==2 && presentation_open_ ? "Presentation" : nullptr;
        if (tab && ImGui::FindWindowByName(tab)) ImGui::SetWindowFocus(tab);
        restore_side_tab_=0;
    }
    if (!viewport_drawn)
    {
        drag_.reset();
        if (orbit_) orbit_->grabbed_panel.reset();
    }
    if (close_requested_ && !export_.Running() && edit_.IsDirty()) ImGui::OpenPopup("Unsaved Recipe");
    close_requested_ = false;
    if (ImGui::BeginPopupModal("Unsaved Recipe", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("Close without saving the changes?");
        if (ImGui::Button("Discard and close")) { discard_ = true; ImGui::CloseCurrentPopup(); }
        ImGui::SameLine();
        if (ImGui::Button("Keep editing")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}
