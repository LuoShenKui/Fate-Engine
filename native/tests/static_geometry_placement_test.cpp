#include "scene_geometry.h"

#include <cmath>
#include <iostream>
#include <limits>

int main()
{
    const SceneGeometry source{{0,0,0, 1,0,0, 0,0,1},{0,1,2}};
    SceneGeometry scene;
    if (!AppendTranslatedStaticGeometry(scene,source,{0,0,0}) ||
        !AppendTranslatedStaticGeometry(scene,source,{4,2,-3}) ||
        scene.positions!=std::vector<float>{0,0,0, 1,0,0, 0,0,1, 4,2,-3, 5,2,-3, 4,2,-2} ||
        scene.triangles!=std::vector<int>{0,1,2,3,4,5})
        return 1;
    const auto before=scene;
    auto bad=source;
    bad.triangles[2]=3;
    if (AppendTranslatedStaticGeometry(scene,bad,{0,0,0})) return 2;
    bad=source;
    bad.triangles[0]=-1;
    if (AppendTranslatedStaticGeometry(scene,bad,{0,0,0})) return 3;
    if (AppendTranslatedStaticGeometry(scene,source,{0,std::numeric_limits<float>::infinity(),0})) return 4;
    bad=source;
    bad.positions[0]=std::numeric_limits<float>::max();
    if (AppendTranslatedStaticGeometry(scene,bad,{std::numeric_limits<float>::max(),0,0})) return 5;
    if (AppendTranslatedStaticGeometry(scene,scene,{0,0,0}) || scene.positions!=before.positions ||
        scene.triangles!=before.triangles || source.triangles!=std::vector<int>{0,1,2}) return 6;
    SceneGeometry rotated;
    if (!AppendTransformedStaticGeometry(rotated,source,{4,2,-3},90.F,2.F) ||
        rotated.triangles != source.triangles || rotated.positions.size()!=9) return 7;
    const std::vector<float> expected{4,2,-3,4,2,-5,6,2,-3};
    for (std::size_t i=0;i<expected.size();++i)
        if (std::abs(rotated.positions[i]-expected[i])>1e-5F) return 8;
    const auto preserved=rotated;
    if (AppendTransformedStaticGeometry(rotated,source,{},0.F,0.F) ||
        AppendTransformedStaticGeometry(rotated,source,{},181.F,1.F) ||
        AppendTransformedStaticGeometry(rotated,source,{},0.F,-2.F) ||
        AppendTransformedStaticGeometry(rotated,bad,{},0.F,100.F) ||
        rotated.positions!=preserved.positions || rotated.triangles!=preserved.triangles) return 9;
    std::cout << "Static instances preserve source; 90-degree yaw follows Y-up, scale precedes translation, invalid transforms leave geometry untouched.\n";
    return 0;
}
