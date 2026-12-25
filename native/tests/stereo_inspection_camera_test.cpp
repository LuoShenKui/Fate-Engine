#include "stereo_inspection_camera.h"
#include "stereo_capture_evidence.h"
#include <cassert>
#include <iostream>
int main()
{
    const CameraPlacement center{{0,1.6F,-2},{0,1.1F,0},true};
    const auto eyes=BuildStereoInspectionEyes(center);
    if(!eyes)return 1;
    auto diff=std::array{(*eyes)[1].eye[0]-(*eyes)[0].eye[0],(*eyes)[1].eye[1]-(*eyes)[0].eye[1],(*eyes)[1].eye[2]-(*eyes)[0].eye[2]};
    if(std::abs(std::hypot(diff[0],diff[1],diff[2])-.064F)>1e-6F)return 2;
    for(unsigned a=0;a<3;++a)
        if(std::abs(((*eyes)[0].target[a]-(*eyes)[0].eye[a])-((*eyes)[1].target[a]-(*eyes)[1].eye[a]))>1e-6F)return 3;
    if((*eyes)[0].stereo->horizontal_shift_tangent<=0 || (*eyes)[1].stereo->horizontal_shift_tangent>=0)return 4;
    if(BuildStereoInspectionEyes(center,.1F) || BuildStereoInspectionEyes({{0,1,0},{0,2,0},true}) ||
       BuildStereoInspectionEyes({{0,0,0},{0,0,.1F},true}) || BuildStereoInspectionEyes({{0,0,0},{1,0,0},false}))return 5;
    using Pixel=std::array<std::uint8_t,4>;
    const std::array<Pixel,2> black{{Pixel{0,0,0,255},Pixel{0,0,0,255}}};
    const std::array<Pixel,2> black_alpha{{Pixel{0,0,0,255},Pixel{0,0,0,0}}};
    const std::array<Pixel,2> litL{{Pixel{1,0,0,255},Pixel{0,0,0,255}}};
    const std::array<Pixel,2> litR{{Pixel{0,0,0,255},Pixel{0,1,0,255}}};
    if(!StereoEyePairContentValid(litL,litR,false) ||
       StereoEyePairContentValid(litL,litL,false) ||
       StereoEyePairContentValid(black,black,false) ||
       !StereoEyePairContentValid(black,black,true) ||
       !StereoEyePairContentValid(black,black_alpha,true) ||
       StereoEyePairContentValid(black,litR,true) ||
       StereoEyePairContentValid(litL,litR,true) ||
       StereoEyePairContentValid({},black,true) ||
       StereoEyePairContentValid(black,std::span<const Pixel>(black.data(),1),true))return 6;
    std::cout<<"Declared total darkness requires both eyes RGB zero; ordinary equal or leaked-light pairs rejected.\n";
    std::cout<<"64 mm physical separation, parallel gaze, opposite off-axis shift, invalid camera rejection.\n";
}
