#include "native_npr_overlay_order.h"
#include <array>
#include <iostream>
#include <iterator>
#include <limits>
#include <numbers>
#include <random>
#include <stdexcept>
#include <string>
using namespace fate::npr;
using Draw=OverlayDrawOrder;
using List=std::vector<Draw>;
using Slots=std::vector<std::uint32_t>;

namespace
{
void Require(bool condition,const char* message)
{
    if(!condition)throw std::runtime_error(message);
}
Slots Order(const List& draws)
{
    auto result=OrderActorOverlayDraws(draws);
    Require(result.has_value(),"valid input refused");
    return *result;
}
Slots Legacy(List draws)
{
    std::stable_sort(draws.begin(),draws.end(),[](const Draw& a,const Draw& b){return *a.depth>*b.depth;});
    Slots out;
    for(const auto& d:draws)out.push_back(d.slot);
    return out;
}
bool Before(const Slots& s,std::uint32_t a,std::uint32_t b)
{
    const auto i=std::find(s.begin(),s.end(),a),j=std::find(s.begin(),s.end(),b);
    return i!=s.end()&&j!=s.end()&&i<j;
}
bool Adjacent(const Slots& s,std::uint32_t a,std::uint32_t b)
{
    const auto i=std::find(s.begin(),s.end(),a);
    return i!=s.end()&&std::next(i)!=s.end()&&*std::next(i)==b;
}
}

