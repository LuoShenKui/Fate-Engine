#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <optional>
#include <vector>

namespace fate::npr {
using ContactVec3 = std::array<float,3>;
using ContactUv = std::array<float,2>;
struct GarmentContactAxis { ContactVec3 start,end; };
struct GarmentContactMask
{
    std::span<const std::uint8_t> alpha;
    std::uint32_t width{},height{};
    std::uint8_t cutoff=128;
};
struct GarmentContactSettings
{
    float waist_height{}, waist_taper{};
    float step_metres=.003F, max_displacement=.06F;
    unsigned max_iterations=30;
};
struct GarmentContactResult
{
    std::size_t initial_pairs{}, remaining_pairs{}, moved_vertices{};
    unsigned iterations{};
    float max_displacement{};
};
// Bounded presentation-only garment correction on the actual submitted pose.
// Source positions/indices/skin matrices are immutable. Body and garment
// index sets must be disjoint; shared UV seams move together. The alpha mask
// is the original body cutout, sampled at the contact UV.
// Failure leaves the caller's positions intact. A residual is explicitly
// reported, not silently treated as a successful collision-free solve.
std::optional<GarmentContactResult> ResolveGarmentContacts(
    std::span<ContactVec3> posed, std::span<const ContactVec3> rest,
    std::span<const ContactUv> uv, std::span<const std::uint32_t> body,
    std::span<const std::uint32_t> garment, const GarmentContactMask& mask,
    const ContactVec3& bind_pelvis, const std::array<ContactVec3,3>& posed_pelvis_axes,
    std::span<const GarmentContactAxis> thighs, GarmentContactSettings settings,
    std::span<const ContactVec3> held_seed = {});

// Read-only intersection audit on final submitted geometry. Uses the same
// body cutout and triangle contact predicate as the correction solver, but
// neither resolves nor moves geometry. Does not certify volume containment.
std::optional<std::size_t> MeasureGarmentSurfaceContacts(
    std::span<const ContactVec3> posed,std::span<const ContactUv> uv,
    std::span<const std::uint32_t> body,std::span<const std::uint32_t> garment,
    const GarmentContactMask& mask);

struct GarmentHemArtResult
{
    std::size_t moved_vertices{};
    bool fallback{};
    float max_art_displacement{},accepted_fraction{};
};
// Optional ordinary-move art correction, after the contact solve. At a new
// exposure select a bounded downward silhouette correction with exact body
// clearance. A held exposure reuses the exact accepted deltas, or safely falls
// back to the collision-corrected input if the support pose invalidates it.
std::optional<GarmentHemArtResult> ResolveGarmentHemArt(
    std::span<ContactVec3> posed, std::span<const ContactVec3> raw_pose,
    std::span<const ContactVec3> rest, std::span<const ContactUv> uv,
    std::span<const std::uint32_t> body, std::span<const std::uint32_t> garment,
    const GarmentContactMask& mask, const ContactVec3& bind_pelvis,
    const ContactVec3& posed_pelvis, const std::array<ContactVec3,3>& axes,
    std::span<const GarmentContactAxis> thighs, GarmentContactSettings settings,
    float max_drop, bool preserve_exposure, std::vector<ContactVec3>& accepted_delta);
}
