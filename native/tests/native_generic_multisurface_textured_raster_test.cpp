#include "native_generic_multisurface_textured_review.h"
#include "scene_renderer.h"
#include "native_npr_pass_schedule.h"

#include <array>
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
public:
    static void Run(const NativeGenericMultisurfaceTexturedReview& source,Decoded& decoded,Image& empty,Image& raster){
        const auto& asset=source.Asset();
        Need(source.RequiresExternalReview()&&!source.NativePngPixelsDecoded()&&source.Owners().size()==4&&
            source.TextureOwners().size()==4&&asset.images.size()==4&&asset.textures.size()==4&&asset.primitives.size()==4&&
            asset.garment_contacts.empty(),"exact typed local abstract textured neutral source");
        SceneRenderer scene;
        SceneViewportTarget target;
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
            ~Observe(){gpu.base_texture_decode_evidence_=nullptr;}
        };
        {
            scene.character_.base_texture_decode_evidence_=&decoded;
            Observe guard{scene.character_};
            Need(scene.SetCharacter(asset,{0.F,0.F,0.F}),"actual native skinned character initialize, bimg decode and bgfx upload");
        }
        const auto& gpu=scene.character_;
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
            const auto handle=gpu.images_.at(texture.image);
            Need(bgfx::isValid(handle)&&draw.texture.idx==handle.idx&&distinct.insert(handle.idx).second&&
                draw.sampler_flags==0&&draw.primitive==owner.primitive&&draw.stream==owner.vertex_stream&&
                bgfx::isValid(draw.index)&&bgfx::isValid(gpu.streams_.at(owner.vertex_stream))&&
                !draw.transparent&&draw.cutoff<0.F&&draw.color==std::array{1.F,1.F,1.F,1.F},
                "actual distinct uploaded base image/linear repeat sampler/skin draw owner");
        }
        Need(!scene.SceneShadowsActive()&&!scene.ActorShadowActive()&&!scene.plain_character_presentation_&&!scene.anime_enabled_,
            "no shadow/ramp/lighting modifiers in base-level sample");
        raster=Capture(scene,target);
    }
};

int main(int argc,char** argv){
    if(argc!=19)return 2;
    const auto file=[&](unsigned i){return NativeGenericMultisurfaceReviewInputs::File{std::filesystem::path(argv[1+2*i]),argv[2+2*i]};};
    const NativeGenericMultisurfaceTexturedReviewInputs in{{file(0),file(1),file(2),file(3),file(4),file(6),file(7),file(8)},file(5)};
    try{
        std::string error;const auto source=VerifyNativeGenericMultisurfaceTexturedReview(in,error);
        if(!source)throw std::runtime_error(error);
        std::array<std::array<std::uint8_t,64>,4> decoded{};
        std::vector<std::uint8_t> empty,raster;
        {
            bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
            if(!bgfx::init(init))throw std::runtime_error("actual Vulkan init failed");
            struct Graphics {~Graphics(){bgfx::shutdown();}} guard;
            if(bgfx::getRendererType()!=bgfx::RendererType::Vulkan||bgfx::getCaps()->originBottomLeft)
                throw std::runtime_error("actual Vulkan top-left offscreen backend required");
            NativeGenericTexturedRasterEvidence::Run(*source,decoded,empty,raster);
        }
        if(empty.size()!=1280U*720*4||raster.size()!=empty.size())throw std::runtime_error("complete readback");
        // Binary child output is retained privately by the wrapper, not a
        // public API or file handle. Frame bytes follow one exact delimiter.
        std::cout<<"\nNATIVE_GENERIC_TEXTURED_RASTER_V1 Vulkan RGBA8 linear 1280x720 mip0\n";
        for(const auto& pixels:decoded)std::cout.write(reinterpret_cast<const char*>(pixels.data()),pixels.size());
        std::cout.write(reinterpret_cast<const char*>(empty.data()),empty.size());
        std::cout.write(reinterpret_cast<const char*>(raster.data()),raster.size());
        return std::cout?0:3;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
