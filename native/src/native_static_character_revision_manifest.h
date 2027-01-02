#pragma once

#include "native_static_character_inspection_source.h"

#include <array>
#include <filesystem>
#include <memory>
#include <string>

// Private trusted-local unsigned DCC handoff. Metadata parsing reads ONLY
// the explicitly selected marker; external source/request/dependencies are
// read only by the separate explicit Verify call. No Project/rig/signing.
class NativeStaticCharacterRevisionMetadata final
{
public:
    struct External {std::filesystem::path path;std::string sha256;};
    struct Member {std::string name,sha256;std::uintmax_t bytes{};};
    struct Role
    {
        std::string role,object,material,raw_sha256,evaluated_sha256,png_sha256;
        std::size_t raw_face_count{};
        bool operator==(const Role&)const=default;
    };
    using Ptr=std::shared_ptr<const NativeStaticCharacterRevisionMetadata>;
    const std::filesystem::path& Marker()const{return marker_;}
    const std::string& MarkerSha256()const{return marker_sha_;}
    const External& Source()const{return source_;}
    const External& Request()const{return request_;}
    const std::array<Member,4>& Files()const{return files_;}
    const std::array<Role,3>& Roles()const{return roles_;}
    const std::array<float,3>& Pivot()const{return pivot_;}
    float Radius()const{return radius_;}
    const std::string& Front()const{return front_;}
    NativeStaticCharacterRevisionMetadata(const NativeStaticCharacterRevisionMetadata&)=delete;
    NativeStaticCharacterRevisionMetadata& operator=(const NativeStaticCharacterRevisionMetadata&)=delete;
private:
    NativeStaticCharacterRevisionMetadata()=default;
    friend Ptr ReadNativeStaticCharacterRevisionMetadata(const std::filesystem::path&,std::string_view,std::string&);
    std::filesystem::path marker_;
    std::string marker_sha_;
    External source_,request_;
    std::array<Member,4> files_{};
    std::array<Role,3> roles_{};
    std::array<float,3> pivot_{};
    float radius_{};
    std::string front_;
};

// Only actual native decoder + complete explicitly selected byte closure
// creates this immutable owner. Witness/source are hashed; the native code
// does NOT execute/open Blender or remeasure its evaluated source triangles.
class NativeVerifiedStaticCharacterRevision final
{
public:
    using Ptr=std::unique_ptr<const NativeVerifiedStaticCharacterRevision>;
    const NativeStaticCharacterRevisionMetadata& Metadata()const{return *metadata_;}
    const NativeStaticCharacterInspectionAsset& Asset()const{return *asset_;}
    const fate::static_character_inspection::MetricFrame& Framing()const{return frame_;}
    bool RequiresExternalReview()const noexcept{return true;}
    NativeVerifiedStaticCharacterRevision(const NativeVerifiedStaticCharacterRevision&)=delete;
    NativeVerifiedStaticCharacterRevision& operator=(const NativeVerifiedStaticCharacterRevision&)=delete;
private:
    NativeVerifiedStaticCharacterRevision()=default;
    friend Ptr VerifyNativeStaticCharacterRevision(const NativeStaticCharacterRevisionMetadata::Ptr&,std::string&);
    NativeStaticCharacterRevisionMetadata::Ptr metadata_;
    NativeStaticCharacterInspectionAsset::Ptr asset_;
    fate::static_character_inspection::MetricFrame frame_{};
};

NativeStaticCharacterRevisionMetadata::Ptr ReadNativeStaticCharacterRevisionMetadata(
    const std::filesystem::path& marker,std::string_view expected_sha256,std::string& error);
// Caller explicitly approves displayed external local paths before Verify.
// All source/dependency byte pins and actual GLB roles/frame are revalidated;
// no inferred paths, no writes, no signing or actual art authorization.
NativeVerifiedStaticCharacterRevision::Ptr VerifyNativeStaticCharacterRevision(
    const NativeStaticCharacterRevisionMetadata::Ptr& selected,std::string& error);
