#pragma once
#include "native_skinned_character.h"
#include <bx/math.h>
#include <cmath>

// The cofactor basis depends on a skin joint and pose, not a vertex.
// Retain the original operation order (including weight/determinant) so
// only repeated matrix preparation is removed. Invalid unused joints do
// not reject a skin; a nonzero influence on one still rejects the vertex.
struct CharacterJointNormalBasis
{
    bx::Vec3 cx{0,0,0},cy{0,0,0},cz{0,0,0};
    float determinant{};
    bool valid{};
};
inline std::vector<CharacterJointNormalBasis> BuildCharacterNormalPalette(
    std::span<const SkinJoint> skin,std::span<const CharacterMatrix> world)
{
    std::vector<CharacterJointNormalBasis> result(skin.size());
    for(std::size_t i=0;i<skin.size();++i)
    {
        auto& b=result[i];const auto& joint=skin[i];
        if(joint.node>=world.size())continue;
        float matrix[16];
        bx::mtxMul(matrix,joint.inverse_bind.data(),world[joint.node].data());
        const bx::Vec3 x{matrix[0],matrix[1],matrix[2]},y{matrix[4],matrix[5],matrix[6]},z{matrix[8],matrix[9],matrix[10]};
        b.cx=bx::cross(y,z);b.cy=bx::cross(z,x);b.cz=bx::cross(x,y);
        b.determinant=bx::dot(x,b.cx);
        b.valid=std::isfinite(b.determinant)&&std::abs(b.determinant)>=1.0e-10F;
    }
    return result;
}
inline bool SkinCharacterNormal(const SkinVertex& v,std::span<const CharacterJointNormalBasis> palette,
    std::array<float,3>& out)
{
    bx::Vec3 normal{0,0,0};
    if(!v.normal)return false;
    for(std::size_t i=0;i<4;++i)
    {
        if(v.weights[i]==0)continue;
        if(v.joints[i]>=palette.size())return false;
        const auto& b=palette[v.joints[i]];
        if(!b.valid)return false;
        const auto n=*v.normal;
        auto value=bx::add(bx::add(bx::mul(b.cx,n[0]),bx::mul(b.cy,n[1])),bx::mul(b.cz,n[2]));
        normal=bx::add(normal,bx::mul(value,v.weights[i]/b.determinant));
    }
    const auto length=bx::dot(normal,normal);
    if(!std::isfinite(length)||length<1.0e-10F)return false;
    normal=bx::normalize(normal);
    out={normal.x,normal.y,normal.z};return true;
}
