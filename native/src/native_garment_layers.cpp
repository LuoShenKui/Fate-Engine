#include "native_garment_layers.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <limits>
#include <queue>
#include <cstdio>

namespace fate::npr { namespace {
using V=ContactVec3;using U=ContactUv;using I=std::uint32_t;
V sub(V a,V b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
V add(V a,V b){return {a[0]+b[0],a[1]+b[1],a[2]+b[2]};}
V mul(V a,float s){return {a[0]*s,a[1]*s,a[2]*s};}
float dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
V cross(V a,V b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
bool finite(V v){return std::ranges::all_of(v,[](float x){return std::isfinite(x)&&std::abs(x)<100.F;});}
bool maskValid(const GarmentContactMask& m){return m.width&&m.height&&m.alpha.size()==std::size_t(m.width)*m.height;}
bool visible(U uv,const GarmentContactMask& m) {
    auto x=static_cast<I>(std::lround((uv[0]-std::floor(uv[0]))*float(m.width-1)));
    auto y=static_cast<I>(std::lround((uv[1]-std::floor(uv[1]))*float(m.height-1)));
    return m.alpha[std::size_t(y)*m.width+x]>=m.cutoff;
}
struct Triangle {V a,e,f;std::array<U,3> uv;float lo,hi;};
std::vector<Triangle> triangles(std::span<const V> local,std::span<const U> uv,std::span<const I> ids) {
    std::vector<Triangle> r; r.reserve(ids.size()/3);
    for(std::size_t k=0;k<ids.size();k+=3) {
        auto a=ids[k],b=ids[k+1],c=ids[k+2];
        r.push_back({local[a],sub(local[b],local[a]),sub(local[c],local[a]),{uv[a],uv[b],uv[c]},
            std::min({local[a][1],local[b][1],local[c][1]}),std::max({local[a][1],local[b][1],local[c][1]})});
    }
    return r;
}
std::optional<float> radius(std::span<const Triangle> mesh,V origin,V direction,const GarmentContactMask& mask,std::size_t* hit=nullptr) {
    float best=0.F;
    for(std::size_t index=0;index<mesh.size();++index) {
        const auto& tri=mesh[index];
        if(origin[1]<tri.lo-1e-6F||origin[1]>tri.hi+1e-6F)continue;
        const auto h=cross(direction,tri.f);float det=dot(tri.e,h);
        if(std::abs(det)<1e-10F)continue;
        const auto s=sub(origin,tri.a),q=cross(s,tri.e);
        float u=dot(s,h)/det,v=dot(direction,q)/det,t=dot(tri.f,q)/det;
        if(u<0.F||v<0.F||u+v>1.F||t<=1e-6F||t>=1.F||!std::isfinite(t))continue;
        U tex{};for(unsigned k=0;k<2;++k)tex[k]=tri.uv[0][k]*(1-u-v)+tri.uv[1][k]*u+tri.uv[2][k]*v;
        if(visible(tex,mask)&&t>best){best=t;if(hit)*hit=index;}
    }
    return best>0.F?std::optional<float>(best):std::nullopt;
}
}
// Same exact triangle predicate as the original count-only public audit.
std::optional<std::vector<std::uint32_t>> MeasureGarmentSurfaceContactTriangles(
    std::span<const ContactVec3> posed,std::span<const ContactUv> uv,
    std::span<const std::uint32_t> body,std::span<const std::uint32_t> garment,const GarmentContactMask& mask);
std::optional<std::vector<std::uint64_t>> MeasureGarmentSurfaceContactPairs(
    std::span<const ContactVec3> posed,std::span<const ContactUv> uv,
    std::span<const std::uint32_t> body,std::span<const std::uint32_t> garment,const GarmentContactMask& mask);
bool ValidUnderGarmentLayerSettings(UnderGarmentLayerSettings s) {
    return std::isfinite(s.rest_min_height)&&s.rest_min_height>=-.5F&&s.rest_min_height<=3.F&&
        s.clearance>=.001F&&s.clearance<=.02F&&s.max_inward>=s.clearance&&s.max_inward<=.06F&&s.transition_metres>=.03F&&s.transition_metres<=.12F&&s.max_gradient>=.15F&&s.max_gradient<=.45F&&std::isfinite(s.max_outward)&&s.max_outward>=0.F&&s.max_outward<=.06F;
}
std::optional<SmoothBodyCorrectionResult> SmoothUnderLayerBodyCorrection(
    std::span<V> corrected,std::span<const V> raw,std::span<const V> rest,std::span<const U> uv,
    std::span<const I> body,std::span<const I> inner,const GarmentContactMask& mask,
    GarmentContactSettings body_settings,float gradient)
{
    if(corrected.size()!=raw.size()||raw.size()!=rest.size()||rest.size()!=uv.size()||
        raw.empty()||raw.size()>65536||inner.empty()||inner.size()%3||!maskValid(mask)||
        !(gradient>=.15F&&gradient<=.45F)||!(body_settings.waist_taper>0.F))return {};
    const auto len=[](V v){return std::sqrt(dot(v,v));};
    const auto strain=[&](std::span<const V> p)->std::optional<float> {
        float worst=0.F;
        for(std::size_t k=0;k<inner.size();k+=3)for(unsigned e=0;e<3;++e)
        {
            auto a=inner[k+e],b=inner[k+(e+1)%3];
            if(a>=p.size()||b>=p.size())return {};
            const float base=len(sub(rest[a],rest[b]));
            if(base<=1e-6F)continue;
            const float v=std::abs(len(sub(p[a],p[b]))/base-1.F);
            if(!std::isfinite(v))return {};
            worst=std::max(worst,v);
        }
        return worst;
    };
    const auto before=strain(corrected);if(!before)return {};
    SmoothBodyCorrectionResult r{};r.edge_before=*before;r.edge_after=*before;
    const auto original_pairs=MeasureGarmentSurfaceContacts(corrected,uv,body,inner,mask);
    if(!original_pairs)return {};
    r.body_pairs=*original_pairs;
    if(*before<.45F&&!*original_pairs){r.accepted=true;return r;}
    struct Group{std::vector<I> ids;V seed{},d{},axis{};float minimum{},cap{};};
    std::vector<Group> groups;std::vector<std::size_t> group(raw.size(),SIZE_MAX);
    std::map<std::array<long,3>,std::size_t> by_rest;
    std::set<I> used(inner.begin(),inner.end());
    for(auto id:used)
    {
        if(id>=raw.size()||!finite(raw[id])||!finite(corrected[id])||!finite(rest[id]))return {};
        std::array<long,3> key{std::lround(rest[id][0]*1e6F),std::lround(rest[id][1]*1e6F),std::lround(rest[id][2]*1e6F)};
        auto [it,created]=by_rest.try_emplace(key,groups.size());
        if(created)groups.emplace_back();
        auto& g=groups[it->second];const auto d=sub(corrected[id],raw[id]);
        if(created)
        {
            float t=std::clamp((body_settings.waist_height-rest[id][1])/body_settings.waist_taper,0.F,1.F);
            g.seed=g.d=d;g.minimum=len(d);g.cap=std::max(g.minimum,body_settings.max_displacement*t*t*(3-2*t));
            g.axis=g.minimum>1e-8F?mul(d,1.F/g.minimum):V{};
        }
        else if(len(sub(d,g.seed))>1e-5F)return {};
        g.ids.push_back(id);group[id]=it->second;
    }
    std::map<std::pair<std::size_t,std::size_t>,float> edges;
    for(std::size_t k=0;k<inner.size();k+=3)for(unsigned e=0;e<3;++e)
    {
        auto a=inner[k+e],b=inner[k+(e+1)%3];auto i=group[a],j=group[b];
        if(i==j)continue;
        const auto l=len(sub(rest[a],rest[b]));
        if(!(l>1e-6F&&std::isfinite(l)))return {};
        const auto key=std::minmax(i,j);
        auto [found,ok]=edges.try_emplace(key,l*gradient);
        if(!ok)found->second=std::min(found->second,l*gradient);
    }
    const auto project=[&](Group& g,V d) {
        if(g.minimum<=1e-8F){const float l=len(d);return l>g.cap?mul(d,g.cap/l):d;}
        const float a=std::clamp(dot(d,g.axis),g.minimum,g.cap);
        auto perp=sub(d,mul(g.axis,dot(d,g.axis)));
        const float n=len(perp),limit=std::sqrt(std::max(0.F,g.cap*g.cap-a*a));
        if(n>limit)perp=mul(perp,limit/n);
        return add(mul(g.axis,a),perp);
    };
    for(unsigned iteration=0;iteration<48;++iteration)
    {
        float change=0.F;
        for(const auto& [ids,limit]:edges)
        {
            auto& a=groups[ids.first];auto& b=groups[ids.second];
            const auto delta=sub(a.d,b.d);const auto n=len(delta);
            if(n<=limit+1e-7F)continue;
            auto adjustment=mul(delta,.5F*(n-limit)/n);
            auto pa=project(a,sub(a.d,adjustment)),pb=project(b,add(b.d,adjustment));
            change=std::max({change,len(sub(pa,a.d)),len(sub(pb,b.d))});a.d=pa;b.d=pb;
        }
        if(change<1e-7F)break;
    }
    std::vector<V> candidate(corrected.begin(),corrected.end());
    for(const auto& g:groups)for(auto id:g.ids)candidate[id]=add(raw[id],g.d);
    const auto after=strain(candidate);const auto pairs=MeasureGarmentSurfaceContacts(candidate,uv,body,inner,mask);
    if(!after||!pairs)return {};
    r.edge_after=*after;r.body_pairs=*pairs;
    if(!*pairs&&*after<=*before)
    {
        std::copy(candidate.begin(),candidate.end(),corrected.begin());r.accepted=true;
    }
    return r;
}

static std::optional<UnderGarmentLayerResult> ResolveUnderGarmentLayerImpl(
    std::span<V> posed,std::span<const V> rest,std::span<const U> uv,
    std::span<const I> outer,std::span<const I> body,std::span<const I> inner,
    const GarmentContactMask& outer_mask,const GarmentContactMask& body_mask,
    const V& pelvis,const std::array<V,3>& axes,UnderGarmentLayerSettings s,std::string_view* reason,const UnderLayerBodyRepair* body_repair,bool coupled_inner)
{
    const auto fail=[&](std::string_view r)->std::optional<UnderGarmentLayerResult>{if(reason)*reason=r;return {};};
    if(reason)*reason="accepted";
    if(posed.empty()||posed.size()!=rest.size()||posed.size()!=uv.size()||posed.size()>65536||
        !ValidUnderGarmentLayerSettings(s)||!maskValid(outer_mask)||!maskValid(body_mask)||!finite(pelvis))return fail("invalid-input");
    for(unsigned i=0;i<3;++i) {
        if(!finite(axes[i])||std::abs(dot(axes[i],axes[i])-1.F)>1e-3F)return fail("invalid-axes");
        for(unsigned j=0;j<i;++j)if(std::abs(dot(axes[i],axes[j]))>1e-3F)return fail("invalid-axes");
    }
    const auto valid=[&](std::span<const I> ids){
        return !ids.empty()&&ids.size()%3==0&&ids.size()<=48000&&
            std::ranges::all_of(ids,[&](I i){return i<posed.size()&&finite(posed[i])&&finite(rest[i])&&std::isfinite(uv[i][0])&&std::isfinite(uv[i][1]);});
    };
    if(!valid(outer)||!valid(body)||!valid(inner))return fail("invalid-indexed-surface");
    std::set<I> fixed(outer.begin(),outer.end());fixed.insert(body.begin(),body.end());
    std::set<I> active;
    for(auto id:inner) {if(fixed.contains(id))return fail("shared-fixed-vertex");if(rest[id][1]>=s.rest_min_height)active.insert(id);}
    if(active.empty())return fail("empty-waist-zone");
    std::vector<I> upper;
    for(std::size_t k=0;k<inner.size();k+=3)
        if(active.contains(inner[k])&&active.contains(inner[k+1])&&active.contains(inner[k+2]))
            upper.insert(upper.end(),{inner[k],inner[k+1],inner[k+2]});
    if(upper.empty())return fail("empty-covered-triangle");
    // Signed coupled presentation mode. Let the vest yield where its
    // own waist shell is too tight before asking the inner skirt to move
    // toward the body. The legacy inner solver runs on the candidate copy.
    // No simulation state, alpha, material or non-garment geometry changes.
    if(s.max_outward>0.F)
    {
        const auto original=std::vector<V>(posed.begin(),posed.end());
        std::vector<V> candidate=original;
        struct OuterGroup {std::vector<I> ids;V direction{},relax{};float move{},cap{};};
        std::vector<OuterGroup> groups;
        std::map<std::array<long,3>,std::size_t> lookup;
        std::vector<std::size_t> gids(posed.size(),SIZE_MAX);
        std::set<I> skin_ids(body.begin(),body.end()),outer_ids(outer.begin(),outer.end());
        for(auto id:outer_ids)
        {
            if(skin_ids.contains(id))return fail("outer-shares-body");
            auto v=sub(original[id],pelvis);
            V q{dot(v,axes[0]),dot(v,axes[1]),dot(v,axes[2])};
            const float radial=std::hypot(q[0],q[2]);
            auto key=std::array<long,3>{std::lround(rest[id][0]*1e6F),std::lround(rest[id][1]*1e6F),std::lround(rest[id][2]*1e6F)};
            auto [entry,added]=lookup.try_emplace(key,groups.size());
            if(added)groups.emplace_back();
            auto& g=groups[entry->second];g.ids.push_back(id);gids[id]=entry->second;
            if(radial>1e-5F&&added)g.direction=add(mul(axes[0],q[0]/radial),mul(axes[2],q[2]/radial));
            // Limit deformation around the authored waist. Smooth taper
            // is measured in bind space; sleeves, top and distant mesh fixed.
            const float y=rest[id][1]-s.rest_min_height;
            const float t=std::clamp(std::min((y+s.transition_metres)/s.transition_metres,
                (.22F-y)/.08F),0.F,1.F);
            const float cap=radial>1e-5F?s.max_outward*t*t*(3.F-2.F*t):0.F;
            if(added)g.cap=cap;else g.cap=std::min(g.cap,cap);
        }
        std::vector<std::vector<std::pair<std::size_t,float>>> edges(groups.size());
        for(std::size_t k=0;k<outer.size();k+=3)for(unsigned e=0;e<3;++e)
        {
            const auto i=outer[k+e],j=outer[k+(e+1)%3];
            const auto a=gids[i],b=gids[j];
            if(a==b)continue;
            const auto d=sub(rest[i],rest[j]);const auto len=std::sqrt(dot(d,d));
            if(len>1e-6F){edges[a].emplace_back(b,len);edges[b].emplace_back(a,len);}
        }
        const auto initial_upper=MeasureGarmentSurfaceContacts(original,uv,outer,upper,outer_mask);
        const auto outer_body=MeasureGarmentSurfaceContacts(original,uv,body,outer,body_mask);
        auto outer_body_ids=MeasureGarmentSurfaceContactPairs(original,uv,body,outer,body_mask);
        if(!initial_upper||!outer_body||!outer_body_ids)return fail("invalid-coupled-initial");
        for(unsigned iteration=0;iteration<4;++iteration)
        {
            std::vector<V> local;local.reserve(candidate.size());
            for(auto x:candidate){auto v=sub(x,pelvis);local.push_back({dot(v,axes[0]),dot(v,axes[1]),dot(v,axes[2])});}
            auto wall=triangles(local,uv,outer);
            bool changed=false;
            std::vector<float> requested(groups.size());
            for(auto id:active)
            {
                const auto q=local[id];const float radial=std::hypot(q[0],q[2]);
                if(radial<=1e-5F)continue;
                std::size_t hit=0;
                const auto boundary=radius(wall,{0,q[1],0},{q[0]/radial,0,q[2]/radial},outer_mask,&hit);
                if(!boundary)continue; // exact inner missing-ray gate still applies
                const float need=std::max(0.F,radial+s.clearance-*boundary);
                if(need<1e-5F)continue;
                for(unsigned v=0;v<3;++v)
                {
                    // Use only this ray's touched shell face. Later iterations
                    // recompute the actual barycentric shell, not a proxy.
                    const auto index=gids[outer[3*hit+v]];
                    requested[index]=std::max(requested[index],need);
                }
            }
            // Vertex rays alone can miss an interior triangle crossing.
            // Use the actual alpha-tested pair identity to seed the touched
            // outer face by one signed clearance increment, not an unrelated
            // global inflation. Re-query and audit the real surface each sweep.
            const auto between=MeasureGarmentSurfaceContactPairs(candidate,uv,outer,upper,outer_mask);
            if(!between)return fail("invalid-outer-inner-pairs");
            for(auto pair:*between)
            {
                const auto k=std::size_t(pair&0xffffffffU);
                for(unsigned v=0;v<3;++v)
                {
                    const auto gid=gids[outer[3*k+v]];
                    requested[gid]=std::max(requested[gid],s.clearance);
                }
            }
            for(std::size_t i=0;i<groups.size();++i)
            {
                auto& g=groups[i];const float target=std::min(g.cap,g.move+requested[i]);
                if(target>g.move+1e-6F){g.move=target;changed=true;}
            }
            if(!changed)break;
            std::priority_queue<std::pair<float,std::size_t>> queue;
            for(std::size_t i=0;i<groups.size();++i)if(groups[i].move>0.F)queue.emplace(groups[i].move,i);
            while(!queue.empty())
            {
                auto [v,i]=queue.top();queue.pop();
                if(v!=groups[i].move)continue;
                for(auto [j,len]:edges[i])
                {
                    auto& g=groups[j];const float target=std::min(g.cap,v-s.max_gradient*len);
                    if(target>g.move+1e-6F){g.move=target;queue.emplace(target,j);}
                }
            }
            for(const auto& g:groups)if(g.move>0.F)
                for(auto id:g.ids)candidate[id]=add(original[id],mul(g.direction,g.move));
        }
        // Project against real posed edge lengths, not only the scalar
        // rest-space slope. A curved shell or a skinned pre-strained edge
        // can exceed the quality gate despite smooth radial requests.
        const auto total=[](const OuterGroup& g){return add(mul(g.direction,g.move),g.relax);};
        const auto magnitude=[](V v){return std::sqrt(dot(v,v));};
        const auto apply_outer=[&](){
            candidate=original;
            for(const auto& g:groups)if(magnitude(total(g))>0.F)
                for(auto id:g.ids)candidate[id]=add(original[id],total(g));
        };
        const auto project_edges=[&](){
            std::size_t reductions=0;
            for(auto& g:groups)g.relax={};
            for(unsigned sweep=0;sweep<4;++sweep)
            {
                bool changed=false;
                for(std::size_t k=0;k<outer.size();k+=3)for(unsigned e=0;e<3;++e)
                {
                    const auto i=outer[k+e],j=outer[k+(e+1)%3];auto& a=groups[gids[i]];auto& b=groups[gids[j]];
                    if(a.move<=1e-7F&&b.move<=1e-7F)continue;
                    const auto base=sub(rest[i],rest[j]);const float len=std::sqrt(dot(base,base));
                    if(len<=1e-6F)continue;
                    const auto strain=[&](float f){
                        const auto d=sub(add(original[i],mul(a.direction,a.move*f)),add(original[j],mul(b.direction,b.move*f)));
                        return std::abs(std::sqrt(dot(d,d))/len-1.F);
                    };
                    // Projection target leaves a small numeric margin under
                    // the unchanged absolute acceptance threshold .5.
                    if(strain(1.F)<.485F)continue;
                    if(strain(0.F)>=.485F)continue; // originally high; exact final gate decides.
                    float lo=0.F,hi=1.F;
                    for(unsigned step=0;step<16;++step)
                    {
                        const float mid=.5F*(lo+hi);
                        if(strain(mid)<.485F)lo=mid;else hi=mid;
                    }
                    if(lo<.99999F)
                    {
                        a.move*=lo;if(&a!=&b)b.move*=lo;
                        ++reductions;changed=true;
                    }
                }
                if(!changed)break;
            }
            apply_outer();
            // A pre-strained skinned edge can be infeasible for pure radial
            // scaling (real waist edge measured .538 even before compliance).
            // Permit small local tangential relaxation in the same signed
            // displacement budget; preserve the radial component exactly.
            const auto tangent=[&](const OuterGroup& g,V delta){
                V q=add(g.relax,sub(delta,mul(g.direction,dot(delta,g.direction))));
                const float bound=std::min(.005F,std::sqrt(std::max(0.F,g.cap*g.cap-g.move*g.move)));
                const float len=magnitude(q);
                return len>bound&&len>1e-8F?mul(q,bound/len):q;
            };
            std::size_t tangents=0;
            for(unsigned sweep=0;sweep<6;++sweep)
            {
                bool changed=false;
                for(std::size_t k=0;k<outer.size();k+=3)for(unsigned e=0;e<3;++e)
                {
                    const auto i=outer[k+e],j=outer[k+(e+1)%3];
                    auto& a=groups[gids[i]];auto& b=groups[gids[j]];
                    // The final audit covers every edge of each displaced
                    // face, including the opposite edge whose endpoints did
                    // not request radial motion. Apply identical scope here.
                    const auto& opposite=groups[gids[outer[k+(e+2)%3]]];
                    if(&a==&b||(magnitude(total(a))<=1e-7F&&magnitude(total(b))<=1e-7F&&
                        magnitude(total(opposite))<=1e-7F))continue;
                    const float len=magnitude(sub(rest[i],rest[j]));
                    const V d=sub(candidate[j],candidate[i]);const float current=magnitude(d);
                    if(len<=1e-6F||current<=1e-6F)continue;
                    const float target=std::clamp(current,.515F*len,1.485F*len);
                    if(std::abs(current-target)<1e-6F)continue;
                    const bool can_a=a.cap>a.move+1e-6F,can_b=b.cap>b.move+1e-6F;
                    if(!can_a&&!can_b)continue;
                    const V delta=mul(d,(current-target)/current*(can_a&&can_b?.5F:1.F));
                    const auto ta=can_a?tangent(a,delta):a.relax;
                    const auto tb=can_b?tangent(b,mul(delta,-1.F)):b.relax;
                    const auto pa=add(candidate[i],sub(ta,a.relax)),pb=add(candidate[j],sub(tb,b.relax));
                    if(std::abs(magnitude(sub(pb,pa))-len)+1e-7F>=std::abs(current-len))continue;
                    a.relax=ta;b.relax=tb;
                    for(auto id:a.ids)candidate[id]=add(original[id],total(a));
                    for(auto id:b.ids)candidate[id]=add(original[id],total(b));
                    ++tangents;changed=true;
                }
                if(!changed)break;
            }
            if(reductions||tangents)std::fprintf(stderr,"GarmentOuterEdgeProjection,%zu,%zu\n",reductions,tangents);
        };
        // Existing outer/skin intersections may be authored beneath a
        // cutout garment. Do not introduce a different triangle pair,
        // even if the total count stays unchanged. Project newly colliding
        // outer triangles back into a zero-displacement active set and
        // propagate an upper slope bound outward over their welded neighbors.
        for(unsigned attempt=0;attempt<4;++attempt)
        {
            project_edges();
            const auto pairs=MeasureGarmentSurfaceContactPairs(candidate,uv,body,outer,body_mask);
            if(!pairs)return fail("invalid-outer-active-set");
            std::vector<std::uint64_t> added;
            std::ranges::set_difference(*pairs,*outer_body_ids,std::back_inserter(added));
            if(added.empty())break;
            std::size_t frozen=0;
            using Bound=std::pair<float,std::size_t>;
            std::priority_queue<Bound,std::vector<Bound>,std::greater<Bound>> queue;
            for(auto pair:added)
            {
                const auto k=std::size_t(pair>>32);
                for(unsigned v=0;v<3;++v)
                {
                    const auto j=gids[outer[3*k+v]];
                    auto& g=groups[j];
                    if(magnitude(total(g))<=1e-7F)continue;
                    g.cap=g.move=0.F;g.relax={};++frozen;queue.emplace(0.F,j);
                }
            }
            std::fprintf(stderr,"GarmentOuterPairActiveSet,%u,%zu,%zu\n",attempt,added.size(),frozen);
            if(!frozen)break;
            while(!queue.empty())
            {
                auto [v,i]=queue.top();queue.pop();
                if(v!=groups[i].move)continue;
                for(auto [j,len]:edges[i])
                {
                    auto& g=groups[j];const float bound=v+s.max_gradient*len;
                    if(bound+1e-7F<g.move){g.move=bound;queue.emplace(bound,j);}
                }
            }
            apply_outer();
        }
        UnderGarmentLayerResult audit{};
        for(const auto& g:groups)if(magnitude(total(g))>0.F){audit.outer_moved+=g.ids.size();audit.max_outward=std::max(audit.max_outward,magnitude(total(g)));}
        auto inner_settings=s;inner_settings.max_outward=0.F;
        auto result=ResolveUnderGarmentLayerImpl(candidate,rest,uv,outer,body,inner,outer_mask,body_mask,pelvis,axes,inner_settings,reason,body_repair,true);
        if(!result)return {};
        result->outer_moved=audit.outer_moved;result->max_outward=audit.max_outward;
        result->upper_pairs_before=*initial_upper;
        result->outer_body_before=*outer_body;
        const auto final_body=MeasureGarmentSurfaceContacts(candidate,uv,body,outer,body_mask);
        const auto final_ids=MeasureGarmentSurfaceContactPairs(candidate,uv,body,outer,body_mask);
        if(!final_body||!final_ids)return fail("invalid-coupled-body");
        result->outer_body_after=*final_body;
        const bool no_new_body=std::ranges::includes(*outer_body_ids,*final_ids)&&*final_body<=*outer_body;
        for(std::size_t k=0;k<outer.size();k+=3)
        {
            const auto a=outer[k],b=outer[k+1],c=outer[k+2];
            if(original[a]==candidate[a]&&original[b]==candidate[b]&&original[c]==candidate[c])continue;
            for(unsigned e=0;e<3;++e)
            {
                const auto i=outer[k+e],j=outer[k+(e+1)%3];
                const auto v=sub(rest[i],rest[j]),w=sub(candidate[i],candidate[j]);
                const float len=std::sqrt(dot(v,v));if(len<=1e-6F)continue;
                const float strain=std::abs(std::sqrt(dot(w,w))/len-1.F);
                if(!std::isfinite(strain))return fail("invalid-coupled-edge");
                if(strain>result->outer_edge_after)result->outer_edge_after=strain;
                if(strain>=.5F)
                {
                    const auto before=sub(original[i],original[j]);
                    std::fprintf(stderr,"GarmentOuterBadEdge,%u,%u,restLen=%.8g,restY=%.8g/%.8g,before=%.8g,after=%.8g\n",
                        i,j,len,rest[i][1],rest[j][1],std::abs(std::sqrt(dot(before,before))/len-1.F),strain);
                }
            }
            const auto p=cross(sub(original[b],original[a]),sub(original[c],original[a]));
            const auto q=cross(sub(candidate[b],candidate[a]),sub(candidate[c],candidate[a]));
            const auto p2=dot(p,p),q2=dot(q,q);
            if(p2<1e-20F&&q2<1e-20F)continue;
            if(dot(p,q)<=0.F)++result->outer_flipped;
            if(q2<p2*.09F||q2>p2*9.F)++result->outer_area_outside;
        }
        result->accepted=result->accepted&&no_new_body&&result->outer_edge_after<.5F&&
            !result->outer_flipped&&!result->outer_area_outside;
        if(result->accepted)std::copy(candidate.begin(),candidate.end(),posed.begin());
        else if(reason&&!no_new_body)*reason="coupled-outer-body";
        else if(reason&&result->outer_edge_after>=.5F)*reason="coupled-outer-strain";
        else if(reason&&(result->outer_flipped||result->outer_area_outside))*reason="coupled-outer-area";
        return result;
    }
    UnderGarmentLayerResult r{};r.vertices=active.size();r.covered_triangles=upper.size()/3;
    auto before=MeasureGarmentSurfaceContacts(posed,uv,outer,upper,outer_mask);
    auto body_before=MeasureGarmentSurfaceContacts(posed,uv,body,inner,body_mask);
    if(!before||!body_before)return fail("invalid-initial-contact");
    r.upper_pairs_before=*before;r.body_pairs_before=*body_before;
    std::vector<V> local;local.reserve(posed.size());
    for(auto x:posed){auto v=sub(x,pelvis);local.push_back({dot(v,axes[0]),dot(v,axes[1]),dot(v,axes[2])});}
    const auto wall=triangles(local,uv,outer),skin=triangles(local,uv,body);
    // Solve a bounded smooth inward displacement field over welded source
    // vertices. Merely clamping crossing vertices created unacceptable edge
    // strain at the waist seam. Propagate the required inward displacement
    // over a signed transition region with a Lipschitz slope bound;
    // never move lower/free hem geometry or push inside body clearance.
    struct Group {std::vector<I> ids;V direction{};float radius{},required{},minimum{},limit{};bool eligible=false,covered=false,body_limited=false;};
    std::map<std::array<long,3>,std::size_t> lookup;
    std::vector<Group> groups;std::vector<std::size_t> group_id(posed.size(),SIZE_MAX);
    std::set<I> all_inner(inner.begin(),inner.end());
    for(auto id:all_inner)
    {
        std::array<long,3> key{std::lround(rest[id][0]*1e6F),std::lround(rest[id][1]*1e6F),std::lround(rest[id][2]*1e6F)};
        auto [entry,new_group]=lookup.try_emplace(key,groups.size());
        if(new_group)groups.emplace_back();
        auto& g=groups[entry->second];g.ids.push_back(id);group_id[id]=entry->second;
        g.eligible|=rest[id][1]>=s.rest_min_height-s.transition_metres;
        g.covered|=active.contains(id);
    }
    std::vector<std::vector<std::pair<std::size_t,float>>> edges(groups.size());
    for(std::size_t k=0;k<inner.size();k+=3)for(unsigned e=0;e<3;++e)
    {
        const auto i=inner[k+e],j=inner[k+(e+1)%3];
        const auto a=group_id[i],b=group_id[j];
        if(a==b)continue;
        const auto d=sub(rest[i],rest[j]);const float length=std::sqrt(dot(d,d));
        if(!std::isfinite(length)||length<1e-6F)return fail("invalid-weld-edge");
        edges[a].emplace_back(b,length);edges[b].emplace_back(a,length);
    }
    std::priority_queue<std::pair<float,std::size_t>> queue;
    std::vector<V> next(posed.begin(),posed.end());
    for(std::size_t i=0;i<groups.size();++i)
    {
        auto& g=groups[i];const auto id=g.ids.front();auto q=local[id];
        if(!g.eligible)continue;
        const float d=std::hypot(q[0],q[2]);if(!(d>1e-5F))return fail("invalid-radial-direction");
        for(auto v:g.ids)if(std::hypot(local[v][0]-q[0],local[v][1]-q[1],local[v][2]-q[2])>1e-5F)return fail("split-weld");
        V origin{0,q[1],0},direction{q[0]/d,0,q[2]/d};
        g.direction=direction;g.radius=d;g.limit=std::min(s.max_inward,d-.001F);
        if(auto floor=radius(skin,origin,direction,body_mask)){const float cap=d-*floor-.002F;g.body_limited=cap<g.limit;g.limit=std::min(g.limit,cap);}
        g.limit=std::max(0.F,g.limit);
        if(g.covered)
        {
            auto cap=radius(wall,origin,direction,outer_mask);
            if(!cap){r.missing+=g.ids.size();continue;}
            g.required=g.minimum=std::max(0.F,d-(*cap-s.clearance));
            if(!std::isfinite(g.required)||g.required>g.limit)return fail("insufficient-layer-gap");
            if(g.required>0.F)queue.emplace(g.required,i);
        }
    }
    const float max_slope=s.max_gradient;
    const auto propagate=[&](){
        while(!queue.empty())queue.pop();
        for(std::size_t i=0;i<groups.size();++i)
        {
            groups[i].required=groups[i].minimum;
            if(groups[i].required>0.F)queue.emplace(groups[i].required,i);
        }
        while(!queue.empty())
        {
            auto [current,i]=queue.top();queue.pop();
            if(current!=groups[i].required)continue;
            for(const auto& [j,edge]:edges[i])
            {
                float need=current-max_slope*edge;
                if(need<=groups[j].required+1e-7F)continue;
                // Project optional smooth propagation to signed feasible space.
                if(need>groups[j].limit){++r.smoothing_limited;need=groups[j].limit;}
                if(need<=groups[j].required+1e-7F)continue;
                groups[j].required=need;queue.emplace(need,j);
            }
        }
        std::copy(posed.begin(),posed.end(),next.begin());
        r.moved=0;r.max_inward=0.F;
        for(const auto& g:groups)if(g.required>0.F)
        {
            const auto move=mul(add(mul(axes[0],g.direction[0]),mul(axes[2],g.direction[2])),-g.required);
            for(auto v:g.ids)next[v]=add(posed[v],move);
            r.moved+=g.ids.size();r.max_inward=std::max(r.max_inward,g.required);
        }
    };
    propagate();
    auto after=MeasureGarmentSurfaceContacts(next,uv,outer,upper,outer_mask);
    auto body_after=MeasureGarmentSurfaceContacts(next,uv,body,inner,body_mask);
    if(!after||!body_after)return fail("invalid-final-contact");
    // A triangle can cross the body even though each vertex ray is safe.
    // Mark the exact contact triangles and cap only unnecessary inward
    // smoothing, never the mandatory signed outer-layer clearance. The
    // final body/upper audits and edge/flip quality remain mandatory.
    for(unsigned attempt=0;attempt<3&&*body_after;++attempt)
    {
        auto hits=MeasureGarmentSurfaceContactTriangles(next,uv,body,inner,body_mask);
        if(!hits)return fail("invalid-contact-active-set");
        bool changed=false;
        for(auto k:*hits)for(unsigned v=0;v<3;++v)
        {
            auto& g=groups[group_id[inner[3*std::size_t(k)+v]]];
            if(g.required<=g.minimum+1e-6F)continue;
            const float limit=std::max(g.minimum,.5F*(g.minimum+g.required));
            if(limit<g.limit){g.limit=limit;changed=true;}
        }
        if(!changed)break;
        propagate();
        after=MeasureGarmentSurfaceContacts(next,uv,outer,upper,outer_mask);
        body_after=MeasureGarmentSurfaceContacts(next,uv,body,inner,body_mask);
        if(!after||!body_after)return fail("invalid-active-set-audit");
    }
    if(*body_after && body_repair)
    {
        // Inner/outer layer projection is not enough: a triangle may contact
        // the body between its individually safe radial vertices. Repair
        // with the exact existing signed body triangle solver, then re-audit
        // the upper layer and total final mesh. No alternating unbounded
        // solver and no unverified candidate publication.
        r.body_repair_initial=*body_after;
        const auto pre_repair=next;
        auto repaired=next;
        const auto fix=ResolveGarmentContacts(repaired,rest,uv,body,inner,body_mask,
            body_repair->bind_pelvis,axes,body_repair->thighs,body_repair->settings);
        if(!fix)return fail("body-repair-invalid");
        r.body_repair_remaining=fix->remaining_pairs;
        if(!fix->remaining_pairs)
        {
            const auto smooth=SmoothUnderLayerBodyCorrection(repaired,pre_repair,rest,uv,body,inner,body_mask,
                body_repair->settings,s.max_gradient);
            if(!smooth)return fail("body-repair-smooth-invalid");
            const auto upper_check=MeasureGarmentSurfaceContacts(repaired,uv,outer,upper,outer_mask);
            const auto body_check=MeasureGarmentSurfaceContacts(repaired,uv,body,inner,body_mask);
            if(!upper_check||!body_check)return fail("body-repair-audit-invalid");
            // Keep repaired geometry only when both independent layer
            // contacts clear; the edge/flip/area gate below is still mandatory.
            r.body_repair_remaining=*body_check;
            bool retains_clearance=true;
            for(auto id:active)
            {
                const auto v=sub(repaired[id],pelvis);
                V q{dot(v,axes[0]),dot(v,axes[1]),dot(v,axes[2])};
                const auto d=std::hypot(q[0],q[2]);
                if(!(d>1e-5F)){retains_clearance=false;break;}
                const auto cap=radius(wall,{0,q[1],0},{q[0]/d,0,q[2]/d},outer_mask);
                if(!cap||d>*cap-s.clearance+1e-5F){retains_clearance=false;break;}
            }
            if(!*upper_check&&!*body_check&&retains_clearance){next=std::move(repaired);after=upper_check;body_after=body_check;}
        }
    }
    // Coupled mode only: when exact pair constraints already pass but a
    // very short inner seam edge is overstrained, relax its tangential
    // component within the original signed transition and displacement
    // bound. Preserve the necessary inward projection, then re-audit all
    // active radial rays, both exact contact surfaces and final mesh quality.
    if(coupled_inner&&!*after&&!*body_after)
    {
        const auto len=[](V v){return std::sqrt(dot(v,v));};
        const auto baseline=next;
        const auto max_strain=[&](std::span<const V> p){
            float worst=0.F;
            for(std::size_t k=0;k<inner.size();k+=3)for(unsigned e=0;e<3;++e)
            {
                const auto a=inner[k+e],b=inner[k+(e+1)%3];const auto l=len(sub(rest[a],rest[b]));
                if(l>1e-6F)worst=std::max(worst,std::abs(len(sub(p[a],p[b]))/l-1.F));
            }return worst;
        };
        if(max_strain(baseline)>=.5F)
        {
            std::vector<V> trial=baseline,relax(groups.size());
            const auto tangent=[&](std::size_t g,V delta){
                const auto& v=groups[g];const auto n=add(mul(axes[0],v.direction[0]),mul(axes[2],v.direction[2]));
                V q=add(relax[g],sub(delta,mul(n,dot(delta,n))));
                const auto l=len(q);if(l>.003F)q=mul(q,.003F/l);
                for(auto id:v.ids)if(len(sub(add(baseline[id],q),posed[id]))>s.max_inward)return relax[g];
                return q;
            };
            std::size_t adjusted=0;
            for(unsigned sweep=0;sweep<6;++sweep)
            {
                bool changed=false;
                for(std::size_t k=0;k<inner.size();k+=3)for(unsigned e=0;e<3;++e)
                {
                    const auto a=inner[k+e],b=inner[k+(e+1)%3];const auto ga=group_id[a],gb=group_id[b];
                    if(ga==gb)continue;
                    const float rest_len=len(sub(rest[a],rest[b]));const auto d=sub(trial[b],trial[a]);const float current=len(d);
                    if(rest_len<=1e-6F||current<=1e-6F)continue;
                    const float target=std::clamp(current,.515F*rest_len,1.485F*rest_len);
                    if(std::abs(current-target)<1e-6F)continue;
                    const bool ca=groups[ga].eligible,cb=groups[gb].eligible;
                    if(!ca&&!cb)continue;
                    const auto delta=mul(d,(current-target)/current*(ca&&cb?.5F:1.F));
                    const auto x=ca?tangent(ga,delta):relax[ga],y=cb?tangent(gb,mul(delta,-1.F)):relax[gb];
                    const auto pa=add(trial[a],sub(x,relax[ga])),pb=add(trial[b],sub(y,relax[gb]));
                    if(std::abs(len(sub(pb,pa))-rest_len)+1e-7F>=std::abs(current-rest_len))continue;
                    relax[ga]=x;relax[gb]=y;
                    for(auto i:groups[ga].ids)trial[i]=add(baseline[i],x);
                    for(auto i:groups[gb].ids)trial[i]=add(baseline[i],y);
                    ++adjusted;changed=true;
                }
                if(!changed)break;
            }
            bool retains=true;
            for(auto id:active)
            {
                const auto v=sub(trial[id],pelvis);V q{dot(v,axes[0]),dot(v,axes[1]),dot(v,axes[2])};
                const auto d=std::hypot(q[0],q[2]);if(d<=1e-5F){retains=false;break;}
                const auto cap=radius(wall,{0,q[1],0},{q[0]/d,0,q[2]/d},outer_mask);
                if(!cap||d>*cap-s.clearance+1e-5F){retains=false;break;}
            }
            const auto u=MeasureGarmentSurfaceContacts(trial,uv,outer,upper,outer_mask);
            const auto b=MeasureGarmentSurfaceContacts(trial,uv,body,inner,body_mask);
            if(!u||!b)return fail("invalid-inner-tangent-audit");
            const auto quality=max_strain(trial);
            std::fprintf(stderr,"GarmentInnerTangent,%zu,%.8g,%.8g,%zu,%zu,%d\n",adjusted,max_strain(baseline),quality,*u,*b,int(retains));
            if(retains&&!*u&&!*b&&quality<.5F){next=std::move(trial);after=u;body_after=b;}
        }
    }
    r.upper_pairs_after=*after;r.body_pairs_after=*body_after;
    // Preserve authored mesh quality as well as contact. Test all final
    // rendered inner edges against rest and reject orientation/area failure
    // on every changed triangle. Do not use the old cage strain as a proxy.
    std::array<I,2> worst_edge{};float worst_rest=0.F;
    for(std::size_t k=0;k<inner.size();k+=3)
    {
        const auto a=inner[k],b=inner[k+1],c=inner[k+2];
        for(unsigned v=0;v<3;++v)
        {
            auto i=inner[k+v],j=inner[k+(v+1)%3];
            auto base=sub(rest[i],rest[j]),prev=sub(posed[i],posed[j]),now=sub(next[i],next[j]);
            float length=std::sqrt(dot(base,base));
            if(length<=1e-6F)continue;
            const float s0=std::abs(std::sqrt(dot(prev,prev))/length-1.F);
            const float s1=std::abs(std::sqrt(dot(now,now))/length-1.F);
            if(!std::isfinite(s0)||!std::isfinite(s1))return fail("invalid-edge-strain");
            r.max_edge_strain_before=std::max(r.max_edge_strain_before,s0);
            if(s1>r.max_edge_strain_after){r.max_edge_strain_after=s1;worst_edge={i,j};worst_rest=length;}
        }
        if(posed[a]==next[a]&&posed[b]==next[b]&&posed[c]==next[c])continue;
        auto n0=cross(sub(posed[b],posed[a]),sub(posed[c],posed[a]));
        auto n1=cross(sub(next[b],next[a]),sub(next[c],next[a]));
        const auto a0=dot(n0,n0),a1=dot(n1,n1);
        if(!std::isfinite(a0)||!std::isfinite(a1))return fail("invalid-triangle-area");
        if(a0<1e-20F&&a1<1e-20F)continue;
        if(dot(n0,n1)<=0.F)++r.flipped;
        if(a1<a0*.09F||a1>a0*9.F)++r.area_outside;
    }
    // Diagnostic result is returned even on an explicitly rejected candidate;
    // final positions change only for complete upper clearance and no body regression.
    if(!r.missing&&!r.upper_pairs_after&&!r.body_pairs_after&&!r.flipped&&!r.area_outside&&r.max_edge_strain_after<.5F){std::copy(next.begin(),next.end(),posed.begin());r.accepted=true;}
    if(!r.accepted&&r.max_edge_strain_after>=.5F)
        std::fprintf(stderr,"GarmentLayerWorstEdge,%u,%u,restLen=%.8g,restY=%.8g/%.8g,before=%.8g,after=%.8g\n",
            worst_edge[0],worst_edge[1],worst_rest,rest[worst_edge[0]][1],rest[worst_edge[1]][1],r.max_edge_strain_before,r.max_edge_strain_after);
    if(reason&&!r.accepted)
        *reason=r.missing?"missing-outer-shell":r.upper_pairs_after?"upper-residual":r.body_pairs_after?"body-residual":r.flipped?"triangle-flip":r.area_outside?"triangle-area":"edge-strain";
    return r;
}
std::optional<UnderGarmentLayerResult> ResolveUnderGarmentLayer(
    std::span<V> posed,std::span<const V> rest,std::span<const U> uv,
    std::span<const I> outer,std::span<const I> body,std::span<const I> inner,
    const GarmentContactMask& outer_mask,const GarmentContactMask& body_mask,
    const V& pelvis,const std::array<V,3>& axes,UnderGarmentLayerSettings s,std::string_view* reason,const UnderLayerBodyRepair* body_repair)
{
    return ResolveUnderGarmentLayerImpl(posed,rest,uv,outer,body,inner,outer_mask,body_mask,pelvis,axes,s,reason,body_repair,false);
}
}
