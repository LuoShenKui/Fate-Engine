#include "native_original_character_cook.h"
#include <picosha2.h>
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>

namespace {
std::string Read(const char* path){
    std::ifstream f(path,std::ios::binary);
    return {std::istreambuf_iterator<char>{f},{}};
}
const SkinnedPrimitive* Mesh(const SkinnedCharacter& a,std::string_view name){
    const auto i=std::ranges::find_if(a.primitives,[&](const auto& p){return a.node_names[p.node]==name;});
    return i==a.primitives.end()?nullptr:&*i;
}
bool SameVertex(const SkinVertex& x,const SkinVertex& y){
    return x.position==y.position&&x.normal==y.normal&&x.uv0==y.uv0&&x.joints==y.joints&&x.weights==y.weights&&
        x.outline_vertex_alpha==y.outline_vertex_alpha&&x.shadow_bias==y.shadow_bias;
}
bool SameRig(const SkinnedCharacter& x,const SkinnedCharacter& y){
    if(x.skins.size()!=y.skins.size())return false;
    for(std::size_t s=0;s<x.skins.size();++s){
        if(x.skins[s].size()!=y.skins[s].size())return false;
        for(std::size_t j=0;j<x.skins[s].size();++j){
            const auto& u=x.skins[s][j];const auto& v=y.skins[s][j];
            if(u.inverse_bind!=v.inverse_bind)return false;
            std::optional<std::uint32_t> a=u.node,b=v.node;
            for(std::size_t i=0;a&&b;++i){
                if(i>=x.node_names.size()||i>=y.node_names.size()||x.node_names[*a]!=y.node_names[*b]||
                    x.bind_local[*a]!=y.bind_local[*b]||x.bind_world[*a]!=y.bind_world[*b])return false;
                a=x.node_parents[*a];b=y.node_parents[*b];
            }
            if(a||b)return false;
        }
    }
    return true;
}
}
int main(int argc,char** argv)
{
    if(argc!=3&&argc!=4)return 1;
    const std::size_t expected_vertices=argc==4?static_cast<std::size_t>(std::stoul(argv[3])):6;
    std::string error;
    auto original=LoadSkinnedCharacterBytes(Read(argv[1]),error);
    const auto art_raw=Read(argv[2]);
    auto art=LoadSkinnedCharacterBytes(art_raw,error);
    if(!original||!art){std::cerr<<error<<'\n';return 2;}
    if(!SameRig(*original,*art)||original->primitives.size()!=art->primitives.size()||art->expressions.size()!=2){
        std::cerr<<"Rig or primitive layout changed\n";return 3;
    }
    const auto* old=Mesh(*original,"Fate_Head_Base_v01");const auto* head=Mesh(*art,"Fate_Head_Base_v01");
    if(!old||!head||original->vertex_streams[old->vertex_stream].size()<=art->vertex_streams[head->vertex_stream].size()||
       art->vertex_streams[head->vertex_stream].size()!=expected_vertices||!head->material||
       art->materials[*head->material].name!="Fate_Head_Skin"||head->morph_targets.size()!=3)return 4;
    for(const auto& v:art->vertex_streams[head->vertex_stream]){
        float head_weight=0.F;
        for(unsigned i=0;i<4;++i)if(art->node_names[art->skins[head->skin][v.joints[i]].node]=="Fate_Head")head_weight+=v.weights[i];
        if(head_weight!=1.F)return 5;
    }
    // Actual unchanged native geometry and skinning of every retained mesh.
    unsigned retained=0;
    for(const auto& p:original->primitives){
        const auto name=original->node_names[p.node];
        if(name=="Fate_Head_Base_v01")continue;
        const auto* q=Mesh(*art,name);
        if(!q||q->indices!=p.indices||!q->material||!p.material||
            original->materials[*p.material].name!=art->materials[*q->material].name||
            q->morph_targets.size()!=p.morph_targets.size())return 6;
        const auto& a=original->vertex_streams[p.vertex_stream];const auto& b=art->vertex_streams[q->vertex_stream];
        if(a.size()!=b.size()||!std::equal(a.begin(),a.end(),b.begin(),SameVertex)){
            std::cerr<<"Retained mesh changed: "<<name<<'\n';return 7;
        }
        for(std::size_t i=0;i<p.morph_targets.size();++i){
            const auto& u=p.morph_targets[i];const auto& v=q->morph_targets[i];
            if(u.name!=v.name||u.default_weight!=v.default_weight||u.position.has_value()!=v.position.has_value()||
                u.normal.has_value()!=v.normal.has_value()||u.tangent.has_value()!=v.tangent.has_value())return 8;
            const auto same=[&](auto a,auto b){return !a||original->morph_delta_streams[*a]==art->morph_delta_streams[*b];};
            if(!same(u.position,v.position)||!same(u.normal,v.normal)||!same(u.tangent,v.tangent))return 9;
        }
        ++retained;
    }
    NativeProject p;
    p.character=std::make_shared<const SkinnedCharacter>(*art);
    p.character_runtime_sha256=picosha2::hash256_hex_string(art_raw.begin(),art_raw.end());
    auto cooked=CookOriginalCharacterGlb(p,art_raw,error);
    if(!cooked){std::cerr<<error<<'\n';return 10;}
    auto reload=LoadSkinnedCharacterBytes(cooked->glb,error);
    if(!reload){std::cerr<<error<<'\n';return 11;}
    if(!SameRig(*art,*reload)||reload->expressions.size()!=2)return 12;
    const auto* h=Mesh(*reload,"Fate_Head_Base_v01");
    if(!h||h->morph_targets.size()!=2)return 13;
    unsigned changed=0;
    for(float blink:{0.F,.25F,.5F,1.F})for(float smile:{0.F,.5F,1.F}){
        const std::array mix{CharacterExpressionAmount{"blink",blink},CharacterExpressionAmount{"smile",smile}};
        const auto wa=CharacterExpressionWeights(*art,*head,mix),wb=CharacterExpressionWeights(*reload,*h,mix);
        if(!wa||!wb)return 14;
        for(std::size_t i=0;i<art->vertex_streams[head->vertex_stream].size();++i){
            const auto x=BlendCharacterVertex(*art,*head,i,*wa),y=BlendCharacterVertex(*reload,*h,i,*wb);
            if(!x||!y||!SameVertex(*x,*y))return 15;
            changed+=x->position!=art->vertex_streams[head->vertex_stream][i].position;
        }
    }
    if(!changed)return 16;
    std::cout<<"Existing skeleton inverse binds/rest hierarchy exact; "<<retained
             <<" retained mesh streams and morphs exact; fresh head "<<expected_vertices<<" vertices, canonical HeadSkin, rigid head skin; "
             <<"authored expression Cook/reload 12 mixes exact, "<<changed<<" moved samples\n";
    return 0;
}
