#include "native_character_cloth.h"
#include <bimg/decode.h>
#include <bx/allocator.h>
#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/RegisterTypes.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <cstdio>

namespace
{
using Vec=NativeCharacterCloth::Vec;
Vec Origin(const CharacterMatrix& m){return {m[12],m[13],m[14]};}
float Length(const Vec& v){return std::hypot(v[0],v[1],v[2]);}
}
bool NativeCharacterCloth::BuildWaistGuide()
{
    if(!asset_||!proxy_)return false;
    const auto& g=asset_->garment_contacts[index_];
    if(g.jolt_authored_cage)
    {
        // Each explicit cage pin is attached to one signed source vertex.
        // Use its original skin displacement relative to the rigid anchor.
        for(const auto& pin:g.jolt_authored_cage->pins)
        {
            if(pin.cage_vertex>=proxy_->rest.size()||pin.sources.empty())return false;
            WaistGuideParticle particle;particle.cage=pin.cage_vertex;
            for(const auto& [source,weight]:pin.sources)
            {
                if(source>=rest_.size()||!std::isfinite(weight)||weight<=0.)return false;
                particle.total+=weight;particle.weights.emplace_back(source,weight);
                waist_guide_ids_.push_back(source);
            }
            if(!(particle.total>1.e-8))return false;
            waist_guide_.push_back(std::move(particle));
        }
        std::ranges::sort(waist_guide_ids_);
        waist_guide_ids_.erase(std::unique(waist_guide_ids_.begin(),waist_guide_ids_.end()),waist_guide_ids_.end());
        return !waist_guide_.empty();
    }
    if(g.jolt_waist_follow_nodes.empty())return true;
    const auto& stream=asset_->vertex_streams[g.stream];
    waist_guide_ids_=g.garment_indices;
    std::ranges::sort(waist_guide_ids_);
    waist_guide_ids_.erase(std::unique(waist_guide_ids_.begin(),waist_guide_ids_.end()),waist_guide_ids_.end());
    if(!std::ranges::all_of(waist_guide_ids_,[&](auto id){return id<rest_.size()&&id<stream.size();}))return false;
    std::erase_if(waist_guide_ids_,[&](auto id){return rest_[id][1]<g.settings.waist_height;});
    if(waist_guide_ids_.empty())return false;
    const auto& skin=asset_->skins[skin_];
    for(auto id:waist_guide_ids_){
        const auto& v=stream[id];
        for(unsigned j=0;j<4;++j)if(v.weights[j]>0.F){
            if(v.joints[j]>=skin.size()||std::ranges::find(g.jolt_waist_follow_nodes,skin[v.joints[j]].node)==g.jolt_waist_follow_nodes.end())
                return false; // never let the old skirt springs drive a pinned waist guide
        }
    }
    for(std::size_t i=0;i<proxy_->rest.size();++i){
        const auto& r=proxy_->rest[i];if(r[1]<g.settings.waist_height)continue;
        WaistGuideParticle particle;particle.cage=i;
        for(auto id:waist_guide_ids_){
            const auto& v=rest_[id];const double dx=v[0]-r[0],dy=v[1]-r[1],dz=v[2]-r[2];
            const double w=std::exp(-(dx*dx+dy*dy+dz*dz)/(2.*.035*.035));
            particle.total+=w;particle.weights.emplace_back(id,w);
        }
        if(particle.total<1.e-6)return false;
        waist_guide_.push_back(std::move(particle));
    }
    return !waist_guide_.empty();
}

bool NativeCharacterCloth::ApplyWaistGuide(std::span<const CharacterMatrix> pose,std::vector<Vec>& target)const
{
    if(waist_guide_.empty())return true; // exact existing rigid-pelvis profile
    const auto& g=asset_->garment_contacts[index_];const auto& stream=asset_->vertex_streams[g.stream];
    std::vector<Vec> rigid(rest_.size()),delta(rest_.size());
    if(!MakePelvisGarmentReference(rest_,waist_guide_ids_,asset_->bind_world[g.pelvis],pose[g.pelvis],Vec{},rigid))return false;
    for(auto id:waist_guide_ids_){
        const auto skinned=SkinPosition(stream[id],asset_->skins[skin_],pose);if(!skinned)return false;
        for(unsigned k=0;k<3;++k)delta[id][k]=(*skinned)[k]-rigid[id][k];
    }
    for(const auto& particle:waist_guide_){
        std::array<double,3> weighted{};
        for(const auto& [id,w]:particle.weights)for(unsigned k=0;k<3;++k)weighted[k]+=w*delta[id][k];
        for(unsigned k=0;k<3;++k){
            const auto displacement=static_cast<float>(weighted[k]/particle.total);
            if(!std::isfinite(displacement))return false;
            target[particle.cage][k]+=displacement;
        }
    }
    return true;
}

