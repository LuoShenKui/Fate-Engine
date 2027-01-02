#pragma once

#include <array>
#include <cstdint>
#include <istream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Independent bounded measured-corner checker; not an asset owner or a
// companion verification API. Caller provides independently validated raw
// original GLB streams, actual marked scalar stream and selected source
// table. This checker never reads external files or authorizes rendering.
namespace fate::static_character_inspection {
struct FaceWitnessScalar {std::uint32_t source_vertex;float value;};
struct FaceWitnessRawRole {
    std::string_view role,node,material,pigment_sha256;
    bool mirrored_source{}; // actual DCC witness/receipt orientation, already baked in GLB
    std::size_t source_triangle_count{};
    std::span<const std::array<float,3>> positions,normals;
    std::span<const std::array<float,2>> uv;
    std::span<const std::uint32_t> indices;
    std::span<const float> marked_scalars; // Skin only; exact actual indexed field
};
struct FaceWitnessBinding {
    std::string_view witness_sha256,source_sha256,evaluated_l2_sha256,selection_sha256;
    std::span<const std::uint32_t> skin_triangles;
    std::span<const std::array<std::uint32_t,3>> skin_source_corners; // exact selected full evaluated parent rows, pre-mirror
    std::array<FaceWitnessRawRole,3> roles;
    std::span<const FaceWitnessScalar> selected_table;
};
struct FaceWitnessProof {
    std::array<std::size_t,3> oriented_corners{},unique_indexed_vertices{};
    std::size_t selected_source_vertices{},same_source_split_vertices{};
};
// Exactly bounded canonical v1 writer root/role ordering and strict JSON
// schema. One triangle DOM at a time; no full measured witness DOM.
// SHA256 over all bounded bytes actually consumed; trailing bytes refuse.
// Does NOT establish that Blender really measured the supplied witness.
// Separate non-scalar snapshot proof. The same bounded canonical raw
// corner check collects pre-mirror actual source IDs for each ordered role;
// no face ownership table or companion admission is manufactured.
struct StaticWitnessSourceRows {
    std::array<std::vector<std::array<std::uint32_t,3>>,3> corners;
    std::array<std::size_t,3> source_triangle_counts{};
};
bool VerifyStaticWitnessBinding(std::istream& input,std::uintmax_t exact_bytes,
    const FaceWitnessBinding& binding,StaticWitnessSourceRows& rows,std::string& error);
bool VerifyFaceWitnessBinding(std::istream& input,std::uintmax_t exact_bytes,
    const FaceWitnessBinding& binding,FaceWitnessProof& proof,std::string& error);
}
