#pragma once
#include "native_skinned_character.h"
#include <filesystem>
#include <memory>

// Explicit local review closure. Never a Project, signed rig or production
// authority. All eight independent content pins supplied by the caller.
struct NativeGenericMultisurfaceReviewInputs {
    struct File {std::filesystem::path path;std::string sha256;};
    File source,plan,glb,witness,source_map,export_map,stage_receipt,cold_receipt;
};
class NativeGenericMultisurfaceReview final {
public:
    struct Joint {std::string id;std::uint32_t node;};
    struct Owner {
        std::string id,node_id,role;std::uint32_t node,primitive,skin,vertex_stream,material;
        std::vector<std::string> allowed_bones;std::optional<std::string> exclusive_bone;
        std::size_t raw_vertex_count{};
        std::vector<std::uint32_t> export_vertex_source_ids,export_vertex_witness_indices;
    };
    struct SemanticGroup {std::string id,kind,root;std::vector<std::string> bones;};
    using Ptr=std::unique_ptr<const NativeGenericMultisurfaceReview>;
    const NativeGenericMultisurfaceReviewInputs& Inputs()const{return inputs_;}
    const SkinnedCharacter& Asset()const{return asset_;}
    const std::vector<Joint>& Joints()const{return joints_;}
    const std::vector<Owner>& Owners()const{return owners_;}
    const std::vector<SemanticGroup>& SemanticGroups()const{return groups_;}
    std::uint32_t RigNode()const{return rig_node_;}
    bool RequiresExternalReview()const noexcept{return true;}
    bool IndependentDccPoseRecomputed()const noexcept{return false;}
    NativeGenericMultisurfaceReview(const NativeGenericMultisurfaceReview&)=delete;
    NativeGenericMultisurfaceReview& operator=(const NativeGenericMultisurfaceReview&)=delete;
private:
    NativeGenericMultisurfaceReview()=default;
    friend Ptr VerifyNativeGenericMultisurfaceReview(const NativeGenericMultisurfaceReviewInputs&,std::string&);
    NativeGenericMultisurfaceReviewInputs inputs_;SkinnedCharacter asset_;std::uint32_t rig_node_{};
    std::vector<Joint> joints_;std::vector<Owner> owners_;std::vector<SemanticGroup> groups_;
};
// Caller explicitly chooses all local read-only paths and independent SHA
// pins. Trusted quiescent owner-local filesystem; no Blender execution,
// independent DCC pose recomputation, signing or stage promotion.
NativeGenericMultisurfaceReview::Ptr VerifyNativeGenericMultisurfaceReview(
    const NativeGenericMultisurfaceReviewInputs&,std::string& error);
