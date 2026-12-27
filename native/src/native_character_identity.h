#pragma once
#include "native_skinned_character.h"

// First Character Creator slice: explicit permanently-authored face identity
// shapes, independent of expressions and view-dependent corrective weights.
// A profile is bound to exact GLB content by the native Project loader.
struct CharacterIdentityShape
{
    std::uint32_t mesh{};
    std::string target;
    float weight{};
};

// Apply once in bind space before the renderer/physics see the avatar. The
// first conservative scope only permits dedicated, rigid head/face shapes
// that cannot touch triangles affected by a live expression/camera morph.
// Rejection is atomic; no mutation of the imported asset on failure.
bool ApplyCharacterIdentityShapes(SkinnedCharacter& asset,
    std::span<const CharacterIdentityShape> shapes,std::string& error);

inline constexpr std::string_view FaceWidthIdentityTarget = "FATE_ID_FaceWidth";
inline constexpr std::string_view EyeAlmondIdentityTarget = "FATE_ID_EyeAlmond";
inline constexpr std::string_view EyeRoundIdentityTarget = "FATE_ID_EyeRound";
inline bool IsProceduralFaceIdentity(std::string_view name) { return name==FaceWidthIdentityTarget||name==EyeAlmondIdentityTarget||name==EyeRoundIdentityTarget; }
inline constexpr std::string_view HairChestnutIdentityTarget = "FATE_ID_HairChestnut";
inline constexpr std::string_view HairSilverIdentityTarget = "FATE_ID_HairSilver";
inline constexpr std::string_view IrisTealIdentityTarget = "FATE_ID_IrisTeal";
inline constexpr std::string_view IrisVioletIdentityTarget = "FATE_ID_IrisViolet";
inline bool IsProceduralAppearanceIdentity(std::string_view n){return n==HairChestnutIdentityTarget||n==HairSilverIdentityTarget||n==IrisTealIdentityTarget||n==IrisVioletIdentityTarget;}
inline bool IsReservedIdentityTarget(std::string_view n){return IsProceduralFaceIdentity(n)||IsProceduralAppearanceIdentity(n);}
bool ValidateCharacterAppearanceRecipe(const SkinnedCharacter& asset,const CharacterAppearanceRecipe& recipe,std::string& error);
// Reject unsupported rig + topology before exposing the signed recipe.
bool ValidateCharacterFaceWidthRecipe(const SkinnedCharacter& asset,
    const CharacterFaceWidthRecipe& recipe,std::string& error);

inline bool IsBodyGirthIdentity(std::string_view n){return n=="FATE_ID_BodyWaist"||n=="FATE_ID_BodyShoulder"||n=="FATE_ID_BodyLegBuild";}
bool ValidateBodyGirthIdentityLayout(const SkinnedCharacter& asset,std::string& error);

inline bool IsOriginalEyeIdentity(std::string_view n){return n=="FATE_ID_OriginalEyeOpen"||n=="FATE_ID_OriginalEyeSharp";}
bool ValidateOriginalEyeIdentityLayout(const SkinnedCharacter& asset,std::string& error);
