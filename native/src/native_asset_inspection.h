#pragma once
#include "native_asset_readiness.h"
#include <cstdint>
#include <memory>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct NativeAssetDependencyInspection
{
    std::string relative_path,sha256,role;
    std::uintmax_t bytes{};
};
struct NativeAssetSavedUseInspection
{
    std::string id,kind;
    // Only the explicitly named scope in kind, not a whole Project or
    // transform/collision admission for a static Recipe revision.
    bool verified=false;
    std::string error;
    // Actual files consumed by the selected native binding, not candidate
    // siblings or unrelated scene resources. Partial rows if binding failed.
    std::vector<NativeAssetDependencyInspection> dependencies;
    std::optional<NativeVerifiedCharacterMaterialReadiness> verified_material_roles;
};
struct NativeCookedAssetInspection
{
    std::string manifest,asset_id,name,type,license,author,provenance;
    std::string manifest_sha256,runtime_sha256,project_sha256,recipe_sha256;
    std::vector<NativeAssetDependencyInspection> asset_files;
    std::vector<NativeAssetSavedUseInspection> saved_uses;
    bool payload_verified=false,native_decode_verified=false;
    std::optional<NativeCharacterGeometryReadiness> character_geometry;
};

// Inspect only the explicit Project-local cooked asset and its actual saved
// references. The underlying native decoder does not publish or import
// anything. Unbound assets do not infer a neighboring identity/material file.
// This is a saved-file snapshot, not loaded-renderer state/art approval.
std::optional<NativeCookedAssetInspection> InspectNativeCookedAsset(
    const std::filesystem::path& project,const std::filesystem::path& manifest_relative,
    std::string& error);

class NativeProjectFileAccess;
namespace fate::asset_inspection_detail {
// Narrow read-only reuse of the existing native character-binding decoder;
// no NativeActorBinding schema/layout change or alternate interpretation.
bool VerifySavedActorBinding(const std::filesystem::path& project,std::string_view placement_json,
    bool has_player_spawn,bool additional,std::string_view support_sole_material,NativeProjectFileAccess& gate,std::string& error,
    std::shared_ptr<const SkinnedCharacter>* inspected_character=nullptr);
}
