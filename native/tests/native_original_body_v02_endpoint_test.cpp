#include "native_project.h"
#include "native_character_identity.h"
#include <algorithm>
#include <array>
#include <iostream>

int main(int argc,char** argv){
    if(argc!=3)return 1;
    std::string e;auto old=LoadNativeProject(argv[1],e);
    if(!old||!old->character){std::cerr<<e;return 2;}
    auto candidate=LoadNativeProject(argv[2],e);
    if(!candidate||!candidate->character){std::cerr<<e;return 3;}
    const auto& a=*old->character;const auto& b=*candidate->character;
    const auto body=[](const auto& c)->std::uint32_t{
        const auto p=std::ranges::find_if(c.primitives,[&](const auto& x){return c.node_names[x.node]=="Fate_BaseBody_v01";});
        if(p==c.primitives.end())throw std::runtime_error("Actual original body missing");return p->mesh;
    };
    if(!ValidateBodyGirthIdentityLayout(a,e)||!ValidateBodyGirthIdentityLayout(b,e)){std::cerr<<e;return 4;}
    unsigned accepted=0,rejected=0,differences=0;
    for(const std::string target:{"FATE_ID_BodyWaist","FATE_ID_BodyShoulder","FATE_ID_BodyLegBuild"})
        for(float w:{0.F,.5F,1.F}){
            auto x=a,y=b;std::string ex,ey;
            const std::array sx{CharacterIdentityShape{body(a),target,w}},sy{CharacterIdentityShape{body(b),target,w}};
            const bool ax=ApplyCharacterIdentityShapes(x,sx,ex),by=ApplyCharacterIdentityShapes(y,sy,ey);
            std::cout<<target<<','<<w<<",old="<<ax<<",candidate="<<by<<",old_error="<<ex<<",candidate_error="<<ey<<'\n';
            if(ax!=by)++differences;
            if(ax&&by)++accepted;else ++rejected;
        }
    std::cout<<"Native actual original identity endpoint comparison: accepted "<<accepted<<", rejected "<<rejected<<", changed outcomes "<<differences<<'\n';
    // This does not claim a strict global skin or art pass: any rejected
    // endpoint remains explicit and diagnostic; any regression is failure.
    return differences?5:rejected?6:0;
}
