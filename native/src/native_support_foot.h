#pragma once

#include <array>
#include <optional>

using SupportPoint = std::array<float, 3>;

struct SupportLeg
{
    SupportPoint hip, knee, ankle;
};

// Clip-authored normalized phase, half-open [begin,end); may cross phase zero.
// Fade applies in phase space, not wall-clock time or toe-height thresholds.
struct SupportWindow
{
    float begin, end, fade;
    bool operator==(const SupportWindow&) const = default;
};

// Solve an explicit position against the current leg without altering its lengths.
std::optional<SupportLeg> SolveSupportLeg(const SupportLeg& animated, SupportPoint desired, float max_displacement_m);

struct SupportFootReference
{
    SupportPoint ankle; // Current calibrated ankle, in world space.
    float max_rebase_m; // Bounded by travel since the most recent base publication.
};

class NativeSupportFoot
{
public:
    // Pass the phase of the sampled animation and reject ungrounded, blended or
    // unsupported states at the caller. Contacts are visual only: no root write.
    std::optional<SupportLeg> Step(const SupportLeg& animated, float phase, SupportWindow window,
        float max_correction_m, bool eligible, bool discontinuity = false,
        std::optional<SupportFootReference> reference = std::nullopt);
    // Reviewed rolling pivot path: world-space contact offsets and only the
    // old→new pivot difference measured at the same pose. Does not change
    // the legacy ankle path or permit vertical root/anchor edits.
    std::optional<SupportLeg> StepContactPivot(const SupportLeg& animated,float phase,SupportWindow window,
        float max_correction_m,bool eligible,bool discontinuity,SupportPoint displayed_offset,
        SupportPoint reference_offset,SupportPoint pivot_migration,
        std::optional<SupportFootReference> reference=std::nullopt);
    void Reset() { anchor_.reset(); previous_progress_.reset(); pivot_anchor_.reset(); pivot_progress_.reset(); }

private:
    std::optional<SupportPoint> anchor_;
    std::optional<float> previous_progress_;
    std::optional<SupportPoint> pivot_anchor_;
    std::optional<float> pivot_progress_;
};
