#include "native_art_pose_scale.h"
#include <iostream>
#include <limits>
#include <cmath>

int main()
{
    constexpr CharacterMatrix I{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    std::array<std::optional<std::uint32_t>,6> parents{std::nullopt,0,1,2,0,4};
    std::array<CharacterMatrix,6> pose{I,I,I,I,I,I};
    pose[1][12]=1;pose[2][12]=2;pose[3][12]=3;pose[4][13]=1;pose[5][13]=2;
    auto prior=pose;
    ArtPoseScaleTrack track{1,{{0,{1,1,1}},{.25F,{1.25F,.75F,1}},{.75F,{.75F,1.25F,1}},{1,{1,1,1}}},ArtPoseScaleInterpolation::Hold,true};
    NativeArtPoseScale layer;
    const std::array tracks{track};
    const std::array<std::uint32_t,2> safe{4,5};
    if(!layer.Bind(parents,tracks,safe))return 1;
    int calls=0;const auto okay=[&](auto p){++calls;return p[0]==prior[0]&&p[4]==prior[4]&&p[5]==prior[5];};
    if(layer.Apply(pose,.2F,1.F,okay)!=ArtPoseScaleResult::Unchanged||pose!=prior||calls!=0)return 2;
    if(layer.Apply(pose,.4F,1.F,okay)!=ArtPoseScaleResult::Applied||calls!=1||
        pose[1][12]!=1.F||pose[2][12]!=2.25F||pose[3][12]!=3.5F||
        pose[2][0]!=1.25F||pose[2][5]!=.75F||pose[4]!=prior[4])return 3;
    pose=prior;
    if(layer.Apply(pose,.6F,1.F,okay)!=ArtPoseScaleResult::Applied||pose[3][12]!=3.5F)return 4;
    pose=prior;
    if(layer.Apply(pose,.4F,1.F,[](auto){return false;})!=ArtPoseScaleResult::ConstraintRejected||pose!=prior||
        layer.Apply(pose,.4F,1.F)!=ArtPoseScaleResult::ConstraintRejected||pose!=prior||
        layer.Apply(pose,.4F,0.F,okay)!=ArtPoseScaleResult::Unchanged||pose!=prior)return 5;
    if(layer.Apply(pose,std::numeric_limits<float>::quiet_NaN(),1.F,okay)!=ArtPoseScaleResult::Invalid||pose!=prior)return 6;
    track.interpolation=ArtPoseScaleInterpolation::Linear;
    if(!layer.Bind(parents,std::array{track},safe)||layer.Apply(pose,.125F,1.F,okay)!=ArtPoseScaleResult::Applied||
        pose[3][12]!=3.25F||pose[2][5]!=.875F)return 7;
    pose=prior;
    // A bone with a 90 degree Z basis, X local scaling affects world Y.
    pose[1]={0,1,0,0,-1,0,0,0,0,0,1,0,1,0,0,1};
    pose[2][12]=1;pose[2][13]=1;pose[3][12]=1;pose[3][13]=2;
    if(layer.Apply(pose,.25F,1.F,okay)!=ArtPoseScaleResult::Applied||pose[3][13]!=2.5F||pose[1][1]!=1.25F||pose[1][4]!=-.75F)return 8;
    auto bad=track;bad.node=0;if(layer.Bind(parents,std::array{bad},safe))return 9;
    bad=track;bad.node=4;if(layer.Bind(parents,std::array{bad},safe))return 10;
    bad=track;bad.node=2;if(layer.Bind(parents,std::array{track,bad},safe))return 11;
    bad=track;bad.keys[1].scale[0]=-1;if(layer.Bind(parents,std::array{bad},safe))return 12;
    bad=track;bad.keys[1].phase=0;if(layer.Bind(parents,std::array{bad},safe))return 13;
    bad=track;bad.keys.back().scale[0]=.9F;if(layer.Bind(parents,std::array{bad},safe))return 14;
    auto cyclic=parents;cyclic[1]=3;if(layer.Bind(cyclic,std::array{track},safe))return 15;
    pose=prior;pose[1][0]=0;auto singular=pose;
    if(layer.Apply(pose,.25F,1.F,okay)!=ArtPoseScaleResult::Invalid||pose!=singular)return 16;
    std::cout<<"Hold/linear art-pose branch scale, local axes, protected scope, exact identity and atomic constraint rollback verified.\n";
}