bool NativeCharacterCloth::Reference(std::span<const CharacterMatrix> pose,std::vector<Vec>& target,std::array<Axis,2>& axes,std::vector<Vec>& body)const
{
    if(!asset_||!proxy_||pose.size()!=asset_->bind_world.size())return false;
    const auto& g=asset_->garment_contacts[index_];
    target=proxy_->rest;
    if(!MakePelvisGarmentReference(proxy_->rest,proxy_->triangles,asset_->bind_world[g.pelvis],pose[g.pelvis],Vec{},target)||!ApplyWaistGuide(pose,target))return false;
    for(unsigned i=0;i<2;++i)axes[i]={Origin(pose[g.thighs[i][0]]),Origin(pose[g.thighs[i][1]])};
    if(!body_mesh_)return false;
    const auto& stream=asset_->vertex_streams[g.stream];
    std::vector<Vec> posed_body(stream.size());
    for(auto i:body_indices_)
    {
        const auto v=SkinPosition(stream[i],asset_->skins[skin_],pose);if(!v)return false;posed_body[i]=*v;
    }
    auto triangles=body_mesh_->Pose(posed_body);if(!triangles)return false;
    body=std::move(*triangles);return true;
}
std::optional<std::vector<std::string>> NativeCharacterCloth::SuggestWaistGuideNodes(const SkinnedCharacter& asset,std::size_t garment_index)
{
    if(garment_index>=asset.garment_contacts.size())return {};
    const auto& g=asset.garment_contacts[garment_index];
    if(g.jolt_authored_cage)return {}; // explicit pins already define attachment
    const auto primitive=std::ranges::find_if(asset.primitives,[&](const auto& p){return p.vertex_stream==g.stream;});
    if(primitive==asset.primitives.end())return {};
    const auto& stream=asset.vertex_streams[g.stream];const auto& skin=asset.skins[primitive->skin];
    std::vector<std::uint32_t> bones;
    for(auto id:g.garment_indices){
        if(id>=stream.size())return {};
        const auto& vertex=stream[id];const auto point=SkinPosition(vertex,skin,asset.bind_world);
        if(!point)return {};
        if((*point)[1]<g.settings.waist_height)continue;
        for(unsigned j=0;j<4;++j)if(vertex.weights[j]>0.F){
            if(vertex.joints[j]>=skin.size())return {};
            bones.push_back(skin[vertex.joints[j]].node);
        }
    }
    std::ranges::sort(bones);bones.erase(std::unique(bones.begin(),bones.end()),bones.end());
    if(bones.empty()||bones.size()>8||std::ranges::find(bones,g.pelvis)==bones.end())return {};
    const auto descends=[&](std::uint32_t child,std::uint32_t root){
        for(std::size_t hop=0;hop<asset.node_parents.size();++hop){
            if(child==root)return true;
            if(child>=asset.node_parents.size()||!asset.node_parents[child])return false;
            child=*asset.node_parents[child];
        }
        return false;
    };
    std::vector<std::string> names;
    for(auto n:bones){
        if(n>=asset.node_names.size()||asset.node_names[n].empty()||std::ranges::count(asset.node_names,asset.node_names[n])!=1||!descends(n,g.pelvis))return {};
        if(asset.authored_vrm0_springs)for(const auto& group:asset.authored_vrm0_springs->bone_groups)
            for(auto root:group.roots)if(descends(n,root))return {};
        names.push_back(asset.node_names[n]);
    }
    return names;
}

