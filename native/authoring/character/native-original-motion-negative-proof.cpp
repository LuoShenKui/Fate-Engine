#include "native_edit_session.h"
#include <fstream>
#include <iostream>
std::string Bytes(const char* p){std::ifstream s(p,std::ios::binary);return {std::istreambuf_iterator<char>(s),{}};}
int main(int argc,char** argv){
 if(argc<2)return 2;
 for(int i=1;i<argc;++i){
   std::string error;const auto before=Bytes(argv[i]);auto e=NativeEditSession::Open(argv[i],error);
   if(!e){std::cerr<<"Fixture failed too early: "<<argv[i]<<": "<<error<<"\n";return 3;}
   if(e->CharacterOriginalMotions(error)||error.empty()){std::cerr<<"Invalid catalog listed: "<<argv[i]<<"\n";return 4;}
   const auto cause=error;
   if(e->ConfigureOriginalMotion("standard",error)||Bytes(argv[i])!=before){std::cerr<<"Invalid catalog changed descriptor\n";return 5;}
   if(e->CookOriginalCharacterAnimated(error)||Bytes(argv[i])!=before){std::cerr<<"Invalid catalog cooked\n";return 6;}
   std::cout<<argv[i]<<": "<<cause<<" (list/select/cook rejected atomically)\n";
 }return 0;
}
