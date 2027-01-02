#pragma once

#include "native_glb_motion.h"
#include "native_motion_audition.h"
#include "native_edit_session.h"
#include "native_asset_inspection.h"
#include "editor_export.h"
#include "editor_layout_preferences.h"
#include "character_pose_exposure.h"
#include "character_secondary_clock.h"
#include "native_character_spring_pose.h"
#include "scene_renderer.h"
#include "navigation_mesh.h"

#include <memory>
#include <algorithm>

class EditorGenericCreatorInspection;
class EditorStaticCharacterInspection;
class NativeStaticCharacterRevisionMetadata;
class NativeStaticFaceCompanionMetadata;
class NativeStaticSculptComparisonMetadata;
class EditorLocalDraftPreview;
class EditorLocalDraftWindow;

class EditorWorkspace
{
public:
    explicit EditorWorkspace(NativeEditSession& edit);
    bool Initialize();
    // Read-only transaction: preserve the current session and viewport on failure.
    bool OpenProject(const std::filesystem::path& path,std::string& error);
    // User-facing workspace command: preflight a real renderer before the
    // signed project descriptor transaction succeeds.
    bool AddSceneCharacter(std::string_view id,const NativeEditSession::SceneCharacterAsset& asset,
        const std::array<float,3>& position,float yaw_degrees,std::string& error);
    bool RemoveSceneCharacter(std::string_view id,std::string& error);
    // Technical model revision commands use real renderer preparation and
    // the same checked descriptor transaction for editor Apply and Undo.
    bool ReplacePrimaryCharacterRevision(const NativeEditSession::PrimaryCharacterRevision& expected,
        const NativeEditSession::PrimaryCharacterRevision& reviewed,std::string& error);
    bool UndoPrimaryCharacterRevision(std::string& error);
    bool RedoPrimaryCharacterRevision(std::string& error);

    const std::string& SelectedSceneCharacterId() const { return additional_selection_; }
    // Editor-only state retained across a Play/Stop renderer and window lifetime.
    // No runtime world data, temporary GPU handles, or in-flight input is copied.
    struct PresentationState : EditorDockState
    {
        struct Orbit { std::array<float,3> center{}; float yaw{},elevation{},range{}; };
        std::filesystem::path project;
        std::optional<Orbit> orbit;
        std::string selected_static;
        std::array<char,129> hierarchy_filter{};
        bool route=true,face_layers=true,outline_supersample=false;
    };
    PresentationState CapturePresentation() const;
    bool RestorePresentation(const PresentationState& state);
    void RestoreDockState(const EditorDockState& state);
    void Draw();
    // Only the host that just completed its frame may call this. Pending
    // prepared environment, scene motion and static group edits perform a candidate-only GPU epoch
    // outside ImGui Draw before descriptor publication.
    void ProcessEnvironmentRevisionAfterFrame(std::uint32_t completed_frame);
    // Live companion control remains serviced even while the parent drawable is minimized.
    void PollLocalDraftWindow();
    bool MayClose() const;
    void RequestClose() { close_requested_ = true; }
    bool PlayRequested() const { return !scene_motion_modal_ && !environment_revision_modal_ && !paired_mood_modal_ && !cel_ramp_modal_ && !static_group_modal_ && !static_prop_layout_modal_ && !static_group_pending_ && !local_draft_check_busy_ && !generic_creator_active_ && !static_inspection_busy_ && !static_inspection_modal_ && play_; }
    const EditorGenericCreatorInspection* GenericCreatorInspection()const noexcept{return generic_creator_.get();}
    const EditorStaticCharacterInspection* StaticCharacterInspection()const noexcept{return static_inspection_.get();}
    const std::string& StaticInspectionDiagnostic()const noexcept{return static_inspection_error_;}
    // Borrowed read-only current Draw witness, invalidated on every mode
    // transition or failed submission. No actor, Project or Play authority.
    struct StaticInspectionPresentation {
        bgfx::TextureHandle color=BGFX_INVALID_HANDLE,raster_color=BGFX_INVALID_HANDLE;
        std::uint16_t width{},height{},raster_width{},raster_height{};
        unsigned raster_scale{};
    };
    const std::optional<StaticInspectionPresentation>& StaticInspectionPresented()const noexcept{return static_inspection_presented_;}
    const SceneViewportTarget& OrdinaryViewportTarget()const noexcept{return viewport_;}
    // Value-only witness of actual pre-publication Base + four mood native
    // readbacks. Cleared on a new install or different Project; no texture/approval authority.
    struct PairedMoodFrameWitness {std::string id,rgba_sha256;std::size_t changed_pixels{};};
    const std::vector<PairedMoodFrameWitness>& PairedMoodFrames()const noexcept{return paired_mood_frames_;}
    // Read-only observation of actual completed local preview; no save or
    // renderer authority. The retained ordinary front remains separate.
    const SceneViewportTarget* CelRampPreviewTarget()const noexcept
    {return cel_ramp_profile_&&bgfx::isValid(cel_ramp_target_.Color())?&cel_ramp_target_:nullptr;}
    bool CelRampPreviewCurrent()const noexcept{return cel_ramp_preview_current_;}
    // Value-only actual ordinary renderer camera, including any stereo
    // frustum; distinct from the intended observation input.
    std::optional<CameraPlacement> CelRampPresentedCamera()const
    {return scene_?std::optional{scene_->CurrentCamera()}:std::nullopt;}


