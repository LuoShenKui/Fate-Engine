#pragma once

#include <bgfx/bgfx.h>

#include <array>
#include <cstdint>
#include <optional>
#include <memory>
#include <span>
#include <utility>

#include "door_pose.h"
#include "character_gpu.h"
#include "anime_ramp.h"
#include "native_owned_fidelity_grade.h"
#include "native_reviewed_inspection_binding.h"
#include "door_use_feedback.h"
#include "player_camera.h"
#include "scene_viewport_target.h"
#include "native_smear_attachment.h"
#include "native_ribbon_history.h"
#include "native_render_actor_slots.h"
#include "native_npr_pass_schedule.h"
#include "native_dynamic_world_shadow.h"

struct SceneGeometry;
class NativeActorPhysicalPresentation;
class NativeCpuScenePresentation;
class NativeLocalDraftCpuPreview;
class NativeLocalDraftPreviewSource;

class SceneRenderer
{
    friend class NativeReviewedSoleTrace; // Editor-only exact final published pose/actor transform diagnostic.
    friend class EditorStaticCharacterInspection; // same exclusive Editor-only static initialization.
    friend class NativeStaticCharacterInspectionCapture; // contained Editor-only offscreen source inspection.
    bool InitializeStaticCharacterInspection(const NativeStaticCharacterInspectionAsset&,std::string& error);
    friend class NativeLocalDraftPreviewHost; // Editor-only contained local preview host, no public source handle.
    friend class NativeGenericTexturedRasterEvidence; // private exact abstract texture test only.
    friend class NativeLocalDraftViewportEvidence; // Integration-test private raster/point-copy evidence only, never UI/Play.
    friend class NativePresentedBodySkinAudit; // Editor-only read-only diagnostic; no runtime work.
    friend class EditorGenericCreatorInspection; // Optional reviewed generic scale A/B base-stream witness.
public:
    SceneRenderer() = default;
    ~SceneRenderer();
    SceneRenderer(const SceneRenderer&) = delete;
    SceneRenderer& operator=(const SceneRenderer&) = delete;

    bool Initialize(const SceneGeometry& geometry, bool verify_pixels, bool allow_empty = false);
    void Submit(int width, int height, bool draw_window);
    // Exclusive, synchronous technical raster diagnostic; no Project binding.
    // Must be initialized before any other SceneRenderer in the process.
    bool InitializeTrioDiagnostic(const SceneGeometry& geometry);
    struct TrioActorSubmission
    {
        std::string_view id;
        unsigned owner_slot{};
        CharacterGpu* actor{};
        std::array<float,3> position{};
        float yaw{};
        bool reveal=true;
    };
    using TrioPixel=std::array<std::uint8_t,4>;
    // Exactly two external independent poses (slot2 and slot3) plus primary.
    // Internally owns all depth/color/readback targets and drains before return.
    std::optional<std::vector<TrioPixel>> CaptureTrioDiagnostic(std::span<const TrioActorSubmission> peers,
        std::uint16_t width,std::uint16_t height,bool primary_reveal,std::string& error);

    using TrioStereoPixels=std::array<std::vector<TrioPixel>,2>;
    // CurrentCamera is the common observer, not an already offset eye.
    // Fixed human-like 64mm IPD, parallel views, 60deg vertical FOV,
    // two independently owned eye targets and one synchronous frame.
    std::optional<TrioStereoPixels> CaptureTrioStereoDiagnostic(std::span<const TrioActorSubmission> peers,
        std::uint16_t width,std::uint16_t height,bool primary_reveal,std::string& error);

