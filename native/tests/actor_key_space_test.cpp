#include "actor_key_space.h"
#include "anime_ramp.h"

#include <bx/math.h>
#include <cmath>
#include <iostream>

int main()
{
    try
    {
        const auto require=[](bool ok,const char* message) {
            if (!ok) throw std::runtime_error(message);
        };
        const auto same=[](const auto& a,const auto& b) {
            return std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2])<1.e-5F;
        };
        float view[16], model[16];
        const std::array input{0.F,0.F,-1.F};
        bx::mtxLookAt(view,{5.F,0.F,0.F},{0.F,0.F,0.F});
        bx::mtxSRT(model,1,1,1,0,1.57079632679F,0,11,12,13);
        const auto world=ResolveActorKeyDirection(ParseActorKeySpace("world"),input,view,model);
        const auto camera=ResolveActorKeyDirection(ParseActorKeySpace("camera"),input,view,model);
        const auto actor=ResolveActorKeyDirection(ParseActorKeySpace("actor"),input,view,model);
        const auto expected=bx::mul(bx::Vec3{input[0],input[1],input[2]},model);
        require(same(world,input),"World light changed with actor or camera");
        require(same(camera,std::array{1.F,0.F,0.F}),"Camera-side light did not orbit with the camera");
        require(same(actor,std::array{expected.x-11.F,expected.y-12.F,expected.z-13.F}),
            "Actor light did not follow the actor's world basis");
        bx::mtxLookAt(view,{3.F,4.F,0.F},{0.F,0.F,0.F});
        const auto pitched=ResolveActorKeyDirection(ActorKeySpace::Camera,input,view,model);
        require(same(pitched,std::array{.6F,.8F,0.F}),"Pitched camera did not preserve relative light");
        require(same(ResolveActorKeyDirection(ActorKeySpace::Actor,input,view,model),actor),
            "Actor-relative light changed while only camera moved");
        AnimeRamp ramp;
        ramp.count=3;
        ramp.colors[0]={.25F,.25F,.25F,.5F};
        ramp.colors[1]={.5F,.5F,.5F,.75F};
        ramp.colors[2]={1.F,1.F,1.F,1.F};
        const auto colors=TintedCharacterShadowBands(ramp,{.5F,1.F,2.F});
        require(colors[0]==std::array{.125F,.25F,.5F,.5F} &&
            colors[1]==std::array{.25F,.5F,1.F,.75F} && colors[2]==ramp.colors[2],
            "Linear character shadow tint changed lit band or alpha");
        try { (void)ParseActorKeySpace("scene"); }
        catch (const std::invalid_argument&) { return 0; }
        throw std::runtime_error("Invalid light space was accepted");
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
