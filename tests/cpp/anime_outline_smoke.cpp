// SPDX-License-Identifier: MPL-2.0
// Compile the exact portable HLSL functions as C++ for arithmetic regression.
// This is not a Unity compiler or rasterizer test.
#include <algorithm>
#include <cmath>
#include <iostream>
struct float2 { float x,y; float2(float a,float b):x(a),y(b){} };
using std::max;
using std::sqrt;
static float saturate(float x){return std::clamp(x,0.0f,1.0f);}
#include "../../adapters/unity/rendering/anime/Packages/com.fate.render.anime/Shaders/FateOutline.hlsl"
int main(){
    int checks=0;
    auto eq=[&](double actual,double expected){++checks;if(!std::isfinite(actual)||std::abs(actual-expected)>2e-4){std::cerr<<actual<<" != "<<expected<<'\n';return false;}return true;};
    // Fixed endpoints, interpolated light weighting, optional vertex-alpha weight.
    if(!eq(FateOutlineWidth(4,2,-1,0,0),4)||!eq(FateOutlineWidth(4,2,1,0,0),2)||
       !eq(FateOutlineWidth(4,2,0,0.25f,1),0.75)||!eq(FateOutlineWidth(4,2,0,0,1),0)||
       !eq(FateOutlineWidth(4,2,0,1,1),3))return 1;
    for(int n=-100;n<=100;n++)for(int a=0;a<=10;a++){
        float ndl=n/100.0f,alpha=a/10.0f;
        if(!eq(FateOutlineWidth(5,1,ndl,alpha,1),(3-2*ndl)*alpha))return 1;
        if(!eq(FateOutlineWidth(5,1,ndl,alpha,0),3-2*ndl))return 1;
    }
    // Independently check projected pixel LENGTH and DIRECTION for multiple aspect
    // ratios, depths, off-axis positions and both orthographic/perspective w.
    for(float w:{0.1f,0.5f,1.f,3.f,10.f,100.f})
    for(float width:{320.f,1280.f,1920.f,3840.f})
    for(float height:{240.f,720.f,1080.f,2160.f})
    for(float ndcx:{-0.8f,0.f,0.8f})
    for(float ndcy:{-0.7f,0.3f})
    for(float dw:{-0.5f,0.f,0.5f})
    for(float pixels:{0.5f,2.f,5.f,16.f}) {
        const float x=w*ndcx,y=w*ndcy,dx=0.8f,dy=-0.6f;
        auto delta=FateOutlineOffset(x,y,w,dx,dy,dw,width,height,pixels);
        const double px=delta.x/w*width/2,py=delta.y/w*height/2;
        const double dirx=(dx-ndcx*dw)*width,diry=(dy-ndcy*dw)*height;
        const double norm=std::hypot(dirx,diry);
        if(!eq(std::hypot(px,py),pixels)||!eq(px,pixels*dirx/norm)||!eq(py,pixels*diry/norm))return 1;
    }
    // Degenerate projected normal, invalid target size, zero width, near/behind camera.
    for(auto z:{FateOutlineOffset(1,2,1,1,2,1,1920,1080,2),
                FateOutlineOffset(0,0,0,1,0,0,1920,1080,2),
                FateOutlineOffset(0,0,-1,1,0,0,1920,1080,2),
                FateOutlineOffset(0,0,0.00001f,1,0,0,1920,1080,2),
                FateOutlineOffset(0,0,1,1,0,0,0,1080,2),
                FateOutlineOffset(0,0,1,1,0,0,1920,1080,0)}){
        if(!eq(z.x,0)||!eq(z.y,0))return 1;
    }
    std::cout<<checks<<" outline arithmetic assertions passed\n";
}
