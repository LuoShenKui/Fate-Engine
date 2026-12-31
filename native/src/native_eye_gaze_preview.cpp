#include "native_eye_gaze_preview.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>

namespace {
using V=std::array<float,3>;
constexpr float rad=std::numbers::pi_v<float>/180.F;
float Dot(V a,V b){float n=0.F;for(unsigned i=0;i<3;++i)n+=a[i]*b[i];return n;}
V Scale(V a,float w){for(auto& x:a)x*=w;return a;}
V Add(V a,V b){for(unsigned i=0;i<3;++i)a[i]+=b[i];return a;}
V Cross(V a,V b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
bool Finite(V a){return std::ranges::all_of(a,[](float x){return std::isfinite(x);});}
std::optional<V> Unit(V v){if(!Finite(v))return {};const auto n=std::sqrt(Dot(v,v));if(!std::isfinite(n)||n<1e-6F)return {};return Scale(v,1.F/n);}
V Column(const CharacterMatrix& m,unsigned c){return {m[4*c],m[4*c+1],m[4*c+2]};}
V Direction(const CharacterMatrix& m,V a){return Add(Add(Scale(Column(m,0),a[0]),Scale(Column(m,1),a[1])),Scale(Column(m,2),a[2]));}
bool ProperRigid(const CharacterMatrix& m)
{
    if(!std::ranges::all_of(m,[](float f){return std::isfinite(f);})||
        std::abs(m[3])>1e-6F||std::abs(m[7])>1e-6F||std::abs(m[11])>1e-6F||std::abs(m[15]-1.F)>1e-6F)return false;
    const auto x=Column(m,0),y=Column(m,1),z=Column(m,2);
    // Allow ordinary floating-point Ozz roundoff, not scale/shear/reflection.
    return std::abs(Dot(x,x)-1.F)<=1e-3F&&std::abs(Dot(y,y)-1.F)<=1e-3F&&std::abs(Dot(z,z)-1.F)<=1e-3F&&
        std::abs(Dot(x,y))<=1e-3F&&std::abs(Dot(x,z))<=1e-3F&&std::abs(Dot(y,z))<=1e-3F&&
        std::abs(Dot(Cross(x,y),z)-1.F)<=1e-3F;
}
std::optional<std::uint32_t> Node(const SkinnedCharacter& a,const std::string& name)
{
    const auto n=std::ranges::find(a.node_names,name);
    if(name.empty()||n==a.node_names.end()||std::ranges::count(a.node_names,name)!=1)return {};
    return static_cast<std::uint32_t>(n-a.node_names.begin());
}
bool Descends(const SkinnedCharacter& a,std::uint32_t node,std::uint32_t head)
{
    for(std::size_t i=0;i<a.node_names.size();++i){
        if(node>=a.node_parents.size()||!a.node_parents[node])return false;
        node=*a.node_parents[node];if(node==head)return true;
    }
    return false;
}
// Match actual CPU skin consumption for every indexed vertex, including zero
// weight palette slots. Finite nonrigid unrelated nodes are permitted; only
// explicit head/eyes need proper rigid pose bases.
bool ValidateIndexedSkin(const SkinnedCharacter& a,std::span<const CharacterMatrix> pose)
{
    for(const auto& p:a.primitives)
    {
        if(p.skin>=a.skins.size()||p.vertex_stream>=a.vertex_streams.size()||p.indices.empty())return false;
        const auto& palette=a.skins[p.skin];const auto& stream=a.vertex_streams[p.vertex_stream];
        for(const auto i:p.indices)
        {
            if(i>=stream.size())return false;
            const auto& v=stream[i];
            for(unsigned k=0;k<4;++k)
            {
                if(v.joints[k]>=palette.size())return false;
                const auto& joint=palette[v.joints[k]];
                if(joint.node>=pose.size()||
                    !std::ranges::all_of(joint.inverse_bind,[](float x){return std::isfinite(x);}))return false;
            }
            // Covers finite-input overflow and exact actual SkinPosition
            // semantics (all four slots), both before and after eye rotation.
            if(!SkinPosition(v,palette,pose))return false;
        }
    }
    return true;
}
bool ValidateRoleOwnership(const SkinnedCharacter& a,std::uint32_t joint,std::uint32_t role)
{
    unsigned roles=0;
    for(const auto& p:a.primitives)
    {
        if(p.skin>=a.skins.size()||p.vertex_stream>=a.vertex_streams.size()||p.indices.empty())return false;
        const auto& palette=a.skins[p.skin];const auto& stream=a.vertex_streams[p.vertex_stream];
        if(p.node==role)++roles;
        // Use actual indexed vertices; a named but unweighted dummy joint
        // or hidden lid/face/garment dependency cannot pass.
        for(auto i:p.indices)
        {
            if(i>=stream.size())return false;
            const auto& v=stream[i];unsigned positive=0,owned=0;float sum=0.F;
            for(unsigned k=0;k<4;++k)
            {
                const float w=v.weights[k];if(!std::isfinite(w)||w<0.F||w>1.F)return false;sum+=w;
                if(v.joints[k]>=palette.size()||palette[v.joints[k]].node>=a.node_names.size())return false;
                if(w==0.F)continue;
                ++positive;if(palette[v.joints[k]].node==joint)++owned;
            }
            if(std::abs(sum-1.F)>1e-6F||!positive)return false;
            if(p.node==role?positive!=1||owned!=1:owned!=0)return false;
        }
    }
    return roles==1;
}
}
std::optional<NativeEyeGazePreviewSample> PreviewExplicitEyeGaze(const SkinnedCharacter& a,
    std::span<const CharacterMatrix> pose,const NativeEyeGazePreviewContract& authored,
    std::optional<V> target,std::string& error)
{
    auto fail=[&](const char* why)->std::optional<NativeEyeGazePreviewSample>{error=why;return {};};
    if(pose.size()!=a.node_names.size()||pose.size()!=a.node_parents.size()||pose.empty())return fail("Pose does not match explicit rig.");
    NativeEyeGazePreviewSample out;out.pose.assign(pose.begin(),pose.end());
    // Disabled/absent opt-in is exact, never mutates or re-evaluates parent/face.
    if(!target){error.clear();return out;}
    if(!Finite(*target))return fail("Target must be finite model space.");
    if(!std::ranges::all_of(pose,[](const auto& m){return std::ranges::all_of(m,[](float x){return std::isfinite(x);});})||
        !ValidateIndexedSkin(a,pose))return fail("Active preview requires finite pose and valid actual indexed skin.");
    const auto head=Node(a,authored.head);
    if(!head||!ProperRigid(pose[*head]))return fail("Missing unique rigid head.");
    std::array<std::uint32_t,2> joints{},roles{};
    for(unsigned side=0;side<2;++side)
    {
        const auto& eye=authored.eyes[side];const auto j=Node(a,eye.joint),r=Node(a,eye.surface_node);
        if(!j||!r||*j==*head||*j==*r||*r==*head||!Descends(a,*j,*head)||
            std::ranges::any_of(a.node_parents,[&](const auto& p){return p&&*p==*j;})||
            !ProperRigid(pose[*j])||!ValidateRoleOwnership(a,*j,*r))
            return fail("Eye requires an explicit exclusive rigid leaf joint/surface under head.");
        joints[side]=*j;roles[side]=*r;
        if(!Finite(eye.local_forward)||!Finite(eye.local_up)||std::abs(Dot(eye.local_forward,eye.local_forward)-1.F)>1e-5F||
            std::abs(Dot(eye.local_up,eye.local_up)-1.F)>1e-5F||std::abs(Dot(eye.local_forward,eye.local_up))>1e-5F||
            !std::isfinite(eye.max_yaw_degrees)||eye.max_yaw_degrees<=0.F||eye.max_yaw_degrees>35.F||
            !std::isfinite(eye.max_pitch_degrees)||eye.max_pitch_degrees<=0.F||eye.max_pitch_degrees>25.F)
            return fail("Explicit orthonormal eye axes and bounded artist angle limits required.");
    }
    if(joints[0]==joints[1]||roles[0]==roles[1]||joints[0]==roles[1]||joints[1]==roles[0])
        return fail("Distinct eye joints and owned surfaces required.");
    for(unsigned side=0;side<2;++side)
    {
        const auto j=joints[side];const auto& eye=authored.eyes[side];const auto& original=pose[j];
        const auto f=Unit(Direction(original,eye.local_forward));
        const auto u0=Unit(Direction(original,eye.local_up));
        if(!f||!u0)return fail("Invalid evaluated eye basis.");
        const auto r=Unit(Cross(*u0,*f));if(!r)return fail("Invalid evaluated eye basis.");
        const auto u=Cross(*f,*r);
        const auto delta=Add(*target,Scale(Column(original,3),-1.F));
        if(Dot(delta,delta)<1e-6F)return fail("Target too close to eye pivot.");
        const auto toward=Unit(delta);if(!toward||Dot(*toward,*f)<=0.F)return fail("Target outside forward eye hemisphere.");
        const auto x=Dot(*toward,*r),y=Dot(*toward,u),z=Dot(*toward,*f);
        const auto yaw=std::clamp(std::atan2(x,z),-eye.max_yaw_degrees*rad,eye.max_yaw_degrees*rad);
        const auto pitch=std::clamp(std::atan2(y,std::hypot(x,z)),-eye.max_pitch_degrees*rad,eye.max_pitch_degrees*rad);
        out.yaw_pitch_degrees[side]={yaw/rad,pitch/rad};
        if(yaw==0.F&&pitch==0.F)continue;
        // Rotate the evaluated eye basis, preserving translation and all
        // other model-space matrices exactly (leaf ownership was verified).
        const auto r1=Add(Scale(*r,std::cos(yaw)),Scale(*f,-std::sin(yaw)));
        const auto f1=Add(Add(Scale(*r,std::sin(yaw)*std::cos(pitch)),Scale(*f,std::cos(yaw)*std::cos(pitch))),Scale(u,std::sin(pitch)));
        const auto u1=Cross(f1,r1);
        for(unsigned c=0;c<3;++c)
        {
            const auto col=Column(original,c);
            const auto moved=Add(Add(Scale(r1,Dot(col,*r)),Scale(u1,Dot(col,u))),Scale(f1,Dot(col,*f)));
            for(unsigned k=0;k<3;++k)out.pose[j][4*c+k]=moved[k];
        }
        if(!ProperRigid(out.pose[j]))return fail("Preview rotation did not preserve rigid basis.");
    }
    if(!ValidateIndexedSkin(a,out.pose))return fail("Preview produced invalid actual indexed skin.");
    error.clear();return out;
}
