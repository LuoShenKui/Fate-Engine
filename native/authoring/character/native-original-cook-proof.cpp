#include "native_original_character_cook.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <filesystem>
int main(int argc,char** argv)
{
    if(argc!=6)return 1;
    std::string error;NativeProjectSource src;auto p=LoadNativeProject(argv[1],error,&src);
    if(!p){std::cerr<<error;return 2;}
    std::ifstream file(argv[2],std::ios::binary);std::string bytes((std::istreambuf_iterator<char>(file)),{});
    auto r=CookOriginalCharacterGlb(*p,bytes,error);
    if(!r){std::cerr<<error<<'\n';return 3;}
    auto tampered=bytes;tampered.back()^=1;
    if(CookOriginalCharacterGlb(*p,tampered,error)||error!="Original source digest mismatch")return 4;
    std::ofstream out(argv[3],std::ios::binary);out<<r->glb;
    std::cout<<r->source_asset_sha256<<'\n'<<r->source_identity_sha256<<'\n'<<r->cooked_sha256<<'\n';
    if(!out)return 5;
    const auto bad=std::filesystem::path(argv[5]).concat("-rejected");
    if(std::filesystem::exists(bad))return 8;
    if(CookOriginalCharacterProject(src,*p,argv[4],bad,error,std::string(64,'0'))||
        std::filesystem::exists(bad)||std::filesystem::exists(std::filesystem::path(bad).concat(".fate-cook-pending")))return 9;
    auto stale=src;stale.project_bytes+=" ";
    if(CookOriginalCharacterProject(stale,*p,argv[4],bad,error)||
        std::filesystem::exists(bad))return 10;
    auto cooked=CookOriginalCharacterProject(src,*p,argv[4],argv[5],error);
    if(!cooked){std::cerr<<error<<'\n';return 6;}
    std::cout<<cooked->string()<<'\n';
    if(CookOriginalCharacterProject(src,*p,argv[4],argv[5],error))return 7;
    return 0;
}