    // Regular nonblocking owned viewport producer. Fixed registered actors
    // and caller-owned frame advance; no Project/session admission yet.
    // completed_frame must be the caller's most recent actual bgfx::frame().
    bool InitializeOwnedTrioViewport(const SceneGeometry& geometry,std::uint32_t completed_frame);
    // Explicit dry developer tagged hard-depth inspection only. No physical
    // owner, casting, selected Fidelity or verified scene promotion.
    bool InitializeOwnedTrioSupersampleTaggedDiagnosticViewport(const SceneGeometry&,std::uint32_t completed_frame,std::string& error);
    // Separate physical capability. Requires the coordinator's immutable
    // exact three-owner snapshot, not caller-authored raw cloth spans.
    bool InitializeOwnedTrioPhysicalViewport(const SceneGeometry& geometry,std::uint32_t completed_frame);
    bool BindOwnedTrioPhysicalActors(std::shared_ptr<const NativeActorPhysicalPresentation> snapshot,std::string& error);
    bool PublishOwnedTrioPhysicalPresentation(std::shared_ptr<const NativeActorPhysicalPresentation> snapshot,std::string& error);
    // Explicit technical scene only; geometry from scheduler-owned immutable
    // source, not arbitrary caller geometry or signed-closure assertion.
    bool InitializeOwnedTrioTechnicalSceneViewport(std::shared_ptr<const NativeCpuScenePresentation> snapshot,
        std::uint32_t completed_frame,std::string& error);
    bool PublishOwnedTrioTechnicalScene(std::shared_ptr<const NativeCpuScenePresentation> snapshot,std::string& error);
    // Explicit unsigned grade-only diagnostic, never selected Fidelity admission.
    bool InitializeOwnedTrioTechnicalGradeViewport(std::shared_ptr<const NativeCpuScenePresentation>,
        const NativeFidelityProfile&,std::uint32_t completed_frame,std::string& error);
    // Explicit unsigned static-only existing scene-shadow receiver diagnostic.
    bool InitializeOwnedTrioTechnicalStaticShadowViewport(std::shared_ptr<const NativeCpuScenePresentation>,
        const NativeFidelityProfile&,std::uint32_t completed_frame,std::string& error);
    bool InitializeOwnedTrioTechnicalActorCastViewport(std::shared_ptr<const NativeCpuScenePresentation>,
        const NativeFidelityProfile&,std::uint32_t completed_frame,std::string& error);
    // Explicit unsigned 2x linear resolve + actual C caster diagnostic.
    bool InitializeOwnedTrioTechnicalSupersampleViewport(std::shared_ptr<const NativeCpuScenePresentation>,
        const NativeFidelityProfile&,std::uint32_t completed_frame,std::string& error);
    bool PublishOwnedTrioTechnicalGradedScene(std::shared_ptr<const NativeCpuScenePresentation>,
        NativeOwnedGradeSelection,std::string_view mood,std::string& error);
    // Optional reviewed inspection only: explicit unsigned grade policy on
    // actual verified CPU scene and actor session epoch. Never full Fidelity.
    bool InitializeOwnedTrioReviewedInspectionViewport(std::shared_ptr<const NativeCpuScenePresentation>,
        NativeReviewedInspectionBinding::Policy,std::uint32_t completed_frame,std::string& error);
    bool PublishOwnedTrioReviewedInspectionScene(std::shared_ptr<const NativeCpuScenePresentation>,
        NativeOwnedGradeSelection,std::string_view mood,std::string& error);
    // Explicit new opaque dynamic-world shadow capability, never a signed
    // profile migration. Requires a fresh complete-scene unsigned grade
    // world-shadow renderer; exact signed and legacy remain unchanged.
    bool EnableOwnedDynamicWorldShadows(std::string& error);
    // Explicit reviewed 1x host presentation, not full signed Fidelity.
    // Only an actually acknowledged old front can issue an opaque ticket.
    class OwnedTrioWindowTicket final
    {
    public:
        std::uint64_t Revision()const{return revision_;}
        std::uint32_t SourceFrame()const{return source_frame_;}
        std::uint16_t Width()const{return width_;}
        std::uint16_t Height()const{return height_;}
        OwnedTrioWindowTicket(const OwnedTrioWindowTicket&)=delete;
        OwnedTrioWindowTicket& operator=(const OwnedTrioWindowTicket&)=delete;
    private:
        friend class SceneRenderer;
        OwnedTrioWindowTicket(std::uint64_t revision,std::uint32_t source_frame,std::uint16_t width,std::uint16_t height)
            :revision_(revision),source_frame_(source_frame),width_(width),height_(height){}
        const std::uint64_t revision_;
        const std::uint32_t source_frame_;
        const std::uint16_t width_,height_;
    };
    using OwnedTrioWindowTicketPtr=std::shared_ptr<const OwnedTrioWindowTicket>;
    struct OwnedTrioWindowReceipt
    {
        std::uint64_t revision{};
        std::uint32_t source_frame{},present_frame{};
        std::uint16_t width{},height{};
    };
    // Trusted actual host initializes the linear/sRGB native swapchain
    // using NativeWindowPresentation::LinearScene. No fallback scaling,
    // no raw texture, and no pending candidate reaches this compositor.
    bool EnableOwnedTrioReviewedWindowPresentation(std::string& error);
    OwnedTrioWindowTicketPtr CommittedOwnedTrioWindowTicket()const{return owned_trio_committed_window_ticket_;}
    std::optional<OwnedTrioWindowReceipt> SubmitOwnedTrioCommittedWindow(const OwnedTrioWindowTicketPtr&,
        std::uint16_t width,std::uint16_t height,std::string& error);
    std::optional<OwnedTrioWindowReceipt> LastAcknowledgedOwnedTrioWindow()const{return owned_trio_acknowledged_window_;}
    bool OwnedTrioPhysicalPoisoned() const {return owned_trio_physical_poisoned_;}
    struct OwnedTrioPeerAsset
    {
        std::string_view id;
        unsigned owner_slot{};
        const SkinnedCharacter* asset{};
    };
    bool BindOwnedTrioPeers(std::span<const OwnedTrioPeerAsset> peers);
    struct OwnedTrioPose
    {
        std::string_view id;
        unsigned owner_slot{};
        std::span<const CharacterMatrix> pose;
        std::span<const CharacterExpressionAmount> expression;
        std::array<float,3> position{};
        float yaw{};
        std::array<float,3> exposure{1.F,1.F,1.F};
        bool reveal=true;
    };
    bool PublishOwnedTrioPresentation(std::span<const OwnedTrioPose> poses,std::string& error);
    struct OwnedTrioPhysicalEvidence
    {
        std::shared_ptr<const NativeActorPhysicalPresentation> source;
        // GPU slot order: primary, then lexically sorted additional IDs.
        std::array<std::string,3> ids;
        std::array<std::uint64_t,3> exposure_ticks{};
        std::array<CharacterGpu::OwnedPhysicalGarmentWitness,3> garment;
        // Six directed garment -> peer signed body surface measurements,
        // in stable nested slot order (i!=j). Not a collision solver.
        std::array<CharacterGpu::PeerGarmentContact,6> peer_body;
    };
    // Borrowed candidate may be sampled by a later view of THIS frame.
    // Committed front remains valid until a newer committed frame; no caller
    // may keep an old borrowed handle across subsequent submissions.
    struct OwnedTrioViewportReceipt
    {
        bgfx::TextureHandle color=BGFX_INVALID_HANDLE;
        std::uint16_t width{},height{};
        std::uint64_t revision{};
        std::uint32_t frame{}; // actual next caller frame acknowledgement
        std::shared_ptr<const OwnedTrioPhysicalEvidence> physical; // null for existing dry route
        std::shared_ptr<const NativeCpuScenePresentation> technical_scene; // null for old modes
        NativeOwnedFidelityGradePlan::Ptr technical_grade;
        std::array<std::array<float,3>,3> technical_owner_exposure{};
        bool dynamic_world_shadow_active{};
        std::size_t dynamic_world_shadow_door_count{};
        std::optional<std::array<float,6>> dynamic_world_shadow_fit;
        bool technical_static_shadow_active{},technical_static_shadow_rebuilt{};
        std::uint16_t technical_static_shadow_depth=bgfx::kInvalidHandle;
        std::uint64_t technical_static_shadow_build_count{};
        bool technical_actor_cast_active{};
        std::array<bool,3> technical_actor_cast_rebuilt{};
        std::array<std::uint16_t,3> technical_actor_cast_depth{};
        std::array<std::uint64_t,3> technical_actor_cast_build_count{};
        NativeReviewedInspectionBinding::Ptr reviewed_binding;
        NativeReviewedInspectionBinding::Prepared reviewed_inspection;
        std::array<std::array<float,3>,3> reviewed_owner_exposure{};
        bool technical_supersample_active{},technical_supersample_tagged_diagnostic{};
        std::uint16_t raster_width{},raster_height{};
    };
    // Same-frame diagnostic only: borrowed high-resolution raster and its
    // actual framebuffer attachments. Not a committed front or persistent
    // sampling handle. Unavailable after real caller acknowledgement.
    enum class OwnedTrioAttachmentRole {Front,LogicalScratch,Raster,Hard0,Hard1,Hard2,StaticShadow,Caster0,Caster1,Caster2};
    struct OwnedTrioAttachmentWitness {
        OwnedTrioAttachmentRole role{};
        std::uint16_t framebuffer{},color{},depth{},width{},height{};
        bgfx::TextureFormat::Enum color_format{},depth_format{};
        unsigned samples{};
    };
    struct OwnedTrioRasterWitness {
        std::uint32_t frame{};
        std::uint16_t width{},height{};
        bgfx::TextureHandle color=BGFX_INVALID_HANDLE;
        std::array<OwnedTrioAttachmentWitness,10> attachments{};
        unsigned count{};
    };
    std::optional<OwnedTrioRasterWitness> InspectPendingOwnedTrioRaster() const {
        return owned_trio_pending_receipt_&&!owned_trio_failed_?owned_trio_pending_raster_:std::nullopt;
    }
    std::optional<OwnedTrioViewportReceipt> SubmitOwnedTrioViewport(std::uint16_t width,std::uint16_t height,std::string& error);
    // Trusted caller must acknowledge EACH real bgfx::frame() exactly once,
    // including idle/drain frames. Never pass a fabricated next token: frame
    // arithmetic rejects stale/skipped tokens but cannot prove the GPU call.
    // adopt=false or any poisoned batch leaves prior committed color intact.
    bool AcknowledgeOwnedTrioFrame(std::uint32_t frame,bool adopt);
    std::optional<OwnedTrioViewportReceipt> CommittedOwnedTrioViewport() const {return owned_trio_front_receipt_;}
    bool OwnedTrioFrameFailed() const {return owned_trio_failed_;}
    // Read-only diagnostic of actual resident/staged handles/revisions,
    // not an accepted presentation receipt or committed pose snapshot.
    struct OwnedTrioResourceWitness
    {
        std::string id;
        unsigned owner_slot{};
        std::uint64_t pose_revision{};
        std::vector<std::uint16_t> streams,indices,textures;
    };
    std::optional<std::array<OwnedTrioResourceWitness,3>> InspectOwnedTrioResources() const;
    // Explicit reviewed bounded1..4 route only. No dummy actors, no legacy
    // trio receipt, no shadows, tagged hard-depth, stereo, 2x or window.
    struct OwnedBoundedPhysicalEvidence {
        std::shared_ptr<const NativeActorPhysicalPresentation> source;
        std::vector<std::string> ids;
        std::vector<std::uint64_t> exposure_ticks;
        std::vector<CharacterGpu::OwnedPhysicalGarmentWitness> garment;
        std::vector<CharacterGpu::PeerGarmentContact> peer_body; // i!=j, stable nested slot order
    };
    struct OwnedBoundedShadowFit {
        std::array<float,16> transform{};
        float bias{};
        std::uint16_t width{},height{};
        bgfx::TextureFormat::Enum depth_format{};
        std::uint64_t build_count{};
        bool operator==(const OwnedBoundedShadowFit&)const=default;
    };
    struct OwnedBoundedViewportReceipt {
        bgfx::TextureHandle color=BGFX_INVALID_HANDLE;
        std::uint16_t width{},height{};
        std::uint64_t revision{};
        std::uint32_t frame{};
        std::shared_ptr<const OwnedBoundedPhysicalEvidence> physical;
        NativeReviewedInspectionBinding::Ptr reviewed_binding;
        NativeReviewedInspectionBinding::Prepared reviewed_inspection;
        std::vector<std::array<float,3>> reviewed_owner_exposure;
        bool static_shadow_active{},static_shadow_rebuilt{},actor_cast_active{};
        std::uint64_t static_shadow_build_count{};
        std::uint16_t static_shadow_depth=bgfx::kInvalidHandle;
        std::vector<bool> actor_cast_rebuilt;
        std::vector<std::uint64_t> actor_cast_build_count;
        std::vector<std::uint16_t> actor_cast_depth;
        // Value witnesses of actual queued map fits, not raw sampling handles.
        std::optional<OwnedBoundedShadowFit> static_fit;
        std::optional<std::array<float,6>> static_shadow_bounds;
        std::vector<OwnedBoundedShadowFit> actor_cast_fit;
    };
    bool InitializeOwnedBoundedReviewedShadowViewport(std::shared_ptr<const NativeCpuScenePresentation>,
        std::uint32_t completed_frame,std::string& error);
    bool InitializeOwnedBoundedReviewedInspectionViewport(std::shared_ptr<const NativeCpuScenePresentation>,
        std::uint32_t completed_frame,std::string& error);
    bool PublishOwnedBoundedReviewedInspectionScene(std::shared_ptr<const NativeCpuScenePresentation>,
        NativeOwnedGradeSelection,std::string_view,std::string& error);
    std::optional<OwnedBoundedViewportReceipt> SubmitOwnedBoundedViewport(std::uint16_t width,std::uint16_t height,std::string& error);
    bool AcknowledgeOwnedBoundedFrame(std::uint32_t frame,bool adopt);
    std::optional<OwnedBoundedViewportReceipt> CommittedOwnedBoundedViewport() const {return owned_local_draft_binding_?std::nullopt:owned_bounded_front_;}
    // Editor-only local draft preview identity. No raw Project, pose, color
    // handle, reviewed authority, or Play admission escapes in this receipt.
    struct LocalDraftViewportActor {
        std::string id;
        std::uint64_t exposure_tick{},pose_revision{};
        std::size_t final_garment_vertices{};
        std::size_t signed_pairs{},full_body_pairs{};
        std::array<float,3> exposure{};
        bool operator==(const LocalDraftViewportActor&)const=default;
    };
    struct LocalDraftViewportReceipt {
        std::string candidate_sha256,selected_id;
        std::uint64_t tick{},revision{};
        std::uint32_t frame{};
        std::uint16_t width{},height{};
        bool omitted_runtime_supersample{},omitted_msaa{},omitted_static_shadows{},omitted_actor_cast{};
        std::vector<LocalDraftViewportActor> actors;
        std::vector<std::size_t> directed_peer_pairs;
        bool RequiresExternalReview()const noexcept{return true;}
        bool SameEpoch(const LocalDraftViewportReceipt& other)const{return source_&&source_==other.source_&&epoch_&&epoch_==other.epoch_;}
    private:
        friend class SceneRenderer;
        std::shared_ptr<const NativeLocalDraftPreviewSource> source_;
        std::shared_ptr<const void> epoch_;
    };
    bool InitializeOwnedLocalDraftViewport(const NativeLocalDraftCpuPreview&,std::uint32_t completed_frame,std::string& error);
    bool PublishOwnedLocalDraftViewport(const NativeLocalDraftCpuPreview&,std::string& error);
    std::optional<LocalDraftViewportReceipt> SubmitOwnedLocalDraftViewport(std::uint16_t width,std::uint16_t height,std::string& error);
    bool AcknowledgeOwnedLocalDraftFrame(std::uint32_t frame,bool adopt);
    const std::optional<LocalDraftViewportReceipt>& CommittedOwnedLocalDraftViewport()const{return owned_local_draft_front_;}

