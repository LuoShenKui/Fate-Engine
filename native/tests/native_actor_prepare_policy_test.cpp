#include "native_actor_prepare_policy.h"
#include <iostream>

int main()
{
    using P=NativeActorPreparePolicy;
    using M=NativeActorPrepareMode;
    if(ParseNativeActorPreparePolicy(nullptr)!=P::Auto ||
       ParseNativeActorPreparePolicy("0")!=P::Serial ||
       ParseNativeActorPreparePolicy("1")!=P::Parallel ||
       ParseNativeActorPreparePolicy("") || ParseNativeActorPreparePolicy("async") ||
       ParseNativeActorPreparePolicy("2"))
        return 1;
    for(unsigned cores: {0U,1U,2U,64U})
        for(bool pair: {false,true})
        {
            if(ResolveNativeActorPrepare(P::Serial,pair,cores)!=M::Serial) return 2;
            if(ResolveNativeActorPrepare(P::Auto,pair,cores)!=
                (pair&&cores>1?M::Parallel:M::Serial)) return 3;
            const auto forced=ResolveNativeActorPrepare(P::Parallel,pair,cores);
            if((pair&&forced!=M::Parallel)||(!pair&&forced)) return 4;
        }
    std::cout<<"Native independent actor preparation policy PASS\n";
}
