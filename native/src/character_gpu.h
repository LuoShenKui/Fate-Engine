#pragma once
#include "native_skinned_character.h"
#include "native_static_character_inspection.h"
#include "character_bind_position_cache.h"
#include "actor_outline_style.h"
#include <bgfx/bgfx.h>
#include <functional>
#include <memory>

// Exact CPU/GPU raster layout shared by persistent and transient skin.
struct CharacterRasterVertex
{
    std::array<float,3> position,normal;
    std::array<float,2> uv;
    float outline_vertex_alpha,shadow_bias;
    float face_ownership{}; // static artist ownership; legacy skin always zero
};
static_assert(sizeof(CharacterRasterVertex)==11*sizeof(float));
// Actual production layout also used by resource exhaustion tests.
inline bgfx::VertexLayout CharacterRasterVertexLayout()
{
    bgfx::VertexLayout layout;
    layout.begin().add(bgfx::Attrib::Position,3,bgfx::AttribType::Float)
        .add(bgfx::Attrib::Normal,3,bgfx::AttribType::Float).add(bgfx::Attrib::TexCoord0,2,bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord1,1,bgfx::AttribType::Float).add(bgfx::Attrib::TexCoord2,1,bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord3,1,bgfx::AttribType::Float).end();
    return layout;
}

class NativeGenericMultisurfaceTexturedReview;

class CharacterGpu
{
    friend class NativeGenericTexturedRasterEvidence; // private exact abstract test only, no handle escape.
    friend class SceneRenderer; // Owned presentation admission and read-only resource witness.
    friend class NativeReviewedSoleTrace; // Editor-only actual rigid sole vertex diagnostic.
    friend class NativePresentedBodySkinAudit; // Editor-only read-only diagnostic; no runtime work.
    friend class EditorGenericCreatorInspection; // Optional exact published base-stream witness.
public:
    CharacterGpu() = default;
    ~CharacterGpu();
    CharacterGpu(const CharacterGpu&) = delete;
    CharacterGpu& operator=(const CharacterGpu&) = delete;

