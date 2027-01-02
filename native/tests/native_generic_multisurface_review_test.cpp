#include "native_generic_multisurface_review.h"
#include <iostream>
int main(int argc,char** argv){
    if(argc!=17)return 1;
    auto file=[&](unsigned i){return NativeGenericMultisurfaceReviewInputs::File{std::filesystem::u8path(argv[1+2*i]),argv[2+2*i]};};
    NativeGenericMultisurfaceReviewInputs inputs{file(0),file(1),file(2),file(3),file(4),file(5),file(6),file(7)};
    std::string error;auto verified=VerifyNativeGenericMultisurfaceReview(inputs,error);if(!verified){std::cerr<<error<<'\n';return 2;}
    if(!verified->RequiresExternalReview()||verified->IndependentDccPoseRecomputed()||verified->Owners().empty())return 3;
    std::size_t vertices=0,corners=0;for(const auto& owner:verified->Owners()){const auto& p=verified->Asset().primitives.at(owner.primitive);vertices+=owner.export_vertex_source_ids.size();corners+=p.indices.size();
        std::cout<<"owner="<<owner.id<<" role="<<owner.role<<" raw_source_vertices="<<owner.raw_vertex_count<<" export_vertices="<<owner.export_vertex_source_ids.size()<<" indexed_corners="<<p.indices.size()<<'\n';}
    std::cout<<"NATIVE_GENERIC_MULTISURFACE_REVIEW_OK owners="<<verified->Owners().size()<<" joints="<<verified->Joints().size()<<" nodes="<<verified->Asset().node_names.size()<<" skins="<<verified->Asset().skins.size()<<" vertices="<<vertices<<" corners="<<corners<<" groups="<<verified->SemanticGroups().size()<<" independent_DCC_pose=false stageable=false\n";
    return 0;
}
