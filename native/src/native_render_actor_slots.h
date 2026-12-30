#pragma once

#include <algorithm>
#include <string>
#include <string_view>

// Resource admission only: one implicit, fixed primary and one owned peer.
// A failed GPU creation must not reserve a peer key.
class NativeRenderActorSlots
{
public:
    enum class Role { Missing, Primary, Peer };
    static constexpr std::string_view PrimaryId="primary";
    Role Find(std::string_view id,bool primary_ready) const
    {
        if(!primary_ready||id.empty())return Role::Missing;
        if(id==PrimaryId)return Role::Primary;
        return !peer_.empty()&&id==peer_?Role::Peer:Role::Missing;
    }
    bool CanBindPeer(std::string_view id,bool primary_ready) const
    {
        return primary_ready&&peer_.empty()&&!id.empty()&&id.size()<=64&&id!=PrimaryId&&
            std::ranges::all_of(id,[](unsigned char c){
                return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';
            });
    }
    bool BindPeer(std::string_view id,bool primary_ready)
    {
        if(!CanBindPeer(id,primary_ready))return false;
        peer_=id;
        return true;
    }
    std::string_view PeerId() const {return peer_;}
private:
    std::string peer_;
};
