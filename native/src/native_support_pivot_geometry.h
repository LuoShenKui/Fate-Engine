#pragma once

#include "native_support_contact_pivot.h"
#include "native_skinned_character.h"
#include <json.hpp>
#include <limits>
#include <stdexcept>

// The artist provides ankle-rest-local meters, never a Blender vertex index:
// GLB export may split or reorder vertices. Resolve to actual indexed,
// rigidly ankle-weighted vertices on the exact signed material/rig.
struct ReviewedSupportRigidMarker
{
    std::size_t primitive{};
    std::uint32_t vertex{};
};
inline bool ValidateReviewedSupportPivotGeometry(const SkinnedCharacter& rig,std::uint32_t ankle,
    const ReviewedSupportContactPivot& pivot,std::array<ReviewedSupportRigidMarker,3>* resolved=nullptr)
{
    if(!ValidReviewedSupportContactPivot(pivot)||ankle>=rig.bind_world.size()||
        ankle>=rig.node_names.size()||rig.node_names[ankle].empty()||
        std::ranges::count(rig.node_names,rig.node_names[ankle])!=1)return false;
    const auto material=std::ranges::find(rig.materials,pivot.sole_material,&CharacterMaterial::name);
    if(material==rig.materials.end()||material->alpha==CharacterMaterial::Alpha::Blend||
        std::ranges::count(rig.materials,pivot.sole_material,&CharacterMaterial::name)!=1)return false;
    const auto material_index=static_cast<std::uint32_t>(material-rig.materials.begin());
    const auto transform=[](const CharacterMatrix& m,SupportPoint p) {
        return SupportPoint{m[0]*p[0]+m[4]*p[1]+m[8]*p[2]+m[12],
            m[1]*p[0]+m[5]*p[1]+m[9]*p[2]+m[13],
            m[2]*p[0]+m[6]*p[1]+m[10]*p[2]+m[14]};
    };
    const auto distance=[](SupportPoint a,SupportPoint b) {
        return std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]);
    };
    std::array<SupportPoint,3> expected;
    for(unsigned i=0;i<3;++i)expected[i]=transform(rig.bind_world[ankle],pivot.landmarks[i]);
    const auto forward=[&](SupportPoint p){return (rig.faces_negative_z?-1.F:1.F)*p[2];};
    if(!(forward(expected[1])-forward(expected[0])>=.015F&&
        forward(expected[2])-forward(expected[1])>=.015F&&
        forward(expected[2])-forward(expected[0])>=.045F&&
        forward(expected[2])-forward(expected[0])<=.35F))return false;
    float lowest=std::numeric_limits<float>::infinity();
    std::array<bool,3> found{};
    std::array<ReviewedSupportRigidMarker,3> markers{};
    for(std::size_t primitive_index=0;primitive_index<rig.primitives.size();++primitive_index)
    {
        const auto& primitive=rig.primitives[primitive_index];
        if(primitive.material!=material_index)continue;
        if(primitive.skin>=rig.skins.size()||primitive.vertex_stream>=rig.vertex_streams.size())return false;
        const auto& palette=rig.skins[primitive.skin];const auto& vertices=rig.vertex_streams[primitive.vertex_stream];
        for(const auto index:primitive.indices)
        {
            if(index>=vertices.size())return false;
            const auto& v=vertices[index];
            float rigid=0.F;std::optional<SupportPoint> local;
            for(std::size_t i=0;i<v.joints.size();++i)
            {
                if(!std::isfinite(v.weights[i])||v.weights[i]<0.F||v.joints[i]>=palette.size())return false;
                if(v.weights[i]==0.F)continue;
                const auto& joint=palette[v.joints[i]];
                if(joint.node==ankle)
                {
                    rigid+=v.weights[i];
                    const auto point=transform(joint.inverse_bind,v.position);
                    if(local&&distance(*local,point)>.00001F)return false;
                    local=point;
                }
                else if(v.weights[i]>1e-6F){rigid=-1.F;break;}
            }
            if(!local||std::abs(rigid-1.F)>1e-5F)continue;
            const auto model=SkinPosition(v,palette,rig.bind_world);
            if(!model)return false;
            lowest=std::min(lowest,(*model)[1]);
            for(unsigned i=0;i<3;++i)
                if(!found[i]&&distance(*local,pivot.landmarks[i])<=.0005F&&distance(*model,expected[i])<=.0005F)
                {
                    found[i]=true;markers[i]={primitive_index,index};
                }
        }
    }
    // Reject material lookalikes, arbitrary local points, and high ankle
    // vertices. The accepted point is a rigid sole landmark within 0.5mm.
    if(!std::isfinite(lowest)||!std::ranges::all_of(found,[](bool v){return v;}))return false;
    if(!std::ranges::all_of(expected,[&](SupportPoint p){return p[1]>=lowest-.0005F&&p[1]<=lowest+.025F;}))return false;
    if(resolved)*resolved=markers;
    return true;
}

