#include "native_edit_session.h"
#include "native_project_files.h"
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <filesystem>
namespace fs=std::filesystem;
namespace {
void Need(bool v,std::string_view why){if(!v)throw std::runtime_error(std::string(why));}
void Write(const fs::path& p,std::string_view b){std::ofstream out(p,std::ios::binary|std::ios::trunc);Need(bool(out.write(b.data(),b.size())),"Fixture write failed");}
}
int main(int argc,char** argv){
    try{
        Need(argc==2,"Pass isolated static replacement fixture");const auto project=fs::u8path(argv[1]);const auto root=project.parent_path();const auto recipe=root/"navigation.recipe.json";const auto recipe_before=ReadNativeSourceFile(recipe);const auto descriptor=ReadNativeSourceFile(project);
        std::string error;auto edit=NativeEditSession::Open(project,error);Need(bool(edit),error);
        const auto before=edit->Project().static_instances;const auto geometry=edit->Project().geometry.positions;const auto revision=edit->GeometryRevision();
        Need(before.size()==4&&!edit->IsDirty(),"Expected four static fixture roles");
        auto original=edit->CurrentStaticAssetRevision("prop",error);Need(bool(original),error);auto replacement=edit->ReviewStaticAssetRevision("candidate/navigation.asset.json",error);Need(bool(replacement),error);
        auto moved=edit->ReviewStaticAssetRevision("different-bounds/navigation.asset.json",error);Need(bool(moved),error);
        const auto unchanged=[&](){return edit->Project().static_instances==before&&edit->Project().geometry.positions==geometry&&edit->GeometryRevision()==revision&&!edit->IsDirty()&&ReadNativeSourceFile(recipe)==recipe_before&&ReadNativeSourceFile(project)==descriptor;};
        Need(!edit->CurrentStaticAssetRevision("box",error)&&!edit->CurrentStaticAssetRevision("partition",error)&&!edit->ReviewStaticAssetRevision("../outside.asset.json",error)&&unchanged(),"Unsupported roles or path accepted");
        auto false_review=*replacement;false_review.manifest_sha256=std::string(64,'0');Need(!edit->ReplaceReviewedStaticAsset("prop",*original,false_review,error)&&unchanged(),"Unreviewed candidate hash accepted");
        Need(!edit->ReplaceReviewedStaticAsset("prop",*original,*moved,error)&&error.find("bounds")!=std::string::npos&&unchanged(),"Changed mesh footprint accepted");
        const auto spare=root/"props/navigation.asset.json";const auto spare_bytes=ReadNativeSourceFile(spare);Write(spare,spare_bytes+" ");Need(!edit->ReplaceReviewedStaticAsset("prop",*original,*replacement,error)&&unchanged(),"Hash-consistent stale source metadata adopted");Write(spare,spare_bytes);
        const auto manifest=root/"candidate/navigation.asset.json";const auto manifest_bytes=ReadNativeSourceFile(manifest);Write(manifest,manifest_bytes+" ");Need(!edit->ReplaceReviewedStaticAsset("prop",*original,*replacement,error)&&unchanged(),"Stale reviewed manifest adopted");Write(manifest,manifest_bytes);
        Need(edit->ReplaceReviewedStaticAsset("prop",*original,*replacement,error),error);
        auto after=before;after[0].manifest=replacement->manifest.generic_string();after[0].runtime_sha256=replacement->runtime_sha256;const auto changed_geometry=edit->Project().geometry.positions;
        Need(edit->Project().static_instances==after&&changed_geometry!=geometry&&edit->IsDirty()&&ReadNativeSourceFile(recipe)==recipe_before,"Apply failed to preserve instance properties/source or real geometry did not change");
        Need(edit->Undo(&error)&&edit->Project().static_instances==before&&edit->Project().geometry.positions==geometry&&!edit->IsDirty(),error);
        Write(manifest,manifest_bytes+" ");Need(!edit->Redo(&error)&&edit->Project().static_instances==before&&!edit->IsDirty(),"Stale candidate redo applied");Write(manifest,manifest_bytes);
        Need(edit->Redo(&error)&&edit->Project().static_instances==after&&edit->Project().geometry.positions==changed_geometry,error);
        Write(manifest,manifest_bytes+" ");Need(!edit->Save(error)&&edit->IsDirty()&&ReadNativeSourceFile(recipe)==recipe_before,"Stale candidate saved");Write(manifest,manifest_bytes);
        Need(edit->Save(error)&&!edit->IsDirty(),error);auto opened=NativeEditSession::Open(project,error);Need(opened&&opened->Project().static_instances==after&&opened->Project().geometry.positions==changed_geometry,error);
        Need(edit->Undo(&error)&&edit->Project().static_instances==before&&edit->IsDirty(),error);Need(edit->Redo(&error)&&edit->Project().static_instances==after&&!edit->IsDirty(),error);
        // Visual-only ordinary object can use a different footprint because it
        // has no collider. All old presentation settings still exact.
        auto visual=edit->CurrentStaticAssetRevision("visual",error);Need(bool(visual),error);
        Need(edit->ReplaceReviewedStaticAsset("visual",*visual,*moved,error),error);auto final=after;final[1].manifest=moved->manifest.generic_string();final[1].runtime_sha256=moved->runtime_sha256;
        Need(edit->Project().static_instances==final&&edit->Save(error),error);opened=NativeEditSession::Open(project,error);Need(opened&&opened->Project().static_instances==final&&!opened->Project().static_instances[1].mesh_collision&&ReadNativeSourceFile(project)==descriptor,error);
        std::cout<<"Actual reviewed static replacement: real changed GLB, stable instance transform/ID/color/shadow/collision and other rows; bounds, stale source/candidate, wrong hash/path/unsupported roles refused; exact Undo/Redo, Save and cold native reopen. No reusable bytes changed.\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
