#pragma once
#include "native_garment_contacts.h"
#include <algorithm>
#include <cmath>

namespace fate::npr {
// Conservative visible body collision surface from the signed source UV
// alpha. Subdivide only mixed-mask faces; pose by barycentric skin sampling.
// This is used for Jolt mesh collisions before the exact garment/body gate.
class ClothBodyMesh
{
public:
    struct Sample {std::array<std::uint32_t,3> source;ContactVec3 bary;};
    std::vector<Sample> vertices;
    static std::optional<ClothBodyMesh> Build(std::span<const std::uint32_t> body,
        std::span<const ContactUv> uv,const GarmentContactMask& mask)
    {
        if(body.empty()||body.size()%3||!mask.width||!mask.height||mask.alpha.size()!=std::size_t(mask.width)*mask.height)return std::nullopt;
        ClothBodyMesh out;
        auto mid=[](const ContactVec3& a,const ContactVec3& b){return ContactVec3{.5F*(a[0]+b[0]),.5F*(a[1]+b[1]),.5F*(a[2]+b[2])};};
        for(std::size_t i=0;i<body.size();i+=3)
        {
            const std::array<std::uint32_t,3> src{body[i],body[i+1],body[i+2]};
            if(std::ranges::any_of(src,[&](auto id){return id>=uv.size()||!std::isfinite(uv[id][0])||!std::isfinite(uv[id][1]);}))return std::nullopt;
            const auto visible=[&](const ContactVec3& bary) {
                ContactUv t{};for(unsigned j=0;j<3;++j)for(unsigned a=0;a<2;++a)t[a]+=uv[src[j]][a]*bary[j];
                const auto texel=[](float u,unsigned n){return static_cast<unsigned>(std::lround((u-std::floor(u))*float(n-1)));};
                return mask.alpha[std::size_t(texel(t[1],mask.height))*mask.width+texel(t[0],mask.width)]>=mask.cutoff;
            };
            auto visit=[&](auto&& self,const ContactVec3& a,const ContactVec3& b,const ContactVec3& c,unsigned depth)->void
            {
                const auto ab=mid(a,b),bc=mid(b,c),ca=mid(c,a);
                const ContactVec3 center{(a[0]+b[0]+c[0])/3.F,(a[1]+b[1]+c[1])/3.F,(a[2]+b[2]+c[2])/3.F};
                const unsigned count=unsigned(visible(a))+unsigned(visible(b))+unsigned(visible(c))+unsigned(visible(ab))+unsigned(visible(bc))+unsigned(visible(ca))+unsigned(visible(center));
                if(!count)return;
                if(count==7||depth==2)
                {out.vertices.push_back({src,a});out.vertices.push_back({src,b});out.vertices.push_back({src,c});return;}
                self(self,a,ab,ca,depth+1);self(self,ab,b,bc,depth+1);self(self,ca,bc,c,depth+1);self(self,ab,bc,ca,depth+1);
            };
            visit(visit,{1,0,0},{0,1,0},{0,0,1},0);
            if(out.vertices.size()>48000)return std::nullopt;
        }
        if(out.vertices.empty())return std::nullopt;return out;
    }
    std::optional<std::vector<ContactVec3>> Pose(std::span<const ContactVec3> source)const
    {
        std::vector<ContactVec3> out;out.reserve(vertices.size());
        for(const auto& v:vertices)
        {
            ContactVec3 p{};for(unsigned i=0;i<3;++i)
            {
                if(v.source[i]>=source.size())return std::nullopt;
                for(unsigned a=0;a<3;++a)p[a]+=source[v.source[i]][a]*v.bary[i];
            }
            if(!std::ranges::all_of(p,[](float x){return std::isfinite(x);}))return std::nullopt;out.push_back(p);
        }
        return out;
    }
};
}
