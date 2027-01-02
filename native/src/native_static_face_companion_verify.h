#pragma once

#include "native_static_face_companion_metadata.h"
#include "native_static_face_witness_binding.h"

// Explicitly verified local byte closure and native static geometry only.
// No signing, production, live renderer, DCC interpolation or artist review.
class NativeVerifiedStaticFaceCompanion final {
public:
    using Ptr=std::unique_ptr<const NativeVerifiedStaticFaceCompanion>;
    const NativeStaticFaceCompanionMetadata& Metadata()const{return *metadata_;}
    const NativeVerifiedStaticCharacterRevision& Base()const{return *base_;}
    const NativeStaticCharacterInspectionAsset& MarkedAsset()const{return *marked_;}
    const std::optional<NativeFaceKey>& FaceKey()const{return key_;}
    const std::string& FaceLightSha256()const{return light_sha_;}
    const fate::static_character_inspection::FaceWitnessProof& WitnessProof()const{return witness_;}
    bool RequiresExternalReview()const noexcept{return true;}
    bool DccInterpolationRecomputed()const noexcept{return false;}
    NativeVerifiedStaticFaceCompanion(const NativeVerifiedStaticFaceCompanion&)=delete;
    NativeVerifiedStaticFaceCompanion& operator=(const NativeVerifiedStaticFaceCompanion&)=delete;
private:
    NativeVerifiedStaticFaceCompanion()=default;
    friend Ptr VerifyNativeStaticFaceCompanion(const NativeStaticFaceCompanionMetadata::Ptr&,std::string_view,std::string&);
    NativeStaticFaceCompanionMetadata::Ptr metadata_;
    NativeVerifiedStaticCharacterRevision::Ptr base_;
    NativeStaticCharacterInspectionAsset::Ptr marked_;
    std::optional<NativeFaceKey> key_;
    std::string light_sha_;
    fate::static_character_inspection::FaceWitnessProof witness_{};
};
// Only call after the person explicitly approves the displayed local
// dependencies of this exact selected marker. The approved digest must
// match selection before any dependency is read. Trusted-quiescent,
// owner-local filesystem only; canonical/single-link/inode/size/hash checks
// and final rehash are not a concurrent-adversarial mutation guarantee.
// Actual DCC interpolation is NOT recomputed. No UI path calls this yet.
NativeVerifiedStaticFaceCompanion::Ptr VerifyNativeStaticFaceCompanion(
    const NativeStaticFaceCompanionMetadata::Ptr& selected,
    std::string_view explicitly_approved_marker_sha256,std::string& error);
