#include "native_impact_frame.h"
#include <limits>

int main()
{
    const auto replay=[](double dt,unsigned expected) {
        NativeImpactFrame effect;
        if (effect.Begin(0.F) || effect.Begin(.9F) ||
            effect.Begin(std::numeric_limits<float>::quiet_NaN()) || !effect.Begin(.8F)) return false;
        float previous=1.F;
        unsigned active=0;
        for (unsigned i=0;i<expected+4;++i)
        {
            if (effect.Begin(.4F)) return false;
            const auto value=effect.SampleAndAdvance(dt);
            if (value>previous) return false;
            previous=value;
            active+=value>0.F;
        }
        for (unsigned i=0;i<120;++i) if (effect.SampleAndAdvance(dt)!=0.F) return false;
        return active==expected && effect.Begin(.4F) && effect.SampleAndAdvance(.2)==0.F &&
            effect.SampleAndAdvance(dt)==0.F;
    };
    return replay(1./60.,5) && replay(1./120.,10) ? 0 : 1;
}
