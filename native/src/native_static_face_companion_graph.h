#pragma once
// Internal CPU graph evidence consistency helper; no file reads or authority.
#include "native_static_face_witness_binding.h"
#include <json.hpp>
#include <vector>

namespace fate::static_character_inspection::companion_detail {
using J=nlohmann::json;
struct ParentTriangle {std::uint32_t parent;std::array<std::uint32_t,3> vertices;};
struct GraphEvidence {
    J raw,graph;
    std::vector<float> evaluated_values;
    std::vector<std::uint32_t> selected_triangles;
    std::vector<std::array<std::uint32_t,3>> selected_corners;
    std::vector<FaceWitnessScalar> selected_table;
    std::size_t full_triangle_count{};
};
struct GraphPins {
    std::string_view source,authored,inventory,proposal,declaration,raw_point,values,parents,evaluated,selection,witness,table;
    std::size_t raw_face_count{};
};
// Validates pinned arrays/declared source graph consistency, not actual DCC
// execution or a proof of Catmull-Clark interpolation. Caller verifies bytes.
GraphEvidence ValidateGraphEvidence(const GraphPins&,const J& inventory,const J& proposal,const J& declaration,const J& raw_point,
    std::string_view evaluated_values,std::string_view evaluated_parent_rows,const J& selection,const J& base_request,const J& selected_table);
}
