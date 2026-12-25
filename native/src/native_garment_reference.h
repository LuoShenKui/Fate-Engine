#pragma once
#include "native_garment_contacts.h"
#include <cmath>
#include <span>
#include <vector>

// The cloth's animated guide is a rigid pelvis-relative rest surface, not
// the already stretched spring-bone skirt. Driving a real cloth solver
// toward that old deformed surface fights inextensible edge constraints.
inline bool MakePelvisGarmentReference(
    std::span<const fate::npr::ContactVec3> rest,std::span<const std::uint32_t> garment_indices,
    const std::array<float,16>& bind,const std::array<float,16>& posed,
    const fate::npr::ContactVec3& root_offset,std::span<fate::npr::ContactVec3> output)
{
    using V=fate::npr::ContactVec3;
    if(rest.size()!=output.size()||garment_indices.empty())return false;
    auto dot=[](const V& a,const V& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
    auto basis=[&](const std::array<float,16>& m)->std::optional<std::array<V,3>> {
        std::array<V,3> axes{};
        for(unsigned x=0;x<3;++x)
        {
            auto& v=axes[x];v={m[x*4],m[x*4+1],m[x*4+2]};
            const auto len=std::hypot(v[0],v[1],v[2]);if(!std::isfinite(len)||len<1e-6F)return std::nullopt;
            for(auto& c:v)c/=len;
        }
        if(std::abs(dot(axes[0],axes[1]))>1e-3F||std::abs(dot(axes[0],axes[2]))>1e-3F||std::abs(dot(axes[1],axes[2]))>1e-3F)return std::nullopt;
        return axes;
    };
    const auto b=basis(bind),p=basis(posed);if(!b||!p)return false;
    std::vector<bool> seen(rest.size());
    for(auto id:garment_indices)
    {
        if(id>=rest.size())return false;if(seen[id])continue;seen[id]=true;
        const V relative{rest[id][0]-bind[12],rest[id][1]-bind[13],rest[id][2]-bind[14]};
        const V local{dot(relative,(*b)[0]),dot(relative,(*b)[1]),dot(relative,(*b)[2])};
        V result{};
        for(unsigned c=0;c<3;++c)
        {
            result[c]=posed[12+c]+root_offset[c]+(*p)[0][c]*local[0]+(*p)[1][c]*local[1]+(*p)[2][c]*local[2];
            if(!std::isfinite(result[c]))return false;
        }
        output[id]=result;
    }
    return true;
}
