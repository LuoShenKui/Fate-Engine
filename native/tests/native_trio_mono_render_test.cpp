// Actual native SceneRenderer three-actor technical raster source.
// No human model, no separate shaders, no Project/session ownership change.
#include "native_project.h"
#include "scene_renderer.h"
#include "scene_geometry.h"
#include "stereo_inspection_camera.h"
#include <cmath>
#include <numbers>
#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>
namespace {
using Pixel=SceneRenderer::TrioPixel;
using Image=std::vector<Pixel>;
using Assets=std::array<const SkinnedCharacter*,3>;
using Positions=std::array<std::array<float,3>,3>;
constexpr unsigned W=640,H=360;
constexpr Pixel black{0,0,0,255},r{128,0,0,255},g{0,128,0,255},rg{64,128,0,255},gr{128,64,0,255};
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
SceneGeometry Floor(bool wall=false)
{
    SceneGeometry geometry;
    geometry.positions={-8,0,-8,8,0,-8,8,0,8,-8,0,8};
    geometry.triangles={0,2,1,0,3,2};
    if(wall) // Between own bangs z=.18 and reveal line z=.09.
    {
        geometry.positions.insert(geometry.positions.end(),{-4,0,.14F,4,0,.14F,4,3,.14F,-4,3,.14F});
        geometry.triangles.insert(geometry.triangles.end(),{4,5,6,4,6,7});
    }
    return geometry;
}
Image Capture(const Assets& assets,const Positions& positions,const AnimeRampProfile& ramp,
    std::array<bool,3> reveal={},bool anime=false,bool outline=false,bool wall=false,bool door=false,
    bool negative=false,bool reverse_peers=false,int changed_pose=-1,bool exhaust=false)
{
    SceneRenderer renderer;
    CharacterGpu b,c;
    Need(renderer.InitializeTrioDiagnostic(Floor(wall))&&renderer.SetCharacter(*assets[0],positions[0])&&
        renderer.SetCharacterPoseExpression(assets[0]->bind_world,{})&&b.Initialize(*assets[1])&&c.Initialize(*assets[2])&&
        b.Update(assets[1]->bind_world)&&c.Update(assets[2]->bind_world),"three independent initialized posed instances");
    if(changed_pose>=0)
    {
        Need(changed_pose<3,"valid pose test owner");
        auto pose=assets[changed_pose]->bind_world;
        for(auto& matrix:pose)matrix[12]+=.06F;
        Need(changed_pose==0?renderer.SetCharacterPoseExpression(pose,{}):
            changed_pose==1?b.Update(pose):c.Update(pose),"actual isolated changed actor pose published");
    }
    renderer.SetCamera({{0,1.49F,3.6F},{0,1.49F,0},true});
    renderer.SetAnimeProfile(&ramp);renderer.SetAnimeEnabled(anime);renderer.SetOutlineEnabled(outline);
        // Door front surface z=.14 lies behind visible owner bangs but in
    // front of the reveal line; stencil alone cannot reject that line.
    if(door)Need(renderer.SetDoorPose(DoorPose{{0,1.1F,-.01F},0.F}),"actual interleaved Door pose");
    std::array<SceneRenderer::TrioActorSubmission,2> peers{{
        {"peer-b",2,&b,positions[1],0.F,reveal[1]},
        {"peer-c",3,&c,positions[2],0.F,reveal[2]}}};
    std::string error;
    if(reverse_peers)std::swap(peers[0],peers[1]);
    auto pixels=renderer.CaptureTrioDiagnostic(peers,W,H,reveal[0],error);
    if(!pixels){std::cerr<<"Trio positive rejected: "<<error<<'\n';throw std::runtime_error("actual trio raster failed");}
    if(negative)
    {
        SceneRenderer other;
        SceneViewportTarget legacy;
        Need(!other.Initialize(Floor(),false)&&!bgfx::isValid(renderer.SubmitViewport(legacy,W,H)),"exclusive legacy/second renderer refusal");
        renderer.Submit(W,H,true);
        Need(renderer.AdditionalActorSubmissionFailed(),"exclusive legacy window route refusal visible");
        auto bad=peers;bad[1].actor=bad[0].actor;
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"duplicate GPU refusal");
        bad=peers;bad[1].owner_slot=bad[0].owner_slot;
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"duplicate owner refusal");
        bad=peers;bad[1].id=bad[0].id;
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"duplicate ID refusal");
        std::array excess{peers[0],peers[1],peers[1]};
        Need(!renderer.CaptureTrioDiagnostic(excess,W,H,false,error)&&!error.empty(),"four actors refused");
        CharacterGpu unready;bad=peers;bad[1].actor=&unready;
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"unpublished pose refused");
        auto morph_asset=*assets[1];
        auto& primitive=morph_asset.primitives.front();
        const auto position_stream=static_cast<std::uint32_t>(morph_asset.morph_delta_streams.size());
        morph_asset.morph_delta_streams.emplace_back(morph_asset.vertex_streams[primitive.vertex_stream].size(),
            std::array<float,3>{.01F,0.F,0.F});
        primitive.morph_targets.push_back({"TrioDiagnosticMorph",0.F,position_stream,{},{}});
        primitive.camera_morphs.push_back({0,0,0.F,0.F,80.F,80.F,1.F,0.F,0.F});
        CharacterGpu authored;
        Need(authored.Initialize(morph_asset)&&authored.Update(morph_asset.bind_world),"real independently initialized authored camera morph control");
        bad=peers;bad[0].actor=&authored;
        renderer.SetCharacterCameraMorphEnabled(false);
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&error.find("cannot be silently disabled")!=std::string::npos,
            "explicit authored camera morph disable refused");
        renderer.SetCharacterCameraMorphEnabled(true);
        bad=peers;bad[1].position[0]=std::numeric_limits<float>::quiet_NaN();
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"nonfinite root refused");
        bad=peers;bad[1].position[0]=std::numeric_limits<float>::max();
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"finite overflowing root refused");
        bad=peers;bad[1].yaw=std::numeric_limits<float>::max();
        Need(!renderer.CaptureTrioDiagnostic(bad,W,H,false,error)&&!error.empty(),"finite excessive yaw refused");
        auto extreme_pose=assets[1]->bind_world;
        for(auto& m:extreme_pose)m[12]+=512.F;
        Need(b.Update(extreme_pose),"actual huge but finite pose published by legacy GPU");
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,false,error)&&!error.empty(),"finite out-of-domain pose refused");
        Need(b.Update(assets[1]->bind_world),"restore exact published pose");
        renderer.SetViewportSamples(4);
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,false,error)&&!error.empty(),"unsupported 4x refused");
        renderer.SetViewportSamples(1);
        NativeSceneShadowStyle shadow;shadow.actor_cast=true;
        Need(renderer.SetSceneShadowStyle(shadow),"actual valid actor cast configuration");
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,false,error)&&!error.empty(),"explicit actor cast refused");
        Need(renderer.SetSceneShadowStyle(std::nullopt),"clear independent diagnostic negative setting");
        renderer.SetCamera({{0,1.49F,3.6F},{0,1.49F,0},true,StereoEyeFrustum{0,60.F,{0,1.49F,3.6F}}});
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,false,error)&&!error.empty(),"explicit unsupported stereo refused");
        renderer.SetCamera({{0,1,0},{0,1,0},true});
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,false,error)&&!error.empty(),"invalid camera refused");
        const auto huge=std::numeric_limits<float>::max();
        renderer.SetCamera({{huge,1,0},{0,1,0},true});
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,false,error)&&!error.empty(),"finite overflowing camera refused before bx");
        renderer.SetCamera({{huge,1,0},{-huge,1,0},true});
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,false,error)&&!error.empty(),"opposite finite maxima refused before subtraction");
        renderer.SetCamera({{0,1.49F,3.6F},{0,1.49F,0},true});
        Need(renderer.CaptureTrioDiagnostic(peers,W,H,reveal[0],error)==pixels,"negative controls restore exact actual raster");
    }
    if(exhaust)
    {
        auto extreme=assets[1]->bind_world;
        for(auto& m:extreme)m[12]+=512.F;
        Need(b.Update(extreme),"active authored actor huge published pose control");
        Need(!renderer.CaptureTrioDiagnostic(peers,W,H,reveal[0],error)&&!error.empty(),
            "active authored actor invalid pose fails before raster");
        Need(b.Update(assets[1]->bind_world),"restore active authored pose");
        Need(renderer.CaptureTrioDiagnostic(peers,W,H,reveal[0],error)==pixels,"active invalid pose recovery exact");
        // Actual pinned bgfx grows transient chunks, so a fixed byte
        // reservation alone is not exhaustion. Occupy the backend vertex
        // handle pool and then consume any remaining current transient chunk.
        bgfx::VertexLayout layout;
        layout.begin().add(bgfx::Attrib::Position,3,bgfx::AttribType::Float)
            .add(bgfx::Attrib::Normal,3,bgfx::AttribType::Float).add(bgfx::Attrib::TexCoord0,2,bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord1,1,bgfx::AttribType::Float).add(bgfx::Attrib::TexCoord2,1,bgfx::AttribType::Float).end();
        struct Handles {
            std::vector<bgfx::VertexBufferHandle> all;
            ~Handles(){for(auto h:all)bgfx::destroy(h);}
        };
        {
            Handles occupied;
            std::array<float,10> point{};
            const auto cap=bgfx::getCaps()->limits.maxVertexBuffers;
            Need(cap>0&&cap<=8192,"bounded real backend handle capacity");
            occupied.all.reserve(cap);
            for(std::uint32_t i=0;i<cap;++i)
            {
                const auto h=bgfx::createVertexBuffer(bgfx::copy(point.data(),sizeof(point)),layout);
                if(!bgfx::isValid(h))break;
                occupied.all.push_back(h);
            }
            Need(!occupied.all.empty(),"actual backend handle occupancy");
            // With no free handle, availability is monotonic in vertex count
            // and reports the remaining capacity of the existing frame chunk.
            std::uint32_t low=0,high=(1U<<30)/layout.getStride();
            while(low<high)
            {
                const auto mid=low+(high-low+1)/2;
                if(bgfx::getAvailTransientVertexBuffer(mid,layout)==mid)low=mid;else high=mid-1;
            }
            // Diagnostic should not allocate a giant unexpected backend chunk.
            Need(low<=262144,"bounded actual leftover transient chunk");
            if(low){bgfx::TransientVertexBuffer drain{};bgfx::allocTransientVertexBuffer(&drain,low,layout);}
            Need(bgfx::getAvailTransientVertexBuffer(1,layout)==0,"actual backend reports zero transient vertices");
            Need(!renderer.CaptureTrioDiagnostic(peers,W,H,reveal[0],error)&&
                error.find("transient budget")!=std::string::npos,"actual exhausted backend refuses trio before draw");
            std::cout<<"Trio actual exhausted handles "<<occupied.all.size()<<" remaining vertices "<<low<<'\n';
        }
        // Drain queued resource creation/destruction and restore the actual
        // backend frame pool, not a mocked capacity override.
        for(unsigned i=0;i<4;++i)bgfx::frame();
        Need(renderer.CaptureTrioDiagnostic(peers,W,H,reveal[0],error)==pixels,"actual transient exhaustion recovery raster exact");
    }
    return std::move(*pixels);
}
void ZeroRank(SkinnedCharacter& a,bool red,bool green)
{
    for(auto& m:a.materials)
    {
        m.eye_overlay_stack.reset();
        if((red&&m.name=="Overlay.Red")||(green&&m.name=="Overlay.Green"))m.base_color[3]=0.F;
    }
}
// Analytic marker oracle, not a nonzero-image delta. Signed fixture
// authoring explicitly encodes A=magenta, B=cyan, C=yellow. The original
// reveal shader multiplies albedo per-channel by positive ramp, then blends
// over dark gray own bangs. Missing lane must not increase; both authored
// present lanes must brighten (>8 bytes on this fixed-alpha128 interior).
// Swapping distinct textures cannot satisfy the intended owner's lanes.
void Marker(const Image& off,const Image& on,unsigned owner)
{
    constexpr std::array<unsigned,3> absent{1,0,2};
    unsigned observed=0;
    for(std::size_t i=0;i<off.size();++i)if(off[i]!=on[i])
    {
        ++observed;
        for(unsigned c=0;c<3;++c)
        {
            const int delta=int(on[i][c])-int(off[i][c]);
            Need(c==absent[owner]?delta<=0:delta>8,"intended distinct owner reveal chroma");
        }
        Need(off[i][3]==on[i][3],"reveal alpha unchanged");
    }
    Need(observed>=16,"positive distinct reveal marker support");
}
std::size_t Changes(const Image& a,const Image& b)
{
    Need(a.size()==W*H&&b.size()==a.size(),"actual full raster size");std::size_t n=0;
    for(std::size_t i=0;i<a.size();++i)n+=a[i]!=b[i];return n;
}
// Independent baked controls use only loaded original synthetic geometry,
// same primitive roles, signed material order, source texture and pose. No
// shader branch is used to manufacture the expected image.
void VerifyActiveMorph(const Assets& originals,const Positions& positions,const AnimeRampProfile& ramp)
{
    std::array<SkinnedCharacter,3> active{*originals[0],*originals[1],*originals[2]}, baked=active;
    Assets ap{},bp{};
    for(unsigned i=0;i<3;++i)
    {
        auto& a=active[i];auto& b=baked[i];
        // Independently different per-owner 3D offsets. Shift each primitive
        // together to compare hard depth, mark, Reveal, outline and color.
        const std::array<float,3> shift{.075F+.025F*i,.018F+.009F*i,0.F};
        for(std::size_t j=0;j<a.primitives.size();++j)
        {
            auto& p=a.primitives[j];auto& q=b.primitives[j];
            const auto target=static_cast<std::uint32_t>(p.morph_targets.size());
            const auto delta=static_cast<std::uint32_t>(a.morph_delta_streams.size());
            const auto& base=a.vertex_streams[p.vertex_stream];
            a.morph_delta_streams.emplace_back(base.size(),shift);
            p.morph_targets.push_back({"Trio independent camera test",0.F,delta,{},{}});
            p.camera_morphs={{0,target,a.faces_negative_z?180.F:0.F,0.F,90.F,90.F,1.F,70.F,70.F}};
            q.vertex_stream=static_cast<std::uint32_t>(b.vertex_streams.size());
            auto& stream=b.vertex_streams.emplace_back(base);
            for(auto& v:stream)for(unsigned k=0;k<3;++k)v.position[k]+=shift[k];
        }
        ap[i]=&a;bp[i]=&b;
        CharacterGpu actor;
        Need(actor.Initialize(a)&&actor.Update(a.bind_world),"actual authored active morph actor initialized");
        const auto plan=actor.PlanCameraGeometry(positions[i],0.F,{0,1.49F,3.6F},true);
        // Each fixture primitive owns a distinct raw vertex stream.
        std::size_t count=0;for(const auto& p:a.primitives)count+=a.vertex_streams[p.vertex_stream].size();
        Need(plan.Status()==CharacterGpu::CameraPlanStatus::Ready&&
            plan.VertexCount()==count&&plan.UniqueStreamCount()==a.primitives.size(),"actual nonzero morph CPU unique owner plan");
        const auto inactive=actor.PlanCameraGeometry(positions[i],0.F,{0,1.49F,-3.6F},true);
        Need(inactive.Status()==CharacterGpu::CameraPlanStatus::NoActive&&inactive.VertexCount()==0,"authored but inactive camera ray distinctly classified");
        const auto invalid=actor.PlanCameraGeometry(positions[i],0.F,{0,1.49F,3.6F},false);
        Need(invalid.Status()==CharacterGpu::CameraPlanStatus::Error,"unsupported orthographic authored geometry distinctly errors");
        auto changed=a.bind_world;for(auto& m:changed)m[12]+=.01F;
        Need(actor.Update(changed),"actual newer CPU pose");
        std::array<CharacterGpu::CameraGeometry,1> rejected;
        Need(!CharacterGpu::MaterializeCameraGeometry(std::span(&plan,1),rejected)&&rejected[0].empty(),
            "stale exact pose revision plan refused");
        // Duplicate ordinary material draw with the exact same underlying
        // source/delta/skin stream must NOT double-charge vertex budget.
        auto duplicate=a;duplicate.primitives.push_back(duplicate.primitives.front());
        CharacterGpu split;
        Need(split.Initialize(duplicate)&&split.Update(duplicate.bind_world),"actual same-stream split fixture");
        const auto shared=split.PlanCameraGeometry(positions[i],0.F,{0,1.49F,3.6F},true);
        Need(shared.Status()==CharacterGpu::CameraPlanStatus::Ready&&shared.VertexCount()==plan.VertexCount()&&
            shared.UniqueStreamCount()==plan.UniqueStreamCount(),"same owner duplicate material draw exact unique-stream charge");
    }
    const auto neutral=Capture(originals,positions,ramp,{true,true,true},true,true);
    const auto actual=Capture(ap,positions,ramp,{true,true,true},true,true,false,false,false,false,-1,true);
    const auto expected=Capture(bp,positions,ramp,{true,true,true},true,true);
    Need(actual==expected&&Changes(neutral,actual)>=100,"active trio all-pass raster exact independent baked CPU geometry");
    std::vector<bool> support(neutral.size());
    for(unsigned i=0;i<3;++i)
    {
        auto one=originals;one[i]=ap[i];auto control=originals;control[i]=bp[i];
        const auto changed=Capture(one,positions,ramp,{true,true,true},true,true);
        Need(changed==Capture(control,positions,ramp,{true,true,true},true,true)&&Changes(neutral,changed)>=16,
            "each independent camera morph observable, exact separate baked control");
        unsigned observed=0;
        for(std::size_t k=0;k<changed.size();++k)if(changed[k]!=neutral[k])
        {
            ++observed;
            Need(!support[k],"independent active-camera owner supports disjoint");
            support[k]=true;
            Need(actual[k]==changed[k],"active actor changes isolated from other two owners");
        }
        std::cout<<"Trio active camera owner "<<i<<" changed "<<observed<<'\n';
    }
    unsigned union_count=0;
    for(std::size_t k=0;k<support.size();++k)
    {
        Need(support[k]==(actual[k]!=neutral[k]),"combined active changes equal exact solo support union; all other pixels unchanged");
        union_count+=support[k];
    }
    std::cout<<"Trio active camera exact disjoint union "<<union_count<<" outside changes 0\n";
    Need(neutral==Capture(originals,positions,ramp,{true,true,true},true,true),"exact no-morph restoration");
}
using StereoImages=SceneRenderer::TrioStereoPixels;

