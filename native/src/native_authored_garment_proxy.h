#pragma once
#include "native_garment_contacts.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <vector>

namespace fate::npr {
// An explicitly authored, welded triangle cage for arbitrary cloth surfaces.
// The higher-resolution render mesh keeps its authored UVs and detailed local
// residual. Unlike the automatic closed skirt proxy, no axis/ring assumption.
class AuthoredGarmentProxy
{
public:
    using V=ContactVec3;
    struct Weight {std::uint32_t particle;float weight;V offset;};
    struct Binding { std::uint32_t source,face; std::array<float,3> barycentric; V residual;
        std::vector<Weight> weights; };
    std::vector<V> rest;
    std::vector<std::uint32_t> triangles;
    std::vector<Binding> bindings;
    static std::optional<AuthoredGarmentProxy> Build(std::span<const V> source,
        std::span<const std::uint32_t> source_indices,std::span<const V> cage,
        std::span<const std::uint32_t> faces,float max_distance=.12F)
    {
        if(source.empty()||source_indices.empty()||source_indices.size()%3||
           cage.size()<4||cage.size()>1024||faces.size()<6||faces.size()%3||faces.size()>6144||
           !(max_distance>=.005F&&max_distance<=.3F))return {};
        AuthoredGarmentProxy p;
        p.rest.assign(cage.begin(),cage.end());p.triangles.assign(faces.begin(),faces.end());
        std::set<std::array<long long,3>> welded;
        for(const auto& v:cage)
        {
            if(!Finite(v))return {};
            std::array<long long,3> key{};
            for(unsigned i=0;i<3;++i)key[i]=std::llround(v[i]*100000.);
            if(!welded.insert(key).second)return {}; // author must weld the simulation topology
        }
        std::vector<bool> used(cage.size());
        std::set<std::array<std::uint32_t,3>> unique;
        std::map<std::array<std::uint32_t,2>,int> edge_orientation;
        for(std::size_t i=0;i<faces.size();i+=3)
        {
            std::array ids{faces[i],faces[i+1],faces[i+2]};
            if(std::ranges::any_of(ids,[&](auto v){return v>=cage.size();}))return {};
            auto key=ids;std::ranges::sort(key);
            if(key[0]==key[1]||key[1]==key[2]||!unique.insert(key).second||
               !Axes(cage[ids[0]],cage[ids[1]],cage[ids[2]]))return {};
            for(unsigned e=0;e<3;++e)
            {
                const auto a=ids[e],b=ids[(e+1)%3];
                used[a]=true;
                const std::array k{std::min(a,b),std::max(a,b)};
                const int sign=a<b?1:-1;
                auto [it,fresh]=edge_orientation.try_emplace(k,sign);
                if(!fresh)
                {
                    if(it->second==0||it->second==sign)return {}; // non-manifold or mismatched winding
                    it->second=0;
                }
            }
        }
        if(!std::ranges::all_of(used,[](bool v){return v;})||!p.BuildFrames())return {};
        // Set the compact deformation support from the actual cage edge
        // spacing, not a fixed scale tuned to one garment. Keep separate
        // disconnected cloth components from influencing one another.
        std::vector<float> lengths;lengths.reserve(edge_orientation.size());
        for(const auto& [edge,unused]:edge_orientation)
        {
            const auto d=Sub(cage[edge[0]],cage[edge[1]]);
            lengths.push_back(std::sqrt(Dot(d,d)));
        }
        std::ranges::sort(lengths);
        const float sigma=std::clamp(lengths[lengths.size()/2]*1.35F,.008F,.12F);
        std::vector<std::uint32_t> parent(cage.size());
        for(std::uint32_t i=0;i<parent.size();++i)parent[i]=i;
        const auto find=[&](std::uint32_t a){while(parent[a]!=a)a=parent[a];return a;};
        for(const auto& [edge,unused]:edge_orientation){auto a=find(edge[0]),b=find(edge[1]);if(a!=b)parent[b]=a;}
        std::vector<std::uint32_t> component(cage.size());for(std::uint32_t i=0;i<component.size();++i)component[i]=find(i);
        std::vector<std::uint32_t> ids(source_indices.begin(),source_indices.end());
        std::ranges::sort(ids);ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
        if(ids.size()>16000)return {}; // bounded editor/preflight search
        for(auto id:ids)if(id>=source.size()||!Finite(source[id]))return {};
        // Reject remote unused extensions of a simulation cage. A coarse
        // cage may bridge fine source detail, but every cage sample must
        // remain close enough to authored render geometry.
        for(const auto& v:cage)
        {
            float nearest=std::numeric_limits<float>::infinity();
            for(auto id:ids){const auto d=Sub(v,source[id]);nearest=std::min(nearest,Dot(d,d));}
            if(nearest>4.F*max_distance*max_distance)return {};
        }
        for(auto id:ids)
        {
            if(id>=source.size()||!Finite(source[id]))return {};
            float best=std::numeric_limits<float>::infinity();
            Binding b{id,0,{},{}};
            for(std::uint32_t face=0;face<faces.size()/3;++face)
            {
                const auto a=cage[faces[face*3]],c=cage[faces[face*3+1]],d=cage[faces[face*3+2]];
                const auto bary=Closest(source[id],a,c,d);
                const auto origin=Point(a,c,d,bary);const auto delta=Sub(source[id],origin);
                const float squared=Dot(delta,delta);
                if(squared<best)
                {
                    best=squared;b.face=face;b.barycentric=bary;
                    b.residual=delta; // model-space fine geometry offset; rotate via smooth vertex frames
                }
            }
            if(!std::isfinite(best)||best>max_distance*max_distance)return {};
            const auto island=component[faces[b.face*3]];
            std::vector<std::pair<float,std::uint32_t>> near;
            for(std::uint32_t i=0;i<cage.size();++i)if(component[i]==island)
            {
                const auto d=Sub(source[id],cage[i]);near.emplace_back(Dot(d,d),i);
            }
            std::ranges::sort(near);
            const float minimum=near.front().first;
            // Bound support without a discontinuous top-K drop. The
            // distance to the 65th sample is continuous; taper to zero at
            // that radius so a neighbor entering/leaving the budget has
            // zero weight at the transition.
            const float span=near.size()>64?std::min(9.F*sigma*sigma,near[64].first-minimum):9.F*sigma*sigma;
            if(!(span>1.e-12F))return {};
            double total=0.;
            for(const auto& [distance,particle]:near)
            {
                const auto relative=std::max(0.F,distance-minimum);
                if(relative>=span)break;
                const auto taper=1.F-relative/span;
                const auto weight=std::exp(-relative/(2.F*sigma*sigma))*taper*taper;
                total+=weight;b.weights.push_back({particle,weight,Sub(source[id],cage[particle])});
            }
            if(!(total>0.))return {};
            for(auto& weight:b.weights)weight.weight=static_cast<float>(weight.weight/total);
            p.bindings.push_back(std::move(b));
        }
        return p;
    }
    bool Map(std::span<const V> solved,std::span<V> render) const
    {
        if(solved.size()!=rest.size())return false;
        const auto deformed=Frames(solved);if(!deformed)return false;
        std::vector<std::pair<std::uint32_t,V>> candidate;
        candidate.reserve(bindings.size());
        for(const auto& b:bindings){
            if(b.source>=render.size()||b.face>=triangles.size()/3)return false;
            V centroid{},offset{};
            // Interpolate the solved center and the rest-detail offset
            // independently; rotate the small residual once with a smooth
            // neighborhood frame rather than with 64 distinct rotations of
            // large particle-to-source vectors.
            std::array<V,3> axes{};
            for(const auto& weight:b.weights)
            {
                const auto id=weight.particle;
                for(unsigned j=0;j<3;++j)
                {
                    centroid[j]+=weight.weight*solved[id][j];
                    offset[j]+=weight.weight*weight.offset[j];
                }
                for(unsigned axis=0;axis<3;++axis)for(unsigned k=0;k<3;++k)
                {
                    const auto coefficient=weight.weight*rest_frames_[id][k][axis];
                    for(unsigned j=0;j<3;++j)axes[axis][j]+=coefficient*(*deformed)[id][k][j];
                }
            }
            const auto x=Unit(axes[0]);if(!x)return false;
            const auto y=Unit(Sub(axes[1],Scale(*x,Dot(axes[1],*x))));if(!y)return false;
            const auto z=Cross(*x,*y);
            if(Dot(z,axes[2])<0.F)return false;
            auto out=centroid;const std::array<V,3> rotation{*x,*y,z};
            for(unsigned k=0;k<3;++k)for(unsigned j=0;j<3;++j)out[j]+=offset[k]*rotation[k][j];
            if(!Finite(out))return false;
            candidate.emplace_back(b.source,out);
        }
        for(const auto& [id,value]:candidate)render[id]=value;
        return true;
    }
private:
    using Frame=std::array<V,3>;
    std::vector<std::uint32_t> tangent_neighbors_;
    std::vector<Frame> rest_frames_;
    static V Add(const V&a,const V&b){return {a[0]+b[0],a[1]+b[1],a[2]+b[2]};}
    static V Scale(const V&a,float s){return {a[0]*s,a[1]*s,a[2]*s};}
    std::optional<std::vector<V>> Normals(std::span<const V> points)const
    {
        if(points.size()!=rest.size()||!std::ranges::all_of(points,Finite))return {};
        std::vector<V> normal(points.size());
        for(std::size_t i=0;i<triangles.size();i+=3)
        {
            const auto a=triangles[i],b=triangles[i+1],c=triangles[i+2];
            const auto n=Cross(Sub(points[b],points[a]),Sub(points[c],points[a]));
            if(!Unit(n))return {};
            for(auto id:{a,b,c})normal[id]=Add(normal[id],n);
        }
        for(auto& n:normal){const auto u=Unit(n);if(!u)return {};n=*u;}
        return normal;
    }
    bool BuildFrames()
    {
        auto normal=Normals(rest);if(!normal)return false;
        std::vector<std::vector<std::uint32_t>> adjacent(rest.size());
        for(std::size_t i=0;i<triangles.size();i+=3)for(unsigned e=0;e<3;++e)
        {
            const auto a=triangles[i+e],b=triangles[i+(e+1)%3];
            adjacent[a].push_back(b);adjacent[b].push_back(a);
        }
        tangent_neighbors_.resize(rest.size());
        for(unsigned i=0;i<rest.size();++i)
        {
            auto& neighbors=adjacent[i];std::ranges::sort(neighbors);
            float best=0.F;
            for(auto id:neighbors)
            {
                const auto edge=Sub(rest[id],rest[i]);const auto tangent=Sub(edge,Scale((*normal)[i],Dot(edge,(*normal)[i])));
                const auto score=Dot(tangent,tangent);
                if(score>best){best=score;tangent_neighbors_[i]=id;}
            }
            if(best<1.e-14F)return false;
        }
        auto frames=Frames(rest);if(!frames)return false;
        rest_frames_=std::move(*frames);return true;
    }
    std::optional<std::vector<Frame>> Frames(std::span<const V> points)const
    {
        if(tangent_neighbors_.size()!=points.size())return {};
        const auto normal=Normals(points);if(!normal)return {};
        std::vector<Frame> frames;frames.reserve(points.size());
        for(unsigned i=0;i<points.size();++i)
        {
            const auto n=(*normal)[i];
            const auto edge=Sub(points[tangent_neighbors_[i]],points[i]);
            const auto t=Unit(Sub(edge,Scale(n,Dot(edge,n))));if(!t)return {};
            frames.push_back({*t,Cross(n,*t),n});
        }
        return frames;
    }
    static bool Finite(const V& v){return std::ranges::all_of(v,[](float x){return std::isfinite(x)&&std::abs(x)<10000.F;});}
    static V Sub(const V&a,const V&b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
    static V Cross(const V&a,const V&b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
    static float Dot(const V&a,const V&b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
    static std::optional<V> Unit(V a){const auto n=std::hypot(a[0],a[1],a[2]);if(!std::isfinite(n)||n<1e-7F)return {};for(auto& f:a)f/=n;return a;}
    static std::optional<std::array<V,3>> Axes(const V&a,const V&b,const V&c)
    {
        const auto t=Unit(Sub(b,a));if(!t)return {};
        const auto n=Unit(Cross(*t,Sub(c,a)));if(!n)return {};
        return std::array{*t,Cross(*n,*t),*n};
    }
    static V Point(const V&a,const V&b,const V&c,const std::array<float,3>& w)
    {return {a[0]*w[0]+b[0]*w[1]+c[0]*w[2],a[1]*w[0]+b[1]*w[1]+c[1]*w[2],a[2]*w[0]+b[2]*w[1]+c[2]*w[2]};}
    // Deterministic closest point on triangle via vertex/edge Voronoi
    // regions; selected barycentrics stay normalized and in [0,1].
    static std::array<float,3> Closest(const V&p,const V&a,const V&b,const V&c)
    {
        const auto ab=Sub(b,a),ac=Sub(c,a),ap=Sub(p,a);
        const float d1=Dot(ab,ap),d2=Dot(ac,ap);
        if(d1<=0.F&&d2<=0.F)return {1,0,0};
        const auto bp=Sub(p,b);const float d3=Dot(ab,bp),d4=Dot(ac,bp);
        if(d3>=0.F&&d4<=d3)return {0,1,0};
        const float vc=d1*d4-d3*d2;
        if(vc<=0.F&&d1>=0.F&&d3<=0.F){const auto v=d1/(d1-d3);return {1-v,v,0};}
        const auto cp=Sub(p,c);const float d5=Dot(ab,cp),d6=Dot(ac,cp);
        if(d6>=0.F&&d5<=d6)return {0,0,1};
        const float vb=d5*d2-d1*d6;
        if(vb<=0.F&&d2>=0.F&&d6<=0.F){const auto w=d2/(d2-d6);return {1-w,0,w};}
        const float va=d3*d6-d5*d4;
        if(va<=0.F&&d4-d3>=0.F&&d5-d6>=0.F)
        {const auto w=(d4-d3)/((d4-d3)+(d5-d6));return {0,1-w,w};}
        const float inv=1.F/(va+vb+vc),v=vb*inv,w=vc*inv;
        return {1.F-v-w,v,w};
    }
};
}
