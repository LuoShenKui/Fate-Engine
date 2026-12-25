#pragma once
#include "native_garment_contacts.h"
#include "native_authored_garment_proxy.h"
#include "native_authored_patch_proxy.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

namespace fate::npr {
// Regular physical cage for an authored skirt. The original render mesh/UVs
// and pleats are never decimated. A local-frame residual maps every render
// vertex onto the lower-resolution physical surface, including duplicated
// UV seam vertices. This is asset preparation, not a physics solver.
class GarmentProxy
{
public:
    using V=ContactVec3;
    struct Binding {std::uint32_t source;unsigned row,col;float u,v;V residual;};
    std::vector<V> rest;
    std::vector<std::uint32_t> triangles;
    std::vector<Binding> bindings;
    unsigned rings{},sectors{};
    float bottom{},top{};
    static std::optional<GarmentProxy> Build(std::span<const V> source,std::span<const std::uint32_t> indices,
        const V& origin,unsigned rings=7,unsigned sectors=24)
    {
        if(rings<3||rings>16||sectors<12||sectors>64||indices.empty())return std::nullopt;
        GarmentProxy p;p.rings=rings;p.sectors=sectors;p.bottom=1e9F;p.top=-1e9F;
        std::vector<std::uint32_t> ids(indices.begin(),indices.end());std::ranges::sort(ids);ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
        struct Polar {float y,angle,radius;};std::vector<Polar> samples;
        for(auto id:ids)
        {
            if(id>=source.size())return std::nullopt;const auto& v=source[id];
            if(!std::ranges::all_of(v,[](float f){return std::isfinite(f);}))return std::nullopt;
            const float x=v[0]-origin[0],z=v[2]-origin[2],r=std::hypot(x,z);
            if(r<.02F||r>.6F)return std::nullopt;
            float angle=std::atan2(z,x);if(angle<0)angle+=2.F*std::numbers::pi_v<float>;
            samples.push_back({v[1],angle,r});p.bottom=std::min(p.bottom,v[1]);p.top=std::max(p.top,v[1]);
        }
        if(p.top-p.bottom<.08F||p.top-p.bottom>.8F)return std::nullopt;
        const float tau=2.F*std::numbers::pi_v<float>,dy=(p.top-p.bottom)/float(rings-1),da=tau/float(sectors);
        for(unsigned row=0;row<rings;++row)for(unsigned col=0;col<sectors;++col)
        {
            const float y=std::lerp(p.bottom,p.top,float(row)/float(rings-1)),angle=col*da;
            double sum=0.,mass=0.;
            for(const auto& v:samples)
            {
                const float dy2=(v.y-y)/(dy*.85F),da2=std::remainder(v.angle-angle,tau)/(da*1.25F);
                const double w=std::exp(-.5*(dy2*dy2+da2*da2));sum+=w*v.radius;mass+=w;
            }
            if(mass<1.e-4)return std::nullopt;
            const float r=static_cast<float>(sum/mass);p.rest.push_back({origin[0]+r*std::cos(angle),y,origin[2]+r*std::sin(angle)});
        }
        for(unsigned row=0;row+1<rings;++row)for(unsigned col=0;col<sectors;++col)
        {
            const auto a=p.Index(row,col),b=p.Index(row,(col+1)%sectors),c=p.Index(row+1,col),d=p.Index(row+1,(col+1)%sectors);
            p.triangles.insert(p.triangles.end(),{a,c,d,a,d,b});
        }
        for(unsigned i=0;i<ids.size();++i)
        {
            const auto& v=samples[i];const float rr=std::clamp((v.y-p.bottom)/dy,0.F,float(rings-1));
            const unsigned row=std::min(static_cast<unsigned>(rr),rings-2);
            const float cc=v.angle/da;const unsigned col=std::min(static_cast<unsigned>(cc),sectors-1);
            Binding b{ids[i],row,col,cc-col,rr-row,{}};
            const auto f=p.Frame(p.rest,b);if(!f)return std::nullopt;
            const auto delta=Sub(source[ids[i]],(*f)[0]);
            for(unsigned a=0;a<3;++a)b.residual[a]=Dot(delta,(*f)[a+1]);
            p.bindings.push_back(b);
        }
        return p;
    }
    // A DCC can supply an explicit regular skirt cage and retain the
    // continuous periodic grid parameterization (rather than guessing the
    // nearest face on a dense pleated surface). The topology is verified
    // against the declared order; physical vertex positions are authored.
    static std::optional<GarmentProxy> BuildAuthoredGrid(std::span<const V> source,std::span<const std::uint32_t> source_indices,
        const V& origin,std::span<const V> vertices,std::span<const std::uint32_t> faces,
        unsigned rings,unsigned sectors,float max_distance)
    {
        auto p=Build(source,source_indices,origin,rings,sectors);
        if(!p||vertices.size()!=p->rest.size()||!std::ranges::equal(faces,p->triangles)||
           !(max_distance>=.005F&&max_distance<=.3F))return {};
        p->rest.assign(vertices.begin(),vertices.end());
        for(const auto& v:p->rest)if(!std::ranges::all_of(v,[](float f){return std::isfinite(f);}))return {};
        for(auto& b:p->bindings)
        {
            const auto frame=p->Frame(p->rest,b);if(!frame)return {};
            const auto delta=Sub(source[b.source],(*frame)[0]);
            if(std::hypot(delta[0],delta[1],delta[2])>max_distance)return {};
            for(unsigned k=0;k<3;++k)b.residual[k]=Dot(delta,(*frame)[k+1]);
        }
        return p;
    }
    static std::optional<GarmentProxy> BuildAuthored(std::span<const V> source,std::span<const std::uint32_t> source_indices,
        std::span<const V> vertices,std::span<const std::uint32_t> triangles,float max_distance)
    {
        auto authored=AuthoredGarmentProxy::Build(source,source_indices,vertices,triangles,max_distance);
        if(!authored)return {};
        GarmentProxy p;
        p.rest=authored->rest;p.triangles=authored->triangles;p.authored_=std::move(authored);
        return p;
    }
    static std::optional<GarmentProxy> BuildAuthoredPatches(std::span<const V> source,std::span<const std::uint32_t> source_indices,
        std::span<const V> vertices,std::span<const std::uint32_t> triangles,std::span<const AuthoredClothPatch> patches,
        std::span<const AuthoredClothCoordinate> coordinates,float max_distance)
    {
        auto mapped=AuthoredPatchProxy::Build(source,source_indices,vertices,triangles,patches,coordinates,max_distance);
        if(!mapped)return {};
        GarmentProxy p;
        p.rest=mapped->rest;p.triangles.assign(triangles.begin(),triangles.end());p.patches_=std::move(mapped);
        return p;
    }
    bool Map(std::span<const V> solved,std::span<V> render) const
    {
        if(patches_)return patches_->Map(solved,render);
        if(authored_)return authored_->Map(solved,render);
        if(solved.size()!=rest.size())return false;
        for(const auto& b:bindings)
        {
            if(b.source>=render.size())return false;const auto f=Frame(solved,b);if(!f)return false;
            auto out=(*f)[0];for(unsigned a=0;a<3;++a)for(unsigned c=0;c<3;++c)out[c]+=b.residual[a]*(*f)[a+1][c];
            if(!std::ranges::all_of(out,[](float n){return std::isfinite(n);}))return false;render[b.source]=out;
        }
        return true;
    }
private:
    std::optional<AuthoredGarmentProxy> authored_;
    std::optional<AuthoredPatchProxy> patches_;
    unsigned Index(unsigned r,unsigned c)const{return r*sectors+c;}
    static V Sub(const V&a,const V&b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
    static V Cross(const V&a,const V&b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
    static float Dot(const V&a,const V&b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
    static std::optional<V> Unit(V a){const auto n=std::hypot(a[0],a[1],a[2]);if(!std::isfinite(n)||n<1e-7F)return std::nullopt;for(auto& x:a)x/=n;return a;}
    static V Mix(const V&a,const V&b,float u){return {std::lerp(a[0],b[0],u),std::lerp(a[1],b[1],u),std::lerp(a[2],b[2],u)};}
    std::optional<std::array<V,4>> Frame(std::span<const V> p,const Binding& b)const
    {
        const auto next=(b.col+1)%sectors;
        const auto a=p[Index(b.row,b.col)],c=p[Index(b.row,next)],d=p[Index(b.row+1,b.col)],e=p[Index(b.row+1,next)];
        const auto origin=Mix(Mix(a,c,b.u),Mix(d,e,b.u),b.v);
        // Interpolate central-difference tangents from the four cage vertices,
        // rather than changing the derivative abruptly at a cell boundary.
        const auto tangent=[&](unsigned r,unsigned c) {return Sub(p[Index(r,(c+1)%sectors)],p[Index(r,(c+sectors-1)%sectors)]);};
        const auto vertical=[&](unsigned r,unsigned c) {return Sub(p[Index(std::min(r+1,rings-1),c)],p[Index(r?r-1:0,c)]);};
        const auto blend=[&](auto fun){return Mix(Mix(fun(b.row,b.col),fun(b.row,next),b.u),
            Mix(fun(b.row+1,b.col),fun(b.row+1,next),b.u),b.v);};
        const auto t=Unit(blend(tangent));if(!t)return std::nullopt;
        const auto n=Unit(Cross(*t,blend(vertical)));if(!n)return std::nullopt;
        const auto up=Cross(*n,*t);
        return std::array{origin,*t,up,*n};
    }
};
}