int main()
try
{
    unsigned checks=0;
    const auto check=[&](bool ok,const char* label){Require(ok,label);++checks;};
    const float max=std::numeric_limits<float>::max();
    check(Order({}).empty(),"empty");
    check(Order({{101,0.f,{},{}}})==Slots{101},"singleton ordinary");

    // Exactly match the old stable sort for ordinary draws in permuted
    // insertion orders and many depth ties, including signed zero and
    // finite extremes.
    List ordinary{{0,-0.f,{},{}},{1,max,{},{}},{2,0.f,{},{}},{3,-max,{},{}},{4,2.f,{},{}},{5,2.f,{},{}}};
    std::mt19937 rng(4721);
    for(unsigned i=0;i<256;++i)
    {
        std::shuffle(ordinary.begin(),ordinary.end(),rng);
        check(Order(ordinary)==Legacy(ordinary),"legacy mismatch");
    }

    // At cardinal yaws and obliques, the actual synthetic view-depth
    // relationship reverses. No raster or actual eye geometry claimed.
    unsigned reversals=0;
    for(int degrees=0;degrees<360;degrees+=45)
    {
        const float theta=static_cast<float>(degrees)*std::numbers::pi_v<float>/180.f;
        const auto depth=[&](float x,float z){return x*std::sin(theta)+z*std::cos(theta);};
        const List draws{
            {11,depth(1.f,-1.f),"Eye.L",9},
            {40,depth(2.f,2.f),{},{}},
            {21,depth(-2.f,1.f),"Eye.R",12},
            {10,depth(-1.f,1.f),"Eye.L",2},
            {41,depth(-2.f,-2.f),{},{}},
            {20,depth(2.f,-1.f),"Eye.R",1},
            {42,depth(2.f,2.f),{},{}}
        };
        const auto result=Order(draws);
        check(Adjacent(result,10,11)&&Adjacent(result,20,21),"rank or group contiguity");
        check(Order(draws)==result,"deterministic replay");
        Slots filtered;
        for(auto id:result)if(id>=40)filtered.push_back(id);
        check(filtered==Legacy({draws[1],draws[4],draws[6]}),"ordinary relative order changed");
        auto legacy=draws;
        for(auto& x:legacy){x.group.reset();x.rank.reset();}
        if(Before(Legacy(legacy),11,10))++reversals;
    }
    check(reversals>0&&reversals<8,"test lacks depth reversal");

    // Group midpoint vs singleton depth; ties use first constituent's
    // insertion position. Inside group, rank controls draw order.
    check(Order({{4,2.f,"Eye",10},{5,2.f,{},{}},{6,-2.f,"Eye",0},{7,0.f,{},{}}})
        ==Slots{5,6,4,7},"bucket center tie");
    check(Order({{5,0.f,{},{}},{4,max,"Eye",10},{6,-max,"Eye",0},{7,-1.f,{},{}}})
        ==Slots{5,6,4,7},"overflow-safe bucket midpoint");
    check(Order({{4,max,"Eye",10},{6,max,"Eye",0},{7,max,{},{}}})
        ==Slots{6,4,7},"equal finite extreme bucket");
    check(Order({{4,-0.f,"Eye",10},{5,0.f,{},{}},{6,0.f,"Eye",0}})
        ==Slots{6,4,5},"signed zero tie");

    // Separate actor-local calls may intentionally reuse all slot/group
    // names and ranks, with independent orders. The helper has no state.
    List actor_a{{1,1.f,"Eye",1},{2,3.f,"Eye",3},{3,7.f,{},{}}};
    List actor_b{{1,-4.f,"Eye",7},{2,-6.f,"Eye",2},{3,-8.f,{},{}}};
    auto a=Order(actor_a),b=Order(actor_b);
    check(a==Slots{3,1,2}&&b==Slots{2,1,3}&&Order(actor_a)==a,"actor isolation");

    // Invalid contract returns no result, never partial or legacy fallback.
    const auto bad=[&](const List& list,const char* label)
        {check(!OrderActorOverlayDraws(list).has_value(),label);};
    bad({{1,{}, {}, {}}},"missing depth");
    bad({{1,std::numeric_limits<float>::quiet_NaN(),{},{}}},"NaN");
    bad({{1,std::numeric_limits<float>::infinity(),{},{}}},"infinity");
    bad({{1,-std::numeric_limits<float>::infinity(),{},{}}},"negative infinity");
    bad({{1,1.f,"Eye",{}}},"missing rank");
    bad({{1,1.f,{},2}},"missing group");
    bad({{1,1.f,"",2},{2,2.f,"",1}},"empty group");
    bad({{1,1.f," Eye",2},{2,2.f," Eye",1}},"whitespace group");
    bad({{1,1.f,".Eye",2},{2,2.f,".Eye",1}},"invalid group start");
    bad({{1,1.f,"Eye/Left",2},{2,2.f,"Eye/Left",1}},"invalid group character");
    const std::string long_name(33,'x');
    bad({{1,1.f,long_name,2},{2,2.f,long_name,1}},"overlong group");
    const std::string embedded_null("Eye\0L",5);
    bad({{1,1.f,embedded_null,2},{2,2.f,embedded_null,1}},"embedded nul");
    bad({{1,1.f,"Eye",-1},{2,2.f,"Eye",1}},"negative rank");
    bad({{1,1.f,"Eye",16},{2,2.f,"Eye",1}},"overrange rank");
    bad({{1,1.f,"Eye",1},{2,2.f,"Eye",1}},"duplicate rank");
    bad({{1,1.f,"Eye",1},{2,2.f,{},{}}},"incomplete group");
    bad({{1,1.f,"Eye.L",1},{2,2.f,"Eye.R",1}},"distinct incomplete groups");
    bad({{1,1.f,{},{}},{1,2.f,{},{}}},"duplicate ordinary slot");
    bad({{1,1.f,"Eye",1},{1,2.f,"Eye",2}},"duplicate grouped slot");
    bad({{1,1.f,"Eye",1},{2,2.f,"Eye",2},{1,0.f,{},{}}},"duplicate mixed slot");
    bad({{1,1.f,"Eye",1},{2,2.f,"Eye",2},{3,{}, {},{}}},"late failure");

    List capped;
    for(std::size_t i=0;i<MaxOverlayDraws;++i)capped.push_back({static_cast<std::uint32_t>(i),static_cast<float>(i%11),{},{}});
    check(Order(capped)==Legacy(capped),"native input budget legacy");
    capped.push_back({static_cast<std::uint32_t>(MaxOverlayDraws),1.f,{},{}});
    bad(capped,"over native input budget");

    // Same rank is legal in independent complete groups.
    check(Order({{1,1.f,"Eye.L",0},{2,2.f,"Eye.L",15},{3,1.f,"Eye.R",0},{4,2.f,"Eye.R",15}})
        ==Slots{1,2,3,4},"independent groups");
    std::cout<<"Native actor overlay-order CPU proof: "<<checks<<" checks, eight yaw cases, "
        <<reversals<<" actual synthetic centroid reversals; legacy tie permutations, actor/group isolation and fail-closed negatives PASS. No renderer integration.\n";
    return 0;
}
catch(const std::exception& e)
{
    std::cerr<<e.what()<<'\n';return 1;
}
