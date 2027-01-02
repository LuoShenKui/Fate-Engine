#pragma once
#include "native_generic_multisurface_textured_review.h"
#include "native_generic_multisurface_pose_review.h"

// Distinct actual textured source + independent textured DCC pose closure.
// Twelve explicit pinned files. No neutral/pose authority alias, texture
// raster, animation playback, runtime, Project, signing or stage admission.
struct NativeGenericMultisurfaceTexturedPoseReviewInputs {
    NativeGenericMultisurfaceTexturedReviewInputs textured;
    NativeGenericMultisurfaceReviewInputs::File spec,measured_pose,cold_pose_receipt;
};
class NativeGenericMultisurfaceTexturedPoseReview final {
public:
    using OwnerEvidence=NativeGenericMultisurfacePoseReview::OwnerEvidence;
    using Ptr=std::unique_ptr<const NativeGenericMultisurfaceTexturedPoseReview>;
    const NativeGenericMultisurfaceTexturedReview& TexturedNeutral()const{return *textured_;}
    const NativeGenericMultisurfaceTexturedPoseReviewInputs& Inputs()const{return inputs_;}
    const std::vector<OwnerEvidence>& Owners()const{return owners_;}
    // Validated immutable model-space matrix values for an explicit local
    // inspection. No runtime pose authority or renderer admission.
    const std::vector<CharacterMatrix>& VerifiedPosedWorld()const{return posed_world_;}
    std::size_t ProtectedWorldNodes()const{return protected_world_nodes_;}
    std::size_t ProtectedRawVertices()const{return protected_raw_vertices_;}
    std::size_t PositiveMixedRawVertices()const{return positive_mixed_raw_vertices_;}
    std::size_t ComparedExportVertices()const{return compared_export_vertices_;}
    double MaxWorldError()const{return max_world_error_;}
    double MaxLocalError()const{return max_local_error_;}
    double MaxPositionError()const{return max_position_error_;}
    double RestoredNativeWorldError()const{return restored_native_world_error_;}
    double RestoredNativePositionError()const{return restored_native_position_error_;}
    bool RequiresExternalReview()const noexcept{return true;}
    NativeGenericMultisurfaceTexturedPoseReview(const NativeGenericMultisurfaceTexturedPoseReview&)=delete;
    NativeGenericMultisurfaceTexturedPoseReview& operator=(const NativeGenericMultisurfaceTexturedPoseReview&)=delete;
private:
    NativeGenericMultisurfaceTexturedPoseReview()=default;
    friend Ptr VerifyNativeGenericMultisurfaceTexturedPoseReview(const NativeGenericMultisurfaceTexturedPoseReviewInputs&,std::string&);
    NativeGenericMultisurfaceTexturedPoseReviewInputs inputs_;
    NativeGenericMultisurfaceTexturedReview::Ptr textured_;
    std::vector<OwnerEvidence> owners_;
    std::vector<CharacterMatrix> posed_world_;
    std::size_t protected_world_nodes_{},protected_raw_vertices_{},positive_mixed_raw_vertices_{},compared_export_vertices_{};
    double max_world_error_{},max_local_error_{},max_position_error_{},restored_native_world_error_{},restored_native_position_error_{};
};
NativeGenericMultisurfaceTexturedPoseReview::Ptr VerifyNativeGenericMultisurfaceTexturedPoseReview(
    const NativeGenericMultisurfaceTexturedPoseReviewInputs&,std::string& error);
