#include "native_generic_multisurface_textured_review.h"
#include <iostream>
int main(int argc,char** argv){
    if(argc!=19&&argc!=20)return 1;
    auto file=[&](unsigned i){return NativeGenericMultisurfaceReviewInputs::File{std::filesystem::u8path(argv[1+2*i]),argv[2+2*i]};};
    NativeGenericMultisurfaceTexturedReviewInputs in{{file(0),file(1),file(2),file(3),file(4),file(6),file(7),file(8)},file(5)};
    std::string error;
    if(argc==20){
        if(std::string_view(argv[19])!="neutral-refusal")return 1;
        const auto wrong=VerifyNativeGenericMultisurfaceReview(in.common,error);
        if(wrong||error.find("Separate generic V2 plan only")==std::string::npos){std::cerr<<"Old neutral did not refuse exact textured plan: "<<error<<'\n';return 3;}
        std::cout<<"ACTUAL_OLD_NEUTRAL_TEXTURE_PROFILE_REFUSED\n";return 0;
    }
    auto actual=VerifyNativeGenericMultisurfaceTexturedReview(in,error);if(!actual){std::cerr<<error<<'\n';return 2;}
    if(!actual->RequiresExternalReview()||actual->NativePngPixelsDecoded()||actual->Owners().size()!=actual->TextureOwners().size())return 3;
    std::size_t bytes=0;for(const auto& t:actual->TextureOwners()){bytes+=t.size_bytes;std::cout<<"owner="<<t.id<<" material="<<t.material<<" image="<<t.image<<" view="<<t.buffer_view<<" bytes="<<t.size_bytes<<" png="<<t.png_sha256<<" texture="<<t.texture_index<<" image_index="<<t.image_index<<" sampler="<<t.sampler_index<<" wrap="<<t.wrap_s<<'/'<<t.wrap_t<<" filter="<<t.mag_filter<<'/'<<t.min_filter<<" dimensions="<<t.width<<'x'<<t.height<<'\n';}
    std::cout<<"NATIVE_GENERIC_MULTISURFACE_TEXTURED_REVIEW_OK owners="<<actual->Owners().size()<<" joints="<<actual->Joints().size()<<" nodes="<<actual->Asset().node_names.size()<<" skins="<<actual->Asset().skins.size()<<" images="<<actual->Asset().images.size()<<" textures="<<actual->Asset().textures.size()<<" encoded_bytes="<<bytes<<" native_png_pixels_decoded=false stageable=false\n";return 0;
}
