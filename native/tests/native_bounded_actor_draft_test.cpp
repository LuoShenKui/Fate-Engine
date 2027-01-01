#include "native_edit_session.h"
#include "native_verified_physical_scene.h"
#include "native_project_files.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs=std::filesystem;
namespace {
void Need(bool ok,std::string error){if(!ok)throw std::runtime_error(error);}
bool Exists(const fs::path& p){return fs::exists(fs::symlink_status(p));}
void Write(const fs::path& p,std::string_view bytes){
    std::ofstream f(p,std::ios::binary|std::ios::trunc);f.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));f.close();Need(bool(f),"fixture write");
}
std::vector<NativeBoundedActorDraftPeer> Peers(){
    return {{"beta",{-8,-.1F,-1.4F},{-10.8F,-.1F,-1.4F},"Fate_BaseBody_Neutral"},
        {"alpha",{-4,-.1F,1.4F},{-6.8F,-.1F,1.4F},"Fate_BaseBody_Neutral"},
        {"gamma",{7,-.1F,-1.4F},{7,-.1F,1.2F},"Fate_BaseBody_Neutral"}};
}
}
int main(int argc,char** argv){
    try{
        Need(argc==4||argc==5,"draft test mode/source/destination or reviewer digest");
        std::string error;const std::string mode=argv[1];
        const fs::path source=fs::canonical(fs::u8path(argv[2]));
        if(mode=="review"){
            Need(argc==5,"review count missing");
            auto owner=OpenReviewedBoundedPhysicalSceneV2(argv[2],argv[3],error);Need(bool(owner),error);
            Need(owner->Profile()==NativeVerifiedPhysicalScene::OwnerProfile::BoundedCpu&&
                owner->ActorRoster().size()==std::stoul(argv[4])&&!owner->RenderAdmissionAllowed(),"reviewed bounded owner inventory");
            Need(!OpenReviewedPhysicalSceneV2(argv[2],argv[3],error),"legacy trio opener admitted draft");
            Need(!LoadNativeProject(argv[2],error),"legacy V1 loader admitted draft");
            Need(!OpenReviewedBoundedPhysicalSceneV2(argv[2],std::string(64,'0'),error),"wrong review digest admitted");
            std::cout<<owner->AuditReceipt()<<'\n';return 0;
        }
        const fs::path dest=fs::absolute(fs::u8path(argv[3]));
        auto edit=NativeEditSession::Open(argv[2],error);Need(bool(edit),error);
        auto p=Peers();
        if(mode=="create"){
            Need(argc==5,"count missing");const auto count=std::stoul(argv[4]);Need(count>=1&&count<=4,"invalid actor count");p.resize(count-1);
            auto result=edit->CreateBoundedActorProjectDraft(dest,p,error);Need(bool(result),error);
            Need(result->RequiresExternalReview()&&result->project==dest/"bounded.draft.project.json"&&
                result->actor_ids.size()==p.size()+1&&result->actor_ids.front()=="primary"&&
                !edit->IsDirty()&&edit->ProjectFile()==source&&!edit->Project().additional_actors.size(),"draft altered source/returned wrong identity");
            for(std::size_t i=0;i<p.size();++i)Need(result->actor_ids[i+1]==p[i].id,"draft identity order");
            std::cout<<result->candidate_sha256<<' '<<result->source_v1_sha256<<' '<<result->dependency_count<<'\n';return 0;
        }
        const auto pending=fs::path(dest).concat(".fate-bounded-draft-pending");
        const auto refuse=[&](const auto& peers,std::string_view reason){
            Need(!edit->CreateBoundedActorProjectDraft(dest,peers,error)&&error.find(reason)!=std::string::npos,error);
            Need(!Exists(dest)&&!Exists(pending),"failed draft left output");
        };
        if(mode=="unsupported"){refuse(p,"unsupported member");return 0;}
        if(mode=="duplicate-json"){refuse(p,"duplicate JSON member");return 0;}
        Need(mode=="negatives","unrecognized mode");
        // Real dirty Recipe mutation then Undo, not an arbitrary boolean.
        Need(edit->SetSceneWind(std::array{.5F,0.F,0.F})&&edit->IsDirty(),"dirty precondition");
        refuse(p,"Save and reopen");Need(edit->Undo(&error)&&!edit->IsDirty(),"undo precondition");
        Need(edit->PreviewFidelity(1),"preview precondition");refuse(p,"Save and reopen");
        Need(edit->PreviewFidelity(0),"restore saved Fidelity");
        Need(!Exists(dest)&&!Exists(pending)&&fs::create_directory(dest),"occupied-negative path not fresh");Write(dest/"sentinel","keep");
        Need(!edit->CreateBoundedActorProjectDraft(dest,p,error)&&error.find("destination already exists")!=std::string::npos&&
            ReadNativeSourceFile(dest/"sentinel")=="keep","occupied changed");Need(fs::remove(dest/"sentinel")&&fs::remove(dest),"occupied-negative cleanup");
        Need(!Exists(dest)&&!Exists(pending)&&fs::create_directory(pending),"pending-negative path not fresh");Write(pending/"sentinel","keep");
        Need(!edit->CreateBoundedActorProjectDraft(dest,p,error)&&error.find("staging directory occupied")!=std::string::npos&&
            ReadNativeSourceFile(pending/"sentinel")=="keep","foreign pending changed");Need(fs::remove(pending/"sentinel")&&fs::remove(pending),"pending-negative cleanup");
        auto q=p;q.emplace_back(q.front());refuse(q,"at most three");
        q=p;q[0].id="primary";refuse(q,"actor ID");
        q=p;q[0].id=q[1].id;refuse(q,"actor ID");
        q=p;q[0].id="Bad ID";refuse(q,"actor ID");
        q=p;q[0].goal=q[0].start;refuse(q,"endpoints too close");
        q=p;q[0].start=q[1].start;refuse(q,"starts/goals");
        q=p;q[0].goal={9000.F,-.1F,9000.F};refuse(q,"Recast");
        q=p;q[0].support_sole_material="not-an-authored-sole";refuse(q,"heel/toe surface markers");
        // Only this disposable input clone is mutated; existing opened seal stays old.
        const auto recipe=source.parent_path()/"n129-selected-upper-front34.recipe.json";
        const auto raw=ReadNativeSourceFile(recipe);auto changed=raw;const auto space=changed.find(' ');
        Need(space!=std::string::npos,"fixture requires whitespace");changed[space]='\t';Write(recipe,changed);
        refuse(p,"Opened dependency changed");Write(recipe,raw);
        std::cout<<"Actual bounded draft negatives preserved source and destination\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
