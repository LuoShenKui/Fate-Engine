#include "native_edit_session.h"
#include "native_project_files.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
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
