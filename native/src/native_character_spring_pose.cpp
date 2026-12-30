#include "native_character_spring_pose.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace
{
using P=SpringPoint;
constexpr std::size_t max_links=512;
P Add(P a,P b) { return {a[0]+b[0],a[1]+b[1],a[2]+b[2]}; }
P Mul(P a,float s) { return {a[0]*s,a[1]*s,a[2]*s}; }
P Sub(P a,P b) { return Add(a,Mul(b,-1.F)); }
float Dot(P a,P b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
P Cross(P a,P b) { return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]}; }
P Yaw(P p,float angle)
{
    const auto c=std::cos(angle),s=std::sin(angle);
    // Same column-major yaw as bx::mtxSRT used by SceneRenderer.
    return {c*p[0]-s*p[2],p[1],s*p[0]+c*p[2]};
}
bool Finite(P p) { return std::ranges::all_of(p,[](float f){return std::isfinite(f);}); }
float Length(P a) { return std::hypot(a[0],a[1],a[2]); }
P Column(const CharacterMatrix& m,std::size_t i) { return {m[i],m[i+1],m[i+2]}; }
void SetColumn(CharacterMatrix& m,std::size_t i,P p) { std::copy(p.begin(),p.end(),m.begin()+i); }
P Point(const CharacterMatrix& m,P p)
{
    return Add(Add(Add(Mul(Column(m,0),p[0]),Mul(Column(m,4),p[1])),Mul(Column(m,8),p[2])),Column(m,12));
}
struct Rotation
{
    P axis;
    float sin,cos;
    P Apply(P p) const { return Add(Add(Mul(p,cos),Mul(Cross(axis,p),sin)),Mul(axis,Dot(axis,p)*(1.F-cos))); }
};
Rotation Between(P unit_a,P unit_b)
{
    const auto cross=Cross(unit_a,unit_b);
    const auto sine=Length(cross);
    const auto cosine=std::clamp(Dot(unit_a,unit_b),-1.F,1.F);
    if (sine>1e-7F) return {Mul(cross,1.F/sine),sine,cosine};
    if (cosine>=0.F) return {{1,0,0},0,1};
    const auto axis=Cross(unit_a,std::abs(unit_a[0])<.8F ? P{1,0,0} : P{0,1,0});
    return {Mul(axis,1.F/Length(axis)),0,-1};
}
}

