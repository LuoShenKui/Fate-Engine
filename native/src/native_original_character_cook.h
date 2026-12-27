#pragma once
#include "native_project.h"
#include <optional>
#include <string>
#include <string_view>

// Original Fate identity-ready source only. Build a separate, validated
// gameplay GLB in memory, preserving the source authoring asset and the rig.
// Physical material and playable Project binding are a separate transaction.
struct NativeOriginalCharacterCook
{
    std::string glb;
    std::string source_asset_sha256,source_identity_sha256,cooked_sha256;
};
std::optional<NativeOriginalCharacterCook> CookOriginalCharacterGlb(
    const NativeProject& saved,std::string_view signed_source_glb,std::string& error);

// Uses the original project loader to collect the signed physical-template
// dependency closure and publish a new independent Project directory only
// after a successful cold reload. Existing source/template files stay intact.
std::optional<std::filesystem::path> CookOriginalCharacterProject(
    const NativeProjectSource& saved_source,const NativeProject& saved,
    const std::filesystem::path& physical_template,const std::filesystem::path& new_directory,
    std::string& error,std::string_view expected_template_sha256={});

// Explicit opt-in: generates original eyelids in the gameplay asset without modifying the editable identity.
std::optional<std::filesystem::path> CookOriginalCharacterProjectAnimated(
    const NativeProjectSource& saved_source,const NativeProject& saved,
    const std::filesystem::path& physical_template,const std::filesystem::path& new_directory,
    std::string& error,std::string_view expected_template_sha256={});
