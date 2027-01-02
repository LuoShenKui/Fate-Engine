#pragma once

#include "native_static_character_revision_manifest.h"
#include <optional>
#include <vector>

// Metadata-only selection, not an asset, a verified scalar field, a renderer
// owner or a FaceLight profile. No dependency may be read by this parser.
// The selected strict unmarked base v1 revision remains unchanged.
class NativeStaticFaceCompanionMetadata final {
public:
    struct Dependency {
        std::string role;
        std::filesystem::path path;
        std::string sha256;
        std::uintmax_t bytes{};
    };
    using Ptr=std::shared_ptr<const NativeStaticFaceCompanionMetadata>;
    const std::filesystem::path& Marker()const{return marker_;}
    const std::string& MarkerSha256()const{return marker_sha_;}
    const NativeStaticCharacterRevisionMetadata& Base()const{return *base_;}
    const std::string& GeometryMaskSha256()const{return mask_sha_;}
    const std::string& SkinMaterial()const{return skin_material_;}
    const std::vector<Dependency>& ScalarDependencies()const{return dependencies_;}
    const std::optional<Dependency>& FaceLightProfile()const{return light_;}
    bool RequiresExternalVerification()const noexcept{return true;}
    NativeStaticFaceCompanionMetadata(const NativeStaticFaceCompanionMetadata&)=delete;
    NativeStaticFaceCompanionMetadata& operator=(const NativeStaticFaceCompanionMetadata&)=delete;
private:
    NativeStaticFaceCompanionMetadata()=default;
    friend Ptr ReadNativeStaticFaceCompanionMetadata(const NativeStaticCharacterRevisionMetadata::Ptr&,
        const std::filesystem::path&,std::string_view,std::string&);
    NativeStaticCharacterRevisionMetadata::Ptr base_;
    std::filesystem::path marker_;
    std::string marker_sha_,mask_sha_,skin_material_;
    std::vector<Dependency> dependencies_;
    std::optional<Dependency> light_;
};
// Only the explicitly selected companion marker bytes are read. Paths of
// its external dependencies are literal lexical syntax, never filesystem
// checked or opened until a SEPARATE future verified-owner API. There is
// deliberately no Verify/admission or automatic renderer/UI use here.
NativeStaticFaceCompanionMetadata::Ptr ReadNativeStaticFaceCompanionMetadata(
    const NativeStaticCharacterRevisionMetadata::Ptr& selected_base,
    const std::filesystem::path& marker,std::string_view expected_sha256,std::string& error);
