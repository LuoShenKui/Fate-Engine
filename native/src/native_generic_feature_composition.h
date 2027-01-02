#pragma once
#include "native_character_motion.h"
#include "native_verified_generic_creator.h"
#include <filesystem>

// Explicit nonphysical CPU preview only. No actor, physics/root authority,
// ordinary Project admission, renderer, or signed animation layer. Configured
// inputs are immutable reviewed snapshots; reconfigure reopens exact pins.
class NativeGenericFeatureComposition final
{
public:
    struct Selection {
        std::string group;
        std::filesystem::path project;
        std::string reviewed_sha256;
    };
    struct Clock {
        std::string group;
        float seconds{};
        bool operator==(const Clock&) const=default;
    };
    struct Source {
        std::string group,project_sha256,motion_sha256;
        float duration_seconds{};
        bool operator==(const Source&) const=default;
    };
    struct Frame {
        std::vector<Clock> clocks;
        std::vector<CharacterMatrix> pose;
        std::vector<NativeReviewedGenericFrame::Stream> skin;
    };
    bool Configure(std::span<const Selection>,std::string& error);
    bool Sample(std::span<const Clock>,std::string& error);
    // True only for an already configured, sampled immutable composition
    // whose exact asset/material/manifest/semantic rig matches this active
    // reviewed inspection owner. Project/motion IDs may differ deliberately.
    // No raw source/clip access, path adoption or file revalidation here.
    bool MatchesInspectionSource(const NativeVerifiedGenericCreator&)const noexcept;
    const Frame* Current()const noexcept{return current_?&*current_:nullptr;}
    std::span<const Source> Sources()const noexcept{return sources_;}
private:
    std::vector<std::shared_ptr<const NativeVerifiedGenericCreator>> owners_;
    std::vector<Source> sources_;
    std::unique_ptr<NativeCharacterMotion> motion_;
    std::optional<Frame> current_;
};
