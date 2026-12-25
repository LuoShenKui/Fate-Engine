#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/RegisterTypes.h>
#include "native_jolt_garment.h"
#include "native_garment_reference.h"
#include "native_garment_proxy.h"
#include "native_authored_garment_proxy.h"
#include "native_authored_patch_proxy.h"
#include "native_cloth_body_mesh.h"
#include <bimg/decode.h>
#include <bx/allocator.h>
#include "native_project.h"
#include "native_character_motion.h"
#include <iostream>
#include <cmath>
#include <algorithm>
#include <limits>
using Vec=NativeJoltGarment::Vec;
using Axis=NativeJoltGarment::Axis;
static bool Run(const NativeProject& project,NativeJoltGarment::Settings s,bool use_proxy,bool local_frame,bool exact_body,bool collide_mesh)
{
    if(!project.character||!project.character_locomotion||project.character->garment_contacts.size()!=1)return false;
    const auto& ch=*project.character;const auto& g=ch.garment_contacts[0];
    const auto primitive=std::ranges::find_if(ch.primitives,[&](const auto& p){return p.vertex_stream==g.stream;});
    if(primitive==ch.primitives.end())return false;
    const auto& stream=ch.vertex_streams[g.stream];const auto& skin=ch.skins[primitive->skin];
    std::vector<std::uint8_t> mask;unsigned mw=0,mh=0;
    std::vector<Vec> raw_rest;std::vector<fate::npr::ContactUv> uv;
    if(exact_body)
    {
        bx::DefaultAllocator allocator;
        const auto& image=ch.images[g.mask_image];
        auto* rgba=bimg::imageParse(&allocator,image.encoded.data(),static_cast<std::uint32_t>(image.encoded.size()),bimg::TextureFormat::RGBA8);
        if(!rgba)return false;
        mw=rgba->m_width;mh=rgba->m_height;const auto* bytes=static_cast<const std::uint8_t*>(rgba->m_data);
        mask.resize(std::size_t(mw)*mh);
        for(std::size_t i=0;i<mask.size();++i)mask[i]=bytes[i*4+3];
        bimg::imageFree(rgba);
        for(const auto& v:stream){raw_rest.push_back(v.position);uv.push_back(v.uv0.value_or(fate::npr::ContactUv{}));}
    }
    const auto body_mesh=collide_mesh?fate::npr::ClothBodyMesh::Build(g.body_indices,uv,{mask,mw,mh,g.mask_cutoff}):std::nullopt;
    if(collide_mesh&&!body_mesh)return false;
    if(body_mesh)std::cout<<"JoltBodyProxyTriangles,"<<body_mesh->vertices.size()/3<<std::endl;
    auto origin=[](const CharacterMatrix& m,float z){return Vec{m[12],m[13],m[14]+z};};
    auto axes=[&](std::span<const CharacterMatrix> pose,float z){
        std::array<Axis,2> a{};for(unsigned i=0;i<2;++i)a[i]={origin(pose[g.thighs[i][0]],z),origin(pose[g.thighs[i][1]],z)};return a;};
    auto vertices=[&](std::span<const CharacterMatrix> pose,float z){
        std::vector<Vec> v;v.reserve(stream.size());
        for(const auto& vertex:stream){auto x=SkinPosition(vertex,skin,pose);if(!x)return std::vector<Vec>{};(*x)[2]+=z;v.push_back(*x);}return v;};
    const auto rest=vertices(ch.bind_world,0.F);if(rest.empty())return false;
    const auto proxy=use_proxy?fate::npr::GarmentProxy::Build(rest,g.garment_indices,origin(ch.bind_world[g.pelvis],0.F)):std::nullopt;
    if(use_proxy&&!proxy)return false;
    const std::span<const Vec> simulation_rest=proxy?std::span<const Vec>(proxy->rest):std::span<const Vec>(rest);
    const std::span<const std::uint32_t> simulation_indices=proxy?std::span<const std::uint32_t>(proxy->triangles):std::span<const std::uint32_t>(g.garment_indices);
    if(proxy)
    {
        auto reconstructed=rest;
        if(!proxy->Map(proxy->rest,reconstructed))return false;
        float error=0.F;
        for(auto id:g.garment_indices)for(unsigned a=0;a<3;++a)error=std::max(error,std::abs(reconstructed[id][a]-rest[id][a]));
        std::cout<<"GarmentProxyBindError,"<<error<<std::endl;if(error>1e-5F)return false;
    }
    s.pin_height=g.settings.waist_height;
    NativeJoltGarment cloth,again;
    const auto bind_axes=axes(ch.bind_world,0.F);
    if(!cloth.Initialize(simulation_rest,simulation_indices,bind_axes,s)||!again.Initialize(simulation_rest,simulation_indices,bind_axes,s))return false;
    const auto topology=cloth.MeshTopology();
    std::cout<<"JoltGarmentTopology,"<<topology.source_vertices<<','<<topology.particles<<','<<topology.pinned<<','<<topology.faces<<','<<topology.degenerate<<','<<topology.edges<<','<<topology.bends<<','<<topology.attachments<<std::endl;
    NativeCharacterMotion locomotion;if(!locomotion.InitializeLocomotion(ch,*project.character_locomotion))return false;
    if(!cloth.Reset(simulation_rest)||!again.Reset(simulation_rest))return false;
    float offset=0.,max_pin=0.,max_move=0.,max_strain=0.,min_clear=1.,max_render_strain=0.F,max_render_error=0.F;
    constexpr float dt=1.F/120.F;
    std::size_t contact_samples=0,contact_max=0,contact_residual=0;
    std::vector<bool> garment(stream.size());for(auto i:g.garment_indices)garment[i]=true;
    const auto length=[](const Vec& a,const Vec& b){return std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]);};
    for(unsigned i=0;i<240;++i)
    {
        const auto speed=i<24?0.F:i<144?3.F:0.F;if(!local_frame)offset+=speed*dt;
        const Vec inertia{0.F,0.F,local_frame?(i>=24&&i<36?-8.F:i>=144&&i<156?8.F:0.F):0.F};
        if(!locomotion.AdvanceLocomotion(dt,speed,true))return false;
        auto pose=locomotion.WorldPose();auto v=vertices(pose,offset);auto a=axes(pose,offset);
        auto sim=proxy?proxy->rest:v;
        if(!MakePelvisGarmentReference(simulation_rest,simulation_indices,ch.bind_world[g.pelvis],pose[g.pelvis],Vec{0,0,offset},sim))return false;
        if(body_mesh)
        {
            const auto mesh=body_mesh->Pose(v);
            if(!mesh||!cloth.SetBodyCollisionTriangles(*mesh)||!again.SetBodyCollisionTriangles(*mesh))return false;
        }
        auto one=cloth.Step(sim,a,dt,inertia),two=again.Step(sim,a,dt,inertia);
        if(!one||!two){std::cerr<<"JoltGarment step rejected "<<i<<'\n';return false;}
        auto output=sim,repeat=sim;if(!cloth.WritePositions(output)||!again.WritePositions(repeat)||output!=repeat)return false;
        if(proxy){auto mapped=v,mapped_repeat=v;if(!proxy->Map(output,mapped)||!proxy->Map(repeat,mapped_repeat)||mapped!=mapped_repeat)return false;output=std::move(mapped);}
        for(std::size_t n=0;n<v.size();++n)if(!garment[n]&&output[n]!=v[n])return false;
        if(exact_body && i%5==0)
        {
            auto tested=output;
            const auto m=pose[g.pelvis];
            const std::array<Vec,3> axes{{{m[0],m[1],m[2]},{m[4],m[5],m[6]},{m[8],m[9],m[10]}}};
            const auto result=fate::npr::ResolveGarmentContacts(tested,raw_rest,uv,g.body_indices,g.garment_indices,
                {mask,mw,mh,g.mask_cutoff},origin(ch.bind_world[g.pelvis],0.F),axes,a,g.settings);
            if(!result)return false;
            ++contact_samples;contact_max=std::max(contact_max,result->initial_pairs);contact_residual=std::max(contact_residual,result->remaining_pairs);
            std::cout<<"JoltExactBody,"<<i<<','<<result->initial_pairs<<','<<result->remaining_pairs<<','<<result->max_displacement<<std::endl;
        }
        if(proxy)for(std::size_t t=0;t<g.garment_indices.size();t+=3)for(unsigned e=0;e<3;++e)
        {
            const auto ia=g.garment_indices[t+e],ib=g.garment_indices[t+(e+1)%3];
            const auto base=length(rest[ia],rest[ib]),now=length(output[ia],output[ib]);
            if(base>1.e-5F){max_render_strain=std::max(max_render_strain,std::abs(now/base-1.F));max_render_error=std::max(max_render_error,std::abs(now-base));}
        }
        max_pin=std::max(max_pin,one->pin_error);max_move=std::max(max_move,one->max_displacement);
        if(one->max_edge_strain>max_strain)std::cout<<"JoltNewWorst,"<<i<<','<<one->max_edge_strain<<','<<one->worst_edge_rest<<','<<one->worst_edge_error<<','<<one->worst_pins<<','<<one->reference_edge_strain<<std::endl;
        max_strain=std::max(max_strain,one->max_edge_strain);min_clear=std::min(min_clear,one->min_capsule_clearance);
        if(i%12==0)std::cout<<"JoltGarmentStep,"<<i<<','<<speed<<','<<one->pin_error<<','<<one->max_displacement<<','<<one->max_edge_strain<<','<<one->min_capsule_clearance<<','<<one->worst_edge_rest<<','<<one->worst_edge_error<<','<<one->worst_pins<<','<<one->reference_edge_strain<<'\n';
    }
    std::cout<<"JoltExactBodySummary,"<<contact_samples<<','<<contact_max<<','<<contact_residual<<std::endl;
    std::cout<<"JoltRenderMapping,"<<max_render_strain<<','<<max_render_error<<std::endl;
    std::cout<<"JoltGarmentSummary,240,deterministic,"<<max_pin<<','<<max_move<<','<<max_strain<<','<<min_clear<<std::endl;
    return max_pin<.002F&&max_move>.015F&&max_move<.5F&&max_strain<.5F&&min_clear>-.04F&&(!proxy||max_render_strain<.5F)&&(!exact_body||(contact_samples==48&&contact_residual==0));
}
static bool Unit()
{
    std::vector<Vec> rest;
    std::vector<std::uint32_t> triangles;
    for(unsigned row=0;row<5;++row)for(unsigned col=0;col<5;++col)
        rest.push_back({-.12F+.06F*col,1.2F-.001F*row,.06F*row});
    for(unsigned row=0;row<4;++row)for(unsigned col=0;col<4;++col)
    {
        const auto a=row*5+col,b=a+1,c=a+5,d=c+1;
        triangles.insert(triangles.end(),{a,c,d,a,d,b});
    }
    NativeJoltGarment::Settings settings;settings.pin_height=1.1995F;settings.iterations=32;
    settings.stretch_compliance=settings.shear_compliance=0.F;settings.bend_compliance=.001F;
    settings.max_skin_distance=.12F;settings.adaptive_iterations=64;
    std::array<Axis,2> thighs{{Axis{{2.F,1.F,0},{2.F,.6F,0}},Axis{{-2.F,1.F,0},{-2.F,.6F,0}}}};
    NativeJoltGarment a,b;if(!a.Initialize(rest,triangles,thighs,settings)||!b.Initialize(rest,triangles,thighs,settings)||
        !a.Reset(rest)||!b.Reset(rest))return false;
    const auto topology=a.MeshTopology();if(topology.pinned!=5||topology.particles!=25||topology.faces!=32)return false;
    float max_move=0.F;
    for(unsigned tick=0;tick<120;++tick)
    {
        const auto x=a.Step(rest,thighs,1.F/120.F),y=b.Step(rest,thighs,1.F/120.F);
        if(!x||!y||x->pin_error>1.e-5F||x->max_edge_strain>.5F)return false;
        auto p=rest,q=rest;if(!a.WritePositions(p)||!b.WritePositions(q)||p!=q)return false;
        max_move=std::max(max_move,x->max_displacement);
    }
    if(a.Step(rest,thighs,.15F))return false;
    auto invalid=rest;
    invalid[0][0]=std::numeric_limits<float>::quiet_NaN();
    if(a.Reset(invalid)||a.Step(invalid,thighs,1.F/120.F))return false;
    // A failed target must not contaminate the next valid reset or moving
    // target. Both independent solvers must reproduce the same vertices.
    auto shifted=rest;
    for(auto& v:shifted)v[0]+=.02F;
    if(!a.Reset(shifted)||!b.Reset(shifted))return false;
    for(unsigned t=0;t<3;++t)
    {
        for(auto& v:shifted)v[0]+=.005F;
        const auto x=a.Step(shifted,thighs,1.F/120.F),y=b.Step(shifted,thighs,1.F/120.F);
        if(!x||!y||x->pin_error>.002F||y->pin_error>.002F)return false;
        auto out=shifted,repeat=shifted;
        if(!a.WritePositions(out)||!b.WritePositions(repeat)||out!=repeat)return false;
        for(unsigned pin=0;pin<5;++pin)
            if(std::abs(out[pin][0]-shifted[pin][0])>.002F)return false;
    }
    std::cout<<"Jolt cloth actual CPU regression: 25 particles, 5 pins, 120 deterministic steps, invalid dt/target and moved reset replay."
        <<" maximum dynamic displacement="<<max_move<<std::endl;
    return max_move>.005F;
}
static bool GenericAuthored()
{
 int rc=0;
 {
 std::vector<Vec> rest;
 std::vector<std::uint32_t> triangles;
 // vertical rectangular garment (cape-like): attach along the side, not
 // the highest Y row. The legacy height-only criterion is intentionally
 // set above every source point, so the explicit pins are necessary.
 for(unsigned row=0;row<5;++row)for(unsigned col=0;col<5;++col)
  rest.push_back({-.12F+.06F*col,1.2F-.06F*row,-.2F});
 for(unsigned row=0;row<4;++row)for(unsigned col=0;col<4;++col){
  auto a=row*5+col,b=a+1,c=a+5,d=c+1;triangles.insert(triangles.end(),{a,c,d,a,d,b});
 }
 const std::array<Axis,2> axes{{Axis{{2.F,1.F,0},{2.F,.6F,0}},Axis{{-2.F,1.F,0},{-2.F,.6F,0}}}};
 NativeJoltGarment::Settings settings;settings.pin_height=2.F;settings.iterations=32;settings.adaptive_iterations=64;
 settings.stretch_compliance=settings.shear_compliance=0.F;settings.bend_compliance=.001F;settings.max_skin_distance=.12F;
 NativeJoltGarment legacy; if(legacy.Initialize(rest,triangles,axes,settings))rc=1;
 const std::array<std::uint32_t,5> pins{0,5,10,15,20};
 NativeJoltGarment a,b;
 if(!rc&&(!a.Initialize(rest,triangles,axes,settings,pins)||!b.Initialize(rest,triangles,axes,settings,pins)||
           !a.Reset(rest)||!b.Reset(rest)||a.MeshTopology().pinned!=5||a.MeshTopology().particles!=25))rc=2;
 // Real fine render topology with fixed micro-pleats and UV seam duplicate.
 std::vector<Vec> visual;std::vector<std::uint32_t> visual_triangles;
 for(unsigned row=0;row<9;++row)for(unsigned col=0;col<9;++col)
  visual.push_back({-.12F+.03F*col,1.2F-.03F*row,-.2F+((col%2)? .003F:-.003F)});
 for(unsigned row=0;row<8;++row)for(unsigned col=0;col<8;++col){
  auto i=row*9+col;visual_triangles.insert(visual_triangles.end(),{i,i+9,i+10,i,i+10,i+1});
 }
 const auto proxy=fate::npr::AuthoredGarmentProxy::Build(visual,visual_triangles,rest,triangles);
 if(!rc&&!proxy)rc=11;
 auto mapped=visual;if(!rc&&!proxy->Map(rest,mapped))rc=12;
 if(!rc)for(unsigned i=0;i<visual.size();++i)if(std::hypot(mapped[i][0]-visual[i][0],mapped[i][1]-visual[i][1],mapped[i][2]-visual[i][2])>1e-5F)rc=13;
 float max_pin=0.F,max_move=0.F,max_strain=0.F,max_render_strain=0.F;
 for(unsigned tick=0;!rc&&tick<120;++tick){
  auto posed=rest;
  for(auto& point:posed)point[2]+=.04F*std::sin(float(tick)/120.F*6.2831853F);
  auto x=a.Step(posed,axes,1.F/120.F),y=b.Step(posed,axes,1.F/120.F);
  if(!x||!y){rc=3;break;}
  auto p=posed,q=posed;if(!a.WritePositions(p)||!b.WritePositions(q)||p!=q){rc=4;break;}
  auto m=visual,n=visual;if(!proxy->Map(p,m)||!proxy->Map(q,n)||m!=n){rc=14;break;}
  for(unsigned i=0;i<visual_triangles.size();i+=3)for(unsigned e=0;e<3;++e){
   const auto u=visual_triangles[i+e],v=visual_triangles[i+(e+1)%3];
   const auto len=[](const Vec& a,const Vec& b){return std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]);};
   const auto r=len(visual[u],visual[v]);max_render_strain=std::max(max_render_strain,std::abs(len(m[u],m[v])/r-1.F));
  }
  max_pin=std::max(max_pin,x->pin_error);max_move=std::max(max_move,x->max_displacement);max_strain=std::max(max_strain,x->max_edge_strain);
  for(auto id:pins)if(std::hypot(p[id][0]-posed[id][0],p[id][1]-posed[id][1],p[id][2]-posed[id][2])>1e-5F)rc=5;
 }
 if(!rc&&(!(max_pin<1.e-5F)||!(max_move>.005F)||!(max_strain<.5F)))rc=6;
 // Out of bounds, duplicates, unused source vertices, mismatched welded seams, all pins.
 NativeJoltGarment bad;
 const std::array<std::uint32_t,2> duplicate{0,0},outside{0,100};
 if(!rc&&(bad.Initialize(rest,triangles,axes,settings,duplicate)||bad.Initialize(rest,triangles,axes,settings,outside)))rc=7;
 auto unused=rest;unused.push_back({0,2,2});const std::array<std::uint32_t,2> not_used{0,25};
 if(!rc&&bad.Initialize(unused,triangles,axes,settings,not_used))rc=8;
 auto seam=rest;seam.push_back(rest[0]);auto seam_tri=triangles;seam_tri[0]=25;
 if(!rc&&bad.Initialize(seam,seam_tri,axes,settings,pins))rc=9;
 std::vector<std::uint32_t> all;for(unsigned i=0;i<rest.size();++i)all.push_back(i);
 if(!rc&&bad.Initialize(rest,triangles,axes,settings,all))rc=10;
 // A separate disconnected patch with no authored pin must fail rather
 // than float freely on the strength of the other component's pins.
 auto detached=rest;for(auto v:rest){v[0]+=2.F;detached.push_back(v);}
 auto detached_tri=triangles;for(auto i:triangles)detached_tri.push_back(i+25);
 if(!rc&&bad.Initialize(detached,detached_tri,axes,settings,pins))rc=15;
 if(!rc&&max_render_strain>=.5F)rc=16;
 std::vector<float> paint(rest.size(),.6F);for(auto id:pins)paint[id]=0.F;
 NativeJoltGarment painted,painted_repeat;
 if(!rc&&(!painted.Initialize(rest,triangles,axes,settings,pins,paint)||
           !painted_repeat.Initialize(rest,triangles,axes,settings,pins,paint)||
           !painted.Reset(rest)||!painted_repeat.Reset(rest)))rc=17;
 for(unsigned tick=0;!rc&&tick<60;++tick){
  const auto x=painted.Step(rest,axes,1.F/120.F),y=painted_repeat.Step(rest,axes,1.F/120.F);
  auto p=rest,q=rest;
  if(!x||!y||x->pin_error>1.e-5F||x->max_edge_strain>.5F||
     !painted.WritePositions(p)||!painted_repeat.WritePositions(q)||p!=q)rc=18;
 }
 auto bad_paint=paint;bad_paint[3]=std::numeric_limits<float>::quiet_NaN();
 if(!rc&&(bad.Initialize(rest,triangles,axes,settings,pins,bad_paint)||
     bad.Initialize(rest,triangles,axes,settings,pins,std::span<const float>(paint).first(24))||
     bad.Initialize(rest,triangles,axes,settings,{},paint)))rc=19;
 std::cout<<"explicit non-height side pins, repeat 120 steps; max_pin "<<max_pin<<", displacement "<<max_move<<", strain "<<max_strain<<", render strain "<<max_render_strain<<", 81 mapped vertices, negatives 6, rc "<<rc<<'\n';
 }
 return rc==0;
}
static bool GenericProjection()
{
 using Proxy=fate::npr::AuthoredGarmentProxy;
 using V=Proxy::V;
 std::vector<V> cage{{0,1,0},{.2F,1,0},{0,.8F,0},{.2F,.8F,0}};
 std::vector<std::uint32_t> faces{0,2,3,0,3,1};
 // finer mesh contains edge, inside, and non-planar detailing, plus untouched vertex
 std::vector<V> visual{{.02F,.99F,.01F},{.19F,.88F,-.015F},{.10F,.81F,.025F},
                      {.11F,.93F,.035F},{.10F,.81F,.025F},{9,9,9}};
 const std::vector<std::uint32_t> indices{0,1,2,1,3,4};
 auto p=Proxy::Build(visual,indices,cage,faces);
 if(!p||p->bindings.size()!=5)return false;
 auto v=visual;if(!p->Map(cage,v))return false;
 float bind=0.F;
 for(unsigned i=0;i<visual.size();++i)for(unsigned k=0;k<3;++k)bind=std::max(bind,std::abs(v[i][k]-visual[i][k]));
 if(bind>1.e-5F)return false;
 // rigid 90deg rotation around X and translation, exact mapping across seam copies
 auto transformed=[](V x){return V{x[0]+.3F,.4F-x[2],x[1]-.2F};};
 auto solved=cage;for(auto& x:solved)x=transformed(x);v=visual;
 if(!p->Map(solved,v)||v.back()!=visual.back()||v[2]!=v[4])return false;
 float rigid=0.F;for(unsigned i=0;i<5;++i){auto goal=transformed(visual[i]);for(unsigned k=0;k<3;++k)rigid=std::max(rigid,std::abs(v[i][k]-goal[k]));}
 if(rigid>1.e-5F)return false;
 auto bad=faces;bad.insert(bad.end(),{0,3,2});if(Proxy::Build(visual,indices,cage,bad))return false;
 bad={0,2,3,0,1,3};if(Proxy::Build(visual,indices,cage,bad))return false;
 auto dup=cage;dup[3]=dup[2];if(Proxy::Build(visual,indices,dup,faces))return false;
 auto far=visual;far[0][2]=.5F;if(Proxy::Build(far,indices,cage,faces))return false;
 auto folded=solved;folded[0]=folded[2];const auto before=v;if(p->Map(folded,v)||v!=before)return false;
 std::cout<<"authored triangle cage, bind error "<<bind<<", rigid transform error "<<rigid<<", seam exact, five negative cases"<<std::endl;
 return true;

}
static bool GenericPeriodicGrid()
{
 using P=fate::npr::GarmentProxy;
 using V=P::V;
 std::vector<V> source;std::vector<std::uint32_t> triangles;
 constexpr unsigned rings=9,sectors=48;
 for(unsigned row=0;row<rings;++row)for(unsigned col=0;col<sectors;++col)
 {
  const auto y=.8F+.3F*row/float(rings-1),a=2.F*std::numbers::pi_v<float>*col/sectors;
  const auto r=.22F-.05F*row/float(rings-1)+.008F*std::cos(12.F*a);
  source.push_back({r*std::cos(a),y,r*std::sin(a)});
 }
 for(unsigned row=0;row+1<rings;++row)for(unsigned col=0;col<sectors;++col)
 {
  unsigned a=row*sectors+col,b=row*sectors+(col+1)%sectors,c=(row+1)*sectors+col,d=(row+1)*sectors+(col+1)%sectors;
  triangles.insert(triangles.end(),{a,c,d,a,d,b});
 }
 const V origin{0,1.1F,0};
 auto auto_grid=P::Build(source,triangles,origin);if(!auto_grid)return false;
 auto imported=P::BuildAuthoredGrid(source,triangles,origin,auto_grid->rest,auto_grid->triangles,7,24,.12F);
 if(!imported)return false;
 auto rest=source,repeat=source;if(!auto_grid->Map(auto_grid->rest,rest)||!imported->Map(imported->rest,repeat)||rest!=repeat)return false;
 auto deformed=auto_grid->rest;
 for(auto& v:deformed){v[0]+=.03F*std::sin(v[1]*5.F);v[2]+=.02F*std::cos(v[0]*10.F);}
 if(!auto_grid->Map(deformed,rest)||!imported->Map(deformed,repeat)||rest!=repeat)return false;
 auto bad=auto_grid->triangles;std::swap(bad[1],bad[2]);
 if(P::BuildAuthoredGrid(source,triangles,origin,auto_grid->rest,bad,7,24,.12F)||
    P::BuildAuthoredGrid(source,triangles,origin,auto_grid->rest,auto_grid->triangles,8,21,.12F))return false;
 std::cout<<"signed periodic grid exact automatic mapping at rest and deform, wrong topology/order rejected\n";

 return true;
}
static bool GenericAuthoredPatch()
{
 using P=fate::npr::GarmentProxy;
 using D=fate::npr::AuthoredPatchProxy;
 using V=P::V;
 std::vector<V> source;std::vector<std::uint32_t> triangles;
 constexpr unsigned rows=9,cols=48;
 for(unsigned row=0;row<rows;++row)for(unsigned col=0;col<cols;++col){
  const auto y=.8F+.3F*row/float(rows-1),a=2.F*std::numbers::pi_v<float>*col/cols;
  const auto r=.22F-.05F*row/float(rows-1)+.008F*std::cos(12.F*a);
  source.push_back({r*std::cos(a),y,r*std::sin(a)});
 }
 for(unsigned row=0;row+1<rows;++row)for(unsigned col=0;col<cols;++col){
  unsigned a=row*cols+col,b=row*cols+(col+1)%cols,c=(row+1)*cols+col,d=(row+1)*cols+(col+1)%cols;
  triangles.insert(triangles.end(),{a,c,d,a,d,b});
 }
 auto p=P::Build(source,triangles,{0,1.1F,0});if(!p)return false;
 const auto rings=p->rings,sectors=p->sectors;
 auto idx=[&](unsigned row,unsigned col){return row*sectors+col;};
 std::vector<D::Patch> patches;
 for(unsigned row=0;row+1<rings;++row)for(unsigned col=0;col<sectors;++col){
  D::Patch patch;patch.quad=true;
  for(unsigned i=0;i<4;++i){
   const auto r=row+i/2,c=(col+i%2)%sectors;
   patch.corners[i]=idx(r,c);
   patch.tangent[i]={idx(r,(c+1)%sectors),idx(r,(c+sectors-1)%sectors)};
   patch.vertical[i]={idx(std::min(r+1,rings-1),c),idx(r?r-1:0,c)};
  }
  patches.push_back(patch);
 }
 std::vector<D::Coordinate> coords;
 for(const auto& b:p->bindings)coords.push_back({b.source,b.row*sectors+b.col,b.u,b.v});
 auto q=D::Build(source,triangles,p->rest,p->triangles,patches,coords,.12F);if(!q)return false;
 auto a=source,b=source;
 if(!p->Map(p->rest,a)||!q->Map(p->rest,b)||a!=b)return false;
 auto cage=p->rest;for(auto& v:cage){v[0]+=.05F*std::sin(v[1]*10.F);v[2]+=.03F*std::sin(v[0]*10.F);}
 if(!p->Map(cage,a)||!q->Map(cage,b)||a!=b)return false;
 auto bad=coords;bad[1]=bad[0];if(D::Build(source,triangles,p->rest,p->triangles,patches,bad,.12F))return false;
 auto badpatch=patches;badpatch[0].tangent[0][1]=badpatch[0].tangent[0][0];if(D::Build(source,triangles,p->rest,p->triangles,badpatch,coords,.12F))return false;
 bad=coords;bad[0].u=1.1F;if(D::Build(source,triangles,p->rest,p->triangles,patches,bad,.12F))return false;
 auto collapsed=cage;for(auto& v:collapsed)v={0,0,0};const auto before=b;if(q->Map(collapsed,b)||b!=before)return false;
 // Arbitrary authored triangle patches with detail offsets, no periodic grid.
 std::vector<V> triangle_cage{{0,1,0},{.2F,1,0},{0,.8F,0},{.2F,.8F,0}};
 std::vector<std::uint32_t> triangle_faces{0,2,3,0,3,1};
 std::vector<D::Patch> tri_patches(2);
 tri_patches[0].corners={0,2,3,0};tri_patches[1].corners={0,3,1,0};
 for(unsigned i=0;i<3;++i){
  tri_patches[0].tangent[i]={3,2};tri_patches[0].vertical[i]={0,2};
  tri_patches[1].tangent[i]={1,0};tri_patches[1].vertical[i]={1,3};
 }
 std::vector<V> fine{{.04F,.88F,.012F},{.08F,.92F,-.01F},{.14F,.96F,.015F},{.04F,.88F,.012F}};
 std::vector<std::uint32_t> fine_faces{0,1,2,3,2,1};std::vector<D::Coordinate> tc{{0,0,.4F,.2F},{1,0,0.F,.4F},{2,1,.2F,.5F},{3,0,.4F,.2F}};
 auto arbitrary=D::Build(fine,fine_faces,triangle_cage,triangle_faces,tri_patches,tc,.12F);if(!arbitrary)return false;
 auto output=fine;
 if(!arbitrary->Map(triangle_cage,output)||output[0]!=output[3])return false;
 auto transform=[](V v){return V{v[0]+.4F,-v[2]+.3F,v[1]-.2F};};
 auto triangle_deform=triangle_cage;for(auto& v:triangle_deform)v=transform(v);
 if(!arbitrary->Map(triangle_deform,output)||output[0]!=output[3])return false;
 for(unsigned i=0;i<fine.size();++i){auto goal=transform(fine[i]);for(unsigned k=0;k<3;++k)if(std::abs(goal[k]-output[i][k])>1.e-5F)return false;}
 tc[3].patch=1;if(D::Build(fine,fine_faces,triangle_cage,triangle_faces,tri_patches,tc,.12F))return false;
 std::cout<<"triangle patch arbitrary authored coordinates and duplicate UV seam validated; ";
 std::cout<<"explicit DCC patch correspondences: "<<coords.size()<<" source vertices, "<<patches.size()<<" shared patches, bind and deformed mapped bytes EXACT, invalid binding and degenerate transactional map rejected\n";

 return true;
}
int main(int argc,char** argv)
{
    if(argc!=2 && argc!=8 && argc!=9)return 1;std::string error;
    if(argc==2 && std::string_view(argv[1])=="--self-test"){
        JPH::RegisterDefaultAllocator();JPH::Factory::sInstance=new JPH::Factory;JPH::RegisterTypes();
        const auto material_contract=[] {
            const JoltFabricMaterial defaults{};
            if(defaults.stretch_compliance!=0.F||defaults.shear_compliance!=0.F||
                defaults.bend_compliance!=.001F||defaults.friction!=.18F||defaults.damping!=2.F||
                !ValidJoltFabricMaterial(defaults)||!ValidJoltFabricMaterial({0.F,0.F,0.F,0.F,0.F})||
                !ValidJoltFabricMaterial({.001F,.001F,.01F,1.F,2.F}))return false;
            for(unsigned channel=0;channel<5;++channel)
            {
                for(const float value:{-1.F,10.F,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()})
                {
                    auto bad=defaults;
                    const std::array ptr{&bad.stretch_compliance,&bad.shear_compliance,&bad.bend_compliance,&bad.friction,&bad.damping};
                    *ptr[channel]=value;
                    if(ValidJoltFabricMaterial(bad))return false;
                }
            }
            std::cout<<"Signed Jolt fabric defaults and all finite bounds validated.\n";
            return true;
        };
        const bool passed=material_contract()&&Unit()&&GenericProjection()&&GenericAuthored()&&GenericPeriodicGrid()&&GenericAuthoredPatch();JPH::UnregisterTypes();delete JPH::Factory::sInstance;JPH::Factory::sInstance=nullptr;return passed?0:3;
    }
    NativeJoltGarment::Settings settings;
    if(argc>=8){settings.thigh_radius=std::stof(argv[2]);settings.stretch_compliance=settings.shear_compliance=std::stof(argv[3]);settings.bend_compliance=std::stof(argv[4]);settings.iterations=std::stoi(argv[5]);settings.max_skin_distance=std::stof(argv[6]);settings.damping=std::stof(argv[7]);}

    auto project=LoadNativeProject(argv[1],error);if(!project){std::cerr<<error;return 2;}
    JPH::RegisterDefaultAllocator();JPH::Factory::sInstance=new JPH::Factory;JPH::RegisterTypes();
    const auto mode=argc==9?std::string_view(argv[8]):"";
    if(mode.find("mesh")!=std::string_view::npos)
    {
        settings.vertex_radius=mode.find("radius20")!=std::string_view::npos?.02F:mode.find("radius3")!=std::string_view::npos?.003F:mode.find("radius6")!=std::string_view::npos?.006F:.012F;
        if(mode.find("mesh-only")!=std::string_view::npos)settings.collide_capsules=false;
    }
    if(mode.find("backstop15")!=std::string_view::npos)settings.backstop_distance=.015F;
    if(mode.find("backstop35")!=std::string_view::npos)settings.backstop_distance=.035F;
    const bool good=Run(*project,settings,mode.find("proxy")!=std::string_view::npos,
        mode.find("local")!=std::string_view::npos,mode.find("body")!=std::string_view::npos,mode.find("mesh")!=std::string_view::npos);
    JPH::UnregisterTypes();delete JPH::Factory::sInstance;JPH::Factory::sInstance=nullptr;
    return good?0:3;
}