StereoImages CaptureStereo(const Assets& assets,const Positions& positions,float yaw,const CameraPlacement& observer,
    const AnimeRampProfile& ramp,std::array<bool,3> reveal={true,true,true},bool anime=true,bool outline=true,
    bool negative=false,bool wall=false,bool door=false)
{
    SceneRenderer renderer;CharacterGpu b,c;
    Need(renderer.InitializeTrioDiagnostic(Floor(wall))&&renderer.SetCharacter(*assets[0],positions[0])&&
        renderer.SetCharacterPoseExpression(assets[0]->bind_world,{})&&b.Initialize(*assets[1])&&c.Initialize(*assets[2])&&
        b.Update(assets[1]->bind_world)&&c.Update(assets[2]->bind_world),"actual three stereo actor instances");
    renderer.PlaceCharacter(positions[0],yaw);renderer.SetCamera(observer);
    renderer.SetAnimeProfile(&ramp);renderer.SetAnimeEnabled(anime);renderer.SetOutlineEnabled(outline);
    if(door)Need(renderer.SetDoorPose(DoorPose{{0,1.1F,-.01F},0.F}),"actual interleaved stereo Door pose");
    std::array<SceneRenderer::TrioActorSubmission,2> peers{{
        {"peer-b",2,&b,positions[1],yaw,reveal[1]},{"peer-c",3,&c,positions[2],yaw,reveal[2]}}};
    std::string error;
    const auto capture=[&](){
        auto images=renderer.CaptureTrioStereoDiagnostic(peers,W,H,reveal[0],error);
        if(!images){std::cerr<<"Trio stereo positive rejected: "<<error<<'\n';throw std::runtime_error("actual stereo raster failed");}
        Need(renderer.CurrentCamera().eye==observer.eye&&renderer.CurrentCamera().target==observer.target&&
            !renderer.CurrentCamera().stereo,"actual observer restored after synchronized stereo");
        return *images;
    };
    const auto images=capture();
    if(negative)
    {
        std::swap(peers[0],peers[1]);Need(capture()==images,"stable stereo owner slot permutation");
        auto bad=peers;bad[0].actor=bad[1].actor;
        Need(!renderer.CaptureTrioStereoDiagnostic(bad,W,H,true,error),"stereo duplicate actor alias refused");
        std::array excess{peers[0],peers[1],peers[1]};
        Need(!renderer.CaptureTrioStereoDiagnostic(excess,W,H,true,error),"stereo fourth actor refused");
        SceneRenderer other;SceneViewportTarget legacy;
        std::array<SceneViewportTarget,2> old_pair;
        Need(!other.Initialize(Floor(),false)&&!bgfx::isValid(renderer.SubmitViewport(legacy,W,H))&&
            !renderer.SubmitStereoInspectionPair(old_pair,observer,W,H),"stereo exclusive legacy route refused");
        renderer.SetViewportSamples(4);
        Need(!renderer.CaptureTrioStereoDiagnostic(peers,W,H,true,error),"stereo multisample refused");
        renderer.SetViewportSamples(1);
        NativeSceneShadowStyle shadow;shadow.actor_cast=true;
        Need(renderer.SetSceneShadowStyle(shadow)&&!renderer.CaptureTrioStereoDiagnostic(peers,W,H,true,error),"stereo caster refused");
        Need(renderer.SetSceneShadowStyle(std::nullopt),"restore stereo no caster");
        const auto eyes=BuildStereoInspectionEyes(observer);
        Need(bool(eyes),"independent eyes available");
        renderer.SetCamera((*eyes)[0]);
        Need(!renderer.CaptureTrioStereoDiagnostic(peers,W,H,true,error),"pre-offset stereo eye cannot be center observer");
        renderer.SetCamera(observer);
        renderer.SetCharacterCameraMorphEnabled(false);
        Need(!renderer.CaptureTrioStereoDiagnostic(peers,W,H,true,error)&&error.find("cannot be silently disabled")!=std::string::npos,
            "active shared camera geometry cannot be disabled in stereo");
        renderer.SetCharacterCameraMorphEnabled(true);
        Need(capture()==images,"stereo failures and routes restore exact both eye outputs");
        auto mono=renderer.CaptureTrioDiagnostic(peers,W,H,reveal[0],error);
        Need(bool(mono)&&capture()==images,"successive drained mono/stereo independent view ownership");
    }
    return images;
}

