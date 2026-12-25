#include "native_edit_session.h"
#include "navigation_mesh.h"
#include "physics_world.h"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>

int main(int argc,char** argv)
{
    if (argc!=4) return 2;
    std::string error;
    auto edit=NativeEditSession::CreateEmpty(argv[1],error);
    NativeEditSession::AssetImportMetadata info{"Collision acceptance","Fate Engine","fate-official","MIT",true,true,true,true};
    if (!edit) { std::cerr<<error; return 3; }
    auto placed=edit->ImportFirstEnvironment(argv[2],info,error);
    if (!placed || !placed->ImportStaticProp(argv[3],info,{0,0,0},error))
    { std::cerr<<error; return 4; }
    const auto id=placed->Project().static_instances.front().id;
    const auto fit=placed->Project().static_box_fits.at(0);
    if (!fit || placed->Project().static_instances.front().collision_box ||
        std::abs(fit->center[0]-4.F)>.001F || std::abs(fit->center[1]-1.3F)>.001F ||
        std::abs(fit->center[2]-2.F)>.001F || std::abs(fit->half_extents[0]-.025F)>.001F ||
        std::abs(fit->half_extents[1]-1.5F)>.001F || std::abs(fit->half_extents[2]-2.5F)>.001F)
        return 15;
    const std::array<float,3> start{1.5F,.02F,2.F}, goal{6.5F,.02F,2.F};
    auto run=[&](const char* mode,const SceneGeometry& g,bool route_expected) {
        PhysicsWorld physics;
        NavigationMesh mesh;
        if (!physics.AddPlayer(g,start)||!mesh.Bake(g.CollisionPositions(),g.CollisionTriangles())) return -2.F;
        const auto route=mesh.FindAuthoredRoute(start,goal);
        physics.SetPlayerInput(1,0,false);
        for (int i=0;i<150;++i)
            if (!physics.Advance(PhysicsWorld::fixed_step)) return -2.F;
        const auto feet=physics.PlayerFeet();
        std::cout << mode << " x="<<feet[0]<<" y="<<feet[1]<<" z="<<feet[2]<<" route="<<route.size()<<'\n';
        if (std::abs(feet[1])>.12F || route.empty()==route_expected) return -2.F;
        return feet[0];
    };
    const auto solid=placed->Project().geometry;
    const std::vector<SceneGeometry::ColorRange> authored{
        {0,6,{.25F,.5F,.75F}}, {6,12,{.75F,.25F,.125F}}, {12,18,{.125F,.5F,.75F}}};
    if (solid.color_ranges!=authored) return 18;
    const std::array<float,3> tint{.25F,.75F,.125F};
    if (!placed->SetStaticInstanceBaseColor(id,tint,error) ||
        placed->CreatePlayProject().geometry.color_ranges!=std::vector<SceneGeometry::ColorRange>{
            authored.front(), {6,18,tint}} ||
        !placed->SetStaticInstanceBaseColor(id,std::nullopt,error) ||
        placed->Project().geometry.color_ranges!=authored)
        return 19;
    const auto a=run("mesh",solid,false);
    if (!placed->SetStaticInstanceMeshCollision(id,false,error)) { std::cerr<<error; return 5; }
    const auto play=placed->CreatePlayProject();
    const auto b=run("visual_only",play.geometry,true);
    if (!(a>2.5F && a<3.99F && b>6.5F &&
        play.geometry.positions==solid.positions && play.geometry.triangles==solid.triangles)) return 6;

    const StaticCollisionBox box{{5.5F,1.35F,2.F},{.2F,1.45F,2.5F}};
    auto invalid=box;
    invalid.half_extents[0]=0.F;
    if (placed->SetStaticInstanceCollision(id,true,invalid,error) || error.empty() ||
        placed->Project().static_instances.front().mesh_collision) return 7;
    invalid=box;
    invalid.center[1]=std::numeric_limits<float>::infinity();
    if (placed->SetStaticInstanceCollision(id,true,invalid,error) || error.empty()) return 8;
    if (!placed->SetStaticInstanceCollision(id,true,box,error)) { std::cerr<<error; return 9; }
    if (placed->SetStaticInstanceCollision(id,true,box,error) || !error.empty() ||
        !placed->Undo(&error) || placed->Project().static_instances.front().mesh_collision ||
        !placed->Redo(&error) || placed->Project().static_instances.front().collision_box!=box) return 10;
    const auto boxed=placed->CreatePlayProject();
    if (boxed.geometry.positions!=solid.positions || boxed.geometry.triangles!=solid.triangles ||
        boxed.static_triangle_starts!=play.static_triangle_starts || boxed.geometry.color_ranges!=authored) return 11;
    const auto c=run("box",boxed.geometry,false);
    if (!(c>4.85F && c<5.15F) || !placed->Save(error)) { std::cerr<<error; return 12; }
    const auto path=(std::filesystem::path(argv[1])/"fate.project.json").u8string();
    placed.reset();
    auto reopened=NativeEditSession::Open(reinterpret_cast<const char*>(path.c_str()),error);
    if (!reopened || reopened->Project().static_instances.front().collision_box!=box ||
        reopened->Project().geometry.color_ranges!=authored ||
        run("box reopened",reopened->CreatePlayProject().geometry,false)!=c) return 13;

    if (!reopened->SetStaticInstanceCollision(id,true,fit,error)) return 16;
    const auto fitted=reopened->CreatePlayProject();
    const auto d=run("fitted box",fitted.geometry,false);
    if (!(d>3.60F && d<3.71F) || fitted.geometry.triangles!=solid.triangles ||
        !reopened->Undo(&error) || reopened->Project().static_instances.front().collision_box!=box ||
        reopened->Project().static_box_fits.at(0)!=fit) return 17;
    const auto transformed=BuildStaticCollisionBoxGeometry({{1.F,0.F,0.F},{.25F,.5F,.75F}},
        {10.F,1.F,3.F},90.F,2.F);
    if (!transformed || std::abs(transformed->positions.at(0)-8.5F)>.001F ||
        std::abs(transformed->positions.at(1))>.001F ||
        std::abs(transformed->positions.at(2)-1.5F)>.001F)
        return 14;
    return 0;
}
