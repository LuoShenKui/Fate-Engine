#pragma once
#include "native_static_face_witness_binding.h"
#include <vector>
#include <string>

namespace fate::static_character_inspection::companion_detail {
struct RawRoleStreams {
    std::vector<std::array<float,3>> positions,normals;
    std::vector<std::array<float,2>> uv;
    std::vector<std::uint32_t> indices;
    std::string node,material,pigment_sha256;
};
struct RawAppendProof {
    std::array<RawRoleStreams,3> roles;
    std::vector<float> marked_scalars;
};
// Independently parse raw GLB JSON/BIN, exact original BIN prefix and
// structural original JSON equality after removing ONLY scalar view/accessor
// and length/attribute additions. JSON equality is parsed structural
// equality, not textual canonical reconstruction (key order, whitespace and
// equivalent numeric spellings are not a byte-for-byte JSON proof). The
// original BIN prefix is byte-for-byte exact. Does not replace typed actual decoding.
// Strict unmarked writer geometry streams, no face ownership alias.
std::array<RawRoleStreams,3> ReadRawStaticWriter(std::string_view original);
RawAppendProof VerifyRawAppendOnly(std::string_view original,std::string_view marked);
}
