#include "native_garment_contacts.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <tuple>
#include <vector>
#include <limits>

namespace fate::npr { namespace {
using V=ContactVec3; using U=ContactUv; using I=std::uint32_t;
V Add(V a,V b){return {a[0]+b[0],a[1]+b[1],a[2]+b[2]};}
V Sub(V a,V b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
V Mul(V a,float b){return {a[0]*b,a[1]*b,a[2]*b};}
float Dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
V Cross(V a,V b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
float Length(V a){return std::sqrt(Dot(a,a));}
V Unit(V a){const auto l=Length(a);return l>1e-9F?Mul(a,1.F/l):V{};}
bool Finite(V a){return std::ranges::all_of(a,[](float x){return std::isfinite(x)&&std::abs(x)<100.F;});}
struct Tri {std::array<I,3> i; V lo,hi,normal;};
Tri Triangle(std::span<const V> p,std::span<const I> ids,std::size_t i)
{
    Tri q{{ids[i],ids[i+1],ids[i+2]},p[ids[i]],p[ids[i]],{}};
    for(auto id:q.i) for(unsigned c=0;c<3;++c){q.lo[c]=std::min(q.lo[c],p[id][c]);q.hi[c]=std::max(q.hi[c],p[id][c]);}
    q.normal=Unit(Cross(Sub(p[q.i[1]],p[q.i[0]]),Sub(p[q.i[2]],p[q.i[0]])));
    return q;
}
bool Overlap(const Tri&a,const Tri&b){for(unsigned i=0;i<3;++i)if(a.lo[i]>b.hi[i]||a.hi[i]<b.lo[i])return false;return true;}
struct Hit{float u,v,t;};
std::optional<Hit> SegmentTriangle(V a,V b,V x,V y,V z)
{
    const V e=Sub(y,x),f=Sub(z,x),d=Sub(b,a),h=Cross(d,f);
    const float den=Dot(e,h);if(std::abs(den)<=1e-10F)return {};
    const V s=Sub(a,x),q=Cross(s,e);const float u=Dot(s,h)/den,v=Dot(d,q)/den,t=Dot(f,q)/den;
    if(u<0||v<0||u+v>1||t<0||t>1)return {};
    return Hit{u,v,t};
}
bool Visible(U uv,const GarmentContactMask&m)
{
    const auto texel=[](float u,I n){return static_cast<I>(std::lround((u-std::floor(u))*float(n-1)));};
    return m.alpha[std::size_t(texel(uv[1],m.height))*m.width+texel(uv[0],m.width)]>=m.cutoff;
}
bool Contact(const Tri&s,const Tri&b,std::span<const V> p,std::span<const U> uv,const GarmentContactMask&m)
{
    const auto x=p[b.i[0]],y=p[b.i[1]],z=p[b.i[2]];
    for(unsigned k=0;k<3;++k){
        const unsigned n=(k+1)%3;
        if(auto h=SegmentTriangle(p[s.i[k]],p[s.i[n]],x,y,z)){
            U q{};for(unsigned c=0;c<2;++c)q[c]=uv[b.i[0]][c]*(1-h->u-h->v)+uv[b.i[1]][c]*h->u+uv[b.i[2]][c]*h->v;
            if(Visible(q,m))return true;
        }
        if(auto h=SegmentTriangle(p[b.i[k]],p[b.i[n]],p[s.i[0]],p[s.i[1]],p[s.i[2]])){
            U q{};for(unsigned c=0;c<2;++c)q[c]=uv[b.i[k]][c]*(1-h->t)+uv[b.i[n]][c]*h->t;
            if(Visible(q,m))return true;
        }
    }
    return false;
}
using Cell=std::array<int,3>;
Cell Grid(V p){return {int(std::floor(p[0]/.05F)),int(std::floor(p[1]/.05F)),int(std::floor(p[2]/.05F))};}
template<class F> bool Cells(const Tri&q,F f)
{
    auto lo=Grid(q.lo),hi=Grid(q.hi);
    // Bounded explicit collision proxy, not arbitrary scene-size triangles.
    if((hi[0]-lo[0]+1)*(hi[1]-lo[1]+1LL)*(hi[2]-lo[2]+1)>4096)return false;
    for(int x=lo[0];x<=hi[0];++x)for(int y=lo[1];y<=hi[1];++y)for(int z=lo[2];z<=hi[2];++z)f(Cell{x,y,z});
    return true;
}
}
std::optional<GarmentContactResult> ResolveGarmentContacts(
    std::span<V> posed,std::span<const V> rest,std::span<const U> uv,std::span<const I> body,
    std::span<const I> garment,const GarmentContactMask& mask,const V& pelvis,
    const std::array<V,3>& axes,std::span<const GarmentContactAxis> thighs,GarmentContactSettings s,std::span<const V> held_seed)
{
    const auto size=posed.size();
    if(!size||size>65536||rest.size()!=size||uv.size()!=size||(!held_seed.empty()&&held_seed.size()!=size)||body.empty()||garment.empty()||
       body.size()%3||garment.size()%3||body.size()>24000||garment.size()>12000||
       !mask.width||!mask.height||mask.width>4096||mask.height>4096||
       mask.alpha.size()!=std::size_t(mask.width)*mask.height||thighs.empty()||thighs.size()>4||
       !Finite(pelvis)||!std::ranges::all_of(axes,Finite)||
       !std::isfinite(s.waist_height)||!(s.waist_taper>.001F&&s.waist_taper<=.5F)||
       !(s.step_metres>=.0005F&&s.step_metres<=.01F)||!(s.max_displacement>=s.step_metres&&s.max_displacement<=.12F)||
       !s.max_iterations||s.max_iterations>40) return {};
    std::vector<bool> used(size),skin(size);
    for(auto i:body){if(i>=size)return {};skin[i]=true;}
    for(auto i:garment){if(i>=size||skin[i])return {};used[i]=true;}
    // Visit only the immutable garment vertex set during every correction
    // pass. Its ascending order is exactly the old full-stream traversal.
    std::vector<I> used_ids;used_ids.reserve(std::min(size,garment.size()));
    for(std::size_t i=0;i<size;++i)if(used[i])used_ids.push_back(static_cast<I>(i));
    for(std::size_t i=0;i<size;++i)if((used[i]||skin[i])&&(!Finite(posed[i])||!Finite(rest[i])||
       !std::isfinite(uv[i][0])||!std::isfinite(uv[i][1])))return {};
    for(const auto& axis:thighs)if(!Finite(axis.start)||!Finite(axis.end)||Length(Sub(axis.end,axis.start))<.001F)return {};
    std::vector<V> p(posed.begin(),posed.end());
    std::vector<Tri> bs;bs.reserve(body.size()/3);std::map<Cell,std::vector<I>> grid;
    for(std::size_t i=0;i<body.size();i+=3){
        auto b=Triangle(p,body,i);
        V center=Mul(Add(Add(p[b.i[0]],p[b.i[1]]),p[b.i[2]]),1.F/3.F),nearest{};
        float best=std::numeric_limits<float>::infinity();
        for(auto& axis:thighs){
            auto d=Sub(axis.end,axis.start);
            auto off=Sub(center,Add(axis.start,Mul(d,std::clamp(Dot(Sub(center,axis.start),d)/Dot(d,d),0.F,1.F))));
            if(Dot(off,off)<best){best=Dot(off,off);nearest=off;}
        }
        if(Dot(b.normal,nearest)<0)b.normal=Mul(b.normal,-1.F);
        if(!Cells(b,[&](Cell c){grid[c].push_back(static_cast<I>(bs.size()));}))return {};
        bs.push_back(b);
    }
    std::vector<V> radial(size);std::vector<float> limit(size);std::vector<I> group(size);
    std::map<std::array<long,3>,I> groups;
    for(auto i:used_ids){
        auto r=Sub(rest[i],pelvis);r[1]=0;r=Unit(r);
        radial[i]=Unit(Add(Mul(axes[0],r[0]),Mul(axes[2],r[2])));
        float t=std::clamp((s.waist_height-rest[i][1])/s.waist_taper,0.F,1.F);
        limit[i]=s.max_displacement*t*t*(3-2*t);
        const std::array<long,3> key{std::lround(rest[i][0]*1e6F),std::lround(rest[i][1]*1e6F),std::lround(rest[i][2]*1e6F)};
        auto [it,inserted]=groups.try_emplace(key,static_cast<I>(groups.size()));group[i]=it->second;
    }
    // Body triangles are immutable throughout this pose. Only a garment
    // triangle incident to a vertex changed by the previous iteration can
    // gain/lose an intersection. Cache the unchanged contact lists; the
    // sorted pair order and accumulation arithmetic remain identical.
    const std::size_t triangles=garment.size()/3;
    std::vector<std::vector<I>> cached_hits(triangles);
    std::vector<V> triangle_radial(triangles);
    std::vector<bool> dirty(triangles,true),moved(size);
    for(std::size_t k=0;k<triangles;++k)
        triangle_radial[k]=Unit(Add(Add(radial[garment[3*k]],radial[garment[3*k+1]]),radial[garment[3*k+2]]));
    std::vector<I> candidates;
    GarmentContactResult result;
    bool seed_pending=!held_seed.empty();
    for(unsigned it=0;it<=s.max_iterations;++it){
        std::vector<V> correction(groups.size());std::vector<unsigned> counts(groups.size());
        std::size_t contacts=0;
        for(std::size_t k=0;k<triangles;++k){
            const std::array<I,3> ids{garment[3*k],garment[3*k+1],garment[3*k+2]};
            auto& hits=cached_hits[k];
            if(dirty[k]){
                auto g=Triangle(p,garment,3*k);
                candidates.clear();hits.clear();
                if(!Cells(g,[&](Cell c){if(auto f=grid.find(c);f!=grid.end())candidates.insert(candidates.end(),f->second.begin(),f->second.end());}))return {};
                std::ranges::sort(candidates);candidates.erase(std::unique(candidates.begin(),candidates.end()),candidates.end());
                for(auto n:candidates){
                    const auto& b=bs[n];
                    if(Overlap(g,b)&&Contact(g,b,p,uv,mask))hits.push_back(n);
                }
            }
            const V rd=triangle_radial[k];
            for(auto n:hits){
                const auto& b=bs[n];++contacts;
                auto away=Unit(Add(b.normal,Mul(rd,std::max(0.F,.15F-Dot(b.normal,rd)))));
                for(auto id:ids){correction[group[id]]=Add(correction[group[id]],away);++counts[group[id]];}
            }
        }
        if(!it)result.initial_pairs=contacts;
        result.remaining_pairs=contacts;result.iterations=it;
        if(!contacts||it==s.max_iterations)break;
        if(seed_pending){
            seed_pending=false;
            bool changed=false;
            for(auto i:used_ids){
                if(!Finite(held_seed[i]))return {};
                auto d=held_seed[i];const auto l=Length(d);
                if(l>limit[i])d=Mul(d,limit[i]/l);
                const auto next=Add(posed[i],d);
                changed|=next!=p[i];p[i]=next;
            }
            // Re-evaluate every affected triangle against the current body.
            // A neutral authored pose deliberately ignores an old seed.
            if(changed){std::fill(dirty.begin(),dirty.end(),true);continue;}
        }
        for(auto i:used_ids)moved[i]=false;
        for(auto i:used_ids)if(counts[group[i]]){
            auto trial=Add(p[i],Mul(correction[group[i]],s.step_metres/float(counts[group[i]])));
            auto d=Sub(trial,posed[i]);auto l=Length(d);
            const auto next=l>limit[i]?Add(posed[i],Mul(d,limit[i]/l)):trial;
            moved[i]=p[i]!=next;p[i]=next;
        }
        for(std::size_t k=0;k<triangles;++k)
            dirty[k]=moved[garment[3*k]]||moved[garment[3*k+1]]||moved[garment[3*k+2]];
        // A capped or exactly cancelling correction cannot make further
        // progress. Preserve the explicitly nonzero residual in the result.
        if(std::ranges::none_of(dirty,[](bool x){return x;}))break;
    }
    for(auto i:used_ids){
        float distance=Length(Sub(p[i],posed[i]));
        if(distance>0){++result.moved_vertices;result.max_displacement=std::max(result.max_displacement,distance);}
        posed[i]=p[i];
    }
    return result;
}

static std::optional<std::size_t> MeasureGarmentSurfaceContactsImpl(std::span<const V> posed,std::span<const U> uv,
    std::span<const I> body,std::span<const I> garment,const GarmentContactMask& mask,std::vector<I>* touched,std::vector<std::uint64_t>* pair_ids=nullptr)
{
    const auto size=posed.size();
    if (!size||size>65536||uv.size()!=size||body.empty()||garment.empty()||body.size()%3||garment.size()%3||
        body.size()>24000||garment.size()>12000||!mask.width||!mask.height||mask.width>4096||mask.height>4096||
        mask.alpha.size()!=std::size_t(mask.width)*mask.height) return {};
    std::vector<bool> skin(size),cloth(size);
    for(auto i:body){if(i>=size)return {};skin[i]=true;}
    for(auto i:garment){if(i>=size||skin[i])return {};cloth[i]=true;}
    for(std::size_t i=0;i<size;++i)if((skin[i]||cloth[i])&&(!Finite(posed[i])||
        !std::isfinite(uv[i][0])||!std::isfinite(uv[i][1])))return {};
    std::vector<Tri> triangles;triangles.reserve(body.size()/3);std::map<Cell,std::vector<I>> grid;
    for(std::size_t i=0;i<body.size();i+=3){
        const auto b=Triangle(posed,body,i);const auto n=static_cast<I>(triangles.size());
        if(!Cells(b,[&](Cell c){grid[c].push_back(n);}))return {};
        triangles.push_back(b);
    }
    std::size_t contacts=0;std::vector<I> candidates;
    for(std::size_t i=0;i<garment.size();i+=3){
        const auto g=Triangle(posed,garment,i);candidates.clear();
        if(!Cells(g,[&](Cell c){if(auto f=grid.find(c);f!=grid.end())candidates.insert(candidates.end(),f->second.begin(),f->second.end());}))return {};
        std::ranges::sort(candidates);candidates.erase(std::unique(candidates.begin(),candidates.end()),candidates.end());
        bool hit=false;
        for(auto n:candidates)if(Overlap(g,triangles[n])&&Contact(g,triangles[n],posed,uv,mask)){++contacts;hit=true;if(pair_ids)pair_ids->push_back((std::uint64_t(i/3)<<32)|n);}
        if(touched&&hit)touched->push_back(static_cast<I>(i/3));
    }
    return contacts;
}

std::optional<std::size_t> MeasureGarmentSurfaceContacts(
    std::span<const V> posed,std::span<const U> uv,std::span<const I> body,std::span<const I> garment,const GarmentContactMask& mask)
{
    return MeasureGarmentSurfaceContactsImpl(posed,uv,body,garment,mask,nullptr);
}
std::optional<std::vector<I>> MeasureGarmentSurfaceContactTriangles(
    std::span<const V> posed,std::span<const U> uv,std::span<const I> body,std::span<const I> garment,const GarmentContactMask& mask)
{
    std::vector<I> touched;
    if(!MeasureGarmentSurfaceContactsImpl(posed,uv,body,garment,mask,&touched))return {};
    return touched;
}

std::optional<std::vector<std::uint64_t>> MeasureGarmentSurfaceContactPairs(
    std::span<const V> posed,std::span<const U> uv,std::span<const I> body,std::span<const I> garment,const GarmentContactMask& mask)
{
    std::vector<std::uint64_t> pairs;
    if(!MeasureGarmentSurfaceContactsImpl(posed,uv,body,garment,mask,nullptr,&pairs))return {};
    return pairs;
}

std::optional<GarmentHemArtResult> ResolveGarmentHemArt(
    std::span<V> posed, std::span<const V> raw_pose, std::span<const V> rest, std::span<const U> uv,
    std::span<const I> body, std::span<const I> garment, const GarmentContactMask& mask,
    const V& bind_pelvis, const V& posed_pelvis, const std::array<V,3>& axes,
    std::span<const GarmentContactAxis> thighs, GarmentContactSettings settings,
    float max_drop, bool preserve_exposure, std::vector<V>& accepted_delta)
{
    const auto size=posed.size();
    if (!size || size!=raw_pose.size() || size!=rest.size() || size!=uv.size() ||
        !(max_drop>0.F && max_drop<=.06F) || !Finite(bind_pelvis)||!Finite(posed_pelvis) ||
        !Finite(axes[1]) || Length(axes[1])<.001F) return {};
    std::vector<bool> used(size);
    for(auto i:garment){if(i>=size)return {};used[i]=true;}
    for(auto i:body){if(i>=size||used[i])return {};}
    std::vector<V> original(posed.begin(),posed.end()),desired(size);
    const V up=Unit(axes[1]);
    const auto smooth=[](float x){x=std::clamp(x,0.F,1.F);return x*x*(3.F-2.F*x);};
    if(preserve_exposure && accepted_delta.size()==size)
        desired=accepted_delta;
    else if(preserve_exposure)
        return GarmentHemArtResult{};
    else
    {
        std::map<std::array<long,3>,std::vector<I>> groups;
        for(std::size_t i=0;i<size;++i)if(used[i])
        {
            if(!Finite(posed[i])||!Finite(rest[i])||!Finite(raw_pose[i]))return {};
            groups[{std::lround(rest[i][0]*1e6F),std::lround(rest[i][1]*1e6F),std::lround(rest[i][2]*1e6F)}].push_back(static_cast<I>(i));
        }
        for(const auto& [key,ids]:groups)
        {
            float lift=0;
            for(auto i:ids) lift+=Dot(Sub(posed[i],posed_pelvis),up)-(rest[i][1]-bind_pelvis[1]);
            lift/=ids.size();
            const float taper=smooth((settings.waist_height-.065F-rest[ids[0]][1])/.15F);
            const V delta=Mul(up,-max_drop*smooth((lift-.08F)/.10F)*taper);
            for(auto i:ids)desired[i]=delta;
        }
    }
    for(const float fraction:{1.F,.75F,.5F,.25F})
    {
        if(preserve_exposure&&fraction!=1.F)break;
        auto candidate=original;
        for(std::size_t i=0;i<size;++i)if(used[i])
        {
            if(!Finite(desired[i]))return {};
            candidate[i]=Add(candidate[i],Mul(desired[i],fraction));
        }
        const auto result=ResolveGarmentContacts(candidate,rest,uv,body,garment,mask,bind_pelvis,axes,thighs,settings);
        if(!result)return {};
        if(result->remaining_pairs || (preserve_exposure&&result->initial_pairs))continue;
        bool safe=true;
        for(std::size_t i=0;i<size;++i)if(used[i] && Length(Sub(candidate[i],raw_pose[i]))>.10F)safe=false;
        // A collision-free result may still fold a tiny pleat inside out.
        // Retain the orientation and bounded local area of every previously
        // nondegenerate garment triangle. Try smaller art amplitudes rather
        // than accepting numerical clearance with an inverted surface.
        for(std::size_t k=0;safe&&k<garment.size();k+=3)
        {
            const auto i=garment[k],j=garment[k+1],m=garment[k+2];
            const auto n0=Cross(Sub(original[j],original[i]),Sub(original[m],original[i]));
            const auto n1=Cross(Sub(candidate[j],candidate[i]),Sub(candidate[m],candidate[i]));
            const float a0=Length(n0),a1=Length(n1);
            if(a0>1e-7F && (!(a1>=.25F*a0 && a1<=4.F*a0) || Dot(n0,n1)<0.F))safe=false;
        }
        if(!safe)continue;
        GarmentHemArtResult output;
        output.accepted_fraction=fraction;
        if(!preserve_exposure)accepted_delta.assign(size,V{});
        for(std::size_t i=0;i<size;++i)if(used[i])
        {
            const V delta=Sub(candidate[i],original[i]);
            if(!preserve_exposure)accepted_delta[i]=delta;
            const float distance=Length(delta);
            output.moved_vertices+=distance>0.F;
            output.max_art_displacement=std::max(output.max_art_displacement,distance);
            posed[i]=candidate[i];
        }
        return output;
    }
    if(!preserve_exposure)accepted_delta.assign(size,V{});
    return GarmentHemArtResult{0,true,0.F};
}
}
