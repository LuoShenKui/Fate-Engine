#pragma once

#include "native_project.h"
#include "native_bounded_actor_draft.h"

#include <cstddef>
#include <functional>
#include <span>
#include <string_view>
#include <variant>

class NativeGlbMotionSource;

// Edits the loaded Recipe's instances, not the live world or a second scene
// schema. Brick step indices are valid only in this open session.
class NativeEditSession
{
public:
    explicit NativeEditSession(NativeProject project);
    static std::optional<NativeEditSession> Open(const char* path, std::string& error);

    // Creates a new project folder, never replaces an existing file or folder.
    static std::optional<NativeEditSession> CreateEmpty(const std::filesystem::path& directory,
        std::string& error);
    static NativeEditSession StartScreen();
    // Commits the first cooked Scene Asset binding, preserving the existing Recipe.
    // Failure leaves this session and the saved descriptor unchanged.
    std::optional<NativeEditSession> BindFirstEnvironment(const std::filesystem::path& manifest,
        std::string& error) const;

    // Bind an already cooked CharacterAsset through the existing project
    // descriptor. Refuse to replace an existing actor or pending Recipe edits.
    using DescriptorPreflight=std::function<bool(const NativeProject&,std::string&)>;
    std::optional<NativeEditSession> BindFirstCharacter(const std::filesystem::path& manifest,
        const std::array<float,3>& position, std::string& error,const DescriptorPreflight& prepare={}) const;