    // Distinct local-only committed presentation identity. No raw handles,
    // reviewed ticket conversion or window authority before a real frame ACK.
    class LocalDraftWindowTicket final {
    public:
        std::uint64_t Revision()const{return revision_;}
        std::uint64_t Tick()const{return tick_;}
        std::uint32_t SourceFrame()const{return frame_;}
        std::uint16_t Width()const{return width_;}
        std::uint16_t Height()const{return height_;}
        bool RequiresExternalReview()const noexcept{return true;}
        LocalDraftWindowTicket(const LocalDraftWindowTicket&)=delete;
        LocalDraftWindowTicket& operator=(const LocalDraftWindowTicket&)=delete;
    private:
        friend class SceneRenderer;
        LocalDraftWindowTicket(std::shared_ptr<const NativeLocalDraftPreviewSource> source,
            std::shared_ptr<const void> epoch,const LocalDraftViewportReceipt& r)
            :source_(std::move(source)),epoch_(std::move(epoch)),revision_(r.revision),tick_(r.tick),frame_(r.frame),width_(r.width),height_(r.height){}
        const std::shared_ptr<const NativeLocalDraftPreviewSource> source_;
        const std::shared_ptr<const void> epoch_;
        const std::uint64_t revision_,tick_;
        const std::uint32_t frame_;
        const std::uint16_t width_,height_;
    };
    using LocalDraftWindowTicketPtr=std::shared_ptr<const LocalDraftWindowTicket>;
    struct LocalDraftWindowReceipt {
        LocalDraftWindowTicketPtr ticket;
        std::uint32_t present_frame{};
        // This means queued to an actual backbuffer, never OS acceptance.
        bool window{};
        bool RequiresExternalReview()const noexcept{return true;}
    };
    bool EnableOwnedLocalDraftWindowPresentation(std::string& error);
    LocalDraftWindowTicketPtr CommittedOwnedLocalDraftWindowTicket()const{return owned_local_draft_window_ticket_;}
    std::optional<LocalDraftWindowReceipt> SubmitOwnedLocalDraftCommittedWindow(const LocalDraftWindowTicketPtr&,
        std::uint16_t width,std::uint16_t height,std::string& error);
    std::optional<LocalDraftWindowReceipt> LastAcknowledgedOwnedLocalDraftWindow()const{
        return owned_local_draft_window_ack_&&owned_local_draft_window_ack_->window?owned_local_draft_window_ack_:std::nullopt;
    }

    std::optional<std::vector<OwnedTrioResourceWitness>> InspectOwnedBoundedResources() const;
    // Separate opaque ticket for the real variable physical 1x/no-shadow
    // front. Ticket identity is renderer-local and issued only on actual
    // caller frame acknowledgement. No raw texture in this window API.
    class OwnedBoundedWindowTicket final
    {
    public:
        std::uint64_t Revision()const{return revision_;}
        std::uint32_t SourceFrame()const{return source_frame_;}
        std::uint16_t Width()const{return width_;}
        std::uint16_t Height()const{return height_;}
        OwnedBoundedWindowTicket(const OwnedBoundedWindowTicket&)=delete;
        OwnedBoundedWindowTicket& operator=(const OwnedBoundedWindowTicket&)=delete;
    private:
        friend class SceneRenderer;
        OwnedBoundedWindowTicket(std::uint64_t revision,std::uint32_t source_frame,std::uint16_t width,std::uint16_t height)
            :revision_(revision),source_frame_(source_frame),width_(width),height_(height){}
        const std::uint64_t revision_;
        const std::uint32_t source_frame_;
        const std::uint16_t width_,height_;
    };
    using OwnedBoundedWindowTicketPtr=std::shared_ptr<const OwnedBoundedWindowTicket>;
    struct OwnedBoundedWindowReceipt
    {
        std::uint64_t revision{};
        std::uint32_t source_frame{},present_frame{};
        std::uint16_t width{},height{};
    };
    // Enabling establishes ticket capability only, not an actual OS window.
    // The caller supplies a real linear/sRGB swapchain, queues the previous
    // committed front BEFORE the next producer, then advances one frame and
    // calls AcknowledgeOwnedBoundedFrame. A resize needs a fresh matching front.
    bool EnableOwnedBoundedReviewedWindowPresentation(std::string& error);
    OwnedBoundedWindowTicketPtr CommittedOwnedBoundedWindowTicket()const{return owned_bounded_committed_window_ticket_;}
    std::optional<OwnedBoundedWindowReceipt> SubmitOwnedBoundedCommittedWindow(const OwnedBoundedWindowTicketPtr&,
        std::uint16_t width,std::uint16_t height,std::string& error);
    std::optional<OwnedBoundedWindowReceipt> LastAcknowledgedOwnedBoundedWindow()const{return owned_bounded_acknowledged_window_;}

