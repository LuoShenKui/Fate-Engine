#include "native_project.h"
#include "native_original_physical_cloth_gate.h"
#include <iostream>
#include <string_view>

int main(int argc,char** argv)
{
    const bool keyed=argc==3&&std::string_view(argv[2])=="--keyed-ownership";
    if(argc!=2&&!keyed){std::cerr<<"FAIL expected signed cooked Project path frame=-1\n";return 1;}
    std::string error;
    auto p=LoadNativeProject(argv[1],error);
    if(!p){std::cerr<<error<<"\nFAIL signed Project load frame=-1\n";return 1;}
    return VerifyOriginalPhysicalClothProject(*p,keyed);
}