bool NativeCharacterCloth::Preflight(const SkinnedCharacter& asset,std::size_t garment_index)
{
    // Native editor calls this synchronously, before Play creates its physics
    // world. A pre-existing registration is borrowed, never replaced.
    struct Registration
    {
        bool owns=false;
        Registration()
        {
            if (JPH::Factory::sInstance) return;
            JPH::RegisterDefaultAllocator();
            JPH::Factory::sInstance=new JPH::Factory;
            JPH::RegisterTypes();
            owns=true;
        }
        ~Registration()
        {
            if (!owns) return;
            JPH::UnregisterTypes();
            delete JPH::Factory::sInstance;
            JPH::Factory::sInstance=nullptr;
        }
    } registration;
    NativeCharacterCloth probe;
    return probe.Initialize(asset,garment_index,asset.bind_world);
}
bool NativeCharacterCloth::Initialize(const SkinnedCharacter& asset,std::size_t garment_index,std::span<const CharacterMatrix> pose)
{
    if(asset_||garment_index>=asset.garment_contacts.size()||pose.size()!=asset.bind_world.size())return false;
    index_=garment_index;asset_=&asset;
    const auto& g=asset.garment_contacts[index_];
    const auto primitive=std::ranges::find_if(asset.primitives,[&](const auto& p){return p.vertex_stream==g.stream;});
    if(primitive==asset.primitives.end())return false;
    skin_=primitive->skin;
    const auto& stream=asset.vertex_streams[g.stream];
    rest_.reserve(stream.size());
    for(const auto& vertex:stream)
    {
        const auto x=SkinPosition(vertex,asset.skins[primitive->skin],asset.bind_world);
        if(!x)return false;rest_.push_back(*x);
    }
    if(g.jolt_authored_cage)
    {
        const auto& cage=*g.jolt_authored_cage;
        if(cage.authored_mapping)
            proxy_=fate::npr::GarmentProxy::BuildAuthoredPatches(rest_,g.garment_indices,cage.vertices,cage.triangles,
                cage.authored_mapping->patches,cage.authored_mapping->coordinates,cage.max_binding_distance_metres);
        else if(cage.periodic_grid)
            proxy_=fate::npr::GarmentProxy::BuildAuthoredGrid(rest_,g.garment_indices,Origin(asset.bind_world[g.pelvis]),
                cage.vertices,cage.triangles,(*cage.periodic_grid)[0],(*cage.periodic_grid)[1],cage.max_binding_distance_metres);
        else proxy_=fate::npr::GarmentProxy::BuildAuthored(rest_,g.garment_indices,cage.vertices,cage.triangles,cage.max_binding_distance_metres);
    }
    else proxy_=fate::npr::GarmentProxy::Build(rest_,g.garment_indices,Origin(asset.bind_world[g.pelvis]));
    if(!proxy_||!BuildWaistGuide())return false;
    bx::DefaultAllocator allocator;
    const auto& mask_source=asset.images[g.mask_image];
    auto* rgba=bimg::imageParse(&allocator,mask_source.encoded.data(),static_cast<std::uint32_t>(mask_source.encoded.size()),bimg::TextureFormat::RGBA8);
    if(!rgba)return false;
    const unsigned w=rgba->m_width,h=rgba->m_height;
    std::vector<std::uint8_t> alpha(std::size_t(w)*h);const auto* bytes=static_cast<const std::uint8_t*>(rgba->m_data);
    for(std::size_t i=0;i<alpha.size();++i)alpha[i]=bytes[i*4+3];
    bimg::imageFree(rgba);
    std::vector<fate::npr::ContactUv> uv;uv.reserve(stream.size());
    for(const auto& v:stream)uv.push_back(v.uv0.value_or(fate::npr::ContactUv{}));
    body_mesh_=fate::npr::ClothBodyMesh::Build(g.body_indices,uv,{alpha,w,h,g.mask_cutoff});
    if(!body_mesh_)return false;
    body_indices_=g.body_indices;std::ranges::sort(body_indices_);body_indices_.erase(std::unique(body_indices_.begin(),body_indices_.end()),body_indices_.end());
    std::array<Axis,2> bind_axes{};
    for(unsigned i=0;i<2;++i)bind_axes[i]={Origin(asset.bind_world[g.thighs[i][0]]),Origin(asset.bind_world[g.thighs[i][1]])};
    // Selected only after real 240-step source-garment cage AND render mapping gates.
    NativeJoltGarment::Settings settings;settings.pin_height=g.settings.waist_height;settings.thigh_radius=.06F;
    const auto& fabric=g.jolt_fabric_material;
    if(!ValidJoltFabricMaterial(fabric))return false;
    settings.stretch_compliance=fabric.stretch_compliance;settings.shear_compliance=fabric.shear_compliance;
    settings.bend_compliance=fabric.bend_compliance;settings.friction=fabric.friction;settings.damping=fabric.damping;
    // Authoring fabric does not lower iterations, collision radius or physics cadence.
    settings.iterations=64;settings.adaptive_iterations=128;settings.max_skin_distance=g.jolt_max_skin_distance_metres;settings.vertex_radius=g.jolt_vertex_radius_metres;
    std::vector<std::uint32_t> pins;
    if(g.jolt_authored_cage)for(const auto& pin:g.jolt_authored_cage->pins)pins.push_back(pin.cage_vertex);
    const auto excursion=g.jolt_authored_cage?std::span<const float>(g.jolt_authored_cage->excursion_fraction):std::span<const float>{};
    if(!solver_.Initialize(proxy_->rest,proxy_->triangles,bind_axes,settings,pins,excursion)||
       !Reference(pose,previous_reference_,previous_axes_,previous_body_)||!solver_.SetBodyCollisionTriangles(previous_body_)||!solver_.Reset(previous_reference_))return false;
    const auto& indices=g.garment_indices;
    rest_edge_lengths_.reserve(indices.size());
    for(std::size_t t=0;t<indices.size();t+=3)for(unsigned e=0;e<3;++e)
    {
        const auto a=indices[t+e],b=indices[t+(e+1)%3];
        rest_edge_lengths_.push_back(std::hypot(rest_[a][0]-rest_[b][0],rest_[a][1]-rest_[b][1],rest_[a][2]-rest_[b][2]));
    }
    mapped_=rest_;
    if(!proxy_->Map(previous_reference_,mapped_))return false;
    reference_pose_.assign(pose.begin(),pose.end());
    return true;
}
bool NativeCharacterCloth::Advance(std::span<const CharacterMatrix> pose,const ActorFrame& frame,float dt,fate::npr::SceneWind world_wind)
{
    const auto wind=fate::npr::WindInModel(world_wind,frame.yaw);
    if(!wind)return false;
    if(!asset_||!std::isfinite(dt)||dt<0.F||dt>.25F||
       !std::ranges::all_of(frame.origin,[](float v){return std::isfinite(v);})||!std::isfinite(frame.yaw))return false;
    if(dt==0.F)return true;
    std::vector<Vec> target,body;std::array<Axis,2> axes{};
    // Held anime exposure often presents the exact same matrices while cloth
    // advances at 120 Hz. Reuse only the previously validated *reference*,
    // not cloth motion, collision state, inertia, substeps or display mesh.
    const bool unchanged=pose.size()==reference_pose_.size() &&
        std::memcmp(pose.data(),reference_pose_.data(),pose.size_bytes())==0;
    if(unchanged)
    {
        target=previous_reference_;
        axes=previous_axes_;
        body=previous_body_;
    }
    else if(!Reference(pose,target,axes,body))return false;
    if(previous_frame_)
    {
        Vec delta{},velocity{},acceleration{};
        for(unsigned a=0;a<3;++a){delta[a]=frame.origin[a]-previous_frame_->origin[a];velocity[a]=delta[a]/dt;acceleration[a]=-(velocity[a]-velocity_[a])/dt;}
        if(Length(delta)>1.5F)
        {
            previous_reference_=target;previous_axes_=axes;previous_body_=body;previous_frame_=frame;velocity_={};inertia_={};accumulator_=0.;
            if(!solver_.SetBodyCollisionTriangles(body)||!solver_.Reset(target))return false;
            mapped_=rest_;
            if(!proxy_->Map(target,mapped_))return false;
            reference_pose_.assign(pose.begin(),pose.end());
            return true;
        }
        const auto magnitude=Length(acceleration);
        if(magnitude>8.F)for(auto& a:acceleration)a*=8.F/magnitude;
        const float c=std::cos(frame.yaw),s=std::sin(frame.yaw);
        const Vec local{c*acceleration[0]+s*acceleration[2],acceleration[1],-s*acceleration[0]+c*acceleration[2]};
        const float alpha=1.F-std::exp(-dt/.09F);
        for(unsigned a=0;a<3;++a)inertia_[a]=std::lerp(inertia_[a],local[a],alpha);
        velocity_=velocity;
    }
    previous_frame_=frame;
    constexpr double tick=1./120.;
    accumulator_+=dt;
    sample_reference_.resize(target.size());sample_body_.resize(body.size());
    if(body.size()!=previous_body_.size())return false;
    // Same signed scene vector as hair, converted into the garment model frame.
    // Keep the exact original inertia arithmetic for a calm scene.
    auto acceleration=inertia_;
    if(!fate::npr::CalmWind(*wind))for(unsigned i=0;i<3;++i)acceleration[i]+=(*wind)[i];
    bool advanced=false;
    while(accumulator_+1.e-8>=tick)
    {
        accumulator_-=tick;if(accumulator_<0.)accumulator_=0.;
        const float factor=std::clamp(1.F-static_cast<float>(accumulator_)/dt,0.F,1.F);
        for(std::size_t i=0;i<target.size();++i)for(unsigned a=0;a<3;++a)sample_reference_[i][a]=std::lerp(previous_reference_[i][a],target[i][a],factor);
        auto sampled=axes;
        for(unsigned i=0;i<2;++i)for(unsigned a=0;a<3;++a)
        {
            sampled[i].start[a]=std::lerp(previous_axes_[i].start[a],axes[i].start[a],factor);
            sampled[i].end[a]=std::lerp(previous_axes_[i].end[a],axes[i].end[a],factor);
        }
        for(std::size_t i=0;i<body.size();++i)for(unsigned a=0;a<3;++a)
            sample_body_[i][a]=std::lerp(previous_body_[i][a],body[i][a],factor);
        if(!solver_.SetBodyCollisionTriangles(sample_body_))return false;
        const auto result=solver_.Step(sample_reference_,sampled,static_cast<float>(tick),acceleration);
        if(!result)return false;
        if(!advanced) {last_=*result;advanced=true;}
        else {
            last_.pin_error=std::max(last_.pin_error,result->pin_error);
            last_.max_displacement=std::max(last_.max_displacement,result->max_displacement);
            last_.max_edge_strain=std::max(last_.max_edge_strain,result->max_edge_strain);
            last_.min_capsule_clearance=std::min(last_.min_capsule_clearance,result->min_capsule_clearance);
            last_.retries+=result->retries;last_.iterations_used=std::max(last_.iterations_used,result->iterations_used);
        }
        ++steps_;
    }
    previous_reference_=std::move(target);previous_body_=std::move(body);previous_axes_=axes;
    auto cage=proxy_->rest;
    if(!solver_.WritePositions(cage))return false;
    mapped_=rest_;if(!proxy_->Map(cage,mapped_))return false;
    mapped_strain_=0.F;
    std::uint32_t worst_a=0,worst_b=0;float worst_base=0.F,worst_length=0.F;
    const auto& indices=asset_->garment_contacts[index_].garment_indices;
    if(rest_edge_lengths_.size()!=indices.size())return false;
    for(std::size_t t=0;t<indices.size();t+=3)for(unsigned e=0;e<3;++e)
    {
        const auto a=indices[t+e],b=indices[t+(e+1)%3];
        const auto base=rest_edge_lengths_[t+e];
        const auto len=std::hypot(mapped_[a][0]-mapped_[b][0],mapped_[a][1]-mapped_[b][1],mapped_[a][2]-mapped_[b][2]);
        if(base>1.e-5F)
        {
            const auto strain=std::abs(len/base-1.F);
            if(strain>mapped_strain_){mapped_strain_=strain;worst_a=a;worst_b=b;worst_base=base;worst_length=len;}
        }
    }
    if(asset_->garment_contacts[index_].jolt_authored_cage&&mapped_strain_>.5F&&
       std::getenv("FATE_NATIVE_SMOKE_AUTHORED_CAGE_WORST"))
    {
        const auto& a=rest_[worst_a];const auto& b=rest_[worst_b];
        const auto& x=mapped_[worst_a];const auto& y=mapped_[worst_b];
        std::fprintf(stderr,"AuthoredCageWorst,%llu,%u,%u,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n",
            static_cast<unsigned long long>(steps_),worst_a,worst_b,worst_base,worst_length,mapped_strain_,
            a[0],a[1],a[2],b[0],b[1],b[2],x[0],x[1],x[2],y[0],y[1],y[2]);
    }
    if(!unchanged)reference_pose_.assign(pose.begin(),pose.end());
    return true;
}
