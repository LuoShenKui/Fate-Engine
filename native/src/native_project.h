#pragma once

#include "scene_geometry.h"
#include "follow_camera_settings.h"
#include "anime_ramp.h"
#include "door_use_feedback.h"
#include "native_door_audio.h"
#include "native_skinned_character.h"
#include "character_facial_presentation.h"
#include "native_character_motion.h"
#include "native_motion_smear.h"
#include "native_sprint_burst.h"
#include "native_player_turn_drive.h"
#include "native_sprint_ribbon.h"
#include "native_support_skin.h"
#include "native_visual_swing_arc.h"
#include "native_art_pose_scale.h"
#include "character_pose_exposure.h"

#include <array>
#include <filesystem>
#include <memory>
#include <map>
#include <string_view>

struct NativeTriggerZone
{
    std::string instance_id;
    std::array<float,3> half_extents{};
    bool enabled=true;
    std::string enter_door, leave_door; // Explicit authored Door instance identities.
};

struct ProjectBrick
{
    std::string id;
    std::string version;
    std::optional<bool> locked;
    std::array<float, 3> position{};
    std::optional<NativeTriggerZone> trigger_zone;
    std::string door_instance_id;
    std::optional<NativeDoorAudioCue> door_audio;
};

struct NativeStaticInstance
{
    std::string id;
    std::string manifest;
    std::string runtime_sha256;
    std::array<float,3> position{};
    float yaw_degrees{};
    float uniform_scale{1.F};
    std::optional<std::array<float,3>> base_color_linear{};
    bool mesh_collision{true};
    std::optional<StaticCollisionBox> collision_box{};
    bool presentation_background=false;
    bool collision_partition=false;
    bool casts_scene_shadow=true; // Rendering only; does not affect hard depth or collision.
    bool operator==(const NativeStaticInstance&) const = default;
};

struct NativeActorKeyOverride
{
    std::array<float,3> direction;
    // An absent space preserves the signed preset (legacy vector entries).
    std::optional<ActorKeySpace> space;
    bool operator==(const NativeActorKeyOverride&) const = default;
};

struct NativeActionSmear
{
    std::string attachment_node;
    std::array<float,3> offset{};
    SmearActionProfile action{};
    bool operator==(const NativeActionSmear&) const = default;
};

struct NativeSprintSettings
{
    NativeSprintProfile burst;
    std::optional<NativeActionSmear> smear;
    bool operator==(const NativeSprintSettings&) const = default;
};

struct NativeClipSmear
{
    std::string attachment_node;
    std::array<float,3> offset{};
    double phase_seconds{};
    SmearActionProfile action{};
    bool operator==(const NativeClipSmear&) const = default;
};

struct NativeClipHitstop
{
    double phase_seconds{};
    unsigned duration_ticks{};
    bool operator==(const NativeClipHitstop&) const = default;
};

struct NativePracticeHitstop
{
    std::array<float,3> target_center{};
    unsigned duration_ticks{};
    float impact_strength{}; // 0 keeps actor color unchanged.
    bool operator==(const NativePracticeHitstop&) const = default;
};

class NativeSceneFeatureBinding;

struct NativeActorBinding
{
    std::shared_ptr<const SkinnedCharacter> character;
    std::shared_ptr<const CharacterMotionClip> character_motion;
    std::optional<NativeClipSmear> character_clip_smear;
    std::optional<NativeClipHitstop> character_clip_hitstop;
    std::optional<NativePracticeHitstop> character_practice_hitstop;
    std::optional<NativeSprintProfile> character_sprint;
    std::optional<NativeActionSmear> character_sprint_smear;
    std::optional<NativeSprintRibbon> character_sprint_ribbon;
    std::shared_ptr<const CharacterLocomotion> character_locomotion;
    std::optional<std::array<SupportSkinChain,2>> character_walk_support;
    std::optional<VisualSwingArcStyle> character_visual_swing_arc;
    std::vector<ArtPoseScaleTrack> character_art_pose_scale;
    bool character_art_pose_scale_guarded_retreat=false; // explicit artistic transform policy, same hard guards
    std::vector<std::uint32_t> character_art_pose_protected_nodes;
    bool character_binds_player = false;
    float player_move_speed_mps=2.2F; // Optional authored input speed, independent of clip calibration.
    std::array<float, 3> character_position{};
    std::vector<std::uint32_t> character_spring_roots; // Opt-in authored VRM0 nodes.
    float character_spring_root_motion_scale=1.F; // Character-local authored inertia response.
    float character_spring_bend_preference_degrees=180.F; // Art shape preference; contact remains hard.
    std::optional<CharacterFacialPresentation> character_facial_presentation;
    int character_pose_hz=0; // 0 preserves continuous presentation.
    std::optional<std::array<int,4>> character_pose_hz_by_state; // idle, move, air, sprint; explicit opt-in
    MoveExposureRefinement character_move_exposure_refinement;
    std::optional<float> character_stop_swing_clearance_m; // opt-in Close-foot Move-to-Idle animation correction
    bool character_stop_transition_refinement=false; // additional shared exposures during Move/Sprint to Idle blend
    bool character_move_swing_refinement=false; // additional Move-only unplanted exposures
    std::optional<float> character_turn_rate_degrees_per_second; // opt-in presentation heading, never feeds controller
    std::optional<NativePlayerTurnDriveProfile> character_turn_drive; // optional fixed-tick input pivot and acceleration
    std::optional<std::array<float,3>> character_route_goal;
    std::string character_runtime_sha256;
    std::string character_material_sha256;
    std::string character_identity_sha256; // signed per-actor neutral geometry identity (optional)
    std::string character_motion_sha256;
    std::shared_ptr<const NativeSceneFeatureBinding> character_scene_features;
    std::string character_scene_feature_sha256;
};

