#include "native_project.h"

#include <algorithm>
#include <iostream>

int main(int argc,char** argv)
{
    if(argc!=3)return 1;
    std::string error;
    const auto project=LoadNativeProject(argv[1],error);
    if(std::string_view(argv[2])=="reject")
    {
        if(project)
        {
            std::cerr<<"Reserved authored expression was accepted as a camera morph\n";
            return 2;
        }
        if(error.find("Camera morph cannot target a reserved Fate expression")==std::string::npos)
        {
            std::cerr<<"Unexpected rejection: "<<error<<'\n';
            return 3;
        }
        std::cout<<error<<'\n';
        return 0;
    }
    if(!project||!project->character)
    {
        std::cerr<<error<<'\n';return 4;
    }
    const auto& character=*project->character;
    const auto p=std::ranges::find_if(character.primitives,[&](const auto& primitive){
        return character.node_names.at(primitive.node)=="Fate_AuthoredFace";
    });
    if(p==character.primitives.end()||character.expressions.size()!=2||p->camera_morphs.size()!=1||
        p->morph_targets.at(p->camera_morphs.front().target).name!="FATE_CAM_Test"||
        CameraMorphWeight(p->camera_morphs.front(),{0,0,1})<=0.F)return 5;
    std::cout<<"Distinct explicit camera corrective remains loadable alongside v3 expression data\n";
    return 0;
}
