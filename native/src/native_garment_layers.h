#pragma once
#include "native_garment_contacts.h"
#include <array>
#include <optional>
#include <span>
#include <string_view>

namespace fate::npr {
// The signed presented-pose shell needs a physical exposure. The explicit
// Plain debug comparison intentionally submits unsimulated ordinary skin.
// No layer solve is attempted in that scope; missing simulation in authored
// mode still follows its original guard path and is never silently accepted.
constexpr bool ResolveSignedUnderLayerForExposure(bool follows_presented_pose,
    bool simulated,bool plain_geometry)
{
    return !(follows_presented_pose && !simulated && plain_geometry);
}
struct UnderGarmentLayerSettings {
    float rest_min_height=.95F, clearance=.004F, max_inward=.04F, transition_metres=.05F, max_gradient=.25F, max_outward=0.F;
};
struct UnderGarmentLayerResult {
    std::size_t vertices{},covered_triangles{},moved{},missing{},upper_pairs_before{},upper_pairs_after{},body_pairs_before{},body_pairs_after{};
    float max_inward{},max_edge_strain_before{},max_edge_strain_after{};
    std::size_t flipped{},area_outside{},smoothing_limited{},body_repair_initial{},body_repair_remaining{};
    bool accepted=false;
    std::size_t outer_moved{},outer_body_before{},outer_body_after{},outer_flipped{},outer_area_outside{};
    float max_outward{},outer_edge_after{};
};
struct UnderLayerBodyRepair {
    ContactVec3 bind_pelvis;
    std::array<GarmentContactAxis,2> thighs;
    GarmentContactSettings settings;
};
bool ValidUnderGarmentLayerSettings(UnderGarmentLayerSettings s);
struct SmoothBodyCorrectionResult {
    bool accepted=false;
    float edge_before{},edge_after{};
    std::size_t body_pairs{};
};
// Smooth the original presentation contact solver's displacements over the
// signed inner mesh. Preserve each required outward half-space, signed
// waist limits and actual body triangle clearance. Physical cloth untouched.
std::optional<SmoothBodyCorrectionResult> SmoothUnderLayerBodyCorrection(
    std::span<ContactVec3> corrected,std::span<const ContactVec3> raw,
    std::span<const ContactVec3> rest,std::span<const ContactUv> uv,
    std::span<const std::uint32_t> body,std::span<const std::uint32_t> inner,
    const GarmentContactMask& mask,GarmentContactSettings body_settings,float gradient);
// Signed outer clothing shell (cutout mask) and separate body collision mesh
// bound the inner garment. Changes are radial *inward* in the posed pelvis
// frame within the authored rest-height waist zone and a bounded signed transition below. The
// original topology, skin, UVs and free skirt below the transition remain untouched.
// Enforces full body contact and upper overlap triangle contacts. A rejected
// proposal leaves input byte-exact; no material, stencil, or visibility cheat.
std::optional<UnderGarmentLayerResult> ResolveUnderGarmentLayer(
    std::span<ContactVec3> posed,std::span<const ContactVec3> rest,std::span<const ContactUv> uv,
    std::span<const std::uint32_t> outer,std::span<const std::uint32_t> body,std::span<const std::uint32_t> inner,
    const GarmentContactMask& outer_mask,const GarmentContactMask& body_mask,
    const ContactVec3& pelvis,const std::array<ContactVec3,3>& axes,UnderGarmentLayerSettings settings,std::string_view* reason=nullptr,const UnderLayerBodyRepair* body_repair=nullptr);
}
