// SPDX-License-Identifier: MPL-2.0
// Host-independent arithmetic test of the exact HLSL function, not a GPU shader compiler.
#include <algorithm>
#include <cmath>
#include <iostream>
struct float3 { float x,y,z; float3(float a,float b,float c):x(a),y(b),z(c){} };
struct float4 { float x,y,z,w; };
using std::max;
static float saturate(float x) { return std::max(0.0f,std::min(1.0f,x)); }
static float3 lerp(float3 a,float3 b,float t) { return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t}; }
#include "../../adapters/unity/rendering/anime/Packages/com.fate.render.anime/Shaders/FateRamp.hlsl"

int main()
{
    // 检查 1–8 阶的每个平台和精确阈值、软过渡中点及导数 AA。
    int checks=0;
    auto check=[&](float actual,float expected){++checks;if(std::abs(actual-expected)>1e-5f){std::cerr<<"Mismatch "<<actual<<" vs "<<expected<<'\n';return false;}return true;};
    for(int n=1;n<=8;++n){
        float4 colors[8]{};float edges[7]{},widths[7]{};
        for(int i=0;i<n;++i) colors[i]={i*0.125f,i*0.125f,i*0.125f,0};
        for(int i=0;i<n-1;++i) edges[i]=float(i+1)/n;
        for(int i=0;i<n;++i) if(!check(FateSampleRamp((i+0.5f)/n,0,n,colors,edges,widths,0).x,i*0.125f))return 1;
        for(int i=0;i<n-1;++i) if(!check(FateSampleRamp(edges[i],0,n,colors,edges,widths,0).x,(i+1)*0.125f))return 1;
    }
    float4 colors[8]{{0,0.2f,0.4f,0},{1,0.6f,0.8f,0}};
    float edges[7]{0.5f}, widths[7]{0.1f};
    auto center=FateSampleRamp(0.5f,0,2,colors,edges,widths,0);
    if(!check(center.x,0.5f)||!check(center.y,0.4f)||!check(center.z,0.6f))return 1;
    widths[0]=0;
    if(!check(FateSampleRamp(0.5f,0.1f,2,colors,edges,widths,1).x,0.5f))return 1;
    std::cout<<checks<<" checks passed\n";
}
