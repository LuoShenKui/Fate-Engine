// Deliberately link only the runtime project library. This must not require an
// editor session, GUI, renderer, or Recipe writer to decode a valid asset.
#include "native_project.h"

#include <iostream>

int main(int argc,char** argv)
{
    if(argc!=2) return 2;
    std::string error;
    const auto project=LoadNativeProject(argv[1],error);
    if(!project)
    {
        std::cerr<<error<<'\n';
        return 1;
    }
    if(project->empty_scene || project->recipe_id!="native-navigation-room" ||
       project->asset_id!="fate.scene.navigation.ring" ||
       project->geometry.positions.empty() || project->geometry.triangles.empty() ||
       project->bricks.size()!=1 || project->bricks.front().id!="fate.door.basic" ||
       project->bricks.front().locked!=true ||
       !project->anime_ramp || project->scene_runtime_sha256.size()!=64 ||
       project->recipe_sha256.size()!=64)
    {
        std::cerr<<"Runtime project decoded an unexpected navigation fixture\n";
        return 1;
    }
    std::cout<<"Read-only project loader resolved signed scene, Recipe, Brick and ramp without authoring linkage\n";
    return 0;
}
