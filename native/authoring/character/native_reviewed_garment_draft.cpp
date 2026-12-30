// Read-only authoring diagnostic. Invoke on a disposable local Project clone
// via review_original_garment_draft.py, never directly on production data.
#include "native_edit_session.h"
#include "native_character_cloth.h"
#include "native_original_physical_cloth_gate.h"
#include "native_project_files.h"
#include <picosha2.h>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace fs=std::filesystem;
namespace {
void Need(bool yes,std::string_view detail){if(!yes)throw std::runtime_error(std::string(detail));}
std::string Hash(std::string_view b){return picosha2::hash256_hex_string(b.begin(),b.end());}
struct LocalAccess final:NativeProjectFileAccess {
    fs::path root;
    explicit LocalAccess(fs::path p):root(std::move(p)){}
    void BeforeRead(const fs::path& p) override {
        auto absolute=fs::absolute(p).lexically_normal();auto canonical=fs::canonical(p);
        auto relative=canonical.lexically_relative(root);
        Need(absolute==canonical&&!relative.empty()&&!relative.has_root_path()&&*relative.begin()!=".."&&relative!="."&&fs::is_regular_file(canonical),"Draft clone consumed a non-local or symlinked dependency");
    }
    void AfterRead(const fs::path& p,std::string_view) override {BeforeRead(p);}
};
}
int main(int argc,char** argv)
{
    try {
        Need(argc==5,"Usage: Project clone, signed garment slot, Project-local draft cage JSON, exact reviewed draft SHA256");
        const auto path=fs::canonical(fs::u8path(argv[1]));const auto root=path.parent_path();
        const auto draft=fs::u8path(argv[3]);
        Need(!draft.empty()&&!draft.has_root_path()&&std::string_view(argv[3]).find('\\')==std::string_view::npos&&std::string_view(argv[3]).find(':')==std::string_view::npos&&
             std::ranges::all_of(draft,[](const auto& c){return c!="."&&c!=".."&&!c.empty();}),"Draft path must be portable Project-relative");
        const auto file=fs::canonical(root/draft);
        Need(file==(root/draft).lexically_normal()&&fs::is_regular_file(file)&&fs::file_size(file)>0&&fs::file_size(file)<=256U*1024U,"Draft must be bounded local ordinary file");
        const auto original=ReadNativeSourceFile(path),bytes=ReadNativeSourceFile(file);
        Need(Hash(bytes)==argv[4],"Draft hash does not match explicitly reviewed bytes");
        std::string error;LocalAccess local(root);
        auto verified=LoadNativeProjectWithFileAccess(argv[1],error,local);Need(bool(verified),error);
        auto opened=NativeEditSession::Open(argv[1],error);Need(bool(opened),error);
        const auto& old=opened->Project();
        Need(old.character_runtime_sha256==verified->character_runtime_sha256&&old.character_material_sha256==verified->character_material_sha256&&old.character&&old.character->garment_contacts.size()==1,"Original single-garment profile required");
        const auto& binding=old.character->garment_contacts.front();
        Need(binding.jolt_cloth&&!binding.jolt_authored_cage&&old.character->materials.at(binding.material_slot).name==argv[2],"Existing automatic Jolt garment required");
        bool called=false,passed=false;
        constexpr auto kIntentional="Draft diagnostic complete; deliberately refused publication";
        auto result=opened->ConfigureCharacterGarmentCage(argv[2],draft,error,
            [&](const NativeProject& candidate,std::string& why){
                called=true;
                // Shared existing transaction has just parsed proposed signed
                // profile and exact original runtime. Verify it did not change
                // the selected render/contact region, movement or scene.
                if(!candidate.character||candidate.character->garment_contacts.size()!=1||
                   !candidate.character->garment_contacts.front().jolt_authored_cage||
                   candidate.character_runtime_sha256!=old.character_runtime_sha256||
                   candidate.character_material_sha256==old.character_material_sha256||
                   candidate.character_motion_sha256!=old.character_motion_sha256||
                   candidate.character_pose_hz!=old.character_pose_hz||
                   candidate.scene_runtime_sha256!=old.scene_runtime_sha256||
                   candidate.character->garment_contacts.front().body_indices!=binding.body_indices||
                   candidate.character->garment_contacts.front().garment_indices!=binding.garment_indices){why="Unexpected candidate dependency or ownership change";return false;}
                if(!NativeCharacterCloth::Preflight(*candidate.character,0)){why="Actual native Jolt initialization rejected the draft";return false;}
                if(VerifyOriginalPhysicalClothProject(candidate)!=0){why="Actual original dynamic cloth gate rejected the draft";return false;}
                passed=true;why=kIntentional;return false; // never allow publication
            });
        Need(!result,"Unexpected successful publication during draft review");
        Need(ReadNativeSourceFile(path)==original&&ReadNativeSourceFile(file)==bytes,"Clone Project or reviewed source changed during draft review");
        Need(called&&passed&&error==kIntentional,error.empty()?"Actual candidate validation callback was not completed":error);
        std::cout<<"DraftGarmentReview,strict_physical_pass,descriptor_unchanged,publication_refused,sha256="<<Hash(bytes)<<'\n';
        return 0;
    }catch(const std::exception& e){std::cerr<<"DraftGarmentReview rejected: "<<e.what()<<'\n';return 1;}
}
