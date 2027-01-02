#include "native_generic_multisurface_textured_pose_review.h"
#include <iostream>
#include <string_view>
int main(int argc,char** argv){
    if(argc!=25&&argc!=26)return 1;
    const auto file=[&](unsigned i){return NativeGenericMultisurfaceReviewInputs::File{std::filesystem::path(argv[1+2*i]),argv[2+2*i]};};
    const NativeGenericMultisurfaceTexturedPoseReviewInputs in{{{file(0),file(1),file(2),file(3),file(4),file(6),file(7),file(8)},file(5)},file(9),file(10),file(11)};
    std::string error;
    if(argc==26){
        if(std::string_view(argv[25])!="old-neutral-refusal")return 1;
        const NativeGenericMultisurfacePoseReviewInputs old{in.textured.common,in.spec,in.measured_pose,in.cold_pose_receipt};
        const auto refused=VerifyNativeGenericMultisurfacePoseReview(old,error);
        if(refused||error.find("Separate generic V2 plan only")==std::string::npos){std::cerr<<error<<'\n';return 3;}
        std::cout<<"ACTUAL_OLD_NEUTRAL_POSE_TEXTURE_PROFILE_REFUSED\n";return 0;
    }
    const auto pose=VerifyNativeGenericMultisurfaceTexturedPoseReview(in,error);
    if(!pose){std::cerr<<error<<'\n';return 2;}
    const auto& base=pose->TexturedNeutral();const auto& a=base.Asset();const auto& world=pose->VerifiedPosedWorld();
    if(!pose->RequiresExternalReview()||!base.RequiresExternalReview()||base.NativePngPixelsDecoded()||base.TextureOwners().size()!=4||
        pose->RestoredNativeWorldError()!=0||pose->RestoredNativePositionError()!=0||world.size()!=a.bind_world.size()||world==a.bind_world)return 3;
    for(const auto& joint:base.Joints())if(joint.id=="right"&&world.at(joint.node)!=a.bind_world.at(joint.node))return 3;
    for(const auto& e:pose->Owners())std::cout<<"owner="<<e.id<<" raw="<<e.raw_vertices<<" affected="<<e.affected_raw_vertices<<" protected="<<e.protected_raw_vertices<<" positive="<<e.positive_raw_vertices<<" mixed="<<e.positive_mixed_raw_vertices<<" max_move="<<e.max_displacement_m<<'\n';
    std::cout<<"NATIVE_GENERIC_MULTISURFACE_TEXTURED_POSE_REVIEW_OK protected_world="<<pose->ProtectedWorldNodes()<<" protected_raw="<<pose->ProtectedRawVertices()<<" mixed="<<pose->PositiveMixedRawVertices()<<" export_vertices="<<pose->ComparedExportVertices()<<" local_error="<<pose->MaxLocalError()<<" world_error="<<pose->MaxWorldError()<<" position_error="<<pose->MaxPositionError()<<" restored_world="<<pose->RestoredNativeWorldError()<<" restored_positions="<<pose->RestoredNativePositionError()<<" same_textured_source=true pigment_owners=4 native_png_pixels_decoded=false stageable=false\n";
    return 0;
}