    // Read-only observation of an independently accepted import audition.
    const SceneViewportTarget* SceneMotionAuditionTarget() const
    {return scene_motion_preview_renderer_?&scene_motion_preview_target_:nullptr;}
    std::optional<std::vector<CharacterMatrix>> SceneMotionAuditionPose() const
    {return scene_motion_preview_renderer_?scene_motion_preview_renderer_->SnapshotCharacterPublishedPose():std::nullopt;}
    std::optional<float> SceneMotionAuditionPhase() const
    {return scene_motion_preview_renderer_?std::optional(scene_motion_preview_phase_):std::nullopt;}
    std::string_view SceneMotionAuditionDigest() const {return scene_motion_preview_digest_;}
    int SceneMotionAuditionRow() const {return scene_motion_preview_row_;}
    std::string_view StaticPlacementManifestDraft() const {return environment_manifest_.data();}
    bool CanPlay() const
    {
        return !scene_motion_modal_ && !environment_revision_modal_ && !paired_mood_modal_ && !cel_ramp_modal_ && !static_group_modal_ && !static_prop_layout_modal_ && !static_group_pending_ && !local_draft_check_busy_ && !generic_creator_active_ && !static_inspection_busy_ && !static_inspection_modal_ && !motion_audition_ && !drag_ && rendered_geometry_revision_==edit_.GeometryRevision() && !edit_.Project().empty_scene && (!RoutedActor() || !route_preview_.empty());
    }
    bool DiscardRequested() const { return discard_; }
    const NativeEditSession& Session() const { return edit_; }
    CameraPlacement ObservationCamera() const;
    const std::string& SelectedStaticId() const { return static_selection_; }
    std::optional<float> MotionPreviewTime() const { return motion_ ? std::optional(preview_seconds_) : std::nullopt; }
    // Read-only observable audition state; no test-only UI mutation path.
    bool MotionAuditionActive() const { return motion_audition_.has_value(); }
    std::string_view MotionAuditionInputDiagnostic() const {return motion_audition_path_.data();}
    std::string_view MotionAuditionErrorDiagnostic() const {return motion_audition_error_;}
    bool MotionAuditionShowsCandidate() const { return motion_audition_ && motion_audition_candidate_; }
    std::optional<float> MotionAuditionPhase() const { return motion_audition_?std::optional(motion_audition_phase_):std::nullopt; }
    std::string_view MotionAuditionDigest() const { return motion_audition_?std::string_view(motion_audition_->sha256):std::string_view{}; }
    std::optional<std::vector<CharacterMatrix>> PresentedCharacterPose() const
    {return scene_?scene_->SnapshotCharacterPublishedPose():std::nullopt;}
    std::optional<std::vector<CharacterMatrix>> PresentedAdditionalActorPose(std::string_view id)const
    {return scene_?scene_->SnapshotAdditionalActorPublishedPose(id):std::nullopt;}
    // Inspection-only distinction between newer solver state and the exact
    // published held pose. Never samples, advances or mutates either.
    std::optional<bool> MotionPreviewSpringMatchesPublished() const
    {
        if(!motion_preview_springs_||motion_preview_springs_->Pose().empty())return std::nullopt;
        const auto actual=PresentedCharacterPose();
        if(!actual)return std::nullopt;
        const auto solver=motion_preview_springs_->Pose();
        return actual->size()==solver.size()&&std::equal(actual->begin(),actual->end(),solver.begin());
    }
private:
    const NativeActorBinding* RoutedActor() const;
    bool ReloadFromDisk(std::string& error);
    bool ReplaceProject(NativeEditSession next, std::string& error);
    void AdoptPreparedProject(NativeEditSession next,std::unique_ptr<SceneRenderer> renderer,
        std::vector<std::size_t> doors);
    void DrawNewProject(bool show_button,bool requested);
    void DrawOpenProject(bool show_button,bool requested);
    bool SavedProjectForkBusy() const;
    bool DrawSavedProjectFork(bool show_button,bool requested);
    bool DrawBoundedActorDraft(bool show_button,bool create_requested,bool edit_requested);
    std::string EnvironmentRevisionBlockReason()const;
    bool DrawEnvironmentRevision(bool show_button,bool requested);
    bool ApplyEnvironmentRevision(const NativeEditSession::EnvironmentRevision& current,
        const NativeEditSession::EnvironmentRevision& reviewed,std::uint32_t completed_frame,std::string& error);
    struct EnvironmentRevisionHistory {
        std::filesystem::path project;
        NativeEditSession::EnvironmentRevision before,after;
        bool undone=false;
    };
    std::optional<EnvironmentRevisionHistory> environment_revision_history_;
    std::optional<NativeEditSession::EnvironmentRevision> environment_revision_current_,environment_revision_reviewed_;
    std::array<char,1024> environment_revision_manifest_{};
    std::vector<std::string> environment_revision_choices_;
    std::string environment_revision_error_;
    enum class EnvironmentRevisionAction { Apply,Undo,Redo };
    struct PendingEnvironmentRevision {
        EnvironmentRevisionAction action;
        NativeEditSession::EnvironmentRevision before,after;
    };
    std::optional<PendingEnvironmentRevision> environment_revision_pending_;
    bool environment_revision_modal_{},environment_revision_checkpoint_ack_{},environment_revision_reversal_ack_{},environment_revision_frame_accepted_{};
    std::string PairedMoodBlockReason()const;
    bool DrawPairedMoodFidelity(bool show_button,bool requested);
    void ProcessPairedMoodAfterFrame(std::uint32_t completed_frame);
    std::array<char,1024> paired_mood_path_{};
    std::array<char,65> paired_mood_sha_{};
    std::optional<NativeEditSession::PairedMoodFidelityRevision> paired_mood_reviewed_;
    std::optional<NativeFidelityProfile> paired_mood_profile_;
    std::vector<PairedMoodFrameWitness> paired_mood_frames_;
    bool paired_mood_modal_{},paired_mood_ack_{},paired_mood_pending_{},paired_mood_accepted_{};
    std::string paired_mood_error_;
    enum class CelRampAction{None,Preview,Save,Cancel};
    std::string CelRampBlockReason()const;
    bool DrawCelRamp(bool show_button,bool requested);
    void ProcessCelRampAfterFrame(std::uint32_t completed_frame);
    void ClearCelRamp();
    std::vector<NativeEditSession::CelRampReview> cel_ramp_rows_;
    std::size_t cel_ramp_selected_{};
    AnimeRamp cel_ramp_draft_{};
    std::optional<AnimeRampProfile> cel_ramp_profile_;
    SceneViewportTarget cel_ramp_target_;
    std::vector<std::array<std::uint8_t,4>> cel_ramp_pixels_;
    std::array<char,33> cel_ramp_id_{};
    std::array<char,101> cel_ramp_label_{};
    std::string cel_ramp_error_;
    std::size_t cel_ramp_changed_{};
    bool cel_ramp_modal_{},cel_ramp_preview_current_{},cel_ramp_saved_{};
    CelRampAction cel_ramp_action_{CelRampAction::None};

