#include "native_edit_session.h"
#include <iostream>
#include <fstream>
#include <iterator>
std::string Bytes(const char* p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv){if(argc!=2)return 1;std::string error;const auto before=Bytes(argv[1]);auto edit=NativeEditSession::Open(argv[1],error);if(!edit)return 2;if(edit->ConfigureOriginalHeight("short",error)||error.empty()||Bytes(argv[1])!=before){std::cerr<<"Re-signed mismatched height accepted or descriptor changed";return 3;}std::cout<<"Rejected signed cross-height physical template: "<<error<<'\n';return 0;}
