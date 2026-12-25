#include "spring_tip_step.h"

#include <cmath>
#include <iostream>
#include <limits>

int main()
{
    constexpr SpringPoint head{0,0,0}, rest{0,1,0}, gravity{2,-9.81F,0};
    constexpr SpringTipState rest_state{rest,rest};
    const auto go=[](auto state,auto forces,std::span<const SpringWorldSphere> colliders={}) {
        return StepSpringTip60(state,head,rest,1.F,25.F,.30F,forces,.05F,colliders);
    };
    auto still=go(rest_state,head);
    if (!still || still->current!=rest) return 1;
    auto a=rest_state,b=rest_state;
    for (int i=0;i<300;++i)
    {
        const auto pa=go(a,gravity),pb=go(b,gravity);
        if (!pa || !pb || pa->current!=pb->current) return 2;
        a=*pa; b=*pb;
        if (std::abs(std::hypot(a.current[0],a.current[1],a.current[2])-1.F)>1e-5F) return 3;
    }
    if (a.current[0]<.05F) return 4;
    constexpr std::array collider{SpringWorldSphere{{0,1,0},.25F}};
    const auto contact=go(rest_state,head,collider);
    if (!contact || std::abs(std::hypot(contact->current[0],contact->current[1]-1.F,contact->current[2])-.30F)>1e-5F)
        return 5;
    constexpr std::array enclosing{SpringWorldSphere{{0,0,0},2.F}};
    if (go(rest_state,head,enclosing) || go(rest_state,SpringPoint{std::numeric_limits<float>::quiet_NaN(),0,0}))
        return 6;
    const SpringTipState bent{{1,0,0},{1,0,0}};
    const auto unrestricted=StepSpringTip60(bent,head,rest,1.F,25.F,.30F,head,.05F,{});
    const auto preferred=StepSpringTip60(bent,head,rest,1.F,25.F,.30F,head,.05F,{},10.F);
    if (!unrestricted || !preferred || unrestricted->current[0]<.9F ||
        preferred->current[1]<std::cos(10.F*.0174532925199433F)-1e-5F) return 7;
    const auto contact_priority=StepSpringTip60(bent,head,rest,1.F,25.F,.30F,head,.05F,collider,10.F);
    if (!contact_priority || std::abs(std::hypot(contact_priority->current[0],contact_priority->current[1]-1.F,
        contact_priority->current[2])-.30F)>1e-5F || contact_priority->current[1]>=preferred->current[1]) return 8;
    if (StepSpringTip60(bent,head,rest,1.F,25.F,.30F,head,.05F,{},0.F)) return 9;
    std::cout<<"spring fixed-step replay, length, gravity, collinear sphere contact and invalid input passed\n";
}
