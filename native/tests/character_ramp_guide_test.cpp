#include "character_ramp_guide.h"
#include <algorithm>
#include <iostream>
#include <limits>
#include <vector>

int main()
{
    const std::array<float,16> id{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    const std::array<float,16> yaw{0,0,-1,0,0,1,0,0,1,0,0,0,12,7,-9,1};
    const std::array<float,16> roll{0,1,0,0,-1,0,0,0,0,0,1,0,8,-5,12,1};
    const std::array<float,16> scale{2,0,0,0,0,1,0,0,0,0,3,0,99,-1,2,1};
    std::vector<std::array<float,16>> pose{id,roll,scale};
    CharacterRampNormalGuide g{{1,0,0},.6F,{}};
    using V=std::array<float,4>;
    const auto eq=[](const V& a,const V& b){
        for(unsigned i=0;i<4;++i)if(std::abs(a[i]-b[i])>1e-6F)return false;
        return true;
    };
    if(!ValidRampNormalGuide(g) || !eq(ResolveRampNormalGuide(g,id.data(),pose),{1,0,0,.6F}) ||
        !eq(ResolveRampNormalGuide(g,yaw.data(),pose),{0,0,-1,.6F}))return 1;
    g.node=1;
    if(!eq(ResolveRampNormalGuide(g,yaw.data(),pose),{0,1,0,.6F}))return 2;
    g.node=2;g.direction={1,1,0};
    if(!eq(ResolveRampNormalGuide(g,id.data(),pose),{2/std::sqrt(5.F),1/std::sqrt(5.F),0,.6F}))return 3;
    g.node=3;if(ResolveRampNormalGuide(g,id.data(),pose)!=V{})return 4;
    g.node=1;pose[1].fill(0);if(ResolveRampNormalGuide(g,id.data(),pose)!=V{})return 5;
    g.node.reset();g.strength=0;if(ResolveRampNormalGuide(g,id.data(),pose)!=V{})return 6;
    g.strength=.6F;g.direction={0,0,0};if(ValidRampNormalGuide(g))return 7;
    g.direction={0,0,std::numeric_limits<float>::infinity()};if(ValidRampNormalGuide(g))return 8;
    g.direction={1.1F,0,0};if(ValidRampNormalGuide(g))return 9;
    g.direction={0,0,1};g.strength=1.1F;if(ValidRampNormalGuide(g))return 10;
    g.strength=std::numeric_limits<float>::quiet_NaN();if(ValidRampNormalGuide(g))return 11;
    g.strength=1;g.node=0;
    unsigned tested=0;
    for(int x=-10;x<=10;++x)for(int y=-10;y<=10;++y)for(int z=-10;z<=10;++z)
    {
        g.direction={x/10.F,y/10.F,z/10.F};
        if(!x&&!y&&!z)continue;
        const auto w=ResolveRampNormalGuide(g,yaw.data(),pose);
        const auto length=std::hypot(w[0],w[1],w[2]);
        if(w[3]!=1 || std::abs(length-1.F)>1.e-6F)return 12;
        ++tested;
    }
    std::cout<<tested<<" normalized rig/actor directions; translation, scale, invalid guides and neutral fallback verified.\n";
}
