// Diagnostic fixture only: express the *current* automatic proxy as an
// explicit periodic cage, deriving exact signed source IDs afresh. This is
// not a new artist garment or a shortcut for approval of another topology.
#include "native_project.h"
#include "native_garment_proxy.h"
#include <json.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>

using J=nlohmann::ordered_json;
void Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
int main(int argc,char** argv){
    try{
        Need(argc==2,"Original signed single-physical-garment Project path required");
        std::string error;auto p=LoadNativeProject(argv[1],error);Need(bool(p),error);
        Need(p->character&&p->character->garment_contacts.size()==1,"Expected original single cloth");
        const auto& asset=*p->character;const auto& g=asset.garment_contacts.front();
        Need(g.jolt_cloth&&!g.jolt_authored_cage&&!g.jolt_waist_follow_nodes.empty(),"Expected original automatic cage with named waist guide");
        const auto prim=std::ranges::find_if(asset.primitives,[&](const auto& x){return x.vertex_stream==g.stream;});
        Need(prim!=asset.primitives.end(),"Missing shared physical stream");
        const auto& source=asset.vertex_streams.at(g.stream);const auto& skin=asset.skins.at(prim->skin);
        using V=fate::npr::ContactVec3;
        std::vector<V> rest;for(const auto& x:source){auto v=SkinPosition(x,skin,asset.bind_world);Need(bool(v),"Rest skin failed");rest.push_back(*v);}
        const auto& o=asset.bind_world[g.pelvis];auto proxy=fate::npr::GarmentProxy::Build(rest,g.garment_indices,{o[12],o[13],o[14]});
        Need(bool(proxy),"Existing automatic proxy construction failed");
        auto ids=g.garment_indices;std::ranges::sort(ids);ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
        // Merge exact UV-split coincident copies only when all skin rows
        // agree. Duplicate copies contribute identical displacement.
        struct Row{std::uint32_t id;std::size_t count;};std::map<V,Row> top;
        for(auto id:ids)if(rest.at(id)[1]>=g.settings.waist_height){
            const auto& v=source.at(id);
            for(unsigned i=0;i<4;++i)if(v.weights[i]>0.F)Need(std::ranges::find(g.jolt_waist_follow_nodes,skin.at(v.joints[i]).node)!=g.jolt_waist_follow_nodes.end(),"Original named waist ownership changed");
            auto [it,inserted]=top.try_emplace(rest.at(id),Row{id,1});
            if(!inserted){const auto& before=source.at(it->second.id);Need(before.joints==v.joints&&before.weights==v.weights,"Coincident waist split has different named skin weights");++it->second.count;}
        }
        Need(!top.empty()&&top.size()<=128,"Fixture top-guide cardinality exceeds explicit pin source budget");
        J pins=J::array();
        for(std::size_t cv=0;cv<proxy->rest.size();++cv){
            const auto& r=proxy->rest[cv];if(r[1]<g.settings.waist_height)continue;
            double total=0;std::vector<std::pair<std::uint32_t,double>> weights;
            for(const auto& [v,row]:top){double dx=v[0]-r[0],dy=v[1]-r[1],dz=v[2]-r[2];double weight=double(row.count)*std::exp(-(dx*dx+dy*dy+dz*dz)/(2.*.035*.035));weights.emplace_back(row.id,weight);total+=weight;}
            Need(total>1e-6,"Original waist guide mass is empty");
            J weighted=J::array();for(const auto& [id,w]:weights)if(w>0)weighted.push_back(J::array({id,w/total}));
            pins.push_back(J::array({cv,std::move(weighted)}));
        }
        Need(!pins.empty()&&pins.size()<proxy->rest.size(),"Original waist needs only a subset of cage pins");
        J cage={{"vertices",proxy->rest},{"triangles",proxy->triangles},{"pins",pins},{"max_binding_distance_metres",.12},{"periodic_grid",J::array({proxy->rings,proxy->sectors})}};
        std::cout<<cage.dump(2)<<'\n';return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
