#pragma once

#include "native_generic_rig_semantics.h"

#include <array>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

struct CharacterMotionClip;
class NativeGenericFeatureComposition;

// Inspection-only records: no playable project, editing, or signing authority.
struct NativeReviewedGenericFrame
{
    struct Stream {
        std::uint32_t stream{},skin{};
        std::vector<std::array<float,3>> positions;
    };
    float seconds{};
    std::vector<CharacterMatrix> pose;
    std::vector<Stream> skin;
};

struct NativeGenericInspectionBounds
{
    std::array<double,3> center{};
    double radius{};
    // Fixed existing SceneRenderer projection (55 degrees vertical,
    // near .05, far 120). Refuse unsupported framing instead of scaling.
    std::optional<double> FitDistance(double aspect) const noexcept;
};

class NativeVerifiedGenericCreator final
{
public:
    struct Provenance {
        std::string project_sha256,manifest_sha256,glb_sha256,material_sha256,
            motion_sha256,wrapper_sha256,plan_sha256,scene_sha256,recipe_sha256;
        std::map<std::string,std::string> dependency_sha256;
        std::vector<std::string> motion_track_bone_ids;
    };
    NativeVerifiedGenericCreator(const NativeVerifiedGenericCreator&)=delete;
    NativeVerifiedGenericCreator& operator=(const NativeVerifiedGenericCreator&)=delete;
    const SkinnedCharacter& Asset() const noexcept{return *asset_;}
    const NativeGenericRigSemantics& Semantics()const noexcept{return semantics_;}
    const Provenance& Source()const noexcept{return source_;}
    const NativeReviewedGenericFrame& Bind()const noexcept{return bind_;}
    std::span<const NativeReviewedGenericFrame> Keys()const noexcept{return keys_;}
    const NativeGenericInspectionBounds& Bounds()const noexcept{return bounds_;}
private:
    friend class NativeGenericFeatureComposition;
    friend std::shared_ptr<const NativeVerifiedGenericCreator> OpenReviewedGenericCreatorV2(
        const char*,std::string_view,std::string&);
    NativeVerifiedGenericCreator(std::shared_ptr<const SkinnedCharacter>,NativeGenericRigSemantics,
        Provenance,NativeReviewedGenericFrame,std::vector<NativeReviewedGenericFrame>,NativeGenericInspectionBounds,
        std::shared_ptr<const CharacterMotionClip>);
    const std::shared_ptr<const SkinnedCharacter> asset_;
    const NativeGenericRigSemantics semantics_;
    const Provenance source_;
    const NativeReviewedGenericFrame bind_;
    const std::vector<NativeReviewedGenericFrame> keys_;
    const NativeGenericInspectionBounds bounds_;
    const std::shared_ptr<const CharacterMotionClip> motion_;
};

// Exact digest from explicit prior review is mandatory. Like the read-only
// audit, this factory trusts quiescent local files and never edits/writes.
// Available only on explicit FATE_NATIVE_BUILD_PROJECT_V2_AUDIT builds.
std::shared_ptr<const NativeVerifiedGenericCreator> OpenReviewedGenericCreatorV2(
    const char* path,std::string_view reviewed_project_sha256,std::string& error);
