#include "native_skinned_character.h"

#include <algorithm>
#include <iostream>
#include <string>

namespace
{
constexpr std::string_view metadata=R"({"secondaryAnimation":{
"colliderGroups":[{"node":0,"colliders":[{"offset":{"x":0,"y":0.5,"z":0},"radius":0.25}]}],
"boneGroups":[{"center":-1,"stiffiness":1,"gravityPower":0.4,"dragForce":0.5,"hitRadius":0.02,
"gravityDir":{"x":0,"y":-0.5,"z":0},"bones":[2,3],"colliderGroups":[0]}]}})";

bool DecodeContract()
{
    const auto valid=DecodeNativeVrmSpring(metadata,4);
    if (!valid || valid->bone_groups.size()!=1 || valid->collider_groups.size()!=1) return false;
    const auto& group=valid->bone_groups.front();
    const auto& sphere=valid->collider_groups.front().spheres.front();
    if (group.center || group.roots!=std::vector<std::uint32_t>{2,3} || group.gravity_direction[1]!=-1.F ||
        group.collider_groups!=std::vector<std::uint32_t>{0} || sphere.offset[1]!=.5F || sphere.radius!=.25F) return false;

    const auto replaces_and_rejects=[](std::string_view old_value,std::string_view new_value) {
        std::string candidate(metadata);
        const auto begin=candidate.find(old_value);
        if (begin==std::string::npos) return false;
        candidate.replace(begin,old_value.size(),new_value);
        return !DecodeNativeVrmSpring(candidate,4);
    };
    return !DecodeNativeVrmSpring("{}",4) && !DecodeNativeVrmSpring(metadata,0) &&
        replaces_and_rejects("[2,3]","[2,4]") && replaces_and_rejects("[2,3]","[2,2]") &&
        replaces_and_rejects("[2,3]","[2,18446744073709551615]") && replaces_and_rejects("[2,3]","[2,3.0]") &&
        replaces_and_rejects("\"center\":-1","\"center\":-2") &&
        replaces_and_rejects("\"center\":-1","\"center\":18446744073709551615") &&
        replaces_and_rejects("\"colliderGroups\":[0]","\"colliderGroups\":[1]") &&
        replaces_and_rejects("0.25","-0.25") && replaces_and_rejects("-0.5","0") &&
        !DecodeNativeVrmSpring(std::string(513U*1024U,' '),4);
}
}

int main(int argc,char** argv)
{
    if (!DecodeContract()) { std::cerr<<"VRM spring decode contract failed\n"; return 1; }
    if (argc!=2 && argc!=3) return 2;
    std::string error;
    const auto model=LoadSkinnedCharacter(argv[1],error);
    if (!model) { std::cerr<<error<<'\n'; return 3; }
    if (argc==2)
    {
        if (model->authored_vrm0_springs || model->primitives.empty()) return 4;
        std::cout<<"bounds, malformed indices, and unchanged non-VRM skin passed\n";
        return 0;
    }
    if (std::string_view(argv[2])!="--pinned-shino" || !model->authored_vrm0_springs ||
        !model->faces_negative_z || model->primitives.empty()) return 5;
    const auto& spring=*model->authored_vrm0_springs;
    unsigned roots=0,spheres=0,hair=0,skirt=0;
    for (const auto& group : spring.bone_groups)
        for (const auto root : group.roots)
        {
            ++roots;
            const auto& name=model->node_names.at(root);
            hair+=name.find("Hair")!=std::string::npos;
            skirt+=name.find("Skirt")!=std::string::npos;
        }
    for (const auto& group : spring.collider_groups) spheres+=group.spheres.size();
    std::cout<<"groups="<<spring.bone_groups.size()<<" roots="<<roots<<" collider_groups="<<
        spring.collider_groups.size()<<" spheres="<<spheres<<" hair_roots="<<hair<<" skirt_roots="<<skirt<<'\n';
    return spring.bone_groups.size()==17 && roots==23 && spring.collider_groups.size()==12 &&
        spheres==28 && hair>0 && skirt>0 ? 0 : 6;
}
