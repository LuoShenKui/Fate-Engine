#pragma once

#include "native_skinned_character.h"
#include "native_support_foot.h"
#include "native_support_contact_pivot.h"
#include <functional>

struct SupportSkinChain
{
    std::array<std::uint32_t,3> nodes; // Direct thigh, shin, ankle.
    SupportWindow window;
    float max_correction_m;
    // Optional actual mesh contact point in ankle-local meters; zero retains legacy ankle bridging.
    SupportPoint contact_offset_m{};
    // Optional constrained bend-plane repair before retreating a planted sole.
    float max_knee_swivel_degrees=0.F;
    // Retry the same spring tick on a newly exposed corrected pose only.
    // Held spring frames remain immutable.
    bool reproject_springs_on_publication=false;
    // Maximum horizontal contact travel per second while fully planted. Legacy default.
    float max_planted_slip_mps=.24F;
    // Separate ongoing-support edge budget. The default preserves the
    // legacy held bridge; it never constrains a released swing or new contact.
    float max_support_edge_slip_mps=3.6F;
    std::optional<ReviewedSupportContactPivot> contact_pivot;
    bool operator==(const SupportSkinChain&) const = default;
};

struct SupportSolveTrace
{
    bool bridge_requested=false, bridge_solved=false, collision_rejected=false;
    unsigned retreat_steps=0;
    float swivel_degrees=0.F;
};

struct HeldSupportTiming
{
    float display_delta_seconds;
    bool published;
};

// Optional signed surface feedback, used only by explicitly authored routed
// characters. The callback samples a real skinned contact marker in world
// space. A tiny lift retry is bounded and must also satisfy accepts_pose.
struct SupportSurfaceFeedback
{
    std::function<std::optional<SupportPoint>(std::span<const CharacterMatrix>,std::uint32_t)> contact;
    float max_lift_m=.003F;
};

// Model-space skeleton input, world-space anchor. The actor root is read-only.
class NativeSupportSkin
{
public:
    bool Bind(std::span<const std::optional<std::uint32_t>> parents, SupportSkinChain chain,
        std::span<const std::uint32_t> protected_roots={});
    // Applies a complete correction or leaves the pose byte-identical.
    bool Apply(std::span<CharacterMatrix> pose, SupportPoint origin, float yaw,
        float phase, bool eligible, bool discontinuity = false,
        std::span<const CharacterMatrix> reference = {}, float max_rebase_m = 0.F,
        std::optional<HeldSupportTiming> timing = std::nullopt,
        const std::function<bool(std::span<const CharacterMatrix>)>& accepts_pose={},
        const SupportSurfaceFeedback* surface=nullptr,std::optional<float> exposed_phase=std::nullopt);
    void Reset() { foot_.Reset(); last_shown_contact_.reset(); last_pivot_.reset(); last_pivot_progress_.reset(); grace_seconds_=0; in_release_=false; }
    bool InRelease() const { return in_release_; }
    const SupportSolveTrace& LastSolve() const { return last_solve_; }
    static bool Disjoint(const NativeSupportSkin& first, const NativeSupportSkin& second);
private:
    SupportSkinChain chain_{};
    std::vector<unsigned char> roles_;
    std::vector<CharacterMatrix> pending_;
    NativeSupportFoot foot_;
    std::optional<SupportPoint> last_shown_contact_;
    std::optional<SupportPoint> last_pivot_;
    std::optional<float> last_pivot_progress_;
    float grace_seconds_=0;
    bool in_release_=false;
    SupportSolveTrace last_solve_{};
};
