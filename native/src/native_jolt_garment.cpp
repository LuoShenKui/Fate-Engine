#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/StateRecorderImpl.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceTable.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterTable.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterTable.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/SoftBody/SoftBodyCreationSettings.h>
#include <Jolt/Physics/SoftBody/SoftBodyMotionProperties.h>
#include "native_jolt_garment.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <limits>
#include <queue>
#include <functional>
namespace
{
using Vec=NativeJoltGarment::Vec;
using Axis=NativeJoltGarment::Axis;
constexpr JPH::ObjectLayer collider_layer=0,cloth_layer=1;
bool Finite(const Vec& v){return std::ranges::all_of(v,[](float f){return std::isfinite(f)&&std::abs(f)<10000.F;});}
JPH::Vec3 ToJolt(const Vec& v){return {v[0],v[1],v[2]};}
Vec FromJolt(JPH::Vec3Arg v){return {v.GetX(),v.GetY(),v.GetZ()};}
float DistanceToAxis(JPH::Vec3Arg p,const Axis& a)
{
    const auto lo=ToJolt(a.start),delta=ToJolt(a.end)-lo;
    const auto t=std::clamp((p-lo).Dot(delta)/delta.LengthSq(),0.F,1.F);
    return (p-lo-t*delta).Length();
}
}
struct NativeJoltGarment::Impl
{
    JPH::BroadPhaseLayerInterfaceTable broad{2,2};
    JPH::ObjectLayerPairFilterTable layers{2};
    std::optional<JPH::ObjectVsBroadPhaseLayerFilterTable> filter;
    JPH::PhysicsSystem system;
    JPH::TempAllocatorImpl scratch{1024*1024};
    JPH::Ref<JPH::SoftBodySharedSettings> shared;
    JPH::Body* cloth=nullptr;
    std::vector<JPH::BodyID> capsules;
    JPH::BodyID body_mesh;
    std::vector<Vec> previous_body_mesh;
    std::vector<std::vector<std::uint32_t>> sources;
    std::vector<std::uint32_t> mapping;
    std::vector<bool> pinned;
    std::vector<JPH::Vec3> bind_particles;
    // One exact target per welded particle per fixed substep. Skinning,
    // diagnostics, adaptive replay all share these immutable values.
    std::vector<JPH::Vec3> step_targets;
    std::vector<JPH::Mat44> skin_matrices;
    std::vector<float> capsule_lengths;
    Settings settings;
    Topology topology;
    ~Impl()
    {
        auto& bodies=system.GetBodyInterface();
        if(cloth)bodies.DestroyBody(cloth->GetID());
        for(auto id:capsules){bodies.RemoveBody(id);bodies.DestroyBody(id);}
        if(!body_mesh.IsInvalid()){bodies.RemoveBody(body_mesh);bodies.DestroyBody(body_mesh);}
    }
    JPH::SoftBodyMotionProperties& Motion() const{return *static_cast<JPH::SoftBodyMotionProperties*>(cloth->GetMotionProperties());}
    JPH::Vec3 Target(std::size_t n,std::span<const Vec> animated) const
    {
        auto sum=JPH::Vec3::sZero();for(auto i:sources[n])sum+=ToJolt(animated[i]);
        return sum/static_cast<float>(sources[n].size());
    }
    void PrepareTargets(std::span<const Vec> animated)
    {
        step_targets.resize(sources.size());
        for(std::size_t i=0;i<sources.size();++i)step_targets[i]=Target(i,animated);
    }
    void Skin(bool hard)
    {
        const auto com=cloth->GetCenterOfMassTransform(),inverse=com.InversedRotationTranslation();
        skin_matrices.clear();skin_matrices.reserve(sources.size());
        for(std::size_t i=0;i<sources.size();++i)
        {
            const auto desired=JPH::Vec3(inverse*JPH::RVec3(step_targets[i]));
            skin_matrices.push_back(JPH::Mat44::sTranslation(desired-bind_particles[i]));
        }
        Motion().SetEnableSkinConstraints(true);
        Motion().SkinVertices(com,skin_matrices.data(),static_cast<JPH::uint>(skin_matrices.size()),hard,scratch);
    }
    bool ValidateTargets(std::span<const Vec> animated) const
    {
        if(animated.size()!=mapping.size())return false;
        for(const auto& src:sources)for(auto i:src)if(!Finite(animated[i]))return false;
        return true;
    }
};
NativeJoltGarment::NativeJoltGarment()=default;
NativeJoltGarment::~NativeJoltGarment()=default;
bool NativeJoltGarment::Initialize(std::span<const Vec> rest,std::span<const std::uint32_t> triangles,
                    std::span<const Axis> bind_thighs,const Settings& s,
                    std::span<const std::uint32_t> authored_pin_vertices,std::span<const float> authored_excursion_fraction)
{
    if(!JPH::Factory::sInstance || rest.empty() || triangles.empty() || triangles.size()%3 ||
       rest.size()>65536 || triangles.size()>196608 || bind_thighs.size()!=2 ||
       !std::isfinite(s.pin_height) || !(s.thigh_radius>=.03F && s.thigh_radius<=.12F) ||
       !(s.stretch_compliance>=0.F&&s.stretch_compliance<=.001F) ||
       !(s.shear_compliance>=0.F&&s.shear_compliance<=.001F) ||
       !(s.bend_compliance>=0.F&&s.bend_compliance<=.01F) ||
       !(s.friction>=0.F&&s.friction<=1.F)||!(s.damping>=0.F&&s.damping<=2.F)||s.iterations<2||s.iterations>64||(s.adaptive_iterations!=0&&(s.adaptive_iterations<=s.iterations||s.adaptive_iterations>128))||!(s.max_skin_distance==0.F||(s.max_skin_distance>=.04F&&s.max_skin_distance<=.25F))||!(s.backstop_distance>=0.F&&s.backstop_distance<=.1F)||!(s.vertex_radius>=.001F&&s.vertex_radius<=.04F))return false;
    auto q=std::make_unique<Impl>();q->settings=s;
    q->broad.MapObjectToBroadPhaseLayer(collider_layer,JPH::BroadPhaseLayer(0));
    q->broad.MapObjectToBroadPhaseLayer(cloth_layer,JPH::BroadPhaseLayer(1));
    q->layers.EnableCollision(collider_layer,cloth_layer);
    q->filter.emplace(q->broad,2,q->layers,2);
    q->system.Init(16,0,32,32,q->broad,*q->filter,q->layers);
    q->shared=new JPH::SoftBodySharedSettings;
    constexpr auto absent=std::numeric_limits<std::uint32_t>::max();
    q->mapping.assign(rest.size(),absent);
    const bool explicit_pins=!authored_pin_vertices.empty();
    const bool painted=!authored_excursion_fraction.empty();
    if(painted&&(!explicit_pins||authored_excursion_fraction.size()!=rest.size()||
        !std::ranges::all_of(authored_excursion_fraction,[](float f){return std::isfinite(f)&&f>=0.F&&f<=1.F;})))return false;
    std::vector<bool> source_pinned(rest.size(),false);
    for(auto id:authored_pin_vertices)
    {
        if(id>=rest.size()||source_pinned[id])return false;
        source_pinned[id]=true;
    }
    std::map<std::array<long long,3>,std::uint32_t> welded;
    for(auto index:triangles)
    {
        if(index>=rest.size()||!Finite(rest[index]))return false;
        if(q->mapping[index]!=absent)continue;
        const auto& v=rest[index];std::array<long long,3> key{};
        for(unsigned a=0;a<3;++a)key[a]=std::llround(v[a]*100000.);
        auto [it,fresh]=welded.try_emplace(key,static_cast<std::uint32_t>(q->sources.size()));
        if(fresh)
        {
            q->sources.emplace_back();
            const bool pin=explicit_pins?source_pinned[index]:v[1]>=s.pin_height;
            q->pinned.push_back(pin);
            q->bind_particles.push_back(ToJolt(v));
            q->shared->mVertices.emplace_back(JPH::Float3(v[0],v[1],v[2]),JPH::Float3(0,0,0),pin?0.F:1.F);
        }
        // If UV/normal seam vertices weld to one physical point, authors
        // must assign a consistent constraint on every copy.
        if(explicit_pins&&q->pinned[it->second]!=source_pinned[index])return false;
        if(painted&&!q->sources[it->second].empty()&&
            authored_excursion_fraction[q->sources[it->second].front()]!=authored_excursion_fraction[index])return false;
        q->mapping[index]=it->second;q->sources[it->second].push_back(index);
        ++q->topology.source_vertices;
    }
    for(auto id:authored_pin_vertices)if(q->mapping[id]==absent)return false;
    q->topology.particles=q->sources.size();
    q->topology.pinned=std::ranges::count(q->pinned,true);
    if(q->topology.particles<4 || !q->topology.pinned || q->topology.pinned==q->topology.particles)return false;
    std::set<std::array<std::uint32_t,3>> seen;
    for(std::size_t t=0;t<triangles.size();t+=3)
    {
        std::array ids{q->mapping[triangles[t]],q->mapping[triangles[t+1]],q->mapping[triangles[t+2]]};
        const auto a=JPH::Vec3(q->shared->mVertices[ids[0]].mPosition);
        const auto b=JPH::Vec3(q->shared->mVertices[ids[1]].mPosition);
        const auto c=JPH::Vec3(q->shared->mVertices[ids[2]].mPosition);
        auto key=ids;std::ranges::sort(key);
        if(key[0]==key[1]||key[1]==key[2]||(b-a).Cross(c-a).LengthSq()<1e-14F||!seen.insert(key).second)
        {++q->topology.degenerate;continue;}
        q->shared->AddFace({ids[0],ids[1],ids[2]});
    }
    q->topology.faces=q->shared->mFaces.size();
    if(q->topology.faces<4 || q->topology.degenerate>triangles.size()/30)return false;
    const JPH::SoftBodySharedSettings::VertexAttributes attributes(s.stretch_compliance,s.shear_compliance,s.bend_compliance,
        JPH::SoftBodySharedSettings::ELRAType::GeodesicDistance,1.03F);
    // The distance envelope for an arbitrary authored pin set follows
    // the surface graph, not global Y or Euclidean shortcuts across layers.
    // Multi-source Dijkstra is bounded by the topology (not pins*vertices).
    std::vector<float> pin_distance;
    if(explicit_pins)
    {
        using Entry=std::pair<float,std::uint32_t>;
        std::vector<std::vector<Entry>> graph(q->sources.size());
        for(const auto& face:q->shared->mFaces)
            for(unsigned e=0;e<3;++e)
            {
                const auto a=face.mVertex[e],b=face.mVertex[(e+1)%3];
                const auto length=(q->bind_particles[a]-q->bind_particles[b]).Length();
                graph[a].emplace_back(length,b);graph[b].emplace_back(length,a);
            }
        pin_distance.assign(q->sources.size(),std::numeric_limits<float>::infinity());
        std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> pending;
        for(std::uint32_t i=0;i<q->pinned.size();++i)if(q->pinned[i])
            {pin_distance[i]=0.F;pending.emplace(0.F,i);}
        while(!pending.empty())
        {
            const auto [distance,a]=pending.top();pending.pop();
            if(distance!=pin_distance[a])continue;
            for(const auto& [length,b]:graph[a])
            {
                const auto next=distance+length;
                if(next<pin_distance[b]){pin_distance[b]=next;pending.emplace(next,b);}
            }
        }
        if(!std::ranges::all_of(pin_distance,[](float f){return std::isfinite(f);}))return false;
    }
    q->shared->CreateConstraints(&attributes,1,JPH::SoftBodySharedSettings::EBendType::Dihedral);
    // Jolt's own skinned constraints keep free cloth within an artist bounded
    // distance from the original animated silhouette. One translation matrix
    // per welded sample represents the existing imported skinning result.
    // Pin the waist, never introduce additional ad hoc vertex correction.
    for(std::size_t i=0;i<q->sources.size();++i)
    {
        q->shared->mInvBindMatrices.emplace_back(static_cast<JPH::uint>(i),JPH::Mat44::sIdentity());
        // Preserve the old height-based skirt path exactly when no pins
        // are authored; general surfaces use surface-geodesic distance.
        const float drop=painted?authored_excursion_fraction[q->sources[i].front()]:
            explicit_pins?std::clamp(pin_distance[i]/.25F,0.F,1.F):
            std::clamp((s.pin_height-q->bind_particles[i].GetY())/.25F,0.F,1.F);
        const float max_distance=q->pinned[i]?0.F:s.max_skin_distance==0.F?FLT_MAX:s.max_skin_distance*(.35F+.65F*drop);
        const float backstop=!q->pinned[i] && s.backstop_distance>0.F ? s.backstop_distance*(.5F+.5F*drop):FLT_MAX;
        JPH::SoftBodySharedSettings::Skinned skinned(static_cast<JPH::uint>(i),max_distance,backstop,.25F);
        skinned.mWeights[0]=JPH::SoftBodySharedSettings::SkinWeight(static_cast<JPH::uint>(i),1.F);
        q->shared->mSkinnedConstraints.push_back(skinned);
    }
    q->shared->CalculateSkinnedConstraintNormals();
    q->shared->Optimize();
    q->topology.edges=q->shared->mEdgeConstraints.size();q->topology.bends=q->shared->mDihedralBendConstraints.size();
    q->topology.attachments=q->shared->mLRAConstraints.size();
    // All free vertices need a path to their pinned waistband.
    if(!q->topology.edges || !q->topology.bends || q->topology.attachments<q->topology.particles-q->topology.pinned)return false;
    JPH::SoftBodyCreationSettings cloth(q->shared,JPH::RVec3::sZero(),JPH::Quat::sIdentity(),cloth_layer);
    cloth.mNumIterations=s.iterations;cloth.mLinearDamping=s.damping;cloth.mFriction=s.friction;
    cloth.mVertexRadius=s.vertex_radius;cloth.mMaxLinearVelocity=12.F;cloth.mUpdatePosition=false;cloth.mAllowSleeping=false;
    auto& bodies=q->system.GetBodyInterface();
    q->cloth=bodies.CreateSoftBody(cloth);if(!q->cloth)return false;
    // Only capsule proxies in this independent world; no cloth-to-gameplay
    // impulses, and no second registration of Jolt.
    for(const auto& t:bind_thighs)
    {
        if(!Finite(t.start)||!Finite(t.end))return false;
        const auto a=ToJolt(t.start),b=ToJolt(t.end),d=b-a;const auto length=d.Length();
        if(!(length>2.F*s.thigh_radius+.01F&&length<1.F))return false;
        JPH::BodyCreationSettings c(new JPH::CapsuleShape(.5F*length-s.thigh_radius,s.thigh_radius),JPH::RVec3(.5F*(a+b)),
            JPH::Quat::sFromTo(JPH::Vec3::sAxisY(),d/length),JPH::EMotionType::Kinematic,collider_layer);
        c.mFriction=s.friction;
        if(s.collide_capsules)
        {
            auto id=bodies.CreateAndAddBody(c,JPH::EActivation::DontActivate);if(id.IsInvalid())return false;
            q->capsules.push_back(id);
        }
        q->capsule_lengths.push_back(length);
    }
    impl_=std::move(q);return true;
}
bool NativeJoltGarment::SetBodyCollisionTriangles(std::span<const Vec> triangles)
{
    if(!impl_||triangles.empty()||triangles.size()%3||triangles.size()>48000)return false;
    auto& q=*impl_;
    if(std::ranges::equal(q.previous_body_mesh,triangles))return true;
    JPH::TriangleList mesh;mesh.reserve(triangles.size()/3);
    for(std::size_t i=0;i<triangles.size();i+=3)
    {
        if(!Finite(triangles[i])||!Finite(triangles[i+1])||!Finite(triangles[i+2]))return false;
        const auto a=ToJolt(triangles[i]),b=ToJolt(triangles[i+1]),c=ToJolt(triangles[i+2]);
        if((b-a).Cross(c-a).LengthSq()>1e-14F)mesh.emplace_back(a,b,c);
    }
    if(mesh.empty())return false;
    JPH::MeshShapeSettings settings(mesh);
    const auto result=settings.Create();if(result.HasError())return false;
    auto& bodies=q.system.GetBodyInterface();
    if(q.body_mesh.IsInvalid())
    {
        JPH::BodyCreationSettings s(result.Get().GetPtr(),JPH::RVec3::sZero(),JPH::Quat::sIdentity(),JPH::EMotionType::Static,collider_layer);
        s.mFriction=q.settings.friction;q.body_mesh=bodies.CreateAndAddBody(s,JPH::EActivation::DontActivate);
        if(q.body_mesh.IsInvalid())return false;
    }
    else bodies.SetShape(q.body_mesh,result.Get().GetPtr(),false,JPH::EActivation::DontActivate);
    q.previous_body_mesh.assign(triangles.begin(),triangles.end());return true;
}
bool NativeJoltGarment::Reset(std::span<const Vec> animated)
{
    if(!impl_||!impl_->ValidateTargets(animated))return false;
    impl_->PrepareTargets(animated);impl_->Skin(true);
    return true;
}
std::optional<NativeJoltGarment::StepResult> NativeJoltGarment::Step(std::span<const Vec> animated,
    std::span<const Axis> thighs,float dt,Vec inertial_acceleration)
{
    if(!impl_||(!impl_->settings.collide_capsules&&impl_->body_mesh.IsInvalid())||!impl_->ValidateTargets(animated)||thighs.size()!=2||!std::isfinite(dt)||std::abs(dt-1.F/120.F)>1e-6F)return std::nullopt;
    auto& q=*impl_;q.PrepareTargets(animated);const auto com=q.cloth->GetCenterOfMassTransform();
    auto& bodies=q.system.GetBodyInterface();
    for(unsigned i=0;i<2;++i)
    {
        if(!Finite(thighs[i].start)||!Finite(thighs[i].end))return std::nullopt;
        const auto a=ToJolt(thighs[i].start),b=ToJolt(thighs[i].end),dir=b-a;const auto len=dir.Length();
        if(!std::isfinite(len)||std::abs(len-q.capsule_lengths[i])>.025F)return std::nullopt;
        if(q.settings.collide_capsules)bodies.SetPositionAndRotation(q.capsules[i],JPH::RVec3(.5F*(a+b)),JPH::Quat::sFromTo(JPH::Vec3::sAxisY(),dir/len),JPH::EActivation::DontActivate);
    }
    if(!Finite(inertial_acceleration)||ToJolt(inertial_acceleration).Length()>20.F)return std::nullopt;
    q.system.SetGravity(JPH::Vec3(0,-9.81F,0)+ToJolt(inertial_acceleration));
    auto& mp=q.Motion();
    std::array<Axis,2> shortened_axes{};
    for(unsigned i=0;i<2;++i)
    {
        const auto a=ToJolt(thighs[i].start),b=ToJolt(thighs[i].end),d=(b-a).Normalized()*q.settings.thigh_radius;
        shortened_axes[i]={FromJolt(a+d),FromJolt(b-d)};
    }
    const auto measure=[&]()->std::optional<StepResult>{
    StepResult result{};result.min_capsule_clearance=std::numeric_limits<float>::max();
    for(std::size_t i=0;i<q.sources.size();++i)
    {
        const auto pos=JPH::Vec3(com*mp.GetVertex(static_cast<JPH::uint>(i)).mPosition);
        if(!Finite(FromJolt(pos)))return std::nullopt;
        const auto displacement=(pos-q.step_targets[i]).Length();
        if(q.pinned[i])result.pin_error=std::max(result.pin_error,displacement);
        else
        {
            result.max_displacement=std::max(result.max_displacement,displacement);
            for(const auto& shortened:shortened_axes)
                result.min_capsule_clearance=std::min(result.min_capsule_clearance,DistanceToAxis(pos,shortened)-q.settings.thigh_radius);
        }
    }
    for(const auto& e:q.shared->mEdgeConstraints)
    {
        const auto len=(mp.GetVertex(e.mVertex[0]).mPosition-mp.GetVertex(e.mVertex[1]).mPosition).Length();
        if(e.mRestLength>1e-5F)
        {
            const auto strain=std::abs(len/e.mRestLength-1.F);
            const auto ref=(q.step_targets[e.mVertex[0]]-q.step_targets[e.mVertex[1]]).Length();
            result.reference_edge_strain=std::max(result.reference_edge_strain,std::abs(ref/e.mRestLength-1.F));
            if(strain>result.max_edge_strain)
            {
                result.max_edge_strain=strain;result.worst_edge_rest=e.mRestLength;result.worst_edge_error=std::abs(len-e.mRestLength);
                result.worst_a=e.mVertex[0];result.worst_b=e.mVertex[1];result.worst_pins=unsigned(q.pinned[e.mVertex[0]])+unsigned(q.pinned[e.mVertex[1]]);
            }
        }
    }
    if(!std::isfinite(result.max_displacement)||result.max_displacement>.5F||result.pin_error>.002F)return std::nullopt;
    return result;
    };
    JPH::StateRecorderImpl checkpoint;
    const bool adaptive=q.settings.adaptive_iterations>q.settings.iterations;
    if(adaptive)mp.SaveState(checkpoint);
    q.Skin(false);
    mp.CustomUpdate(dt,*q.cloth,q.system);
    auto result=measure();
    if(adaptive && (!result || result->max_edge_strain>.44F))
    {
        // Restore the state before updating skin targets. This replays
        // precisely the same logical substep; it never double-advances time.
        // Only static/kinematic collision bodies exist in this private world.
        checkpoint.Rewind();mp.RestoreState(checkpoint);
        mp.SetNumIterations(q.settings.adaptive_iterations);
        q.Skin(false);
        mp.CustomUpdate(dt,*q.cloth,q.system);
        result=measure();
        mp.SetNumIterations(q.settings.iterations);
        if(result){result->retries=1;result->iterations_used=q.settings.adaptive_iterations;}
    }
    else if(result)result->iterations_used=q.settings.iterations;
    return result;
}
bool NativeJoltGarment::WritePositions(std::span<Vec> positions) const
{
    if(!impl_||positions.size()!=impl_->mapping.size())return false;
    const auto& q=*impl_;const auto com=q.cloth->GetCenterOfMassTransform();
    for(std::size_t i=0;i<q.sources.size();++i)
    {
        const auto v=FromJolt(JPH::Vec3(com*q.Motion().GetVertex(static_cast<JPH::uint>(i)).mPosition));
        if(!Finite(v))return false;
        for(auto index:q.sources[i])positions[index]=v;
    }
    return true;
}
NativeJoltGarment::Topology NativeJoltGarment::MeshTopology() const{return impl_?impl_->topology:Topology{};}
