// SPDX-License-Identifier: MPL-2.0
// Compile exactly the portable HLSL arithmetic; this does not compile Unity shaders.
#include <algorithm>
#include <cmath>
#include <iostream>
using std::max;
using std::sqrt;
static float saturate(float x){return std::clamp(x,0.0f,1.0f);}
#include "../../adapters/unity/rendering/anime/Packages/com.fate.render.anime/Shaders/FateFaceSdf.hlsl"
int main(){
    int checks=0;
    auto equal=[&](float actual,float expected){++checks;if(!std::isfinite(actual)||std::abs(actual-expected)>1e-5f){std::cerr<<actual<<" != "<<expected<<'\n';return false;}return true;};
    auto sample=[](float f,float r,float a,float b,float pa=0,float pb=0,float soft=0){return FateFaceCoordinate(f,r,a,b,pa,pb,0.42f,soft,0.08f,0.2f,0.8f);};
    // Threshold direction, independent masks and explicit protection.
    if(!equal(sample(0,1,0.4f,0.6f),0.8f)||!equal(sample(0,-1,0.4f,0.6f),0.2f)||
       !equal(sample(0,-1,0.4f,0.6f,0,1),0.8f)||!equal(sample(0,-1,0.4f,0.6f,0,0.5f),0.5f)||
       !equal(sample(0,1,0.5f,0.6f,0,0,0.1f),0.5f)||!equal(sample(0,0,0.1f,0.9f),0.42f))return 1;
    // Exhaustively check mirror symmetry and finite bounded output for yaw/pitch sweep.
    for(int yaw=-180;yaw<=180;yaw+=5)for(int pitch=-90;pitch<=90;pitch+=15){
        float y=yaw*0.01745329252f,p=pitch*0.01745329252f;
        float f=std::cos(y)*std::cos(p),r=std::sin(y)*std::cos(p);
        float a=sample(f,r,0.35f,0.72f,0.1f,0.5f,0.02f);
        float b=sample(f,-r,0.72f,0.35f,0.5f,0.1f,0.02f);
        if(!equal(a,b)||a<0.2f-1e-5f||a>0.8f+1e-5f)return 1;
    }
    // Crossing the seam with different protection values must not jump.
    if(!equal(sample(-1,0,0.5f,0.5f,0,1),0.5f))return 1;
    if(std::abs(sample(-1,0.00001f,0.5f,0.5f,0,1)-sample(-1,-0.00001f,0.5f,0.5f,0,1))>0.001f)return 1;
    ++checks;
    std::cout<<checks<<" face checks passed\n";
}