    enum class StaticGroupAction{Duplicate,Undo,Redo,PlaceLayout};
    struct PendingStaticGroup{
        StaticGroupAction action;
        std::size_t geometry_revision;
        std::filesystem::path project;
        std::vector<std::string> ids;
        std::array<float,3> translation{};
        std::optional<NativeEditSession::StaticPropLayout> layout;
        std::vector<NativeEditSession::StaticPropLayoutMapping> layout_mapping;
    };
    std::optional<PendingStaticGroup> static_group_pending_;
    std::vector<std::string> static_group_ids_;
    std::array<float,3> static_group_translation_{};
    std::size_t static_group_revision_{};
    std::filesystem::path static_group_project_;
    std::string static_group_error_;
    bool static_group_modal_{},static_group_ack_{};
    std::string StaticGroupBlockReason(bool creating,bool need_frame=true)const;
    bool DrawStaticPropGroup(bool show_button,bool requested);
    void ProcessStaticGroupAfterFrame(std::uint32_t completed_frame);
    bool DrawStaticPropLayout(bool show_button,bool save_requested,bool place_requested);
    bool static_prop_layout_modal_{},static_prop_layout_saving_{},static_prop_layout_ack_{},static_prop_layout_mapped_{};
    std::size_t static_prop_layout_revision_{};
    std::filesystem::path static_prop_layout_project_;
    std::array<char,4096> static_prop_layout_path_{};
    std::array<char,65> static_prop_layout_sha_{};
    std::vector<std::string> static_prop_layout_ids_;
    std::array<float,3> static_prop_layout_anchor_{};
    std::optional<NativeEditSession::StaticPropLayout> static_prop_layout_reviewed_;
    struct StaticLayoutMappingForm {std::array<char,1024> manifest{};std::vector<std::string> choices;};
    std::vector<StaticLayoutMappingForm> static_prop_layout_mapping_;
    std::string static_prop_layout_result_,static_prop_layout_error_;

