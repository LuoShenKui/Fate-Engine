#include "character_normal_palette.h"
#include <chrono>
#include <cstring>
#include <iostream>
#include <random>

static bool Reference(const SkinVertex& v,std::span<const SkinJoint> skin,
    std::span<const CharacterMatrix> world,std::array<float,3>& out)
{
    bx::Vec3 normal{0,0,0};
    if(!v.normal)return false;
    for(std::size_t i=0;i<4;++i)
    {
        if(v.weights[i]==0)continue;
        const auto& joint=skin[v.joints[i]];
        float matrix[16];bx::mtxMul(matrix,joint.inverse_bind.data(),world[joint.node].data());
        const bx::Vec3 x{matrix[0],matrix[1],matrix[2]},y{matrix[4],matrix[5],matrix[6]},z{matrix[8],matrix[9],matrix[10]};
        const auto cx=bx::cross(y,z),cy=bx::cross(z,x),cz=bx::cross(x,y);
        const auto determinant=bx::dot(x,cx);
        if(!std::isfinite(determinant)||std::abs(determinant)<1.0e-10F)return false;
        const auto n=*v.normal;
        auto value=bx::add(bx::add(bx::mul(cx,n[0]),bx::mul(cy,n[1])),bx::mul(cz,n[2]));
        normal=bx::add(normal,bx::mul(value,v.weights[i]/determinant));
    }
    const auto length=bx::dot(normal,normal);
    if(!std::isfinite(length)||length<1.0e-10F)return false;
    normal=bx::normalize(normal);out={normal.x,normal.y,normal.z};return true;
}
int main()
{
    std::mt19937 rng(0xF47E);std::uniform_real_distribution<float> value(-1.F,1.F);
    constexpr std::size_t joints=64,count=60000;
    std::vector<SkinJoint> skin(joints);std::vector<CharacterMatrix> world(joints);
    for(std::size_t i=0;i<joints;++i)
    {
        skin[i].node=static_cast<std::uint32_t>(i);
        bx::mtxSRT(skin[i].inverse_bind.data(),1.F+.3F*value(rng),1.F+.3F*value(rng),1.F+.3F*value(rng),
            value(rng),value(rng),value(rng),value(rng),value(rng),value(rng));
        bx::mtxSRT(world[i].data(),(i%3==0?-1.F:1.F)*(1.F+.4F*value(rng)),1.F+.4F*value(rng),1.F+.4F*value(rng),
            value(rng),value(rng),value(rng),value(rng),value(rng),value(rng));
    }
    std::vector<SkinVertex> vertices(count);
    for(auto& v:vertices)
    {
        v.normal=std::array{value(rng),value(rng),value(rng)};
        float total=0.;for(unsigned i=0;i<4;++i){v.joints[i]=rng()%joints;v.weights[i]=std::abs(value(rng));total+=v.weights[i];}
        for(auto& w:v.weights)w/=total;
    }
    std::vector<std::array<float,3>> a(count),b(count);
    auto begin=std::chrono::steady_clock::now();
    for(std::size_t i=0;i<count;++i)if(!Reference(vertices[i],skin,world,a[i]))return 1;
    auto mid=std::chrono::steady_clock::now();
    auto palette=BuildCharacterNormalPalette(skin,world);
    for(std::size_t i=0;i<count;++i)if(!SkinCharacterNormal(vertices[i],palette,b[i]))return 2;
    auto end=std::chrono::steady_clock::now();
    if(std::memcmp(a.data(),b.data(),a.size()*sizeof(a[0]))!=0)return 3;
    // A singular joint unused by a vertex remains permissible; nonzero rejects.
    world[0].fill(0);palette=BuildCharacterNormalPalette(skin,world);
    SkinVertex v{};v.normal=std::array{1.F,0.F,0.F};v.joints={0,1,1,1};v.weights={0,1,0,0};
    std::array<float,3> out{};if(!SkinCharacterNormal(v,palette,out))return 4;
    v.weights={1,0,0,0};if(SkinCharacterNormal(v,palette,out))return 5;
    v.joints[0]=static_cast<std::uint32_t>(joints);if(SkinCharacterNormal(v,palette,out))return 6;
    std::cout<<"60000 exact weighted normal results; singular/invalid influences rejected. Reference ms="
        <<std::chrono::duration<double,std::milli>(mid-begin).count()<<", cached ms="
        <<std::chrono::duration<double,std::milli>(end-mid).count()<<'\n';
}
