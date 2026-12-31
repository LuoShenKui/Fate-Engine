#include "native_asset_readiness.h"
#include "native_skinned_character.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <string_view>

namespace {
std::optional<std::uint32_t> Unique(const SkinnedCharacter& a,std::string_view name)
{
    const auto n=std::ranges::find(a.node_names,name);
    if(n==a.node_names.end()||std::ranges::count(a.node_names,name)!=1)return std::nullopt;
    return static_cast<std::uint32_t>(n-a.node_names.begin());
}
bool Descends(const SkinnedCharacter& a,std::uint32_t node,std::uint32_t head)
{
    if(node==head)return false;
    for(std::size_t i=0;i<a.node_names.size();++i)
    {
        if(node>=a.node_parents.size()||!a.node_parents[node])return false;
        node=*a.node_parents[node];
        if(node==head)return true;
    }
    return false;
}
std::optional<std::uint32_t> RigidOwner(const SkinnedCharacter& a,std::uint32_t node,NativeEyeRoleReadiness& out)
{
    const SkinnedPrimitive* role=nullptr;
    for(const auto& p:a.primitives)if(p.node==node)
    {
        if(role)return std::nullopt; // Original role contract expects one primitive.
        role=&p;
    }
    if(!role||role->skin>=a.skins.size()||role->vertex_stream>=a.vertex_streams.size()||role->indices.empty())return std::nullopt;
    const auto& skin=a.skins[role->skin];const auto& stream=a.vertex_streams[role->vertex_stream];
    const std::set<std::uint32_t> indices(role->indices.begin(),role->indices.end());
    out.referenced_vertices=static_cast<unsigned>(indices.size());
    std::optional<std::uint32_t> owner;
    for(const auto i:indices)
    {
        if(i>=stream.size())return std::nullopt;
        const auto& v=stream[i];
        std::optional<std::uint32_t> vertex_owner;
        float sum=0.F;
        for(unsigned k=0;k<4;++k)
        {
            const float w=v.weights[k];
            if(!std::isfinite(w)||w<0.F||w>1.F)return std::nullopt;
            sum+=w;
            if(w==0.F)continue;
            if(v.joints[k]>=skin.size()||skin[v.joints[k]].node>=a.node_names.size()||vertex_owner)return std::nullopt;
            vertex_owner=skin[v.joints[k]].node;
        }
        if(!vertex_owner||std::abs(sum-1.F)>1e-6F||(owner&&owner!=vertex_owner))return std::nullopt;
        owner=vertex_owner;
    }
    if(owner)
    {
        const auto& name=a.node_names[*owner];
        if(name.empty()||!Unique(a,name))return std::nullopt;
        out.rigid_owner=name;
    }
    return owner;
}
}
NativeCharacterGeometryReadiness InspectCharacterGeometryReadiness(const SkinnedCharacter& a)
{
    NativeCharacterGeometryReadiness out;
    std::set<std::uint32_t> joints;
    for(const auto& skin:a.skins)for(const auto& j:skin)if(j.node<a.node_names.size())joints.insert(j.node);
    out.joint_nodes=static_cast<unsigned>(joints.size());
    const auto head=Unique(a,"Fate_Head"),left=Unique(a,"Fate_Eye_Surface_L"),right=Unique(a,"Fate_Eye_Surface_R");
    // Known original semantic mesh role names are only the first prerequisite.
    // Generic/imported role names or a guessed eye joint name alone are unknown.
    if(!head||!left||!right||!joints.contains(*head)||joints.contains(*left)||joints.contains(*right))return out;
    const auto l=RigidOwner(a,*left,out.eyes[0]),r=RigidOwner(a,*right,out.eyes[1]);
    out.eye_ownership=NativeEyeOwnership::MixedOrUnverified;
    if(l&&r)
    {
        if(*l==*head&&*r==*head)out.eye_ownership=NativeEyeOwnership::RigidHeadOnly;
        else if(*l!=*r&&Descends(a,*l,*head)&&Descends(a,*r,*head))
            out.eye_ownership=NativeEyeOwnership::DistinctRigidHeadDescendants;
    }
    return out;
}
NativeVerifiedCharacterMaterialReadiness InspectVerifiedCharacterMaterialReadiness(const SkinnedCharacter& a)
{
    NativeVerifiedCharacterMaterialReadiness out;
    std::set<std::uint32_t> used;
    for(const auto& p:a.primitives)if(p.material&&*p.material<a.materials.size()&&!p.indices.empty())used.insert(*p.material);
    for(const auto i:used)
    {
        const auto& m=a.materials[i];
        if(m.face_field)++out.used_face_fields;
        if(m.face_layer==FaceLayerRole::BangsOccluder)++out.used_bangs_occluders;
        if(m.face_layer==FaceLayerRole::RevealLine)++out.used_reveal_lines;
        if(m.semantic=="Eye")
            out.eyes.push_back({m.name,m.alpha==CharacterMaterial::Alpha::Blend&&m.base_texture&&*m.base_texture<a.textures.size(),
                CanUseCharacterFaceLayerRole(m,FaceLayerRole::RevealLine)&&m.base_texture&&*m.base_texture<a.textures.size()});
    }
    return out;
}