    bool Initialize(const SkinnedCharacter& asset);
    bool Update(std::span<const CharacterMatrix> world,bool preserve_garment_exposure=false,bool ordinary_garment_hem=false,bool plain_geometry=false);
    // Camera-independent authored facial expression. Rebuilds the published
    // pose's affected geometry; color, stencil, outline and shadow share it.
    bool SetExpressionMix(std::span<const CharacterExpressionAmount> mix);
    // Publish an already-authored skeleton and expression in one geometry
    // update. No intermediate old-pose mesh is exposed to the renderer.
    bool UpdatePoseExpression(std::span<const CharacterMatrix> world,
        std::span<const CharacterExpressionAmount> mix,bool preserve_garment_exposure=false,bool ordinary_garment_hem=false,bool plain_geometry=false);
    // World-space cast policy: only opaque/masked materials, including bangs;
    // use the published skin pose, never camera-local transient correction.
    bool SubmitCastShadow(bgfx::ViewId view,const std::array<float,3>& position,float yaw) const;
    bool SupportsCastShadow() const {return !static_asset_&&bgfx::isValid(cast_program_) && bgfx::isValid(cast_options_);}
    const std::optional<std::array<float,6>>& CastBounds() const {return cast_bounds_;}
    std::uint64_t PoseRevision() const {return pose_revision_;}
    // Exact successfully submitted model matrices, not an animation or
    // spring solver's newer unpublished state. Failed partial updates do
    // not present a valid snapshot to editor inspection.
    std::optional<std::vector<CharacterMatrix>> SnapshotPublishedPose() const
    {
        if(!pose_publication_valid_||!asset_||current_pose_.size()!=asset_->bind_world.size())return std::nullopt;
        return current_pose_;
    }
    // One authored cloth exposure, in model-space positions of the exclusive
    // garment vertices. An empty span restores the original rig/hem path.
    bool SetGarmentSimulation(std::size_t contact,std::span<const std::array<float,3>> positions);
    const std::vector<fate::npr::GarmentContactResult>& GarmentContactResults() const {return garment_results_;}
    const std::vector<fate::npr::GarmentHemArtResult>& GarmentHemResults() const {return garment_hem_results_;}
    const std::vector<std::optional<fate::npr::UnderGarmentLayerResult>>& GarmentLayerResults() const {return garment_layer_results_;}
    // Optional read-only diagnostic on the mesh actually submitted by Update.
    // Limb roots are explicit rig node indices, not an inferred body shape.
    struct GarmentLimbContactMeasurement {std::size_t contact,triangles,pairs;};
    std::optional<std::vector<GarmentLimbContactMeasurement>> MeasureGarmentLimbContacts(
        std::span<const std::uint32_t> roots) const;
    // Prospective read-only guard using the same physical garment exposure and
    // signed skin triangles/alpha as the actual renderer.
    bool AcceptArtPoseScale(std::span<const CharacterMatrix> original,std::span<const CharacterMatrix> candidate,
        std::span<const std::uint32_t> roots,std::string_view* reason=nullptr,
        std::span<const std::array<float,3>> canonical_cloth_exposure={}) const;
    // Read-only, signed rendered body-mask vs peer published garment audit.
    // Both actors are sampled after their pose exposure and before submission.
    struct PeerGarmentContact {std::size_t garment,peer_body,body_triangles,pairs;};
    std::optional<std::vector<PeerGarmentContact>> MeasurePeerGarmentContacts(
        const CharacterGpu& peer,const std::array<float,3>& position,float yaw,
        const std::array<float,3>& peer_position,float peer_yaw) const;
    // Only the signed one-contact Jolt physical profile used by the
    // bounded CPU coordinator. Does not change legacy garment admission.
    static bool SupportsOwnedPhysicalGarment(const SkinnedCharacter& asset);
    bool CanPublishOwnedPhysicalGarment(std::span<const std::array<float,3>> mapped,
        std::span<const CharacterExpressionAmount> expression) const;
    struct OwnedPhysicalGarmentWitness
    {
        std::uint32_t stream{};
        std::size_t vertices{},garment_triangles{},signed_body_triangles{},full_body_triangles{};
        fate::npr::GarmentContactResult solver;
        std::size_t measured_signed_pairs{},measured_full_body_pairs{};
        std::uint64_t simulation_revision{};
        // Exact final model-space stream from the existing GPU upload path.
        // Shared immutable receipt, not a new skin/deformation computation.
        std::shared_ptr<const std::vector<std::array<float,3>>> final_positions;
    };
    std::optional<OwnedPhysicalGarmentWitness> MeasureOwnedPhysicalGarment(
        std::span<const std::array<float,3>> expected_mapped) const;
    // Read only the final published garment geometry, relative to its own waist.
    struct HemPoint {std::uint32_t vertex; std::array<float,3> waist_relative;};
    std::optional<std::vector<HemPoint>> MeasureGarmentHem(std::size_t contact) const;
    struct CameraStream
    {
        bgfx::TransientVertexBuffer vertices;
        std::array<float,3> center;
    };
    struct CameraMorphEvaluation
    {
        std::size_t primitive;
        std::array<float,3> ray; // Same posed-head coordinates consumed by CameraMorphWeight.
        float weight;
        std::uint32_t target;
    };
    using CameraGeometry = std::vector<std::optional<CameraStream>>;
    // Prepared once per camera submission and shared by every pass of that submission.
    CameraGeometry BuildCameraGeometry(const std::array<float,3>& position,float yaw,
        const std::array<float,3>& eye,bool perspective,
        std::vector<CameraMorphEvaluation>* evaluations = nullptr) const;
    enum class CameraPlanStatus { NoActive, Ready, Error };
    // CPU-only exact unique-stream plan. No bgfx transient reservation or
    // submission. Strict callers must distinguish NoActive from Error.
    // Plans are for one synchronous submission while their immutable asset
    // and live actor remain owned by the caller (never queue or persist).
    class CameraGeometryPlan
    {
        friend class CharacterGpu;
        using Stream=std::vector<CharacterRasterVertex>;
        struct Binding {std::size_t primitive, stream;std::array<float,3> center;};
        CameraPlanStatus status_=CameraPlanStatus::Error;
        std::vector<Stream> streams_;
        std::vector<Binding> bindings_;
        const CharacterGpu* owner_{};
        std::uint64_t pose_revision_{};
        std::uint32_t count_{};
    public:
        CameraPlanStatus Status() const {return status_;}
        std::uint32_t VertexCount() const {return count_;}
        std::size_t UniqueStreamCount() const {return streams_.size();}
    };
    CameraGeometryPlan PlanCameraGeometry(const std::array<float,3>& position,float yaw,
        const std::array<float,3>& eye,bool perspective) const;
    // One contiguous allocation for all independent owner plans. No stream
    // allocation until every CPU plan and aggregate backend budget is valid.
    static bool MaterializeCameraGeometry(std::span<const CameraGeometryPlan> plans,
        std::span<CameraGeometry> result);
    bool HasAuthoredCameraMorph() const {return has_camera_morph_;}
    enum class OutlinePass { Both, Coverage, Hull };
    void SubmitOutline(bgfx::ViewId view,const std::array<float,3>& position,float yaw,
        int width,int height,const std::array<float,3>& light, const ActorOutlineStyle& style,
        const std::array<float,3>& eye,bool perspective,float raster_scale,const CameraGeometry* geometry = nullptr,
        OutlinePass pass = OutlinePass::Both) const;
    enum class Pass { Color, HardDepth, BangsStencil, Reveal, HardDepthAll };
    void SetImpactFrame(float amount) { impact_amount_=amount; }
    void SetExposure(std::array<float,3> rgb) { exposure_linear_=rgb; }
    const std::array<float,3>& Exposure() const { return exposure_linear_; }
    bool HasFaceLayers() const { return face_layers_; }
    bool HasEyeOverlayStacks() const {return eye_overlay_stacks_;}
    // Exclusive trio requires valid published geometry and rejects shader-space
    // camera correction; authored camera morphs use the strict CPU plan.
    bool ReadyForTrioMonoDiagnostic() const;

