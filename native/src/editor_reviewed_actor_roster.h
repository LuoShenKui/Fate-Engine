#pragma once
#include "native_verified_physical_scene.h"
#include <filesystem>
#include <algorithm>

// Read-only external candidate review; never adopts the candidate, computes
// the user's review digest, starts a solver/Player, or modifies an editor session.
inline std::shared_ptr<const NativeVerifiedPhysicalScene> ReviewEditorActorRoster(
    std::string_view path,std::string_view reviewed_sha,std::string& error)
{
    try {
        if(path.empty()||path.find(char{})!=std::string_view::npos||
           !std::filesystem::u8path(path.begin(),path.end()).is_absolute()){
            error="Provide the absolute path to the externally reviewed Project v2 descriptor.";return {};
        }
        if(reviewed_sha.size()!=64||!std::ranges::all_of(reviewed_sha,[](unsigned char c){
            return (c>='0'&&c<='9')||(c>='a'&&c<='f');})){
            error="Provide the exact externally reviewed lowercase SHA256 (64 hex digits).";return {};
        }
        const std::string input(path);
        return OpenReviewedBoundedPhysicalSceneV2(input.c_str(),reviewed_sha,error);
    }catch(const std::exception& e){error=e.what();return {};}
}
