#pragma once
#include "native_garment_contacts.h"
#include "native_authored_patch_data.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <span>
#include <set>
#include <map>
#include <vector>

namespace fate::npr {
// Explicit DCC correspondence, independent of a circular skirt or nearest
// triangle search. A shared patch defines a surface position and two local
// parametric derivatives. Each original garment vertex supplies its patch
// and UV in that patch. Fine-mesh detail is retained as a local residual.
class AuthoredPatchProxy
{
public:
    using V=ContactVec3;
    using Patch=AuthoredClothPatch;
    using Coordinate=AuthoredClothCoordinate;
    struct Binding {Coordinate coordinate;V residual;};
    std::vector<V> rest;
    std::vector<Patch> patches;
    std::vector<Binding> bindings;
    static std::optional<AuthoredPatchProxy> Build(std::span<const V> source,
        std::span<const std::uint32_t> source_indices,std::span<const V> cage,
        std::span<const std::uint32_t> cage_triangles,std::span<const Patch> patches,std::span<const Coordinate> coordinates,float max_distance)
    {
        if(cage.size()<4||cage.size()>1024||cage_triangles.empty()||cage_triangles.size()%3||cage_triangles.size()>6144||
           patches.empty()||patches.size()>2048||
           source_indices.empty()||source_indices.size()%3||coordinates.empty()||coordinates.size()>16000||
           !(max_distance>=.005F&&max_distance<=.3F))return {};
        AuthoredPatchProxy out;out.rest.assign(cage.begin(),cage.end());out.patches.assign(patches.begin(),patches.end());
        if(!std::ranges::all_of(cage,Finite))return {};
        std::set<std::array<std::uint32_t,3>> faces;
        std::vector<std::set<std::uint32_t>> adjacent(cage.size());
        const auto sorted_face=[](std::array<std::uint32_t,3> face){std::ranges::sort(face);return face;};
        for(std::size_t i=0;i<cage_triangles.size();i+=3)
        {
            const std::array ids{cage_triangles[i],cage_triangles[i+1],cage_triangles[i+2]};
            if(std::ranges::any_of(ids,[&](auto id){return id>=cage.size();}))return {};
            const auto key=sorted_face(ids);if(key[0]==key[1]||key[1]==key[2])return {};
            if(!faces.insert(key).second)return {};
            for(unsigned k=0;k<3;++k){const auto a=ids[k],b=ids[(k+1)%3];adjacent[a].insert(b);adjacent[b].insert(a);}
        }
        for(const auto& p:patches)
        {
            const unsigned n=p.quad?4:3;
            auto indices=p.corners;
            std::sort(indices.begin(),indices.begin()+n);
            if(std::adjacent_find(indices.begin(),indices.begin()+n)!=indices.begin()+n)return {};
            for(unsigned i=0;i<n;++i){
                if(p.corners[i]>=cage.size())return {};
                for(const auto& pair:{p.tangent[i],p.vertical[i]})
                {
                    if(pair[0]>=cage.size()||pair[1]>=cage.size()||pair[0]==pair[1])return {};
                    for(auto end:pair)if(end!=p.corners[i]&&!adjacent[p.corners[i]].contains(end))return {};
                }
            }
            const auto a=p.corners[0],b=p.corners[1],c=p.corners[2],d=p.corners[3];
            const auto face=[&](std::uint32_t x,std::uint32_t y,std::uint32_t z){return faces.contains(sorted_face({x,y,z}));};
            if(p.quad?!(face(a,b,c)&&face(b,c,d))&&!(face(a,b,d)&&face(a,c,d)):!face(a,b,c))return {};
            // Verify corners and center are nondegenerate in bind space.
            if(!Frame(cage,p,0.F,0.F)||!Frame(cage,p,1.F,0.F)||
               !Frame(cage,p,0.F,1.F)||(p.quad&&!Frame(cage,p,1.F,1.F))||
               !Frame(cage,p,p.quad?.5F:1.F/3.F,p.quad?.5F:1.F/3.F))return {};
        }
        std::vector<std::uint32_t> ids(source_indices.begin(),source_indices.end());
        std::ranges::sort(ids);ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
        if(ids.size()!=coordinates.size())return {};
        auto sorted=std::vector<Coordinate>(coordinates.begin(),coordinates.end());
        std::ranges::sort(sorted,{},&Coordinate::source);
        std::map<V,Coordinate> seams;
        for(std::size_t i=0;i<ids.size();++i)
        {
            const auto& c=sorted[i];
            if(c.source!=ids[i]||c.source>=source.size()||c.patch>=patches.size()||!Finite(source[c.source])||
               !std::isfinite(c.u)||!std::isfinite(c.v)||c.u<0.F||c.v<0.F||c.u>1.F||c.v>1.F||
               (!patches[c.patch].quad&&c.u+c.v>1.F))return {};
            const auto seam=source[c.source];
            auto [it,fresh]=seams.try_emplace(seam,c);
            if(!fresh&&(it->second.patch!=c.patch||it->second.u!=c.u||it->second.v!=c.v))return {};
            const auto f=Frame(cage,patches[c.patch],c.u,c.v);if(!f)return {};
            const auto delta=Sub(source[c.source],(*f)[0]);
            if(std::hypot(delta[0],delta[1],delta[2])>max_distance)return {};
            Binding b{c,{}};for(unsigned k=0;k<3;++k)b.residual[k]=Dot(delta,(*f)[k+1]);
            out.bindings.push_back(b);
        }
        return out;
    }
    bool Map(std::span<const V> cage,std::span<V> rendered)const
    {
        if(cage.size()!=rest.size()||!std::ranges::all_of(cage,Finite))return false;
        std::vector<std::pair<std::uint32_t,V>> pending;pending.reserve(bindings.size());
        for(const auto& b:bindings){
            const auto& c=b.coordinate;if(c.source>=rendered.size()||c.patch>=patches.size())return false;
            const auto f=Frame(cage,patches[c.patch],c.u,c.v);if(!f)return false;
            auto value=(*f)[0];for(unsigned k=0;k<3;++k)for(unsigned j=0;j<3;++j)
                value[j]+=b.residual[k]*(*f)[k+1][j];
            if(!Finite(value))return false;
            pending.emplace_back(c.source,value);
        }
        for(const auto& [id,value]:pending)rendered[id]=value;
        return true;
    }
private:
    static bool Finite(const V& v){return std::ranges::all_of(v,[](float a){return std::isfinite(a)&&std::abs(a)<10000.F;});}
    static V Sub(const V&a,const V&b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
    static V Cross(const V&a,const V&b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
    static float Dot(const V&a,const V&b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
    static std::optional<V> Unit(V a){const auto n=std::hypot(a[0],a[1],a[2]);if(!std::isfinite(n)||n<1e-7F)return {};for(auto& x:a)x/=n;return a;}
    static V Mix(const V&a,const V&b,float u){return {std::lerp(a[0],b[0],u),std::lerp(a[1],b[1],u),std::lerp(a[2],b[2],u)};}
    static std::optional<std::array<V,4>> Frame(std::span<const V> cage,const Patch& p,float u,float v)
    {
        // A quad uses bilinear interpolation. A triangle uses barycentric
        // interpolation (corner 0 weight 1-u-v, corner 1 u, corner 2 v).
        const auto blend=[&](auto fun){
            const auto a=fun(0),b=fun(1),c=fun(2);
            if(p.quad)return Mix(Mix(a,b,u),Mix(c,fun(3),u),v);
            V out{};for(unsigned k=0;k<3;++k)out[k]=a[k]*(1.F-u-v)+b[k]*u+c[k]*v;return out;
        };
        const auto origin=blend([&](unsigned i){return cage[p.corners[i]];});
        const auto t=Unit(blend([&](unsigned i){return Sub(cage[p.tangent[i][0]],cage[p.tangent[i][1]]);}));
        if(!t)return {};
        const auto n=Unit(Cross(*t,blend([&](unsigned i){return Sub(cage[p.vertical[i][0]],cage[p.vertical[i][1]]);})));
        if(!n)return {};
        return std::array{origin,*t,Cross(*n,*t),*n};
    }
};
}
