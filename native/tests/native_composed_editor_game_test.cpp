#include "editor_export.h"
#include "native_project_files.h"
#include <SDL3/SDL.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <ranges>
#include <algorithm>
#include <cmath>
#include <limits>

namespace fs=std::filesystem;
void Need(bool ok,std::string_view text){if(!ok)throw std::runtime_error(std::string(text));}
void Write(const fs::path& p,std::string_view b){std::ofstream f(p,std::ios::binary|std::ios::trunc);f.write(b.data(),static_cast<std::streamsize>(b.size()));f.close();Need(bool(f),"private stale control write");}
std::string Wait(EditorExport& job,std::string status){const auto end=SDL_GetTicks()+125000;while(job.Running()&&SDL_GetTicks()<end){SDL_Delay(5);job.Poll(status);}Need(!job.Running(),"editor export timed out");return status;}
// The legacy navigation pixel probe uses the merged scene XZ bounds. A
// prop outside these bounds silently changes its camera/gap sample, which
// is unrelated to authored Door passage. Keep a real raised collidable
// transformed prop in a corner of the existing floor, not in its path.
void CheckPropBounds(const NativeProject& p){
    Need(p.static_triangle_starts.size()==1&&p.static_triangle_starts[0]>0&&
        p.static_triangle_starts[0]<p.geometry.triangles.size(),"actual transformed prop index partition missing");
    auto bounds=[&](std::size_t first,std::size_t last){
        std::array<float,6> b{INFINITY,INFINITY,INFINITY,-INFINITY,-INFINITY,-INFINITY};
        for(auto i=first;i<last;++i){const auto v=p.geometry.triangles[i];
            Need(v>=0&&std::size_t(v)<p.geometry.positions.size()/3,"actual geometry index outside vertex stream");
            for(unsigned axis=0;axis<3;++axis){const auto x=p.geometry.positions[std::size_t(v)*3+axis];
                Need(std::isfinite(x),"actual transformed geometry not finite");b[axis]=std::min(b[axis],x);b[axis+3]=std::max(b[axis+3],x);}}
        return b;
    };
    const auto split=p.static_triangle_starts[0];
    const auto base=bounds(0,split),actual=bounds(split,p.geometry.triangles.size());
    auto exact=[](const auto& a,const auto& b){for(unsigned i=0;i<6;++i)if(std::abs(a[i]-b[i])>1e-4F)return false;return true;};
    Need(exact(base,std::array{0.F,0.F,0.F,9.F,0.F,9.F})&&
        exact(actual,std::array{.25F,.15F,7.4F,1.6F,.15F,8.75F}),"actual environment/prop bounds differ from intended navigation probe-safe placement");
    Need(actual[0]>=base[0]&&actual[3]<=base[3]&&actual[2]>=base[2]&&actual[5]<=base[5]&&
         actual[3]<1.7F&&actual[2]>7.3F&&5.25F-actual[3]>3.F,
         "actual prop expands original XZ camera bounds or overlaps player passage/canonical floor samples");
    std::cout<<"CompositionPropBounds";for(float v:base)std::cout<<','<<v;for(float v:actual)std::cout<<','<<v;std::cout<<'\n';
}
void Check(const NativeProject& p,const std::string& prop,const std::string& primary,const std::string& peer){
    Need(p.character&&p.character_binds_player&&p.character_runtime_sha256==primary&&p.additional_actors.size()==1,"cold primary and distinct scene NPC binding");
    const auto& a=p.additional_actors.front();Need(a.id=="composition_npc"&&a.binding.character&&!a.binding.character_binds_player&&a.binding.character_runtime_sha256==peer&&a.binding.character_position==std::array{2.F,0.F,.8F}&&a.yaw_degrees==45.F&&!a.binding.character_route_goal,"cold authored static NPC identity/transform");
    Need(p.static_instances.size()==1,"cold static instance inventory");const auto& s=p.static_instances.front();
    Need(s.id==prop&&s.position==std::array{.25F,.15F,8.75F}&&s.yaw_degrees==90.F&&s.uniform_scale==.15F&&s.mesh_collision,"cold ordinary transformed colliding scene prop");CheckPropBounds(p);
    Need(p.bricks.size()==3&&p.bricks[1].door_instance_id=="side_door"&&p.bricks[2].trigger_zone&&p.bricks[2].trigger_zone->instance_id=="zone_ui"&&p.bricks[2].trigger_zone->enter_door=="side_door"&&p.bricks[2].trigger_zone->leave_door=="side_door","cold trigger actions and Door instance IDs");
}
int main(int argc,char** argv){try{
    Need(argc==9,"PROJECT ROOT NEW_BUNDLE PRIMARY_MANIFEST PEER_MANIFEST PRIMARY_SHA PEER_SHA MODE");const fs::path project=fs::canonical(argv[1]),root=fs::canonical(argv[2]),out=fs::absolute(argv[3]);const std::string mode=argv[8];Need(mode=="author-only"||mode=="public"||mode=="owner-only","unsupported composition mode");
    std::string e;auto edit=NativeEditSession::Open(argv[1],e);Need(edit&&edit->Project().bricks.size()==2&&!edit->Project().character&&edit->Project().static_instances.empty(),"existing native navigation fixture with seeded second Door");const auto recipe=project.parent_path()/"navigation.recipe.json";
    auto next=edit->BindFirstCharacter(fs::u8path(argv[4]),{2.F,0.F,.8F},e);Need(bool(next),e);edit=std::move(next);
    next=edit->AssignCharacterToPlayer(e);Need(bool(next),e);edit=std::move(next);
    NativeEditSession::SceneCharacterAsset asset{fs::u8path(argv[5]),std::nullopt,std::nullopt};
    next=edit->BindAdditionalSceneCharacter("composition_npc",asset,{2.F,0.F,.8F},45.F,e);Need(bool(next),e);edit=std::move(next);
    next=edit->InstallTriggerZoneBrick(e);Need(bool(next),e);edit=std::move(next);
    Need(edit->PlaceStaticInstance("props/navigation.asset.json",{.5F,.15F,8.5F},e),e);Need(edit->Project().static_instances.size()==1,"actual placed prop");const auto prop=edit->Project().static_instances.front().id;
    Need(edit->TransformStaticInstance(prop,{.25F,.15F,8.75F},90.F,.15F,e)&&edit->SetStaticInstanceMeshCollision(prop,false,e)&&edit->SetStaticInstanceMeshCollision(prop,true,e),e);
    Need(edit->SelectStep(1)&&edit->SetSelectedDoorInstanceId("side_door",e),e);
    NativeTriggerZone zone{"zone_ui",{.5F,1.F,.45F},true};zone.enter_door=zone.leave_door="side_door";Need(edit->AddTriggerZone(zone,{5.25F,.5F,1.35F},e),e);
    const auto saved_before=ReadNativeSourceFile(recipe);const auto before_project=ReadNativeSourceFile(project);EditorExport rejected;
    Need(edit->IsDirty()&&!rejected.Start(*edit,root,out,e)&&!fs::exists(out)&&ReadNativeSourceFile(recipe)==saved_before&&ReadNativeSourceFile(project)==before_project,"dirty composition export must refuse without writes");
    Need(edit->Undo(&e)&&edit->Project().bricks.size()==2&&edit->Redo(&e)&&edit->Project().bricks.size()==3,"trigger action draft undo/redo");
    Need(edit->Save(e)&&!edit->IsDirty(),e);auto cold=NativeEditSession::Open(argv[1],e);Need(bool(cold),e);Check(cold->Project(),prop,argv[6],argv[7]);
    const auto recipe_bytes=ReadNativeSourceFile(recipe),project_bytes=ReadNativeSourceFile(project);
    Need(ReadNativeSourceFile(recipe)!=saved_before,"composed save changes recipe");
    std::cout<<"CompositionSaved,"<<prop<<",composition_npc,zone_ui,side_door,static-npc\n";
    if(mode=="author-only")return 0;
    // A stale authentic saved session must not export after an external byte change.
    if(mode=="public"){Write(recipe,recipe_bytes+" \n");EditorExport stale;const auto stale_out=fs::path(out.string()+"-stale");
    const bool started=stale.Start(*cold,root,stale_out,e);if(started)e=Wait(stale,std::move(e));
    Need(e.find("Recipe changed on disk")!=std::string::npos&&!fs::exists(stale_out)&&ReadNativeSourceFile(recipe)==recipe_bytes+" \n","stale composition export must refuse exact bytes");Write(recipe,recipe_bytes);}
    auto loaded=NativeEditSession::Open(argv[1],e);Need(bool(loaded),e);Check(loaded->Project(),prop,argv[6],argv[7]);
    EditorExport job;Need(job.Start(*loaded,root,out,e),e);const auto status=Wait(job,std::move(e));
    if(mode=="owner-only")Need(status.find("disallows redistribution")!=std::string::npos&&!fs::exists(out),status);
    else Need(status=="Verified standalone bundle exported."&&fs::is_directory(out),status);
    Need(ReadNativeSourceFile(recipe)==recipe_bytes&&ReadNativeSourceFile(project)==project_bytes,"export modified saved descriptors");
    std::cout<<"CompositionExport,"<<mode<<','<<status<<'\n';return 0;
}catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}}
