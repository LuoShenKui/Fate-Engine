#pragma once
#include "native_garment_contacts.h"
#include <bx/math.h>
#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>
#include <vector>

namespace fate::npr {
// Explicit headless measurement only; clear is the CI acceptance gate.
enum class PeerGarmentAuditMode { Off, Measure, Clear };
struct PeerGarmentAuditOptions {PeerGarmentAuditMode mode;bool positive_control;};
inline std::optional<PeerGarmentAuditOptions> ParsePeerGarmentAudit(const char* mode,const char* positive)
{
    auto m=PeerGarmentAuditMode::Off;
    if(mode)
    {
        if(std::string_view(mode)=="1")m=PeerGarmentAuditMode::Measure;
        else if(std::string_view(mode)=="clear")m=PeerGarmentAuditMode::Clear;
        else return {};
    }
    if(positive&&(std::string_view(positive)!="1"||m==PeerGarmentAuditMode::Off))return {};
    return PeerGarmentAuditOptions{m,positive!=nullptr};
}
struct PeerGarmentPlacement {ContactVec3 origin;float yaw;};
inline std::optional<std::size_t> MeasurePeerGarmentSurfaceContacts(
    std::span<const ContactVec3> garment_positions,std::span<const std::uint32_t> garment,
    PeerGarmentPlacement own,std::span<const ContactVec3> body_positions,
    std::span<const ContactUv> body_uv,std::span<const std::uint32_t> body,
    PeerGarmentPlacement peer,const GarmentContactMask& mask)
{
    if(garment_positions.empty()||body_positions.empty()||
        garment_positions.size()>65536||body_positions.size()>65536-garment_positions.size()||
        body_positions.size()!=body_uv.size()||
        !std::isfinite(own.yaw)||!std::isfinite(peer.yaw)||
        !std::ranges::all_of(own.origin,[](float x){return std::isfinite(x);})||
        !std::ranges::all_of(peer.origin,[](float x){return std::isfinite(x);}))return {};
    if(std::ranges::any_of(garment,[&](auto id){return id>=garment_positions.size();})||
        std::ranges::any_of(body,[&](auto id){return id>=body_positions.size();}))return {};
    float a[16],b[16];
    bx::mtxSRT(a,1,1,1,0,own.yaw,0,0,0,0);
    bx::mtxSRT(b,1,1,1,0,peer.yaw,0,peer.origin[0]-own.origin[0],peer.origin[1]-own.origin[1],peer.origin[2]-own.origin[2]);
    auto point=[](const ContactVec3& p,const float* m)->ContactVec3{const auto x=bx::mul(bx::Vec3{p[0],p[1],p[2]},m);return {x.x,x.y,x.z};};
    std::vector<ContactVec3> points;points.reserve(garment_positions.size()+body_positions.size());
    std::vector<ContactUv> uv;uv.reserve(points.capacity());
    for(const auto& v:garment_positions){points.push_back(point(v,a));uv.push_back({});}
    for(std::size_t k=0;k<body_positions.size();++k){points.push_back(point(body_positions[k],b));uv.push_back(body_uv[k]);}
    const auto offset=static_cast<std::uint32_t>(garment_positions.size());
    std::vector<std::uint32_t> body_indices;body_indices.reserve(body.size());
    for(auto id:body)body_indices.push_back(offset+id);
    return MeasureGarmentSurfaceContacts(points,uv,body_indices,garment,mask);
}
}
