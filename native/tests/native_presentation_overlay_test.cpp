#include "native_presentation_overlay.h"
#include <cstdlib>
int main()
{
    const auto r=PresentationCorner::ForSize(1280,720);
    if(!r.Contains(1200,50)||r.Contains(30,50)||r.Contains(1268,50)) return EXIT_FAILURE;
    PresentationPointer p;
    if(p.Up(r,1200,50)||!p.Down(r,1200,50)||!p.Up(r,1200,50)||p.Up(r,1200,50)) return EXIT_FAILURE;
    if(p.Down(r,30,50)||p.Up(r,1200,50)||!p.Down(r,1200,50)||p.Up(r,30,50)) return EXIT_FAILURE;
    if(!p.Down(r,1200,50))return EXIT_FAILURE;
    p.Cancel(); if(p.Up(r,1200,50)) return EXIT_FAILURE;
    const auto resized=PresentationCorner::ForSize(800,450);
    if(!resized.Contains(700,50)||resized.Contains(1200,50)||PresentationCorner::ForSize(200,100).Contains(0,0)) return EXIT_FAILURE;
    return EXIT_SUCCESS;
}
