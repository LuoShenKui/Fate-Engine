#pragma once
#include "native_generic_multisurface_review.h"

// Separate local textured-neutral review. The common eight file fields
// carry the original textured bytes, never rewritten as neutral geometry.
struct NativeGenericMultisurfaceTexturedReviewInputs {
    NativeGenericMultisurfaceReviewInputs common;
    NativeGenericMultisurfaceReviewInputs::File pigment_witness;
};
class NativeGenericMultisurfaceTexturedReview final {
public:
    struct TextureOwner {
        std::string id,material,image,png_sha256;
        std::uint32_t texture_index{},image_index{},sampler_index{},buffer_view{},width{},height{};
        std::size_t size_bytes{};
        int wrap_s{},wrap_t{},mag_filter{},min_filter{};
        bool raw_double_sided{};
    };
    using Ptr=std::unique_ptr<const NativeGenericMultisurfaceTexturedReview>;
    const NativeGenericMultisurfaceTexturedReviewInputs& Inputs()const{return inputs_;}
    const SkinnedCharacter& Asset()const{return asset_;}
    std::uint32_t RigNode()const{return rig_node_;}
    const std::vector<NativeGenericMultisurfaceReview::Joint>& Joints()const{return joints_;}
    const std::vector<NativeGenericMultisurfaceReview::Owner>& Owners()const{return owners_;}
    const std::vector<NativeGenericMultisurfaceReview::SemanticGroup>& SemanticGroups()const{return groups_;}
    const std::vector<TextureOwner>& TextureOwners()const{return textures_;}
    bool RequiresExternalReview()const noexcept{return true;}
    // Independently checked encoded bytes/chunk structure and actual native
    // ownership/samplers; full PNG decompression belongs to pinned DCC cold
    // proof, not this CPU reader. No mip/render/artist claim.
    bool NativePngPixelsDecoded()const noexcept{return false;}
    NativeGenericMultisurfaceTexturedReview(const NativeGenericMultisurfaceTexturedReview&)=delete;
    NativeGenericMultisurfaceTexturedReview& operator=(const NativeGenericMultisurfaceTexturedReview&)=delete;
private:
    NativeGenericMultisurfaceTexturedReview()=default;
    friend Ptr VerifyNativeGenericMultisurfaceTexturedReview(const NativeGenericMultisurfaceTexturedReviewInputs&,std::string&);
    NativeGenericMultisurfaceTexturedReviewInputs inputs_;SkinnedCharacter asset_;std::uint32_t rig_node_{};
    std::vector<NativeGenericMultisurfaceReview::Joint> joints_;
    std::vector<NativeGenericMultisurfaceReview::Owner> owners_;
    std::vector<NativeGenericMultisurfaceReview::SemanticGroup> groups_;
    std::vector<TextureOwner> textures_;
};
// Explicit nine pinned files, separate profile, no neutral/pose/Project
// authority, no source mutation or production signing.
NativeGenericMultisurfaceTexturedReview::Ptr VerifyNativeGenericMultisurfaceTexturedReview(
    const NativeGenericMultisurfaceTexturedReviewInputs&,std::string& error);
