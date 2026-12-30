#include "native_edit_session.h"
#include "native_project_files.h"
#include <json.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs=std::filesystem;
using J=nlohmann::ordered_json;
void Need(bool b,std::string_view why){if(!b)throw std::runtime_error(std::string(why));}
void Write(const fs::path& p,const std::string& text){
    std::ofstream f(p,std::ios::binary|std::ios::trunc);f.write(text.data(),static_cast<std::streamsize>(text.size()));f.close();Need(bool(f),"test mutation failed");
}
int main(int argc,char** argv){
    try{
        Need(argc==3,"Private cloned original Project and prepared candidate manifest-relative path required");
        auto project=fs::canonical(fs::u8path(argv[1]));auto root=project.parent_path();
        const auto original=ReadNativeSourceFile(project);auto olddoc=J::parse(original);
        const auto recipe=root/fs::u8path(olddoc.at("recipe").get<std::string>());const auto recipe_bytes=ReadNativeSourceFile(recipe);
        auto open=[&](){std::string error;auto u=project.u8string();auto edit=NativeEditSession::Open(reinterpret_cast<const char*>(u.c_str()),error);
            Need(bool(edit),error);return std::move(*edit);};
        auto edit=open();std::string error;
        auto current=edit.CurrentPrimaryCharacterRevision(error);Need(bool(current),error);
        auto review=edit.ReviewPrimaryCharacterRevision(fs::u8path(argv[2]),error);Need(bool(review),error);
        Need(current->runtime_sha256!=review->runtime_sha256,"Expected a genuinely distinct reviewed Cooked asset.");
        const auto old_manifest=root/current->manifest;const auto new_manifest=root/review->manifest;
        const auto old_bytes=ReadNativeSourceFile(old_manifest),new_bytes=ReadNativeSourceFile(new_manifest);
        auto check_unchanged=[&](){Need(ReadNativeSourceFile(project)==original&&ReadNativeSourceFile(recipe)==recipe_bytes&&
            ReadNativeSourceFile(old_manifest)==old_bytes&&ReadNativeSourceFile(new_manifest)==new_bytes,"Unexpected source mutation");};
        auto stale=*review;stale.runtime_sha256=std::string(64,'0');
        Need(!edit.ReplaceReviewedPrimaryCharacter(*current,stale,error),"Wrong target runtime admitted");check_unchanged();
        stale=*review;stale.manifest_sha256=std::string(64,'0');
        Need(!edit.ReplaceReviewedPrimaryCharacter(*current,stale,error),"Wrong target manifest admitted");check_unchanged();
        Need(!edit.ReplaceReviewedPrimaryCharacter(*current,*review,error,[](const auto&,auto& why){why="intentional renderer rejection";return false;}),
             "Renderer rejection ignored");check_unchanged();
        // Mutate actual candidate manifest after native validator and renderer
        // callback; final gate must reject under descriptor write slot.
        auto rejected=edit.ReplaceReviewedPrimaryCharacter(*current,*review,error,[&](const auto&,auto&){
            Write(new_manifest,new_bytes+" ");return true;});
        Write(new_manifest,new_bytes);Need(!rejected,"Post-preflight manifest drift admitted");check_unchanged();
        const auto material=root/fs::u8path(olddoc.at("character").at("material_profile").at("path").get<std::string>());
        const auto material_bytes=ReadNativeSourceFile(material);
        rejected=edit.ReplaceReviewedPrimaryCharacter(*current,*review,error,[&](const auto&,auto&){
            Write(material,material_bytes+" ");return true;});
        Write(material,material_bytes);Need(!rejected,"Post-preflight shared dependency drift admitted");check_unchanged();
        auto slot=project;slot+=".fate-write";Need(fs::create_directory(slot),"test slot failed");
        rejected=edit.ReplaceReviewedPrimaryCharacter(*current,*review,error);Need(fs::remove(slot),"test-owned slot cleanup failed");
        Need(!rejected,"Occupied cooperating writer slot admitted");check_unchanged();
        Write(recipe,recipe_bytes+" ");rejected=edit.ReplaceReviewedPrimaryCharacter(*current,*review,error);
        Write(recipe,recipe_bytes);Need(!rejected,"Stale Recipe admitted");check_unchanged();
        Need(!edit.ReviewPrimaryCharacterRevision("../outside.asset.json",error),"Unsafe path admitted");
        for(const auto& negative:{"negative-model-owner/character.asset.json","negative-expression-owner/character.asset.json"}){
            auto r=edit.ReviewPrimaryCharacterRevision(fs::u8path(negative),error);Need(bool(r),error);
            auto candidate_doc=olddoc;candidate_doc["character"]["asset_manifest"]=negative;NativeProjectSource captured;
            auto name=project.u8string();
            auto valid_loader=ValidateNativeProjectDescriptor(reinterpret_cast<const char*>(name.c_str()),candidate_doc.dump(2)+'\n',error,captured);
            Need(bool(valid_loader),"Private negative must pass generic native loader before compatibility guard: "+error);
            Need(!edit.ReplaceReviewedPrimaryCharacter(*current,*r,error),"Native semantic role/owner compatibility guard admitted altered model");
            check_unchanged();
        }
        auto selected=edit.ReplaceReviewedPrimaryCharacter(*current,*review,error);Need(bool(selected),error);
        auto expected=olddoc;expected["character"]["asset_manifest"]=review->manifest.generic_string();
        Need(J::parse(ReadNativeSourceFile(project))==expected&&ReadNativeSourceFile(recipe)==recipe_bytes,"Unexpected descriptor links changed");
        Need(!edit.ReplaceReviewedPrimaryCharacter(*current,*review,error),"Stale prior session admitted");
        auto cold=open();auto bound=cold.CurrentPrimaryCharacterRevision(error);Need(bound&&*bound==*review,error);
        auto undo=cold.ReplaceReviewedPrimaryCharacter(*review,*current,error);Need(bool(undo),error);
        Need(J::parse(ReadNativeSourceFile(project))==olddoc,"Reverse revision failed to restore exact previous descriptor semantics");
        auto oldcold=open();bound=oldcold.CurrentPrimaryCharacterRevision(error);Need(bound&&*bound==*current,error);
        auto redo=oldcold.ReplaceReviewedPrimaryCharacter(*current,*review,error);Need(bool(redo),error);
        auto newcold=open();bound=newcold.CurrentPrimaryCharacterRevision(error);Need(bound&&*bound==*review,error);
        Need(J::parse(ReadNativeSourceFile(project))==expected&&ReadNativeSourceFile(recipe)==recipe_bytes&&
             ReadNativeSourceFile(old_manifest)==old_bytes&&ReadNativeSourceFile(new_manifest)==new_bytes,"Redo changed unrelated Project dependencies");
        // Explicitly refuse catalog-dependent replacement after reopening:
        // these existing editor-only link fields require their own revision.
        auto catalog=expected;catalog["editor_character_cook_template"]="not-reviewed";
        Write(project,catalog.dump(2)+'\n');
        auto name=project.u8string();auto catalogedit=NativeEditSession::Open(reinterpret_cast<const char*>(name.c_str()),error);
        Need(!catalogedit||!catalogedit->CurrentPrimaryCharacterRevision(error),"Unreviewed active Cook catalog admitted");
        Write(project,expected.dump(2)+'\n');
        std::cout<<"Actual reviewed primary revision Apply, cold reopen, reverse Undo, cold reopen, Redo, cold reopen; exact unrelated links and 12 rejection cases passed. No art approval.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
