#pragma once
#include "native_skinned_character.h"

// Pure inspection of the existing Stage1 DCC semantic plan against the
// actual decoded generic rig. Names resolve to real skin joints; no humanoid
// assumptions or inferred anatomy. This is neither a file/digest verifier,
// signing policy, Creator mutation nor playable runtime admission. Callers
// needing authority must bind both input byte revisions separately.
struct NativeGenericRigSemantics
{
    struct Bone {
        std::string id,name;
        std::uint32_t node{};
        std::optional<std::string> parent_id; // actual deform parent, or rig object root
        bool operator==(const Bone&)const=default;
    };
    struct Group {
        std::string id,kind; // artist-defined semantic text; no runtime limb enumeration
        std::uint32_t root{};
        std::vector<std::uint32_t> nodes,protected_nodes; // actual whole subtree and exact complement
        bool operator==(const Group&)const=default;
    };
    std::uint32_t rig_node{},mesh_node{};
    std::vector<Bone> bones;   // declared plan order
    std::vector<Group> groups;
    std::vector<std::string> shape_targets; // neutral inventory only, not identity controls
    bool operator==(const NativeGenericRigSemantics&)const=default;
};

// Existing exact fate.artist.generic-deform-rig.v1 plan shape; one neutral
// deform rig, one mesh/skin/primitive, no implied physics or live morphs.
// Groups must cover complete disjoint subtrees for safe future scale review;
// older DCC connected subsets remain source-valid but are not branch-ready.
std::optional<NativeGenericRigSemantics> InspectNativeGenericRigSemantics(
    const SkinnedCharacter& asset,std::string_view plan_json,std::string& error);
