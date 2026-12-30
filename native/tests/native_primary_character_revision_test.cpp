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
        // Primary manifest metadata hash-consistent mutation before review,
        // same runtime and unchanged Project/Recipe cannot silently adopt.
        auto metadata=J::parse(old_bytes);metadata["asset"]["name"]="Externally changed original manifest name";
        Write(old_manifest,metadata.dump(2)+'\n');
        Need(!edit.CurrentPrimaryCharacterRevision(error),"Opened primary manifest metadata drift admitted.");
        Write(old_manifest,old_bytes);check_unchanged();
        // Real signed alternate material policy uses a different verified
        // descriptor; existing opened seal must refuse it until explicit reload.
        const auto alt_descriptor=ReadNativeSourceFile(root/"material-alternate.project.json");
        Write(project,alt_descriptor);
        auto policy_edit=open();
        Need(policy_edit.Project().character&&policy_edit.Project().character->garment_contacts.size()==1&&
             policy_edit.Project().character->garment_contacts.front().jolt_vertex_radius_metres!=edit.Project().character->garment_contacts.front().jolt_vertex_radius_metres,
             "Actual alternate signed Jolt policy did not change.");
        Need(!edit.ReplaceReviewedPrimaryCharacter(*current,*review,error),"Changed signed physical profile/descriptor admitted.");
        Write(project,original);check_unchanged();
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
        auto live=selected->CurrentPrimaryCharacterRevision(error);Need(live&&*live==*review,"Successful Apply did not refresh opened seal: "+error);
        auto cold=open();auto bound=cold.CurrentPrimaryCharacterRevision(error);Need(bound&&*bound==*review,error);
        auto undo=selected->ReplaceReviewedPrimaryCharacter(*review,*current,error);Need(bool(undo),error);
        Need(J::parse(ReadNativeSourceFile(project))==olddoc,"Reverse revision failed to restore exact previous descriptor semantics");
        live=undo->CurrentPrimaryCharacterRevision(error);Need(live&&*live==*current,"Successful Undo did not refresh opened seal: "+error);
        auto oldcold=open();bound=oldcold.CurrentPrimaryCharacterRevision(error);Need(bound&&*bound==*current,error);
        auto redo=undo->ReplaceReviewedPrimaryCharacter(*current,*review,error);Need(bool(redo),error);
        live=redo->CurrentPrimaryCharacterRevision(error);Need(live&&*live==*review,"Successful Redo did not refresh opened seal: "+error);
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
        // Genuine independently prepared alternate peer asset, changed on
        // disk after the primary editor session opened. No descriptor/Recipe
        // bytes change. This is a scope regression, not forged art.
        auto dual=open();
        NativeEditSession::SceneCharacterAsset peer;peer.manifest="peer-current/character.asset.json";
        auto bound_peer=dual.BindAdditionalSceneCharacter("qa_peer",peer,{2.65F,0.F,1.5F},0.F,error);
        Need(bool(bound_peer),error);
        auto peer_session=open();Need(peer_session.Project().additional_actors.size()==1,"Actual peer fixture did not load");
        const auto peer_old=peer_session.Project().additional_actors.front().binding.character_runtime_sha256;
        Need(peer_old==current->runtime_sha256,"Wrong original peer fixture digest");
        const auto dual_bytes=ReadNativeSourceFile(project);
        const auto peer_manifest=root/"peer-current/character.asset.json",peer_glb=root/"peer-current/character.glb";
        fs::copy_file(root/"peer-alternate/character.asset.json",peer_manifest,fs::copy_options::overwrite_existing);
        fs::copy_file(root/"peer-alternate/character.glb",peer_glb,fs::copy_options::overwrite_existing);
        bool callback=false;
        auto stale_peer=peer_session.ReplaceReviewedPrimaryCharacter(*review,*current,error,[&](const auto&,auto&){callback=true;return true;});
        Need(!stale_peer&&!callback&&ReadNativeSourceFile(project)==dual_bytes&&ReadNativeSourceFile(recipe)==recipe_bytes&&
             peer_session.Project().additional_actors.front().binding.character_runtime_sha256==peer_old,
             "Stale opened peer silently adopted or descriptor/renderer changed");
        auto reopened_peer=open();
        Need(reopened_peer.Project().additional_actors.front().binding.character_runtime_sha256==review->runtime_sha256,"Explicit reopen did not see valid new peer model");
        auto reverse_with_peer=reopened_peer.ReplaceReviewedPrimaryCharacter(*review,*current,error);
        Need(bool(reverse_with_peer),error);
        auto cold_peer=open();
        Need(cold_peer.Project().character_runtime_sha256==current->runtime_sha256&&cold_peer.Project().additional_actors.front().binding.character_runtime_sha256==review->runtime_sha256,
             "Explicit reviewed reverse replacement changed unrelated reopened peer");
        // Independent actual Door Brick locked default changes through a
        // coherent manifest+lock revision while Project/Recipe remain exact.
        const auto brick_project=root/"brick-revision.project.json";
        auto load_brick=[&](){auto p=brick_project.u8string();auto e=NativeEditSession::Open(reinterpret_cast<const char*>(p.c_str()),error);Need(bool(e),error);return std::move(*e);};
        auto brick=load_brick();Need(!brick.Project().bricks.empty()&&brick.Project().bricks.back().locked==false,"Actual original Door Brick default fixture missing");
        auto brick_current=brick.CurrentPrimaryCharacterRevision(error);auto brick_review=brick.ReviewPrimaryCharacterRevision(review->manifest,error);
        Need(brick_current&&brick_review,error);
        const auto brick_desc=ReadNativeSourceFile(brick_project),brick_recipe=ReadNativeSourceFile(root/"brick-revision.recipe.json");
        fs::copy_file(root/"brick-alternate.manifest.json",root/"brick-door/manifest.json",fs::copy_options::overwrite_existing);
        fs::copy_file(root/"brick-alternate.lock.json",root/"brick-revision.lock.json",fs::copy_options::overwrite_existing);
        callback=false;
        auto stale_brick=brick.ReplaceReviewedPrimaryCharacter(*brick_current,*brick_review,error,[&](const auto&,auto&){callback=true;return true;});
        Need(!stale_brick&&!callback&&ReadNativeSourceFile(brick_project)==brick_desc&&
             ReadNativeSourceFile(root/"brick-revision.recipe.json")==brick_recipe&&brick.Project().bricks.back().locked==false,
             "Stale hash-consistent Brick silently adopted");
        auto reopened_brick=load_brick();Need(reopened_brick.Project().bricks.back().locked==true,"Actual changed Door default did not load after explicit reopen.");
        auto new_brick_current=reopened_brick.CurrentPrimaryCharacterRevision(error);auto new_brick_review=reopened_brick.ReviewPrimaryCharacterRevision(review->manifest,error);
        Need(new_brick_current&&new_brick_review,error);
        auto revised_brick=reopened_brick.ReplaceReviewedPrimaryCharacter(*new_brick_current,*new_brick_review,error);Need(bool(revised_brick),error);
        Need(revised_brick->Project().bricks.back().locked==true,"Explicit reviewed model revision changed reopened Door behavior.");
        std::cout<<"Actual reviewed primary revision Apply, cold reopen, reverse Undo, cold reopen, Redo, cold reopen; exact unrelated links, actual stale hash-consistent peer rejection/explicit reopen; 16 rejection cases passed. No art approval.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
