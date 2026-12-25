#include "native_ribbon_history.h"
#include <limits>

int main()
{
    NativeRibbonHistory ribbon;
    using Edge=NativeRibbonHistory::Edge;
    const auto edge=[](float x) -> Edge { return {{{x,0,0}},{{x,1,0}}}; };
    const auto nan=std::numeric_limits<float>::quiet_NaN();
    if (ribbon.Begin(0,.01F,1.F) || ribbon.Begin(0,.2F,nan) || !ribbon.Begin(0,.2F,1.F)) return 1;
    if (!ribbon.Publish(0,edge(0)) || ribbon.Publish(0,edge(.1F)) ||
        ribbon.Publish(.01,edge(0)) || ribbon.Publish(.02,edge(nan)) || !ribbon.Build(.05).empty()) return 2;
    if (!ribbon.Publish(.083,edge(.2F)) || !ribbon.Publish(.166,edge(.4F))) return 3;
    const auto strip=ribbon.Build(.166);
    if (strip.size()!=6 || strip[0].position!=edge(0).a || strip[5].position!=edge(.4F).b ||
        !(strip[0].opacity<strip[2].opacity && strip[2].opacity<strip[4].opacity) ||
        strip[4].across!=0.F || strip[5].across!=1.F || !ribbon.Build(.15).empty()) return 4;
    if (!ribbon.Publish(.17,edge(4.F)) || !ribbon.Build(.17).empty() ||
        !ribbon.Publish(.19,edge(4.2F))) return 5;
    ribbon.End();
    if (ribbon.Publish(.20,edge(4.3F)) || ribbon.Build(.24).size()!=4 || !ribbon.Build(.45).empty()) return 6;
    if (!ribbon.Begin(0,.2F,1.F) || !ribbon.Publish(0.,edge(0.F)) || !ribbon.Build(.5).empty() ||
        ribbon.Publish(.1,edge(.2F))) return 7;
    if (!ribbon.Begin(0,.6F,1.F)) return 7;
    for (int i=0;i<80;++i) if (!ribbon.Publish(i*.002,edge(i*.01F))) return 8;
    if (ribbon.Build(.159).size()!=64) return 9;
    ribbon.Reset();
    return ribbon.Build(.159).empty() && !ribbon.Publish(.16,edge(0)) ? 0 : 10;
}
