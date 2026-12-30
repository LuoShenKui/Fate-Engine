#include "native_render_actor_slots.h"
#include <iostream>
#include <stdexcept>

int main()
{
    using Role=NativeRenderActorSlots::Role;
    NativeRenderActorSlots slots;
    auto require=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
    try
    {
        require(slots.Find("primary",false)==Role::Missing&&!slots.BindPeer("npc",false),
            "no resource before primary GPU readiness");
        require(slots.Find("primary",true)==Role::Primary&&slots.Find("npc",true)==Role::Missing,
            "fixed primary and no implicit peer role");
        for(const auto id:{"","primary","NPC","n p","../npc"})
            require(!slots.CanBindPeer(id,true)&&!slots.BindPeer(id,true),"reject invalid peer ID");
        require(!slots.BindPeer(std::string(65,'a'),true),"reject oversized peer ID");
        std::string source="npc_7";
        require(slots.CanBindPeer(source,true)&&slots.PeerId().empty(),"preflight does not reserve slot");
        require(slots.BindPeer(source,true),"bind after successful initialization");
        source="npc_8";
        require(slots.PeerId()=="npc_7"&&slots.Find("npc_7",true)==Role::Peer&&
            slots.Find(source,true)==Role::Missing,"owned stable exact key");
        require(!slots.BindPeer(source,true)&&!slots.BindPeer("npc_7",true)&&
            slots.Find("primary",true)==Role::Primary&&slots.Find("npc_7",true)==Role::Peer,
            "no replacement or duplicate registration");
        require(slots.Find("npc_7",false)==Role::Missing&&slots.Find("",true)==Role::Missing,
            "not ready and empty key never route");
        std::cout<<"Native render actor slot admission and exact role resolution PASS\n";
    }
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