struct NativeActorInstance
{
    std::string id;
    float yaw_degrees{};
    NativeActorBinding binding;
    std::string support_sole_material; // Explicit signed shoe surface selector for routed support.
};

// Preserve existing singular source APIs while separating actor data from
// environment, Brick, Recipe and Fidelity. Later callers may migrate to IDs.
struct NativeProject : NativeActorBinding
{
    std::string recipe_id;
    std::string asset_id;
    std::string scene_runtime_sha256;
    std::string recipe_sha256;
    std::optional<std::array<float, 3>> player_spawn;
    std::optional<FollowCameraSettings> follow_camera;
    std::optional<float> player_spawn_facing_degrees; // +Z=0, +X=90; independent of camera.
    std::optional<AnimeRampProfile> anime_ramp;
    std::optional<std::array<float,3>> scene_wind_acceleration; // World-space secondary-motion acceleration; default calm.
    std::vector<NativeFidelityProfile> fidelity_profiles;
    std::optional<std::size_t> active_fidelity;
    // In-memory editor Play selection only; never loaded from or written to disk.
    std::string initial_presentation_mood;
    const NativeFidelityProfile* SelectedFidelity() const;
    // Per-Recipe overrides. The referenced Fidelity files remain immutable.
    std::map<std::string,NativeActorKeyOverride> actor_key_light_overrides;
    // Profile ID -> "base" or an explicitly authored mood ID. The signed
    // defaults are retained separately so authoring can clear a Recipe override.
    std::map<std::string,std::map<std::string,NativeFaceKey>> face_key_overrides, signed_face_keys;
    std::map<std::string,std::array<float,3>> scene_key_light_overrides;
    std::map<std::string,NativeSceneShadowStyle> scene_shadow_overrides;
    std::vector<ProjectBrick> bricks;
    std::optional<DoorUseFeedbackStyle> door_use_feedback;
    // A project descriptor explicitly permits authoring before an environment is bound.
    bool empty_scene = false;
    SceneGeometry geometry;
    std::vector<NativeStaticInstance> static_instances;
    // Derived starts in geometry.triangles (index offsets, not face counts);
    // ordered exactly as static_instances. Earlier triangles belong to the environment.
    std::vector<std::size_t> static_triangle_starts;
    // Derived from the verified local render triangles; not authored or written out.
    std::vector<std::optional<StaticCollisionBox>> static_box_fits;
    // Bounded independently authored scene actors; primary retains the v1
    // shorthand, stable IDs and independent bindings for additional instances.
    std::vector<NativeActorInstance> additional_actors;
};

class NativeProjectFileAccess;

struct NativeProjectSource
{
    std::filesystem::path project_path;
    std::string project_bytes;
    std::filesystem::path recipe_path;
    std::string recipe_bytes;
};

// Value-only intermediate source audit. Never returns an actor binding,
// NativeProject, playable owner, stageable bundle, or reviewed V2 authority.
struct NativeSceneFeatureAudit
{
    struct Feature {std::string group,motion_sha256;float rate{},initial_seconds{},duration_seconds{};};
    std::string actor_id,project_sha256,binding_sha256;
    std::map<std::string,std::string> dependency_sha256; // exact feature binding subset
    std::map<std::string,std::string> project_dependency_sha256; // independently pinned complete consumed Project
    std::vector<Feature> features;
    bool runtime_ready=false;
};
std::optional<NativeSceneFeatureAudit> AuditNativeSceneFeatureMotionV1(const char*,std::string_view expected_sha,
    const std::map<std::string,std::string>& expected_dependencies,std::string& error);

// Optional exact source revisions for editor saves. Populated only on success.
std::optional<NativeProject> LoadNativeProject(const char* path, std::string& error,
    NativeProjectSource* source = nullptr);


// Authoring alone may open an explicitly empty scene; runtime and bundles may not.
std::optional<NativeProject> LoadNativeProjectForEdit(const char* path,std::string& error,
    NativeProjectSource& source);
std::optional<NativeProject> LoadNativeProjectForEdit(const char* path,std::string& error,
    NativeProjectSource& source,NativeProjectFileAccess* gate);

// Validate a replacement descriptor against the standard runtime asset loader
// before a cooperating editor session publishes it on disk.
std::optional<NativeProject> ValidateNativeProjectDescriptor(const char* path,const std::string& proposed,
    std::string& error,NativeProjectSource& source);
std::optional<NativeProject> ValidateNativeProjectDescriptor(const char* path,const std::string& proposed,
    std::string& error,NativeProjectSource& source,NativeProjectFileAccess* gate);

// Use the original decoder while recording which packaged paths and bytes it consumes.
std::optional<NativeProject> LoadNativeProjectWithFileAccess(const char* path,std::string& error,
    NativeProjectFileAccess& file_access);

// Validate an in-memory Recipe through the same loader used by disk and bundles.
std::optional<NativeProject> ValidateNativeProjectRecipe(const NativeProjectSource& source,
    const std::string& recipe,std::string& error);
std::optional<NativeProject> ValidateNativeProjectRecipe(const NativeProjectSource& source,
    const std::string& recipe,std::string& error,NativeProjectFileAccess* gate);

// Read a project-local static Scene Asset's declared revision. Project validation
// will independently verify the GLB payload before authoring accepts it.
std::string ReadNativeStaticManifestRevision(const std::filesystem::path& project,
    const std::string& relative_manifest);
