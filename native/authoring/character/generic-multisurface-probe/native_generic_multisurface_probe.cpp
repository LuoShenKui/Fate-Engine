// Source-only future test. Original abstract GLBs, no production admission.
#include "native_skinned_character.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string_view>

namespace {
using V=std::array<float,3>;
void Need(bool x,const char* e){if(!x)throw std::runtime_error(e);}
std::uint32_t Find(const SkinnedCharacter& a,std::string_view name){
    const auto i=std::ranges::find(a.node_names,name);
    Need(i!=a.node_names.end()&&std::ranges::count(a.node_names,name)==1,"Exact actual name");
    return static_cast<std::uint32_t>(i-a.node_names.begin());
}
bool Near(const V& a,const V& b){
    for(unsigned k=0;k<3;++k)if(!std::isfinite(a[k])||std::abs(a[k]-b[k])>2e-6F)return false;
    return true;
}
void Probe(const char* path,bool shared){
    std::ifstream file(path,std::ios::binary);Need(bool(file),"Expected fresh abstract GLB");
    const std::string bytes{std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
    std::string error;const auto read=LoadSkinnedCharacterBytes(bytes,error);
    if(!read)throw std::runtime_error(error);
    const auto& a=*read;
    Need(a.node_names.size()==9&&a.skins.size()==(shared?1U:3U)&&a.primitives.size()==3&&
        a.vertex_streams.size()==3&&a.materials.size()==3,"Exact native imported surface/palette/material inventory");
    const auto root=Find(a,"structural:root"),trunk=Find(a,"joint:trunk"),branch=Find(a,"joint:branch"),
        left=Find(a,"joint:left"),right=Find(a,"joint:right"),body=Find(a,"surface:body"),
        ls=Find(a,"surface:left"),rs=Find(a,"surface:right");
    Need(a.node_parents[trunk]==root&&a.node_parents[branch]==trunk&&a.node_parents[left]==trunk&&
         a.node_parents[right]==trunk&&a.node_parents[ls]==body&&a.node_parents[rs]==body,"Actual structural parent and distinct surface hierarchy");
    const std::vector<std::vector<std::uint32_t>> expected_palettes=shared?
        std::vector<std::vector<std::uint32_t>>{{right,branch,left,trunk}}:
        std::vector<std::vector<std::uint32_t>>{{branch,trunk},{left},{right}};
    std::set<std::uint32_t> deform_nodes;
    for(std::size_t i=0;i<a.skins.size();++i){
        const auto& skin=a.skins[i];
        Need(skin.size()==expected_palettes[i].size(),"Exact actual palette size");
        for(std::size_t k=0;k<skin.size();++k){
            Need(skin[k].node==expected_palettes[i][k]&&skin[k].node!=root,"Exact ordered actual deform palette");
            deform_nodes.insert(skin[k].node);
        }
    }
    Need(deform_nodes==std::set<std::uint32_t>{trunk,branch,left,right},"Exact deform-node union, structural root excluded");
    auto pose=a.bind_world;pose[left][14]+=.5F;pose[branch][13]+=.25F;
    const std::array<V,3> local{{{0,0,0},{.25F,0,0},{0,.25F,0}}};
    std::set<std::uint32_t> seen_owners,seen_streams;
    for(const auto& p:a.primitives){
        Need(p.node==body||p.node==ls||p.node==rs,"No unintended mesh owner");
        const unsigned owner=p.node==body?0U:p.node==ls?1U:2U;
        Need(p.skin==(shared?0U:owner)&&p.mesh==owner&&p.material==owner&&
            p.indices==std::vector<std::uint32_t>{0,1,2},"Exact primitive owner and indexed triangle");
        Need(p.vertex_stream<a.vertex_streams.size()&&seen_owners.insert(p.node).second&&
            seen_streams.insert(p.vertex_stream).second,"Exact distinct indexed owner and stream");
        const auto& skin=a.skins[p.skin];const auto& vertices=a.vertex_streams[p.vertex_stream];
        Need(vertices.size()==3,"Exact distinct actual vertex stream");
        for(const auto i:p.indices){
            const auto& v=vertices[i];unsigned active=0;
            std::array<std::uint32_t,4> expected_slots{shared?(owner==0?3U:owner==1?2U:0U):(owner==0?1U:0U),0,0,0};
            std::array<float,4> expected_weights{1.F,0.F,0.F,0.F};
            if(owner==0&&i==1){
                expected_slots=shared?std::array<std::uint32_t,4>{3,1,0,0}:std::array<std::uint32_t,4>{1,0,0,0};
                expected_weights={.5F,.5F,0.F,0.F};
            }
            Need(v.joints==expected_slots&&v.weights==expected_weights,"Exact actual normalized four slots including legal zero padding");
            for(unsigned k=0;k<4;++k){
                Need(v.joints[k]<skin.size(),"Every slot resolves within its actual palette");
                if(v.weights[k]>0){
                    ++active;const auto j=skin[v.joints[k]].node;
                    Need(owner==0?(j==trunk||j==branch):j==(owner==1?left:right),"No foreign positive weight");
                }
            }
            Need(active==(owner==0&&i==1?2U:1U),"Actual rigid vs mixed ownership");
            V expected=local[i];expected[0]+=shared?0.F:owner==0?2.F:owner==1?1.F:3.F;
            const auto neutral=SkinPosition(v,skin,a.bind_world);
            Need(neutral&&Near(*neutral,expected),"Actual inverse bind includes mesh world exactly once");
            if(owner==1)expected[2]+=.5F;
            if(owner==0&&i==1)expected[1]+=.125F;
            const auto moved=SkinPosition(v,skin,pose);
            Need(moved&&Near(*moved,expected),"Actual isolated per-owner displacement without foreign influence");
        }
    }
    Need(seen_owners==std::set<std::uint32_t>{body,ls,rs}&&seen_streams==std::set<std::uint32_t>{0,1,2},"All three actual owners and streams covered exactly once");
    std::cout<<"abstract three-surface import "<<(shared?"shared":"separate")<<" palettes; indexed neutral/pose ownership exact within 2e-6; no human/art/admission\n";
}
}
int main(int argc,char** argv){
    try{Need(argc==3,"Separate and shared abstract GLB paths required");Probe(argv[1],false);Probe(argv[2],true);return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
