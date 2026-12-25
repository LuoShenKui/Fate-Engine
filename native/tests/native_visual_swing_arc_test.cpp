#include "native_visual_swing_arc.h"
#include <cmath>
#include <iostream>
#include <vector>
using M=CharacterMatrix;
M at(float x,float y,float z){return {1,0,0,0,0,1,0,0,0,0,1,0,x,y,z,1};}
int main()
{
 std::vector<std::optional<std::uint32_t>> parents{std::nullopt,0,1,2,0,4,5};
 NativeVisualSwingArc left,right;
 if(!left.Bind(parents,1,2,true,{50,62})||!right.Bind(parents,4,5,true,{50,62})||
    !NativeVisualSwingArc::Disjoint(left,right))return 1;
 std::vector<M> before{at(0,0,0),at(-.1F,0,0),at(-.1F,-.04F,-.36F),at(-.1F,-.35F,-.36F),
                       at(.1F,0,0),at(.1F,-.36F,0),at(.1F,-.72F,0)};
 auto p=before;
 if(!left.Apply(p,true,true)||left.AppliedDegrees()>=-10||p[0]!=before[0]||p[4]!=before[4]||p[5]!=before[5]||p[6]!=before[6]||p[1][12]!=before[1][12])return 2;
 const auto length=[](const M&a,const M&b){return std::hypot(a[12]-b[12],a[13]-b[13],a[14]-b[14]);};
 if(std::abs(length(p[1],p[2])-length(before[1],before[2]))>1e-5F||
    std::abs(length(p[2],p[3])-length(before[2],before[3]))>1e-5F)return 3;
 auto held=before;if(!left.Apply(held,true,false)||held!=p)return 4;
 auto inactive=before;if(!left.Apply(inactive,false,false)||inactive!=before||left.AppliedDegrees()!=0)return 5;
 auto rejected=before;if(!left.Apply(rejected,true,true,[](auto){return false;})||rejected!=before||!left.Retreated())return 6;
 unsigned attempts=0;auto retry=before;if(!left.Apply(retry,true,true,[&](auto){return ++attempts==2;})||!left.Retreated()||attempts!=2)return 7;
 if(NativeVisualSwingArc::ValidStyle({62,50})||left.Bind(parents,1,3,true,{50,62}))return 8;
 const auto rear_before=std::vector<M>{at(0,0,0),at(-.1F,0,0),at(-.1F,-.12F,.34F),at(-.1F,-.35F,.36F),
                       at(.1F,0,0),at(.1F,-.36F,0),at(.1F,-.72F,0)};
 auto rear_default=rear_before;left.Reset();if(!left.Apply(rear_default,true,true)||rear_default!=rear_before)return 9;
 if(!left.Bind(parents,1,2,true,{50,62,25,38})||NativeVisualSwingArc::ValidStyle({50,62,25,0})||
    NativeVisualSwingArc::ValidStyle({50,62,0,38})||NativeVisualSwingArc::ValidStyle({50,62,38,25}))return 10;
 auto rear=rear_before;
 if(!left.Apply(rear,true,true)||left.AppliedDegrees()<10||left.RawFlexDegrees()>-50||rear[0]!=rear_before[0]||rear[4]!=rear_before[4]||
    std::abs(length(rear[1],rear[2])-length(rear_before[1],rear_before[2]))>1e-5F)return 11;
 auto rear_held=rear_before;if(!left.Apply(rear_held,true,false)||rear_held!=rear)return 12;
 auto rear_reject=rear_before;if(!left.Apply(rear_reject,true,true,[](auto){return false;})||rear_reject!=rear_before||!left.Retreated())return 13;
 std::cout<<"Backward swing optional, rigid subtree, unchanged support and rollback; ";
 std::cout<<"Swing arc preserves protected leg, root, bone lengths and held exposure; validator retreat and reject pass.\n";
}
