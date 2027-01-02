#include "native_generic_multisurface_pose_review.h"
#include <iostream>
int main(int argc,char** argv){
    if(argc!=23)return 1;
    auto file=[&](unsigned i){return NativeGenericMultisurfaceReviewInputs::File{std::filesystem::u8path(argv[1+2*i]),argv[2+2*i]};};
    NativeGenericMultisurfacePoseReviewInputs inputs{{file(0),file(1),file(2),file(3),file(4),file(5),file(6),file(7)},file(8),file(9),file(10)};
    std::string error;auto pose=VerifyNativeGenericMultisurfacePoseReview(inputs,error);if(!pose){std::cerr<<error<<'\n';return 2;}
    if(!pose->RequiresExternalReview()||pose->RestoredNativeWorldError()!=0||pose->RestoredNativePositionError()!=0)return 3;
    for(const auto& e:pose->Owners())std::cout<<"owner="<<e.id<<" raw="<<e.raw_vertices<<" affected="<<e.affected_raw_vertices<<" protected="<<e.protected_raw_vertices<<" positive="<<e.positive_raw_vertices<<" mixed="<<e.positive_mixed_raw_vertices<<" max_move="<<e.max_displacement_m<<'\n';
    std::cout<<"NATIVE_GENERIC_MULTISURFACE_POSE_REVIEW_OK protected_world="<<pose->ProtectedWorldNodes()<<" protected_raw="<<pose->ProtectedRawVertices()<<" mixed="<<pose->PositiveMixedRawVertices()<<" export_vertices="<<pose->ComparedExportVertices()<<" local_error="<<pose->MaxLocalError()<<" world_error="<<pose->MaxWorldError()<<" position_error="<<pose->MaxPositionError()<<" restored_world="<<pose->RestoredNativeWorldError()<<" restored_positions="<<pose->RestoredNativePositionError()<<" stageable=false\n";return 0;
}