    // Independent dry tagged technical route. Assets remain strongly owned
    // by their loaded source; this does not mint a verified physical owner.
    struct OwnedBoundedTaggedAsset {
        std::string_view id;
        unsigned owner_slot{};
        std::shared_ptr<const SkinnedCharacter> asset;
    };
    struct OwnedBoundedTaggedViewportReceipt {
        bgfx::TextureHandle color=BGFX_INVALID_HANDLE;
        std::uint16_t width{},height{};
        std::uint64_t revision{};
        std::uint32_t frame{};
        std::vector<std::string> ids;
        std::vector<std::uint64_t> pose_revisions;
        std::vector<std::uint16_t> hard_depth,hard_framebuffer;
        std::vector<bool> reveal;
    };
    bool InitializeOwnedBoundedTaggedDiagnosticViewport(const SceneGeometry&,std::span<const OwnedBoundedTaggedAsset>,
        std::uint32_t completed_frame,std::string& error);
    bool PublishOwnedBoundedTaggedPresentation(std::span<const OwnedTrioPose>,std::string& error);
    std::optional<OwnedBoundedTaggedViewportReceipt> SubmitOwnedBoundedTaggedViewport(std::uint16_t width,std::uint16_t height,std::string& error);
    bool AcknowledgeOwnedBoundedTaggedFrame(std::uint32_t frame,bool adopt);
    std::optional<OwnedBoundedTaggedViewportReceipt> CommittedOwnedBoundedTaggedViewport()const{return owned_tagged_front_;}
    std::optional<std::vector<OwnedTrioResourceWitness>> InspectOwnedBoundedTaggedResources()const;
    // Separate actual verified bounded CPU physical source + tagged GPU
    // route. Inherited raster fields are queued historical witnesses only;
    // the physical evidence/grade identify the exact sealed source epoch.
    struct OwnedBoundedTaggedReveal {
        std::string_view id;
        unsigned owner_slot{};
        bool reveal{};
    };
    struct OwnedBoundedTaggedShadowWitness {
        bool static_shadow_active{},static_shadow_rebuilt{},actor_cast_active{};
        std::uint64_t static_shadow_build_count{};
        std::uint16_t static_shadow_depth=bgfx::kInvalidHandle;
        std::optional<OwnedBoundedShadowFit> static_fit;
        std::optional<std::array<float,6>> static_shadow_bounds;
        std::vector<bool> actor_cast_rebuilt;
        std::vector<std::uint64_t> actor_cast_build_count;
        std::vector<std::uint16_t> actor_cast_depth;
        std::vector<OwnedBoundedShadowFit> actor_cast_fit;
    };
    enum class OwnedBoundedTaggedAttachmentRole {Front,LogicalScratch,Raster,Hard0,Hard1,Hard2,Hard3,StaticShadow,Caster0,Caster1,Caster2,Caster3};
    struct OwnedBoundedTaggedAttachmentWitness {
        OwnedBoundedTaggedAttachmentRole role{};
        std::uint16_t framebuffer{},color{},depth{},width{},height{};
        bgfx::TextureFormat::Enum color_format{},depth_format{};
        unsigned samples{};
    };
    // Borrowed raw producer handle only while this exact candidate is queued;
    // no raw borrow survives actual caller acknowledgement or target reuse.
    struct OwnedBoundedTaggedRasterWitness {
        std::uint32_t frame{};
        std::uint16_t width{},height{};
        bgfx::TextureHandle color=BGFX_INVALID_HANDLE;
        std::array<OwnedBoundedTaggedAttachmentWitness,12> attachments{};
        unsigned count{};
    };
    struct OwnedBoundedTaggedPhysicalViewportReceipt : OwnedBoundedTaggedViewportReceipt {
        std::shared_ptr<const OwnedBoundedPhysicalEvidence> physical;
        NativeReviewedInspectionBinding::Ptr reviewed_binding;
        NativeReviewedInspectionBinding::Prepared reviewed_inspection;
        std::vector<std::array<float,3>> reviewed_owner_exposure;
        // Only the explicit combined Base policy supplies actual shadow
        // evidence. Historical map IDs never grant a future sampling borrow.
        std::optional<OwnedBoundedTaggedShadowWitness> shadows;
        bool supersample_active{};
        std::uint16_t raster_width{},raster_height{};
    };
    bool InitializeOwnedBoundedTaggedPhysicalShadowSupersampleViewport(std::shared_ptr<const NativeCpuScenePresentation>,
        std::uint32_t completed_frame,std::string& error);
    std::optional<OwnedBoundedTaggedRasterWitness> InspectPendingOwnedBoundedTaggedRaster() const {
        return owned_tagged_physical_pending_&&!owned_trio_failed_?owned_bounded_tagged_pending_raster_:std::nullopt;
    }
    bool InitializeOwnedBoundedTaggedPhysicalShadowViewport(std::shared_ptr<const NativeCpuScenePresentation>,
        std::uint32_t completed_frame,std::string& error);
    bool InitializeOwnedBoundedTaggedPhysicalViewport(std::shared_ptr<const NativeCpuScenePresentation>,
        std::uint32_t completed_frame,std::string& error);
    bool PublishOwnedBoundedTaggedPhysicalScene(std::shared_ptr<const NativeCpuScenePresentation>,
        NativeOwnedGradeSelection,std::string_view,std::span<const OwnedBoundedTaggedReveal>,std::string& error);
    std::optional<OwnedBoundedTaggedPhysicalViewportReceipt> SubmitOwnedBoundedTaggedPhysicalViewport(
        std::uint16_t width,std::uint16_t height,std::string& error);
    bool AcknowledgeOwnedBoundedTaggedPhysicalFrame(std::uint32_t frame,bool adopt);
    std::optional<OwnedBoundedTaggedPhysicalViewportReceipt> CommittedOwnedBoundedTaggedPhysicalViewport()const{return owned_tagged_physical_front_;}
    std::optional<std::vector<OwnedTrioResourceWitness>> InspectOwnedBoundedTaggedPhysicalResources()const;



