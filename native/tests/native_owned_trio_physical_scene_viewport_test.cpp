// Explicit technical composition. No signed V2, or selected full Fidelity admission.
#include "native_actor_cpu_scheduler.h"
#include "navigation_mesh.h"
#include "scene_renderer.h"
#include "scene_geometry.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
namespace {
using Physical=NativeActorPhysicalPresentation;
using Snapshot=std::shared_ptr<const NativeCpuScenePresentation>;
using Pixel=SceneRenderer::TrioPixel;
using Image=std::vector<Pixel>;
using V=std::array<float,3>;
constexpr unsigned W=768,H=432;
// Same full signed original environment and all 14 static placements.
// Original observation eye was behind opaque north shop row; see the
// exact source-only triangle calibration. Elevated road-corridor view
// retains all original geometry/poses and both actual Door states.
const CameraPlacement camera{{0.F,11.5F,-1.7F},{-1.5F,1.F,0.F},true};
const CameraPlacement occluded_camera{{-1.5F,6.F,13.F},{-1.5F,1.F,0.F},true};
void Need(bool b,const char* why){if(!b)throw std::runtime_error(why);}
std::size_t Changes(const Image& a,const Image& b)
{
    Need(a.size()==W*H&&a.size()==b.size(),"full actual raster images");
    std::size_t n=0;for(std::size_t i=0;i<a.size();++i)n+=a[i]!=b[i];return n;
}
std::vector<CharacterExpressionAmount> Face(const Physical::ActorPresentation& row)
{
    std::vector<CharacterExpressionAmount> out;
    for(const auto& e:*row.face)out.push_back({e.id,e.weight});return out;
}
const Physical::SealedOwner& Owner(const Physical& snapshot,std::string_view id)
{
    const auto found=std::ranges::find(snapshot.owners->actors,id,&Physical::SealedOwner::id);
    Need(found!=snapshot.owners->actors.end(),"exact immutable owner ID");return *found;
}
struct Harness
{
    SceneRenderer& renderer;std::uint32_t frame;
    ~Harness(){const auto f=bgfx::frame();(void)renderer.AcknowledgeOwnedTrioFrame(f,false);}
    void Advance(bool adopt)
    {
        const auto f=bgfx::frame();Need(f==frame+1U&&renderer.AcknowledgeOwnedTrioFrame(f,adopt),"one actual caller frame only");frame=f;
    }
    Image Copy(bgfx::TextureHandle texture,bool adopt)
    {
        constexpr bgfx::ViewId copy=fate::npr::viewport_resolve;
        auto read=bgfx::createTexture2D(W,H,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
        Need(bgfx::isValid(read)&&bgfx::isValid(texture),"actual owned physical readback");
        bgfx::blit(copy,{.handle=read},{.handle=texture});Advance(adopt);
        Image out(W*H);const auto ready=bgfx::read({.handle=read},out.data());
        Need(ready!=UINT32_MAX,"actual readback submitted");
        do{Advance(false);}while(!fate::npr::TrioReadbackFrameReached(frame,ready));
        bgfx::destroy(read);bgfx::resetView(copy);return out;
    }
};
struct Captured
{
    Image pixels;
    Snapshot scene;
    std::shared_ptr<const SceneRenderer::OwnedTrioPhysicalEvidence> evidence;
};
struct CpuFixture
{
    NativeProject project;NavigationMesh mesh;PhysicsWorld physics;NativeActorMotionRegistry motion;
    NativeActorSimulationRegistry sim;NativeActorCpuFrameCoordinator coordinator;NativeActorCpuScheduler scheduler;
    CpuFixture(const NativeProject& source,const NativeProject& bricks,bool locked):
        project(source),sim(physics),coordinator(project,physics,motion,sim),scheduler(project,physics,coordinator,true)
    {
        Need(project.character&&project.bricks.empty()&&project.additional_actors.empty()&&bricks.bricks.size()==3&&
            bricks.bricks[1].door_instance_id=="side_door"&&bricks.bricks[2].trigger_zone&&bricks.player_spawn,
            "real signed original actor/environment and independent signed Brick configuration");
        // Same explicit technical composition as actual CPU scheduler test.
        // Preserve all source scene geometry and static placements; no signed V2 claim.
        project.bricks=bricks.bricks;project.player_spawn=bricks.player_spawn;(*project.player_spawn)[1]=-.10F;
        for(auto& b:project.bricks)b.position[1]-=.15F;
        project.bricks[1].locked=locked;
        const std::array<std::pair<const char*,V>,2> routes{{{"beta",{-8.F,-.10F,-1.4F}},{"alpha",{-4.F,-.10F,1.4F}}}};
        for(const auto& [id,start]:routes){
            NativeActorInstance a;a.id=id;a.binding=static_cast<const NativeActorBinding&>(source);
            a.binding.character_binds_player=false;a.binding.character_position=start;
            a.binding.character_route_goal=V{start[0]-2.8F,start[1],start[2]};
            a.support_sole_material="Fate_BaseBody_Neutral";project.additional_actors.push_back(std::move(a));
        }
        Need(mesh.Bake(project.geometry.CollisionPositions(),project.geometry.CollisionTriangles())&&
            physics.ConfigureNavigatorCapacity(2)&&physics.AddPlayer(project.geometry,*project.player_spawn)&&
            physics.ConfigurePlayerMoveSpeed(project.player_move_speed_mps),"actual unchanged scene Jolt/Recast");
        for(const auto& a:project.additional_actors)
            Need(physics.AddNavigator(a.id,project.geometry,mesh,a.binding.character_position,*a.binding.character_route_goal),"actual routed capsule");
        Need(motion.InitializeForMultiActorCpu(&project)&&sim.Initialize(&project,motion),"actual independent owners");
        std::string error;
        Need(coordinator.Initialize(error)&&physics.StaticGeometryMatches(project.geometry),"actual coordinator and exact Jolt room");
        // Same actual room and source object, mutated collision coordinate
        // after real Jolt construction: pointer/SHA matches are insufficient.
        auto& positions=project.geometry.collision?project.geometry.collision->positions:project.geometry.positions;
        Need(!positions.empty(),"actual static room collision coordinates");
        const auto exact=positions.front();positions.front()+=.125F;
        Need(!physics.StaticGeometryMatches(project.geometry)&&!scheduler.Initialize(error)&&
            !scheduler.Poisoned()&&!scheduler.InitialWorldTable()&&!scheduler.LastCompleteScene()&&!physics.DoorCount(),
            "actual changed collision source refuses technical epoch before Rust/Door startup");
        positions.front()=exact;
        Need(physics.StaticGeometryMatches(project.geometry),"actual collision coordinate restored exactly");
        // Same exact collision array bytes, different partition vector:
        // independently calibrate that partition ownership also participates.
        if(project.geometry.collision){
            auto& parts=project.geometry.collision->partitions;parts.push_back(project.geometry.CollisionTriangles().size());
            Need(!physics.StaticGeometryMatches(project.geometry)&&!scheduler.Initialize(error)&&
                !scheduler.Poisoned()&&!scheduler.InitialWorldTable()&&!physics.DoorCount(),
                "actual changed static partitions refuse technical epoch");
            parts.pop_back();
        }else{
            SceneGeometry::CollisionGeometry alternate;
            alternate.positions=project.geometry.positions;alternate.triangles=project.geometry.triangles;
            alternate.partitions={alternate.triangles.size()};
            project.geometry.collision=std::move(alternate);
            Need(!physics.StaticGeometryMatches(project.geometry)&&!scheduler.Initialize(error)&&
                !scheduler.Poisoned()&&!scheduler.InitialWorldTable()&&!physics.DoorCount(),
                "actual identical geometry but changed explicit partition refuses technical epoch");
            project.geometry.collision.reset();
        }
        Need(physics.StaticGeometryMatches(project.geometry)&&scheduler.Initialize(error),"actual exact restored scheduler init");
        Need(scheduler.InitialWorldTable()&&!scheduler.LastCompleteScene(),"no invented tick-zero scene");
        physics.SetPlayerInput(0.F,1.F,false);
    }
    Snapshot Step(unsigned count)
    {
        for(unsigned i=0;i<count;++i){
            std::string error;auto done=scheduler.Advance(PhysicsWorld::fixed_step,false,false,error);
            if(!done.ok)std::cerr<<error<<'\n';
            Need(done.ok&&done.completed.size()==1,"actual Rust/Jolt complete tick");
            auto scene=scheduler.LastCompleteScene();
            Need(scene&&scene==done.completed[0].scene&&scene->actors->tick==scene->tick&&scene->tick==physics.SimulationTick()&&
                scene->technical_owner&&scene->technical_owner->initial_world==scheduler.InitialWorldTable(),
                "exact scheduler-issued technical source and coherent epoch");
            for(const auto& d:scene->world->doors)Need(physics.DoorPoseMatches({d.center,d.yaw},d.door_index),"actual Jolt Door collider");
        }
        auto scene=scheduler.LastCompleteScene();
        const auto& d=scene->world->doors[1];
        Need(physics.DoorBlocksPassage(d.hinge,1)==!d.open,"actual physical blocked/open state");
        return scene;
    }
};

Image Legacy(const Snapshot& scene,const AnimeRampProfile& ramp,const Physical::ActorPresentation* row=nullptr,
    const CameraPlacement& observation=camera)
{
    SceneViewportTarget out;SceneRenderer renderer;
    Need(renderer.Initialize(*scene->technical_owner->geometry,false),"independent actual original full source geometry");
    for(const auto& d:scene->world->doors)Need(renderer.SetDoorPose({d.center,d.yaw},d.door_index),"independent canonical Door control");
    if(row){
        const auto& owner=Owner(*scene->actors,row->receipt.id);
        Need(renderer.SetCharacter(*owner.asset,row->receipt.origin)&&renderer.SetCharacterGarmentSimulation(0,*row->raw_cloth)&&
            renderer.SetCharacterPoseExpression(row->pose,Face(*row),!row->receipt.published,false),"independent actual physical geometry");
        renderer.PlaceCharacter(row->receipt.origin,row->receipt.yaw);
    }
    renderer.SetCamera(observation);renderer.SetAnimeProfile(&ramp);renderer.SetAnimeEnabled(true);renderer.SetOutlineEnabled(true);
    const auto color=renderer.SubmitViewport(out,W,H);
    constexpr bgfx::ViewId copy=fate::npr::viewport_resolve;
    auto read=bgfx::createTexture2D(W,H,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
    Need(bgfx::isValid(color)&&bgfx::isValid(read),"independent actual original scene image");
    bgfx::blit(copy,{.handle=read},{.handle=color});auto frame=bgfx::frame();
    Image pixels(W*H);const auto ready=bgfx::read({.handle=read},pixels.data());
    Need(ready!=UINT32_MAX,"independent readback submitted");
    do{frame=bgfx::frame();}while(!fate::npr::TrioReadbackFrameReached(frame,ready));
    bgfx::destroy(read);bgfx::resetView(copy);return pixels;
}
Image Check(const Captured& c,const AnimeRampProfile& ramp)
{
    const auto world=Legacy(c.scene,ramp);auto expected=world;std::vector<bool> support(world.size());
    bool all_visible=true;std::size_t overlap=0;
    for(const auto& row:c.scene->actors->actors){
        const auto solo=Legacy(c.scene,ramp,&row);unsigned n=0;
        for(std::size_t i=0;i<world.size();++i)if(world[i]!=solo[i]){
            overlap+=support[i];support[i]=true;expected[i]=solo[i];++n;
        }
        std::cout<<"SceneOracle tick="<<c.scene->tick<<" locked="<<c.scene->world->doors[1].locked
            <<" open="<<c.scene->world->doors[1].open<<" owner="<<row.receipt.id<<" root="
            <<row.receipt.origin[0]<<','<<row.receipt.origin[1]<<','<<row.receipt.origin[2]
            <<" independent_visible_pixels="<<n<<'\n';
        all_visible=all_visible&&n>=16;
    }
    std::cout<<"SceneOracle tick="<<c.scene->tick<<" overlap="<<overlap
        <<" independent_expected_mismatch="<<Changes(c.pixels,expected)<<'\n';
    Need(overlap==0,"independent solo supports disjoint in actual camera");
    Need(all_visible,"positive actual actor pixels in complete original scene");
    Need(c.pixels==expected,"complete actual world/Door/actor raster equals independent solo controls");
    return world;
}
void CheckOccludedCamera(const Snapshot& scene,const AnimeRampProfile& ramp)
{
    // Preserve original failed observation as an explicit visibility-negative
    // in the existing independent legacy route, not a renderer failure.
    const auto world=Legacy(scene,ramp,nullptr,occluded_camera);
    unsigned below=0;
    for(const auto& row:scene->actors->actors){
        const auto solo=Legacy(scene,ramp,&row,occluded_camera);
        const auto n=Changes(world,solo);below+=n<16;
        std::cout<<"OccludedOriginalCamera tick="<<scene->tick<<" owner="<<row.receipt.id
            <<" independent_visible_pixels="<<n<<'\n';
    }
    Need(below>0,"original behind-shop camera reproduces actual visibility-negative");
}

void CheckFrozenGeometry(const SceneGeometry& a,const SceneGeometry& b)
{
    Need(&a!=&b&&a.positions==b.positions&&a.triangles==b.triangles&&a.color_ranges==b.color_ranges&&
        a.no_scene_shadow==b.no_scene_shadow&&a.texture_ranges.size()==b.texture_ranges.size()&&
        bool(a.background)==bool(b.background)&&(!a.background||
            (a.background->first_index==b.background->first_index&&a.background->end_index==b.background->end_index&&
             a.background->first_component==b.background->first_component&&a.background->end_component==b.background->end_component))&&
        std::ranges::equal(a.CollisionPositions(),b.CollisionPositions())&&
        std::ranges::equal(a.CollisionTriangles(),b.CollisionTriangles())&&
        std::ranges::equal(a.CollisionPartitions(),b.CollisionPartitions()),"actual exact independent full source geometry/collision copy");
    for(std::size_t i=0;i<a.texture_ranges.size();++i){
        const auto& x=a.texture_ranges[i];const auto& y=b.texture_ranges[i];
        Need(x.image&&y.image&&x.corners&&y.corners&&x.image!=y.image&&x.corners!=y.corners&&x.image->bytes==y.image->bytes&&
            *x.corners==*y.corners&&x.paint==y.paint&&x.u==y.u&&x.v==y.v&&x.nearest_min==y.nearest_min&&
            x.nearest_mag==y.nearest_mag&&x.mipmaps==y.mipmaps&&x.nearest_mip==y.nearest_mip,"exact independent actual static texture/UV source");
    }
}
std::array<Captured,2> Scenario(const NativeProject& source,const NativeProject& bricks,bool locked)
{
    CpuFixture cpu(source,bricks,locked);
    const auto first=cpu.Step(1);
    Need(first->world->doors[1].open==!locked&&first->world->triggers[0].occupied,"actual enter/open or locked denial");
    CheckFrozenGeometry(cpu.project.geometry,*first->technical_owner->geometry);
    const auto end=cpu.Step(37);
    Need(!end->world->doors[1].open&&end->world->triggers[0].occupied==locked&&end->technical_owner==first->technical_owner,
        "actual later close or held locked state");
    std::array<Captured,2> captures;
    {
        const auto initial=bgfx::frame();SceneRenderer renderer;Harness h{renderer,initial};std::string error;
        Need(renderer.InitializeOwnedTrioTechnicalSceneViewport(first,initial,error),"actual immutable technical scene bind");
        renderer.SetCamera(camera);renderer.SetAnimeProfile(&source.SelectedFidelity()->ramp);
        renderer.SetAnimeEnabled(true);renderer.SetOutlineEnabled(true);
        const auto submit=[&](const Snapshot& scene,bool adopt){
            if(!renderer.PublishOwnedTrioTechnicalScene(scene,error)){std::cerr<<error<<'\n';throw std::runtime_error("actual coherent technical scene publication");}
            auto r=renderer.SubmitOwnedTrioViewport(W,H,error);
            if(!r){std::cerr<<error<<'\n';throw std::runtime_error("actual coherent technical scene raster");}
            Need(r->technical_scene==scene&&r->physical&&r->physical->source==scene->actors,"actual coupled world/actor pending evidence");
            for(const auto& g:r->physical->garment)Need(!g.solver.remaining_pairs&&!g.measured_signed_pairs&&!g.measured_full_body_pairs,"actual strict own garment");
            for(const auto& pair:r->physical->peer_body)Need(pair.body_triangles&&!pair.pairs,"actual 6 directed peer contacts clear");
            return Captured{h.Copy(r->color,adopt),scene,r->physical};
        };
        captures[0]=submit(first,true);auto prior=renderer.CommittedOwnedTrioViewport();
        Need(prior&&prior->technical_scene==first&&prior->physical==captures[0].evidence,"complete accepted first image and epoch");
        const auto aborted=submit(end,false);
        Need(renderer.CommittedOwnedTrioViewport()->technical_scene==first&&h.Copy(prior->color,false)==captures[0].pixels,
            "actual queue abort retains prior complete world+actor+pixel front");
        captures[1]=submit(end,true);
        Need(aborted.pixels==captures[1].pixels&&renderer.CommittedOwnedTrioViewport()->technical_scene==end,
            "exact genuine scene retry then adopt");
        Need(!renderer.PickViewportObject(*end->technical_owner->geometry,{},W,H,.5F,.5F),"staged world picking unavailable");
        auto front=renderer.CommittedOwnedTrioViewport();
        Need(!renderer.SetDoorPose({{0,0,0},0},0)&&!renderer.SubmitOwnedTrioViewport(W,H,error),"no direct world update in scene route");
        Need(h.Copy(front->color,true)==captures[1].pixels&&renderer.CommittedOwnedTrioViewport()->technical_scene==end,
            "illegal direct world update retains committed scene");
        Need(!renderer.PublishOwnedTrioPhysicalPresentation(end->actors,error)&&!renderer.SubmitOwnedTrioViewport(W,H,error),
            "no raw actor-only publication in scene route");
        h.Advance(false);
        Need(!renderer.PublishOwnedTrioTechnicalScene(first,error)&&renderer.OwnedTrioPhysicalPoisoned(),"stale genuine combined scene rejected");
        Need(h.Copy(front->color,true)==captures[1].pixels&&renderer.CommittedOwnedTrioViewport()->technical_scene==end,
            "failed epoch preserves exact latest accepted front");
    }
    return captures;
}
void ForeignEpoch(const Captured& a,const Captured& b,const AnimeRampProfile& ramp)
{
    Need(a.scene->technical_owner!=b.scene->technical_owner&&a.scene->actors->owners!=b.scene->actors->owners&&
        a.scene->world->scene_runtime_sha256==b.scene->world->scene_runtime_sha256&&
        a.scene->world->recipe_sha256==b.scene->world->recipe_sha256,
        "actual separate technical epochs even with identical observed signed source hashes");
    auto initial=bgfx::frame();SceneRenderer renderer;Harness h{renderer,initial};std::string error;
    Need(renderer.InitializeOwnedTrioTechnicalSceneViewport(a.scene,initial,error),"actual independent bound epoch");
    renderer.SetCamera(camera);renderer.SetAnimeProfile(&ramp);renderer.SetAnimeEnabled(true);renderer.SetOutlineEnabled(true);
    Need(renderer.PublishOwnedTrioTechnicalScene(a.scene,error),"actual independent first publication");
    auto r=renderer.SubmitOwnedTrioViewport(W,H,error);Need(r.has_value(),"actual independent first submission");
    Need(h.Copy(r->color,true)==a.pixels,"exact independent accepted epoch replay");
    Need(!renderer.PublishOwnedTrioTechnicalScene(b.scene,error)&&renderer.OwnedTrioPhysicalPoisoned()&&
        !renderer.SubmitOwnedTrioViewport(W,H,error),"actual other scheduler epoch rejected before submission");
    auto prior=renderer.CommittedOwnedTrioViewport();
    Need(prior&&prior->technical_scene==a.scene&&h.Copy(prior->color,false)==a.pixels,"foreign epoch retains previous coherent pixels");
}
// Optional evidence only, after every original acceptance gate passed.
void CaptureAccepted(const std::filesystem::path& folder,const std::array<Captured,2>& open)
{
    Need(std::filesystem::create_directory(folder),"capture output must be a new directory");
    static_assert(sizeof(Pixel)==4);
    const std::array<const char*,2> names{"open-tick1.rgba","closed-tick38.rgba"};
    for(unsigned i=0;i<2;++i){
        const auto& c=open[i];
        Need(c.pixels.size()==W*H&&c.scene->tick==(i?38U:1U)&&c.scene->world->doors[1].open==!i,
            "capture exact accepted raw scene state");
        std::ofstream out(folder/names[i],std::ios::binary);
        out.write(reinterpret_cast<const char*>(c.pixels.data()),std::streamsize(c.pixels.size()*sizeof(Pixel)));
        out.close();Need(bool(out),"write raw accepted RGBA8");
    }
    std::ofstream receipt(folder/"capture.json");
    receipt<<"{\"width\":"<<W<<",\"height\":"<<H
        <<",\"origin_bottom_left\":"<<(bgfx::getCaps()->originBottomLeft?"true":"false")
        <<",\"encoding\":\"linear RGBA8 raw native Vulkan readback\","
          "\"scope\":\"technical scene, not full Fidelity or art approval\","
          "\"eye\":[0,11.5,-1.7],\"target\":[-1.5,1,0],"
          "\"open\":\"open-tick1.rgba\",\"closed\":\"closed-tick38.rgba\"}\n";
    receipt.close();Need(bool(receipt),"write accepted capture metadata");
}
}
int main(int argc,char** argv)
{
    if(argc!=3&&argc!=4)return 1;
    std::string error;auto source=LoadNativeProject(argv[1],error);if(!source){std::cerr<<error<<'\n';return 2;}
    auto bricks=LoadNativeProject(argv[2],error);
    if(!bricks||!source->SelectedFidelity()){std::cerr<<error<<'\n';return 2;}
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 3;
    bool ok=false;
    try{
        Need(bgfx::getRendererType()==init.type,"actual Vulkan");
        const auto open=Scenario(*source,*bricks,false),locked=Scenario(*source,*bricks,true);
        const auto& ramp=source->SelectedFidelity()->ramp;
        ForeignEpoch(open[0],locked[0],ramp);
        CheckOccludedCamera(open[0].scene,ramp);
        const auto open_world=Check(open[0],ramp),closed_world=Check(open[1],ramp);
        const auto denied_world=Check(locked[0],ramp),held_world=Check(locked[1],ramp);
        Need(Changes(open_world,closed_world)>=16&&closed_world==denied_world&&held_world==denied_world,
            "actual independent open/close world pixels and locked denial exact");
        std::cout<<"Technical scene actual original world closed/open changed pixels "<<Changes(open_world,closed_world)
            <<"; locked world exact; selected full Fidelity not admitted\n";
        if(argc==4)CaptureAccepted(std::filesystem::path(argv[3]),open);
        ok=true;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::shutdown();return ok?0:4;
}
