#include "native_glb_motion.h"
#include "native_skinned_character.h"
#include <iostream>
int main(int argc,char** argv){
 if(argc!=4)return 1;
 std::string error;
 auto rig=LoadSkinnedCharacter(argv[1],error);
 if(!rig){std::cerr<<error<<'\n';return 2;}
 auto p=StageSameRigMotionAsset(argv[2],argv[3],0,*rig,error);
 if(!p){std::cerr<<error<<'\n';return 3;}
 std::cout<<p->string()<<'\n';return 0;
}