// Independent actual legacy single-actor eye raster (no trio route, no
// active camera morph). Each fixed left/right image is compared to a
// composition of world and three separate CPU-baked actors.
Image LegacyBakedEye(const SkinnedCharacter* asset,const std::array<float,3>& position,float yaw,
    const CameraPlacement& eye,const AnimeRampProfile& ramp,bool anime,bool outline)
{
    SceneViewportTarget target;SceneRenderer renderer;
    Need(renderer.Initialize(Floor(),false),"independent legacy eye scene");
    if(asset)
    {
        Need(renderer.SetCharacter(*asset,position)&&renderer.SetCharacterPoseExpression(asset->bind_world,{}),"independent baked actor");
        renderer.PlaceCharacter(position,yaw);
    }
    renderer.SetCamera(eye);renderer.SetAnimeProfile(&ramp);renderer.SetAnimeEnabled(anime);renderer.SetOutlineEnabled(outline);
    const auto color=renderer.SubmitViewport(target,W,H);
    Need(bgfx::isValid(color),"independent single eye legacy raster");
    constexpr bgfx::ViewId copy=fate::npr::viewport_resolve;
    auto read=bgfx::createTexture2D(W,H,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
    Need(bgfx::isValid(read),"independent legacy eye readback");
    bgfx::blit(copy,{.handle=read},{.handle=color});bgfx::frame();
    Image pixels(W*H);
    const auto ready=bgfx::read({.handle=read},pixels.data());
    while(!fate::npr::TrioReadbackFrameReached(bgfx::frame(),ready)){}
    bgfx::destroy(read);bgfx::resetView(copy);
    return pixels;
}

std::array<float,3> RotateY(std::array<float,3> v,float yaw)
{
    const float c=std::cos(yaw),s=std::sin(yaw);
    return {c*v[0]-s*v[2],v[1],s*v[0]+c*v[2]};
}

void VerifyStereo(const Assets& originals,const AnimeRampProfile& ramp)
{
    // Different near/far depths give opposite horizontal disparity against
    // the fixation plane. Orbit world heading 0/45/180 relative to fixed
    // actor yaw. Space the three roots in the camera plane for independent
    // supports; reverse sees actual backs (rank/Reveal positive front only).
    const Positions local{{{-1.35F,0,.55F},{0,0,-.65F},{1.35F,0,.40F}}};
    for(unsigned view=0;view<3;++view)
    {
        const float heading=std::array{0.F,.78539816339F,3.14159265359F}[view];
        constexpr float yaw=0.F;
        const CameraPlacement observer{RotateY({0,1.49F,3.6F},heading),{0,1.49F,0},true};
        const auto eyes=BuildStereoInspectionEyes(observer,.064F,60.F);
        Need(bool(eyes),"actual 64mm parallel off-axis observer");
        const auto& l=(*eyes)[0];const auto& r_eye=(*eyes)[1];
        Need(std::abs(std::hypot(l.eye[0]-r_eye.eye[0],l.eye[1]-r_eye.eye[1],l.eye[2]-r_eye.eye[2])-.064F)<1e-6F&&
            l.stereo&&r_eye.stereo&&l.stereo->horizontal_shift_tangent*r_eye.stereo->horizontal_shift_tangent<0.F&&
            l.stereo->observer_eye==observer.eye&&r_eye.stereo->observer_eye==observer.eye,"exact common observer and opposite off-axis frusta");
        Positions positions{};
        std::array<SkinnedCharacter,3> active{*originals[0],*originals[1],*originals[2]},baked=active;
        Assets ap{},bp{};
        constexpr float degrees=180.F/std::numbers::pi_v<float>;
        for(unsigned i=0;i<3;++i)
        {
            positions[i]=RotateY(local[i],heading);
            auto& a=active[i];auto& b=baked[i];
            // Independent local fixture geometry. Narrow full-weight center
            // plateau deliberately makes both displaced eye rays DIFFER from
            // center weight; a per-eye corrective geometry cannot match baked.
            std::array<float,3> ray{};
            for(unsigned k=0;k<3;++k)ray[k]=observer.eye[k]-positions[i][k];
            if(a.faces_negative_z)ray[2]=-ray[2];
            const float azimuth=std::atan2(ray[0],ray[2])*degrees;
            const float elevation=std::atan2(ray[1],std::hypot(ray[0],ray[2]))*degrees;
            const std::array<float,3> shift{.12F+.03F*i,.035F+.01F*i,0.F};
            for(std::size_t j=0;j<a.primitives.size();++j)
            {
                auto& p=a.primitives[j];auto& q=b.primitives[j];
                const auto target=static_cast<std::uint32_t>(p.morph_targets.size());
                const auto delta=static_cast<std::uint32_t>(a.morph_delta_streams.size());
                const auto& base=a.vertex_streams[p.vertex_stream];
                a.morph_delta_streams.emplace_back(base.size(),shift);
                p.morph_targets.push_back({"Trio binocular common center",0.F,delta,{},{}});
                p.camera_morphs={{0,target,azimuth,elevation,1.2F,1.2F,1.F,.15F,.15F}};
                const auto& morph=p.camera_morphs.front();
                Need(CameraMorphWeight(morph,ray)==1.F,"independent expected center weight one");
                for(unsigned e=0;e<2;++e)
                {
                    auto er=(*eyes)[e].eye;
                    for(unsigned k=0;k<3;++k)er[k]-=positions[i][k];
                    if(a.faces_negative_z)er[2]=-er[2];
                    Need(CameraMorphWeight(morph,er)<.98F,"displaced eye weight differs meaningfully from center");
                }
                q.vertex_stream=static_cast<std::uint32_t>(b.vertex_streams.size());
                auto& stream=b.vertex_streams.emplace_back(base);
                for(auto& v:stream)for(unsigned k=0;k<3;++k)v.position[k]+=shift[k];
            }
            ap[i]=&a;bp[i]=&b;
        }
        const auto active_pair=CaptureStereo(ap,positions,yaw,observer,ramp,{true,true,true},true,true,view==0);
        const auto neutral_pair=CaptureStereo(originals,positions,yaw,observer,ramp);
        Need(active_pair==CaptureStereo(bp,positions,yaw,observer,ramp),"both active eyes equal exact common CPU baked geometry");
        for(unsigned e=0;e<2;++e)
        {
            const auto world=LegacyBakedEye(nullptr,{},yaw,(*eyes)[e],ramp,true,true);
            auto expected=world;std::vector<bool> used(world.size());
            for(unsigned i=0;i<3;++i)
            {
                const auto solo=LegacyBakedEye(bp[i],positions[i],yaw,(*eyes)[e],ramp,true,true);
                unsigned count=0,changed=0;
                for(std::size_t k=0;k<world.size();++k)if(solo[k]!=world[k])
                {
                    ++count;changed+=solo[k]!=neutral_pair[e][k];Need(!used[k],"independent legacy eye actor supports disjoint");
                    used[k]=true;expected[k]=solo[k];
                }
                Need(count>=100&&changed>=16,"each eye each active actor visible and nonzero correction");
            }
            Need(active_pair[e]==expected,"each trio eye exact independently rastered legacy baked world + three actor union");
            std::cout<<"Trio stereo heading "<<view<<" eye "<<e<<" independent baked changes "<<Changes(neutral_pair[e],active_pair[e])<<'\n';
        }
        Need(Changes(active_pair[0],active_pair[1])>=100,"left/right actual raster disparity");
        if(view==0)
        {
            // Actual ordinary rank and per-eye disparity witness from separate
            // legacy solo controls; front and back-of-fixation reverse sign.
            const auto rank_pair=CaptureStereo(bp,positions,yaw,observer,ramp,{},false,false);
            std::array<float,3> disparity{};
            for(unsigned i=0;i<3;++i)
            {
                std::array<float,2> cx{},cy{};
                for(unsigned e=0;e<2;++e)
                {
                    const auto solo=LegacyBakedEye(bp[i],positions[i],yaw,(*eyes)[e],ramp,false,false);
                    const auto marker=i==1?gr:rg;
                    unsigned n=0;float sx=0,sy=0;
                    for(std::size_t k=0;k<solo.size();++k)if(solo[k]==marker)
                    {
                        Need(rank_pair[e][k]==marker,"each eye actor-local expected rank color");
                        ++n;sx+=float(k%W);sy+=float(k/W);
                    }
                    Need(n>=16,"positive each eye rank overlap");
                    cx[e]=sx/n;cy[e]=sy/n;
                }
                disparity[i]=cx[0]-cx[1];
                Need(std::abs(disparity[i])>.1F&&std::abs(cy[0]-cy[1])<1.F,"nonzero horizontal, subpixel vertical disparity");
            }
            Need(disparity[0]*disparity[1]<0.F&&disparity[2]*disparity[1]<0.F,"near/far disparity opposite signs");
            std::cout<<"Trio stereo near/far horizontal disparity "<<disparity[0]<<','<<disparity[1]<<','<<disparity[2]<<'\n';
            const auto off=CaptureStereo(ap,positions,yaw,observer,ramp,{},true,true);
            std::array<StereoImages,3> alone;
            for(unsigned i=0;i<3;++i)
            {
                std::array<bool,3> reveal{};reveal[i]=true;
                alone[i]=CaptureStereo(ap,positions,yaw,observer,ramp,reveal);
                for(unsigned e=0;e<2;++e)Marker(off[e],alone[i][e],i);
            }
            for(unsigned e=0;e<2;++e)for(std::size_t k=0;k<off[e].size();++k)
            {
                unsigned count=0;auto expected=off[e][k];
                for(const auto& a:alone)if(a[e][k]!=off[e][k]){++count;expected=a[e][k];}
                Need(count<=1&&active_pair[e][k]==expected,"each eye distinct owner reveal exact disjoint union");
            }
        }
    }
    // No-morph original fixture: interleave nearer foreign/world/Door depth
    // between own bangs and reveal at both views. No stencil-only imitation.
    const CameraPlacement front{{0,1.49F,3.6F},{0,1.49F,0},true};
    const Positions interleaved{{{0,0,0},{0,0,-.04F},{-1.35F,0,-.30F}}};
    const auto hidden=CaptureStereo(originals,interleaved,0.F,front,ramp,{},true,false);
    Need(hidden==CaptureStereo(originals,interleaved,0.F,front,ramp,{true,false,false},true,false),"both eyes foreign bangs hard occlusion");
    auto apart=interleaved;apart[1][0]=1.35F;
    const auto off=CaptureStereo(originals,apart,0.F,front,ramp,{},true,false);
    const auto on=CaptureStereo(originals,apart,0.F,front,ramp,{true,false,false},true,false);
    for(unsigned e=0;e<2;++e)Marker(off[e],on[e],0);
    for(unsigned blocker=0;blocker<2;++blocker)
        Need(CaptureStereo(originals,apart,0.F,front,ramp,{},true,false,false,blocker==0,blocker==1)==
            CaptureStereo(originals,apart,0.F,front,ramp,{true,false,false},true,false,false,blocker==0,blocker==1),
            "both eye own reveal blocked by independently actual world or Door");
    const auto order=fate::npr::BuildTrioStereoPassOrder(256);
    const auto mono=fate::npr::BuildTrioMonoPassOrder(256);
    Need(order.valid&&!fate::npr::BuildTrioStereoPassOrder(46).valid&&
        std::equal(mono.ids.begin(),mono.ids.begin()+mono.count,order.ids.begin()),"complete exact mono schedule prefix with dedicated stereo copies");
    std::array<bool,fate::npr::trio_stereo_view_limit> used{};
    for(unsigned i=0;i<order.count;++i){const auto id=order.ids[i];Need(id<used.size()&&!used[id],"complete stereo unique view order");used[id]=true;}
    Need(std::ranges::all_of(used,[](bool x){return x;}),"complete stereo schedule permutation");
}
bool Verify(const std::array<NativeProject,6>& p)
{
    for(const auto& x:p)Need(x.character&&x.anime_ramp,"verified fixture project");
    for(unsigned i=0;i<3;++i)Need(p[2*i].character_runtime_sha256==p[2*i+1].character_runtime_sha256&&
        p[2*i].character_material_sha256!=p[2*i+1].character_material_sha256,"exact geometry distinct signed ranks");
    Need(p[0].character_runtime_sha256!=p[2].character_runtime_sha256&&p[2].character_runtime_sha256!=p[4].character_runtime_sha256,
        "independent marker textures/assets");
    const auto& ramp=*p[0].anime_ramp;
    const Assets ordered{p[0].character.get(),p[3].character.get(),p[4].character.get()};
    const Assets reversed{p[1].character.get(),p[2].character.get(),p[5].character.get()};
    const Positions separated{{{-1.35F,0,.18F},{0,0,0},{1.35F,0,-.18F}}};
    const auto baseline=Capture(ordered,separated,ramp,{},false,false,false,false,true);
    Need(baseline==Capture(ordered,separated,ramp,{},false,false,false,false,false,true),"stable owner slots independent of peer input order");
    std::array<SkinnedCharacter,3> blank{*ordered[0],*ordered[1],*ordered[2]};
    for(auto& a:blank)ZeroRank(a,true,true);
    const Assets blank_ptr{&blank[0],&blank[1],&blank[2]};
    // Exercise identical camera/root/pose/route negatives with all three
    // unranked materials. The strict gate must not depend on v2 groups.
    const auto backing=Capture(blank_ptr,separated,ramp,{},false,false,false,false,true);
    std::array<SkinnedCharacter,3> clear{*ordered[0],*ordered[1],*ordered[2]};
    for(auto& asset:clear)for(auto& m:asset.materials){
        m.eye_overlay_stack.reset();m.face_layer=FaceLayerRole::None;m.alpha=CharacterMaterial::Alpha::Blend;m.base_color[3]=0.F;
    }
    const Assets clear_ptr{&clear[0],&clear[1],&clear[2]};
    for(unsigned owner=0;owner<3;++owner)
    {
        auto red=*ordered[owner],green=*ordered[owner];ZeroRank(red,false,true);ZeroRank(green,true,false);
        auto control=blank_ptr;control[owner]=&red;const auto only_red=Capture(control,separated,ramp);
        control[owner]=&green;const auto only_green=Capture(control,separated,ramp);
        auto different=ordered;different[owner]=reversed[owner];
        const auto switched=Capture(different,separated,ramp);
        unsigned support=0,changed=0,outside=0,oracle=0,alpha=0;

        for(std::size_t i=0;i<baseline.size();++i)
        {
            const bool overlap=only_red[i]!=backing[i]&&only_green[i]!=backing[i];
            const bool interior=backing[i]==black&&only_red[i]==r&&only_green[i]==g;
            if(interior){++support;oracle+=baseline[i]!=(owner==1?gr:rg)||switched[i]!=(owner==1?rg:gr);}
            if(baseline[i]!=switched[i]){++changed;outside+=!overlap;alpha+=baseline[i][3]!=switched[i][3];}
        }
        std::cout<<"Trio actor "<<owner+1<<" rank interior "<<support<<" changed "<<changed<<" outside "<<outside<<" oracle "<<oracle<<" alpha "<<alpha<<'\n';
        Need(support>=16&&changed>=16&&!outside&&!oracle&&!alpha,"three independent actor-local rank pixel oracles");
        auto solo=clear_ptr;solo[owner]=ordered[owner];
        const auto solo_before=Capture(solo,separated,ramp);
        const auto solo_after=Capture(solo,separated,ramp,{},false,false,false,false,false,false,int(owner));
        const auto motion=Capture(ordered,separated,ramp,{},false,false,false,false,false,false,int(owner));
        unsigned moved=0,foreign=0;
        for(std::size_t i=0;i<baseline.size();++i)
        {
            const bool support=solo_before[i]!=solo_after[i];
            if(support){foreign+=baseline[i]!=solo_before[i]||motion[i]!=solo_after[i];++moved;}
            else foreign+=baseline[i]!=motion[i];
        }
        Need(moved>=16&&!foreign,"only selected actor's actual pose changes exact independent solo support");
    }
    Need(baseline==Capture(ordered,separated,ramp),"exact pose and rank restored");
    const auto off=Capture(ordered,separated,ramp,{},true);
    std::array<Image,3> alone;
    for(unsigned i=0;i<3;++i)
    {
        std::array<bool,3> reveal{};reveal[i]=true;alone[i]=Capture(ordered,separated,ramp,reveal,true);
        Marker(off,alone[i],i);
    }
    const auto all=Capture(ordered,separated,ramp,{true,true,true},true);
    for(std::size_t i=0;i<off.size();++i)
    {
        unsigned active=0;Pixel expected=off[i];
        for(const auto& image:alone)if(image[i]!=off[i]){++active;expected=image[i];}
        Need(active<=1&&all[i]==expected,"no cross-owner reveal overlap, exact disjoint composition");
    }
    // Real independently opaque own blocker cannot be bypassed by owner's
    // tagged-bangs exception. Remove only its hard coverage in a private
    // diagnostic copy (not a new signed asset), demand additional reveal.
    auto no_block=*ordered[0];
    for(auto& m:no_block.materials)if(m.name=="Trio.OwnBlock"){m.alpha=CharacterMaterial::Alpha::Blend;m.base_color[3]=0.F;}
    auto without=ordered;without[0]=&no_block;
    const auto no_block_off=Capture(without,separated,ramp,{},true),no_block_on=Capture(without,separated,ramp,{true,false,false},true);
    unsigned added=0;
    for(std::size_t i=0;i<off.size();++i)added+=off[i]==alone[0][i]&&no_block_off[i]!=no_block_on[i];
    Need(added>=8,"own opaque blocker independently suppresses reveal");
    // Hard-map-specific negative: B's bangs z=.14 are *behind* the visible
    // A bangs z=.18 (A owns the stencil), but ahead of A reveal z=.09.
    // Only A's owner-excluded hard map, including foreign B bangs, can
    // reject this reveal. Moving B aside restores actual A positive pixels.
    const Positions interleaved{{{0,0,0},{0,0,-.04F},{-1.35F,0,-.30F}}};
    const auto inter_off=Capture(ordered,interleaved,ramp,{},true);
    Need(inter_off==Capture(ordered,interleaved,ramp,{true,false,false},true),"foreign bangs inside own-bangs/line depth interval block reveal");
    auto apart=interleaved;apart[1][0]=1.35F;
    Need(Changes(Capture(ordered,apart,ramp,{},true),Capture(ordered,apart,ramp,{true,false,false},true))>=16,
        "foreign bangs moved aside restores positive owner reveal");
    // Stack all three at distinct depths. Rotate actual nearest actor and
    // require its positive reveal, both farther owners exact zero. World
    // and Door in front independently block the now-visible line.
    for(unsigned front=0;front<3;++front)
    {
        Positions stack{};
        for(unsigned i=0;i<3;++i)stack[i]={0.F,0.F,-.20F*float((i+3-front)%3)};
        const auto hidden=Capture(ordered,stack,ramp,{},true);
        std::array<bool,3> reveal{};reveal[front]=true;
        const auto front_on=Capture(ordered,stack,ramp,reveal,true);
        Marker(hidden,front_on,front);
        for(unsigned i=0;i<3;++i)if(i!=front){
            std::array<bool,3> rear{};rear[i]=true;
            Need(hidden==Capture(ordered,stack,ramp,rear,true),"far actor behind other owner bangs exact blocked");
        }
        Need(front_on==Capture(ordered,stack,ramp,{true,true,true},true),"no cross-owner reveal");
        Need(Capture(ordered,stack,ramp,{},true,false,true)==Capture(ordered,stack,ramp,{true,true,true},true,false,true),"world blocks all reveal");
        Need(Capture(ordered,stack,ramp,{},true,false,false,true)==Capture(ordered,stack,ramp,{true,true,true},true,false,false,true),"Door blocks all reveal");
        std::cout<<"Trio nearest owner "<<front+1<<" reveal positive, other bangs/world/Door exact blocked\n";
    }
    // Existing global outline coverage pass remains observable for all three.
    const auto outline=Capture(ordered,separated,ramp,{},true,true);
    const auto world_only=Capture(clear_ptr,separated,ramp,{},true);
    std::array<Image,3> solo_off,solo_on;
    std::array<unsigned,3> outlines{};
    for(unsigned owner=0;owner<3;++owner)
    {
        auto solo=clear_ptr;solo[owner]=ordered[owner];
        solo_off[owner]=Capture(solo,separated,ramp,{},true);
        solo_on[owner]=Capture(solo,separated,ramp,{},true,true);
    }
    for(std::size_t i=0;i<off.size();++i)
    {
        Pixel expected=off[i];unsigned active=0;
        for(unsigned owner=0;owner<3;++owner)if(solo_off[owner][i]!=solo_on[owner][i]){
            ++active;++outlines[owner];expected=solo_on[owner][i];
        }
        Need(active<=1&&outline[i]==expected,"trio outline equals independent per-role supports");
        if(active)Need(off[i]==world_only[i],"outline may not write inside actual visible actor coverage");
    }
    Need(std::ranges::all_of(outlines,[](unsigned n){return n>=8;}),"actual outer outline positive for all three roles");
    Need(off==Capture(ordered,separated,ramp,{},true),"outline/restoration exact");
    const auto schedule=fate::npr::BuildTrioMonoPassOrder(256);
    const auto legacy=fate::npr::BuildNativePassOrder(256,false);
    Need(schedule.valid&&!fate::npr::BuildTrioMonoPassOrder(44).valid&&
        std::equal(legacy.ids.begin(),legacy.ids.begin()+legacy.count,schedule.ids.begin()),"view budget and exact legacy prefix");
    std::array<bool,fate::npr::trio_mono_view_limit> seen{};
    for(unsigned i=0;i<schedule.count;++i){const auto id=schedule.ids[i];Need(id<seen.size()&&!seen[id],"unique complete view order");seen[id]=true;}
    Need(std::ranges::all_of(seen,[](bool v){return v;}),"complete view order permutation");
    VerifyActiveMorph(ordered,separated,ramp);
    VerifyStereo(ordered,ramp);
    return true;
}
}
int main(int argc,char** argv)
{
    if(argc!=7)return 1;
    std::array<NativeProject,6> projects;
    std::string error;
    for(unsigned i=0;i<projects.size();++i){
        auto p=LoadNativeProject(argv[i+1],error);if(!p){std::cerr<<error<<'\n';return 2;}projects[i]=std::move(*p);
    }
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 3;
    bool ok=false;
    try{ok=bgfx::getRendererType()==init.type&&Verify(projects);}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::shutdown();return ok?0:4;
}
