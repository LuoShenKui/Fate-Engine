#pragma once
#include "native_reviewed_inspection_binding.h"
#include "player_camera.h"
#include <array>
#include <optional>
#include <string>
#include <string_view>

// Evidence reduction only. No runtime/render authorization, signed export,
// or assertion that caller-reported measurements came from a GPU. The actual
// host must populate these metrics from its checked same-frame readbacks,
// independent controls, and real fit/replay comparisons, never log strings.
// Synthetic CPU tests exercise numerical rejection, not source admission.
namespace fate::npr::reviewed_classic {
inline constexpr std::string_view project_sha="2a2285393068af4fad3598dd5f6b8ab0b56799140d69b575b197a32c917ac77f";
inline constexpr std::array<std::string_view,3> roles{"alpha","beta","primary"};
inline constexpr std::array<std::string_view,4> moods{"sunny-afternoon","sunset-backlight","oppressive-overcast","extreme-dramatic"};
inline constexpr unsigned width=768,height=432;
inline constexpr std::size_t logical_pixels=std::size_t(width)*height,raw_pixels=logical_pixels*4;

enum class Visibility { DirectVisible, ProvedStaticMasked, Unknown };
struct MaskRole {
    std::size_t restored{},marginal{},not_already_shaded{},original_changed{},alpha_mismatch{};
};
struct MaskChecks {
    // Measured by existing seven original/alternate/replayed world/solo/cast
    // controls. Numeric completeness is required, not a "proof passed" flag.
    std::size_t named_ranges{},eligible_bounds_compared{},eligible_bounds_mismatch{};
    std::size_t compared_fits{},fit_mismatch{},replay_fits{},replay_fit_mismatch{};
    std::size_t replay_images{},replay_pixels{},replay_pixel_mismatch{};
    std::size_t common_receiver_pixels{},receiver_alpha_mismatch{};
    std::array<MaskRole,3> role{};
    // Actual non-missing role remains independently positive after intervention.
    std::array<std::size_t,3> original_positive{},original_marginal{};
    std::array<std::size_t,3> alternate_positive{},alternate_marginal{};
};
struct RoleObservation {
    std::size_t visible{},positive{},marginal{},core{},same{};
};
Visibility ClassifyRole(std::string_view mood,std::string_view role,
    const RoleObservation&,const MaskChecks* mask=nullptr);
// Numerical/semantic shape check only, not verified-world authority.
bool KnownB4DoorRows(const NativeDoorTriggerWorldTable&);

struct Capture {
    NativeReviewedInspectionBinding::Prepared prepared;
    CameraPlacement camera{};
    std::uint32_t frame{};
    std::uint64_t revision{};
    unsigned logical_width{},logical_height{},raster_width{},raster_height{};
    std::size_t compared_logical_pixels{},compared_raw_pixels{},mixed{},nonuniform{};
    unsigned max_resolve_error{};
    // Actual physical evidence counts from owned receipt, not merely CPU pose.
    std::array<std::size_t,3> final_garment_vertices{},signed_pairs{},full_body_pairs{};
    std::array<std::size_t,6> peer_body_triangles{},peer_pairs{};
    // IDs are value-only map identities captured in the actual receipt.
    std::uint16_t static_map{};
    std::array<std::uint16_t,3> caster_map{};
    std::uint64_t static_builds{};
    std::array<std::uint64_t,3> caster_builds{};
};
struct CastFrame {
    Capture capture;
    std::size_t outside{},union_mismatch{},alpha_mismatch{};
    std::array<RoleObservation,3> role{}; // immutable actor table order
    std::optional<MaskChecks> mask;
};
struct MoodTransition {
    Capture actor_only,scene_only,reset_from_paired,reset_from_scene;
    std::size_t compared_reset_pixels{},reset_paired_mismatch{},reset_scene_mismatch{};
    std::size_t outside{},world_delta{},actor_only_world_mismatch{},paired_world_mismatch{};
    std::array<std::size_t,3> core{},scene_same{},paired_same{},actor_delta{};
};
struct SmokeEvidence {
    // Actual shared Player fixed-step loop, not event strings or synthetic
    // snapshots. Retain the six authoritative per-tick Door outcomes.
    std::array<std::shared_ptr<const NativeCpuScenePresentation>,6> door_events;
    std::shared_ptr<const NativeCpuScenePresentation> paused_before,paused_after,final;
    std::array<Capture,4> readbacks; // first, moved, opened, resized actual logical fronts
    std::size_t committed_frames{},resized_frames{},moved_rgb_pixels{};
};
struct Observation {
    SmokeEvidence smoke;
    CastFrame base_closed,base_open;
    Capture mood_base;
    std::size_t compared_recreated_base_pixels{},recreated_base_mismatch{};
    std::array<CastFrame,4> paired{};
    std::array<MoodTransition,4> transitions{};
    std::size_t caster_cache_hits{},caster_cache_writes{};
    std::size_t moved_door_world_pixels{};
};
class Receipt final {
public:
    // Explicitly separate historical strict direct visibility from the narrow
    // causal rendering result. No method grants product/render admission.
    bool StrictDirectVisibility()const{return strict_direct_;}
    bool CausalRenderCorrectness()const{return causal_;}
    const std::array<Visibility,18>& Roles()const{return roles_;}
    const NativeReviewedInspectionBinding::Prepared& Closed()const{return closed_;}
    const NativeReviewedInspectionBinding::Prepared& Open()const{return open_;}
    const std::string& ProjectSha()const{return project_sha_;}
    const std::string& RecipeSha()const{return recipe_sha_;}
    const std::string& SceneRuntimeSha()const{return runtime_sha_;}
    const std::string& PresetSha()const{return preset_sha_;}
    const std::string& RampSha()const{return ramp_sha_;}
    // Nullopt for incomplete/foreign evidence or failed non-visibility gates.
    // An unexplained role yields a receipt with causal=false, never a pass.
    static std::optional<Receipt> Evaluate(const Observation&,std::string& error);
private:
    Receipt()=default;
    bool strict_direct_{},causal_{};
    std::array<Visibility,18> roles_{};
    NativeReviewedInspectionBinding::Prepared closed_,open_;
    std::string project_sha_,recipe_sha_,runtime_sha_,preset_sha_,ramp_sha_;
};
}