    struct BoundedDraftPeerForm {
        std::array<char,129> id{};
        std::array<float,3> start{},goal{};
        std::string sole,template_id;
        bool start_confirmed{},goal_confirmed{},template_confirmed{};
    };
    std::array<char,4096> bounded_draft_directory_{};
    std::vector<BoundedDraftPeerForm> bounded_draft_peers_;
    std::vector<std::string> bounded_draft_sole_choices_;
    std::string bounded_draft_error_,bounded_draft_sole_error_;
    bool bounded_draft_acknowledged_{};
    struct BoundedDraftResult {
        std::filesystem::path project;
        std::string candidate_sha256,source_sha256;
        std::vector<std::string> actor_ids;
        std::size_t dependency_count{};
        bool source_is_v1{};
    };
    bool bounded_draft_edit_mode_{};
    std::array<char,4096> bounded_draft_source_path_{};
    std::optional<NativeBoundedActorDraftSession> bounded_draft_session_;
    std::optional<BoundedDraftResult> bounded_draft_created_;
    // Unconditional member layout for all EditorWorkspace consumers; only
    // the optional Linux host configuration constructs this controller.
    std::shared_ptr<EditorLocalDraftPreview> local_draft_check_;
    std::shared_ptr<EditorLocalDraftWindow> local_draft_window_;
    std::string local_draft_window_status_;
    std::string local_draft_check_status_;
    bool local_draft_check_busy_{};
    bool DrawReviewedActorRoster(bool show_button,bool requested);
    std::array<char,1024> reviewed_roster_path_{};
    std::array<char,129> reviewed_roster_sha_{};
    std::string reviewed_roster_error_;
    std::shared_ptr<const class NativeVerifiedPhysicalScene> reviewed_roster_;
    void DrawFirstEnvironment();
    void DrawSceneAssetPicker();
    bool DrawStaticRevision(const NativeStaticInstance& instance);
    std::array<char,1024> static_revision_manifest_{};
    std::vector<std::string> static_revision_choices_;
    std::optional<NativeEditSession::StaticAssetRevision> static_revision_old_,static_revision_new_;
    std::filesystem::path static_revision_project_;
    std::string static_revision_id_,static_revision_error_;
    void DrawCookedAssetInspector(bool show_button,bool requested);
    std::array<char,1024> inspected_asset_manifest_{};
    std::vector<std::string> inspected_asset_choices_;
    std::optional<NativeCookedAssetInspection> inspected_asset_;
    std::filesystem::path inspected_asset_project_,inspected_asset_query_;
    std::string inspected_asset_error_;
    void DrawFirstCharacter();
    void DrawPrimaryCharacterRevision(bool show_button,bool requested);
    bool ApplyPrimaryCharacterRevision(const NativeEditSession::PrimaryCharacterRevision& expected,
        const NativeEditSession::PrimaryCharacterRevision& reviewed,std::string& error);
    struct PrimaryRevisionHistory {
        std::filesystem::path project;
        NativeEditSession::PrimaryCharacterRevision before,after;
        bool undone=false;
    };
    std::optional<PrimaryRevisionHistory> primary_revision_history_;
    std::optional<NativeEditSession::PrimaryCharacterRevision> primary_revision_current_,primary_revision_reviewed_;
    std::array<char,1024> primary_revision_manifest_{};
    std::vector<std::string> primary_revision_choices_;
    std::string primary_revision_error_;

