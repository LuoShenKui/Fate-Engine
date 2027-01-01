#pragma once
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

class NativeVerifiedPhysicalScene;
// Package-only private issuance after actual exact checked inventory and
// native consumed closure. No raw Project, caller-created digest or owner
// substitution can mint this token. No render authority.
class NativeReviewedPackageOrigin final
{
public:
    NativeReviewedPackageOrigin(const NativeReviewedPackageOrigin&)=delete;
    NativeReviewedPackageOrigin& operator=(const NativeReviewedPackageOrigin&)=delete;
    const std::shared_ptr<const NativeVerifiedPhysicalScene>& Owner()const{return owner_;}
    const std::string& ManifestSha()const{return manifest_;}
    const std::string& PlayerSha()const{return player_;}
    const std::string& KernelSha()const{return kernel_;}
    std::size_t Files()const{return files_;}
    std::size_t ConsumedProjectFiles()const{return consumed_;}
private:
    friend int CheckReviewedPackage(std::string_view,std::string_view,bool);
    NativeReviewedPackageOrigin(std::shared_ptr<const NativeVerifiedPhysicalScene> owner,std::string manifest,
        std::string player,std::string kernel,std::size_t files,std::size_t consumed)
        :owner_(std::move(owner)),manifest_(std::move(manifest)),player_(std::move(player)),kernel_(std::move(kernel)),files_(files),consumed_(consumed){}
    const std::shared_ptr<const NativeVerifiedPhysicalScene> owner_;
    const std::string manifest_,player_,kernel_;
    const std::size_t files_,consumed_;
};
// Separate actual CPU preflight or explicit exact causal headless mode.
// Trusted local reviewed binaries; no normal bundle or product admission.
int CheckReviewedPackage(std::string_view manifest_sha,std::string_view project_sha,bool causal_graphics=false);
