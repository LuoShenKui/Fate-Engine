#include "native_generic_multisurface_textured_review.h"
#include "native_generic_multisurface_textured_pose_review.h"
#include "scene_renderer.h"
#include "native_npr_pass_schedule.h"

#include <algorithm>
#include <array>
#include <span>
#include <string_view>
#include <iostream>
#include <set>
#include <stdexcept>
#include <vector>

// Private friend of the existing renderer and character uploader. Only
// test-local value evidence leaves this adapter; no source/texture handle
// can be used by UI, Player, another owner or another frame.
class NativeGenericTexturedRasterEvidence {
    static constexpr std::uint16_t W=1280,H=720;
    using Image=std::vector<std::uint8_t>;
    using Decoded=std::array<std::array<std::uint8_t,64>,4>;
    using MipChains=std::array<std::array<std::uint8_t,84>,4>;
    static void Need(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
    struct Readback {
        bgfx::TextureHandle handle=BGFX_INVALID_HANDLE;
        ~Readback(){if(bgfx::isValid(handle))bgfx::destroy(handle);}
    };
    static Image Capture(SceneRenderer& scene,SceneViewportTarget& target){
        Image pixels(std::size_t(W)*H*4);
        Readback read{bgfx::createTexture2D(W,H,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK)};
        Need(bgfx::isValid(read.handle),"actual readback allocation");
        // Declared after readback allocation: even exceptional/partial
        // SubmitViewport work drains before any target or read handle dies.
        struct Drain {
            SceneRenderer& scene;bool done=false;
            ~Drain(){
                if(!done)scene.EndFrame(bgfx::frame());
                bgfx::resetView(SceneRenderer::viewport_view+1);
                bgfx::resetView(SceneRenderer::viewport_view);
            }
        } drain{scene};
        const auto color=scene.SubmitViewport(target,W,H);
        Need(bgfx::isValid(color)&&color.idx==target.Color().idx&&target.Width()==W&&target.Height()==H&&target.Samples()==1&&
            color.idx!=read.handle.idx&&target.DepthAttachment().idx!=read.handle.idx,"actual 1x RGBA8 viewport");
        bgfx::setViewMode(SceneRenderer::viewport_view+1,bgfx::ViewMode::Sequential);
        bgfx::blit(SceneRenderer::viewport_view+1,{.handle=read.handle},{.handle=color});
        auto frame=bgfx::frame();scene.EndFrame(frame);
        // Pinned bgfx queues every valid read and returns submitFrame+2.
        // Drain it even if the sequence wraps; no transient buffer escape.
        const auto ready=bgfx::read({.handle=read.handle},pixels.data());
        unsigned waits=0;
        do {frame=bgfx::frame();scene.EndFrame(frame);++waits;}
        while(!fate::npr::TrioReadbackFrameReached(frame,ready));
        drain.done=true;
        // Check the expected bounded ready latency only AFTER safe drain.
        Need(waits<=8,"unexpected actual readback frame latency");
        return pixels;
    }
    // Read actual resident uploaded RGBA8 source mip, not a regenerated
    // image, CPU witness, sampler result or render target. Pinned Vulkan
    // uses vkCmdCopyImage for equal-format texture regions. Destination is
    // readback-only, same SRGB format/extent, and lives until actual ready.
    static void ReadMip(SceneRenderer& scene,bgfx::TextureHandle source,unsigned level,std::span<std::uint8_t> pixels){
        Need(level<3&&bgfx::isValid(source),"actual source mip owner");
        const std::uint16_t side=static_cast<std::uint16_t>(4U>>level);
        Need(pixels.size()==std::size_t(side)*side*4,"exact mip output extent");
        constexpr auto flags=BGFX_TEXTURE_SRGB|BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK;
        Need(bgfx::isTextureValid(0,false,1,bgfx::TextureFormat::RGBA8,flags),"actual SRGB mip readback capability");
        Readback read{bgfx::createTexture2D(side,side,false,1,bgfx::TextureFormat::RGBA8,flags)};
        Need(bgfx::isValid(read.handle)&&read.handle.idx!=source.idx,"distinct actual mip readback allocation");
        struct Drain{
            SceneRenderer& scene;bool done=false;
            ~Drain(){if(!done)scene.EndFrame(bgfx::frame());bgfx::resetView(SceneRenderer::viewport_view+1);}
        } drain{scene};
        const bgfx::TextureRegion dst{.handle=read.handle,.width=side,.height=side};
        const bgfx::TextureRegion src{.handle=source,.mip=static_cast<std::uint8_t>(level),.width=side,.height=side};
        bgfx::setViewMode(SceneRenderer::viewport_view+1,bgfx::ViewMode::Sequential);
        bgfx::blit(SceneRenderer::viewport_view+1,dst,src);
        auto frame=bgfx::frame();scene.EndFrame(frame);
        const auto ready=bgfx::read({.handle=read.handle},pixels.data());
        unsigned waits=0;
        do{frame=bgfx::frame();scene.EndFrame(frame);++waits;}
        while(!fate::npr::TrioReadbackFrameReached(frame,ready));
        drain.done=true;
        Need(waits<=8,"unexpected actual mip readback frame latency");
    }
public:
    static void Run(const NativeGenericMultisurfaceTexturedReview& source,Decoded& decoded,Image& empty,Image& raster,
        const NativeGenericMultisurfaceTexturedPoseReview* pose=nullptr,Image* posed=nullptr,Image* restored=nullptr,
        MipChains* uploaded_mips=nullptr,MipChains* stored_mips=nullptr){
        const bool mip_storage=uploaded_mips&&stored_mips;
        Need((!uploaded_mips&&!stored_mips)||(mip_storage&&!pose&&!posed&&!restored),
            "distinct actual local opaque mip storage mode");
        Need((!pose&&!posed&&!restored)||(pose&&posed&&restored&&(&pose->TexturedNeutral()==&source)&&
            pose->RequiresExternalReview()&&pose->RestoredNativeWorldError()==0&&pose->RestoredNativePositionError()==0),
            "exact same typed textured pose owner and complete capture outputs");
        const auto& asset=source.Asset();
        Need(source.RequiresExternalReview()&&!source.NativePngPixelsDecoded()&&source.Owners().size()==4&&
            source.TextureOwners().size()==4&&asset.images.size()==4&&asset.textures.size()==4&&asset.primitives.size()==4&&
            asset.garment_contacts.empty(),"exact typed local abstract textured neutral source");
        SceneRenderer scene;
        SceneViewportTarget target;
        // Mode/source lifetime remains inside the private typed test.
        // Never issue a public renderer/actor or raw handle capability.
        struct Mode{
            SceneRenderer& scene;CharacterGpu& gpu;bool enabled;
            ~Mode(){
                // Covers early typed initialization/observation/capture
                // allocation failure before an inner readback drain exists.
                if(enabled)scene.EndFrame(bgfx::frame());
                gpu.reviewed_opaque_mip_source_=nullptr;gpu.reviewed_opaque_mip_evidence_=nullptr;
            }
        } mode{scene,scene.character_,mip_storage};
        if(mip_storage){
            Need(std::ranges::all_of(source.TextureOwners(),[](const auto& row){
                return row.width==4&&row.height==4&&row.min_filter==9987&&row.mag_filter==9729&&
                    row.wrap_s==10497&&row.wrap_t==10497;
                }),"exact genuine four 4x4 full mip sampler owners");
            scene.character_.reviewed_opaque_mip_source_=&source;
        }
        Need(scene.Initialize(SceneGeometry{},false,true),"actual empty native SceneRenderer");
        scene.SetCamera({{.625F,1.125F,3.2F},{.625F,1.125F,0.F},true});
        scene.SetAnimeEnabled(false);
        scene.SetPlainCharacterPresentation(false);
        scene.SetActorOutlineReviewEnabled(false);
        scene.SetCharacterEyeDetailEnabled(false);scene.SetCharacterHairDetailEnabled(false);scene.SetCharacterFaceDetailEnabled(false);
        scene.SetCharacterCameraMorphEnabled(false);scene.SetCharacterFaceLayersEnabled(false);scene.SetCharacterTransparencyEnabled(false);
        Need(scene.SetSceneShadowStyle(std::nullopt),"explicit no shadow");
        empty=Capture(scene,target);
        // Scoped actual uploader observation, reset regardless of SetCharacter
        // result. UploadImage remains the same ordinary base-texture path.
        struct Observe {
            CharacterGpu& gpu;
            ~Observe(){gpu.base_texture_decode_evidence_=nullptr;gpu.reviewed_opaque_mip_evidence_=nullptr;}
        };
        {
            if(mip_storage)scene.character_.reviewed_opaque_mip_evidence_=uploaded_mips;
            else scene.character_.base_texture_decode_evidence_=&decoded;
            Observe guard{scene.character_};
            Need(scene.SetCharacter(asset,{0.F,0.F,0.F}),"actual native skinned character initialize, bimg decode and bgfx upload");
        }
        auto& gpu=scene.character_;
        Need(gpu.asset_==&asset&&gpu.images_.size()==4&&gpu.draws_.size()==4&&
            gpu.pose_publication_valid_&&gpu.PoseRevision()>0&&gpu.SnapshotPublishedPose()==std::optional{asset.bind_world}&&
            !gpu.HasAuthoredCameraMorph()&&!gpu.HasEyeOverlayStacks()&&!gpu.HasFaceLayers()&&
            gpu.Exposure()==std::array{1.F,1.F,1.F},"actual published original bind pose/no styled overlays");
        std::set<std::uint16_t> distinct;
        for(const auto& owner:source.Owners()){
            const auto& draw=gpu.draws_.at(owner.primitive);
            const auto& material=asset.materials.at(owner.material);
            Need(material.base_texture.has_value(),"actual base texture binding");
            const auto& texture=asset.textures.at(*material.base_texture);
            const auto handle=(mip_storage?gpu.reviewed_opaque_mip_images_:gpu.images_).at(texture.image);
            Need((!mip_storage||!bgfx::isValid(gpu.images_.at(texture.image)))&&
                bgfx::isValid(handle)&&draw.texture.idx==handle.idx&&distinct.insert(handle.idx).second&&
                draw.sampler_flags==0&&draw.primitive==owner.primitive&&draw.stream==owner.vertex_stream&&
                bgfx::isValid(draw.index)&&bgfx::isValid(gpu.streams_.at(owner.vertex_stream))&&
                !draw.transparent&&draw.cutoff<0.F&&draw.color==std::array{1.F,1.F,1.F,1.F},
                "actual distinct uploaded base image/linear repeat sampler/skin draw owner");
        }
        Need(!scene.SceneShadowsActive()&&!scene.ActorShadowActive()&&!scene.plain_character_presentation_&&!scene.anime_enabled_,
            "no shadow/ramp/lighting modifiers in base-level sample");
        raster=Capture(scene,target);
        if(mip_storage){
            // Exact cache reuse under the actual same immutable material
            // and same image/chain policy. Budget zero succeeds because
            // we do not allocate/duplicate or borrow the level-zero cache.
            Need(gpu.reviewed_opaque_mip_images_.size()==4,"actual separate full-chain cache");
            for(const auto& owner:source.Owners()){
                const auto& material=asset.materials.at(owner.material);
                const auto image=asset.textures.at(*material.base_texture).image;
                const auto handle=gpu.reviewed_opaque_mip_images_.at(image);
                std::size_t no_budget=0;bgfx::TextureHandle reused=BGFX_INVALID_HANDLE;std::uint32_t flags=1;
                Need(gpu.PrepareBaseTexture(&material,asset.images,asset.textures,no_budget,reused,flags)&&
                    no_budget==0&&reused.idx==handle.idx&&flags==0&&!bgfx::isValid(gpu.images_.at(image)),
                    "actual same full mip cache reuse and separate level-zero cache");
                auto& output=stored_mips->at(image);
                ReadMip(scene,handle,0,std::span(output).first(64));
                ReadMip(scene,handle,1,std::span(output).subspan(64,16));
                ReadMip(scene,handle,2,std::span(output).subspan(80,4));
            }
            return;
        }
        if(!pose)return; // preserves the original actual neutral-only route
        // Private actual handle identity, never a returned handle or a
        // second texture/mesh upload. All pose draws use the same resident
        // skin/index/material resources and the same 1x target.
        const auto resources=[&](){
            std::vector<std::uint16_t> ids;
            for(const auto& owner:source.Owners()){
                const auto& draw=gpu.draws_.at(owner.primitive);
                const auto& m=asset.materials.at(owner.material);
                const auto image=asset.textures.at(*m.base_texture).image;
                const auto texture=gpu.images_.at(image);const auto stream=gpu.streams_.at(owner.vertex_stream);
                Need(bgfx::isValid(texture)&&bgfx::isValid(stream)&&bgfx::isValid(draw.index)&&
                    texture.idx==draw.texture.idx&&draw.sampler_flags==0&&draw.stream==owner.vertex_stream,
                    "exact actual resident pose raster owner resources");
                ids.insert(ids.end(),{texture.idx,stream.idx,draw.index.idx});
            }
            Need(bgfx::isValid(target.Framebuffer())&&bgfx::isValid(target.Color())&&bgfx::isValid(target.DepthAttachment()),
                "actual same pose raster attachments");
            ids.insert(ids.end(),{target.Framebuffer().idx,target.Color().idx,target.DepthAttachment().idx});
            return ids;
        };
        const auto original_resources=resources();
        const auto original_revision=gpu.PoseRevision();
        const auto& world=pose->VerifiedPosedWorld();
        Need(world.size()==asset.bind_world.size()&&world!=asset.bind_world&&
            pose->ProtectedWorldNodes()==7&&pose->ProtectedRawVertices()==6&&pose->PositiveMixedRawVertices()==2&&
            pose->ComparedExportVertices()==20,"actual same textured independent pose evidence");
        const auto publish_capture=[&](const std::vector<CharacterMatrix>& value,std::uint64_t prior,Image& output){
            // Update queues actual dynamic skin streams. The outer lifetime
            // covers publication, early Capture allocations (before its
            // own drain is armed), completed readback and retained checks.
            // Even an exceptional allocation drains before owner teardown.
            struct UpdateDrain{SceneRenderer& scene;bool accepted=false;~UpdateDrain(){if(!accepted)scene.EndFrame(bgfx::frame());}} drain{scene};
            Need(scene.SetCharacterPose(value),"actual shared character skin pose publication");
            Need(gpu.SnapshotPublishedPose()==std::optional{value}&&gpu.PoseRevision()==prior+1&&
                resources()==original_resources,"exact published pose/revision and resident texture/index/stream");
            output=Capture(scene,target);
            Need(resources()==original_resources&&gpu.PoseRevision()==prior+1&&
                gpu.SnapshotPublishedPose()==std::optional{value},
                "actual completed pose raster retained same resources/revision and exact publication");
            drain.accepted=true;
        };
        publish_capture(world,original_revision,*posed);
        publish_capture(asset.bind_world,original_revision+1,*restored);
    }
};

int main(int argc,char** argv){
    const bool mip_storage=argc==20&&std::string_view(argv[19])=="--opaque-mip-storage";
    if(argc!=19&&argc!=25&&!mip_storage)return 2;
    const auto file=[&](unsigned i){return NativeGenericMultisurfaceReviewInputs::File{std::filesystem::path(argv[1+2*i]),argv[2+2*i]};};
    const NativeGenericMultisurfaceTexturedReviewInputs in{{file(0),file(1),file(2),file(3),file(4),file(6),file(7),file(8)},file(5)};
    try{
        std::string error;
        NativeGenericMultisurfaceTexturedReview::Ptr source;
        NativeGenericMultisurfaceTexturedPoseReview::Ptr pose;
        if(argc==19||mip_storage)source=VerifyNativeGenericMultisurfaceTexturedReview(in,error);
        else pose=VerifyNativeGenericMultisurfaceTexturedPoseReview({in,file(9),file(10),file(11)},error);
        if(!source&&!pose)throw std::runtime_error(error);
        const auto& neutral=pose?pose->TexturedNeutral():*source;
        std::array<std::array<std::uint8_t,64>,4> decoded{};
        std::array<std::array<std::uint8_t,84>,4> uploaded_mips{},stored_mips{};
        std::vector<std::uint8_t> empty,raster,posed,restored;
        {
            bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
            if(!bgfx::init(init))throw std::runtime_error("actual Vulkan init failed");
            struct Graphics {~Graphics(){bgfx::shutdown();}} guard;
            if(bgfx::getRendererType()!=bgfx::RendererType::Vulkan||bgfx::getCaps()->originBottomLeft)
                throw std::runtime_error("actual Vulkan top-left offscreen backend required");
            NativeGenericTexturedRasterEvidence::Run(neutral,decoded,empty,raster,pose.get(),pose?&posed:nullptr,pose?&restored:nullptr,
                mip_storage?&uploaded_mips:nullptr,mip_storage?&stored_mips:nullptr);
        }
        if(empty.size()!=1280U*720*4||raster.size()!=empty.size()||
            (pose&&(posed.size()!=empty.size()||restored.size()!=empty.size())))throw std::runtime_error("complete readback");
        // Binary child output is retained privately by the wrapper, not a
        // public API or file handle. Frame bytes follow one exact delimiter.
        std::cout<<(mip_storage?"\nNATIVE_GENERIC_TEXTURED_MIP_STORAGE_V1 Vulkan RGBA8 sRGB 4/2/1\n":
            pose?"\nNATIVE_GENERIC_TEXTURED_POSE_RASTER_V1 Vulkan RGBA8 linear 1280x720 mip0 retained-resources\n":
            "\nNATIVE_GENERIC_TEXTURED_RASTER_V1 Vulkan RGBA8 linear 1280x720 mip0\n");
        if(mip_storage){
            for(const auto& pixels:uploaded_mips)std::cout.write(reinterpret_cast<const char*>(pixels.data()),pixels.size());
            for(const auto& pixels:stored_mips)std::cout.write(reinterpret_cast<const char*>(pixels.data()),pixels.size());
        }else for(const auto& pixels:decoded)std::cout.write(reinterpret_cast<const char*>(pixels.data()),pixels.size());
        std::cout.write(reinterpret_cast<const char*>(empty.data()),empty.size());
        std::cout.write(reinterpret_cast<const char*>(raster.data()),raster.size());
        if(pose){
            std::cout.write(reinterpret_cast<const char*>(posed.data()),posed.size());
            std::cout.write(reinterpret_cast<const char*>(restored.data()),restored.size());
        }
        return std::cout?0:3;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
