#include "native_edit_session.h"
#include "native_character_cloth.h"
#include "native_project_files.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <string>

namespace fs=std::filesystem;
int main(int argc,char** argv)
{
    if (argc!=2 && argc!=3) return 1;
    const fs::path path=fs::u8path(argv[1]);
    const auto before=ReadNativeSourceFile(path);
    std::string error;
    auto session=NativeEditSession::Open(argv[1],error);
    if (!session) {std::cerr<<error<<'\n';return 2;}
    if (argc==3 && std::string_view(argv[2])=="--unsupported")
    {
        const auto refused=session->ConfigureCharacterGarmentSolver("missing",true,error);
        return !refused&&!error.empty()&&ReadNativeSourceFile(path)==before ? 0 : 3;
    }
    if (!session->Project().character || (!session->Project().character_binds_player && !session->Project().character_route_goal) ||
        !session->Project().character_locomotion || session->Project().character->garment_contacts.size()!=1) return 4;
    const auto& original=session->Project();
    const auto& contact=original.character->garment_contacts.front();
    const std::string slot=original.character->materials.at(contact.material_slot).name;
    const bool used=contact.jolt_cloth;
    const auto count=[&](){unsigned n=0;for(const auto& file:fs::directory_iterator(path.parent_path()))n+=file.path().filename().string().starts_with("garment-solver-");return n;};
    const auto baseline_count=count();
    const auto refused=[&](std::string_view name,bool enable, const NativeEditSession::DescriptorPreflight& preflight={}) {
        auto next=session->ConfigureCharacterGarmentSolver(name,enable,error,preflight);
        return !next&&!error.empty()&&ReadNativeSourceFile(path)==before&&count()==baseline_count;
    };
    if(!refused("missing",true)||!refused(slot,used)||!refused(slot,!used,[](const NativeProject&,std::string& e){e="intentional preview rejection";return false;})) return 5;
    const auto preflight=[](const NativeProject& p,std::string& e) {
        if(!p.character)return false;
        for(std::size_t i=0;i<p.character->garment_contacts.size();++i)
            if(p.character->garment_contacts[i].jolt_cloth && !NativeCharacterCloth::Preflight(*p.character,i))
            {e="Jolt preflight rejected";return false;}
        return true;
    };
    const auto unchanged=[&](const NativeProject& p) {
        return p.character_runtime_sha256==original.character_runtime_sha256 &&
            p.scene_runtime_sha256==original.scene_runtime_sha256 &&
            p.character_motion_sha256==original.character_motion_sha256 &&
            p.character_pose_hz==original.character_pose_hz &&
            p.character->garment_contacts.size()==1 &&
            p.character->garment_contacts.front().garment_indices==contact.garment_indices &&
            p.character->garment_contacts.front().body_indices==contact.body_indices;
    };
    if(argc==3&&(std::string_view(argv[2])=="--authored-cage"||std::string_view(argv[2])=="--authored-patch-cage"))
    {
        if(!used||contact.jolt_authored_cage)return 20;
        const fs::path file="shino-authored-cage.json";
        const auto file_bytes=ReadNativeSourceFile(path.parent_path()/file);
        const auto reject_cage=[&](std::optional<fs::path> name,const NativeEditSession::DescriptorPreflight& prepare) {
            auto bad=session->ConfigureCharacterGarmentCage(slot,name,error,prepare);
            return !bad&&!error.empty()&&ReadNativeSourceFile(path)==before&&count()==baseline_count;
        };
        if(!reject_cage("missing.json",preflight)||!reject_cage("../outside.json",preflight)||
           !reject_cage(file,{})||!reject_cage(std::nullopt,preflight)||
           !reject_cage(file,[](const NativeProject&,std::string& e){e="intentional cage preview reject";return false;}))return 21;
        const auto badfile=path.parent_path()/"invalid-authored-cage.json";
        {std::ofstream out(badfile);out<<"{\"vertices\":[],\"triangles\":[],\"pins\":[],\"max_binding_distance_metres\":0.1}";}
        if(!reject_cage(badfile.filename(),preflight))return 22;
        fs::remove(badfile);
        auto enabled=session->ConfigureCharacterGarmentCage(slot,file,error,preflight);
        auto reopened=NativeEditSession::Open(argv[1],error);
        if(!enabled||!reopened||!unchanged(reopened->Project())){std::cerr<<error<<'\n';return 23;}
        const auto& actual=reopened->Project().character->garment_contacts.front();
        if(std::string_view(argv[2])=="--authored-patch-cage"&&
           (!actual.jolt_authored_cage||!actual.jolt_authored_cage->authored_mapping||
            actual.jolt_authored_cage->authored_mapping->patches.size()!=144||
            actual.jolt_authored_cage->authored_mapping->coordinates.size()!=742||
            actual.jolt_authored_cage->periodic_grid))return 27;
        if(!actual.jolt_authored_cage||actual.jolt_authored_cage->vertices.size()!=168||
            actual.jolt_authored_cage->pins.size()!=24||actual.jolt_waist_follow_nodes!=contact.jolt_waist_follow_nodes||
            count()!=baseline_count+1||ReadNativeSourceFile(path.parent_path()/file)!=file_bytes)return 24;
        const auto saved_bytes=ReadNativeSourceFile(path);
        if(session->ConfigureCharacterGarmentCage(slot,file,error,preflight)||ReadNativeSourceFile(path)!=saved_bytes)return 25;
        auto restored=reopened->ConfigureCharacterGarmentCage(slot,std::nullopt,error,preflight);
        auto final=NativeEditSession::Open(argv[1],error);
        if(!restored||!final||!unchanged(final->Project())||final->Project().character->garment_contacts.front().jolt_authored_cage||
           final->Project().character->garment_contacts.front().jolt_waist_follow_nodes!=contact.jolt_waist_follow_nodes||
           final->Project().character_material_sha256!=original.character_material_sha256)return 26;
        std::cout<<"Signed authored cage import, actual Jolt preflight, cold reopen, stale/invalid/preview rejection and automatic-cage restore passed.\n";
        return 0;
    }
    if(argc==3&&std::string_view(argv[2])=="--waist-guide")
    {
        if(!used||!contact.jolt_waist_follow_nodes.empty())return 11;
        const auto proposed=NativeCharacterCloth::SuggestWaistGuideNodes(*original.character,0);
        if(!proposed||proposed->empty())return 12;
        const auto reject_guide=[&](const std::vector<std::string>& names,const NativeEditSession::DescriptorPreflight& prepare){
            auto bad=session->ConfigureCharacterGarmentSolver(slot,true,error,prepare,std::nullopt,names);
            return !bad&&!error.empty()&&ReadNativeSourceFile(path)==before&&count()==baseline_count;
        };
        auto duplicate=*proposed;duplicate.push_back(duplicate.front());
        if(!reject_guide({"missing"},preflight)||!reject_guide(duplicate,preflight)||
            !reject_guide({},preflight)||!reject_guide(*proposed,[](const NativeProject&,std::string& e){e="intentional guide preview rejection";return false;}))return 13;
        auto enabled=session->ConfigureCharacterGarmentSolver(slot,true,error,preflight,std::nullopt,*proposed);
        auto reopened=NativeEditSession::Open(argv[1],error);
        if(!enabled||!reopened||!unchanged(reopened->Project())){std::cerr<<error<<'\n';return 14;}
        std::vector<std::string> actual;
        for(auto n:reopened->Project().character->garment_contacts.front().jolt_waist_follow_nodes)actual.push_back(reopened->Project().character->node_names.at(n));
        if(actual!=*proposed||count()!=baseline_count+1)return 15;
        auto restored=reopened->ConfigureCharacterGarmentSolver(slot,true,error,preflight,std::nullopt,std::vector<std::string>{});
        auto final=NativeEditSession::Open(argv[1],error);
        if(!restored||!final||!unchanged(final->Project())||!final->Project().character->garment_contacts.front().jolt_waist_follow_nodes.empty())return 16;
        std::cout<<"Signed authored waist bone guide suggested, validated, initialized, saved, cold reopened and restored.\n";
        return 0;
    }
    auto reversed=session->ConfigureCharacterGarmentSolver(slot,!used,error,preflight);
    auto reopened=NativeEditSession::Open(argv[1],error);
    if(!reversed||!reopened||!unchanged(reopened->Project())||reopened->Project().character->garment_contacts.front().jolt_cloth==used||count()!=baseline_count+1)
    {std::cerr<<error<<'\n';return 6;}
    auto restored=reopened->ConfigureCharacterGarmentSolver(slot,used,error,preflight);
    auto final=NativeEditSession::Open(argv[1],error);
    if(!restored||!final||!unchanged(final->Project())||final->Project().character->garment_contacts.front().jolt_cloth!=used)
    {std::cerr<<error<<'\n';return 7;}
    if(used)
    {
        const auto prior=final->Project().character->garment_contacts.front().jolt_max_skin_distance_metres;
        const float target=prior==.24F ? .22F : .24F;
        const auto saved=ReadNativeSourceFile(path);const auto files=count();
        const auto refuse=[&](float value) {
            auto proposed=final->ConfigureCharacterGarmentSolver(slot,true,error,preflight,value);
            return !proposed&&!error.empty()&&ReadNativeSourceFile(path)==saved&&count()==files;
        };
        if(!refuse(.251F)||!refuse(std::numeric_limits<float>::quiet_NaN())||!refuse(prior))return 8;
        auto tuned=final->ConfigureCharacterGarmentSolver(slot,true,error,preflight,target);
        auto tune_reload=NativeEditSession::Open(argv[1],error);
        if(!tuned||!tune_reload||!unchanged(tune_reload->Project())||
            tune_reload->Project().character->garment_contacts.front().jolt_max_skin_distance_metres!=target)
        {std::cerr<<error<<'\n';return 9;}
        auto reset=tune_reload->ConfigureCharacterGarmentSolver(slot,true,error,preflight,prior);
        auto reset_reload=NativeEditSession::Open(argv[1],error);
        if(!reset||!reset_reload||!unchanged(reset_reload->Project())||
            reset_reload->Project().character->garment_contacts.front().jolt_max_skin_distance_metres!=prior||
            !reset_reload->Project().character->garment_contacts.front().jolt_cloth)
        {std::cerr<<error<<'\n';return 10;}
        const auto original_fabric=reset_reload->Project().character->garment_contacts.front().jolt_fabric_material;
        const auto fabric_hash=reset_reload->Project().character_material_sha256;
        const auto fabric_before=ReadNativeSourceFile(path);const auto material_files=count();
        const JoltFabricMaterial target_fabric{1.e-7F,2.e-7F,.002F,.25F,1.25F};
        const auto refuse_fabric=[&](bool physical,const JoltFabricMaterial& settings,
            const NativeEditSession::DescriptorPreflight& prepare){
            auto rejected=reset_reload->ConfigureCharacterGarmentSolver(slot,physical,error,prepare,std::nullopt,std::nullopt,settings);
            return !rejected&&!error.empty()&&ReadNativeSourceFile(path)==fabric_before&&count()==material_files;
        };
        auto bad=target_fabric;bad.damping=std::numeric_limits<float>::quiet_NaN();
        if(!refuse_fabric(true,bad,preflight)||!refuse_fabric(false,target_fabric,preflight)||
            !refuse_fabric(true,target_fabric,{})||!refuse_fabric(true,original_fabric,preflight))return 30;
        bad=target_fabric;bad.shear_compliance=.0011F;
        if(!refuse_fabric(true,bad,preflight))return 31;
        bool saw_candidate=false;
        if(!refuse_fabric(true,target_fabric,[&](const NativeProject& candidate,std::string& diagnostic){
            saw_candidate=candidate.character->garment_contacts.front().jolt_fabric_material==target_fabric;
            diagnostic="Intentional material preview reject";return false;
        })||!saw_candidate)return 32;
        auto cloth_material=reset_reload->ConfigureCharacterGarmentSolver(slot,true,error,preflight,std::nullopt,std::nullopt,target_fabric);
        auto fabric_reload=NativeEditSession::Open(argv[1],error);
        if(!cloth_material||!fabric_reload||!unchanged(fabric_reload->Project())||
            fabric_reload->Project().character->garment_contacts.front().jolt_fabric_material!=target_fabric||
            fabric_reload->Project().character->garment_contacts.front().jolt_authored_cage!=
                reset_reload->Project().character->garment_contacts.front().jolt_authored_cage)return 33;
        const auto fabric_after=ReadNativeSourceFile(path);
        if(reset_reload->ConfigureCharacterGarmentSolver(slot,true,error,preflight,std::nullopt,std::nullopt,target_fabric)||
            ReadNativeSourceFile(path)!=fabric_after)return 34;
        auto fabric_reset=fabric_reload->ConfigureCharacterGarmentSolver(slot,true,error,preflight,std::nullopt,std::nullopt,original_fabric);
        auto fabric_reset_reload=NativeEditSession::Open(argv[1],error);
        if(!fabric_reset||!fabric_reset_reload||!unchanged(fabric_reset_reload->Project())||
            fabric_reset_reload->Project().character->garment_contacts.front().jolt_fabric_material!=original_fabric||
            fabric_reset_reload->Project().character_material_sha256!=fabric_hash)return 35;
        std::cout<<"Signed physical fabric: bounds, unchanged channels and cage, actual solver preflight, stale/failed authoring, cold reopen and default hash restore passed.\n";
        std::cout<<"Signed fabric excursion bound, rollback, real Jolt preflight, cold reopen and restore passed.\n";
    }
    std::cout<<"Signed garment solver toggle, actual Jolt initialization, rollback, cold reopen, restore and unchanged dependency hashes passed.\n";
}
