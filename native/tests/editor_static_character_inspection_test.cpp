#include "editor_static_character_inspection.h"

#include <iostream>
#include <stdexcept>

namespace {
void Need(bool ok,std::string_view message){if(!ok)throw std::runtime_error(std::string(message));}
}
int main(int argc,char** argv)
{
    try{
        Need(argc==5,"PROJECT GLB SHA SYMLINK");
        std::string error;
        auto edit=NativeEditSession::Open(argv[1],error);Need(bool(edit),error);
        Need(edit->HasSource()&&!edit->IsDirty()&&!edit->Project().character&&edit->Project().additional_actors.empty(),
            "Actual ordinary clean character-free fixture.");
        const auto project=edit->ProjectFile();
        const auto recipe=edit->Project().recipe_sha256,scene=edit->Project().scene_runtime_sha256;
        const auto selected=edit->SelectedStep();
        const auto source=std::filesystem::u8path(argv[2]),link=std::filesystem::u8path(argv[4]);
        const auto input=fate::static_character_inspection::Read(source);
        const std::array<std::string,3> names{"SkinSource","LeftPigment","RightPigment"};
        using Inspection=EditorStaticCharacterInspection;
        Inspection controller;
        std::unique_ptr<SceneRenderer> no_renderer;
        const auto request=[&](std::string_view sha=std::string_view{},bool busy=false){
            return controller.Request(*edit,busy,source,sha.empty()?std::string_view(argv[3]):sha,names,{0,0,0},.65F,"+z",error);
        };
        Need(!request({},true)&&controller.State()==Inspection::Phase::Idle,"Busy ordinary workspace refused.");
        Need(!request(std::string(64,'0'))&&controller.State()==Inspection::Phase::Idle,"Wrong direct content digest refused.");
        Need(!controller.Request(*edit,false,source,argv[3],{names[0],names[1],names[1]},{0,0,0},.65F,"+z",error),
            "Duplicate role refused.");
        Need(!controller.Request(*edit,false,link,argv[3],names,{0,0,0},.65F,"+z",error),"Symlink refused.");
        Need(!controller.Request(*edit,false,source,argv[3],names,{5,0,0},.65F,"+z",error),"Invalid metric pivot refused.");
        Need(!controller.Request(*edit,false,source,argv[3],names,{0,0,0},.15F,"+z",error),"Clipped metric frame refused.");
        Need(!controller.Request(*edit,false,source,argv[3],names,{0,0,0},.65F,"+x",error),"Unsupported front refused.");
        Need(edit->SetSceneWind(std::array<float,3>{1.F,0.F,0.F})&&edit->IsDirty(),"Actual ordinary in-memory edit.");
        Need(!request()&&controller.State()==Inspection::Phase::Idle,"Dirty ordinary workspace refused.");
        Need(edit->Undo(&error)&&!edit->IsDirty(),"Actual ordinary Undo unchanged saved state.");
        const auto revision=edit->GeometryRevision();
        Need(request()&&controller.State()==Inspection::Phase::PendingEnter&&controller.Asset()&&controller.Framing(),
            "Actual decoded immutable static source pending; no renderer.");
        Need(controller.Asset()->SourceSha256()==argv[3]&&controller.Asset()->Surfaces().size()==3&&
            controller.Framing()->radius==.65F&&controller.Framing()->front==1.F,"Exact source roles/metric frame retained.");
        Need(!request()&&controller.State()==Inspection::Phase::PendingEnter,"Busy controller cannot replace pending source.");
        Need(!controller.Submit(640,480,0,1,error),"No static frame before actual renderer entry.");
        Need(!controller.Restore(*edit,no_renderer,{},error)&&controller.State()==Inspection::Phase::PendingEnter,
            "Restore cannot act before entry.");
        controller.RequestReturn();
        Need(!controller.Busy()&&!controller.Asset()&&!controller.Framing(),"Pending cancellation retains ordinary workspace.");
        Need(request(),"Second actual typed source request.");
        Need(!controller.Enter(*edit,false,no_renderer,error)&&!controller.Busy()&&!controller.Asset(),
            "Missing real ordinary renderer refuses entry without creating static renderer.");
        Need(!controller.Enter(*edit,false,no_renderer,error)&&!controller.Busy(),"No implicit renderer entry.");
        Need(edit->ProjectFile()==project&&edit->Project().recipe_sha256==recipe&&edit->Project().scene_runtime_sha256==scene&&
            edit->SelectedStep()==selected&&!edit->IsDirty()&&edit->GeometryRevision()==revision,
            "Ordinary Project/selection untouched apart from explicit test Edit/Undo.");
        Need(edit->Redo(&error)&&edit->IsDirty()&&edit->Undo(&error)&&!edit->IsDirty(),
            "Prior actual ordinary history preserved.");
        Need(fate::static_character_inspection::Read(source)==input,"Original static bytes unchanged.");
        std::cout<<"Actual typed static source and pending/cancel/invalid lifecycle guards; no GPU or OS window execution.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
