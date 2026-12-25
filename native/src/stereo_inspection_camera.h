#pragma once
#include "player_camera.h"
#include <algorithm>
#include <cmath>

// A human-eye-like parallel observer rig. It is not a headset distortion
// model. Both eyes view the same pose, with 64 mm default interpupillary
// distance and an off-axis frustum rather than toe-in (vertical disparity).
inline std::optional<std::array<CameraPlacement,2>> BuildStereoInspectionEyes(
    const CameraPlacement& center,float ipd=.064F,float vertical_fov=60.F)
{
    if(!center.follow || !std::isfinite(ipd) || ipd<.05F || ipd>.075F ||
       !std::isfinite(vertical_fov) || vertical_fov<35.F || vertical_fov>90.F)
        return std::nullopt;
    for(unsigned i=0;i<3;++i)if(!std::isfinite(center.eye[i])||!std::isfinite(center.target[i]))return std::nullopt;
    const std::array delta{center.target[0]-center.eye[0],center.target[1]-center.eye[1],center.target[2]-center.eye[2]};
    const auto distance=std::hypot(delta[0],delta[1],delta[2]);
    const auto horizontal=std::hypot(delta[0],delta[2]);
    if(distance<.3F || horizontal<1e-4F || !std::isfinite(distance))return std::nullopt;
    // Matches bx's left-handed camera right = cross(world_up,forward).
    const std::array right{delta[2]/horizontal,0.F,-delta[0]/horizontal};
    std::array<CameraPlacement,2> eyes{center,center};
    for(unsigned i=0;i<2;++i)
    {
        const float offset=(i==0?-.5F:.5F)*ipd;
        for(unsigned a=0;a<3;++a){eyes[i].eye[a]+=right[a]*offset;eyes[i].target[a]+=right[a]*offset;}
        // At the zero-parallax plane, the central fixation ray remains
        // centered in either eye. The slope is multiplied by the near plane.
        eyes[i].stereo=StereoEyeFrustum{-offset/distance,vertical_fov,center.eye};
    }
    return eyes;
}
