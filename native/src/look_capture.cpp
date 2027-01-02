#include "look_capture.h"
#include "native_static_character_inspection_source.h"
#include "native_static_face_light_profile.h"
#include "native_project.h"
#include "scene_renderer.h"
#include "npr_stage_compare.h"
#include "npr_stage_output.h"

#include <bimg/bimg.h>
#include <bx/file.h>
#include <bx/readerwriter.h>
#include <json.hpp>
#include <picosha2.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <iostream>
#include <iterator>
#include <vector>
#ifdef __linux__
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace
{
using nlohmann::json;
constexpr std::uint16_t width = 640, height = 480;

// Private inspection output only, never used by old shared Look writers.
// Trusted quiescent owner directory; no security promise against concurrent
// same-UID replacement, but hold exact directory inode and refuse drift.
class PrivateInspectionOutput final {
public:
    explicit PrivateInspectionOutput(const std::filesystem::path& path):path_(path)
    {
#ifdef __linux__
        if(::mkdir(path_.c_str(),0700)!=0)return; // exclusive fresh, never chmod old
        struct stat made{},opened{};
        if(::lstat(path_.c_str(),&made)!=0||!S_ISDIR(made.st_mode)||made.st_uid!=::geteuid()||
            (made.st_mode&07777)!=0700)return;
        fd_=::open(path_.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
        if(fd_<0||::fstat(fd_,&opened)!=0||opened.st_dev!=made.st_dev||opened.st_ino!=made.st_ino||
            !SameDirectory()){if(fd_>=0)::close(fd_);fd_=-1;}
#endif
    }
    ~PrivateInspectionOutput(){
#ifdef __linux__
        if(fd_>=0)::close(fd_);
#endif
    }
    PrivateInspectionOutput(const PrivateInspectionOutput&)=delete;
    PrivateInspectionOutput& operator=(const PrivateInspectionOutput&)=delete;
    bool Ready()const{return SameDirectory();}
    bool Publish(std::string_view name,std::string_view bytes)const
    {
#ifdef __linux__
        if(!SameDirectory()||name.empty()||name=="."||name==".."||name.find('/')!=std::string_view::npos||
            name.find('\0')!=std::string_view::npos||bytes.empty())return false;
        const std::string dest(name),pending=dest+".pending";
        const auto file=::openat(fd_,pending.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
        if(file<0)return false;
        std::size_t pos=0;
        while(pos<bytes.size()){
            const auto n=::write(file,bytes.data()+pos,bytes.size()-pos);
            if(n<0&&errno==EINTR)continue;
            if(n<=0)break;
            pos+=static_cast<std::size_t>(n);
        }
        struct stat own{};
        const bool complete=pos==bytes.size()&&::fstat(file,&own)==0&&S_ISREG(own.st_mode)&&
            own.st_uid==::geteuid()&&(own.st_mode&07777)==0600&&own.st_nlink==1&&
            own.st_size==static_cast<off_t>(bytes.size());
        const bool closed=::close(file)==0;
        const auto matches=[&](const std::string& leaf){
            struct stat current{};
            return ::fstatat(fd_,leaf.c_str(),&current,AT_SYMLINK_NOFOLLOW)==0&&S_ISREG(current.st_mode)&&
                current.st_dev==own.st_dev&&current.st_ino==own.st_ino&&current.st_uid==own.st_uid&&
                (current.st_mode&07777)==0600&&current.st_size==own.st_size;
        };
        if(!complete||!closed||!SameDirectory()||!matches(pending)||
           ::linkat(fd_,pending.c_str(),fd_,dest.c_str(),0)!=0)return false;
        if(!SameDirectory()||!matches(dest)||!matches(pending))return false;
        // Only remove the just-published own inode link. Existing targets,
        // failed/partial output and unrelated directory entries are retained.
        // Publication already succeeded. A failed cleanup leaves only the
        // own diagnostic pending link; do not mislabel complete bytes aborted.
        (void)::unlinkat(fd_,pending.c_str(),0);
        return SameDirectory()&&matches(dest);
#else
        (void)name;(void)bytes;return false;
#endif
    }
private:
    bool SameDirectory()const
    {
#ifdef __linux__
        struct stat a{},b{};
        return fd_>=0&&::fstat(fd_,&a)==0&&::lstat(path_.c_str(),&b)==0&&
            S_ISDIR(a.st_mode)&&S_ISDIR(b.st_mode)&&a.st_dev==b.st_dev&&a.st_ino==b.st_ino&&
            a.st_uid==::geteuid()&&b.st_uid==a.st_uid&&(a.st_mode&07777)==0700&&(b.st_mode&07777)==0700;
#else
        return false;
#endif
    }
    std::filesystem::path path_;
    int fd_=-1;
};

bool PublishPrivateStaticPng(const PrivateInspectionOutput& private_output,const std::filesystem::path& file,
    const std::vector<std::uint8_t>& pixels,std::string& digest)
{
        // Pinned bimg tagged PNG writer is used unchanged, but write to
        // bounded memory then publish the exact complete bytes exclusively.
        std::vector<std::uint8_t> png(2U*1024U*1024U);
        bx::StaticMemoryBlockWriter writer(png.data(),static_cast<std::uint32_t>(png.size()));
        bx::Error error;
        const auto encoded=bimg::imageWritePng(&writer,width,height,std::uint32_t(width)*4,
            pixels.data(),bimg::TextureFormat::RGBA8,bgfx::getCaps()->originBottomLeft,
            bimg::ColorPrimaries::Bt709,bimg::ColorTransfer::Srgb,&error);
        if(encoded<=0||!error.isOk()||writer.seek(0,bx::Whence::End)!=encoded||std::size_t(encoded)>png.size())return false;
        const std::string_view bytes(reinterpret_cast<const char*>(png.data()),static_cast<std::size_t>(encoded));
        if(!private_output.Publish(file.filename().string(),bytes))return false;
        digest=picosha2::hash256_hex_string(bytes.begin(),bytes.end());return true;
}

bool WriteLook(SceneRenderer& scene,SceneViewportTarget& viewport,
    const std::filesystem::path& file,std::string& digest,std::string& linear_digest,
    std::vector<std::uint8_t>* raw=nullptr,const PrivateInspectionOutput* private_output=nullptr)
{
    const auto color = scene.SubmitViewport(viewport,width,height);
    if (!bgfx::isValid(color)) return false;
    const auto read = bgfx::createTexture2D(width,height,false,1,bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    if (!bgfx::isValid(read)) return false;
    bgfx::blit(SceneRenderer::viewport_view+1,{.handle=read},{.handle=color});
    bgfx::frame();
    std::vector<std::uint8_t> pixels(std::size_t(width)*height*4);
    const auto ready = bgfx::read({.handle=read},pixels.data());
    if (ready != UINT32_MAX) while (bgfx::frame() < ready) {}
    bgfx::destroy(read);
    if (ready == UINT32_MAX) return false;

    // The native RGBA8 scene target stores linear light values. A PNG viewer
    // expects sRGB: encode the transfer curve for review, retaining raw evidence.
    linear_digest = picosha2::hash256_hex_string(pixels.begin(),pixels.end());
    if (raw) *raw=pixels;
    if(!fate::npr::EncodeLinearRgba8Srgb(pixels))return false;
    if(private_output)return PublishPrivateStaticPng(*private_output,file,pixels,digest);
    bx::FileWriter writer;
    bx::Error error;
    const auto utf8 = file.u8string();
    if (!bx::open(&writer,reinterpret_cast<const char*>(utf8.c_str()),false,&error)) return false;
    const auto encoded = bimg::imageWritePng(&writer,width,height,std::uint32_t(width)*4,
        pixels.data(),bimg::TextureFormat::RGBA8,bgfx::getCaps()->originBottomLeft,
        bimg::ColorPrimaries::Bt709,bimg::ColorTransfer::Srgb,&error);
    bx::close(&writer);
    if (encoded <= 0 || !error.isOk()) return false;
    std::ifstream input(file,std::ios::binary);
    if (!input) return false;
    digest = picosha2::hash256_hex_string(std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>());
    return !input.bad();
}

// True 2x native character raster and existing GPU four-tap linear
// resolve. Copy both same-frame images only after producer+resolve, before
// resource reuse; retain private linear bytes for independent CPU oracle.
bool WriteStaticResolvedLook(SceneRenderer& scene,SceneViewportTarget& raster,SceneViewportTarget& logical,
    const PrivateInspectionOutput& output,const std::filesystem::path& file,std::string& digest,
    std::string& linear_digest,std::vector<std::uint8_t>& low,json& proof)
{
    constexpr std::uint16_t rw=2*width,rh=2*height;
    std::vector<std::uint8_t> high(std::size_t(rw)*rh*4);
    low.resize(std::size_t(width)*height*4);
    const auto make=[](unsigned w,unsigned h){return bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);};
    const auto high_read=make(rw,rh),low_read=make(width,height);
    struct Targets{
        bgfx::TextureHandle high,low;
        ~Targets(){if(bgfx::isValid(high))bgfx::destroy(high);if(bgfx::isValid(low))bgfx::destroy(low);}
    } targets{high_read,low_read};
    if(!bgfx::isValid(high_read)||!bgfx::isValid(low_read)||high_read.idx==low_read.idx)return false;
    const auto* caps=bgfx::getCaps();
    if(!caps)return false;
    const auto order=fate::npr::BuildNativePassOrder(caps->limits.maxViews,false);
    constexpr auto copy_view=fate::npr::comparison_ui;
    if(!order.valid||!fate::npr::Before(order,fate::npr::viewport_color,fate::npr::viewport_resolve)||
        !fate::npr::Before(order,fate::npr::viewport_resolve,copy_view))return false;
    // Any partial producer/resolve queue is consumed before target or
    // readback resources are destroyed. No hidden frame inside renderer.
    struct Drain {
        bool done=false;
        ~Drain(){if(!done)bgfx::frame();bgfx::resetView(fate::npr::comparison_ui);}
    } drain;
    const auto color=scene.SubmitResolvedViewport(raster,logical,width,height);
    if(!bgfx::isValid(color)||!bgfx::isValid(raster.Color())||raster.Width()!=rw||raster.Height()!=rh||
        logical.Width()!=width||logical.Height()!=height||raster.Samples()!=1||logical.Samples()!=1||
        !raster.HasStencil()||color.idx!=logical.Color().idx||
        raster.Framebuffer().idx==logical.Framebuffer().idx)return false;
    // Strict attachment ownership, including depth/stencil and both copies.
    const std::array attachments{raster.Color().idx,raster.DepthAttachment().idx,logical.Color().idx,logical.DepthAttachment().idx,
        high_read.idx,low_read.idx};
    for(unsigned i=0;i<attachments.size();++i){
        if(attachments[i]==bgfx::kInvalidHandle)return false;
        for(unsigned j=0;j<i;++j)if(attachments[i]==attachments[j])return false;
    }
    bgfx::setViewOrder(0,order.count,order.ids.data());bgfx::setViewMode(copy_view,bgfx::ViewMode::Sequential);
    bgfx::blit(copy_view,{.handle=high_read},{.handle=raster.Color()});
    bgfx::blit(copy_view,{.handle=low_read},{.handle=color});
    auto frame=bgfx::frame();drain.done=true;
    const auto hready=bgfx::read({.handle=high_read},high.data()),lready=bgfx::read({.handle=low_read},low.data());
    // Both valid readback handles have queued actual reads. Pinned bgfx
    // returns submitFrame+2 modulo uint32; UINT32_MAX is a real ready
    // frame at wrap. Never free either staging texture/buffer early.
    while(!fate::npr::TrioReadbackFrameReached(frame,hready)||
          !fate::npr::TrioReadbackFrameReached(frame,lready))frame=bgfx::frame();
    unsigned max_error=0,mixed=0,not_point=0;
    for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){
        const auto at=(std::size_t(2*y)*rw+2*x)*4,low_at=(std::size_t(y)*width+x)*4;
        bool cell_mixed=false,cell_not_point=false;
        for(unsigned c=0;c<4;++c){
            const unsigned a=high[at+c],b=high[at+4+c],d=high[at+std::size_t(rw)*4+c],e=high[at+std::size_t(rw)*4+4+c];
            const unsigned mean=(a+b+d+e+2)/4;
            max_error=std::max(max_error,static_cast<unsigned>(std::abs(int(low[low_at+c])-int(mean))));
            if(c<3){cell_mixed|=a!=b||a!=d||a!=e;cell_not_point|=low[low_at+c]!=a;}
        }
        mixed+=cell_mixed;not_point+=cell_not_point;
    }
    if(max_error>1||mixed<16||not_point<16)return false;
    const std::string high_name=file.stem().string()+"-raw-2x.rgba",low_name=file.stem().string()+"-logical.rgba";
    const std::string_view high_bytes(reinterpret_cast<const char*>(high.data()),high.size()),low_bytes(reinterpret_cast<const char*>(low.data()),low.size());
    linear_digest=picosha2::hash256_hex_string(low.begin(),low.end());
    const auto high_sha=picosha2::hash256_hex_string(high.begin(),high.end());
    if(!output.Publish(high_name,high_bytes)||!output.Publish(low_name,low_bytes))return false;
    auto srgb=low;
    if(!fate::npr::EncodeLinearRgba8Srgb(srgb)||!PublishPrivateStaticPng(output,file,srgb,digest))return false;
    proof={{"raw_file",high_name},{"raw_sha256",high_sha},{"logical_file",low_name},{"logical_sha256",linear_digest},
        {"raw_resolution",{rw,rh}},{"logical_resolution",{width,height}},{"max_rgba_lsb_error",max_error},
        {"mixed_rgb_cells",mixed},{"not_point_rgb_cells",not_point},{"compared_rgba_channels",std::size_t(width)*height*4}};
    return true;
}

// Fixed native bind-pose head inspection. No timeline, cloth, animation,
// player input, or camera easing is advanced; only the review-local camera and
// authored Fidelity are changed. Stable metric framing makes comparisons honest.
bool CaptureHead360(const NativeProject& project,SceneRenderer& renderer,SceneViewportTarget& viewport,
    std::uint32_t head,const std::filesystem::path& output)
{
    const auto& actor=*project.character;
    if(head>=actor.bind_world.size()||head>=actor.node_names.size()||
        actor.node_names[head].empty()||std::ranges::count(actor.node_names,actor.node_names[head])!=1||
        actor.bind_world.empty())return false;
    if(!renderer.SetCharacterPoseExpression(actor.bind_world,{}))return false;
    // Hash the actual bind-world matrices in a stable JSON representation; no
    // implicit motion time, actor-local mutation, or previous frame state.
    const auto pose_json=json(actor.bind_world).dump();
    const auto pose_sha=picosha2::hash256_hex_string(pose_json.begin(),pose_json.end());
    const auto& anchor=actor.bind_world[head];const auto p=project.character_position;
    constexpr float radius=.55F,head_center_offset=.105F,elevation=.018F,fov=55.F;
    const float front=actor.faces_negative_z?-1.F:1.F;
    const std::array pivot{p[0]+anchor[12],p[1]+anchor[13]+head_center_offset,p[2]+anchor[14]};
    if(!std::ranges::all_of(pivot,[](float f){return std::isfinite(f);}))return false;
    constexpr float q=.7071067811865475244F;
    struct Angle{int degrees;float sin_angle,cos_angle;};
    // Exact quadrant directions avoid tiny sin(pi) drift in the rear/profile.
    constexpr std::array angles{Angle{0,0.F,1.F},Angle{45,q,q},Angle{90,1.F,0.F},
        Angle{135,q,-q},Angle{180,0.F,-1.F},Angle{-135,-q,-q},Angle{-90,-1.F,0.F},Angle{-45,-q,q}};
    json evidence{{"schema","fate.native.head-inspection.v1"},{"capture_mode","head360_bind_pose"},
        {"scene_sha256",project.scene_runtime_sha256},{"recipe_sha256",project.recipe_sha256},
        {"character_sha256",project.character_runtime_sha256},{"material_sha256",project.character_material_sha256},
        {"identity_sha256",project.character_identity_sha256},{"anchor_node",actor.node_names[head]},{"anchor_node_index",head},
        {"pose",{{"kind","bind"},{"matrices_sha256",pose_sha},{"matrix_count",actor.bind_world.size()},
            {"sample_seconds",nullptr},{"expression","neutral"},{"animation_advanced",false},{"physics_advanced",false}}},
        {"framing",{{"camera_target",pivot},{"horizontal_radius_m",radius},{"target_offset_y_m",head_center_offset},
            {"eye_offset_y_m",elevation},{"vertical_fov_degrees",fov},{"near_m",.05F},{"far_m",120.F},
            {"resolution",{width,height}},{"crop","none"},{"faces_negative_z",actor.faces_negative_z},
            {"azimuth_convention","0 front, positive world +X, 180 rear; fixed actor front in bind pose"}}},
        {"renderer","Vulkan offscreen"},{"pixel_encoding","sRGB from linear RGBA8 scene target"},
        {"scope","Native static technical art inspection; not animation, physics, hardware FPS, or artistic acceptance"},
        {"project_modified",false},{"visual_accepted",false},{"images",json::array()}};
    if(project.fidelity_profiles.empty())return false;
    for(std::size_t look=0;look<project.fidelity_profiles.size();++look)
    {
        const auto& style=project.fidelity_profiles[look];
        renderer.ApplyFidelity(style);
        for(const auto& angle:angles)
        {
            const CameraPlacement cam{{pivot[0]+radius*angle.sin_angle,pivot[1]+elevation,
                pivot[2]+front*radius*angle.cos_angle},pivot,true};
            renderer.SetCamera(cam);
            const auto name="look-"+std::to_string(look+1)+"-head-"+std::to_string(angle.degrees)+".png";
            std::string digest,linear;
            if(!WriteLook(renderer,viewport,output/name,digest,linear))return false;
            evidence["images"].push_back({{"file",name},{"profile",style.id},{"azimuth_degrees",angle.degrees},
                {"camera_eye",cam.eye},{"camera_target",cam.target},{"pose_matrices_sha256",pose_sha},
                {"preset_sha256",style.signed_preset_sha256},{"ramp_sha256",style.signed_ramp_sha256},
                {"viewport_samples",style.viewport_samples},{"pixels",{width,height}},
                {"scene_key_light",style.SceneKeyLight()},{"actor_key_light",style.IndependentActorKeyLight()
                    ?json(*style.IndependentActorKeyLight()):json(nullptr)},
                {"actor_key_space",ActorKeySpaceName(style.actor_key_space)},
                {"sha256",std::move(digest)},{"linear_rgba_sha256",std::move(linear)}});
        }
    }
    // Publish completion receipt only after all views were rendered.
    std::ofstream complete(output/"look-review.json",std::ios::binary);
    complete<<evidence.dump(2)<<char(10);complete.close();return static_cast<bool>(complete);
}

// One genuinely isolated stage at a time, on the same signed primary
// character and fixed bind-pose head camera used by Head360. The renderer
// instance is review-local and never mutates a signed Project.
bool CaptureNprStages(const NativeProject& project,SceneRenderer& renderer,SceneViewportTarget& viewport,
    std::uint32_t head,const std::filesystem::path& output,bool& receipt_completed)
{
    const auto& actor=*project.character;
    const auto* profile=project.SelectedFidelity();
    if(!profile||profile->viewport_samples!=1U||!project.additional_actors.empty()||
        head>=actor.bind_world.size()||head>=actor.node_names.size()||
        actor.node_names[head].empty()||std::ranges::count(actor.node_names,actor.node_names[head])!=1||
        !renderer.SetCharacterPoseExpression(actor.bind_world,{}))return false;
    renderer.ApplyFidelity(*profile);
    const bool scene_ink=renderer.OutlineEnabled();
    if(scene_ink!=profile->outlines)return false;
    const auto pose_json=json(actor.bind_world).dump();
    const auto pose_sha=picosha2::hash256_hex_string(pose_json.begin(),pose_json.end());
    const auto& anchor=actor.bind_world[head];const auto p=project.character_position;
    constexpr float radius=.55F,head_center_offset=.105F,elevation=.018F,q=.7071067811865475244F;
    const float front=actor.faces_negative_z?-1.F:1.F;
    const std::array pivot{p[0]+anchor[12],p[1]+anchor[13]+head_center_offset,p[2]+anchor[14]};
    if(!std::ranges::all_of(pivot,[](float f){return std::isfinite(f);}))return false;
    enum class Kind { Eye, Hair, Face, Reveal, ActorOutline, CameraMorph, ActorKey, FaceKey };
    struct Stage {Kind kind;const char* id;bool configured,color_only;const char* scope;};
    const auto actor_key=profile->IndependentActorKeyLight();
    const std::array stages{
        Stage{Kind::Eye,"eye-detail",profile->eye,false,"Only eligible textured blended Eye catchlight; its authored overlay RGB and local alpha response, opaque geometry unchanged"},
        Stage{Kind::Hair,"hair-detail",profile->hair,true,"Only Hair material detail; alpha-tested geometry unchanged"},
        Stage{Kind::Face,"face-detail",profile->face,true,"Only Face material detail/field, independent Face key retained"},
        Stage{Kind::Reveal,"face-layer-reveal",renderer.SupportsCharacterFaceLayerPreview(),false,
            "Only stencil/depth-gated face reveal; ordinary transparency retained"},
        Stage{Kind::ActorOutline,"actor-outline",scene_ink,false,"Only actor hull and its outline coverage; scene/door ink retained"},
        Stage{Kind::CameraMorph,"authored-camera-morph",std::ranges::any_of(actor.primitives,[](const auto& primitive)
            {return !primitive.camera_morphs.empty();}),false,"Only explicitly authored camera morph; other camera correction retained"},
        Stage{Kind::ActorKey,"independent-actor-key",actor_key.has_value(),false,
            "Actor key falls back to scene key, including light-dependent actor outline width; Face key, exposure and shadow tint retained"},
        Stage{Kind::FaceKey,"independent-face-key",profile->face_key.has_value(),true,
            "Only independent Face/Skin key including its optional tint disabled; actor key retained"}};
    const auto toggle=[&](Kind k,bool enabled) {
        switch(k)
        {
        case Kind::Eye: renderer.SetCharacterEyeDetailEnabled(enabled);break;
        case Kind::Hair: renderer.SetCharacterHairDetailEnabled(enabled);break;
        case Kind::Face: renderer.SetCharacterFaceDetailEnabled(enabled);break;
        case Kind::Reveal: renderer.SetCharacterFaceLayersEnabled(enabled);break;
        case Kind::ActorOutline: renderer.SetActorOutlineReviewEnabled(enabled);break;
        case Kind::CameraMorph: renderer.SetCharacterCameraMorphEnabled(enabled);break;
        case Kind::ActorKey: return renderer.SetActorKeyLight(enabled?actor_key:std::nullopt,profile->actor_key_space);
        case Kind::FaceKey: return renderer.SetFaceKeyLight(enabled?profile->face_key:std::nullopt);
        }
        return true;
    };
    struct Angle {int degrees;float sin_angle,cos_angle;};
    constexpr std::array angles{Angle{0,0.F,1.F},Angle{45,q,q},Angle{180,0.F,-1.F}};
    const auto face_key=profile->face_key?
        json{{"direction",profile->face_key->direction},{"space",ActorKeySpaceName(profile->face_key->space)},
            {"tint_linear",profile->face_key->tint_linear?json(*profile->face_key->tint_linear):json(nullptr)}}:json(nullptr);
    json evidence{{"schema","fate.native.npr-stage-review.v1"},{"capture_mode","primary_head_stage_ab_a"},
        {"scene_sha256",project.scene_runtime_sha256},{"recipe_sha256",project.recipe_sha256},
        {"character_sha256",project.character_runtime_sha256},{"material_sha256",project.character_material_sha256},
        {"identity_sha256",project.character_identity_sha256},{"anchor_node",actor.node_names[head]},{"anchor_node_index",head},
        {"pose",{{"kind","bind"},{"matrices_sha256",pose_sha},{"matrix_count",actor.bind_world.size()},
            {"expression","neutral"},{"animation_advanced",false},{"physics_advanced",false}}},
        {"framing",{{"camera_target",pivot},{"horizontal_radius_m",radius},{"target_offset_y_m",head_center_offset},
            {"eye_offset_y_m",elevation},{"vertical_fov_degrees",55.F},{"near_m",.05F},{"far_m",120.F},
            {"resolution",{width,height}},{"crop","none"},{"faces_negative_z",actor.faces_negative_z}}},
        {"fidelity",{{"id",profile->id},{"preset_sha256",profile->signed_preset_sha256},
            {"ramp_sha256",profile->signed_ramp_sha256},{"viewport_samples",profile->viewport_samples},
            {"scene_key_light",profile->SceneKeyLight()},{"actor_key_light",actor_key?json(*actor_key):json(nullptr)},
            {"actor_key_space",ActorKeySpaceName(profile->actor_key_space)},{"face_key",face_key},
            {"actor_exposure_linear",profile->actor_exposure_linear},{"actor_shadow_tint_linear",
                profile->actor_shadow_tint_linear?json(*profile->actor_shadow_tint_linear):json(nullptr)},
            {"scene_outline_enabled",scene_ink}}},
        {"renderer","Vulkan offscreen"},{"pixel_encoding","sRGB from linear RGBA8 scene target"},
        {"scope","Read-only static primary actor and scene geometry; closed default doors; no scene peers, animation, physics or product/art acceptance"},
        {"project_modified",false},{"visual_accepted",false},{"views",json::array()}};
    bool completed=true;
    std::size_t active_count=0,observed_count=0;
    for(const auto& angle:angles)
    {
        const CameraPlacement camera{{pivot[0]+radius*angle.sin_angle,pivot[1]+elevation,
            pivot[2]+front*radius*angle.cos_angle},pivot,true};
        renderer.SetCamera(camera);
        const auto stem="stage-"+std::to_string(angle.degrees);
        std::vector<std::uint8_t> baseline;
        const auto capture=[&](std::string name,std::vector<std::uint8_t>& raw)->std::optional<json> {
            std::string digest,linear;
            if(!WriteLook(renderer,viewport,output/name,digest,linear,&raw))return {};
            return json{{"file",std::move(name)},{"sha256",std::move(digest)},{"linear_rgba_sha256",std::move(linear)}};
        };
        const auto base=capture(stem+"-baseline.png",baseline);
        if(!base)return false;
        const auto shadow_state=[&] {
            return std::array<std::uint64_t,4>{renderer.StaticShadowBuildCount(),renderer.ActorShadowBuildCount(),
                renderer.SceneShadowsActive(),renderer.ActorShadowActive()};
        };
        const auto baseline_shadow=shadow_state();
        json view{{"azimuth_degrees",angle.degrees},{"camera_eye",camera.eye},{"camera_target",camera.target},
            {"pose_matrices_sha256",pose_sha},{"baseline",*base},
            {"shadow_state",{{"static_builds",baseline_shadow[0]},{"actor_builds",baseline_shadow[1]},
                {"static_active",bool(baseline_shadow[2])},{"actor_active",bool(baseline_shadow[3])}}},
            {"stages",json::array()}};
        for(const auto& stage:stages)
        {
            json record{{"id",stage.id},{"configured",stage.configured},{"color_only",stage.color_only},{"scope",stage.scope}};
            if(!stage.configured){record["status"]="inactive";view["stages"].push_back(std::move(record));continue;}
            ++active_count;
            std::vector<std::uint8_t> off,replay;
            if(!toggle(stage.kind,false))return false;
            const bool scene_ink_off=renderer.OutlineEnabled()==scene_ink;
            const auto isolated=capture(stem+"-"+stage.id+"-off.png",off);
            const bool shadows_off=shadow_state()==baseline_shadow;
            // Restore even if the disabled capture failed.
            if(!toggle(stage.kind,true)||!isolated)return false;
            const bool scene_ink_replay=renderer.OutlineEnabled()==scene_ink;
            const auto restored=capture(stem+"-"+stage.id+"-restored.png",replay);
            if(!restored)return false;
            const bool shadows_retained=shadows_off&&shadow_state()==baseline_shadow;
            const auto diff=fate::npr::CompareStagePixels(baseline,off,width,height,bgfx::getCaps()->originBottomLeft);
            if(!diff)return false;
            const bool exact=baseline==replay && (*base)["sha256"]==(*restored)["sha256"] &&
                (*base)["linear_rgba_sha256"]==(*restored)["linear_rgba_sha256"];
            const bool scene_ink_retained=scene_ink_off&&scene_ink_replay;
            const auto status=fate::npr::StageReviewStatus(true,exact&&scene_ink_retained&&shadows_retained,stage.color_only,*diff);
            completed &= status!="failed";
            observed_count += status=="observed";
            record.update(json{{"status",status},{"disabled",*isolated},{"restored",*restored},
                {"baseline_replay_exact",exact},{"scene_outline_state_retained",scene_ink_retained},
                {"scene_shadow_cache_state_retained",shadows_retained},
                {"changed_rgb_pixels",diff->changed_rgb},{"changed_alpha_pixels",diff->changed_alpha},
                {"maximum_linear_rgb_delta_8bit",diff->maximum_rgb_delta},{"changed_rgb_bounds_png_inclusive",
                    diff->rgb_bounds?json(*diff->rgb_bounds):json(nullptr)}});
            view["stages"].push_back(std::move(record));
        }
        evidence["views"].push_back(std::move(view));
    }
    evidence["result"]=completed?"completed":"failed";
    evidence["active_stage_view_cases"]=active_count;evidence["observed_stage_view_cases"]=observed_count;
    // An unobserved stage is not failure or proof of visual quality; a
    // failed restoration/isolation is a real diagnostic failure.
    evidence["png_image_count"]=evidence["views"].size()+2U*active_count;
    receipt_completed=fate::npr::PublishStageJson(output,"npr-stage-review.json",evidence.dump(2)+'\n');
    return completed&&receipt_completed;
}

bool CaptureFaceLayerPairs(const NativeProject& project,SceneRenderer& renderer,SceneViewportTarget& viewport,
    std::uint32_t head,const std::filesystem::path& output)
{
    const auto& motion=*project.character_locomotion;
    const auto* fidelity=project.SelectedFidelity();
    if (!fidelity || fidelity->viewport_samples!=1U)
    {
        std::cerr << "Face-layer comparison requires a selected 1x Fidelity preset.\n";
        return false;
    }
    renderer.ApplyFidelity(*fidelity);
    if (!renderer.SupportsCharacterFaceLayerPreview()) return false;

    const auto p=project.character_position;
    const float forward=project.character->faces_negative_z ? -1.F : 1.F;
    json report{{"schema","fate.native.face-layer-compare.v1"},
        {"scene_sha256",project.scene_runtime_sha256},{"recipe_sha256",project.recipe_sha256},
        {"character_sha256",project.character_runtime_sha256},{"material_sha256",project.character_material_sha256},
        {"fidelity",fidelity->id},{"viewport_samples",fidelity->viewport_samples},{"outlines",fidelity->outlines},
        {"resolution",{width,height}},{"renderer","Vulkan offscreen"},
        {"scope","Isolated face-layer switch; sampled authored poses, not live player timing or art acceptance"},
        {"cases",json::array()}};
    if(!project.character_identity_sha256.empty()) report["identity_sha256"]=project.character_identity_sha256;
    std::size_t front_pixels=0,rear_pixels=0;
    bool exact_replay=true;
    const CharacterMotionClip* clips[]{&motion.clips[1],&*motion.sprint_clip};
    constexpr const char* clip_names[]{"walk","sprint"};
    constexpr std::array<int,7> angles{-90,-45,0,45,90,135,180};
    constexpr std::array<float,2> distances{0.79F,2.90F};
    for (std::size_t clip=0; clip<std::size(clips); ++clip)
    {
        NativeCharacterMotion pose;
        if (!pose.Initialize(*project.character,*clips[clip])) return false;
        for (const float phase : {0.12F,0.56F})
        {
            const float at=clips[clip]->duration_seconds*phase;
            if (!pose.SampleLoop(at) || !renderer.SetCharacterPose(pose.WorldPose())) return false;
            const auto& m=pose.WorldPose()[head];
            for (std::size_t distance=0; distance<distances.size(); ++distance)
            for (const int angle : angles)
            {
                const bool near=distance==0;
                const auto yaw=angle*0.01745329252F;
                const auto radius=distances[distance];
                const std::array target{p[0]+m[12],near ? p[1]+m[13]+0.010F : p[1]+0.89F,p[2]+m[14]};
                const CameraPlacement camera{{target[0]+radius*std::sin(yaw),target[1]+(near ? 0.018F : 0.61F),
                    target[2]+forward*radius*std::cos(yaw)},target,true};
                renderer.SetCamera(camera);
                const auto stem=std::string(clip_names[clip])+"-"+(phase<.5F ? "a" : "b")+"-"+
                    (near ? "near-" : "wide-")+std::to_string(angle);
                std::array<std::vector<std::uint8_t>,3> samples;
                json images=json::array();
                constexpr const char* states[]{"off","on","off-repeat"};
                for (std::size_t i=0; i<samples.size(); ++i)
                {
                    renderer.SetCharacterFaceLayersEnabled(i==1);
                    std::string digest,linear;
                    const auto name=stem+"-"+states[i]+".png";
                    if (!WriteLook(renderer,viewport,output/name,digest,linear,&samples[i])) return false;
                    images.push_back({{"file",name},{"sha256",digest},{"linear_rgba_sha256",linear}});
                }
                std::size_t changed=0;
                for (std::size_t i=0; i<samples[0].size(); i+=4)
                    if (!std::equal(samples[0].begin()+i,samples[0].begin()+i+3,samples[1].begin()+i))
                        ++changed;
                const bool replay=samples[0]==samples[2];
                exact_replay &= replay;
                if (std::abs(angle)<90) front_pixels+=changed;
                if (std::abs(angle)==180) rear_pixels+=changed;
                report["cases"].push_back({{"clip",clip_names[clip]},{"pose_seconds",at},{"distance_m",radius},
                    {"angle_degrees",angle},{"eye",camera.eye},{"target",camera.target},
                    {"changed_rgb_pixels",changed},{"off_replay_exact",replay},{"images",std::move(images)}});
            }
        }
    }
    const bool pass=front_pixels>0 && rear_pixels==0 && exact_replay;
    report["result"]=pass ? "passed" : "failed";
    report["front_changed_rgb_pixels"]=front_pixels;
    report["rear_changed_rgb_pixels"]=rear_pixels;
    report["all_off_replays_exact"]=exact_replay;
    std::ofstream receipt(output/"face-layer-comparison.json",std::ios::binary);
    receipt << report.dump(2) << '\n';
    receipt.close();
    return pass && static_cast<bool>(receipt);
}
}

int CaptureNativeLooks(const NativeProject& project,const char* output_directory,NativeLookCapture mode,const char* project_source_path)
{
    const bool sample_motion=mode==NativeLookCapture::Motion;
    const bool orbit=mode==NativeLookCapture::Orbit;
    const bool face_layers=mode==NativeLookCapture::FaceLayers;
    const bool head360=mode==NativeLookCapture::Head360;
    const bool npr_stages=mode==NativeLookCapture::NprStages;
    if (!project.character || project.fidelity_profiles.empty())
    {
        std::cerr << "Look review needs a verified Project character and authored Fidelity presets.\n";
        return EXIT_FAILURE;
    }
    if ((sample_motion || orbit) && !project.character_motion)
    {
        std::cerr << "Motion review needs a declared and verified standalone Ozz motion.\n";
        return EXIT_FAILURE;
    }
    if (face_layers && (!project.character_locomotion || !project.character_locomotion->sprint_clip))
    {
        std::cerr << "Face-layer comparison requires verified Walk and authored Sprint clips.\n";
        return EXIT_FAILURE;
    }
    if(npr_stages&&(!project.SelectedFidelity()||project.SelectedFidelity()->viewport_samples!=1U||
        !project.additional_actors.empty()))
    {
        std::cerr<<"NPR stage review requires a selected 1x Fidelity and single primary actor.\n";
        return EXIT_FAILURE;
    }
    std::optional<std::uint32_t> orbit_head;
    if (orbit || face_layers || head360 || npr_stages)
    {
        for (const auto& material : project.character->materials)
        {
            if (!material.face_field) continue;
            if (orbit_head && *orbit_head!=material.face_field->head)
            {
                std::cerr << "Orbit review needs a unique verified face anchor.\n";
                return EXIT_FAILURE;
            }
            orbit_head=material.face_field->head;
        }
        if (!orbit_head || *orbit_head>=project.character->bind_world.size())
        {
            std::cerr << "Orbit review needs a verified face anchor.\n";
            return EXIT_FAILURE;
        }
    }
    auto native_output = std::filesystem::path(std::u8string(output_directory,output_directory+std::char_traits<char>::length(output_directory)));
    if(npr_stages)
    {
        if(!project_source_path)
        {
            std::cerr<<"NPR stage review requires an output outside the source Project directory.\n";
            return EXIT_FAILURE;
        }
        const auto source=std::filesystem::path(std::u8string(project_source_path,
            project_source_path+std::char_traits<char>::length(project_source_path)));
        const auto safe=fate::npr::StageReviewOutputPath(source,native_output);
        if(!safe)
        {
            std::cerr<<"NPR stage review requires an output outside the source Project directory.\n";
            return EXIT_FAILURE;
        }
        native_output=*safe;
    }
    std::error_code io;
    if (!std::filesystem::create_directory(native_output,io))
    {
        std::cerr << "Look review requires a new output directory.\n";
        return EXIT_FAILURE;
    }
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = init.swapChain.height = 0;
    const auto abort_stage=[&](const char* why) {
        if(!npr_stages)return;
        const json report{{"schema","fate.native.npr-stage-aborted.v1"},{"result","aborted"},
            {"reason",why},{"completed_receipt",false},{"partial_output_preserved",true},
            {"project_modified",false},{"visual_accepted",false},{"scene_sha256",project.scene_runtime_sha256},
            {"recipe_sha256",project.recipe_sha256},{"character_sha256",project.character_runtime_sha256}};
        if(!fate::npr::PublishStageJson(native_output,"npr-stage-aborted.json",report.dump(2)+'\n'))
            std::cerr<<"Could not publish aborted stage diagnostic; partial output is not a completed review.\n";
    };
    if (!bgfx::init(init)){abort_stage("Vulkan initialization failed");return EXIT_FAILURE;}
    bool stage_receipt_completed=false;
    const auto render = [&] {
        if (bgfx::getRendererType() != init.type) return false;
        SceneRenderer renderer;
        SceneViewportTarget viewport;
        if (!renderer.Initialize(project.geometry,false) ||
            !renderer.SetCharacter(*project.character,project.character_position)) return false;
        std::size_t door = 0;
        for (const auto& brick : project.bricks)
        {
            if (brick.id == "fate.door.basic" && !renderer.SetDoorPose(PoseFromDoorHinge(brick.position,false),door++))
                return false;
        }
        if (face_layers) return CaptureFaceLayerPairs(project,renderer,viewport,*orbit_head,native_output);
        if (head360) return CaptureHead360(project,renderer,viewport,*orbit_head,native_output);
        if (npr_stages) return CaptureNprStages(project,renderer,viewport,*orbit_head,native_output,stage_receipt_completed);
        std::vector<float> sample_times;
        NativeCharacterMotion motion;
        if (project.character_motion)
        {
            const auto seconds = project.character_motion->duration_seconds;
            if (sample_motion) sample_times = {0.F,seconds/3.F,seconds*2.F/3.F};
            else if (orbit) sample_times = {seconds*0.12F,seconds*0.56F};
            else sample_times = {seconds*0.5F};
            if (!motion.Initialize(*project.character,*project.character_motion)) return false;
        }
        const auto p = project.character_position;
        const float side = project.character->faces_negative_z ? -1.F : 1.F;
        const std::array views{
            CameraPlacement{{p[0],p[1]+1.5F,p[2]+side*1.15F},{p[0],p[1]+1.24F,p[2]},true},
            CameraPlacement{{p[0]+1.45F,p[1]+1.66F,p[2]+side*2.9F},{p[0],p[1]+0.9F,p[2]},true}
        };
        json evidence{{"schema","fate.native.look-review.v1"},{"scene_sha256",project.scene_runtime_sha256},
            {"recipe",project.recipe_id},{"recipe_sha256",project.recipe_sha256},
            {"character_sha256",project.character_runtime_sha256},
            {"material_sha256",project.character_material_sha256.empty() ? json(nullptr) : json(project.character_material_sha256)},
            {"renderer","Vulkan offscreen"},{"pixel_encoding","sRGB from linear RGBA8 scene target"},
            {"pose",(sample_motion || orbit) ? json{{"kind","sampled_sequence"},{"seconds",sample_times},
                {"motion_sha256",project.character_motion_sha256}} :
                sample_times.empty() ? json{{"kind","bind"}} :
                json{{"kind","sampled_motion"},{"seconds",sample_times.front()},
                    {"motion_sha256",project.character_motion_sha256}}},
            {"scope","render evidence; no artistic or desktop sign-off"},{"images",json::array()}};
        if(!project.character_identity_sha256.empty()) evidence["identity_sha256"]=project.character_identity_sha256;
        constexpr std::array<int,5> orbit_degrees{-60,-45,0,45,60};
        if (orbit)
        {
            evidence["capture_mode"]="actor_orbit";
            evidence["orbit_azimuth_degrees"]=orbit_degrees;
            evidence["anchor_node"]=project.character->node_names[*orbit_head];
        }
        for (std::size_t look=0; look<project.fidelity_profiles.size(); ++look)
        {
            const auto& style = project.fidelity_profiles[look];
            renderer.ApplyFidelity(style);
            const auto frames = sample_times.empty() ? std::size_t{1} : sample_times.size();
            for (std::size_t frame=0; frame<frames; ++frame)
            {
                const json actual_pose = sample_times.empty() ? json(nullptr) : json(sample_times[frame]);
                if (!sample_times.empty() && (!motion.SampleLoop(sample_times[frame]) ||
                    !renderer.SetCharacterPose(motion.WorldPose()))) return false;
                for (std::size_t angle=0; angle<(orbit ? orbit_degrees.size() : views.size()); ++angle)
                {
                    CameraPlacement placement{};
                    std::string camera;
                    if (orbit)
                    {
                        const auto& head=motion.WorldPose()[*orbit_head];
                        const int degrees=orbit_degrees[angle];
                        const auto radians=degrees*0.01745329252F;
                        const std::array pivot{p[0]+head[12],p[1]+head[13]+0.010F,p[2]+head[14]};
                        constexpr float radius=0.79F;
                        placement={{pivot[0]+radius*std::sin(radians),pivot[1]+0.018F,
                            pivot[2]+side*radius*std::cos(radians)},pivot,true};
                        camera="orbit-"+std::to_string(degrees);
                    }
                    else
                    {
                        placement=views[angle];
                        camera=angle==0 ? "portrait" : "room";
                    }
                    renderer.SetCamera(placement);
                    const auto stem = "look-"+std::to_string(look+1)+"-"+camera;
                    const auto name = stem+((sample_motion || orbit) ? "-frame-"+std::to_string(frame) : std::string{})+".png";
                    std::string digest,linear_digest;
                    if (!WriteLook(renderer,viewport,native_output/name,digest,linear_digest)) return false;
                    evidence["images"].push_back({{"file",name},{"profile",style.id},{"camera",camera},
                        {"preset_sha256",style.signed_preset_sha256},{"ramp_sha256",style.signed_ramp_sha256},
                        {"camera_eye",placement.eye},{"camera_target",placement.target},
                        {"frame",frame},{"pose_seconds",actual_pose},{"viewport_samples",style.viewport_samples},
                        {"scene_key_light",style.SceneKeyLight()},{"actor_key_light",style.IndependentActorKeyLight()
                            ? json(*style.IndependentActorKeyLight()) : json(nullptr)},
                        {"actor_key_space",ActorKeySpaceName(style.actor_key_space)},
                        {"actor_shadow_tint_linear",style.actor_shadow_tint_linear
                            ? json(*style.actor_shadow_tint_linear) : json(nullptr)},
                        {"pixels",{width,height}},{"linear_rgba_sha256",std::move(linear_digest)},
                        {"sha256",std::move(digest)}});
                    if (orbit) evidence["images"].back()["azimuth_degrees"]=orbit_degrees[angle];
                }
            }
        }
        std::ofstream complete(native_output/"look-review.json",std::ios::binary);
        complete << evidence.dump(2) << '\n';
        complete.close();
        return static_cast<bool>(complete);
    };
    bool ok=false;
    // Do not let an incomplete native stage report look like completion.
    // Preserve partial PNGs and the specific aborted reason; semantic A/B/A
    // failures that wrote a complete marked-failed receipt are not aborted.
    if(npr_stages)
    {
        try{ok=render();}
        catch(const std::exception& failure){std::cerr<<failure.what()<<'\n';abort_stage("Stage capture raised an exception");}
    }
    else ok=render();
    if(npr_stages&&!ok&&!stage_receipt_completed)
    {
        std::error_code status;
        if(!std::filesystem::exists(native_output/"npr-stage-aborted.json",status))
            abort_stage("Renderer or output failed before complete stage receipt");
    }
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::resetView(SceneRenderer::viewport_view+1);
    bgfx::shutdown();
    if (!ok) std::cerr << (npr_stages ?
        "NPR stage review failed; inspect npr-stage-review.json if completed.\n" : face_layers ?
        "Face-layer comparison failed; inspect the JSON receipt if it was completed.\n" :
        "Look review did not finish; do not use a directory without look-review.json.\n");
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}

// Distinct editor-only unrigged technical capture. Same native character
// Draw/Ramp/Outline/texture shader and existing actual PNG writer, no
// NativeProject, bind pose, rig, motion, world, signing or source mutation.
class NativeStaticCharacterInspectionCapture {
public:
 static int Run(int argc,char** argv)
 {
  using Asset=NativeStaticCharacterInspectionAsset;
  namespace fs=std::filesystem;
  const auto fail=[](std::string_view why){std::cerr<<"Static character inspection refused: "<<why<<'\n';return EXIT_FAILURE;};
  try{
   if(argc<13||argc>17)return fail("exact source/roles/metric camera/output arguments required");
   bool doubled=false,mask_on=false,mask_requested=false;
   std::optional<fs::path> profile_path;std::string profile_pin,profile_bytes;
   for(int i=13;i<argc;++i){
    const std::string_view option=argv[i];
    if(option=="--supersample-2x"&&!doubled){doubled=true;continue;}
    if(!mask_requested&&(option=="--face-ownership-off"||option=="--face-ownership-on")){
        mask_requested=true;mask_on=option=="--face-ownership-on";continue;
    }
    if(!mask_requested&&option=="--face-light-profile"&&i+2<argc){
        mask_requested=true;profile_path=fs::u8path(argv[++i]);profile_pin=argv[++i];continue;
    }
    return fail("unknown, incomplete or duplicate static inspection option");
   }
   const auto input=fs::u8path(argv[2]);
   const auto read=[&](){return fate::static_character_inspection::Read(input);};
   const auto bytes=read();std::string error;
   const std::array<std::string,3> names{argv[4],argv[5],argv[6]};
   auto source=DecodeNativeStaticCharacterInspection(bytes,argv[3],names,error,
       mask_requested?Asset::FaceOwnershipMode::Required:Asset::FaceOwnershipMode::Forbidden);
   if(!source)return fail(error);
   std::optional<fate::static_character_inspection::NativeStaticFaceLightProfile> face_profile;
   if(profile_path){profile_bytes=fate::static_character_inspection::ReadFaceLightProfile(*profile_path);face_profile=fate::static_character_inspection::ParseFaceLightProfile(profile_bytes,profile_pin,*source);}
   const auto value=[](const char* text){
    char* end=nullptr;const float x=std::strtof(text,&end);
    if(!end||end==text||*end||!std::isfinite(x))throw std::runtime_error("invalid metric camera argument");
    return x;
   };
   const std::array<float,3> pivot{value(argv[7]),value(argv[8]),value(argv[9])};
   const auto radius=value(argv[10]);const std::string_view front_arg=argv[11];
   const auto framing=fate::static_character_inspection::ValidateFrame(*source,pivot,radius,front_arg);
   const float front=framing.front;
   const auto output=fate::npr::StageReviewOutputPath(input,fs::u8path(argv[12]));
   if(!output||(profile_path&&fate::npr::StageReviewOutputPath(*profile_path,*output)!=output))return fail("new output directory outside source/profile trees required");
   const PrivateInspectionOutput private_output(*output);
   if(!private_output.Ready())return fail("fresh Linux owner-only 0700 output directory required");
   bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
   if(!bgfx::init(init))return fail("actual offscreen Vulkan initialization failed");
   struct GraphicsGuard{~GraphicsGuard(){bgfx::shutdown();}} graphics;
   json report{{"schema","fate.native.static-character-inspection.v1"},{"scope","unsigned unrigged editor surface NPR; no face SDF/reveal, camera morph, skin, physics or production admission"},
       {"source_sha256",source->SourceSha256()},{"roles",json::array()},{"pivot",pivot},{"radius_m",radius},{"front",front_arg},
       {"renderer","Vulkan offscreen"},{"resolution",{width,height}},{"raster_samples",1},{"pixel_encoding","sRGB from linear RGBA8"},
       {"reviewed",false},{"production",false},{"art_accepted",false},{"images",json::array()}};
   if(doubled){report["raster_scale"]=2;report["raw_resolution"]={2*width,2*height};
       report["resolve"]="native GPU four-tap linear RGBA8; same-frame raw and logical evidence";}
   if(mask_requested){
       const auto& weights=*source->AuthoredFaceOwnership();
       report["face_ownership"]={{"mode",face_profile?"authored-profile":(mask_on?"on":"off")},{"attribute","_FATE_FACE_OWNERSHIP"},
           {"excluded",weights.excluded},{"core",weights.core},{"transition",weights.transition},
           {"scope",face_profile?"explicit unreviewed artist key on existing Skin ramp and authored scalar; no anatomical validation or SDF":"explicit unsigned static skin scalar and diagnostic opposite world face key; no anatomical validation or SDF"}};
   }
   for(const auto& s:source->Surfaces()){
    const auto& m=source->Materials().at(s.material);
    const auto& image=source->Images().at(source->Textures().at(*m.base_texture).image);
    report["roles"].push_back({{"role",static_cast<int>(s.role)},{"node",s.node_name},{"mesh",s.mesh_name},{"material",s.material_name},
      {"world_transform",s.source_world},{"mirror_winding",s.mirrored},{"vertices",s.vertices.size()},{"indices",s.indices.size()},
      {"pigment_sha256",picosha2::hash256_hex_string(image.encoded.begin(),image.encoded.end())}});
   }
   {
    SceneRenderer renderer;SceneViewportTarget viewport,logical;
    if(bgfx::getRendererType()!=init.type)return fail("actual typed static character Vulkan backend mismatch");
    if(!renderer.InitializeStaticCharacterInspection(*source,error))return fail("actual typed static character raster initialization failed: "+error);
    if(renderer.SetCharacterPose({})||renderer.SetCharacterExpressionMix({})||renderer.SetCharacterGarmentSimulation(0,{})||
       renderer.SnapshotCharacterPublishedPose()||renderer.character_.HasFaceLayers()||
       renderer.character_.HasEyeOverlayStacks()||renderer.character_.SupportsCastShadow()||renderer.character_.ReadyForTrioMonoDiagnostic())
        return fail("unrigged static surface must never publish pose or owned/cast/face authority");
    const auto style=fate::static_character_inspection::Fidelity(front);
    renderer.ApplyFidelity(style);
    // Fixed opposing world key is a controlled off/on diagnostic, not an
    // authored style recommendation. Ordinary actor key and outline stay
    // exactly as the existing shared Base style. No face SDF is invented.
    const NativeFaceKey witness_key{{0.F,0.F,-front},ActorKeySpace::World,std::nullopt};
    if(face_profile){
        if(!renderer.SetFaceKeyLight(face_profile->key)||!renderer.face_key_)return fail("actual authored FaceKey refusal");
        const auto& k=*renderer.face_key_;
        report["face_light_profile"]={{"profile_sha256",face_profile->profile_sha256},{"asset_sha256",face_profile->asset_sha256},
            {"geometry_mask_sha256",face_profile->geometry_mask_sha256},{"skin_material",face_profile->skin_material},
            {"ramp_policy","existing_skin_ramp"},{"key_space",k.space==ActorKeySpace::Actor?"actor":"world"},
            {"requested_direction",face_profile->key.direction},{"normalized_direction",k.direction},
            {"tint_linear",k.tint_linear?json(*k.tint_linear):json(nullptr)}};
    }else if(mask_requested){
        if(!renderer.SetFaceKeyLight(mask_on?std::optional{witness_key}:std::nullopt))
            return fail("actual optional masked face key refusal");
    }else if(renderer.SetFaceKeyLight(witness_key))
        return fail("unmasked static source cannot accept regional face key");
    constexpr float q=.7071067811865475F;
    struct Angle{int degrees;float s,c;};
    constexpr std::array angles{Angle{0,0,1},Angle{45,q,q},Angle{90,1,0},Angle{135,q,-q},Angle{180,0,-1},Angle{-135,-q,-q},Angle{-90,-1,0},Angle{-45,-q,q}};
    for(const auto& a:angles){
     CameraPlacement camera{{pivot[0]+radius*a.s,pivot[1],pivot[2]+radius*front*a.c},pivot,true};
     renderer.SetCamera(camera);
     const auto name="head-"+std::to_string(a.degrees)+".png";
     std::string digest,linear;std::vector<std::uint8_t> raw;json resolve;
     const bool rendered=doubled?WriteStaticResolvedLook(renderer,viewport,logical,private_output,*output/name,digest,linear,raw,resolve):
         WriteLook(renderer,viewport,*output/name,digest,linear,&raw,&private_output);
     if(!rendered||viewport.Samples()!=1||!viewport.HasStencil()||
        renderer.SceneShadowsActive()||renderer.ActorShadowActive()||raw.size()!=std::size_t(width)*height*4)
         return fail("actual static native color/outline raster failed");
     std::size_t changed=0;for(std::size_t i=0;i<raw.size();i+=4)
        changed+=!std::equal(raw.begin()+i,raw.begin()+i+3,raw.begin());
     if(changed<16)return fail("actual empty static turntable frame");
     report["images"].push_back({{"file",name},{"azimuth_degrees",a.degrees},{"eye",camera.eye},{"target",camera.target},
         {"sha256",digest},{"linear_rgba_sha256",linear},{"nonuniform_rgb",changed}});
     if(doubled)report["images"].back()["resolve"]=std::move(resolve);
    }
   }
   if(read()!=bytes||(profile_path&&fate::static_character_inspection::ReadFaceLightProfile(*profile_path)!=profile_bytes))return fail("source GLB or exact face-light profile bytes changed during capture");
   report["source_unchanged"]=true;
   if(!private_output.Publish("static-character-inspection.json",report.dump(2)+'\n'))
       return fail("actual complete static inspection receipt publication failed");
   return EXIT_SUCCESS;
  }catch(const std::exception& e){return fail(e.what());}
 }
};
int CaptureNativeStaticCharacterInspection(int argc,char** argv)
{return NativeStaticCharacterInspectionCapture::Run(argc,argv);}
