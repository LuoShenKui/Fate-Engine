#pragma once
#include <cstdint>
#include "native_local_draft_preview_source.h"
#include <array>
#include <optional>
#include <vector>
class NativeVerifiedPhysicalCpuSession;
class NativeCpuScenePresentation;
class NativeLocalDraftCpuPreview final
{
public:
    struct Actor {
        std::string id,runtime_sha256,material_sha256,pose_fingerprint,cloth_driver_fingerprint,raw_cloth_fingerprint;
        std::array<float,3> feet{},origin{};
        float speed{},yaw{},pin_error{},max_displacement{},max_edge_strain{},mapped_strain{},min_capsule_clearance{};
        bool grounded{},published{},arrived{};
        unsigned support_changed{};
        std::uint64_t exposure_tick{},cloth_steps_at_exposure{},cloth_steps{};
        std::size_t pose_nodes{},cloth_vertices{};
        bool operator==(const Actor&) const=default;
    };
    // Value diagnostics only; opaque private epoch identity owns the actual
    // actor owner set, not a caller-provided numeric generation.
    class Frame {
    public:
        std::uint64_t tick{};
        std::string candidate_sha256;
        std::vector<Actor> actors;
        bool SameEpoch(const Frame& other)const{return source_&&source_==other.source_&&epoch_&&epoch_==other.epoch_;}
        bool SameSource(const Frame& other)const{return source_&&source_==other.source_;}
        bool RequiresExternalReview()const noexcept{return true;}
    private:
        friend class NativeLocalDraftCpuPreview;
        NativeLocalDraftPreviewSource::Ptr source_;
        std::shared_ptr<const void> epoch_;
    };
    struct Update {bool ok{};std::vector<Frame> completed;};
    static std::unique_ptr<NativeLocalDraftCpuPreview> Open(NativeLocalDraftPreviewSource::Ptr,std::string&);
    ~NativeLocalDraftCpuPreview();
    NativeLocalDraftCpuPreview(const NativeLocalDraftCpuPreview&)=delete;
    NativeLocalDraftCpuPreview& operator=(const NativeLocalDraftCpuPreview&)=delete;
    Update Advance(double seconds,float x,float z,bool paused,std::string& error);
    const std::optional<Frame>& LastCompleteFrame()const{return last_;}
    bool Poisoned()const;
private:
    friend class SceneRenderer;
    friend class NativeLocalDraftPreviewHost;
    std::int64_t KernelPidForHost() const;
    // Private renderer bridge to the actual immutable scheduler scene;
    // never derived from editable value diagnostics.
    std::shared_ptr<const NativeCpuScenePresentation> RetainedSceneForViewport()const;
    NativeLocalDraftCpuPreview(NativeLocalDraftPreviewSource::Ptr,std::unique_ptr<NativeVerifiedPhysicalCpuSession>);
    const NativeLocalDraftPreviewSource::Ptr source_;
    const std::unique_ptr<NativeVerifiedPhysicalCpuSession> session_;
    std::optional<Frame> last_;
    bool failed_{};
};
