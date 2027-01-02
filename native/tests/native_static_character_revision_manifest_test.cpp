#include "native_static_character_revision_manifest.h"
#include "native_static_face_companion_metadata.h"

#include <iostream>
#include <string_view>

int main(int argc,char** argv)
{
    if(argc==6&&std::string_view(argv[1])=="companion-metadata"){
        std::string error;
        auto base=ReadNativeStaticCharacterRevisionMetadata(std::filesystem::u8path(argv[2]),argv[3],error);
        if(!base){std::cerr<<error<<'\n';return 2;}
        auto companion=ReadNativeStaticFaceCompanionMetadata(base,std::filesystem::u8path(argv[4]),argv[5],error);
        if(!companion){std::cerr<<error<<'\n';return 6;}
        if(!companion->RequiresExternalVerification()||&companion->Base()!=base.get()||companion->ScalarDependencies().size()!=12||companion->SkinMaterial()!=base->Roles()[0].material)return 7;
        std::cout<<"COMPANION_METADATA_ONLY_OK "<<(companion->FaceLightProfile()?"explicit-light":"no-light")<<'\n';return 0;
    }
    if(argc!=4)return 1;
    const std::string_view mode=argv[1];
    if(mode!="metadata"&&mode!="verify")return 1;
    std::string error;
    auto m=ReadNativeStaticCharacterRevisionMetadata(std::filesystem::u8path(argv[2]),argv[3],error);
    if(!m){std::cerr<<error<<'\n';return 2;}
    if(m->MarkerSha256()!=argv[3]||m->Roles().size()!=3||m->Files().size()!=4)return 3;
    if(mode=="metadata"){
        std::cout<<"METADATA_ONLY_OK\n";return 0;
    }
    auto owner=VerifyNativeStaticCharacterRevision(m,error);
    if(!owner){std::cerr<<error<<'\n';return 4;}
    if(!owner->RequiresExternalReview()||owner->Metadata().MarkerSha256()!=argv[3]||
       owner->Asset().Surfaces().size()!=3||owner->Asset().AuthoredFaceOwnership())return 5;
    std::cout<<"NATIVE_STATIC_REVISION_CLOSURE_OK "<<owner->Asset().SourceSha256()<<'\n';
    return 0;
}
