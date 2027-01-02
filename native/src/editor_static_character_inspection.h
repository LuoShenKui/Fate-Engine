#pragma once

#include "native_static_character_inspection_source.h"
#include "native_static_character_revision_manifest.h"
#include "native_static_face_companion_verify.h"
#include "native_static_sculpt_comparison.h"
#include "native_edit_session.h"
#include "scene_renderer.h"

#include <functional>

// Editor-only isolated static preview. No Project/actor binding, no signing,
// and no mutation of the ordinary NativeEditSession. The owner of ordinary
// scene_ drives one transition per Draw, with no other scene producer.
class EditorStaticCharacterInspection final
{
public:
    enum class Phase { Idle, PendingEnter, Active, PendingRestore, RestoreBlocked,
        PendingCompareSwitch, CompareCandidate, PendingCompareRecovery, CompareRecoveryBlocked };
    enum class CompanionDisplay { Base, MarkedOff, MarkedKey };
    struct ComparisonFrame {
        std::uint16_t width{},height{};
        float azimuth{};
        unsigned scale{};
    };
    struct Frame
    {
        bgfx::TextureHandle color = BGFX_INVALID_HANDLE, raster_color = BGFX_INVALID_HANDLE;
        std::uint16_t width{},height{},raster_width{},raster_height{};
        unsigned raster_scale{};
    };
    using RestoreOrdinary=std::function<std::unique_ptr<SceneRenderer>(std::string&)>;

    Phase State()const noexcept{return phase_;}
    bool Busy()const noexcept{return phase_!=Phase::Idle;}
    const NativeStaticCharacterInspectionAsset* Asset()const noexcept{return sculpt_owner_?SculptAsset(sculpt_posed_):active_companion_!=CompanionDisplay::Base&&companion_owner_?&companion_owner_->MarkedAsset():(Revision()?&Revision()->Asset():asset_.get());}
    const NativeVerifiedStaticSculptComparison* SculptComparison()const noexcept{return sculpt_owner_.get();}
    bool ShowingSculptPosed()const noexcept{return sculpt_posed_;}
    const NativeVerifiedStaticCharacterRevision* Revision()const noexcept{return active_b_?comparison_owner_.get():revision_owner_.get();}
    const NativeVerifiedStaticCharacterRevision* RevisionA()const noexcept{return revision_owner_.get();}
    const NativeVerifiedStaticCharacterRevision* RevisionB()const noexcept{return comparison_owner_.get();}
    bool ShowingB()const noexcept{return active_b_;}
    const NativeStaticCharacterRevisionMetadata::Ptr& RevisionAMetadata()const noexcept{return revision_metadata_;}
    const NativeVerifiedStaticFaceCompanion* Companion()const noexcept{return companion_owner_.get();}
    CompanionDisplay ShowingCompanion()const noexcept{return active_companion_;}
    bool CompanionTransition()const noexcept{return companion_switch_;}
    const std::string& CompanionStatus()const noexcept{return companion_status_;}
    const std::string& ComparisonStatus()const noexcept{return comparison_status_;}
    const std::optional<ComparisonFrame>& LockedComparisonFrame()const noexcept{return switch_frame_;}
    const fate::static_character_inspection::MetricFrame* Framing()const noexcept{
        return sculpt_owner_?(sculpt_posed_?&sculpt_owner_->PosedFrame():&sculpt_owner_->NeutralFrame()):Revision()?&Revision()->Framing():(asset_?&framing_:nullptr);
    }
    const std::filesystem::path& SourcePath()const noexcept{return sculpt_owner_?sculpt_paths_[sculpt_posed_?1:0]:active_companion_!=CompanionDisplay::Base?companion_source_:(active_b_?comparison_source_:source_);}