bool NativeCharacterSpringPose::Bind(const SkinnedCharacter& asset,std::span<const std::uint32_t> selected_roots,float root_motion_scale,float bend_preference_degrees)
{
    if (!(root_motion_scale>=0.F && root_motion_scale<=1.F) || !(bend_preference_degrees>=1.F && bend_preference_degrees<=180.F) || !asset.authored_vrm0_springs || selected_roots.empty() || selected_roots.size()>max_links ||
        asset.node_parents.size()!=asset.bind_world.size() || asset.bind_world.size()>65'536)
        return false;
    const auto& rig=*asset.authored_vrm0_springs;
    const auto count=asset.node_parents.size();
    std::vector<std::vector<std::uint32_t>> children(count);
    std::vector<bool> claimed(count,false);
    for (std::uint32_t node=0;node<count;++node)
        if (const auto parent=asset.node_parents[node])
        {
            if (*parent>=count || *parent==node) return false;
            children[*parent].push_back(node);
        }

    std::vector<Link> staged;
    std::vector<Branch> branches;
    constexpr auto no_group=std::numeric_limits<std::uint32_t>::max();
    for (const auto root : selected_roots)
    {
        if (root>=count || claimed[root]) return false;
        std::uint32_t selected=no_group;
        for (std::uint32_t i=0;i<rig.bone_groups.size();++i)
            if (std::ranges::find(rig.bone_groups[i].roots,root)!=rig.bone_groups[i].roots.end())
            {
                if (selected!=no_group) return false;
                selected=i;
            }
        if (selected==no_group || rig.bone_groups[selected].center || children[root].empty()) return false;
        std::vector<std::uint32_t> chain;
        auto node=root;
        for (;;)
        {
            if (claimed[node] || children[node].size()>1 || chain.size()>=max_links) return false;
            claimed[node]=true;
            chain.push_back(node);
            if (children[node].empty()) break;
            node=children[node].front();
        }
        if (staged.size()+chain.size()-1>max_links) return false;
        branches.push_back({asset.node_parents[root],chain});
        for (std::size_t i=0;i+1<chain.size();++i)
        {
            const auto len=Length(Sub(Column(asset.bind_world[chain[i+1]],12),Column(asset.bind_world[chain[i]],12)));
            if (!std::isfinite(len) || len<=1e-6F) return false;
            staged.push_back({chain[i],{chain.begin()+i+1,chain.end()},selected,std::nullopt});
        }
    }
    // The initial component handles colliders anchored to unsimulated body
    // bones. This avoids an implicit evaluation order between spring chains.
    for (const auto& link : staged)
        for (const auto reference : rig.bone_groups[link.group].collider_groups)
            if (reference>=rig.collider_groups.size() || rig.collider_groups[reference].node>=count ||
                claimed[rig.collider_groups[reference].node])
                return false;
    rig_=rig;
    links_=std::move(staged);
    branches_=std::move(branches);
    pose_size_=count;
    root_motion_scale_=root_motion_scale;
    bend_preference_degrees_=bend_preference_degrees;
    result_.clear();
    previous_placement_.reset();
    reset_links_=0;
    return true;
}

bool NativeCharacterSpringPose::CopyBranches(std::span<CharacterMatrix> target,
    std::span<const CharacterMatrix> source) const
{
    if (target.size()!=pose_size_ || source.size()!=pose_size_) return false;
    for (const auto& link:links_)
    {
        target[link.node]=source[link.node];
        for (const auto node:link.descendants) target[node]=source[node];
    }
    return true;
}

bool NativeCharacterSpringPose::RebaseAnimatedBranches(std::span<CharacterMatrix> target,
    std::span<const CharacterMatrix> animated) const
{
    if (target.size()!=pose_size_ || animated.size()!=pose_size_) return false;
    std::vector<std::pair<std::uint32_t,CharacterMatrix>> pending;
    for (const auto& branch:branches_)
    {
        if (!branch.parent || target[*branch.parent]==animated[*branch.parent])
        {
            for (const auto node:branch.nodes) pending.emplace_back(node,animated[node]);
            continue;
        }
        const auto& old=animated[*branch.parent];
        const auto& next=target[*branch.parent];
        const auto x=Column(old,0),y=Column(old,4),z=Column(old,8);
        const auto determinant=Dot(x,Cross(y,z));
        if (!std::isfinite(determinant) || std::abs(determinant)<1e-8F) return false;
        // Invert the old parent's affine linear part by Cramer's rule. Apply
        // the same local coordinates in the new parent's world frame.
        const auto map_vector=[&](P v) {
            const P local{Dot(v,Cross(y,z))/determinant,Dot(v,Cross(z,x))/determinant,Dot(v,Cross(x,y))/determinant};
            return Add(Add(Mul(Column(next,0),local[0]),Mul(Column(next,4),local[1])),Mul(Column(next,8),local[2]));
        };
        for (const auto node:branch.nodes)
        {
            auto matrix=animated[node];
            for (std::size_t col=0;col<=8;col+=4) SetColumn(matrix,col,map_vector(Column(matrix,col)));
            SetColumn(matrix,12,Add(Column(next,12),map_vector(Sub(Column(matrix,12),Column(old,12)))));
            if (!std::ranges::all_of(matrix,[](float v){return std::isfinite(v);})) return false;
            pending.emplace_back(node,matrix);
        }
    }
    for (const auto& [node,matrix]:pending) target[node]=matrix;
    return true;
}

std::optional<float> NativeCharacterSpringPose::MaxContactPenetration(std::span<const CharacterMatrix> pose) const
{
    if (pose.size()!=pose_size_ || !std::ranges::all_of(pose,[](const auto& m) {
        return std::ranges::all_of(m,[](float x){ return std::isfinite(x); });
    })) return std::nullopt;
    float worst=0.F;
    for (const auto& link:links_)
    {
        if (link.descendants.empty()) return std::nullopt;
        const auto& group=rig_.bone_groups[link.group];
        const auto tip=Column(pose[link.descendants.front()],12);
        for (const auto reference:group.collider_groups)
        {
            const auto& collider=rig_.collider_groups[reference];
            const auto& m=pose[collider.node];
            const auto scale=std::max({Length(Column(m,0)),Length(Column(m,4)),Length(Column(m,8))});
            for (const auto& sphere:collider.spheres)
            {
                const auto amount=sphere.radius*scale+group.tip_radius-Length(Sub(tip,Point(m,sphere.offset)));
                if (!std::isfinite(amount)) return std::nullopt;
                worst=std::max(worst,amount);
            }
        }
    }
    return worst;
}

void NativeCharacterSpringPose::Reset()
{
    for (auto& link : links_) link.state.reset();
    result_.clear();
    previous_placement_.reset();
    reset_links_=0;
}

bool NativeCharacterSpringPose::Advance60(std::span<const CharacterMatrix> animated_pose,
    std::optional<SpringActorFrame> placement,fate::npr::SceneWind world_wind)
{
    const auto wind=fate::npr::WindInModel(world_wind,placement?placement->yaw_radians:0.F);
    if(!wind)return false;
    if (links_.empty() || animated_pose.size()!=pose_size_ || !std::ranges::all_of(animated_pose,[](auto& matrix) {
        return std::ranges::all_of(matrix,[](float f){return std::isfinite(f);}); })) return false;
    if (placement && (!Finite(placement->origin) || !std::isfinite(placement->yaw_radians))) return false;
    if (placement.has_value()!=previous_placement_.has_value())
    {
        for (auto& link:links_) link.state.reset();
    }
    else if (placement)
    {
        const auto delta=Sub(previous_placement_->origin,placement->origin);
        if (!Finite(delta) || Length(delta)>3.F)
        {
            // A teleport must not become an extreme spring impulse.
            for (auto& link:links_) link.state.reset();
        }
        else
        {
            const auto shift=Mul(Yaw(delta,-placement->yaw_radians),root_motion_scale_);
            // Heading is periodic: interpolation can yield angles just outside
            // [-pi, pi], while the next actor frame may be wrapped by atan2.
            // Reduce the delta BEFORE damping; scaling a full-turn seam
            // would turn an equivalent heading into a false spring impulse.
            const auto yaw_delta=std::remainder(
                static_cast<double>(previous_placement_->yaw_radians)-placement->yaw_radians,
                2.0*std::numbers::pi);
            const auto rotation=static_cast<float>(yaw_delta*root_motion_scale_);
            for (auto& link:links_)
                if (link.state)
                {
                    link.state->previous=Add(shift,Yaw(link.state->previous,rotation));
                    link.state->current=Add(shift,Yaw(link.state->current,rotation));
                }
        }
    }
    previous_placement_=placement;
    result_.assign(animated_pose.begin(),animated_pose.end());
    reset_links_=0;
    std::vector<SpringWorldSphere> spheres;
    std::uint32_t sphere_group=std::numeric_limits<std::uint32_t>::max();
    for (auto& link : links_)
    {
        const auto& group=rig_.bone_groups[link.group];
        if (sphere_group!=link.group)
        {
            spheres.clear();
            for (const auto reference : group.collider_groups)
            {
                const auto& collider=rig_.collider_groups[reference];
                const auto& matrix=animated_pose[collider.node];
                const auto s=std::max({Length(Column(matrix,0)),Length(Column(matrix,4)),Length(Column(matrix,8))});
                for (const auto& local : collider.spheres) spheres.push_back({Point(matrix,local.offset),local.radius*s});
            }
            sphere_group=link.group;
        }
        const auto head=Column(result_[link.node],12);
        const auto end=Column(result_[link.descendants.front()],12);
        const auto offset=Sub(end,head);
        const auto length=Length(offset);
        if (!std::isfinite(length) || length<=1e-6F) { link.state.reset(); ++reset_links_; continue; }
        const auto rest=Mul(offset,1.F/length);
        auto acceleration=Mul(group.gravity_direction,group.gravity);
        if(!fate::npr::CalmWind(*wind))acceleration=Add(acceleration,*wind);
        const auto stepped=StepSpringTip60(link.state.value_or(SpringTipState{end,end}),head,rest,
            length,group.stiffness,group.drag,acceleration,group.tip_radius,spheres,bend_preference_degrees_);
        if (!stepped)
        {
            // Track unsatisfiable authored contacts explicitly and keep the
            // unsolved link on its animated pose instead of freezing old data.
            link.state.reset();
            ++reset_links_;
            continue;
        }
        link.state=stepped;
        const auto direction=Mul(Sub(stepped->current,head),1.F/length);
        const auto rotation=Between(rest,direction);
        const auto rotate=[&](std::uint32_t node) {
            auto& m=result_[node];
            for (std::size_t i=0;i<=8;i+=4) SetColumn(m,i,rotation.Apply(Column(m,i)));
            SetColumn(m,12,Add(head,rotation.Apply(Sub(Column(m,12),head))));
        };
        rotate(link.node);
        for (const auto node : link.descendants) rotate(node);
    }
    return true;
}
