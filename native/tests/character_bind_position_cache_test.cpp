#include "character_bind_position_cache.h"
#include <chrono>
#include <cstring>
#include <iostream>
#include <limits>
#include <random>

int main()
{
    std::mt19937 rng(1774);std::uniform_real_distribution<float> u(-1.F,1.F);
    std::vector<SkinJoint> skin(28);std::vector<CharacterMatrix> world(28);
    for(std::size_t i=0;i<skin.size();++i)
    {
        skin[i].node=static_cast<std::uint32_t>(i);
        for(auto& v:skin[i].inverse_bind)v=u(rng);
        for(auto& v:world[i])v=u(rng);
    }
    std::vector<SkinVertex> vertices(30000);
    std::vector<CharacterBindPoint> cache;cache.reserve(vertices.size());
    for(auto& v:vertices)
    {
        for(auto& x:v.position)x=u(rng);
        for(auto& j:v.joints)j=rng()%skin.size();
        for(auto& weight:v.weights)weight=std::abs(u(rng));
        v.weights[rng()%4]=0.F;
        auto c=MakeCharacterBindPoint(v,skin);if(!c)return 1;cache.push_back(*c);
    }
    std::vector<std::array<float,3>> control(vertices.size()),cached(vertices.size());
    double control_ms=0,cache_ms=0;
    using Clock=std::chrono::steady_clock;
    for(int sample=0;sample<3;++sample)
    {
        auto start=Clock::now();
        for(std::size_t i=0;i<vertices.size();++i){auto p=SkinPosition(vertices[i],skin,world);if(!p)return 2;control[i]=*p;}
        auto mid=Clock::now();
        for(std::size_t i=0;i<vertices.size();++i){auto p=SkinCharacterBindPoint(cache[i],vertices[i].weights,world);if(!p)return 3;cached[i]=*p;}
        auto end=Clock::now();
        if(std::memcmp(control.data(),cached.data(),control.size()*sizeof(control.front()))!=0)return 4;
        control_ms+=std::chrono::duration<double,std::milli>(mid-start).count();
        cache_ms+=std::chrono::duration<double,std::milli>(end-mid).count();
        for(auto& m:world)for(auto& f:m)f=u(rng);
    }
    auto invalid=vertices[0];invalid.joints[0]=999;
    if(MakeCharacterBindPoint(invalid,skin)||SkinPosition(invalid,skin,world))return 5;
    auto broken=skin;broken[vertices[0].joints[0]].node=999;
    auto c=MakeCharacterBindPoint(vertices[0],broken);
    if(!c||SkinCharacterBindPoint(*c,vertices[0].weights,world)||SkinPosition(vertices[0],broken,world))return 6;
    auto nan=world;nan[cache[0].nodes[0]][0]=std::numeric_limits<float>::quiet_NaN();
    if(SkinCharacterBindPoint(cache[0],vertices[0].weights,nan)||SkinPosition(vertices[0],skin,nan))return 7;
    std::cout<<"90000 byte-identical cached bind-point results; invalid and nonfinite inputs rejected. Reference ms="<<control_ms<<" cached ms="<<cache_ms<<"\n";
}
