// SPDX-License-Identifier: MPL-2.0
// Compile the portable HLSL scalar helpers, not Unity or GPU shader compilation.
#include <algorithm>
#include <cmath>
#include <iostream>
static float saturate(float x){return std::clamp(x,0.0f,1.0f);}
#include "../../adapters/unity/rendering/anime/Packages/com.fate.render.anime/Shaders/FateArtLighting.hlsl"
int main(){
    int checks=0;
    auto equal=[&](float a,float b){++checks;if(!std::isfinite(a)||std::abs(a-b)>1e-5f){std::cerr<<a<<" != "<<b<<'\n';return false;}return true;};
    // Hard edges, soft midpoint, directional fill, rim rejection of backfaces and backlighting.
    if(!equal(FateArtFillWeight(0,.5f,0,1,1),1)||!equal(FateArtFillWeight(0,.5f,.1f,1,1),.5f)||
       !equal(FateArtFillWeight(-1,.5f,0,1,1),0)||!equal(FateArtRimWeight(0,1,.5f,0,1,1),0)||
       !equal(FateArtRimWeight(.1f,-1,.5f,0,1,1),0)||!equal(FateArtRimWeight(.1f,.5f,.5f,0,2,1),1)||
       !equal(FateArtRimWeight(1,1,.5f,0,1,1),0)||!equal(FateArtTint(.8f,.5f,2,1,.3f,0,1),.8f)||
       !equal(FateArtTint(.8f,.5f,1,1,.5f,1,1),.2f))return 1;
    // Exhaustive response/strength sweep: zero response identity, monotonic positive contributions,
    // and analytic independent expected color. Finite checks are part of each assertion.
    for(int i=0;i<=20;++i)for(int j=0;j<=20;++j)for(int k=0;k<=10;++k){
        float s=i/10.0f,w=j/20.0f,n=k/10.0f;
        if(!equal(FateArtTint(s,0,4,0,0,1,0),s)||
           !equal(FateArtTint(s,.5f,2,w,.4f,n,w),s*(1-.6f*n*w))||
           !equal(FateArtFillWeight(1,.5f,.05f,s,w),s*w)||
           !equal(FateArtFillWeight(n,.5f,.05f,s,0),0)||
           !equal(FateArtRimWeight(.1f,n,.6f,.05f,s,w),s*w*n)||
           !equal(FateArtRimWeight(.1f,n,.6f,.05f,s,0),0))return 1;
    }
    for(int i=1;i<100;++i){float d=i/100.0f;
        if(FateArtFillWeight(d,.7f,.2f,1,1)>FateArtFillWeight(d+.01f,.7f,.2f,1,1)+1e-6f)return 1;
        if(FateArtRimWeight(d+.01f,1,.7f,.2f,1,1)>FateArtRimWeight(d,1,.7f,.2f,1,1)+1e-6f)return 1;
        checks+=2;
    }
    std::cout<<checks<<" artistic lighting checks passed\n";
}
