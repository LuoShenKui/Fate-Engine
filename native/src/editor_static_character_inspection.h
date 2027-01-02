#pragma once

#include "native_static_character_inspection_source.h"
#include "native_static_character_revision_manifest.h"
#include "native_edit_session.h"
#include "scene_renderer.h"

#include <functional>

// Editor-only isolated static preview. No Project/actor binding, no signing,
// and no mutation of the ordinary NativeEditSession. The owner of ordinary
// scene_ drives one transition per Draw, with no other scene producer.
class EditorStaticCharacterInspection final
{
public:
    enum class Phase { Idle, PendingEnter, Active, PendingRestore, RestoreBlocked };
    struct Frame
    {
        bgfx::TextureHandle color = BGFX_INVALID_HANDLE, raster_color = BGFX_INVALID_HANDLE;
        std::uint16_t width{},height{},raster_width{},raster_height{};
        unsigned raster_scale{};
    };
    using RestoreOrdinary=std::function<std::unique_ptr<SceneRenderer>(std::string&)>;

    Phase State()const noexcept{return phase_;}
    bool Busy()const noexcept{return phase_!=Phase::Idle;}
    const NativeStaticCharacterInspectionAsset* Asset()const noexcept{return revision_owner_?&revision_owner_->Asset():asset_.get();}
    const NativeVerifiedStaticCharacterRevision* Revision()const noexcept{return revision_owner_.get();}
    const fate::static_character_inspection::MetricFrame* Framing()const noexcept{return Asset()?&framing_:nullptr;}
    const std::filesystem::path& SourcePath()const noexcept{return source_;}

    // Only the owning workspace may call: busy includes any other modal,
    // export, audition, Play, drag, character Creator or moving preview.
    bool Request(const NativeEditSession&,bool workspace_busy,const std::filesystem::path&,
        std::string_view expected_sha,const std::array<std::string,3>& material_names,
        std::array<float,3> pivot,float radius,std::string_view front,std::string& error);
    // Typed sealed artist revision, after explicit external path consent.
    // Full actual closure is verified again before exclusive entry.
    bool RequestRevision(const NativeEditSession&,bool workspace_busy,
        const NativeStaticCharacterRevisionMetadata::Ptr& selected,std::string& error);
    // NEXT Draw only. Current source and original session checked before
    // releasing ordinary renderer. Failed static init schedules restore.
    bool Enter(const NativeEditSession&,bool workspace_busy,std::unique_ptr<SceneRenderer>& ordinary,std::string& error);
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
    NativeStaticCharacterRevisionMetadata::Ptr revision_metadata_;
    NativeVerifiedStaticCharacterRevision::Ptr revision_owner_;
    std::optional<NativeFidelityProfile> style_;
    std::unique_ptr<SceneViewportTarget> raster_,logical_;
    std::unique_ptr<SceneRenderer> renderer_;
};