    struct OwnedTrioTargetWitness
    {
        std::array<std::uint16_t,2> color,framebuffer;
        std::array<std::uint16_t,3> hard_depth,hard_framebuffer;
    };
    std::optional<OwnedTrioTargetWitness> InspectOwnedTrioTargets() const;
    // Submit the same scene to a panel-owned render target. Sample the returned
    // borrowed color in a later view, once per frame; do not resize/destroy the
    // target between scene submission and the consumer's submission.
    static constexpr bgfx::ViewId viewport_view = fate::npr::viewport_color;
    // The editor can request 2x rasterization while keeping single-sample depth.
    // The caller resolves to the original logical size only if the target is 2x.
    bgfx::TextureHandle SubmitViewport(SceneViewportTarget& target, std::uint32_t width, std::uint32_t height,
        bool supersample_preview = false,
        std::vector<CharacterGpu::CameraMorphEvaluation>* evaluations = nullptr,
        bool runtime_request = false);
    // Dedicated runtime-window 2x producer slots and depth ownership. Never
    // overwrite the ordinary editor/diagnostic viewport in the same graphics
    // frame. Returned raster is borrowed; caller targets must remain distinct.
    bgfx::TextureHandle SubmitWindowRasterViewport(SceneViewportTarget& target,
        std::uint32_t width,std::uint32_t height);
    // Explicit bounded two-instance preview. Caller owns the independent second
    // GPU instance and its immutable asset/pose for this frame; no project binding yet.
    struct ActorPairSubmission
    {
        CharacterGpu* actor{};
        std::array<float,3> position{};
        float yaw{};
        bool reveal=true;
        bool casts_shadow=true;
    };
    static constexpr bgfx::ViewId actor_pair_scene_view=fate::npr::pair_color;
    // Owned instance for original scene viewport. Asset lifetime remains with
    // the project, and its pose/exposure are independent of the primary.
    bool SetAdditionalActor(std::string_view actor_id,const SkinnedCharacter& asset,std::array<float,3> position,float yaw);
    bool SetAdditionalActorPose(std::string_view actor_id,std::span<const CharacterMatrix> pose);
    // Value-only legacy peer pose witness, never an owned-mode staging row.
    std::optional<std::vector<CharacterMatrix>> SnapshotAdditionalActorPublishedPose(std::string_view actor_id) const
    {return !owned_trio_mode_&&OwnsPeer(actor_id)?additional_actor_->SnapshotPublishedPose():std::nullopt;}
    bool SetAdditionalActorPoseExpression(std::string_view actor_id,std::span<const CharacterMatrix> pose,std::span<const CharacterExpressionAmount> mix);
    bool SetAdditionalActorGarmentSimulation(std::string_view actor_id,std::size_t contact,std::span<const std::array<float,3>> positions);
    const std::vector<fate::npr::GarmentContactResult>* AdditionalActorGarmentContactResults(std::string_view actor_id) const
    {return OwnsPeer(actor_id)?&additional_actor_->GarmentContactResults():nullptr;}
    NativeRenderActorSlots::Role ActorRole(std::string_view actor_id) const {return actor_slots_.Find(actor_id,draw_character_);}
    bool PlaceAdditionalActor(std::string_view actor_id,std::array<float,3> position,float yaw);
    std::optional<std::array<std::vector<CharacterGpu::PeerGarmentContact>,2>> MeasurePairGarmentContacts() const
    {
        if(!draw_character_||!additional_actor_)return {};
        auto a=character_.MeasurePeerGarmentContacts(*additional_actor_,character_position_,character_yaw_,
            additional_binding_.position,additional_binding_.yaw);
        auto b=additional_actor_->MeasurePeerGarmentContacts(character_,additional_binding_.position,additional_binding_.yaw,
            character_position_,character_yaw_);
        if(!a||!b)return {};
        return std::array{std::move(*a),std::move(*b)};
    }
    // Synthetic placement of the actual published geometry used only to prove
    // sensitivity of the audit. No scene, renderer or physics state changes.
    std::optional<std::array<std::vector<CharacterGpu::PeerGarmentContact>,2>>
    MeasurePairGarmentPositiveControl(float relative_x,float relative_z,float relative_yaw) const
    {
        if(!draw_character_||!additional_actor_)return {};
        auto position=character_position_;
        position[0]+=relative_x;position[2]+=relative_z;
        const auto yaw=character_yaw_+relative_yaw;
        auto a=character_.MeasurePeerGarmentContacts(*additional_actor_,character_position_,character_yaw_,position,yaw);
        auto b=additional_actor_->MeasurePeerGarmentContacts(character_,position,yaw,character_position_,character_yaw_);
        if(!a||!b)return {};
        return std::array{std::move(*a),std::move(*b)};
    }
    bool AdditionalActorSubmissionFailed() const {return additional_submission_failed_;}
    // Explicit frame-level failure, never silently fall back to legacy order.
    bool EyeOverlaySubmissionFailed() const {return eye_overlay_submission_failed_;}
    void ResetEyeOverlaySubmissionFailure() {if(!FreezeOwnedTrioMutation())eye_overlay_submission_failed_=false;}
    bool SetAdditionalActorExposure(std::string_view actor_id,std::array<float,3> rgb);
    bool HasAdditionalActor() const {return bool(additional_actor_);}
    bgfx::TextureHandle SubmitActorPairViewport(SceneViewportTarget& target,
        std::uint16_t width,std::uint16_t height,const ActorPairSubmission& secondary,
        bool primary_reveal=true);
    // Two eyes submitted to distinct views in the SAME graphics frame.
    // Pose, camera-derived deformation center and static/actor shadows are
    // shared; each eye owns separate color/stencil/hard-depth attachments.
    static constexpr std::array<bgfx::ViewId,2> stereo_scene_views{fate::npr::stereo_left_color,fate::npr::stereo_right_color};
    static constexpr std::array<bgfx::ViewId,2> stereo_occluder_views{fate::npr::stereo_left_depth,fate::npr::stereo_right_depth};
    std::optional<std::array<bgfx::TextureHandle,2>> SubmitStereoInspectionPair(
        std::array<SceneViewportTarget,2>& targets,const CameraPlacement& observer,
        std::uint16_t width,std::uint16_t height,float ipd=.064F,float raster_scale=1.F);
    // GPU-composited side-by-side observer preview, not an XR headset API.
    // Uses the same pose and shared correction in one graphics frame.
    bool SubmitStereoInspectionWindow(int width,int height,const CameraPlacement& observer);
    bool SupportsSupersampledViewport() const;
    bool RuntimeSupersampling() const { return runtime_supersample_; }
    // Native 2x raster + single-sample stencil, GPU-resolved to linear RGBA.
    // Returns invalid on any unsupported or allocation failure; never mislabels 1x.
    bgfx::TextureHandle SubmitResolvedViewport(SceneViewportTarget& raster,SceneViewportTarget& output,
        std::uint16_t width,std::uint16_t height,
        std::vector<CharacterGpu::CameraMorphEvaluation>* evaluations=nullptr);
    static constexpr bgfx::ViewId resolve_view=fate::npr::viewport_resolve;
    // Render only hard participants of the current pose and camera: opaque
    // world and actor, alpha-tested hair except explicitly tagged front bangs.
    // A foreign actor is a full occluder, including its own tagged bangs.
    // Reserved for a caller-owned earlier view and 1x matching dimensions.
    // A subsequent view must sample the borrowed depth, not attach it.
    bgfx::TextureHandle SubmitCharacterOccluderDepth(bgfx::ViewId earlier_view,
        SceneViewportTarget& target,std::uint32_t width,std::uint32_t height,
        const CharacterGpu::CameraGeometry* geometry = nullptr, bool include_actor_bangs = false);
    struct ViewportPick
    {
        enum class Kind { Door, StaticInstance };
        Kind kind;
        std::size_t index;
    };
    // One finite top-left-normalized viewport ray. A nearer environment face
    // occludes selectable geometry. Skinned meshes/outlines are not in this query.
    std::optional<ViewportPick> PickViewportObject(const SceneGeometry& geometry,
        std::span<const std::size_t> static_triangle_starts,
        std::uint16_t width, std::uint16_t height, float x, float y) const;
    // Top-left normalized coordinates in the displayed viewport image.
    // Authoring pick tests rigid room triangles and rendered door boxes, not skinned meshes or outlines.
    std::optional<std::size_t> PickViewportDoor(const SceneGeometry& geometry,
        std::uint16_t width, std::uint16_t height, float x, float y) const;
    // Normalized top-left position for an editor overlay. An off-panel point
    // still projects; a point behind the view/clip planes does not.
    std::optional<std::array<float,2>> ProjectViewport(std::uint16_t width, std::uint16_t height,
        const std::array<float,3>& world) const;
    void EndFrame(std::uint32_t frame);
    // The project owns the immutable character until the scene is released.
    bool SetCharacter(const SkinnedCharacter& asset, std::array<float, 3> position, bool represents_player = false);
    void PlaceCharacter(std::array<float,3> position, float yaw);
    // Non-persistent comparison overlay; leaves all authored style selections intact.
    void SetPlainCharacterPresentation(bool enabled) { if(!FreezeOwnedTrioMutation())plain_character_presentation_ = enabled; }
    void SetCharacterImpact(float amount) { if(!RejectOwnedTrioLegacy())character_.SetImpactFrame(amount); }
    bool SetCharacterPose(std::span<const CharacterMatrix> pose,bool preserve_garment_exposure=false,bool ordinary_garment_hem=false);
    // Read-only editor snapshot of the last successfully published primary
    // pose. Does not sample motion, advance springs or modify GPU state.
    std::optional<std::vector<CharacterMatrix>> SnapshotCharacterPublishedPose() const
    // Owned mode stages multiple mutable GPU poses before frame adoption;
    // legacy single-role accessor cannot describe the accepted trio image.
    {return draw_character_&&!owned_trio_mode_?character_.SnapshotPublishedPose():std::nullopt;}
    bool SetCharacterGarmentSimulation(std::size_t contact,std::span<const std::array<float,3>> positions)
    {return !RejectOwnedTrioLegacy()&&draw_character_ && character_.SetGarmentSimulation(contact,positions);}
    const auto& CharacterGarmentContactResults() const {return character_.GarmentContactResults();}
    const auto& CharacterGarmentHemResults() const {return character_.GarmentHemResults();}
    const auto& CharacterGarmentLayerResults() const {return character_.GarmentLayerResults();}
    auto MeasureCharacterGarmentLimbContacts(std::span<const std::uint32_t> roots) const
    {return character_.MeasureGarmentLimbContacts(roots);}
    bool AcceptCharacterArtPoseScale(std::span<const CharacterMatrix> original,std::span<const CharacterMatrix> candidate,
        std::span<const std::uint32_t> roots,std::string_view* reason=nullptr,
        std::span<const std::array<float,3>> canonical_cloth_exposure={}) const
    {return draw_character_&&character_.AcceptArtPoseScale(original,candidate,roots,reason,canonical_cloth_exposure);}
    auto MeasureCharacterGarmentHem(std::size_t contact) const {return character_.MeasureGarmentHem(contact);}
    bool SetCharacterExpressionMix(std::span<const CharacterExpressionAmount> mix);
    bool SetCharacterPoseExpression(std::span<const CharacterMatrix> pose,std::span<const CharacterExpressionAmount> mix,
        bool preserve_garment_exposure=false,bool ordinary_garment_hem=false);
    // The effects producer submits only a valid current presentation sample.
    // Passing no sample clears it; this API never derives motion from a camera.
    bool SetMotionSmear(std::optional<NativeSmearExposure::Sample> sample,float half_width=0.035F,
        std::array<float,4> paint={0.82F,0.86F,1.F,0.8F});
    // Headless evidence only: render the same effect without depth to prove
    // that a zero-pixel production result is genuinely occluded. The native
    // smoke harness restores this flag before the next actual render.
    void SetMotionSmearProbeDepthDisabled(bool disabled) { if(!RejectOwnedTrioLegacy())smear_probe_depth_disabled_=disabled; }
    bool SetSprintRibbon(std::span<const NativeRibbonHistory::Vertex> strip);
    void SetCharacterEyeDetailEnabled(bool enabled) { if(!FreezeOwnedTrioMutation())character_eye_detail_enabled_ = enabled; }
    void SetCharacterFaceDetailEnabled(bool enabled) { if(!FreezeOwnedTrioMutation())character_face_detail_enabled_ = enabled; }
    void SetCharacterHairDetailEnabled(bool enabled) { if(!FreezeOwnedTrioMutation())character_hair_detail_enabled_ = enabled; }
    // Isolates only authored camera morphs (not legacy camera correction or stencil).
    void SetCharacterCameraMorphEnabled(bool enabled) { if(!FreezeOwnedTrioMutation())character_camera_morph_enabled_ = enabled; }
    void SetCharacterFaceLayersEnabled(bool enabled) { if(!FreezeOwnedTrioMutation())character_face_layers_enabled_ = enabled; }
    bool HasCharacterFaceLayers() const { return draw_character_ && (character_.HasFaceLayers() ||
        (additional_actor_ && additional_actor_->HasFaceLayers()) ||
        (owned_trio_mode_&&((owned_trio_peers_[0]&&owned_trio_peers_[0]->HasFaceLayers())||
                            (owned_trio_peers_[1]&&owned_trio_peers_[1]->HasFaceLayers())))); }
    bool SupportsCharacterFaceLayerPreview() const;
    void SetCharacterTransparencyEnabled(bool enabled) { if(!FreezeOwnedTrioMutation())character_transparency_enabled_ = enabled; }
    bool GapPixelsVerified() const;
    bool DoorPixelsVerified(bool open) const;
    bool SetDoorPose(const DoorPose& pose, std::size_t door = 0);
    void TrimDoorPoses(std::size_t count);
    bool StartDoorUseFeedback(std::size_t door,bool open,const DoorUseFeedbackStyle& style);
    void AdvanceDoorUseFeedback(float seconds);
    void ClearDoorUseFeedback() { if(OwnsCompleteScene()){RejectOwnedTrioLegacy();return;} if(!FreezeOwnedTrioMutation())door_use_feedback_.clear(); }
    std::size_t ActiveDoorUseFeedbackCount() const;
    bool SetPlayerFeet(const std::array<float, 3>& feet);
    void RestartProbe();
    void SetCamera(CameraPlacement camera);
    const CameraPlacement& CurrentCamera() const {return camera_;}
    void StartPerspectiveProbe();
    bool PerspectivePixelsVerified() const;
    void SetAnimeProfile(const AnimeRampProfile* profile);
    void ApplyFidelity(const NativeFidelityProfile& profile);
    // Reversible state-machine/cutscene hook. Empty id restores the base character key.
    bool ApplyActorMood(const NativeFidelityProfile& profile,std::string_view id);
    // Independent scene-only state and synchronized story mood. An unknown
    // ID is rejected without changing either light channel.
    bool ApplySceneMood(const NativeFidelityProfile& profile,std::string_view id);
    bool ApplyPresentationMood(const NativeFidelityProfile& profile,std::string_view id);
    void SetViewportSamples(unsigned samples) { if(!FreezeOwnedTrioMutation())viewport_samples_ = samples; }
    void SetActorOutlinePreview(const ActorOutlineStyle& style) { if(!FreezeOwnedTrioMutation())actor_outline_style_ = style; }
    // Editor-only isolated look comparison; no change to scene/door outlines
    // or signed style. Restored by the capture harness after each review.
    void SetActorOutlineReviewEnabled(bool enabled) { if(!FreezeOwnedTrioMutation())actor_outline_review_enabled_=enabled; }
    bool SetAnimeEnabled(bool enabled);
    void SetRampLightY(float y);
    bool SetRampLightDirection(const std::array<float,3>& direction);
    bool SetActorKeyLight(std::optional<std::array<float,3>> direction,ActorKeySpace space=ActorKeySpace::World);
    bool SetFaceKeyLight(std::optional<NativeFaceKey> key);
    // The signed environment profile may request this independently. A
    // false return reports invalid/unsupported parameters; old presets stay off.
    bool SetSceneShadowStyle(std::optional<NativeSceneShadowStyle> style);
    bool SceneShadowsActive() const { return scene_shadow_active_; }
    bool ActorShadowActive() const { return actor_shadow_active_; }
    std::uint64_t StaticShadowBuildCount() const {return static_shadow_builds_;}
    std::uint64_t ActorShadowBuildCount() const {return actor_shadow_builds_;}
    std::uint64_t PeerShadowBuildCount() const {return peer_shadow_builds_;}
    // Read-only actual legacy single-caster fit witness. Does not expose
    // sampled texture handles or confer any rendering/source authority.
    struct LegacyShadowMapFit {
        std::array<float,16> transform{};
        float bias{};
        std::uint16_t width{},height{};
        bgfx::TextureFormat::Enum depth_format{};
        std::uint64_t build_count{};
        bool operator==(const LegacyShadowMapFit&)const=default;
    };
    struct LegacyShadowFitWitness {
        LegacyShadowMapFit static_map;
        std::array<float,6> static_bounds{};
        std::array<float,3> light{};
        std::optional<LegacyShadowMapFit> actor_map;
        std::optional<std::array<float,6>> actor_bounds;
        std::optional<std::array<float,3>> actor_root;
        std::optional<float> actor_yaw;
        std::optional<std::uint64_t> actor_pose_revision;
        bool operator==(const LegacyShadowFitWitness&)const=default;
    };
    std::optional<LegacyShadowFitWitness> InspectLegacyShadowFit()const;
    bool AnimePixelsVerified() const;
    void SetOutlineEnabled(bool enabled);
    bool OutlinePixelsVerified(bool visible) const;
    bool OutlineEnabled() const;

private:
    // Legacy and frozen-frame routes poison only the owned mode; other
    // scene render paths retain their existing behavior verbatim.
    bool RejectOwnedTrioLegacy();
    bool OwnsCompleteScene()const{return owned_trio_technical_scene_mode_||bool(owned_trio_reviewed_binding_)||bool(owned_local_draft_binding_);}
    bool FreezeOwnedTrioMutation(bool camera_only=false);
    static bool ValidateLocalDraftScene(const NativeLocalDraftPreviewSource&,const NativeCpuScenePresentation&,std::string&);
    std::optional<OwnedBoundedViewportReceipt> QueueOwnedBoundedViewportImpl(std::uint16_t width,std::uint16_t height,std::string& error);

