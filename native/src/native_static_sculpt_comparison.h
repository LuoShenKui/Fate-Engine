#pragma once
#include "native_static_character_inspection_source.h"
#include <memory>
#include <string>
#include <filesystem>
#include <array>

// Trusted, quiescent, owner-local static comparison; not an artist-v1
// revision, face companion, signed source, morph or runtime asset.
class NativeStaticSculptComparisonMetadata final {
public:
    struct External {std::filesystem::path path;std::string sha256;std::uintmax_t bytes{};};
    struct Member {std::string name,sha256;std::uintmax_t bytes{};};
    struct Role {
        std::string role,object,material,raw_sha256,evaluated_sha256,png_sha256;
        std::size_t raw_face_count{};bool operator==(const Role&)const=default;
    };
    struct RelativeKey {std::string name,coordinates_sha256;float weight{};bool operator==(const RelativeKey&)const=default;};
    using Ptr=std::shared_ptr<const NativeStaticSculptComparisonMetadata>;
    const std::filesystem::path& Marker()const{return marker_;}
    const std::string& MarkerSha256()const{return marker_sha_;}
    const External& Source()const{return externals_[0];}
    const External& Request()const{return externals_[1];}
    const External& FrameInput()const{return externals_[2];}
    const std::array<Member,7>& Files()const{return files_;}
    const std::array<std::array<Role,3>,2>& Roles()const{return roles_;}
    const RelativeKey& Key()const{return key_;}
    const std::array<float,3>& Pivot()const{return pivot_;}
    float Radius()const{return radius_;}
    const std::string& Front()const{return front_;}
    NativeStaticSculptComparisonMetadata(const NativeStaticSculptComparisonMetadata&)=delete;
    NativeStaticSculptComparisonMetadata& operator=(const NativeStaticSculptComparisonMetadata&)=delete;
private:
    NativeStaticSculptComparisonMetadata()=default;
    friend Ptr ReadNativeStaticSculptComparisonMetadata(const std::filesystem::path&,std::string_view,std::string&);
    std::filesystem::path marker_;std::string marker_sha_;
    std::array<External,3> externals_;
    std::array<Member,7> files_;
    std::array<std::array<Role,3>,2> roles_;
    RelativeKey key_;std::array<float,3> pivot_{};float radius_{};std::string front_;
};
class NativeVerifiedStaticSculptComparison final {
public:
    using Ptr=std::unique_ptr<const NativeVerifiedStaticSculptComparison>;
    const NativeStaticSculptComparisonMetadata& Metadata()const{return *metadata_;}
    const NativeStaticCharacterInspectionAsset& Neutral()const{return *assets_[0];}
    const NativeStaticCharacterInspectionAsset& Posed()const{return *assets_[1];}
    const fate::static_character_inspection::MetricFrame& NeutralFrame()const{return frames_[0];}
    const fate::static_character_inspection::MetricFrame& PosedFrame()const{return frames_[1];}
    std::size_t ChangedSkinSourceVertices()const{return changed_;}
    bool RequiresExternalReview()const noexcept{return true;}
    // The exact independently authored/cold DCC assertions are pinned,
    // not recomputed by the native reader (no Blender execution).
    bool RecomputedDccProtectionOrContact()const noexcept{return false;}
    NativeVerifiedStaticSculptComparison(const NativeVerifiedStaticSculptComparison&)=delete;
    NativeVerifiedStaticSculptComparison& operator=(const NativeVerifiedStaticSculptComparison&)=delete;
private:
    NativeVerifiedStaticSculptComparison()=default;
    friend Ptr VerifyNativeStaticSculptComparison(const NativeStaticSculptComparisonMetadata::Ptr&,std::string_view,std::string&);
    NativeStaticSculptComparisonMetadata::Ptr metadata_;
    std::array<NativeStaticCharacterInspectionAsset::Ptr,2> assets_;
    std::array<fate::static_character_inspection::MetricFrame,2> frames_{};
    std::size_t changed_{};
};
// Only marker read here; exact external paths are metadata until explicit
// consent to this same independent marker digest.
NativeStaticSculptComparisonMetadata::Ptr ReadNativeStaticSculptComparisonMetadata(
    const std::filesystem::path& marker,std::string_view expected,std::string& error);
NativeVerifiedStaticSculptComparison::Ptr VerifyNativeStaticSculptComparison(
    const NativeStaticSculptComparisonMetadata::Ptr& selected,std::string_view approved,std::string& error);
