#pragma once
#include <memory>
#include <array>
#include <vector>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

struct NativeProject;
struct SceneGeometry;
struct NativeFidelityProfile;

// Read-only exact reviewed byte-closure owner. Construction is confined to
// the actual V2 physical decoder; no caller-provided geometry, project or
// source digest can be promoted to an owner. Not a playable session, renderer
// admission, publisher signature, or concurrent filesystem lock.
class NativeVerifiedPhysicalScene final
{
public:
    enum class OwnerProfile { ReviewedTrio, BoundedCpu };
    OwnerProfile Profile()const noexcept{return owner_profile_;}
    ~NativeVerifiedPhysicalScene();
    NativeVerifiedPhysicalScene(const NativeVerifiedPhysicalScene&)=delete;
    NativeVerifiedPhysicalScene& operator=(const NativeVerifiedPhysicalScene&)=delete;
    const std::string& ReviewedProjectSha256() const noexcept{return reviewed_sha_;}
    const std::string& AuditReceipt() const noexcept{return audit_receipt_;}
    const SceneGeometry& Geometry() const noexcept;
    // Immutable decoded instance ownership, index offsets (not triangle
    // counts). Authored cast=true only; individual blended/background
    // triangles still obey the actual renderer's eligibility. No mutator or
    // raw Project access, no authority for an alternate geometry.
    struct StaticCasterRangeWitness {
        std::size_t first_index{},end_index{};
        bool operator==(const StaticCasterRangeWitness&)const=default;
    };
    std::optional<StaticCasterRangeWitness> StaticCasterRange(std::string_view id)const noexcept;
    const NativeFidelityProfile& SelectedFidelity() const noexcept;
    // Display-only value rows from the already decoded immutable owner,
    // primary first then lexical peer IDs. No mutable Project or asset escapes.
    struct ActorRosterRow {
        std::string id, runtime_sha256, material_sha256;
        bool primary{};
        std::array<float,3> world_start{},model_offset{};
        std::optional<std::array<float,3>> route_goal;
        bool operator==(const ActorRosterRow&) const = default;
    };
    std::vector<ActorRosterRow> ActorRoster() const;
    // Current owned renderer refuses ordinary ApplyFidelity/Mood and every
    // nonnull scene-shadow configuration; exact authored exposure to all
    // actors, runtime supersampling and MSAA also need a supported binding.
    // No claim that these are the only blockers or that 1x/no shadows is admitted.
    bool RenderAdmissionAllowed() const noexcept{return false;}
    std::string_view RenderAdmissionReason() const noexcept
    {return "No exact selected Fidelity application API for verified physical scene";}
    bool SelectedFidelityRequestsShadows() const;
private:
    friend class NativeVerifiedPhysicalCpuSession;
    friend class NativeReviewedInspectionBinding;
    friend class NativeActorCpuScheduler;
    friend std::shared_ptr<const NativeVerifiedPhysicalScene> OpenReviewedPhysicalSceneV2(
        const char*,std::string_view,std::string&);
    friend std::shared_ptr<const NativeVerifiedPhysicalScene> OpenReviewedBoundedPhysicalSceneV2(
        const char*,std::string_view,std::string&);
    NativeVerifiedPhysicalScene(NativeProject&&,std::string,std::string,OwnerProfile);
    const std::unique_ptr<const NativeProject> project_;
    const std::string reviewed_sha_,audit_receipt_;
    const OwnerProfile owner_profile_;
};

// Only linked when the existing default-OFF V2 audit option is enabled.
// Source is reviewed externally by its exact SHA. Later changes cannot alter
// the already retained scene; fresh open must reverify all bytes.
std::shared_ptr<const NativeVerifiedPhysicalScene> OpenReviewedPhysicalSceneV2(
    const char* path,std::string_view reviewed_project_sha256,std::string& error);

// Explicit distinct reviewed doorless CPU profile, never a renderer owner.
std::shared_ptr<const NativeVerifiedPhysicalScene> OpenReviewedBoundedPhysicalSceneV2(
    const char* path,std::string_view reviewed_project_sha256,std::string& error);
