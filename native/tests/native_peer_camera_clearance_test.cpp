#include "peer_camera_clearance.h"
#include <cmath>
#include <iostream>
#include <limits>
int main()
{
    using V=std::array<float,3>;
    const V peer{0,0,0};
    const auto near=[](float a,float b){return std::abs(a-b)<1e-5F;};
    if(!near(PeerCameraFraction({-2,.8F,0},{4,0,0},peer),.41F))return 1;
    if(PeerCameraFraction({-2,.8F,1},{4,0,0},peer)!=1.F)return 2;
    if(PeerCameraFraction({0,.8F,0},{1,0,0},peer)!=0.F)return 3;
    if(!near(PeerCameraFraction({0,3,0},{0,-3,0},peer),(3.F-1.78F)/3.F))return 4;
    if(PeerCameraFraction({0,3,0},{0,1,0},peer)!=1.F)return 5;
    if(PeerCameraFraction({-2,.8F,0},{0,0,0},peer)!=1.F)return 6;
    if(PeerCameraFraction({0,0,0},{1,0,0},{std::numeric_limits<float>::quiet_NaN(),0,0})!=1.F)return 7;
    if(!near(PeerCameraFraction({10000,.8F,-10002},{0,0,4},{10000,0,-10000}),.41F))return 8;
    const V ray{4,0,0};
    if(PeerCameraSoftFraction({-2,.8F,1},ray,peer)!=1.F)return 9;
    if(!near(PeerCameraSoftFraction({-2,.8F,0},ray,peer),PeerCameraFraction({-2,.8F,0},ray,peer)-.01F))return 10;
    float last=1.F;
    for(unsigned i=0;i<=800;++i)
    {
        const float z=.8F-i*.001F;
        const V origin{-2,.8F,z};
        const float soft=PeerCameraSoftFraction(origin,ray,peer);
        if(soft>last+1e-5F || last-soft>.02F)return 11;
        if(PeerCameraFraction(origin,{4*soft,0,0},peer)!=1.F)return 12;
        last=soft;
    }
    if(PeerCameraSoftFraction({0,.8F,0},{0,0,0},peer)!=.005F)return 13;
    if(PeerCameraSoftFraction({.6F,.8F,0},{3,0,0},peer)!=1.F)return 14;
    std::cout<<"Peer camera: capsule and continuous approach envelope verified.\n";
}
