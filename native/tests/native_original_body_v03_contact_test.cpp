#include "native_project.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <set>

void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Region {
    const SkinnedCharacter& character;
    const CharacterGarmentContact& contact;
    const std::vector<SkinVertex>& vertices;
    const CharacterMaterial& body;
    const CharacterImage& mask;
};
Region Check(const NativeProject& project,std::size_t count){
    Need(project.character&&project.character->garment_contacts.size()==1,"Expected original semantic physical body/garment contact");
    const auto& c=*project.character;
    const auto& g=c.garment_contacts.front();
    const auto& v=c.vertex_streams.at(g.stream);
    const auto& b=c.materials.at(g.body_slot);
    const auto& mask=c.images.at(g.mask_image);
    Need(b.name=="Fate_BaseBody_Neutral"&&b.semantic=="Skin"&&b.base_texcoord==0&&b.base_texture&&
         c.textures.at(*b.base_texture).image==g.mask_image&&b.alpha==CharacterMaterial::Alpha::Mask,
         "Original semantic UV0 masked body resource changed");
    Need(c.materials.at(g.material_slot).name=="Fate_Original_Pleated_Skirt"&&
         c.materials.at(g.material_slot).semantic=="Cloth"&&g.jolt_cloth&&!g.jolt_authored_cage&&!g.under_layer,
         "Expected historical automatic cage/garment contact, no copied numeric cage");
    std::vector<std::uint32_t> expected,garment;
    for(const auto& p:c.primitives){
        if(p.material==g.material_slot){
            Need(p.vertex_stream==g.stream,"Garment outside shared native stream");
            garment.insert(garment.end(),p.indices.begin(),p.indices.end());
        }
        if(p.material!=g.body_slot)continue;
        Need(p.vertex_stream==g.stream&&p.indices.size()%3==0&&p.morph_targets.empty(),"Cook did not produce un-morphed native body shared stream");
        for(std::size_t i=0;i<p.indices.size();i+=3){
            const auto a=v.at(p.indices[i]).position,b0=v.at(p.indices[i+1]).position,c0=v.at(p.indices[i+2]).position;
            if(std::max({a[1],b0[1],c0[1]})>.45F&&std::min({a[1],b0[1],c0[1]})<1.05F&&
               std::min({std::abs(a[0]),std::abs(b0[0]),std::abs(c0[0])})<.23F)
                expected.insert(expected.end(),p.indices.begin()+i,p.indices.begin()+i+3);
        }
    }
    Need(expected==g.body_indices&&expected.size()==count*3&&garment==g.garment_indices,
         "Native physical exact semantic re-selection differs from actual Cooked contact indices");
    std::set<std::uint32_t> garment_owned(garment.begin(),garment.end());
    Need(std::ranges::all_of(expected,[&](auto i){return v.at(i).uv0.has_value()&&!garment_owned.contains(i);})&&
         std::ranges::all_of(garment,[&](auto i){return v.at(i).uv0.has_value();}),"Contact UV0 ownership overlap or missing");
    return {c,g,v,b,mask};
}
int main(int argc,char** argv){
    try{
        Need(argc==3,"Expected prior physical project and new V03 diagnostic");
        std::string e;auto old=LoadNativeProject(argv[1],e);Need(bool(old),e.c_str());
        auto next=LoadNativeProject(argv[2],e);Need(bool(next),e.c_str());
        auto a=Check(*old,1280),b=Check(*next,1792);
        Need(a.mask.media_type==b.mask.media_type&&a.mask.encoded==b.mask.encoded&&
             a.contact.mask_cutoff==b.contact.mask_cutoff&&a.body.alpha_cutoff==b.body.alpha_cutoff,
             "Original collision texture bytes or cutoff changed");
        const auto& x=a.contact;const auto& y=b.contact;
        auto names=[](const Region& z){
            std::vector<std::string> result{z.character.node_names.at(z.contact.pelvis)};
            for(const auto& pair:z.contact.thighs)for(auto n:pair)result.push_back(z.character.node_names.at(n));
            for(auto n:z.contact.jolt_waist_follow_nodes)result.push_back(z.character.node_names.at(n));
            return result;
        };
        Need(names(a)==names(b)&&x.settings.waist_height==y.settings.waist_height&&x.settings.waist_taper==y.settings.waist_taper&&
             x.settings.step_metres==y.settings.step_metres&&x.settings.max_displacement==y.settings.max_displacement&&
             x.settings.max_iterations==y.settings.max_iterations&&x.jolt_follow_presented_pose==y.jolt_follow_presented_pose&&
             x.jolt_vertex_radius_metres==y.jolt_vertex_radius_metres&&x.jolt_max_skin_distance_metres==y.jolt_max_skin_distance_metres&&
             x.hem_max_drop_metres==y.hem_max_drop_metres&&x.jolt_fabric_material==y.jolt_fabric_material,"Original named contact guides or physical controls changed");
        Need(x.garment_indices.size()==y.garment_indices.size(),"Original garment triangle count changed");
        for(std::size_t i=0;i<x.garment_indices.size();++i){
            const auto& u=a.vertices.at(x.garment_indices[i]);const auto& v=b.vertices.at(y.garment_indices[i]);
            Need(u.position==v.position&&u.uv0==v.uv0&&u.joints==v.joints&&u.weights==v.weights&&u.normal==v.normal,
                 "Original signed garment stream semantic corner changed");
        }
        std::cout<<"Actual native Cooked contact body triangles 1280 -> 1792; exact body/garment reselected native indices, "<<
                   y.garment_indices.size()/3<<" unchanged garment triangles; UV0 masked bytes/cutoff and named physical controls exact, no authored numeric cage\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
