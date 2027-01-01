#include "native_edit_session.h"
#include "native_verified_physical_scene.h"
#include "native_project_files.h"
#include <filesystem>
#include <algorithm>
#include <picosha2.h>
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
// Stale-byte mutation is permitted only for the exact previously exercised
// generated candidate under its owned disposable fixture, never an arbitrary
// real Project even if it has a similarly named sentinel.
std::string Digest(std::string_view bytes){return picosha2::hash256_hex_string(bytes.begin(),bytes.end());}
bool CanonicalSingle(const fs::path& file){
    return file.is_absolute()&&file==file.lexically_normal()&&fs::is_regular_file(fs::symlink_status(file))&&
        fs::canonical(file)==file&&fs::hard_link_count(file)==1;
}
constexpr std::string_view source_pin="78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6";
constexpr std::string_view candidate_pin="665f8349e1eb21465a72ff71ad8045eb96cd651bbe4f7cbbc954a15f11b99119";
constexpr std::string_view recipe_pin="793d58c88d251579081b24e7e5e4e7166a4a7b8e0ef1e0ccb27fbec48f36a027";
void GuardDraftEditDisposable(const fs::path& input,const fs::path& dest){
    const auto candidate=input.parent_path(),temporary=candidate.parent_path(),saved=temporary/"saved-v1";
    const auto original=saved/"cooked.project.json",recipe=candidate/"n129-selected-upper-front34.recipe.json";
    const auto sentinel=candidate/"draft-edit-disposable.txt";
    Need(candidate.filename()=="candidate"&&temporary.filename().string().starts_with("fate-native-bounded-draft-")&&
         temporary.parent_path()==fs::canonical(fs::temp_directory_path())&&fs::is_directory(fs::symlink_status(temporary))&&
         fs::is_directory(fs::symlink_status(candidate))&&fs::is_directory(fs::symlink_status(saved))&&
         fs::canonical(temporary)==temporary&&fs::canonical(candidate)==candidate&&fs::canonical(saved)==saved&&
         dest==temporary/"edited","exact dedicated disposable draft edit fixture root required");
    Need(input==candidate/"bounded.draft.project.json"&&CanonicalSingle(input)&&CanonicalSingle(original)&&
         CanonicalSingle(recipe)&&CanonicalSingle(sentinel)&&fs::file_size(original)==3230&&fs::file_size(recipe)==5391&&
         fs::file_size(input)<=1024U*1024U&&fs::file_size(sentinel)==std::string_view("Fate bounded draft edit disposable clone").size()&&
         Digest(ReadNativeSourceFile(input))==candidate_pin&&Digest(ReadNativeSourceFile(original))==source_pin&&
         Digest(ReadNativeSourceFile(recipe))==recipe_pin&&ReadNativeSourceFile(sentinel)=="Fate bounded draft edit disposable clone",
         "exact pinned generated candidate, original source, Recipe and disposable sentinel required");
}
void WriteDraftRecipe(const fs::path& file,std::string_view before,std::string_view after){
    Need(before.size()==5391&&after.size()==5391&&CanonicalSingle(file)&&fs::file_size(file)==5391&&
         ReadNativeSourceFile(file)==before,"Refuse writing changed or noncanonical disposable draft Recipe.");
    Write(file,after);
}
struct RestoreDraftRecipe{
    fs::path file;std::string before,changed;fs::file_time_type stamp;
    ~RestoreDraftRecipe(){try{WriteDraftRecipe(file,changed,before);fs::last_write_time(file,stamp);}catch(...){}}
};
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
        if(mode=="edit"||mode=="edit-negatives"||mode=="edit-refuse-open"){
            auto draft=NativeBoundedActorDraftSession::Open(source,error);
            if(mode=="edit-refuse-open"){Need(!draft&&argc==5&&error.find(argv[4])!=std::string::npos,error);return 0;}
            Need(bool(draft),error);
            const auto original_rows=draft->Rows();const auto original_templates=draft->Templates();const auto original_sha=draft->CandidateSha256();
            Need(draft->ProjectFile()==source&&original_templates.size()==original_rows.size()+1&&original_templates.front().id=="primary",
                "actual opened immutable unreviewed source inventory");
            const auto pending=fs::path(dest).concat(".fate-bounded-draft-pending");
            const auto make=[&](unsigned count,bool distinct){
                auto peers=Peers();peers.resize(count-1);
                std::vector<NativeBoundedActorDraftEditPeer> result;
                for(unsigned i=0;i<peers.size();++i){
                    auto p=peers[i];
                    // Actual edited route differs from the previously saved route.
                    if(i<2)p.goal[0]+=.2F;else p.goal[2]-=.2F;
                    // Reverse original order, rename actual IDs, explicitly
                    // choose a source template independent of new row ID.
                    const auto template_id=distinct?(i==0?std::string("alpha"):i==1?std::string("beta"):std::string("primary")):std::string("primary");
                    result.push_back({std::string("route-")+p.id,template_id,p.start,p.goal,p.support_sole_material});
                }
                if(result.size()>1)std::reverse(result.begin(),result.end());
                return result;
            };
            if(mode=="edit"){
                Need(argc==5,"edit count missing");const auto count=std::stoul(argv[4]);Need(count>=1&&count<=4,"invalid edit count");
                const auto rows=make(count,original_templates.size()>=3);
                auto next=draft->SaveAs(dest,rows,error);Need(bool(next),error);
                Need(next->RequiresExternalReview()&&next->source_draft_sha256==original_sha&&next->actor_ids.size()==count&&next->actor_ids.front()=="primary"&&
                    draft->Rows()==original_rows&&draft->Templates()==original_templates&&draft->CandidateSha256()==original_sha,
                    "draft edit mutated opened source or returned wrong identity");
                auto cold=NativeBoundedActorDraftSession::Open(next->project,error);Need(bool(cold),error);
                Need(cold->CandidateSha256()==next->candidate_sha256&&cold->DependencyCount()==next->dependency_count&&cold->Rows().size()==rows.size(),
                    "actual cold editable candidate inventory");
                for(unsigned i=0;i<rows.size();++i){
                    const auto& wanted=rows[i];const auto& row=cold->Rows()[i];const auto source_t=std::ranges::find(original_templates,wanted.template_id,&NativeBoundedActorDraftTemplate::id);
                    const auto new_t=std::ranges::find(cold->Templates(),row.template_id,&NativeBoundedActorDraftTemplate::id);
                    Need(source_t!=original_templates.end()&&new_t!=cold->Templates().end()&&row.id==wanted.id&&row.start==wanted.start&&row.goal==wanted.goal&&
                        row.support_sole_material==wanted.support_sole_material&&new_t->manifest==source_t->manifest&&new_t->manifest_sha256==source_t->manifest_sha256&&
                        new_t->runtime_sha256==source_t->runtime_sha256&&new_t->material_sha256==source_t->material_sha256&&new_t->motion_sha256==source_t->motion_sha256,
                        "actual cold source template and routed placement");
                }
                std::cout<<next->candidate_sha256<<' '<<next->source_draft_sha256<<' '<<next->dependency_count<<'\n';return 0;
            }
            GuardDraftEditDisposable(fs::u8path(argv[2]),dest);
            Need(original_sha==candidate_pin&&draft->DependencyCount()==45&&original_rows.size()==3,"actual opened exact disposable draft binding");
            const auto refuse=[&](const auto& rows,std::string_view expected){
                Need(!draft->SaveAs(dest,rows,error)&&error.find(expected)!=std::string::npos,error);
                Need(!Exists(dest)&&!Exists(pending)&&draft->Rows()==original_rows&&draft->Templates()==original_templates,"failed edit mutated source or output");
            };
            auto peers=make(4,false),q=peers;q.push_back(q.front());refuse(q,"at most three");
            q=peers;q[0].template_id="outside";refuse(q,"template ID");
            q=peers;q[0].id="primary";refuse(q,"actor ID");
            q=peers;q[0].id=q[1].id;refuse(q,"actor ID");
            q=peers;q[0].goal=q[0].start;refuse(q,"endpoints too close");
            q=peers;q[0].goal={9000.F,-.1F,9000.F};refuse(q,"Recast");
            q=peers;q[0].support_sole_material="different";refuse(q,"not an inspected surface");
            Need(!Exists(dest)&&!Exists(pending)&&fs::create_directory(dest),"occupied-negative path not fresh");Write(dest/"sentinel","keep");
            Need(!draft->SaveAs(dest,peers,error)&&error.find("destination already exists")!=std::string::npos&&ReadNativeSourceFile(dest/"sentinel")=="keep","occupied changed");
            Need(fs::remove(dest/"sentinel")&&fs::remove(dest),"occupied cleanup");
            Need(!Exists(dest)&&!Exists(pending)&&fs::create_directory(pending),"pending-negative path not fresh");Write(pending/"sentinel","keep");
            Need(!draft->SaveAs(dest,peers,error)&&error.find("staging directory occupied")!=std::string::npos&&ReadNativeSourceFile(pending/"sentinel")=="keep","pending changed");
            Need(fs::remove(pending/"sentinel")&&fs::remove(pending),"pending cleanup");
            const auto recipe=source.parent_path()/"n129-selected-upper-front34.recipe.json";
            GuardDraftEditDisposable(fs::u8path(argv[2]),dest);
            const auto raw=ReadNativeSourceFile(recipe);const auto stamp=fs::last_write_time(recipe);
            {
                auto changed=raw;const auto space=changed.find(' ');
                Need(space!=std::string::npos,"fixture requires whitespace");changed[space]='\t';
                RestoreDraftRecipe restore{recipe,raw,changed,stamp};WriteDraftRecipe(recipe,raw,changed);
                refuse(peers,"Opened draft dependency changed");
            }
            Need(ReadNativeSourceFile(recipe)==raw&&fs::last_write_time(recipe)==stamp,"exact deliberate stale challenge restored");
            GuardDraftEditDisposable(fs::u8path(argv[2]),dest);
            std::cout<<"Actual unreviewed reopen/edit negatives preserved source and output\n";return 0;
        }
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
