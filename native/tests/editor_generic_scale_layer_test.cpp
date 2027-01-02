#include "editor_generic_scale_layer.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string_view>
void Need(bool b,std::string_view message){if(!b)throw std::runtime_error(std::string(message));}
int main(int argc,char** argv){
    try{
        Need(argc==5||argc==6,"MODE PROJECT REVIEWED_SHA LAYER [LAYER_SHA]");
        const auto mode=std::string_view(argv[1]);std::string error;
        auto owner=OpenReviewedGenericCreatorV2(argv[2],argv[3],error);Need(bool(owner),error);
        auto c=EditorGenericScaleLayer::Open(std::filesystem::u8path(argv[2]),argv[3],*owner,error);Need(bool(c),error);
        const auto target=std::filesystem::u8path(argv[4]);
        Need(!c->Dirty()&&!c->CanSave()&&!c->CanUndo(),"Fresh controller is clean and not publishable.");
        if(mode=="cold"){
            Need(argc==6&&c->OpenSaved(target,argv[5],error),error);
            Need(!c->Dirty()&&c->CurrentValidated()&&c->LastValid()->changed_frames==1,"Cold exact local controller state.");
            Need(c->Input().group=="wing-a"&&c->Input().keys[2]==EditorGenericScaleLayer::Scale{1.1F,.9F,1.05F},"Cold exact edited key and semantic group.");
            std::cout<<argv[5]<<'\n';return 0;
        }
        Need(mode=="create"&&argc==5,"Exact controller fixture mode.");
        Need(std::ranges::find(c->EligibleGroups(),"wing-a")!=c->EligibleGroups().end(),"Actual inspected WingA eligible.");
        Need(!c->SetGroup("foreign",error)&&!c->SetKey(0,{1,.9F,1},error),"Wrong group/locked endpoint refused.");
        Need(c->SetGroup("wing-a",error)&&c->Validate(error)&&c->LastValid()->changed_frames==0,"Initial exact neutral layer.");
        const auto neutral=c->Input();
        Need(c->SetKey(2,{.74F,1,1},error)&&!c->Validate(error)&&!c->CanSave()&&!c->CanUndo()&&
             c->LastValid()->changed_frames==0&&!c->SaveAs(target,error)&&!std::filesystem::exists(target),"Invalid pending input cannot replace prior valid or publish.");
        Need(c->DiscardUnvalidated()&&c->Input()==neutral&&c->CurrentValidated(),"Discard invalid pending edit.");
        Need(c->SetKey(2,{1.1F,.9F,1.05F},error)&&c->Validate(error)&&c->CanUndo()&&c->CanSave(),"Valid actual isolated key.");
        const auto edited=c->Input();
        Need(c->Undo(error)&&c->Input()==neutral&&!c->CanSave()&&c->CanRedo(),"Local Undo exact neutral.");
        Need(c->Redo(error)&&c->Input()==edited&&c->CanSave(),"Local Redo exact edited key.");
        auto digest=c->SaveAs(target,error);Need(bool(digest),error);
        Need(!c->Dirty()&&!c->SaveAs(target,error),"Saved clean; occupied target refused.");
        Need(c->SetKey(1,{1.02F,1,1},error)&&c->Dirty()&&!c->OpenSaved(target,*digest,error),"Dirty input cannot silently open another layer.");
        Need(c->DiscardToSaved(error)&&c->Input()==edited&&!c->Dirty(),"Explicit discard to exact saved values.");
        Need(!c->OpenSaved(target,std::string(64,'0'),error)&&c->Input()==edited,"Wrong local layer digest preserves controller.");
        Need(c->OpenSaved(target,*digest,error)&&!c->Dirty()&&!c->CanUndo(),"Cold layer rederived and local history reset by explicit open.");
        std::cout<<*digest<<'\n';return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
