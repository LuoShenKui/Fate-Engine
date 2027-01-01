#pragma once
#include "native_verified_generic_creator.h"
#include <filesystem>
#include <optional>
#include <utility>

// Local unsigned animator layer, not a Project, runtime clip, physics pose,
// renderer approval or signature. Exactly five already reviewed source poses.
class NativeGenericDisplayScaleDraft final
{
public:
    using Scales=std::array<std::array<float,3>,5>;
    struct Evaluation {
        std::string group_id,root_bone_id;
        Scales scales{};
        std::array<NativeReviewedGenericFrame,5> frames;
        NativeGenericInspectionBounds bounds;
        std::size_t affected_vertices{},unaffected_vertices{},changed_frames{};
    };
    static std::optional<NativeGenericDisplayScaleDraft> OpenSource(
        const std::filesystem::path& project,std::string_view reviewed_sha,std::string& error);
    const NativeVerifiedGenericCreator& Source()const noexcept{return *owner_;}
    std::optional<Evaluation> Evaluate(std::string_view group,const Scales&,std::string& error)const;
    // Exclusive fresh standalone .fate-display-scale.json on Linux trusted,
    // quiescent local destination (same trust requirement as reviewed source).
    // No change to the
    // reviewed source, Project dependency table or signed motion.
    std::optional<std::string> SaveAs(const std::filesystem::path&,std::string_view group,const Scales&,std::string& error)const;
    std::optional<Evaluation> OpenSaved(const std::filesystem::path&,std::string_view expected_draft_sha,std::string& error)const;
private:
    NativeGenericDisplayScaleDraft(std::filesystem::path p,std::shared_ptr<const NativeVerifiedGenericCreator> owner)
        :project_(std::move(p)),owner_(std::move(owner)){}
    bool Current(std::string& error)const;
    std::filesystem::path project_;
    std::shared_ptr<const NativeVerifiedGenericCreator> owner_;
};
