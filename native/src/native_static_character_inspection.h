#pragma once
#include "native_skinned_character.h" // shared texture/material value types only
#include <memory>

// Editor-only immutable unrigged surface, not a SkinnedCharacter or Project
// owner. No joint palette, pose, motion, physics, signature or render authority.
class NativeStaticCharacterInspectionAsset final
{
public:
    enum class Role { Skin, LeftEye, RightEye };
    enum class FaceOwnershipMode { Forbidden, Required };
    struct FaceOwnershipCounts {
        std::size_t excluded{},core{},transition{};
    };
    struct Vertex {
        std::array<float,3> position,normal;
        std::array<float,2> uv0;
        float face_ownership{}; // actual authored static skin scalar only
    };
    struct Surface {
        Role role;
        std::string node_name,mesh_name,material_name;
        CharacterMatrix source_world;
        bool mirrored{};
        std::uint32_t material{};
        std::vector<Vertex> vertices;
        std::vector<std::uint32_t> indices;
    };
    using Ptr=std::unique_ptr<const NativeStaticCharacterInspectionAsset>;
    const std::string& SourceSha256()const{return sha_;}
    const std::vector<Surface>& Surfaces()const{return surfaces_;}
    const std::vector<CharacterMaterial>& Materials()const{return materials_;}
    const std::vector<CharacterImage>& Images()const{return images_;}
    const std::vector<CharacterTexture>& Textures()const{return textures_;}
    const std::optional<FaceOwnershipCounts>& AuthoredFaceOwnership()const{return face_ownership_;}
    NativeStaticCharacterInspectionAsset(const NativeStaticCharacterInspectionAsset&)=delete;
    NativeStaticCharacterInspectionAsset& operator=(const NativeStaticCharacterInspectionAsset&)=delete;
private:
    NativeStaticCharacterInspectionAsset()=default;
    friend Ptr DecodeNativeStaticCharacterInspection(std::string_view,std::string_view,
        const std::array<std::string,3>&,std::string&,FaceOwnershipMode);
    std::string sha_;
    std::optional<FaceOwnershipCounts> face_ownership_;
    std::vector<Surface> surfaces_;
    std::vector<CharacterMaterial> materials_;
    std::vector<CharacterImage> images_;
    std::vector<CharacterTexture> textures_;
};
// Exactly three explicitly named material slots skin/left/right on distinct
// actual mesh nodes. Expected SHA is a content integrity pin, NOT signing.
NativeStaticCharacterInspectionAsset::Ptr DecodeNativeStaticCharacterInspection(
    std::string_view bytes,std::string_view expected_sha256,
    const std::array<std::string,3>& role_material_names,std::string& error,
    NativeStaticCharacterInspectionAsset::FaceOwnershipMode mode=NativeStaticCharacterInspectionAsset::FaceOwnershipMode::Forbidden);
