#include "native_edit_session.h"
#include "editor_saved_project_fork.h"
#include "native_project_files.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>

namespace fs=std::filesystem;
namespace {
void Need(bool ok,const std::string& e){if(!ok)throw std::runtime_error(e);}
void Write(const fs::path& p,std::string_view data){
    std::ofstream o(p,std::ios::binary|std::ios::trunc);
    o.write(data.data(),static_cast<std::streamsize>(data.size()));o.close();
    Need(bool(o),"Could not modify the isolated fixture dependency.");
}
struct Restore {
    fs::path file;std::string bytes;
    ~Restore(){try{Write(file,bytes);}catch(...){}}
};
}
int main(int argc,char** argv)
{
    try{
        Need(argc>=3&&argc<=5,"Expected isolated original Project and review/refuse mode.");
        const auto path=fs::absolute(fs::u8path(argv[1]));const auto encoded=path.u8string();
        const auto source=ReadNativeSourceFile(path);std::string error;
        auto edit=NativeEditSession::Open(reinterpret_cast<const char*>(encoded.c_str()),error);
        Need(bool(edit),"Actual ordinary editor Open: "+error);
        const std::string mode=argv[2];
        if(mode=="refuse"){
            Need(argc==4||argc==5,"Expected refusal reason and optional reviewed token.");
            const auto bad=edit->ReviewSavedHairCatalogClosure(error,argc==5?argv[4]:"");
            Need(!bad&&error.find(argv[3])!=std::string::npos,"Expected specific catalog refusal: "+error);
            Need(ReadNativeSourceFile(path)==source&&!edit->IsDirty(),"Refusal changed opened source.");
            return 0;
        }
        if(mode=="fork-refuse"){
            Need(argc==5,"Expected fresh sibling path and unsupported catalog reason.");
            NativeEditSession::SavedHairCatalogReview invalid;
            invalid.review_sha256=std::string(64,'0');
            const auto destination=fs::absolute(fs::u8path(argv[3]));
            Need(!edit->ForkSavedProjectRevisionWithReviewedHairCatalog(destination,invalid,error)&&
                 error.find(argv[4])!=std::string::npos&&!fs::exists(destination)&&
                 !fs::exists(fs::path(destination).concat(".fate-fork-pending")),
                 "Unsupported catalog fork did not refuse: "+error);
            return 0;
        }
        if(mode=="fork"){
            Need(argc==5,"Expected reviewed fork destination and exact prior review token.");
            const auto dest=fs::absolute(fs::u8path(argv[3]));
            const auto pending=fs::path(dest).concat(".fate-fork-pending");
            // The same action helper as the File modal; no inferred catalog
            // inclusion or replacement of the active editor.
            Need(!ReviewSavedHairCatalogForFork(*edit,false,false,error)&&error.find("Explicitly select")!=std::string::npos,
                 "Hair review without explicit inclusion did not refuse.");
            Need(!ReviewSavedHairCatalogForFork(*edit,true,true,error)&&error.find("active editor operation")!=std::string::npos,
                 "Busy editor hair review did not refuse.");
            const auto reviewed=ReviewSavedHairCatalogForFork(*edit,true,false,error);
            Need(reviewed&&reviewed->review_sha256==argv[4],"Actual exact prior catalog review required: "+error);
            Need(!PrepareSavedProjectFork(*edit,dest,true,false,error)&&error.find("editor-only asset catalog")!=std::string::npos&&
                 !fs::exists(dest)&&!fs::exists(pending),"Default editor bound-only action included a hair catalog.");
            Need(!PrepareSavedProjectForkWithReviewedHairCatalog(*edit,dest,false,true,false,&*reviewed,error)&&
                 error.find("Explicitly select")!=std::string::npos&&!fs::exists(dest),"Unselected optional hair scope was inferred.");
            Need(!PrepareSavedProjectForkWithReviewedHairCatalog(*edit,dest,true,false,false,&*reviewed,error)&&
                 error.find("acknowledge")!=std::string::npos&&!fs::exists(dest),"Optional hair acknowledgement was bypassed.");
            Need(!PrepareSavedProjectForkWithReviewedHairCatalog(*edit,dest,true,true,false,nullptr,error)&&
                 error.find("Review the actual complete")!=std::string::npos&&!fs::exists(dest),"Missing typed catalog review was bypassed.");
            const auto controls=edit->CharacterIdentityControls(error);
            Need(bool(controls),"Actual source identity required.");
            const auto refuse=[&](const NativeEditSession::SavedHairCatalogReview& r,std::string_view reason){
                error.clear();
                Need(!edit->ForkSavedProjectRevisionWithReviewedHairCatalog(dest,r,error)&&
                     !error.empty()&&(reason.empty()||error.find(reason)!=std::string::npos)&&
                     !fs::exists(dest)&&!fs::exists(pending),"Incorrect reviewed fork refusal: "+error);
            };
            auto altered=*reviewed;altered.review_sha256=std::string(64,'0');
            Need(!PrepareSavedProjectForkWithReviewedHairCatalog(*edit,dest,true,true,false,&altered,error)&&
                 error.find("Hair catalog review closure changed")!=std::string::npos&&
                 !fs::exists(dest)&&!fs::exists(pending),"Editor optional hair fork accepted stale review token.");
            // Keep the remaining direct API negatives and test typed action
            // through the same real source-hidden success path below.
            altered=*reviewed;altered.dependencies.pop_back();
            refuse(altered,"Complete typed reviewed hair catalog closure differs");
            fs::create_directory(dest);Write(dest/"sentinel","keep");
            Need(!edit->ForkSavedProjectRevisionWithReviewedHairCatalog(dest,*reviewed,error)&&
                 error.find("destination already exists")!=std::string::npos&&
                 ReadNativeSourceFile(dest/"sentinel")=="keep","Occupied destination was not preserved.");
            fs::remove(dest/"sentinel");fs::remove(dest);
            fs::create_directory(pending);Write(pending/"sentinel","keep");
            Need(!edit->ForkSavedProjectRevisionWithReviewedHairCatalog(dest,*reviewed,error)&&
                 error.find("staging directory occupied")!=std::string::npos&&
                 ReadNativeSourceFile(pending/"sentinel")=="keep"&&!fs::exists(dest),"Foreign staging was not preserved.");
            fs::remove(pending/"sentinel");fs::remove(pending);
            Need(edit->SetSceneWind(std::array{.5F,0.F,0.F})&&edit->IsDirty(),"Dirty source fixture missing.");
            refuse(*reviewed,"Reopen a saved local Project");
            Need(edit->Undo(&error)&&!edit->IsDirty(),"Could not restore source Recipe draft.");
            const auto inactive=path.parent_path()/"families/standard/classic/pixie";
            {
                const auto f=inactive/"character.glb";Restore restore{f,ReadNativeSourceFile(f)};
                fs::remove(f);refuse(*reviewed,"");
            }
            {
                const auto f=inactive/"material.json";Restore restore{f,ReadNativeSourceFile(f)};
                Write(f,restore.bytes+"\n");refuse(*reviewed,"Identity profile changed on disk");
            }
            {
                const auto f=inactive/"character.asset.json";Restore restore{f,ReadNativeSourceFile(f)};
                Write(f,restore.bytes+"\n ");refuse(*reviewed,"Hair catalog review closure changed");
            }
            const auto fork=PrepareSavedProjectForkWithReviewedHairCatalog(*edit,dest,true,true,false,&*reviewed,error);
            Need(fork&&fork->ProjectFile()==dest/path.filename()&&!fork->IsDirty()&&
                 fork->CharacterIdentityControls(error)==controls&&
                 fork->Project().character_runtime_sha256==edit->Project().character_runtime_sha256&&
                 edit->CharacterIdentityControls(error)==controls&&!edit->IsDirty()&&ReadNativeSourceFile(path)==source,
                 "Actual reviewed hair catalog fork failed: "+error);
            std::cout<<"Actual explicit reviewed hair catalog fork created; inactive deps verified, source unchanged.\n";
            return 0;
        }
        if(mode=="select"){
            Need(argc==4,"Expected independently relocated reviewed fork and prior token.");
            const auto retained=edit->ReviewSavedHairCatalogClosure(error,argv[3]);
            Need(bool(retained),"Relocated fork exact catalog closure review failed: "+error);
            const auto values=[&](const NativeEditSession& session){
                const auto controls=session.CharacterIdentityControls(error);
                Need(bool(controls),"Missing actual original identity controls.");
                std::map<std::string,float> result;
                for(const auto& c:*controls)Need(result.emplace(c.target,c.weight).second,"Duplicate identity control name.");
                return result;
            };
            const auto weights=values(*edit);
            Need(!weights.empty()&&std::ranges::any_of(weights,[](const auto& x){return x.second!=0.F;}),
                 "Expected genuine committed original identity weights.");
            const auto scene=edit->Project().scene_runtime_sha256,recipe=edit->Project().recipe_sha256;
            for(const auto* id:{"pixie","ponytail","bob"}){
                auto next=edit->ConfigureCharacterHairModule(id,error);
                Need(next&&values(*next)==weights,"Actual catalog selection lost identity weights: "+error);
                auto cold=NativeEditSession::Open(reinterpret_cast<const char*>(encoded.c_str()),error);
                Need(cold&&values(*cold)==weights&&cold->Project().scene_runtime_sha256==scene&&
                     cold->Project().recipe_sha256==recipe&&cold->Project().character_runtime_sha256==next->Project().character_runtime_sha256,
                     "Independent selected fork cold reopen failed: "+error);
                const auto options=cold->CharacterHairModules(error);
                const auto member=std::ranges::find_if(retained->members,[&](const auto& v){return v.id==id;});
                Need(options&&member!=retained->members.end()&&
                     std::ranges::count_if(*options,[&](const auto& v){return v.active&&v.id==id;})==1&&
                     cold->Project().character_runtime_sha256==member->asset_sha256&&
                     cold->Project().character_material_sha256==member->material_sha256,
                     "Selected fork member changed from reviewed exact asset.");
                std::cout<<"Fork selected exact original hair member "<<id<<"; committed identity names/weights and scene/Recipe unchanged.\n";
                edit=std::move(cold);
            }
            Need(edit->SetSceneWind(std::array{.5F,0.F,0.F})&&edit->Save(error),"Independent fork Recipe save failed: "+error);
            const auto cold=NativeEditSession::Open(reinterpret_cast<const char*>(encoded.c_str()),error);
            Need(cold&&values(*cold)==weights&&cold->Project().scene_wind_acceleration==
                 std::optional<std::array<float,3>>{std::array{.5F,0.F,0.F}}&&cold->Project().scene_runtime_sha256==scene,
                 "Independent fork Save/cold reopen failed: "+error);
            return 0;
        }
        Need(mode=="review"&&argc==3,"Unknown review command.");
        // Existing bound-only fork must still refuse even valid editor catalogs.
        const auto excluded=path.parent_path().parent_path()/"not-a-bound-fork";
        Need(!edit->ForkSavedProjectRevision(excluded,error)&&error.find("editor-only asset catalog")!=std::string::npos&&
             !fs::exists(excluded),"Bound-only fork unexpectedly admitted catalog.");
        const auto receipt=edit->ReviewSavedHairCatalogClosure(error);
        Need(bool(receipt),"Actual direct hair catalog review: "+error);
        Need(receipt->members.size()==3&&std::ranges::count_if(receipt->members,[](const auto& m){return m.active&&m.id=="bob";})==1,
             "Expected all three actual historical variants and exact active bob.");
        for(const auto* id:{"bob","pixie","ponytail"}){
            Need(std::ranges::count_if(receipt->members,[&](const auto& m){return m.id==id;})==1,"Missing actual original hair variant.");
            const std::string prefix=std::string("families/standard/classic/")+id+"/";
            for(const auto* file:{"character.asset.json","character.glb","material.json","face-79c27acb235c93877d2375a86842c9299ec69f718c59a9fb80c81ad1c7cb9481.png"}){
                Need(std::ranges::any_of(receipt->dependencies,[&](const auto& d){return d.relative_path==prefix+file;}),"Missing actual variant closure file.");
            }
        }
        const auto prior_identity=edit->CharacterIdentityControls(error);
        Need(prior_identity&&!prior_identity->empty()&&std::ranges::any_of(*prior_identity,[](const auto& c){return c.weight!=0.F;}),
             "Expected actual committed original identity values.");
        const auto again=edit->ReviewSavedHairCatalogClosure(error,receipt->review_sha256);
        Need(again&&*again==*receipt&&edit->CharacterIdentityControls(error)==prior_identity&&!edit->IsDirty()&&
             ReadNativeSourceFile(path)==source,"Repeated review changed source or receipt.");
        // Benign active manifest whitespace does not break ordinary runtime
        // signatures, but the opened exact active dependency seal must refuse.
        {
            const auto manifest=path.parent_path()/"families/standard/classic/bob/character.asset.json";
            Restore restore{manifest,ReadNativeSourceFile(manifest)};Write(manifest,restore.bytes+"\n ");
            auto changed=NativeEditSession::Open(reinterpret_cast<const char*>(encoded.c_str()),error);
            Need(bool(changed),"Changed fixture must remain a valid ordinary Project.");
            Need(!edit->ReviewSavedHairCatalogClosure(error)&&error.find("opened dependency closure changed")!=std::string::npos,
                 "Stale active manifest did not refuse the opened review.");
        }
        Need(edit->ReviewSavedHairCatalogClosure(error,receipt->review_sha256)==receipt,"Restored fixture review mismatch.");
        std::cout<<"HairReviewToken,"<<receipt->review_sha256<<"\n";
        for(const auto& d:receipt->dependencies)
            std::cout<<"HairReviewDependency,"<<d.relative_path<<','<<d.sha256<<','<<d.bytes<<"\n";
        std::cout<<"Actual direct hair catalog review: all three decoded members, same static hair family and identity control names, exact closure; read only.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
