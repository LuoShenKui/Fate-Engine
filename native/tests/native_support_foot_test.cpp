#include "native_support_foot.h"

#include <cmath>
#include <iostream>
#include <limits>

namespace
{
float Distance(SupportPoint a, SupportPoint b)
{
    return std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]);
}
SupportLeg Pose(float x)
{
    return {{x,.8F,0},{x,.4F,.16F},{x,0,0}};
}
bool Preserved(SupportLeg a, SupportLeg b)
{
    return a.hip==b.hip && b.knee[2]>0 &&
        std::abs(Distance(a.hip,a.knee)-Distance(b.hip,b.knee))<1e-5F &&
        std::abs(Distance(a.knee,a.ankle)-Distance(b.knee,b.ankle))<1e-5F;
}
}

int main()
{
    NativeSupportFoot foot;
    constexpr SupportWindow window{.2F,.4F,.03F};
    const auto step=[&](float x,float phase,bool eligible=true,bool cut=false) {
        return foot.Step(Pose(x),phase,window,.08F,eligible,cut);
    };
    if (step(0,.2F) || step(0,.26F)) return 1;
    for (int i=1;i<=3;++i)
    {
        const auto original=Pose(.02F*i);
        const auto locked=step(.02F*i,.26F); // held base pose, root still moving
        if (!locked || Distance(locked->ankle,Pose(0).ankle)>1e-5F || !Preserved(original,*locked)) return 2;
    }
    const auto capped=step(.10F,.30F);
    if (!capped || std::abs(capped->ankle[0]-.02F)>1e-5F || !Preserved(Pose(.10F),*capped)) return 3;
    const auto fade=step(.10F,.385F);
    if (!fade || std::abs(fade->ankle[0]-.06F)>1e-5F || step(.12F,.4F)) return 4;
    if (step(4,.26F,false) || step(5,.26F) || step(9,.27F,true,true) || step(9,.27F)) return 5;
    if (!step(9.03F,.29F) || step(9.04F,.25F)) return 6; // wrapped to next cycle without sampling swing
    if (step(7,std::numeric_limits<float>::quiet_NaN()) || step(7,.26F)) return 7;

    foot.Reset();
    constexpr SupportWindow crossing{.94F,.06F,.025F};
    if (foot.Step(Pose(0),.97F,crossing,.08F,true)) return 8;
    const auto wrapped=foot.Step(Pose(.04F),.01F,crossing,.08F,true);
    if (!wrapped || Distance(wrapped->ankle,Pose(0).ankle)>1e-5F ||
        foot.Step(Pose(.04F),.06F,crossing,.08F,true)) return 9;

    foot.Reset();
    // Reach limit: the lock can't reach the initial planted position, but the
    // correction remains bounded and neither leg segment is stretched.
    if (step(0,.26F)) return 10;
    const auto reach=step(.45F,.27F);
    if (!reach || !Preserved(Pose(.45F),*reach) ||
        Distance(reach->ankle,Pose(.45F).ankle)>.08001F) return 11;
    // In a held pose, rebasing compensates measurable missing playback
    // travel but does not increase the ankle's small lock correction.
    foot.Reset();
    const auto live=[&](float x,float reference,float allowance) {
        return foot.Step(Pose(x),.28F,window,.03F,true,false,
            SupportFootReference{{reference,.4F,0},allowance});
    };
    if (live(0,0,0)) return 12;
    const auto held=live(.12F,.004F,.12F);
    if (!held || std::abs(held->ankle[0])>1e-5F || std::abs(held->ankle[1])>1e-5F ||
        !Preserved(Pose(.12F),*held)) return 13;
    const auto bounded=live(.12F,0,.04F);
    if (!bounded || std::abs(bounded->ankle[0]-.05F)>1e-5F || !Preserved(Pose(.12F),*bounded)) return 14;
    if (live(.12F,0,.19F) || live(0,0,0)) return 15;
    std::cout<<"support target, held animation, swing, wrap, fade, reach and discontinuity passed\n";
}