    bool PublishOwnedTrioTechnicalSceneImpl(std::shared_ptr<const NativeCpuScenePresentation>,std::string&);
    void ApplyPreparedTechnicalGrade(const NativeOwnedFidelityGradePlan&) noexcept;
    bool BindOwnedTrioPhysicalActorsImpl(std::shared_ptr<const NativeActorPhysicalPresentation>,std::string&);
    bool PublishOwnedTrioPhysicalPresentationImpl(std::shared_ptr<const NativeActorPhysicalPresentation>,std::string&);
    void ResetOwnedTrioViews();
    bool AcknowledgeOwnedFrameImpl(std::uint32_t frame,bool adopt);
    bool InitializeOwnedBoundedTaggedPhysicalShadowViewportImpl(std::shared_ptr<const NativeCpuScenePresentation>,
        std::uint32_t completed_frame,std::string& error,bool doubled);
    std::optional<OwnedBoundedTaggedViewportReceipt> QueueOwnedBoundedTaggedViewport(
        std::uint16_t width,std::uint16_t height,std::string& error,OwnedBoundedTaggedShadowWitness* shadows=nullptr);

    std::optional<std::vector<OwnedTrioResourceWitness>> InspectOwnedBoundedResourcesImpl()const;
    bgfx::TextureHandle SubmitViewportRoute(SceneViewportTarget& target,std::uint32_t width,std::uint32_t height,
        bool supersample_preview,std::vector<CharacterGpu::CameraMorphEvaluation>* evaluations,
        bool runtime_request,bool window_raster);
    CharacterGpu::CameraGeometry BuildCharacterCameraGeometry(
        std::vector<CharacterGpu::CameraMorphEvaluation>* evaluations = nullptr) const;
    bgfx::TextureHandle SubmitActorPairViewportViews(SceneViewportTarget& target,
        std::uint16_t width,std::uint16_t height,const ActorPairSubmission& secondary,bool primary_reveal,
        bgfx::ViewId primary_view,bgfx::ViewId secondary_view,bgfx::ViewId scene_view,float raster_scale=1.F,
        std::vector<CharacterGpu::CameraMorphEvaluation>* evaluations=nullptr);
    bool SubmitOwnedActorWindow(int width,int height);
    struct PairDrawContext
    {
        const ActorPairSubmission* second{};
        const CharacterGpu::CameraGeometry* geometry{};
        bgfx::TextureHandle hard_depth=BGFX_INVALID_HANDLE;
        bool primary_reveal=true;
    };
    struct ActorDrawContext
    {
        const CharacterGpu* actor{};
        std::array<float,3> position{};
        float yaw{};
        unsigned owner{};
        bool reveal=true;
        const CharacterGpu::CameraGeometry* geometry{};
        bgfx::TextureHandle hard_depth=BGFX_INVALID_HANDLE;
    };
    struct TrioDrawContext
    {
        std::array<ActorDrawContext,3> actors;
        unsigned excluded_bangs_owner{}; // explicit owner for hard depth; 0 for color
    };
    bool Draw(bgfx::ViewId view, int width, int height, bool has_stencil = false,bool hard_depth_only = false,
        bgfx::TextureHandle hard_depth = BGFX_INVALID_HANDLE,float outline_raster_scale = 1.F,
        const CharacterGpu::CameraGeometry* geometry = nullptr, bool include_actor_bangs = false,
        const PairDrawContext* pair = nullptr,const TrioDrawContext* trio=nullptr,
        std::span<const ActorDrawContext> bounded={},unsigned bounded_excluded_owner=0) const;
    std::optional<TrioStereoPixels> CaptureTrioDiagnosticFrame(std::span<const TrioActorSubmission> peers,
        std::uint16_t width,std::uint16_t height,bool primary_reveal,bool stereo,std::string& error);
    void ViewMatrices(int width, int height, bool perspective, float* view, float* projection) const;
    bool EnsureBoxMesh();
    bool SupportsRuntimeSupersampling() const;
    struct SceneFullscreenPlan {bgfx::TransientVertexBuffer buffer{};std::array<float,16> projection{};std::uint16_t width{},height{};};
    std::optional<SceneFullscreenPlan> PrepareSceneFullscreen(std::uint16_t width,std::uint16_t height) const;
    std::optional<SceneFullscreenPlan> PrepareSceneResolve(bgfx::TextureHandle source,std::uint16_t width,std::uint16_t height) const;
    void QueueSceneResolve(bgfx::TextureHandle source,bgfx::FrameBufferHandle output,bgfx::ViewId output_view,const SceneFullscreenPlan&);
    bool InitializeOwnedTrioTechnicalCasterImpl(std::shared_ptr<const NativeCpuScenePresentation>,
        const NativeFidelityProfile&,std::uint32_t completed_frame,std::string& error,bool supersample);
    bool ResolveScene(bgfx::TextureHandle source,bgfx::FrameBufferHandle output,
        std::uint16_t width,std::uint16_t height,bgfx::ViewId output_view=resolve_view);
    void SubmitSceneShadow(const ActorPairSubmission* second=nullptr);
    struct StaticSceneShadowPlan {
        std::array<float,16> view{},projection{},transform{};
        float bias{};
    };
    bool EnsureStaticSceneShadowResources();
    std::optional<StaticSceneShadowPlan> PrepareStaticSceneShadow()const;
    void QueueStaticSceneShadow(const StaticSceneShadowPlan&);
    void SubmitStaticSceneShadow();
    void SubmitActorShadow(const ActorPairSubmission* second=nullptr);
    void BindSceneShadow() const;
    struct OwnedCasterKey {
        const CharacterGpu* actor{};
        std::array<float,3> light{},root{};
        float yaw{};
        std::uint64_t pose{};
        std::array<float,6> bounds{};
        bool operator==(const OwnedCasterKey&)const=default;
    };
    struct OwnedCasterPlan {OwnedCasterKey key;StaticSceneShadowPlan matrices;};
    bool EnsureOwnedCasterResources(unsigned count=3);
    bgfx::ProgramHandle SceneShadowReceiverProgram(bool textured)const;
    std::optional<OwnedCasterPlan> PrepareOwnedCaster(const ActorDrawContext&,unsigned slot)const;
    bool QueueOwnedCaster(const OwnedCasterPlan&,unsigned slot);
    void SubmitSprintRibbon(bgfx::ViewId view) const;
    void SubmitMotionSmear(bgfx::ViewId view,const std::array<float,3>& eye,bool perspective) const;
    void BindColor(const float* color,const char* semantic,const char* region="",
        const std::array<float,3>* actor_direction=nullptr,bool unlit=false) const;
    void DrawOutline(bgfx::ViewId view, int width, int height, const DoorPose& pose,
        const std::array<float, 3>& half_size,float outline_raster_scale) const;
    void DrawBox(bgfx::ViewId view, std::uint64_t state, const DoorPose& pose,
        const std::array<float, 3>& half_size, const float* color, const char* semantic,bool receive_world_shadow=false) const;

