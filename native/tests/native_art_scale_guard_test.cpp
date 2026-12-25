#include "native_art_scale_guard.h"
#include <iostream>
int main(){
 constexpr CharacterMatrix I{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
 const std::array<std::optional<std::uint32_t>,5> parents{std::nullopt,0,1,2,0};
 std::array<CharacterMatrix,5> pose{I,I,I,I,I};pose[1][12]=1;pose[2][12]=2;pose[3][12]=3;pose[4][13]=1;
 const auto base=pose;ArtPoseScaleTrack t{1,{{0,{1,1,1}},{.25F,{1.25F,.75F,1}},{1,{1,1,1}}},ArtPoseScaleInterpolation::Hold,true};
 NativeArtPoseScale scale;const std::array<std::uint32_t,1> protect{4};if(!scale.Bind(parents,std::array{t},protect))return 1;
 NativeArtScaleGuard guard;using R=ArtPoseScaleResult;
 auto safe=[&](auto p){return p[3][12]<=3.32F&&p[4]==base[4]&&p[0]==base[0];};
 if(guard.Apply(scale,pose,.4F,1.F,true,safe)!=R::Applied||guard.Last().factor!=.625F||guard.Last().attempts!=4||!guard.Last().rejected_full||pose[3][12]!=3.3125F)return 2;
 const auto recovered=pose;pose=base;
 auto okay=[&](auto p){return p[4]==base[4]&&p[0]==base[0];};
 if(guard.Apply(scale,pose,.4F,1.F,false,okay)!=R::Applied||pose!=recovered||guard.Last().factor!=.625F)return 3;
 for(float f:{.75F,.875F,1.F}){pose=base;if(guard.Apply(scale,pose,.4F,1.F,true,okay)!=R::Applied||guard.Last().factor!=f)return 4;}
 pose=base;guard.Reset();
 if(guard.Apply(scale,pose,.4F,1.F,true,[](auto){return false;})!=R::ConstraintRejected||pose!=base||guard.Last().factor!=0||guard.Last().attempts!=8)return 5;
 guard.Reset();pose=base;if(guard.Apply(scale,pose,.4F,1.F,true,okay)!=R::Applied||guard.Last().factor!=1.F||guard.Last().attempts!=1||pose[3][12]!=3.5F)return 6;
 pose=base;if(guard.Apply(scale,pose,.1F,1.F,true,okay)!=R::Unchanged||pose!=base)return 7;
 std::cout<<"Guarded artistic scale: bounded candidate search, unchanged protected branches, exact held recovery, all-rejected rollback and original exact path passed\n";
}