    // Only the owning workspace may call: busy includes any other modal,
    // export, audition, Play, drag, character Creator or moving preview.
    bool Request(const NativeEditSession&,bool workspace_busy,const std::filesystem::path&,
        std::string_view expected_sha,const std::array<std::string,3>& material_names,
        std::array<float,3> pivot,float radius,std::string_view front,std::string& error);
    // Typed sealed artist revision, after explicit external path consent.
    // Full actual closure is verified again before exclusive entry.
    bool RequestRevision(const NativeEditSession&,bool workspace_busy,
        const NativeStaticCharacterRevisionMetadata::Ptr& selected,std::string& error);
    bool RequestSculptComparison(const NativeEditSession&,bool workspace_busy,
        const NativeStaticSculptComparisonMetadata::Ptr&,std::string_view approved,std::string& error);
    bool RequestSculptSlot(const NativeEditSession&,bool posed,float azimuth,unsigned raster_scale,std::string& error);
    // NEXT Draw only. Current source and original session checked before
    // releasing ordinary renderer. Failed static init schedules restore.
    bool Enter(const NativeEditSession&,bool workspace_busy,std::unique_ptr<SceneRenderer>& ordinary,std::string& error);
    // B is explicit immutable local review, only while A is the active
    // accepted typed artist snapshot. Identical metric frame, no autofit.
    bool RequestComparison(const NativeEditSession&,const NativeStaticCharacterRevisionMetadata::Ptr&,
        float azimuth,unsigned raster_scale,std::string& error);
    bool RequestCompareSlot(const NativeEditSession&,bool show_b,float azimuth,unsigned raster_scale,std::string& error);
    bool ClearComparison(std::string& error);
    // Explicit metadata consent and complete native verification retains the
    // companion CPU snapshot without changing the current Base A renderer.
    bool RequestCompanion(const NativeEditSession&,const NativeStaticFaceCompanionMetadata::Ptr&,
        std::string_view approved_marker_sha256,std::string& error);
    bool RequestCompanionDisplay(const NativeEditSession&,CompanionDisplay,float azimuth,unsigned raster_scale,std::string& error);
    bool ClearCompanion(std::string& error);
    // NEXT Draw only, after the previous outer bgfx frame. Full B closure
    // rechecked before retiring A on its initial switch. Recovery never
    // recreates a lost source from disk: it uses retained exact prior owner.
    void PrepareComparison(const NativeEditSession&,std::string& error);
    void RetryComparison()noexcept;
    // No destruction on the frame that drew the static texture. Caller
    // stops drawing it, and invokes Restore on a later Draw.
    void RequestReturn()noexcept;
    // Rebuild the SAME original session via normal prepare/fidelity/preview
    // path, never adopt/reload/replace Project. Callback must return a fully
    // prepared renderer or null. A failure remains occupied for explicit retry.
    bool Restore(const NativeEditSession&,std::unique_ptr<SceneRenderer>& ordinary,
        const RestoreOrdinary&,std::string& error);
    std::optional<Frame> Submit(std::uint16_t width,std::uint16_t height,float azimuth_degrees,
        unsigned raster_scale,std::string& error);
private:
    static bool OrdinaryRenderer(const SceneRenderer&)noexcept;
    static bool Eligible(const NativeEditSession&,bool workspace_busy,std::string&);
    bool SameSession(const NativeEditSession&)const;
    bool PrepareRenderer(const NativeStaticCharacterInspectionAsset&,std::string& error,const std::optional<NativeFaceKey>& key=std::nullopt);
    bool CompanionMatchesBase(const NativeVerifiedStaticFaceCompanion&)const noexcept;
    const NativeStaticCharacterInspectionAsset* CompanionAsset(CompanionDisplay)const noexcept;
    const NativeStaticCharacterInspectionAsset* SculptAsset(bool posed)const noexcept;
    void PrepareSculptSwitch(const NativeEditSession&,std::string& error);
    void PrepareCompanionSwitch(const NativeEditSession&,std::string& error);
    void DropCompanion()noexcept;
    bool MatchesMetric(const NativeStaticCharacterRevisionMetadata&)const noexcept;
    bool MatchesCurrentFrame(float azimuth,unsigned scale)const noexcept;
    void ComparisonFailed(std::string_view error);
    std::optional<Frame> SubmitFrame(const NativeStaticCharacterInspectionAsset&,std::uint16_t,std::uint16_t,float,unsigned,std::string&);
    void DropStatic()noexcept;
    void Clear()noexcept;

    Phase phase_{Phase::Idle};
    const NativeEditSession* edit_{};
    std::filesystem::path project_,source_;
    std::size_t revision_{};
    std::optional<std::size_t> selected_;
    std::string recipe_sha_,scene_sha_,source_bytes_;
    fate::static_character_inspection::MetricFrame framing_{};
    // Declaration order matters: renderer borrows both immutable asset and
    // ramp. Destroy renderer and targets before asset/profile release.
    NativeStaticCharacterInspectionAsset::Ptr asset_;
    NativeStaticSculptComparisonMetadata::Ptr sculpt_metadata_; // pending entry only
    NativeVerifiedStaticSculptComparison::Ptr sculpt_owner_;
    std::array<std::filesystem::path,2> sculpt_paths_{};
    std::string sculpt_approved_;
    bool sculpt_posed_{},sculpt_target_posed_{},sculpt_first_frame_{};

    NativeStaticCharacterRevisionMetadata::Ptr revision_metadata_;
    NativeVerifiedStaticCharacterRevision::Ptr revision_owner_;
    NativeStaticCharacterRevisionMetadata::Ptr comparison_metadata_;
    NativeVerifiedStaticCharacterRevision::Ptr comparison_owner_;
    std::filesystem::path comparison_source_;
    NativeStaticFaceCompanionMetadata::Ptr companion_metadata_; // retained until first actual marked-frame adoption
    NativeVerifiedStaticFaceCompanion::Ptr companion_owner_;
    std::filesystem::path companion_source_;
    std::string companion_approved_,companion_status_;
    CompanionDisplay active_companion_{CompanionDisplay::Base},target_companion_{CompanionDisplay::Base};
    bool companion_switch_{};
    bool active_b_{},target_b_{},recovering_{};
    std::optional<ComparisonFrame> last_frame_,switch_frame_;
    std::string comparison_status_;
    std::optional<NativeFidelityProfile> style_;
    std::unique_ptr<SceneViewportTarget> raster_,logical_;
    std::unique_ptr<SceneRenderer> renderer_;
};
