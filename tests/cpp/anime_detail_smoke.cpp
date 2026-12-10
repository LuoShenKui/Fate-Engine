// SPDX-License-Identifier: MPL-2.0
// Compile the exact HLSL scalar functions with a C++ shim. This is not Unity or GPU compilation.
#include <algorithm>
#include <cmath>
#include <iostream>
using std::abs;
using std::max;
static float saturate(float x){return std::clamp(x,0.0f,1.0f);}
#include "../../adapters/unity/rendering/anime/Packages/com.fate.render.anime/Shaders/FateCharacterDetail.hlsl"
int main(){
    int checks=0;
    auto equal=[&](float a,float b){++checks;if(!std::isfinite(a)||std::abs(a-b)>1e-5f){std::cerr<<a<<" != "<<b<<'\n';return false;}return true;};
    // Hard/soft boundaries, zero masks, strength and front gate.
    if(!equal(FateHairBand(0,0,0.25f,0),1)||!equal(FateHairBand(0.25f,0,0.25f,0),1)||
       !equal(FateHairBand(0.251f,0,0.25f,0),0)||!equal(FateHairBand(0.25f,0,0.25f,0.1f),0.5f)||
       !equal(FateHairGate(-0.1f,1),0)||!equal(FateHairGate(1,-0.1f),0)||!equal(FateHairGate(0.125f,0.125f),0.25f)||
       !equal(FateHairWeight(0,0,0.1f,0,0.5f,2,0.5f),0.5f)||!equal(FateHairWeight(0,0,0.1f,0,0,2,1),0)||
       !equal(FateHairFlowLengthSquared(0.6f,0.8f),1)||!equal(FateHairFlowLengthSquared(0,0),0))return 1;
    // Iris protection does not dim bright pixels, nor affect non-iris texels. Glint and fill independent.
    for(int i=0;i<=20;++i)for(int j=0;j<=20;++j){
        float r=i/10.0f,m=j/20.0f;
        if(!equal(FateEyeFloor(r,m,0.7f),r+(std::max(r,0.7f)-r)*m)||!equal(FateEyeFloor(r,0,0.7f),r)||
           !equal(FateEyeFill(m,0.25f,0.8f),m*0.2f)||!equal(FateEyeCatchlight(m,0.75f),m*0.75f)||
           !equal(FateEyeCatchlight(m,0),0))return 1;
    }
    // Mirror the signed tangent coordinate and band center, check bounded monotonic transitions.
    for(int i=-100;i<=100;++i)for(int j=-10;j<=10;++j){
        float d=i/100.0f,c=j/10.0f;
        float a=FateHairBand(d,c,0.12f,0.035f),b=FateHairBand(-d,-c,0.12f,0.035f);
        if(!equal(a,b)||a<0||a>1)return 1;
    }
    for(int i=0;i<=100;++i){
        float d=i/100.0f;float a=FateHairBand(d,0,0.25f,0.1f),b=FateHairBand(d+0.01f,0,0.25f,0.1f);
        if(a+1e-5f<b)return 1;
        ++checks;
    }
    std::cout<<checks<<" detail checks passed\n";
}
