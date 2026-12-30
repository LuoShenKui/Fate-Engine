#include "npr_stage_compare.h"
#include <array>
#include <iostream>

int main()
{
    using namespace fate::npr;
    const std::array<std::uint8_t,24> original{};
    auto altered=original;
    // Actual raw bottom-origin pixels (0,0 RGB) and (1,1 RGB+alpha),
    // plus separate alpha-only (2,0). PNG top-left bounds [0,0,1,1].
    altered[0]=12;altered[(3+1)*4+2]=220;altered[(3+1)*4+3]=1;altered[2*4+3]=3;
    const auto diff=CompareStagePixels(original,altered,3,2,true);
    if(!diff||diff->changed_rgb!=2||diff->changed_alpha!=2||diff->maximum_rgb_delta!=220||
        diff->rgb_bounds!=std::array<std::uint32_t,4>{0,0,1,1})return 1;
    auto candidate=original;candidate[4]=200;
    const auto top=CompareStagePixels(original,candidate,3,2,false);
    const auto bottom=CompareStagePixels(original,candidate,3,2,true);
    const auto same=CompareStagePixels(original,original,3,2,true);
    if(!top||!bottom||!same||top->rgb_bounds!=std::array<std::uint32_t,4>{1,0,1,0}||
        bottom->rgb_bounds!=std::array<std::uint32_t,4>{1,1,1,1}||same->rgb_bounds||
        same->changed_rgb||same->changed_alpha||same->maximum_rgb_delta)return 2;
    if(CompareStagePixels(original,candidate,2,2,true)||CompareStagePixels({}, {},0,2,false)||
        CompareStagePixels({}, {},0xffffffffU,0xffffffffU,false))return 3;
    if(StageReviewStatus(false,true,true,*same)!="inactive"||
        StageReviewStatus(true,true,true,*same)!="unobserved"||
        StageReviewStatus(true,true,true,*top)!="observed"||
        StageReviewStatus(true,true,true,*diff)!="failed"||
        StageReviewStatus(true,true,false,*diff)!="observed"||
        StageReviewStatus(true,false,false,*same)!="failed")return 4;
    std::cout<<"Stage RGB/alpha, inclusive PNG bounds, exact-replay status and malformed input passed.\n";
}