    void DrawAdditionalSceneCharacter(bool show_button,bool requested);
    void DrawRemoveAdditionalSceneCharacter(std::string_view id);
    struct SignedProfileDraft
    {
        std::array<char,1024> path{};
        std::array<char,65> sha256{};
    };
    struct SceneCharacterDraft
    {
        std::array<char,1024> manifest{};
        std::array<char,65> id{};
        std::vector<std::string> choices;
        std::array<float,3> position{};
        float yaw{};
        SignedProfileDraft material{},identity{};
        std::string error;
    };
    SceneCharacterDraft additional_character_draft_;
    std::string additional_remove_error_;
    void DrawPlayerSpawn();
    void DrawFollowCamera();
    void DrawPlayerFacing();
    void DrawAssignPlayer();
    void DrawCookedAssetPicker(std::array<char,1024>& manifest,std::vector<std::string>& choices,
        const char* hint,const char* browse,const char* popup,bool characters_only,const char* field_label="##CookedAssetManifest");
    std::array<char,1024> character_manifest_{};
    std::vector<std::string> character_choices_;
    std::array<float,3> character_position_{};
    std::string character_binding_error_;
    void DrawStaticPlacement();
    bool SyncStaticGeometry();
    std::size_t rendered_geometry_revision_{};
    void DrawSceneHierarchy();
    void FillTriggerDraft(const ProjectBrick& brick,std::size_t step);
    void DrawTriggerInspector();
    struct TriggerDraft
    {
        std::array<char,65> id{};
        std::array<float,3> position{},half_extents{.5F,1.F,.5F};
        bool enabled=true,adding=false;
        std::string enter_door,leave_door;
        std::optional<std::size_t> step;
        std::optional<ProjectBrick> committed;
    };
    TriggerDraft trigger_draft_;
    struct DoorIdDraft
    {
        std::optional<std::size_t> step;
        std::string committed;
        std::array<char,65> value{};
    };
    DoorIdDraft door_id_draft_;
    void DrawDoorIdentityInspector(std::size_t step);
    struct DoorAudioDraft
    {
        std::optional<std::size_t> step;
        std::string door_id;
        std::optional<NativeEditSession::DoorAudioBinding> committed;
        std::array<char,1024> value{};
    };
    DoorAudioDraft door_audio_draft_;
    void DrawDoorAudioInspector(std::size_t step);

    void DrawInspector();
    void ConfigureWorkspaceDock(unsigned int dock);
    bool dock_initialized_=false;
    bool dock_layout_wide_=false;
    bool responsive_layout_=false;
    int dock_layout_mode_=0;
    unsigned int scene_dock_=0,hierarchy_dock_=0,inspector_dock_=0;
    bool hierarchy_open_=false;
    bool inspector_open_=false,inspector_focus_=false;
    std::array<char,129> hierarchy_filter_{};
    bool request_layout_reset_=false;
    bool preserved_dock_layout_=false;
    bool restore_panel_states_=false;
    bool presentation_open_=false,presentation_focus_=false,presentation_restore_headers_=false;
    bool pending_outline_panel_=false,pending_actor_panel_=false;
    int restore_side_tab_=0;
    void DrawExport(bool show_button,bool requested);
    EditorExport export_;
    std::array<char,4096> export_root_{}, export_destination_{};
    std::string export_status_;
    std::array<float,3> placement_position_{};
    std::array<float,3> player_spawn_draft_{};
    FollowCameraSettings follow_camera_draft_{};
    float player_facing_draft_{};
    std::string static_selection_;
    std::string additional_selection_;
    std::array<float,3> additional_position_draft_{},additional_route_goal_draft_{};
    float additional_yaw_draft_{};
    std::string additional_support_actor_;
    float additional_support_stride_{};
    std::optional<std::array<SupportSkinChain,2>> additional_support_draft_;
    std::array<float,3> static_edit_position_{};
    float static_edit_yaw_{},static_edit_scale_{1.F};
    std::array<float,3> static_edit_color_{};
    StaticCollisionBox static_edit_box_{};
    void FillStaticTransformDraft(const NativeStaticInstance& instance);
    std::size_t static_inspector_revision_{};
    enum class ImportRole { Environment, Character, StaticProp };
    void DrawRawAssetImport(ImportRole role);
    struct ImportDirectory
    {
        struct Choice { std::filesystem::path path; std::string label; bool directory; };
        std::filesystem::path directory;
        std::vector<Choice> choices;
        std::array<char,4096> folder{};
        std::string error;
    };
    static bool ReadImportDirectory(ImportDirectory& form,const std::filesystem::path& directory,bool character,bool project_files=false,std::string_view suffix={});
    static std::optional<std::filesystem::path> DrawImportDirectory(ImportDirectory& form,
        const std::filesystem::path& selected,bool character,bool project_files=false,std::string_view suffix={});
    struct RawAssetImport
    {
        ImportDirectory browser;
        std::filesystem::path selected;
        std::array<char,513> name{}, author{}, source{}, license{};
        std::array<float,3> position{};
        std::string error;
        bool commercial{}, redistribution{}, derivatives{}, attribution{true};
        void SelectFile(const std::filesystem::path& path);
    };
    RawAssetImport raw_import_;
    ImportDirectory static_layout_browser_;
    std::filesystem::path static_layout_browse_selection_;
    ImportDirectory project_browser_;
    std::filesystem::path project_browse_selection_;
    std::array<char,4096> open_project_path_{};
    std::string open_project_error_;
    ImportDirectory fork_project_browser_;
    std::filesystem::path fork_project_browse_selection_;
    std::array<char,4096> fork_project_directory_{};
    std::string fork_project_error_,fork_project_created_;
    bool fork_project_acknowledged_=false;
    bool fork_project_include_hair_=false;
    std::optional<NativeEditSession::SavedHairCatalogReview> fork_project_hair_review_;
    std::array<char,1024> environment_manifest_{};
    std::vector<std::string> environment_choices_;
    std::array<char,1024> new_project_directory_{};
    void RefreshRoutePreview();
    void ToggleObservationCamera();
    void DrawMotionPreview();
    void DrawMotionAudition(const CharacterMotionClip& signed_clip,bool locked);
    bool RestoreSignedMotionPreview();
    void ClearMotionAudition();
    void ResetMotionSpringPreview();
    void DrawLocomotionBinding();
    void DrawPlayerTurnAuthoring();
    std::array<std::array<char,1024>,2> turn_motion_paths_{};
    std::vector<std::string> turn_motion_choices_;
    bool turn_rate_enabled_=false,turn_drive_enabled_=false,turn_pair_enabled_=false;
    float turn_rate_=900.F,turn_hold_=90.F,turn_release_=15.F;
    std::string turn_authoring_error_;

