#include "native_static_face_companion_verify.h"
#include <iostream>
int main(int argc,char** argv){
    if(argc!=6)return 1;
    std::string error;auto base=ReadNativeStaticCharacterRevisionMetadata(std::filesystem::u8path(argv[1]),argv[2],error);
    if(!base){std::cerr<<error<<'\n';return 2;}
    auto companion=ReadNativeStaticFaceCompanionMetadata(base,std::filesystem::u8path(argv[3]),argv[4],error);
    if(!companion){std::cerr<<error<<'\n';return 3;}
    auto verified=VerifyNativeStaticFaceCompanion(companion,argv[5],error);
    if(!verified){std::cerr<<error<<'\n';return 4;}
    if(!verified->RequiresExternalReview()||verified->DccInterpolationRecomputed()||verified->Base().Asset().AuthoredFaceOwnership()||!verified->MarkedAsset().AuthoredFaceOwnership()||verified->Metadata().MarkerSha256()!=argv[4]||verified->WitnessProof().selected_source_vertices==0)return 5;
    std::cout<<"NATIVE_STATIC_FACE_COMPANION_CLOSURE_OK "<<verified->MarkedAsset().SourceSha256()<<' '<<(verified->FaceKey()?"explicit-light":"no-light")<<" source_vertices="<<verified->WitnessProof().selected_source_vertices<<" split="<<verified->WitnessProof().same_source_split_vertices<<'\n';return 0;
}
