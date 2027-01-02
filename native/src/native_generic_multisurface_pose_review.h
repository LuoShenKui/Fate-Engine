#pragma once
#include "native_generic_multisurface_review.h"

// Separate explicit immutable static-pose evidence. This is not an
// animation controller, runtime pose authority or signed Project.
struct NativeGenericMultisurfacePoseReviewInputs {
    NativeGenericMultisurfaceReviewInputs neutral;
    NativeGenericMultisurfaceReviewInputs::File spec,measured_pose,cold_pose_receipt;
};
class NativeGenericMultisurfacePoseReview final {
public:
    struct OwnerEvidence {
        std::string id;
        std::size_t raw_vertices{},protected_raw_vertices{},affected_raw_vertices{},positive_raw_vertices{},positive_mixed_raw_vertices{};
        double max_displacement_m{};
    };
    using Ptr=std::unique_ptr<const NativeGenericMultisurfacePoseReview>;
    const NativeGenericMultisurfaceReview& Neutral()const{return *neutral_;}
    const NativeGenericMultisurfacePoseReviewInputs& Inputs()const{return inputs_;}
    const std::vector<OwnerEvidence>& Owners()const{return owners_;}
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
    NativeGenericMultisurfacePoseReview(const NativeGenericMultisurfacePoseReview&)=delete;
    NativeGenericMultisurfacePoseReview& operator=(const NativeGenericMultisurfacePoseReview&)=delete;
private:
    NativeGenericMultisurfacePoseReview()=default;
    friend Ptr VerifyNativeGenericMultisurfacePoseReview(const NativeGenericMultisurfacePoseReviewInputs&,std::string&);
    NativeGenericMultisurfacePoseReviewInputs inputs_;
    NativeGenericMultisurfaceReview::Ptr neutral_;
    std::vector<OwnerEvidence> owners_;
    std::size_t protected_world_nodes_{},protected_raw_vertices_{},positive_mixed_raw_vertices_{},compared_export_vertices_{};
    double max_world_error_{},max_local_error_{},max_position_error_{},restored_native_world_error_{},restored_native_position_error_{};
};
// Explicit complete neutral closure plus independently pinned actual DCC
// cold pose witness. Native independently computes local rotations, world
// propagation, SkinPosition and neutral reset; no Blender execution,
// animation, renderer, runtime pose publication or signed admission.
NativeGenericMultisurfacePoseReview::Ptr VerifyNativeGenericMultisurfacePoseReview(
    const NativeGenericMultisurfacePoseReviewInputs&,std::string& error);