    std::array<std::array<char,1024>,3> locomotion_paths_{};
    std::vector<std::string> locomotion_choices_;
    std::array<char,1024> sprint_motion_path_{};
    float locomotion_speed_=2.2F, locomotion_blend_=0.15F;
    bool locomotion_air_one_shot_=false;
    std::array<bool,2> locomotion_transition_override_{};
    std::array<float,2> locomotion_transition_seconds_{.15F,.15F};
    bool locomotion_entry_phase_override_=false;
    float locomotion_entry_phase_=0.F;
    std::string locomotion_error_;
    void DrawLocalMotionImport(bool blocked, bool allow_sprint,bool scene_clip=false);
    bool SceneMotionAvailable() const;
    bool SceneMotionBusy() const;
    std::string SceneMotionFrameBlockReason() const;
    void ProcessSceneMotionAfterFrame(std::uint32_t completed_frame);
    void ProcessSceneMotionPreviewAfterFrame(std::uint32_t completed_frame);
    void ClearSceneMotionPreview();
    void RequestSceneMotionPreview(float phase);
    struct SceneMotionPreviewRequest {std::size_t row;std::string digest;float phase;};
    std::optional<SceneMotionPreviewRequest> scene_motion_preview_request_;
    std::unique_ptr<SceneRenderer> scene_motion_preview_renderer_;
    SceneViewportTarget scene_motion_preview_target_;
    std::string scene_motion_preview_digest_,scene_motion_preview_error_;
    float scene_motion_preview_phase_{},scene_motion_preview_phase_draft_{};
    int scene_motion_preview_row_=-1;
    bool scene_motion_preview_clear_{};
    bool DrawSceneMotionBinding(bool show_button,bool requested);
    bool scene_motion_modal_=false,scene_motion_pending_=false,scene_motion_accepted_=false;
    std::optional<NativeEditSession::SceneMotionStage> scene_motion_stage_;
    std::string scene_motion_error_;
    void DrawLocalMotionFilePicker(bool blocked);
    void ClearLocalMotionCatalog();
    ImportDirectory local_motion_browser_;
    std::filesystem::path local_motion_browse_selection_;
    std::array<char,4096> local_motion_file_{};
    std::optional<NativeGlbMotionSource> local_motion_source_;
    int local_motion_clip_=-1, local_motion_slot_=-1;
    std::string local_motion_status_;
    int motion_preview_role_=1;
    void DrawPresentationSettings(bool detached);
    void DrawActorKeyPreview(const NativeFidelityProfile& active,bool detached);
    void DrawFaceKeyPreview(const NativeFidelityProfile& active,bool detached);
    void DrawSceneKeyPreview(const NativeFidelityProfile& active,bool detached);
    void DrawSceneShadowPreview(const NativeFidelityProfile& active,bool detached);
    void DrawSceneWind(bool detached);
    void DrawFaceLayerMaterialEditor();
    void DrawOutlineMaterialEditor();
    void DrawCharacterBaseColorEditor();
    void DrawCharacterEyeOverlayEditor(bool show_button,bool requested);
    struct EyeOverlayEditorRow
    {
        NativeEditSession::EyeOverlayRow source;
        bool enabled{};
        std::array<char,33> group{};
        int rank{};
    };
    std::vector<EyeOverlayEditorRow> eye_overlay_rows_;
    NativeEditSession::EyeOverlayDraft eye_overlay_original_;
    std::string eye_overlay_error_;
    void DrawCharacterRampNormalGuideEditor();
    std::string ramp_guide_slot_,ramp_guide_error_;
    bool ramp_guide_enabled_{};
    NativeEditSession::RampNormalGuideSetting ramp_guide_draft_;
    void DrawCharacterFacePaintedShadowEditor();
    std::string face_paint_slot_,face_paint_error_;
    bool face_paint_enabled_{};
    CharacterFacePaintedShadow face_paint_draft_;
    void DrawCharacterGarmentSolverEditor();
    std::string garment_solver_slot_,garment_solver_error_;
    bool garment_solver_physical_{};
    float garment_solver_excursion_=.22F;
    JoltFabricMaterial garment_fabric_{};
    bool garment_waist_guide_{};
    std::optional<std::vector<std::string>> garment_waist_suggestion_;
    std::array<char,512> garment_cage_path_{};
    void DrawCharacterHairStyleEditor();
    std::string hair_style_slot_,hair_style_error_;
    NativeEditSession::HairBandStyle hair_style_draft_;
    std::string color_material_slot_, color_material_error_;
    bool color_material_enabled_{};
    std::array<float,3> color_material_draft_{};
    std::array<char,32> artist_region_draft_{};
    void DrawCorrectivePitchEditor();
    void DrawCharacterCreatorWorkspace();
    bool OpenCharacterCreator();
    void CloseCharacterCreator();
    bool RebuildCharacterCreatorPreview();
    void DrawCharacterIdentityEditor();
    using IdentityControls=std::vector<NativeEditSession::CharacterIdentityControl>;
    std::string identity_editor_key_,identity_editor_error_;
    IdentityControls identity_saved_,identity_draft_;
    std::vector<IdentityControls> identity_undo_,identity_redo_;
    // Unconditional layout; implementation/linkage is optional editor-only.
    // Optional implementation only; unconditional member layout.
    std::shared_ptr<EditorStaticCharacterInspection> static_inspection_;
    bool static_inspection_busy_{},static_inspection_modal_{},static_inspection_metric_confirmed_{},static_inspection_retry_{};
    bool static_sculpt_mode_{},static_sculpt_confirmed_{};
    std::array<char,4097> static_sculpt_marker_{};
    std::array<char,65> static_sculpt_sha_{};
    std::shared_ptr<const NativeStaticSculptComparisonMetadata> static_sculpt_metadata_;
    bool static_inspection_revision_mode_{},static_inspection_revision_confirmed_{};
    std::array<char,4097> static_inspection_marker_{};
    std::array<char,65> static_inspection_marker_sha_{};
    std::shared_ptr<const NativeStaticCharacterRevisionMetadata> static_inspection_metadata_;
    std::array<char,4097> static_companion_marker_{};
    std::array<char,65> static_companion_sha_{};
    std::shared_ptr<const NativeStaticFaceCompanionMetadata> static_companion_metadata_;
    bool static_companion_confirmed_{};
    std::string static_companion_error_;
    std::array<char,4097> static_inspection_path_{};
    std::array<char,65> static_inspection_sha_{};
    std::array<std::array<char,257>,3> static_inspection_roles_{};
    std::array<float,3> static_inspection_pivot_{};
    float static_inspection_radius_=.65F,static_inspection_azimuth_{};
    int static_inspection_scale_=1,static_inspection_front_=1;
    std::string static_inspection_error_;
    std::optional<StaticInspectionPresentation> static_inspection_presented_;
    std::string StaticInspectionBlockReason()const;
    bool DrawStaticSculptFields(std::string_view blocked);
    bool DrawStaticRevisionFields(std::string_view blocked);
    bool DrawStaticComparisonModal();
    bool DrawStaticCompanionModal();
    bool DrawStaticInspectionOpen(bool show_button,bool requested);
    void DrawStaticInspectionMode();
    std::shared_ptr<EditorGenericCreatorInspection> generic_creator_;
    bool generic_creator_active_{};
    bool creator_open_{},creator_bind_pose_{};
    IdentityControls creator_saved_,creator_draft_,creator_previewed_,creator_attempted_;
    std::string creator_error_;
    std::unique_ptr<NativeProject> creator_project_;
    std::unique_ptr<SceneRenderer> creator_scene_;
    SceneViewportTarget creator_viewport_;
    std::array<float,3> creator_head_center_{};
    float creator_yaw_{},creator_pitch_{},creator_range_=.85F;
    double creator_last_preview_{};
    std::string creator_cloth_key_;
    std::vector<std::pair<std::size_t,std::vector<std::array<float,3>>>> creator_cloth_exposures_;