    static constexpr std::uint16_t probe_size = 64;
    struct StaticColorDrawRange
    {
        std::uint32_t first{}, count{};
        std::array<float,4> color{};
        bgfx::TextureHandle texture=BGFX_INVALID_HANDLE;
        std::uint32_t sampler{};
        bool blended=false;
        bool background=false;
        bool casts_scene_shadow=true;
        std::array<float,3> centroid{};
    };
    bgfx::ProgramHandle static_texture_program_=BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle scene_shadow_depth_program_=BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle scene_shadow_flat_program_=BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle scene_shadow_texture_program_=BGFX_INVALID_HANDLE;
    bgfx::UniformHandle scene_shadow_sampler_=BGFX_INVALID_HANDLE, scene_shadow_matrix_=BGFX_INVALID_HANDLE,
        scene_shadow_params_=BGFX_INVALID_HANDLE,scene_shadow_tint_=BGFX_INVALID_HANDLE,scene_shadow_map_=BGFX_INVALID_HANDLE;
    SceneViewportTarget scene_shadow_target_;
    std::optional<NativeSceneShadowStyle> scene_shadow_style_;
    std::optional<std::array<float,6>> scene_shadow_bounds_;
    std::array<float,16> scene_shadow_transform_{};
    float scene_shadow_bias_=0.F;
    std::optional<std::array<float,3>> scene_shadow_cached_direction_;
    bool scene_shadow_active_=false;
    std::uint64_t static_shadow_builds_{};
    bgfx::UniformHandle actor_shadow_sampler_=BGFX_INVALID_HANDLE,actor_shadow_matrix_=BGFX_INVALID_HANDLE,
        actor_shadow_map_=BGFX_INVALID_HANDLE;
    bgfx::UniformHandle peer_shadow_sampler_=BGFX_INVALID_HANDLE,peer_shadow_matrix_=BGFX_INVALID_HANDLE,
        peer_shadow_map_=BGFX_INVALID_HANDLE;
    SceneViewportTarget peer_shadow_target_;
    std::array<float,16> peer_shadow_transform_{};
    float peer_shadow_bias_{};
    bool peer_shadow_active_{};
    SceneViewportTarget actor_shadow_target_;
    std::array<float,16> actor_shadow_transform_{};
    float actor_shadow_bias_{};
    bool actor_shadow_active_{},actor_shadow_warned_{};
    struct ActorShadowPeerKey
    {
        const CharacterGpu* instance;
        std::array<float,3> root;
        float yaw;
        std::uint64_t pose;
        std::array<float,6> bounds;
        bool casts;
        bool operator==(const ActorShadowPeerKey&) const = default;
    };
    struct ActorShadowKey
    {
        std::array<float,3> light, root;
        float yaw;
        std::uint64_t pose;
        std::optional<ActorShadowPeerKey> peer;
        bool operator==(const ActorShadowKey&) const = default;
    };
    std::optional<ActorShadowKey> actor_shadow_cached_;
    std::uint64_t actor_shadow_builds_{};
    struct PeerShadowCacheKey
    {
        std::array<float,3> light;
        ActorShadowPeerKey actor;
        bool operator==(const PeerShadowCacheKey&) const = default;
    };
    std::optional<PeerShadowCacheKey> peer_shadow_cached_;
    std::uint64_t peer_shadow_builds_{};
    bgfx::UniformHandle static_albedo_=BGFX_INVALID_HANDLE;
    bgfx::UniformHandle static_blend_=BGFX_INVALID_HANDLE;
    std::vector<bgfx::TextureHandle> static_images_;
    std::vector<StaticColorDrawRange> static_color_draws_;
    bgfx::VertexBufferHandle vertices_ = BGFX_INVALID_HANDLE;
    bgfx::VertexBufferHandle box_vertices_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle geometry_color_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle ramp_colors_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle ramp_stops_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle ramp_light_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle ramp_options_ = BGFX_INVALID_HANDLE;
    const AnimeRampProfile* profile_ = nullptr;
    bool anime_enabled_ = false;
    bool outline_enabled_ = false;
    bool actor_outline_review_enabled_ = true;
    ActorOutlineStyle actor_outline_style_;
    unsigned viewport_samples_ = 1;
    bool runtime_supersample_=false;
    bool runtime_supersample_warned_=false, runtime_supersample_active_=false, scene_resolve_submitted_=false;
    bgfx::ProgramHandle scene_resolve_program_=BGFX_INVALID_HANDLE;
    bgfx::UniformHandle scene_resolve_sampler_=BGFX_INVALID_HANDLE, scene_resolve_size_=BGFX_INVALID_HANDLE;
    SceneViewportTarget window_supersample_target_,window_raster_occlusion_,window_raster_peer_occlusion_;
    bool window_raster_submitted_=false,window_raster_resolve_submitted_=false;
    unsigned runtime_resolved_width_{},runtime_resolved_height_{};
    float light_y_ = 0.5F;
    std::array<float,3> light_direction_{0.F,0.5F,0.8660254F};
    std::optional<std::array<float,3>> actor_light_direction_;
    std::optional<NativeFaceKey> face_key_;
    std::array<float,3> environment_tint_linear_{1.F,1.F,1.F},sky_tint_linear_{1.F,1.F,1.F};
    ActorKeySpace actor_light_space_ = ActorKeySpace::World;
    std::optional<std::array<float,3>> actor_shadow_tint_linear_;
    std::vector<DoorPose> doors_;
    struct DoorPulse
    {
        std::array<float,3> color{};
        float remaining{}, duration{};
    };
    std::vector<DoorPulse> door_use_feedback_;
    std::optional<DoorPose> player_;
    bgfx::ProgramHandle program_ = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle outline_program_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle outline_viewport_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle outline_ink_ = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle smear_program_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle smear_head_=BGFX_INVALID_HANDLE, smear_tail_=BGFX_INVALID_HANDLE,
        smear_side_=BGFX_INVALID_HANDLE, smear_paint_=BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle ribbon_program_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle actor_effect_exposure_=BGFX_INVALID_HANDLE;
    std::array<NativeRibbonHistory::Vertex,NativeRibbonHistory::max_vertices> ribbon_;
    std::uint32_t ribbon_size_{};
    std::optional<NativeSmearExposure::Sample> motion_smear_;
    float smear_width_{};
    bool smear_probe_depth_disabled_{};
    std::array<float,4> smear_color_{};
    // The bound immutable cohort owns assets and outlives every GPU owner
    // (reverse member destruction order), even if CPU scheduler is retired.
    NativeReviewedInspectionBinding::Ptr owned_trio_reviewed_binding_;
    NativeReviewedInspectionBinding::Prepared owned_trio_reviewed_prepared_;
    std::shared_ptr<const NativeActorPhysicalPresentation> owned_trio_physical_bound_;
    std::array<std::shared_ptr<const SkinnedCharacter>,4> owned_tagged_assets_;
    CharacterGpu character_;
    bool draw_character_ = false;
    bool CanRevealFaceLayers() const;
    bool scene_registration_=false,trio_diagnostic_=false,trio_capture_active_=false;
    bool owned_trio_mode_=false,owned_trio_attempted_=false,owned_trio_queued_=false,owned_trio_failed_=false,owned_trio_batch_ready_=false;
    std::uint32_t owned_trio_last_frame_{};
    std::uint64_t owned_trio_revision_{};
    unsigned owned_trio_front_{},owned_trio_pending_index_{};
    std::array<std::unique_ptr<CharacterGpu>,3> owned_trio_peers_;
    std::array<std::string,3> owned_trio_ids_;
    std::array<ActorDrawContext,3> owned_trio_batch_{};
    unsigned owned_bounded_count_{};
    bool owned_bounded_shadow_mode_=false;
    bool owned_bounded_tagged_mode_=false;
    bool owned_bounded_tagged_physical_mode_=false;
    std::optional<OwnedBoundedTaggedPhysicalViewportReceipt> owned_tagged_physical_front_,owned_tagged_physical_pending_;
    std::optional<OwnedBoundedTaggedRasterWitness> owned_bounded_tagged_pending_raster_;
    std::optional<OwnedBoundedTaggedViewportReceipt> owned_tagged_front_,owned_tagged_pending_;
    SceneViewportTarget owned_tagged_fourth_depth_;

