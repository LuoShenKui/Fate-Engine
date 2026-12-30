#include "native_original_character_cook.h"
#include <picosha2.h>
#include <algorithm>
#include <array>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>

int main(int argc,char** argv)
{
    if(argc!=3)return 1;
    const auto mode=std::string_view(argv[2]);
    std::ifstream input(argv[1],std::ios::binary);
    if(!input)return 2;
    const std::string raw(std::istreambuf_iterator<char>{input},{});
    std::string error;
    auto asset=LoadSkinnedCharacterBytes(raw,error);
    if(mode=="reject"){
        if(asset||error.empty())return 3;
        std::cout<<"Rejected: "<<error<<'\n';
        return 0;
    }
    if(!asset){std::cerr<<error<<'\n';return 4;}
    const bool legacy=mode=="legacy";
    if(legacy?!asset->expressions.empty():asset->expressions.size()!=2)return 5;
    NativeProject project;
    project.character=std::make_shared<const SkinnedCharacter>(*asset);
    project.character_runtime_sha256=picosha2::hash256_hex_string(raw.begin(),raw.end());
    auto cooked=CookOriginalCharacterGlb(project,raw,error);
    if(!cooked){std::cerr<<error<<'\n';return 6;}
    auto result=LoadSkinnedCharacterBytes(cooked->glb,error);
    if(!result){std::cerr<<error<<'\n';return 7;}
    if(result->expressions.size()!=asset->expressions.size())return 8;
    if(legacy){
        for(const auto& p:result->primitives)if(!p.morph_targets.empty())return 9;
        std::cout<<"Original legacy static cook OK\n";return 0;
    }
    const auto face=[&](const SkinnedCharacter& a)->const SkinnedPrimitive*{
        const auto i=std::ranges::find_if(a.primitives,[&](const auto& p){return a.node_names[p.node]=="Fate_AuthoredFace";});
        return i==a.primitives.end()?nullptr:&*i;
    };
    const auto* a=face(*asset);const auto* b=face(*result);
    if(!a||!b||a->morph_targets.size()!=3||b->morph_targets.size()!=2||
        a->morph_targets[0].name!="FATE_ID_Test"||b->morph_targets[0].name!="FATE_EXP_Blink"||
        b->morph_targets[1].name!="FATE_EXP_Smile")return 10;
    // Verify actual native mix samples on both source and cooked mesh,
    // preserving authored deltas despite static target index compaction.
    for(float blink:{0.F,.25F,.5F,1.F})for(float smile:{0.F,.5F,1.F}){
        const std::array mix{CharacterExpressionAmount{"blink",blink},CharacterExpressionAmount{"smile",smile}};
        auto wa=CharacterExpressionWeights(*asset,*a,mix),wb=CharacterExpressionWeights(*result,*b,mix);
        if(!wa||!wb||*wa!=std::vector<float>{0.F,blink,smile}||*wb!=std::vector<float>{blink,smile})return 11;
        for(std::size_t i=0;i<asset->vertex_streams[a->vertex_stream].size();++i){
            auto x=BlendCharacterVertex(*asset,*a,i,*wa),y=BlendCharacterVertex(*result,*b,i,*wb);
            if(!x||!y||x->position!=y->position||x->normal!=y->normal)return 12;
            const auto neutral=asset->vertex_streams[a->vertex_stream][i].position;
            const bool moved=(i==0&&blink>0.F)||(i==3&&smile>0.F);
            if((x->position!=neutral)!=moved)return 13;
        }
    }
    // A malicious caller cannot alter the in-memory expression binding or source bytes.
    auto changed=*asset;
    changed.expressions.front().binds.front().target=0;
    project.character=std::make_shared<const SkinnedCharacter>(std::move(changed));
    if(CookOriginalCharacterGlb(project,raw,error))return 14;
    auto tampered=raw;tampered.back()^=1;
    if(CookOriginalCharacterGlb(project,tampered,error)||error!="Original source digest mismatch")return 15;
    std::cout<<"Authored blink+smile: 12 native mix states, original/cooked exact, static target indices compacted, tamper rejected\n";
    return 0;
}
