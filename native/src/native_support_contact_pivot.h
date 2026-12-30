#pragma once

#include "native_support_foot.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

// Versioned opt-in artist contract. Values are actual ankle-rest-local
// positions of three rigid sole landmarks, verified against a named signed
// material at Project load. Keys use normalized progress through the stance
// window (not the full gait phase), 0=heel, 1=flat, 2=toe.
struct ReviewedSupportContactPivot
{
    std::uint32_t version=1;
    std::string sole_material;
    std::string move_sha256; // exact reviewed signed Move source, not a generic gait
    std::array<SupportPoint,3> landmarks{};
    std::vector<std::array<float,2>> keys;
    bool operator==(const ReviewedSupportContactPivot&) const = default;
};

inline bool ValidReviewedSupportContactPivot(const ReviewedSupportContactPivot& pivot)
{
    if(pivot.version!=1||pivot.sole_material.empty()||pivot.sole_material.size()>256||
        pivot.move_sha256.size()!=64||!std::ranges::all_of(pivot.move_sha256,[](unsigned char c){
            return (c>='0'&&c<='9')||(c>='a'&&c<='f');})||
        pivot.keys.size()<3||pivot.keys.size()>32||
        pivot.keys.front()!=std::array{0.F,0.F}||pivot.keys.back()!=std::array{1.F,2.F})return false;
    for(const auto& p:pivot.landmarks)
        if(!std::ranges::all_of(p,[](float x){return std::isfinite(x);})||
            std::hypot(p[0],p[1],p[2])>.4F)return false;
    for(unsigned i=1;i<3;++i)
    {
        const auto& a=pivot.landmarks[i-1];const auto& b=pivot.landmarks[i];
        if(std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2])<.015F)return false;
    }
    float phase=-1.F,blend=-1.F;
    bool flat=false;
    for(const auto& key:pivot.keys)
    {
        if(!std::isfinite(key[0])||!std::isfinite(key[1])||key[0]<=phase||
            key[0]<0.F||key[0]>1.F||key[1]<blend||key[1]<0.F||key[1]>2.F)return false;
        phase=key[0];blend=key[1];flat|=blend==1.F;
    }
    return flat;
}

inline std::optional<SupportPoint> SampleReviewedSupportContactPivot(
    const ReviewedSupportContactPivot& pivot,SupportWindow window,float phase)
{
    if(!ValidReviewedSupportContactPivot(pivot)||!std::isfinite(phase)||phase<0.F||phase>=1.F||
        !(window.begin>=0.F&&window.begin<1.F&&window.end>=0.F&&window.end<1.F))return {};
    float length=window.end-window.begin,progress=phase-window.begin;
    if(length<0.F)length+=1.F;
    if(progress<0.F)progress+=1.F;
    if(!(length>0.F&&progress<length&&window.fade>0.F&&window.fade<=length*.5F))return {};
    progress/=length;
    float blend=2.F;
    for(std::size_t i=1;i<pivot.keys.size();++i)
        if(progress<=pivot.keys[i][0])
        {
            const auto& a=pivot.keys[i-1];const auto& b=pivot.keys[i];
            blend=std::lerp(a[1],b[1],std::clamp((progress-a[0])/(b[0]-a[0]),0.F,1.F));break;
        }
    const unsigned i=blend<1.F?0:1;
    SupportPoint point;
    for(unsigned axis=0;axis<3;++axis)
        point[axis]=std::lerp(pivot.landmarks[i][axis],pivot.landmarks[i+1][axis],blend-static_cast<float>(i));
    return point;
}
