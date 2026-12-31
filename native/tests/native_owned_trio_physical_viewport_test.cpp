// Real immutable signed-source physical actor snapshots -> owned GPU surface.
// The three copied bindings are an in-memory technical composition, never
// signed Project V2. Renderer uses an isolated simple inspection floor and
// the source's signed ramp, not its unsupported full caster/2x Fidelity.
#include "native_actor_cpu_scheduler.h"
#include "navigation_mesh.h"
#include "scene_renderer.h"
#include "scene_geometry.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
namespace {
using Physical=NativeActorPhysicalPresentation;
using Snapshot=std::shared_ptr<const Physical>;
using Pixel=SceneRenderer::TrioPixel;
using Image=std::vector<Pixel>;
using V=std::array<float,3>;
constexpr unsigned W=768,H=432;
const CameraPlacement camera{{-2.6F,2.8F,9.8F},{-2.6F,.85F,0.F},true};
void Need(bool b,const char* why){if(!b)throw std::runtime_error(why);}
SceneGeometry Floor()
{
    SceneGeometry g;g.positions={-15,-.12F,-12,15,-.12F,-12,15,-.12F,12,-15,-.12F,12};
    g.triangles={0,2,1,0,3,2};return g;
}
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
        do{Advance(false);}while(!fate::npr::TrioReadbackFrameReached(frame,ready));
        bgfx::destroy(read);bgfx::resetView(copy);return out;
    }
};
struct Captured
{
    Image pixels;
    std::shared_ptr<const SceneRenderer::OwnedTrioPhysicalEvidence> evidence;
};
struct CpuFixture
{
    explicit CpuFixture(const NativeProject& source):project(source),sim(physics),coordinator(project,physics,motion,sim),scheduler(project,physics,coordinator)
    {
        Need(project.character&&project.player_spawn&&project.bricks.empty()&&project.additional_actors.empty(),"actual signed original source project");
        // Same actual signed asset/locomotion/support profile as existing CPU
        // scheduler test; explicit independent route composition only.
        const std::array<std::pair<const char*,V>,2> routes{{{"beta",{-8.F,-.10F,-1.4F}},{"alpha",{-4.F,-.10F,1.4F}}}};
        for(const auto& [id,start]:routes)
        {
            NativeActorInstance a;a.id=id;a.binding=static_cast<const NativeActorBinding&>(source);
            a.binding.character_binds_player=false;a.binding.character_position=start;
            a.binding.character_route_goal=V{start[0]-2.8F,start[1],start[2]};
            a.support_sole_material="Fate_BaseBody_Neutral";project.additional_actors.push_back(std::move(a));
        }
        Need(mesh.Bake(project.geometry.CollisionPositions(),project.geometry.CollisionTriangles())&&
            physics.ConfigureNavigatorCapacity(2)&&physics.AddPlayer(project.geometry,*project.player_spawn)&&
            physics.ConfigurePlayerMoveSpeed(project.player_move_speed_mps),"real source navigation and Jolt player");
        for(const auto& a:project.additional_actors)
            Need(physics.AddNavigator(a.id,project.geometry,mesh,a.binding.character_position,*a.binding.character_route_goal),"real independent navigator");
        Need(motion.InitializeForMultiActorCpu(&project)&&sim.Initialize(&project,motion),"real immutable CPU owner registry");
        std::string error;
        if(!coordinator.Initialize(error)||!scheduler.Initialize(error)){std::cerr<<error<<'\n';throw std::runtime_error("actual CPU scheduler initialization");}
        physics.SetPlayerInput(0.F,1.F,false);
    }
    Snapshot Step(unsigned ticks)
    {
        std::string error;const auto done=scheduler.Advance(ticks*PhysicsWorld::fixed_step,false,false,error);
        if(!done.ok)std::cerr<<error<<'\n';
        Need(done.ok&&done.completed.size()==ticks&&!scheduler.Poisoned(),"actual fixed CPU scheduler complete");
        const auto s=scheduler.LastFrame();Need(s&&s->snapshot&&s->snapshot->physical,"actual complete immutable actor snapshot");
        const auto snap=s->snapshot->physical;
        Need(snap->tick==physics.SimulationTick()&&snap->actors.size()==3,"same actual physical tick for all owners");
        for(const auto& row:snap->actors)
        {
            Need(row.live_cloth_steps==snap->tick*2&&row.raw_cloth&&row.cloth_driver_pose&&
                *row.raw_cloth==motion.Find(row.receipt.id)->display_cloth&&row.pose==motion.Find(row.receipt.id)->display_pose,
                "real immutable displayed pose and held mapped cage rows");
        }
        return snap;
    }
    NativeProject project;NavigationMesh mesh;PhysicsWorld physics;NativeActorMotionRegistry motion;
    NativeActorSimulationRegistry sim;NativeActorCpuFrameCoordinator coordinator;NativeActorCpuScheduler scheduler;
};
void CheckReceipt(const SceneRenderer::OwnedTrioPhysicalEvidence& evidence,const Snapshot& expected)
{
    Need(evidence.source==expected&&evidence.ids==std::array<std::string,3>{"primary","alpha","beta"},"exact CPU source/slot evidence");
    for(unsigned i=0;i<3;++i)
    {
        const auto* row=expected->Find(evidence.ids[i]);const auto& g=evidence.garment[i];
        Need(row&&evidence.exposure_ticks[i]==row->exposure_tick&&g.vertices==row->raw_cloth->size()&&
            g.final_positions&&g.final_positions->size()==g.vertices&&g.garment_triangles&&g.signed_body_triangles&&
            g.full_body_triangles>=g.signed_body_triangles&&g.solver.remaining_pairs==0&&g.measured_signed_pairs==0&&
            g.measured_full_body_pairs==0,"actual final owner garment correction and independent own body zero");
    }
    for(const auto& pair:evidence.peer_body)Need(pair.body_triangles&&pair.pairs==0,"all six actual directed peer body surface clearances");
}
Image Legacy(const Physical::ActorPresentation* row,const Physical::SealedOwner* owner,const AnimeRampProfile& ramp)
{
    SceneViewportTarget out;SceneRenderer renderer;
    Need(renderer.Initialize(Floor(),false),"independent legacy inspection floor");
    if(row&&owner)
    {
        Need(renderer.SetCharacter(*owner->asset,row->receipt.origin)&&renderer.SetCharacterGarmentSimulation(0,*row->raw_cloth)&&
            renderer.SetCharacterPoseExpression(row->pose,Face(*row),!row->receipt.published,false),"independent actual legacy corrected owner skin");
        renderer.PlaceCharacter(row->receipt.origin,row->receipt.yaw);
    }
    renderer.SetCamera(camera);renderer.SetAnimeProfile(&ramp);renderer.SetAnimeEnabled(true);renderer.SetOutlineEnabled(true);
    const auto color=renderer.SubmitViewport(out,W,H);
    constexpr bgfx::ViewId copy=fate::npr::viewport_resolve;
    auto read=bgfx::createTexture2D(W,H,false,1,bgfx::TextureFormat::RGBA8,BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
    Need(bgfx::isValid(color)&&bgfx::isValid(read),"independent actual legacy raster");
    bgfx::blit(copy,{.handle=read},{.handle=color});bgfx::frame();
    Image pixels(W*H);const auto ready=bgfx::read({.handle=read},pixels.data());
    while(!fate::npr::TrioReadbackFrameReached(bgfx::frame(),ready)){}
    bgfx::destroy(read);bgfx::resetView(copy);return pixels;
}
void IndependentOracle(const Captured& captured,const AnimeRampProfile& ramp)
{
    const auto& e=*captured.evidence;const auto& snapshot=*e.source;
    const auto world=Legacy(nullptr,nullptr,ramp);
    auto expected=world;std::vector<bool> used(world.size());
    for(unsigned i=0;i<3;++i)
    {
        const auto* row=snapshot.Find(e.ids[i]);const auto& owner=Owner(snapshot,e.ids[i]);
        Need(bool(row),"exact independently rendered row");
        // Separate actual CharacterGpu upload path for exact final corrected
        // stream, not using the owned renderer's stored geometry.
        CharacterGpu independent;
        Need(independent.Initialize(*owner.asset)&&independent.SetGarmentSimulation(0,*row->raw_cloth)&&
            independent.UpdatePoseExpression(row->pose,Face(*row),!row->receipt.published,false,false),"independent actual final surface");
        const auto measured=independent.MeasureOwnedPhysicalGarment(*row->raw_cloth);
        Need(measured&&measured->final_positions&&*measured->final_positions==*e.garment[i].final_positions,"actual corrected vertex stream exact independent renderer");
        const auto solo=Legacy(row,&owner,ramp);unsigned visible=0;
        for(std::size_t k=0;k<world.size();++k)if(solo[k]!=world[k])
        {++visible;Need(!used[k],"independent actor pixel support disjoint");used[k]=true;expected[k]=solo[k];}
        Need(visible>=16,"actual physical actor pixels visible");
    }
    Need(captured.pixels==expected,"actual owned physical image exact independent three solo/world compositing");
}
void Verify(const NativeProject& source)
{
    Need(source.SelectedFidelity(),"source signed Fidelity/ramp");
    Need(source.character&&CharacterGpu::SupportsOwnedPhysicalGarment(*source.character),"actual signed full body/garment source strict UV preflight");
    {
        // Calibrated negative: a real full body corner outside both the old
        // signed contact subset and garment subset. Old loader checks those
        // subsets only; widened masked audit must not invent (0,0) here.
        const auto& g=source.character->garment_contacts.front();
        auto invalid=*source.character;
        std::vector<bool> subset(invalid.vertex_streams[g.stream].size());
        for(auto id:g.body_indices)subset[id]=true;
        for(auto id:g.garment_indices)subset[id]=true;
        std::optional<std::uint32_t> outside;
        for(const auto& p:invalid.primitives)if(p.vertex_stream==g.stream&&p.material==g.body_slot)
            for(auto id:p.indices)if(!subset[id]){outside=id;break;}
        Need(outside&&invalid.vertex_streams[g.stream][*outside].uv0,"actual full masked body corner outside old signed contact subset");
        auto& v=invalid.vertex_streams[g.stream][*outside];
        const auto actual=*v.uv0;
        v.uv0.reset();
        Need(!CharacterGpu::SupportsOwnedPhysicalGarment(invalid),"missing actual UV outside old subset refused");
        v.uv0=actual;(*v.uv0)[0]=std::numeric_limits<float>::quiet_NaN();
        Need(!CharacterGpu::SupportsOwnedPhysicalGarment(invalid),"nonfinite actual UV outside old subset refused");
        v.uv0=actual;
        Need(CharacterGpu::SupportsOwnedPhysicalGarment(invalid),"exact original UV restores supported source");
        std::cout<<"Physical full body UV negative actual outside old subset vertex "<<*outside<<" refused\n";
    }
    const auto& ramp=source.SelectedFidelity()->ramp;
    CpuFixture cpu(source);
    const auto first=cpu.Step(1);
    Need(first->tick==1,"first actual scheduler tick");
    Captured baseline,last;
    {
        const auto initial=bgfx::frame();SceneRenderer renderer;
        Need(renderer.InitializeOwnedTrioPhysicalViewport(Floor(),initial),"explicit physical owned viewport initialization");
        Harness harness{renderer,initial};std::string error;
        if(!renderer.BindOwnedTrioPhysicalActors(first,error)){std::cerr<<error<<'\n';throw std::runtime_error("actual supported signed physical cohort bind");}
        renderer.SetCamera(camera);renderer.SetAnimeProfile(&ramp);renderer.SetAnimeEnabled(true);renderer.SetOutlineEnabled(true);
        const auto resources=renderer.InspectOwnedTrioResources();Need(bool(resources),"actual fixed independent resident GPUs");
        const auto submit=[&](const Snapshot& snap,bool adopt){
            if(!renderer.PublishOwnedTrioPhysicalPresentation(snap,error)){std::cerr<<error<<'\n';throw std::runtime_error("actual physical publication quality gate");}
            auto receipt=renderer.SubmitOwnedTrioViewport(W,H,error);
            if(!receipt){std::cerr<<error<<'\n';throw std::runtime_error("actual physical viewport submission");}
            Need(receipt->physical&&receipt->frame==harness.frame+1,"physical provisional evidence and actual next caller token");
            CheckReceipt(*receipt->physical,snap);
            return Captured{harness.Copy(receipt->color,adopt),receipt->physical};
        };
        baseline=submit(first,true);
        const auto initial_front=renderer.CommittedOwnedTrioViewport();
        Need(initial_front&&initial_front->physical==baseline.evidence,"first complete physical evidence adopted with image");
        const auto held=cpu.Step(1);
        Need(held->tick==2&&held->owners==first->owners,"actual next held CPU tick after first accepted viewport");
        for(const auto& a:first->actors)
        {
            const auto* b=held->Find(a.receipt.id);
            Need(b&&a.exposure_tick==b->exposure_tick&&a.raw_cloth==b->raw_cloth&&
                a.cloth_driver_pose==b->cloth_driver_pose,"held actual cloth/driver identities");
        }
        const auto held_frame=submit(held,true);
        for(unsigned i=0;i<3;++i)Need(held_frame.evidence->garment[i].simulation_revision==baseline.evidence->garment[i].simulation_revision,
            "held mapped cloth exact: no newer physical exposure uploaded");
        const auto prior=renderer.CommittedOwnedTrioViewport();Need(prior&&prior->physical==held_frame.evidence,"held physical front");
        const auto later=cpu.Step(4); // actual exposure at tick 6
        const auto next=cpu.Step(1); // last physical tick held after new exposure
        Need(next->tick==7&&next->owners==first->owners,"actual batched CPU advance after held render");
        for(const auto& a:first->actors)
        {
            const auto* c=next->Find(a.receipt.id);
            Need(c&&!c->receipt.published&&c->exposure_tick>a.exposure_tick&&c->raw_cloth!=a.raw_cloth&&
                c->exposure_tick<next->tick,"actual new exposure retained although latest CPU tick held");
        }
        const auto aborted=submit(next,false);
        Need(renderer.CommittedOwnedTrioViewport()->physical==prior->physical&&
            harness.Copy(prior->color,false)==held_frame.pixels,"queued physical abort preserves previous exact evidence and pixels");
        last=submit(next,true);
        Need(last.pixels==aborted.pixels&&renderer.CommittedOwnedTrioViewport()->physical==last.evidence,"same immutable epoch reraster exact then adopt");
        Need(Changes(baseline.pixels,last.pixels)>=16,"actual moving physical scene pixel witness");
        unsigned moved=0;
        const auto final_resources=renderer.InspectOwnedTrioResources();
        Need(bool(final_resources),"actual persistent physical resource witness");
        for(unsigned i=0;i<3;++i)
        {
            const auto& a=(*resources)[i];const auto& b=(*final_resources)[i];
            Need(a.id==b.id&&a.streams==b.streams&&a.indices==b.indices&&a.textures==b.textures&&b.pose_revision>=a.pose_revision,
                "actual same physical actor GPU resources across frames");
            for(unsigned j=0;j<i;++j)Need(a.streams.front()!=(*resources)[j].streams.front(),"independent GPU owners on same signed immutable asset");
            const auto& before=*baseline.evidence->garment[i].final_positions;const auto& after=*last.evidence->garment[i].final_positions;
            const auto& id=last.evidence->ids[i];const auto& owner=Owner(*next,id);
            const auto* braw=first->Find(id);const auto* araw=next->Find(id);
            float raw_max=0.F,final_max=0.F;
            for(auto index:owner.asset->garment_contacts.front().garment_indices)
            {
                const auto& b=(*braw->raw_cloth)[index];const auto& a=(*araw->raw_cloth)[index];
                raw_max=std::max(raw_max,std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]));
                const auto& f=after[index];const auto& g=before[index];
                final_max=std::max(final_max,std::hypot(f[0]-g[0],f[1]-g[1],f[2]-g[2]));
            }
            Need(raw_max>.001F&&final_max>.001F,"each actual raw and corrected garment vertices physically move");
            std::cout<<"Physical owner "<<id<<" actual raw/final garment movement "<<raw_max<<'/'<<final_max<<'\n';
            ++moved;
        }
        const auto accepted=renderer.CommittedOwnedTrioViewport();
        Need(!renderer.PublishOwnedTrioPhysicalPresentation(later,error)&&renderer.OwnedTrioPhysicalPoisoned()&&
            !renderer.SubmitOwnedTrioViewport(W,H,error),"stale genuine immutable CPU epoch permanently rejected");
        Need(harness.Copy(accepted->color,true)==last.pixels&&renderer.CommittedOwnedTrioViewport()->physical==accepted->physical,
            "poison preserves accepted prior front and physical evidence");
        Need(!renderer.PublishOwnedTrioPhysicalPresentation(next,error)&&renderer.OwnedTrioPhysicalPoisoned(),"physical poison requires reinitialization");
        harness.Advance(false);
        std::cout<<"Physical owned actual cohort tick "<<next->tick<<" changed owners "<<moved<<" raster pixels "<<Changes(baseline.pixels,last.pixels)<<'\n';
    }
    IndependentOracle(baseline,ramp);IndependentOracle(last,ramp);
    // Existing dry admission must NOT be broadened to accept a garment without
    // a real immutable physical cohort.
    {
        const auto initial=bgfx::frame();SceneRenderer dry;
        Need(dry.InitializeOwnedTrioViewport(Floor(),initial),"legacy dry owned explicit initialization");
        Harness h{dry,initial};
        Need(!dry.SetCharacter(*source.character,{}),"dry owned viewport still rejects signed garment asset");
    }
}
}
int main(int argc,char** argv)
{
    if(argc!=2)return 1;
    std::string error;auto p=LoadNativeProject(argv[1],error);
    if(!p){std::cerr<<error<<'\n';return 2;}
    bgfx::Init init;init.type=bgfx::RendererType::Vulkan;init.swapChain.width=init.swapChain.height=0;
    if(!bgfx::init(init))return 3;
    bool ok=false;try{Need(bgfx::getRendererType()==init.type,"actual Vulkan");Verify(*p);ok=true;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';}
    bgfx::shutdown();return ok?0:4;
}