    // Explicit local immutable SceneAsset visual revision. Replacement changes
    // only the descriptor's environment link, with exact full composed
    // collision equality and sealed old/new dependencies; never migrates
    // world checkpoints. Fresh saved source, no unsaved preview/history.
    struct EnvironmentRevision {
        std::filesystem::path manifest;
        std::string manifest_sha256,runtime_sha256;
        bool operator==(const EnvironmentRevision&) const = default;
    };
    std::optional<EnvironmentRevision> CurrentEnvironmentRevision(std::string& error) const;
    std::optional<EnvironmentRevision> ReviewEnvironmentRevision(const std::filesystem::path& manifest,
        std::string& error) const;
    std::optional<NativeEditSession> ReplaceReviewedEnvironment(
        const EnvironmentRevision& expected_current,const EnvironmentRevision& reviewed,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    // Existing local pinned paired v1 Fidelity only. Read-only review, then
    // explicit append + make active/default in a verified descriptor CAS.
    // No file import, signing, rendering/admission, or other asset/Recipe edit.
    struct PairedMoodFidelityRevision {
        std::filesystem::path preset,ramp;
        std::string preset_sha256,ramp_sha256,id;
        std::filesystem::path project;
        std::string source_closure_sha256;
        bool operator==(const PairedMoodFidelityRevision&) const = default;
    };
    std::optional<PairedMoodFidelityRevision> ReviewPairedMoodFidelity(
        const std::filesystem::path& preset,std::string_view sha256,std::string& error,
        NativeFidelityProfile* decoded_profile=nullptr) const;
    std::optional<NativeEditSession> InstallReviewedPairedMoodFidelity(
        const PairedMoodFidelityRevision& reviewed,std::string& error,const DescriptorPreflight& prepare={}) const;

    // One existing actor-only semantic/region Ramp override. This token
    // describes the exact saved local source, not signed authority.
    struct CelRampReview {
        std::string semantic,region,preset_sha256,ramp_sha256,project_sha256,source_closure_sha256;
        std::vector<std::string> material_slots; // owner ID / exact used slot
        AnimeRamp original;
    };
    std::vector<CelRampReview> ReviewCelRampTargets(std::string& error) const;
    // Pure value-only in-memory preview. Does not re-read disk or grant
    // publication authority; the UI must enforce clean Base/modal readiness.
    // SaveCelRamp independently rechecks the full saved dependency seal.
    std::optional<AnimeRampProfile> PreviewCelRamp(const CelRampReview& reviewed,
        const AnimeRamp& draft,std::string& error) const;
    std::optional<NativeEditSession> SaveCelRamp(const CelRampReview& reviewed,
        const AnimeRamp& draft,std::string_view new_id,std::string_view label,
        std::string& error,const DescriptorPreflight& prepare) const;

    // Explicit technical reviewed original CharacterAsset revision. Neither
    // authoring approval nor new signing is inferred from a manifest.
    struct PrimaryCharacterRevision {
        std::filesystem::path manifest;
        std::string manifest_sha256,runtime_sha256;
        bool operator==(const PrimaryCharacterRevision&) const = default;
    };
    std::optional<PrimaryCharacterRevision> CurrentPrimaryCharacterRevision(std::string& error) const;
    std::optional<PrimaryCharacterRevision> ReviewPrimaryCharacterRevision(
        const std::filesystem::path& manifest,std::string& error) const;
    std::optional<NativeEditSession> ReplaceReviewedPrimaryCharacter(
        const PrimaryCharacterRevision& expected_current,const PrimaryCharacterRevision& reviewed,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    // Rebind only a precisely reviewed original opaque HeadSkin base-color
    // GLB append while retaining the current signed full-UV0 Face profile.
    // Requires explicit private candidate staging; never re-sign identity.
    std::optional<NativeEditSession> BindReviewedOriginalBaseColorAsset(
        const std::filesystem::path& manifest,std::string_view old_sha,std::string_view new_sha,
        std::string_view png_sha,std::string_view field_sha,std::string& error,const DescriptorPreflight& prepare={}) const;

    // Apply only one explicitly reviewed original physical Move clip,
    // preserving the original bone/pose clock and all other Project links.
    std::optional<NativeEditSession> BindReviewedOriginalMoveMotion(
        const std::filesystem::path& clip,std::string_view baseline_sha,std::string_view reviewed_sha,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    // Existing player/primary APIs are distinct from scene-instance authoring.
    // Attach a cooked, project-local CharacterAsset under a stable scene ID,
    // optionally linking independently reviewed profile digests. The current
    // runtime supports precisely one peer; do not silently exceed that budget.
    struct SignedActorProfile
    {
        std::filesystem::path path;
        std::string sha256;
    };
    struct SceneCharacterAsset
    {
        std::filesystem::path manifest;
        std::optional<SignedActorProfile> material;
        std::optional<SignedActorProfile> identity;
    };
    std::optional<NativeEditSession> BindAdditionalSceneCharacter(std::string_view id,
        const SceneCharacterAsset& asset,const std::array<float,3>& position,float yaw_degrees,
        std::string& error,const DescriptorPreflight& prepare={}) const;
    // Remove only this scene binding. Shared cooked assets remain intact.
    std::optional<NativeEditSession> RemoveAdditionalSceneCharacter(std::string_view id,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    // Read-only explicit inspector action for a static scene peer. Adjusts
    // only a draft Y to the walkable collision surface and exact bind mesh
    // bottom. The caller must separately Apply the returned transform.
    std::optional<std::array<float,3>> SuggestAdditionalActorGroundPlacement(std::string_view id,
        const std::array<float,3>& draft,std::string& error) const;

    // Position/yaw revision for an existing additional scene actor; retain
    // original primary, both signed assets and all unrelated descriptor data.
    std::optional<NativeEditSession> ConfigureAdditionalActorPlacement(std::string_view id,
        const std::array<float,3>& position,float yaw_degrees,std::string& error,
        const DescriptorPreflight& prepare={}) const;

    // Edit only the goal of an existing routed signed actor. The original
    // Recast/Detour route must be valid on the committed collision scene
    // before atomic descriptor publication, even without a GUI preflight.
    std::optional<NativeEditSession> ConfigureAdditionalActorRouteGoal(std::string_view id,
        const std::array<float,3>& goal,std::string& error,const DescriptorPreflight& prepare={}) const;

    // Tune an already signed routed surface-support profile. The authored
    // material, rig, contact offsets and node identity cannot change here.
    std::optional<NativeEditSession> ConfigureAdditionalActorSupportTuning(std::string_view id,
        float stride,const std::array<SupportSkinChain,2>& chains,std::string& error,
        const DescriptorPreflight& prepare={}) const;

    // Explicitly moves the placed actor to the committed Recipe spawn.
    // Never discards an authored route or silently saves pending Recipe edits.
    std::optional<NativeEditSession> AssignCharacterToPlayer(std::string& error,
        const DescriptorPreflight& prepare={}) const;

    struct SavedPlayerMotionPaths
    {
        std::array<std::string,3> locomotion;
        std::string sprint;
    };
    // Display the already verified descriptor snapshot, without rereading disk.
    std::optional<SavedPlayerMotionPaths> PlayerMotionPaths() const;

    // Stage an explicit clip for the currently saved player. Binding is a separate action.
    std::optional<std::filesystem::path> StagePlayerGlbMotion(const NativeGlbMotionSource& source,
        std::size_t clip_index, std::string& error) const;

    // A staged scene clip is an in-process receipt from the existing same-rig
    // importer, not a user-editable path/hash pair or an admission of arbitrary
    // named JSON motion. Stage does not publish a Project descriptor.
    class SceneMotionStage
    {
    public:
        SceneMotionStage(const SceneMotionStage&)=default;
        SceneMotionStage(SceneMotionStage&&)=default;
        SceneMotionStage& operator=(const SceneMotionStage&)=default;
        SceneMotionStage& operator=(SceneMotionStage&&)=default;
        const std::filesystem::path& RelativePath() const { return relative_; }
        const std::string& Sha256() const { return sha256_; }
    private:
        friend class NativeEditSession;
        SceneMotionStage()=default;
        std::filesystem::path relative_,project_path_;
        std::string sha256_,project_sha_,recipe_sha_,rig_sha_;
        std::map<std::string,std::pair<std::string,std::uintmax_t>> source_seal_;
    };
    // Cheap session-only admission hint. The actual Stage/Bind still verify
    // ordinary v1 and the complete consumed dependency seal on disk.
    const char* SceneMotionAuthoringBlocker() const;
    // Preview the immutable GLB catalog only on a current exact ordinary
    // saved session. No destination file, Stage receipt or descriptor write.
    std::optional<CharacterMotionClip> PreviewSceneGlbMotion(const NativeGlbMotionSource& source,
        std::size_t clip_index,std::string& error) const;
    std::optional<SceneMotionStage> StageSceneGlbMotion(const NativeGlbMotionSource& source,
        std::size_t clip_index,std::string& error) const;
    // Only the bound primary scene clip changes. Authored markers must be
    // cleared separately before a replacement; old content stays on disk.
    std::optional<NativeEditSession> ConfigureSceneClip(const SceneMotionStage& staged,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    // Publish three cooked project-local motion clips together or leave the
    // saved descriptor unchanged. The source clips themselves are read-only.
    std::optional<NativeEditSession> ConfigurePlayerLocomotion(
        const std::array<std::filesystem::path,3>& clips,float speed,float blend,
        std::string& error,const DescriptorPreflight& prepare={},
        std::optional<bool> air_one_shot=std::nullopt,
        std::optional<CharacterLocomotionTransitionBlend> transition_blend=std::nullopt) const;

    struct PlayerTurnSettings
    {
        std::optional<float> rate;
        std::optional<NativePlayerTurnDriveProfile> drive;
        std::optional<std::array<std::filesystem::path,2>> clips;
    };
    std::optional<PlayerTurnSettings> PlayerTurnAuthoring() const;
    // Atomically author heading policy, fixed-step drive and both direction
    // clips. No asset, Recipe or unrelated descriptor fields are rewritten.
    std::optional<NativeEditSession> ConfigurePlayerTurn(const PlayerTurnSettings& settings,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    // Bind or clear the optional scene-motion cue without editing the clip.
    std::optional<NativeEditSession> ConfigureClipHitstop(const std::optional<NativeClipHitstop>& marker,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    // Save an opt-in world-space practice target; no assets are rewritten.
    std::optional<NativeEditSession> ConfigurePracticeHitstop(const std::optional<NativePracticeHitstop>& settings,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    std::optional<NativeEditSession> ConfigurePlayerSprintMotion(
        const std::optional<std::filesystem::path>& clip,std::string& error,
        const DescriptorPreflight& prepare={}) const;

    // Bind a project-local, already authored material profile. Its textures
    // stay relative to the profile; the source data is never rewritten.
    std::optional<NativeEditSession> BindCharacterMaterialProfile(const std::filesystem::path& profile,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    // Replace the complete role selection on an existing verified material
    // profile without mutating the previous profile, Recipe or imported mesh.
    struct FaceLayerSelection
    {
        std::vector<std::string> bangs, lines;
    };
    std::optional<NativeEditSession> ConfigureCharacterFaceLayers(const FaceLayerSelection& selection,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    // Change the signed material profile only (not the imported GLB, texture or alpha).
    // Explicit artist cohorts can be assigned or cleared without rewriting
    // built-in Face, Line or Accessory regions, or any texture/alpha field.
    std::optional<NativeEditSession> ConfigureCharacterArtistRegion(std::string_view slot,
        std::string_view region,std::string& error,const DescriptorPreflight& prepare={}) const;
    std::optional<NativeEditSession> ConfigureCharacterBaseColor(std::string_view slot,
        std::optional<std::array<float,3>> rgb,std::string& error,const DescriptorPreflight& prepare={}) const;

    // Artist-facing slot and rig names, not mesh indexes or material JSON.
    // A null setting or strength zero removes the optional guide. The saved
    // source asset and previous profile stay immutable; preflight is required.
    struct RampNormalGuideSetting
    {
        std::array<float,3> direction{0.F,0.F,1.F};
        float strength=.65F;
        std::string node; // empty: actor-local direction
        bool operator==(const RampNormalGuideSetting&) const = default;
    };
    std::vector<std::string> CharacterRampNormalGuideSlots() const;
    std::vector<std::string> CharacterRampNormalGuideNodes() const;
    std::optional<RampNormalGuideSetting> CurrentCharacterRampNormalGuide(std::string_view slot) const;
    std::optional<NativeEditSession> ConfigureCharacterRampNormalGuide(std::string_view slot,
        std::optional<RampNormalGuideSetting> guide,std::string& error,const DescriptorPreflight& prepare) const;

    // Explicit, complete actor-local alpha ordering draft. A nonempty
    // selection opts into v2; an empty selection returns v2 to ordinary v1.
    struct EyeOverlayRow
    {
        std::string slot,semantic,region,eligibility;
        std::optional<std::uint32_t> owner;
        std::optional<CharacterEyeOverlayStack> current;
    };
    struct EyeOverlayDraft
    {
        std::string asset_sha256,profile_sha256;
        std::vector<std::pair<std::string,CharacterEyeOverlayStack>> ranked;
        bool operator==(const EyeOverlayDraft&) const = default;
    };
    std::vector<EyeOverlayRow> CharacterEyeOverlayRows() const;
    EyeOverlayDraft CurrentCharacterEyeOverlayDraft() const;
    bool ValidateCharacterEyeOverlayDraft(const EyeOverlayDraft& draft,std::string& error) const;
    std::optional<NativeEditSession> ConfigureCharacterEyeOverlayDraft(const EyeOverlayDraft& draft,
        std::string& error,const DescriptorPreflight& prepare) const;

    // Author the independent painted shadow in the blue channel of an existing signed Face field.
    std::optional<NativeEditSession> ConfigureCharacterFacePaintedShadow(std::string_view slot,
        std::optional<CharacterFacePaintedShadow> paint,std::string& error,const DescriptorPreflight& prepare={}) const;

    // Low-level revision transaction for an already reviewed full-UV0 Face
    // field in a private candidate Project. The caller must independently
    // verify artist pixels, exact binder UV0/role receipt, and explicit approval.
    // The resource must already exist beside the signed source profile.
    std::optional<NativeEditSession> ConfigureReviewedFaceFieldResource(std::string_view slot,
        std::string_view resource_sha256,std::string& error,const DescriptorPreflight& prepare) const;

    // Switch only an already-signed garment binding. No runtime rig or texture replacement.
    std::optional<NativeEditSession> ConfigureCharacterGarmentSolver(std::string_view slot,
        bool physical,std::string& error,const DescriptorPreflight& prepare={},
        std::optional<float> max_skin_distance=std::nullopt,
        const std::optional<std::vector<std::string>>& waist_nodes=std::nullopt,
        std::optional<JoltFabricMaterial> fabric=std::nullopt) const;

    // Import a bounded project-local authored triangle cage into a signed
    // material revision, or clear it to recover the automatic cage.
    // A preview/Jolt preflight is required for this new geometry.
    std::optional<NativeEditSession> ConfigureCharacterGarmentCage(std::string_view slot,
        const std::optional<std::filesystem::path>& source,std::string& error,
        const DescriptorPreflight& prepare) const;

    // Author the existing painted hair band, never replace its image binding.
    struct HairBandStyle
    {
        std::array<float,4> band{}; // center, width, softness, strength
        float view_response=1.F;
        std::array<float,3> tint{.21F,.33F,.53F};
        bool mask_mips=false;
        bool operator==(const HairBandStyle&) const = default;
    };
    static HairBandStyle CurrentHairBandStyle(const CharacterMaterial& material)
    {
        return {material.hair_band,material.hair_view_response,material.hair_highlight_tint,material.hair_mask_mips};
    }
    std::optional<NativeEditSession> ConfigureCharacterHairStyle(std::string_view slot,
        const HairBandStyle& style,std::string& error,const DescriptorPreflight& prepare={}) const;

    std::vector<std::string> PaintedOutlineMaterialSlots() const;
    std::optional<NativeEditSession> ConfigureCharacterOutlineWeights(const std::vector<std::string>& slots,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    // Changes only the optional angle strengths of an existing signed face corrective.
    std::optional<NativeEditSession> ConfigureCharacterCorrectivePitch(std::string_view slot,
        std::optional<CharacterCorrectionPitch> pitch,std::string& error,const DescriptorPreflight& prepare={}) const;

    struct CameraMorphSetting
    {
        std::string target, head;
        float yaw_degrees{}, pitch_degrees{}, yaw_radius_degrees{30.F}, pitch_radius_degrees{30.F}, peak_weight{1.F};
        float yaw_core_degrees{},pitch_core_degrees{};
        bool operator==(const CameraMorphSetting&) const = default;
    };
    struct CharacterIdentityControl
    {
        std::uint32_t mesh{};
        std::string target;
        float weight{};
        bool operator==(const CharacterIdentityControl&) const = default;
    };
    // Signed neutral identity values, independent of presentation expressions.
    // A transaction publishes only the identity link; other authored state is preserved.
    std::optional<std::vector<CharacterIdentityControl>> CharacterIdentityControls(std::string& error) const;
    // Draft-only preview: load the exact signed neutral asset and apply the
    // same bounded geometry contract without publishing a profile or descriptor.
    std::optional<NativeProject> PreviewCharacterIdentity(
        const std::vector<CharacterIdentityControl>& controls,std::string& error) const;
    std::optional<NativeEditSession> ConfigureCharacterIdentity(
        const std::vector<CharacterIdentityControl>& controls,std::string& error,
        const DescriptorPreflight& prepare={}) const;
    // Bake the committed original identity into a separate signed playable
    // Project using an explicitly linked original physical template.
    std::optional<NativeEditSession> ConfigureOriginalIrisPalette(std::optional<CharacterIrisPalette> palette,
        std::string& error,const DescriptorPreflight& prepare={}) const;
    std::optional<NativeEditSession> ConfigureOriginalHairPalette(std::optional<CharacterTexturePalette> palette,
        std::string& error,const DescriptorPreflight& prepare={}) const;
    std::optional<NativeEditSession> ConfigureOriginalSkinPalette(std::optional<CharacterTexturePalette> palette,
        std::string& error,const DescriptorPreflight& prepare={}) const;
    bool HasOriginalCharacterCookTemplate() const;
    std::optional<std::filesystem::path> CookOriginalCharacter(std::string& error) const;
    std::optional<std::filesystem::path> CookOriginalCharacterAnimated(std::string& error) const;
    struct CharacterOriginalBaseFamilyOption {std::string id,label;bool active{};std::string face,silhouette;};
    std::optional<std::vector<CharacterOriginalBaseFamilyOption>> CharacterOriginalBaseFamilies(std::string& error) const;
    std::optional<NativeEditSession> ConfigureOriginalBaseFamily(std::string_view id,std::string& error,
        const DescriptorPreflight& prepare={}) const;
    struct CharacterOriginalMotionOption {std::string id,label;bool active{};};
    std::optional<std::vector<CharacterOriginalMotionOption>> CharacterOriginalMotions(std::string& error) const;
    std::optional<NativeEditSession> ConfigureOriginalMotion(std::string_view id,std::string& error,
        const DescriptorPreflight& prepare={}) const;
    struct CharacterOriginalHeightOption {std::string id,label;bool active{};float offset_m{};};
    std::optional<std::vector<CharacterOriginalHeightOption>> CharacterOriginalHeights(std::string& error) const;
    std::optional<NativeEditSession> ConfigureOriginalHeight(std::string_view id,std::string& error,
        const DescriptorPreflight& prepare={}) const;
    struct CharacterHairModuleOption {std::string id,label;bool active{};};
    // Project-local signed editor catalog. Switch only a verified hair variant,
    // preserving the original non-hair rig, geometry and committed identity.
    std::optional<std::vector<CharacterHairModuleOption>> CharacterHairModules(std::string& error) const;
    // Explicit read-only review of the actual saved, single hair catalog
    // closure, including inactive decoded members. No selection or signing.
    struct HairCatalogReviewedMember {
        std::string id,asset_sha256,material_sha256;
        bool active{};
        bool operator==(const HairCatalogReviewedMember&) const = default;
    };
    struct HairCatalogReviewedDependency {
        std::string relative_path,sha256;
        std::uintmax_t bytes{};
        bool operator==(const HairCatalogReviewedDependency&) const = default;
    };
    struct SavedHairCatalogReview {
        std::string review_sha256,project_sha256,catalog_sha256;
        std::vector<HairCatalogReviewedMember> members;
        std::vector<HairCatalogReviewedDependency> dependencies;
        bool operator==(const SavedHairCatalogReview&) const = default;
    };
    std::optional<SavedHairCatalogReview> ReviewSavedHairCatalogClosure(std::string& error,
        std::string_view expected_review_sha256={}) const;
    std::optional<NativeEditSession> ConfigureCharacterHairModule(std::string_view id,std::string& error,
        const DescriptorPreflight& prepare={}) const;
    std::vector<std::string> CharacterCameraMorphTargets(std::string_view slot) const;
    std::vector<CameraMorphSetting> CurrentCharacterCameraMorphs(std::string_view slot) const;
    std::optional<NativeEditSession> ConfigureCharacterCameraMorphs(std::string_view slot,
        const std::vector<CameraMorphSetting>& morphs,std::string& error,const DescriptorPreflight& prepare={}) const;
    std::optional<CameraMorphSetting> CurrentCharacterCameraMorph(std::string_view slot) const;
    std::optional<NativeEditSession> ConfigureCharacterCameraMorph(std::string_view slot,
        const std::optional<CameraMorphSetting>& morph,std::string& error,const DescriptorPreflight& prepare={}) const;

    // Update the presentation cadence without rewriting the Recipe, material or motion.
    std::optional<NativeEditSession> ConfigureCharacterPoseExposure(int hz,std::string& error,
        const DescriptorPreflight& prepare={}) const;

    // Save or clear data-driven native locomotion pose rates; no change to physics or motion assets.
    std::optional<NativeEditSession> ConfigureCharacterStatePoseExposure(const std::optional<std::array<int,4>>& rates,
        std::string& error,const DescriptorPreflight& prepare={},std::optional<bool> swing_refinement={},
        std::optional<bool> stop_refinement={},std::optional<MoveExposureRefinement> move_refinement={}) const;

    // Adjust the authored idle/base expression strength without touching any other state.
    std::optional<NativeEditSession> ConfigureBaseFacialStrength(float weight,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    // Save native state-specific expressions while preserving base, blink, and every asset binding.
    std::optional<NativeEditSession> ConfigureMotionFacialExpressions(
        const std::array<std::optional<CharacterMotionFacialExpression>,3>& states,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    // Configure distance per visual walk cycle; never change root movement speed.
    std::optional<NativeEditSession> ConfigureWalkCycleDistance(std::optional<float> meters,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    // Save a periodic visual height curve tied to the current Move clip.
    std::optional<NativeEditSession> ConfigureMoveVisualRootYCurve(
        const std::vector<std::array<float,2>>& keys,std::string& error,
        const DescriptorPreflight& prepare={}) const;

    // Author a bounded ordinary-run leg silhouette correction without changing the Move asset.
    std::optional<NativeEditSession> ConfigureMoveVisualSwingArc(
        const std::optional<VisualSwingArcStyle>& style,std::string& error,
        const DescriptorPreflight& prepare={}) const;

    // Save two authored player walk contacts atomically; no inferred stance markers.
    std::optional<NativeEditSession> ConfigureWalkSupport(
        const std::optional<std::array<SupportSkinChain,2>>& support,std::string& error,
        const DescriptorPreflight& prepare={}) const;

    std::optional<NativeEditSession> ConfigureCharacterSpringRoots(std::span<const std::uint32_t> roots,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    std::optional<NativeEditSession> ConfigureClipSmear(const std::optional<NativeClipSmear>& smear,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    std::optional<NativeEditSession> ConfigurePlayerSprint(const std::optional<NativeSprintSettings>& settings,
        std::string& error,const DescriptorPreflight& prepare={}) const;

    struct AssetImportMetadata
    {
        std::string name;
        std::string author;
        std::string source;
        std::string license_id;
        bool commercial_use{};
        bool redistribution{};
        bool derivatives{};
        bool attribution_required{};
    };
    // Copies a raw static GLB and creates a normal Scene Asset manifest, then
    // transactionally binds it with the same validation path as a cooked asset.
    std::optional<NativeEditSession> ImportFirstEnvironment(const std::filesystem::path& glb,
        const AssetImportMetadata& metadata, std::string& error) const;

    // Import an immutable, project-local GLB, then place it in one undoable
    // Recipe edit. Undo removes the instance, not the reusable verified asset.
    bool ImportStaticProp(const std::filesystem::path& glb,const AssetImportMetadata& metadata,
        const std::array<float,3>& position,std::string& error);

    // Copies the first embedded rig from a raw GLB or VRM into the project as
    // an ordinary CharacterAsset and places it as a scene actor.
    std::optional<NativeEditSession> ImportFirstCharacter(const std::filesystem::path& glb_or_vrm,
        const AssetImportMetadata& metadata,const std::array<float,3>& position,
        std::string& error,const DescriptorPreflight& prepare={}) const;
    static bool AcceptsRawAssetFile(const std::filesystem::path& path,bool character);

    // A detached session may be edited in memory, but has no save target.
    // Optional prepublication review callback runs only for a candidate
    // containing audio, under the cooperating Recipe writer slot. The final
    // dependency recheck follows it. Ordinary callers need no callback.
    bool Save(std::string& error,const std::function<void()>& before_audio_publish={});
    bool IsDirty() const;
    bool HasSource() const { return source_.has_value(); }
    std::filesystem::path ProjectFile() const { return source_ ? source_->project_path : std::filesystem::path{}; }
    std::filesystem::path ProjectFolder() const
    {
        return source_ ? source_->project_path.parent_path() : std::filesystem::path{};
    }
    bool CanReload() const { return HasSource() && !IsDirty(); }
    struct ExportRevision
    {
        std::filesystem::path project;
        std::string project_sha256, recipe_sha256;
    };
    bool CanExport() const { return HasSource() && !IsDirty() && !project_.empty_scene; }
    std::optional<ExportRevision> SavedExportRevision() const;
    std::optional<NativeEditSession> ReadReload(std::string& error) const;
    // Fork the clean, opened, fully local bound dependency revision into a
    // fresh sibling directory. No unbound library/catalog or shipping export.
    // Never modifies the source; the returned independently reopened session
    // has its own save target and fresh edit history.
    // If validation fails after publication, retain the visible destination
    // and report failure without returning an editable session.
    std::optional<NativeEditSession> ForkSavedProjectRevision(
        const std::filesystem::path& new_directory,std::string& error) const;
    // Separate explicit fork of the saved bound revision and its single
    // reviewed direct hair catalog. Requires the exact typed prior review;
    // all inactive member dependencies are independently revalidated.
    std::optional<NativeEditSession> ForkSavedProjectRevisionWithReviewedHairCatalog(
        const std::filesystem::path& new_directory,const SavedHairCatalogReview& reviewed,
        std::string& error) const;

    // Explicit saved V1 -> unreviewed bounded V2 candidate. Does not Open,
    // activate, sign, auto-assign a reviewed digest, or alter this edit session.
    // Optional V2 build only; default builds return a specific refusal.
    std::optional<NativeBoundedActorDraft> CreateBoundedActorProjectDraft(
        const std::filesystem::path& new_directory,
        const std::vector<NativeBoundedActorDraftPeer>& peers,std::string& error) const;

    const NativeProject& Project() const { return project_; }
    std::optional<std::size_t> SelectedStep() const { return selected_; }

    bool SelectStep(std::size_t step);
    // Session preview, copied into Play, not a mutation of the authored Project default.
    bool PreviewFidelity(std::size_t preset);
    const NativeFidelityProfile* SavedFidelity() const;
    bool CanSaveFidelityDefault() const;
    // Persist just the selected preset ID in the Project descriptor. Recipe
    // edits, transient previews, selection, and undo history are not included.
    bool SaveFidelityDefault(std::string& error);
    bool PreviewActorOutline(const ActorOutlineStyle& style);
    void ResetActorOutlinePreview() { actor_outline_preview_.reset(); }
    const ActorOutlineStyle* ActorOutlinePreview() const
    {
        return actor_outline_preview_ ? &*actor_outline_preview_ : nullptr;
    }
    bool PreviewPresentationMood(std::string_view id);
    const std::string& PresentationMoodPreview() const { return presentation_mood_preview_; }
    bool PreviewSceneKeyLight(const std::array<float,3>& direction);
    const std::optional<std::array<float,3>>& SceneKeyLightPreview() const { return scene_light_preview_; }
    void ResetSceneKeyLightPreview() { scene_light_preview_.reset(); }
    bool CanApplySceneKeyLightPreview() const;
    bool ApplySceneKeyLightPreview();
    bool ClearSceneKeyLightOverride();
    // Recipe-wide world-space secondary wind; not a Fidelity/light parameter.
    bool PreviewSceneWind(const std::array<float,3>& wind);
    const auto& SceneWindPreview() const {return scene_wind_preview_;}
    void ResetSceneWindPreview() {scene_wind_preview_.reset();}
    bool SetSceneWind(std::optional<std::array<float,3>> wind);
    bool PreviewSceneShadowStyle(const NativeSceneShadowStyle& style);
    const auto& SceneShadowPreview() const { return scene_shadow_preview_; }
    void ResetSceneShadowPreview() { scene_shadow_preview_.reset(); }
    bool CanApplySceneShadowPreview() const;
    bool ApplySceneShadowPreview();
    bool ClearSceneShadowOverride();
    bool CanApplyActorKeyLightPreview() const;
    bool ApplyActorKeyLightPreview();
    bool PreviewActorKeyLight(const std::array<float,3>& direction,std::optional<ActorKeySpace> space=std::nullopt);
    void ResetActorKeyLightPreview() { actor_light_preview_.reset(); actor_key_space_preview_.reset(); }
    const std::optional<std::array<float,3>>& ActorKeyLightPreview() const { return actor_light_preview_; }
    std::optional<ActorKeySpace> ActorKeySpacePreview() const { return actor_key_space_preview_; }
    std::optional<NativeFaceKey> EffectiveFaceKey() const;
    const std::optional<NativeFaceKey>& FaceKeyPreview() const {return face_key_preview_;}
    void ResetFaceKeyPreview() {face_key_preview_.reset();}
    bool PreviewFaceKey(const NativeFaceKey& key);
    bool CanApplyFaceKeyPreview() const;
    bool ApplyFaceKeyPreview();
    bool HasFaceKeyOverride() const;
    bool ClearFaceKeyOverride();

    // Exact technical review of a Project-local cooked SceneAsset. This is
    // an ordinary Recipe draft edit, not new signing or artwork approval.
    struct StaticAssetRevision {
        std::filesystem::path manifest;
        std::string manifest_sha256,runtime_sha256;
        bool operator==(const StaticAssetRevision&) const = default;
    };
    std::optional<StaticAssetRevision> ReviewStaticAssetRevision(const std::filesystem::path& manifest,std::string& error) const;
    std::optional<StaticAssetRevision> CurrentStaticAssetRevision(std::string_view id,std::string& error) const;
    bool ReplaceReviewedStaticAsset(std::string_view id,const StaticAssetRevision& current,const StaticAssetRevision& reviewed,std::string& error);
    bool PlaceStaticInstance(const std::filesystem::path& manifest,const std::array<float,3>& position,
        std::string& error);
    // Duplicate the authored instance, not an uncommitted Inspector draft.
    std::optional<std::string> DuplicateStaticInstance(std::string_view id,std::string& error);
    // One atomic Recipe draft: copy 2..8 committed ordinary props in Recipe
    // order, using existing assets and explicit world-space translation.
    // Requires a saved local source seal; expected revision guards stale UI.
    std::optional<std::vector<std::string>> DuplicateStaticPropGroup(std::span<const std::string> ids,
        const std::array<float,3>& translation,std::size_t expected_geometry_revision,std::string& error,
        const DescriptorPreflight& prepare={});

    // Unsigned editor-only reusable local layout. The record carries only
    // relative transforms and exact asset pins, never source paths or payloads.
    class StaticPropLayout {
    public:
        struct AssetSlot {
            std::string asset_id,manifest_sha256,runtime_sha256;
            std::uintmax_t manifest_bytes{},runtime_bytes{};
            bool operator==(const AssetSlot&)const=default;
        };
        struct Row {
            std::size_t slot{};
            std::array<float,3> offset{};
            float yaw{},scale{1.F};
            std::optional<std::array<float,3>> color;
            bool mesh_collision=true,casts_scene_shadow=true;
        };
        const auto& Slots()const{return slots_;}
        const auto& Rows()const{return rows_;}
        const auto& Path()const{return path_;}
        const auto& Sha256()const{return sha_;}
    private:
        friend class NativeEditSession;
        StaticPropLayout()=default;
        std::vector<AssetSlot> slots_;
        std::vector<Row> rows_;
        std::filesystem::path path_;
        std::string sha_;
    };
    struct StaticPropLayoutMapping {
        std::size_t slot{};
        std::filesystem::path manifest; // already installed target-local asset
    };
    std::optional<std::string> SaveStaticPropLayout(std::span<const std::string> ids,
        std::size_t expected_geometry_revision,const std::filesystem::path& destination,std::string& error)const;
    static std::optional<StaticPropLayout> OpenStaticPropLayout(const std::filesystem::path& path,
        std::string_view expected_sha,std::string& error);
    std::optional<std::vector<std::string>> PlaceStaticPropLayout(const StaticPropLayout& layout,
        std::span<const StaticPropLayoutMapping> mapping,const std::array<float,3>& anchor,
        std::size_t expected_geometry_revision,std::string& error,const DescriptorPreflight& prepare={});

    bool MoveStaticInstance(std::string_view id,const std::array<float,3>& position,std::string& error);
    bool TransformStaticInstance(std::string_view id,const std::array<float,3>& position,
        float yaw_degrees,float uniform_scale,std::string& error);
    bool SetStaticInstanceMeshCollision(std::string_view id,bool enabled,std::string& error);
    bool SetStaticInstanceCollision(std::string_view id,bool enabled,std::optional<StaticCollisionBox> box,
        std::string& error);
    bool SetStaticInstanceBaseColor(std::string_view id,std::optional<std::array<float,3>> linear_rgb,
        std::string& error);
    bool SetStaticInstanceSceneShadowCasting(std::string_view id,bool enabled,std::string& error);
    bool RemoveStaticInstance(std::string_view id,std::string& error);
    std::size_t GeometryRevision() const { return geometry_revision_; }
    bool SetPlayerSpawnFacing(std::optional<float> degrees);
    bool SetFollowCamera(std::optional<FollowCameraSettings> settings);
    bool SetPlayerSpawn(const std::array<float,3>& position);
    bool MoveSelected(const std::array<float, 3>& position);
    bool AddDoor(const std::array<float, 3>& position);
    bool SetSelectedDoorInstanceId(std::string id,std::string& error);
    struct DoorAudioBinding {
        std::string manifest,sha256;
        bool operator==(const DoorAudioBinding&) const = default;
    };
    std::optional<DoorAudioBinding> SelectedDoorAudioBinding() const;
    // Explicit local asset bind or clear. No import, playback or disk write.
    bool SetSelectedDoorAudio(std::optional<std::string> manifest,std::string& error);
    // Explicit signed package installation adopts an immutable lock revision;
    // instance edits below are ordinary unsaved Recipe history commands.
    std::optional<NativeEditSession> InstallTriggerZoneBrick(std::string& error,
        const DescriptorPreflight& prepare={}) const;
    bool AddTriggerZone(const NativeTriggerZone& zone,const std::array<float,3>& position,std::string& error);
    bool ConfigureSelectedTriggerZone(const NativeTriggerZone& zone,const std::array<float,3>& position,std::string& error);
    bool RemoveSelectedTriggerZone(std::string& error);
    bool DuplicateSelectedDoor(const std::array<float, 3>& position);
    bool CanRemoveSelectedDoor() const;
    bool RemoveSelectedDoor();
    bool Undo(std::string* error = nullptr,const DescriptorPreflight& group_prepare={});
    bool Redo(std::string* error = nullptr,const DescriptorPreflight& group_prepare={});
    bool NextUndoIsStaticPropGroup()const;
    bool NextRedoIsStaticPropGroup()const;
    NativeProject CreatePlayProject() const;

private:
    std::optional<NativeEditSession> ImportFirstAsset(const std::filesystem::path& source,
        const AssetImportMetadata& metadata,std::optional<std::array<float,3>> character_position,
        std::string& error,const DescriptorPreflight& prepare) const;

    std::optional<std::filesystem::path> CookOriginalCharacterMode(std::string& error,bool animated_eyelids) const;
    std::optional<NativeEditSession> ConfigureOriginalCatalogMember(std::string_view id,std::optional<std::string_view> family,
        std::string& error,const DescriptorPreflight& prepare,std::optional<std::string_view> height={}) const;
    enum class MaterialRevisionKind { FaceRoles, OutlineWeights, CorrectivePitch, CameraMorph, BaseColor, HairStyle, GarmentSolver, FacePaintedShadow, ArtistRegion, RampNormalGuide, ReviewedFaceField, EyeOverlayOrder };
    std::optional<NativeEditSession> WriteCharacterMaterialRevision(MaterialRevisionKind kind,
        const std::vector<std::string>& primary,const std::vector<std::string>& secondary,
        std::string& error,const DescriptorPreflight& prepare,
        std::optional<CharacterCorrectionPitch> pitch=std::nullopt,
        const std::vector<CameraMorphSetting>& morphs={},
        std::optional<std::array<float,3>> rgb=std::nullopt,
        std::optional<HairBandStyle> hair=std::nullopt,
        std::optional<bool> physical_garment=std::nullopt,
        std::optional<float> max_garment_excursion=std::nullopt,
        const std::optional<std::vector<std::string>>& waist_nodes=std::nullopt,
        const std::optional<std::string>& authored_cage_json=std::nullopt,
        std::optional<JoltFabricMaterial> fabric=std::nullopt,
        std::optional<CharacterFacePaintedShadow> face_paint=std::nullopt,
        std::optional<RampNormalGuideSetting> ramp_guide=std::nullopt,
        const EyeOverlayDraft* eye_overlay=nullptr) const;
    std::optional<NativeEditSession> PublishVerifiedDescriptor(const std::string& proposed,
        std::string& error,const DescriptorPreflight& prepare={}) const;
    // Editor-only exact dependency closure from actual Open and the
    // replacement's proposed decoder. Never persisted or part of runtime schema.
    using OpenedRevisionSeal=std::map<std::string,std::pair<std::string,std::uintmax_t>>;
    std::optional<NativeEditSession> ForkSavedProjectRevisionImpl(
        const std::filesystem::path& new_directory,const SavedHairCatalogReview* reviewed,
        std::string& error) const;
    std::optional<std::vector<HairCatalogReviewedMember>> CaptureReviewedHairCatalogMembers(
        NativeProjectFileAccess& gate,std::string& error) const;
    static std::optional<NativeProject> LoadOpenedProjectForRevision(const char* path,std::string& error,
        NativeProjectSource& source,std::optional<OpenedRevisionSeal>& seal);
    std::optional<NativeEditSession> PublishVerifiedDescriptor(const std::string& proposed,
        std::string& error,const DescriptorPreflight& prepare,NativeProjectFileAccess* gate,
        const std::function<bool(std::string&)>& before_publish,OpenedRevisionSeal* prepared_seal=nullptr,
        const EnvironmentRevision* reviewed_environment=nullptr) const;
    void RequireEnvironmentRevisionReady() const;
    void RequireSceneMotionRevisionReady() const;

    // Editor-only reviewed descriptor transaction: compare actual opened
    // and proposed consumed dependencies, permit only explicit added/removed
    // paths, then re-check both while the publication write slots are held.
    std::optional<NativeEditSession> PublishReviewedDependencyDescriptor(const std::string& proposed,
        std::string& error,const DescriptorPreflight& prepare,
        const std::vector<std::filesystem::path>& allowed_removed,
        const std::vector<std::filesystem::path>& allowed_added) const;

    struct Move
    {
        std::size_t step;
        std::array<float, 3> before;
        std::array<float, 3> after;
    };

    struct StepTemplate
    {
        std::string json;
        std::array<float,3> authored_position;
        bool force_position{};
        std::string enter_door, leave_door;
        bool operator==(const StepTemplate&) const = default;
    };

    struct Append
    {
        ProjectBrick brick;
        StepTemplate original_step;
        std::size_t step;
        std::optional<std::size_t> previous_selection;
    };
    bool AppendBrick(ProjectBrick brick, StepTemplate authored);
    struct Remove
    {
        ProjectBrick brick;
        StepTemplate original_step;
        std::size_t step;
    };
    struct BrickEdit
    {
        std::size_t step;
        ProjectBrick before,after;
        StepTemplate before_template,after_template;
    };
    std::optional<NativeProject> ValidateBrickSteps(
        const std::vector<StepTemplate>& templates,const std::vector<std::array<float,3>>& positions,
        std::string& error) const;
    using LightDirection = std::optional<std::array<float,3>>;
    struct ActorLight
    {
        std::size_t preset;
        LightDirection before_effective;
        ActorKeySpace before_space;
        std::optional<NativeActorKeyOverride> before_override;
        NativeActorKeyOverride after;
    };
    void SetActorLight(std::size_t preset,LightDirection effective,ActorKeySpace space,
        std::optional<NativeActorKeyOverride> override);
    struct FaceKeyEdit
    {
        std::size_t preset;
        std::string mood;
        std::optional<NativeFaceKey> before,after;
    };
    bool CommitFaceKey(std::optional<NativeFaceKey> key);
    void SetFaceKeyOverride(std::size_t preset,std::string_view mood,std::optional<NativeFaceKey> key);
    struct SceneLight
    {
        std::size_t preset;
        LightDirection before,after;
    };
    bool CommitSceneLight(LightDirection direction);
    void SetSceneLight(std::size_t preset,LightDirection direction);
    using ShadowStyle = std::optional<NativeSceneShadowStyle>;
    struct SceneWindEdit {std::optional<std::array<float,3>> before,after;};
    struct SceneShadowEdit
    {
        std::size_t preset;
        ShadowStyle before,after;
    };
    bool CommitSceneShadow(ShadowStyle style);
    void SetSceneShadow(std::size_t preset,ShadowStyle style);
    struct StaticEdit
    {
        std::size_t index;
        std::optional<NativeStaticInstance> before,after;
        std::optional<std::pair<StaticAssetRevision,StaticAssetRevision>> reviewed_revision;
    };
    struct ResolvedStaticLayoutAsset {
        StaticPropLayout::AssetSlot slot;
        StaticAssetRevision revision;
        OpenedRevisionSeal dependencies;
    };
    std::optional<ResolvedStaticLayoutAsset> ResolveStaticLayoutAsset(const std::filesystem::path&,std::string& error)const;
    void RequireStaticPropLayoutReady()const;
    static std::string EncodeStaticPropLayout(const StaticPropLayout&);
    std::optional<std::string> PublishStaticPropLayout(const StaticPropLayout&,const std::filesystem::path&,std::string& error)const;
    struct StaticLayoutPlacement {
        std::vector<NativeStaticInstance> relative_rows;
        OpenedRevisionSeal mapped_dependencies;
    };
    struct StaticGroupEdit
    {
        std::vector<NativeStaticInstance> before,after;
        std::vector<StaticAssetRevision> asset_pins;
        std::vector<std::size_t> source_indices;
        std::array<float,3> translation;
        std::optional<StaticLayoutPlacement> layout; // Explicit different closure contract.
    };
    bool HasReviewedStaticHistory() const;
    void VerifySavedStaticReviewSeal() const;
    void VerifyReviewedStaticRevision(const StaticAssetRevision& revision) const;
    void VerifyReviewedStaticHistory() const;
    void VerifyPreparedStaticRecipeSeal(const OpenedRevisionSeal& prepared) const;
    std::optional<NativeProject> ValidateReviewedStaticRecipe(const std::string& recipe,std::string& error,OpenedRevisionSeal& prepared,bool bounded=false) const;
    struct SpawnEdit
    {
        std::optional<std::array<float,3>> before;
        std::array<float,3> after;
    };
    struct SpawnFacingEdit { std::optional<float> before,after; };
    struct FollowCameraEdit { std::optional<FollowCameraSettings> before,after; };
    using Change = std::variant<Move,Append,Remove,BrickEdit,ActorLight,FaceKeyEdit,SceneLight,SceneShadowEdit,SceneWindEdit,StaticEdit,StaticGroupEdit,SpawnEdit,FollowCameraEdit,SpawnFacingEdit>;
    bool RecordStaticEdit(StaticEdit change,std::string& error);
    bool ApplyStaticEdit(const StaticEdit& change,bool backwards,std::string& error);
    bool ApplyStaticGroupEdit(const StaticGroupEdit& change,bool backwards,std::string& error,bool initial=false,
        const DescriptorPreflight& prepare={},const StaticPropLayout* marker=nullptr);
    std::optional<NativeProject> ValidateStaticPlacement(
        const std::vector<NativeStaticInstance>& instances,std::string& error) const;
    void EraseBrickStep(std::size_t step);
    bool CaptureStepTemplates(std::string& error);
    bool CanCopyStepTemplate(std::size_t step) const;

    NativeProject project_;
    std::optional<std::size_t> saved_fidelity_;
    std::optional<ActorOutlineStyle> actor_outline_preview_;
    std::string presentation_mood_preview_;
    std::optional<std::array<float,3>> actor_light_preview_,scene_light_preview_;
    std::optional<ActorKeySpace> actor_key_space_preview_;
    std::optional<NativeFaceKey> face_key_preview_;
    ShadowStyle scene_shadow_preview_;
    std::optional<std::array<float,3>> scene_wind_preview_;
    std::optional<NativeProjectSource> source_;
    std::vector<std::array<float, 3>> persisted_positions_;
    std::optional<std::size_t> selected_;
    std::vector<StepTemplate> step_templates_;
    std::vector<StepTemplate> persisted_templates_;
    decltype(NativeProject::actor_key_light_overrides) persisted_actor_lights_;
    decltype(NativeProject::face_key_overrides) persisted_face_keys_;
    decltype(NativeProject::scene_key_light_overrides) persisted_scene_lights_;
    decltype(NativeProject::scene_shadow_overrides) persisted_scene_shadows_;
    decltype(NativeProject::scene_wind_acceleration) persisted_scene_wind_;
    std::vector<NativeStaticInstance> persisted_static_instances_;
    std::optional<std::array<float,3>> persisted_player_spawn_;
    std::optional<FollowCameraSettings> persisted_follow_camera_;
    std::optional<float> persisted_spawn_facing_;
    std::size_t geometry_revision_{};
    std::vector<Change> undo_;
    std::vector<Change> redo_;
    std::optional<OpenedRevisionSeal> opened_revision_seal_;
};
