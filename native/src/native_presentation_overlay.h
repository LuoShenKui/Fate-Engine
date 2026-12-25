#pragma once
#include <algorithm>

// Logical window coordinates, independent of framebuffer DPI.
struct PresentationCorner
{
    float left{}, top{}, right{}, bottom{};
    static PresentationCorner ForSize(int w,int h)
    {
        if (w<252 || h<100) return {};
        return {float(w)-244.F,12.F,float(w)-12.F,88.F};
    }
    bool Contains(float x,float y) const
    {
        return right>left && bottom>top && x>=left && y>=top && x<right && y<bottom;
    }
};

struct PresentationPointer
{
    bool pressed=false;
    bool Down(PresentationCorner rect,float x,float y)
    {
        return pressed=rect.Contains(x,y);
    }
    // A release only toggles if the press began on the same control.
    bool Up(PresentationCorner rect,float x,float y)
    {
        const bool toggle=pressed && rect.Contains(x,y);
        pressed=false;
        return toggle;
    }
    void Cancel() { pressed=false; }
};