inline ReviewedSupportContactPivot ParseReviewedSupportPivot(const nlohmann::json& value,
    const SkinnedCharacter& rig,std::uint32_t ankle,std::string_view expected_move_sha256)
{
    if(!value.is_object()||value.size()!=6||!value.contains("version")||!value.at("version").is_number_integer()||
        value.at("version")!=1||!value.contains("sole_material")||!value.at("sole_material").is_string()||
        !value.contains("heel_flat_toe_local_m")||!value.contains("stance_keys")||!value.contains("coordinate_space")||
        value.at("coordinate_space")!="ankle_rest_local_m"||!value.contains("move_sha256")||
        !value.at("move_sha256").is_string()||value.at("move_sha256").get<std::string>()!=expected_move_sha256)
        throw std::runtime_error("Unsupported reviewed WalkSupport contact_pivot v1 contract.");
    ReviewedSupportContactPivot pivot;
    pivot.sole_material=value.at("sole_material").get<std::string>();
    pivot.move_sha256=value.at("move_sha256").get<std::string>();
    const auto& landmarks=value.at("heel_flat_toe_local_m");
    if(!landmarks.is_object()||landmarks.size()!=3)
        throw std::runtime_error("Reviewed pivot expects named heel, flat and toe.");
    constexpr std::array names{"heel","flat","toe"};
    for(unsigned i=0;i<3;++i)
    {
        const auto& row=landmarks.at(names[i]);
        if(!row.is_array()||row.size()!=3||!std::ranges::all_of(row,[](const auto& v){return v.is_number();}))
            throw std::runtime_error("Reviewed pivot landmark must be numeric ankle-local XYZ.");
        pivot.landmarks[i]=row.get<SupportPoint>();
    }
    const auto& keys=value.at("stance_keys");
    if(!keys.is_array()||keys.size()<3||keys.size()>32)
        throw std::runtime_error("Reviewed pivot expects 3–32 stance progress/blend keys.");
    for(const auto& key:keys)
    {
        if(!key.is_array()||key.size()!=2||!std::ranges::all_of(key,[](const auto& v){return v.is_number();}))
            throw std::runtime_error("Reviewed pivot key expects numeric [stance progress, heel-flat-toe blend].");
        pivot.keys.push_back(key.get<std::array<float,2>>());
    }
    if(!ValidateReviewedSupportPivotGeometry(rig,ankle,pivot))
        throw std::runtime_error("Reviewed pivot does not match distinct rigid, ordered landmarks on the signed sole material.");
    return pivot;
}

inline nlohmann::ordered_json SerializeReviewedSupportPivot(const ReviewedSupportContactPivot& pivot)
{
    return {{"version",pivot.version},{"coordinate_space","ankle_rest_local_m"},{"sole_material",pivot.sole_material},{"move_sha256",pivot.move_sha256},
        {"heel_flat_toe_local_m",{{"heel",pivot.landmarks[0]},{"flat",pivot.landmarks[1]},{"toe",pivot.landmarks[2]}}},
        {"stance_keys",pivot.keys}};
}
