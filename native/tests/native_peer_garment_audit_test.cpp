#include "native_peer_garment_audit.h"
#include <iostream>
#include <numbers>
using namespace fate::npr;
int main()
{
    const std::array<ContactVec3,3> body{{{0,-.04F,-.04F},{0,.04F,-.04F},{0,0,.04F}}};
    const std::array<ContactVec3,3> garment{{{-.01F,-.01F,-.01F},{.01F,.01F,-.01F},{.01F,0,.01F}}};
    const std::array<ContactUv,3> uv{{{.5F,.5F},{.5F,.5F},{.5F,.5F}}};
    const std::array<std::uint32_t,3> ids{0,1,2},bad{0,1,3};
    const std::array<std::uint8_t,4> visible{255,255,255,255},hidden{};
    const GarmentContactMask mask{visible,2,2,128},cutout{hidden,2,2,128};
    const PeerGarmentPlacement a{{10000,0,-10000},0},away{{10001,0,-10000},0};
    const auto measure=[&](PeerGarmentPlacement x,PeerGarmentPlacement y,const GarmentContactMask& m,
        std::span<const std::uint32_t> g=std::span<const std::uint32_t>{}){
        return MeasurePeerGarmentSurfaceContacts(garment,g.empty()?std::span<const std::uint32_t>(ids):g,
            x,body,uv,ids,y,m);
    };
    if(measure(a,a,mask)!=1||measure(a,away,mask)!=0||measure(a,a,cutout)!=0||measure(a,a,mask,bad))return 1;
    const PeerGarmentPlacement turn{{10000,0,-10000},std::numbers::pi_v<float>/2};
    if(measure(turn,turn,mask)!=1||measure(turn,away,mask)!=0)return 2;
    if(MeasurePeerGarmentSurfaceContacts(garment,ids,a,body,uv,bad,a,mask)||
       MeasurePeerGarmentSurfaceContacts(garment,ids,a,body,std::span<const ContactUv>(uv).first(2),ids,a,mask))return 3;
    if(!ParsePeerGarmentAudit(nullptr,nullptr)||!ParsePeerGarmentAudit("1","1")||!ParsePeerGarmentAudit("clear",nullptr)||
        ParsePeerGarmentAudit(nullptr,"1")||ParsePeerGarmentAudit("clear","0")||ParsePeerGarmentAudit("0",nullptr))return 4;
    std::cout<<"Independent signed peer garment audit: exact crossing, distance, alpha, yaw, bounds and mode gates passed.\n";
}