    void DrawCameraMorphEditor();
    std::vector<std::pair<std::string,std::vector<std::string>>> camera_morph_slots_;
    std::vector<std::string> camera_morph_heads_;
    std::size_t camera_morph_slot_{};
    std::string camera_morph_error_;
    bool camera_morph_enabled_{};
    NativeEditSession::CameraMorphSetting camera_morph_draft_;
    std::vector<NativeEditSession::CameraMorphSetting> camera_morph_original_;
    std::size_t camera_morph_binding_{};
    std::string corrective_pitch_slot_, corrective_pitch_error_;
    bool corrective_pitch_enabled_{};
    CharacterCorrectionPitch corrective_pitch_draft_{1.F,1.F};
    std::vector<std::string> outline_slots_, outline_slots_draft_, outline_slots_original_;
    std::string outline_material_error_;
    NativeEditSession::FaceLayerSelection face_layer_draft_;
    std::string face_layer_error_;
    std::array<char,512> character_profile_path_{};
    std::vector<std::string> character_profile_choices_;
    std::string character_profile_error_;
    struct AxisDrag
    {
        std::size_t step{}, axis{};
        std::array<float,3> original{}, preview{};
        std::array<float,2> mouse_start{}, pixels_per_metre{};
        std::array<float,4> panel{};
        std::string static_id;
        std::size_t geometry_revision{};
    };
    std::optional<AxisDrag> drag_;
    struct OrbitPreview
    {
        std::array<float,3> center{};
        float yaw=0.48F, elevation=0.51F, range=4.6F;
        std::optional<std::array<float,4>> grabbed_panel;
    };
    std::optional<OrbitPreview> orbit_;
    std::unique_ptr<NativeCharacterMotion> motion_;
    // Transient editor-only raw audition. Keep the normal signed preview and
    // any paused secondary preview object intact; never forward to Play.
    std::optional<NativeMotionAudition> motion_audition_;
    std::vector<CharacterMatrix> audition_signed_published_pose_;
    std::unique_ptr<NativeCharacterMotion> audition_signed_motion_,audition_candidate_motion_;
    std::array<char,1024> motion_audition_path_{};
    ImportDirectory motion_audition_browser_;
    std::filesystem::path motion_audition_selection_;
    std::string motion_audition_error_;
    float motion_audition_phase_=0.F;
    bool motion_audition_candidate_=true,motion_audition_popup_open_=false;
    std::unique_ptr<NativeCharacterSpringPose> motion_preview_springs_;
    CharacterSecondaryClock motion_preview_spring_clock_;
    std::optional<CharacterPoseExposure> motion_preview_spring_exposure_;
    float motion_preview_spring_seconds_=0.F;
    float preview_seconds_=0.F;
    std::optional<std::vector<std::uint32_t>> pending_spring_roots_;
    std::optional<NativeClipSmear> draft_clip_smear_;
    std::optional<NativeClipHitstop> draft_clip_hitstop_;
    std::optional<NativePracticeHitstop> draft_practice_hitstop_;
    std::optional<NativeSprintSettings> draft_sprint_;
    std::optional<NativeActionSmear> unassigned_sprint_smear_;
    std::array<char,97> smear_node_filter_{};
    std::vector<std::pair<std::uint32_t,bool>> spring_ui_choices_;
    std::optional<int> preview_pose_hz_;
    bool adaptive_pose_draft_loaded_=false,adaptive_pose_enabled_=false,adaptive_pose_swing_refinement_=false,adaptive_pose_stop_refinement_=false;
    bool adaptive_pose_start_refinement_=false,adaptive_pose_settled_refinement_=false;
    std::array<std::array<float,2>,2> adaptive_pose_settled_windows_{{{.10F,.20F},{.6F,.7F}}};
    std::array<int,4> adaptive_pose_rates_{};
    std::optional<float> pending_base_face_strength_;
    std::optional<std::array<std::optional<CharacterMotionFacialExpression>,3>> pending_motion_expressions_;
    std::optional<std::optional<float>> pending_walk_cycle_meters_;
    std::optional<std::vector<std::array<float,2>>> pending_move_height_curve_;
    std::optional<std::optional<VisualSwingArcStyle>> pending_move_swing_arc_;
    std::optional<std::optional<std::array<SupportSkinChain,2>>> pending_walk_support_;
    std::array<std::array<char,97>,2> walk_contact_node_filters_{};
    std::optional<float> last_motion_sample_;
    bool preview_playing_=false;
    bool motion_open_=false;

    std::vector<NavigationMesh::Point> route_preview_;
    bool show_route_ = true;
    bool outline_inspector_open_ = false;
    bool actor_light_open_ = false;
    bool scene_light_open_=false,scene_shadow_open_=false;
    bool preview_face_layers_ = true;
    bool preview_outline_supersample_ = false;
    NativeEditSession& edit_;
    SceneViewportTarget viewport_;
    std::unique_ptr<SceneRenderer> scene_;
    std::vector<std::size_t> editable_doors_;
    std::array<float, 3> draft_{};
    std::string status_;
    bool close_requested_ = false;
    bool play_ = false;
    bool discard_ = false;
};