    // Preflight complete actor-local Color blend order without GPU submission.
    bool CanOrderEyeOverlays(const std::array<float,3>& position,float yaw,
        const std::array<float,3>& eye,const std::array<float,3>& forward,const CameraGeometry* geometry) const;
    struct StaticFaceOwnershipLight {std::array<float,3> direction,tint;};
    bool Submit(bgfx::ViewId view, const std::array<float, 3>& position, float yaw,
        const std::array<float,3>& eye, const std::array<float,3>& forward, bool transparent, bool eye_detail, bool hair_detail, bool face_detail, bool perspective,
        const std::function<void(const float*,const char*,const char*)>& bind_ramp,
        Pass pass = Pass::Color,bgfx::TextureHandle hard_depth = BGFX_INVALID_HANDLE,
        const std::array<float,4>& depth_uv = {},const CameraGeometry* geometry = nullptr,
        bool camera_correction = true,unsigned bangs_owner = 1,bool styled_material_art = false,
        const StaticFaceOwnershipLight* static_face_ownership=nullptr) const;

private:
    bool InitializePrograms();
    bool PrepareBaseTexture(const CharacterMaterial*,const std::vector<CharacterImage>&,
        const std::vector<CharacterTexture>&,std::size_t& budget,bgfx::TextureHandle&,std::uint32_t&,std::string* diagnostic=nullptr);
    bool InitializeStaticInspection(const NativeStaticCharacterInspectionAsset&,std::string& error);
    const NativeStaticCharacterInspectionAsset* static_asset_{};
    struct Draw
    {
        std::uint32_t stream, count;
        bgfx::IndexBufferHandle index;
        bgfx::TextureHandle texture;
        std::array<float, 4> color;
        float cutoff;
        std::uint32_t sampler_flags;
        bool transparent;
        std::size_t primitive;
        std::array<float,3> center{};
        std::string semantic;
        std::string region;
        float eye_catchlight{};
        bgfx::TextureHandle hair_texture = BGFX_INVALID_HANDLE;
        std::array<float,4> hair_band{};
        bgfx::TextureHandle face_texture = BGFX_INVALID_HANDLE;
        std::optional<CharacterFaceField> face_field;
        float outline_width_scale = 1.0F;
        bool use_outline_vertex_alpha = false;
        std::optional<CharacterCameraCorrection> camera_correction;
        FaceLayerRole face_layer = FaceLayerRole::None;
        std::optional<std::size_t> expression_stream;
        std::array<float,4> hair_art{.21F,.33F,.53F,1.F};
        bool hair_mask_mips=false;
        float shadow_bias_strength=0.F;
        bgfx::TextureHandle ink_texture=BGFX_INVALID_HANDLE;
        std::optional<CharacterSurfaceInk> surface_ink;
        std::optional<CharacterRampNormalGuide> ramp_normal_guide;
        std::optional<CharacterEyeOverlayStack> eye_overlay_stack;
    };
    std::optional<std::vector<std::vector<float>>> BuildExpressionMix(std::span<const CharacterExpressionAmount> mix) const;
    bool UpdatePreparedExpression(std::span<const CharacterMatrix> world,std::vector<std::vector<float>> next,
        bool preserve_garment_exposure,bool ordinary_garment_hem,bool plain_geometry);
    CameraGeometryPlan PrepareCameraGeometry(const std::array<float,3>& position,float yaw,
        const std::array<float,3>& eye,bool perspective,bool strict,
        std::vector<CameraMorphEvaluation>* evaluations) const;
    void BindGeometry(const Draw& draw,const CameraGeometry* geometry) const;
    void BindCameraCorrection(const Draw& draw,const float* model,const std::array<float,3>& eye,bool perspective) const;
    bgfx::UniformHandle camera_correction_ = BGFX_INVALID_HANDLE;
    std::optional<std::vector<std::uint32_t>> BuildColorBlendOrder(const float* model,
        const std::array<float,3>& eye,const std::array<float,3>& forward,const CameraGeometry* geometry) const;
    bool face_layers_{}, has_camera_morph_{},eye_overlay_stacks_{};
    const SkinnedCharacter* asset_{};
    std::vector<Draw> draws_;
    // Recorder alone can call this read-only base-stream evaluator. Keep it
    // in the renderer TU so the exact CPU skin arithmetic has renderer flags.
    std::optional<std::vector<std::array<float,3>>> ReadPublishedBaseSkinPositions(
        std::size_t primitive,std::span<const std::uint32_t> indices) const;
    std::vector<CharacterMatrix> current_pose_;
    bool pose_publication_valid_=false;
    std::vector<bgfx::DynamicVertexBufferHandle> streams_;
    // Immutable base-vertex cache, capped per actor; morphs use the original path.
    std::vector<std::vector<CharacterBindPoint>> bind_points_;
    std::vector<bgfx::DynamicVertexBufferHandle> expression_streams_;
    // Empty per-primitive entry = no authored expression contribution.
    std::vector<std::vector<float>> expression_weights_;
    struct GarmentGpuContact
    {
        std::uint32_t width{},height{};
        std::vector<std::uint8_t> alpha;
        std::uint32_t outer_width{},outer_height{};
        std::vector<std::uint8_t> outer_alpha;
        std::vector<std::array<float,3>> positions,normals,displacements,hem_displacements;
        bool hem_requested=false,layer_requested=true;
        std::vector<std::array<float,3>> simulated;
        std::uint64_t simulation_revision{},applied_revision{};
    };
    std::vector<GarmentGpuContact> garment_masks_;
    std::vector<fate::npr::GarmentContactResult> garment_results_;
    std::vector<fate::npr::GarmentHemArtResult> garment_hem_results_;
    std::vector<std::optional<fate::npr::UnderGarmentLayerResult>> garment_layer_results_;
    bool current_ordinary_hem_=false,current_plain_geometry_=false;
    // Optional isolated 4x4 RGB8 fixture observation at the actual decode/
    // upload call. Normally null; no public API, no persistent pixels.
    std::array<std::array<std::uint8_t,64>,4>* base_texture_decode_evidence_{};
    std::vector<bgfx::TextureHandle> images_;
    // Separate explicit local typed opaque profile; image index + storage
    // policy are different caches. Ordinary base, hair/face data and
    // coverage-preserving hair mips never use this policy or cache.
    const NativeGenericMultisurfaceTexturedReview* reviewed_opaque_mip_source_{};
    std::vector<bgfx::TextureHandle> reviewed_opaque_mip_images_;
    std::array<std::array<std::uint8_t,84>,4>* reviewed_opaque_mip_evidence_{};
    struct HairCutoutTexture
    {
        std::uint32_t image;
        std::uint8_t cutoff;
        bgfx::TextureHandle handle;
    };
    std::vector<HairCutoutTexture> hair_cutout_textures_;
    std::vector<bgfx::TextureHandle> mask_images_,mip_hair_mask_images_;
    bgfx::TextureHandle white_ = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle program_ = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle outline_program_ = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle cast_program_=BGFX_INVALID_HANDLE;
    bgfx::UniformHandle cast_options_=BGFX_INVALID_HANDLE;
    std::optional<std::array<float,6>> cast_bounds_;
    std::uint64_t pose_revision_{};
    bgfx::UniformHandle outline_viewport_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle outline_light_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle outline_ink_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle sampler_ = BGFX_INVALID_HANDLE;
    float impact_amount_{};
    std::array<float,3> exposure_linear_{1.F,1.F,1.F};
    bgfx::UniformHandle impact_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle shadow_bias_=BGFX_INVALID_HANDLE;
    bgfx::UniformHandle ramp_normal_guide_=BGFX_INVALID_HANDLE;
    bgfx::UniformHandle static_face_key_=BGFX_INVALID_HANDLE,static_face_tint_=BGFX_INVALID_HANDLE;
    bgfx::UniformHandle options_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle hair_sampler_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle hair_band_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle hair_art_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle view_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle hard_depth_sampler_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle face_reveal_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle face_sampler_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle face_field_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle face_paint_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle face_uv_rect_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle face_right_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle face_forward_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle ink_sampler_=BGFX_INVALID_HANDLE,ink_params_=BGFX_INVALID_HANDLE,ink_tint_=BGFX_INVALID_HANDLE;
};
