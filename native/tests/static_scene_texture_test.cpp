#include "scene_geometry.h"

#include <iostream>

int main(int count,char** path)
{
    if (count!=9) return 2;
    std::string error;
    const auto textured=LoadGlbGeometry(path[1],error);
    const auto external=LoadGlbGeometry(path[2],error);
    if (!textured || !external || textured->texture_ranges.size()!=2 ||
        !external->texture_ranges.empty() || !textured->color_ranges.empty() ||
        textured->positions!=external->positions || textured->triangles!=external->triangles) return 3;
    const auto& a=textured->texture_ranges[0];
    const auto& b=textured->texture_ranges[1];
    const std::vector<std::array<float,2>> expected{{0.F,0.F},{0.F,1.F},{1.F,0.F}};
    if (!a.image || a.image!=b.image || !a.corners || !b.corners ||
        *a.corners!=expected || *b.corners!=expected ||
        a.paint.first_index!=0 || a.paint.end_index!=3 ||
        b.paint.first_index!=3 || b.paint.end_index!=6 ||
        a.paint.linear_rgb!=std::array{0.5F,0.75F,1.F} ||
        a.u!=SceneGeometry::Wrap::Clamp || a.v!=SceneGeometry::Wrap::Mirror ||
        (!a.nearest_min || !a.nearest_mag || a.mipmaps || a.nearest_mip)) return 4;
    for (int i=3;i<=5;++i)
        if (LoadGlbGeometry(path[i],error) || error.empty()) return 5;
    const auto unsupported=LoadGlbGeometry(path[6],error);
    if (!unsupported || !unsupported->texture_ranges.empty()) return 6;
    const auto mixed=LoadGlbGeometry(path[7],error);
    if (!mixed || mixed->texture_ranges.size()!=2) return 7;
    const auto& plain=mixed->texture_ranges[0];const auto& mip=mixed->texture_ranges[1];
    if (plain.image!=mip.image || plain.mipmaps || !plain.nearest_min || !plain.nearest_mag ||
        !mip.mipmaps || !mip.nearest_mip || mip.nearest_min || mip.nearest_mag) return 8;
    if (LoadGlbGeometry(path[8],error) || error.empty()) return 9;
    std::cout<<"Embedded PNG reused across two primitive ranges; mirrored corner UV mapping; unsafe or incomplete supported inputs rejected; legacy/external fallback preserves geometry.\n";
    return 0;
}