    std::array<ActorDrawContext,4> owned_bounded_batch_{};
    std::shared_ptr<const OwnedBoundedPhysicalEvidence> owned_bounded_physical_prepared_;
    std::optional<OwnedBoundedViewportReceipt> owned_bounded_front_,owned_bounded_pending_;
    struct LocalDraftRenderBinding {
        std::shared_ptr<const NativeLocalDraftPreviewSource> source;
        std::shared_ptr<const SceneGeometry> geometry;
        std::shared_ptr<const NativeCpuScenePresentation> bound;
        NativeOwnedFidelityGradePlan::Ptr grade;
        std::vector<std::string> slots;
        std::string selected_id;
        bool omitted_runtime_supersample{},omitted_msaa{},omitted_static_shadows{},omitted_actor_cast{};
    };
    std::shared_ptr<const LocalDraftRenderBinding> owned_local_draft_binding_;
    std::shared_ptr<const NativeCpuScenePresentation> owned_local_draft_prepared_,owned_local_draft_committed_;
    std::optional<LocalDraftViewportReceipt> owned_local_draft_front_,owned_local_draft_pending_;
    bool owned_local_draft_window_enabled_{};
    LocalDraftWindowTicketPtr owned_local_draft_window_ticket_,owned_local_draft_window_candidate_;
    std::optional<LocalDraftWindowReceipt> owned_local_draft_window_pending_,owned_local_draft_window_ack_;
    // Non-window equivalent is private to the existing integration evidence
    // friend; public caller cannot supply or borrow arbitrary GPU handles.
    std::optional<LocalDraftWindowReceipt> QueueOwnedLocalDraftWindowImpl(const LocalDraftWindowTicketPtr&,
        std::uint16_t,std::uint16_t,SceneViewportTarget* test_target,std::string&);


    std::array<SceneViewportTarget,2> owned_trio_colors_;
    SceneViewportTarget owned_trio_supersample_raster_;
    std::optional<OwnedTrioRasterWitness> owned_trio_pending_raster_;
    bool owned_trio_supersample_mode_=false,owned_trio_resolve_queued_=false,owned_trio_supersample_tagged_diagnostic_=false;
    std::array<SceneViewportTarget,3> owned_trio_depth_;
    std::optional<OwnedTrioViewportReceipt> owned_trio_front_receipt_,owned_trio_pending_receipt_;
    bool owned_trio_window_enabled_=false,owned_trio_window_queued_=false;
    bgfx::ProgramHandle owned_trio_window_program_=BGFX_INVALID_HANDLE;
    OwnedTrioWindowTicketPtr owned_trio_committed_window_ticket_,owned_trio_pending_window_ticket_;
    std::optional<OwnedTrioWindowReceipt> owned_trio_pending_window_,owned_trio_acknowledged_window_;
    OwnedBoundedWindowTicketPtr owned_bounded_committed_window_ticket_,owned_bounded_pending_window_ticket_;
    std::optional<OwnedBoundedWindowReceipt> owned_bounded_pending_window_,owned_bounded_acknowledged_window_;
    bool owned_trio_physical_mode_=false,owned_trio_physical_poisoned_=false;
    bool owned_trio_technical_scene_mode_=false;
    NativeOwnedFidelityGradeSource::Ptr owned_trio_technical_grade_source_;
    NativeOwnedFidelityGradePlan::Ptr owned_trio_technical_grade_prepared_;
    bool owned_trio_static_shadow_mode_=false,owned_trio_static_shadow_rebuilt_=false;
    bool owned_trio_cast_mode_=false,owned_trio_cast_active_=false;
    bgfx::ProgramHandle trio_shadow_flat_program_=BGFX_INVALID_HANDLE,trio_shadow_texture_program_=BGFX_INVALID_HANDLE;
    bgfx::UniformHandle third_shadow_sampler_=BGFX_INVALID_HANDLE,third_shadow_matrix_=BGFX_INVALID_HANDLE,third_shadow_map_=BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle quad_shadow_flat_program_=BGFX_INVALID_HANDLE,quad_shadow_texture_program_=BGFX_INVALID_HANDLE;
    bgfx::UniformHandle fourth_shadow_sampler_=BGFX_INVALID_HANDLE,fourth_shadow_matrix_=BGFX_INVALID_HANDLE,fourth_shadow_map_=BGFX_INVALID_HANDLE;
    std::array<SceneViewportTarget,4> owned_caster_targets_;
    std::array<std::optional<OwnedCasterKey>,4> owned_caster_cached_,owned_caster_pending_;
    std::array<std::array<float,16>,4> owned_caster_transform_{};
    std::array<float,4> owned_caster_bias_{};
    std::array<bool,4> owned_caster_rebuilt_{};
    std::array<std::uint64_t,4> owned_caster_builds_{};
    std::optional<std::array<float,3>> owned_trio_static_shadow_pending_direction_;
    std::optional<NativeDynamicWorldShadowLayout> owned_dynamic_shadow_layout_;
    std::optional<std::vector<NativeDynamicWorldShadowPose>> owned_dynamic_shadow_cached_,owned_dynamic_shadow_pending_;
    std::shared_ptr<const NativeCpuScenePresentation> owned_trio_technical_bound_,owned_trio_technical_latest_,owned_trio_technical_prepared_;
    std::shared_ptr<const NativeActorPhysicalPresentation> owned_trio_physical_latest_;
    std::shared_ptr<const OwnedTrioPhysicalEvidence> owned_trio_physical_prepared_;
    std::array<SceneViewportTarget,3> trio_hard_depth_;
    SceneViewportTarget trio_color_;
    std::array<SceneViewportTarget,3> trio_right_hard_depth_;
    SceneViewportTarget trio_right_color_;
    SceneViewportTarget character_occlusion_,window_character_occlusion_;
    SceneViewportTarget pair_primary_depth_,pair_secondary_depth_;
    // Explicit owned viewport has separate immutable-for-frame depth attachments.
    SceneViewportTarget owned_pair_primary_depth_,owned_pair_secondary_depth_;
    NativeRenderActorSlots actor_slots_;
    bool OwnsPeer(std::string_view id) const
    {return additional_actor_&&ActorRole(id)==NativeRenderActorSlots::Role::Peer;}
    std::unique_ptr<CharacterGpu> additional_actor_;
    ActorPairSubmission additional_binding_;
    SceneViewportTarget owned_pair_window_secondary_depth_;
    bool owned_pair_view_submitted_=false,owned_pair_window_submitted_=false,additional_submission_failed_=false;
    mutable bool eye_overlay_submission_failed_=false;
    bool pair_view_submitted_=false;
    std::array<SceneViewportTarget,2> stereo_character_occlusion_,stereo_peer_occlusion_;
    bool stereo_owned_pair_submitted_=false;
    bool stereo_pair_submitted_=false,stereo_composite_submitted_=false;
    std::array<SceneViewportTarget,2> stereo_window_targets_;
    bool character_face_layers_enabled_=true;
    bool character_camera_morph_enabled_=true;
    bool character_transparency_enabled_ = true;
    bool plain_character_presentation_ = false;
    bool character_eye_detail_enabled_ = true;
    bool character_hair_detail_enabled_ = true;
    bool character_face_detail_enabled_ = true;
    bool character_represents_player_ = false;
    float character_yaw_{};
    std::array<float, 3> character_position_{};
    SceneViewportTarget probe_target_;
    bgfx::TextureHandle readback_ = BGFX_INVALID_HANDLE;
    std::array<std::uint8_t, probe_size * probe_size * 4> pixels_{};
    std::uint32_t readback_frame_ = UINT32_MAX;
    std::uint32_t current_frame_ = 0;
    bool probe_submitted_ = false;
    bool camera_probe_ = false;
    CameraPlacement camera_{};
    float view_[16]{};
    float half_extent_ = 1.0F;
    float far_plane_ = 10.0F;
};

inline constexpr std::uint32_t scene_clear_color = 0x263445FF;
