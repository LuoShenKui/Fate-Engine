#include "native_static_sculpt_comparison.h"
#include <iostream>
#include <string>

int main(int argc,char** argv){
    if(argc!=4)return 1;
    std::string error;auto metadata=ReadNativeStaticSculptComparisonMetadata(std::filesystem::u8path(argv[1]),argv[2],error);
    if(!metadata){std::cerr<<error<<'\n';return 2;}
    auto pair=VerifyNativeStaticSculptComparison(metadata,argv[3],error);
    if(!pair){std::cerr<<error<<'\n';return 3;}
    if(!pair->RequiresExternalReview()||pair->RecomputedDccProtectionOrContact()||pair->ChangedSkinSourceVertices()==0||
       pair->Neutral().SourceSha256()==pair->Posed().SourceSha256()||pair->Neutral().AuthoredFaceOwnership()||pair->Posed().AuthoredFaceOwnership())return 4;
    std::cout<<"NATIVE_STATIC_SCULPT_COMPARISON_CLOSURE_OK changed_skin_source_vertices="<<pair->ChangedSkinSourceVertices()
        <<" neutral="<<pair->Neutral().SourceSha256()<<" posed="<<pair->Posed().SourceSha256()<<" DCC_protection_contact_recomputed=false stageable=false\n";
    return 0;
}
