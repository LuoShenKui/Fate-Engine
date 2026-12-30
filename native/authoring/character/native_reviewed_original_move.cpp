// Explicit private original Move motion diagnostic. Artist-source receipt
// and original motion guard are replayed before any asset link revision.
#include "native_edit_session.h"
#include "native_original_motion_guard.h"
#include "native_project_files.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <stdexcept>

namespace {
namespace fs=std::filesystem;
using J=nlohmann::json;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
bool Digest(std::string_view s){return s.size()==64&&std::ranges::all_of(s,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});}
std::string Text(const fs::path& p){const auto s=p.generic_u8string();return {s.begin(),s.end()};}
std::string Read(const fs::path& p,std::uintmax_t limit=512U*1024U*1024U){
    Need(fs::is_regular_file(fs::symlink_status(p))&&fs::file_size(p)>0&&fs::file_size(p)<=limit,"Reviewed input must be a bounded ordinary file");
    std::ifstream f(p,std::ios::binary);Need(bool(f),"Cannot read reviewed input");
    std::string b{std::istreambuf_iterator<char>{f},{}};Need(!f.bad()&&b.size()==fs::file_size(p),"Reviewed input changed while reading");return b;
}
fs::path Relative(const std::string& s){
    auto p=fs::u8path(s);Need(!s.empty()&&s.find('\\')==std::string::npos&&!p.has_root_path()&&
        std::ranges::all_of(p,[](const auto& c){return c!="."&&c!=".."&&!c.empty();}),"Invalid Project-relative reviewed path");return p;
}
struct Closure final:NativeProjectFileAccess{
    explicit Closure(const fs::path& p):root(fs::canonical(p.parent_path())){}
    fs::path root;
    std::map<std::string,std::string> files;
    std::string Name(const fs::path& p)const{
        auto a=fs::absolute(p).lexically_normal(),c=fs::canonical(p);
        auto r=c.lexically_relative(root);
        Need(a==c&&!r.empty()&&!r.has_root_path()&&*r.begin()!=".."&&r!=".","Reviewed dependency is outside private root or uses symlink");
        return Text(r);
    }
    void BeforeRead(const fs::path& p)override{(void)Name(p);}
    void AfterRead(const fs::path& p,std::string_view b)override{
        auto [i,added]=files.try_emplace(Name(p),Hash(b));Need(added||i->second==Hash(b),"Reviewed dependency changed during native load");
    }
    std::string Exact(const fs::path& p)const{
        auto i=files.find(Name(p));Need(i!=files.end(),"Requested file is not consumed by native Project");
        auto b=Read(p);Need(Hash(b)==i->second,"Reviewed dependency changed");return b;
    }
};
struct BodyCompatibility{
    fs::path original_rig,body_receipt,cook_receipt;
    std::string body_sha,cook_sha;
    bool v03=false,hair=false,fringe=false;
};
bool SameRestRig(const SkinnedCharacter& a,const SkinnedCharacter& b){
    if(a.skins.size()!=b.skins.size())return false;
    for(std::size_t i=0;i<a.skins.size();++i){
        const auto& x=a.skins[i];const auto& y=b.skins[i];if(x.size()!=y.size())return false;
        for(std::size_t j=0;j<x.size();++j){
            auto u=x[j].node,v=y[j].node;
            if(a.node_names[u]!=b.node_names[v]||x[j].inverse_bind!=y[j].inverse_bind||
               a.bind_local[u]!=b.bind_local[v]||a.bind_world[u]!=b.bind_world[v])return false;
            for(std::optional<std::uint32_t> p=u,q=v;p||q;){
                if(!p||!q||a.node_names[*p]!=b.node_names[*q]||a.bind_local[*p]!=b.bind_local[*q]||
                   a.bind_world[*p]!=b.bind_world[*q])return false;
                p=a.node_parents[*p];q=b.node_parents[*q];
            }
        }
    }
    return true;
}
J VerifyBodyCompatibility(const BodyCompatibility& c,const J& artist,const NativeProject& p,const Closure& gate){
    Need(Digest(c.body_sha)&&Digest(c.cook_sha),"Pin explicit body and reviewed Cook receipts");
    const auto br=Read(c.body_receipt,4U*1024U*1024U),cr=Read(c.cook_receipt,4U*1024U*1024U);
    Need(Hash(br)==c.body_sha&&Hash(cr)==c.cook_sha,"Body diagnostic/Cook receipt SHA mismatch");
    const auto b=J::parse(br),k=J::parse(cr);
    const auto v03=c.v03;
    const bool hair=c.hair,fringe=c.fringe;
    if(fringe){
        Need(b.at("kind")=="unsigned_F02_fringe_on_L04_V03_technical_diagnostic"&&
             b.at("changed_node_mesh_graph_semantic_remap")==true&&b.at("old_fringe_mesh_owners_retired")==true&&
             b.at("original_named_rest_rig_exact")==true&&b.at("original_v3_expression_semantics_exact")==true&&
             b.at("L04_wrap_exact")==true&&b.at("original_binary_prefix_exact")==true&&b.at("all_original_material_images_exact")==true&&
             b.at("V03_physical_body_collision_region_exact")==true&&b.at("retained_other_meshes_exact")==32&&
             b.at("new_hair_node")=="Fate_Hair_AsymmetricFringe_Study"&&b.at("new_material_role")=="Fate_Hair_Base"&&
             b.at("source_glb_sha256")=="61cfcace6137ef3c208487ca94add04c5114dc686724ce4a9994a062dbf54b96"&&
             b.at("source_contact_verified")==true&&b.at("combined_hair_contact_verified")==false&&b.at("visual_accepted")==false&&
             p.character&&p.character->primitives.size()==33&&
             std::ranges::none_of(p.character->node_names,[](const auto& n){return n.starts_with("Fate_Fringe_");}),
             "Expected exact separate F02-on-L04/V03 technical composition, no production acceptance");
        const auto& ch=*p.character;
        auto check=[&](std::string_view name,std::size_t tris){
            auto h=std::ranges::find_if(ch.primitives,[&](const auto& q){return ch.node_names[q.node]==name;});
            return h!=ch.primitives.end()&&h->material&&ch.materials.at(*h->material).name=="Fate_Hair_Base"&&
                   ch.materials.at(*h->material).semantic=="Hair"&&h->indices.size()==tris*3U;
        };
        Need(check("Fate_Hair_AsymmetricFringe_Study",2496)&&check("Fate_Hair_BackSideShell_Study",7104)&&!ch.authored_vrm0_springs,
             "Actual separate F02/L04 native HairBase roles or triangles changed");
    }else if(hair){
        Need(b.at("kind")=="unsigned_L04_hair_on_original_V03_technical_diagnostic"&&
             b.at("changed_node_mesh_graph_semantic_remap")==true&&b.at("old_hair_mesh_owners_retired")==true&&
             b.at("original_named_rest_rig_exact")==true&&b.at("original_v3_expression_semantics_exact")==true&&
             b.at("original_binary_prefix_exact")==true&&b.at("all_original_material_images_exact")==true&&
             b.at("V03_physical_body_collision_region_exact")==true&&b.at("retained_non_hair_meshes_exact")==38&&
             b.at("new_hair_node")=="Fate_Hair_BackSideShell_Study"&&b.at("new_material_role")=="Fate_Hair_Base"&&
             b.at("source_glb_sha256")=="a304f8d893ac43241d1d33285f2e46c66343894e10307f998074c9a1fbae7015"&&
             b.at("old_hair_source_contact_verified")==true&&b.at("combined_hair_contact_verified")==false&&
             b.at("visual_accepted")==false&&p.character&&p.character->primitives.size()==39&&
             std::ranges::none_of(p.character->node_names,[](const auto& n){return n.starts_with("Fate_BackLock_")||n.starts_with("Fate_SideLock_");}),
             "Expected exact independent L04-on-V03 technical composition, no claimed hair production acceptance");
        const auto& ch=*p.character;
        auto h=std::ranges::find_if(ch.primitives,[&](const auto& q){return ch.node_names[q.node]=="Fate_Hair_BackSideShell_Study";});
        Need(h!=ch.primitives.end()&&h->material&&ch.materials.at(*h->material).name=="Fate_Hair_Base"&&
             ch.materials.at(*h->material).semantic=="Hair"&&h->indices.size()==7104U*3U&&!ch.authored_vrm0_springs,
             "Actual native L04 semantic HairBase geometry or old spring metadata changed");
    }else Need(b.at("kind")== (v03?"reviewed_original_body_v03_diagnostic":"reviewed_original_body_v02_diagnostic")&&
         b.at("global_body_orientation_accepted")==v03&&b.at("artwork_skin_guard_admitted")==false&&
         b.at("rig_rest_preserved")==true&&b.at("three_identity_endpoint_streams_exact")==true&&
         b.at("all_non_body_metadata_and_binary_prefix_exact")==true&&b.at("art_accepted")==false,
         "Exact independently reviewed body diagnostic required");
    Need(b.at("diagnostic_only")==true&&b.at("automatic_signing")==false&&k.at("stage")=="cooked"&&k.at("native_cook_verified")==true&&
         k.at("native_loader_verified")==true&&k.at("visual_accepted")==false&&
         k.at("bound_glb_sha256")==b.at("glb_sha256")&&
         k.at("cooked_glb_sha256").get<std::string>()==p.character_runtime_sha256&&
         k.at("cooked_closure_sha256").get<std::string>()==Hash(J(gate.files).dump()),
         "Exact independently reviewed new-body diagnostic and native cooked closure required");
    if(v03||hair||fringe){
        Need((hair||fringe||(b.at("physical_collision_region_reselected_from_new_body")==true&&
             b.at("exact_composed_source_lineage_verified")==true&&
             b.at("native_cook_required_to_rederive_collision")==true&&
             b.at("historical_body_collision_triangles")==1280&&b.at("new_body_collision_triangles")==1792))&&
             p.character&&p.character->garment_contacts.size()==1&&
             p.character->garment_contacts[0].body_indices.size()==1792U*3U&&
             !p.character->garment_contacts[0].jolt_authored_cage&&!p.character->garment_contacts[0].under_layer,
             "V03 changed lower body requires actual rederived native collision region, not copied old indices");
    }
    const auto original=Read(c.original_rig,64U*1024U*1024U);
    Need(Hash(original)==artist.at("original_rig_glb_sha256").get<std::string>(),
         "Original artist motion rig SHA mismatch (do not modify its receipt)");
    std::string error;auto source=LoadSkinnedCharacterBytes(original,error);
    Need(source&&p.character&&SameRestRig(*source,*p.character),
         "New-body original named rest palette/hierarchy differs from actual original artist rig");
    return J{{"kind",fringe?"explicit_F02_L04_V03_same_rest_motion_diagnostic":(hair?"explicit_L04_V03_same_rest_motion_diagnostic":"explicit_new_body_same_rest_motion_diagnostic")},
        {"original_artist_rig_sha256",Hash(original)},{"new_body_rig_sha256",p.character_runtime_sha256},
        {"body_composition_receipt_sha256",c.body_sha},{"body_cook_receipt_sha256",c.cook_sha},
        {"new_body_closure_sha256",k.at("cooked_closure_sha256")},{"native_named_rest_palette_exact",true},
        {"global_skin_admitted",false},{"visual_accepted",false}};
}
struct Review{Closure closure;J receipt;fs::path original;};
Review Inspect(const fs::path& project,const fs::path& clip,const fs::path& artist_receipt,std::string_view receipt_sha,const BodyCompatibility* compatibility=nullptr){
    Need(Digest(receipt_sha),"Pin exact artist motion receipt SHA-256");
    auto artist_bytes=Read(artist_receipt,2U*1024U*1024U);Need(Hash(artist_bytes)==receipt_sha,"Artist motion receipt SHA-256 mismatch");
    auto a=J::parse(artist_bytes);
    Need(a.at("protected_leg_tracks_exact")==true&&a.at("artist_exposure_fps")==12&&a.at("artist_exposure_count")==9&&
         a.at("native_original_key_clock_hz")==24&&a.at("native_key_count")==17&&a.at("pose_scale_exported")==false&&
         a.at("runtime_signed")==false&&a.at("visual_accepted")==false,"Expected unsigned original 12fps artist/24Hz Move receipt");
    auto baseline_sha=a.at("baseline_sha256").get<std::string>(),candidate_sha=a.at("candidate_sha256").get<std::string>();
    Need(Digest(baseline_sha)&&Digest(candidate_sha),"Invalid artist motion digests");
    auto draft=Read(clip,4U*1024U*1024U);Need(Hash(draft)==candidate_sha,"Artist Move candidate hash mismatch");
    Closure gate(project);std::string error;
    auto p=LoadNativeProjectWithFileAccess(Text(project).c_str(),error,gate);
    if(!p)throw std::runtime_error("Original physical Project rejected: "+error);
    Need(p->character&&p->character_binds_player&&p->character_locomotion&&p->character_walk_support&&
         p->character_pose_hz==12&&!p->character->garment_contacts.empty()&&p->additional_actors.empty()&&
         (compatibility||p->character_runtime_sha256==a.at("original_rig_glb_sha256").get<std::string>()),
         "Exact original signed physical rig, player, walk support and 12Hz pose required");
    auto d=J::parse(gate.Exact(project));const auto& actor=d.at("character");
    auto manifest=J::parse(gate.Exact(gate.root/Relative(actor.at("asset_manifest").get<std::string>())));
    Need(manifest.at("license").at("id")=="Fate-Internal-Original"&&manifest.at("license").at("redistribution")==false,
         "Only owner-private original motion can enter this diagnostic");
    auto link=actor.at("locomotion").at("move");
    auto original=gate.root/Relative(link.at("path").get<std::string>());
    Need(link.at("sha256")==baseline_sha&&Hash(gate.Exact(original))==baseline_sha,"Artist baseline differs from signed original Move");
    auto b=J::parse(gate.Exact(original));auto c=J::parse(draft);
    if(!FateOriginalMotionGuard::Validate(b,c,error))throw std::runtime_error("Original Move guard rejected: "+error);
    Need(c.at("duration_seconds")==a.at("duration_seconds")&&c.at("tracks").at(0).at("rotation_xyzw").size()==17,
        "Artist original Move pose clock receipt mismatch");
    J receipt={{"version",1},{"kind","native_reviewed_original_move"},{"project_sha256",Hash(gate.Exact(project))},
        {"closure_sha256",Hash(J(gate.files).dump())},{"rig_glb_sha256",p->character_runtime_sha256},
        {"material_profile_sha256",p->character_material_sha256},{"identity_profile_sha256",p->character_identity_sha256},
        {"scene_sha256",p->scene_runtime_sha256},{"artist_receipt_sha256",receipt_sha},{"baseline_move_sha256",baseline_sha},
        {"candidate_move_sha256",candidate_sha},{"duration_seconds",c.at("duration_seconds")},{"key_count",17},
        {"presentation_pose_hz",p->character_pose_hz},{"file_count",gate.files.size()},{"protected_leg_tracks_exact",true},
        {"native_loader_verified",true},{"automatic_signing",false},{"physical_simulation_verified",false},{"visual_accepted",false}};
    if(compatibility)receipt["body_compatibility"]=VerifyBodyCompatibility(*compatibility,a,*p,gate);
    receipt["review_sha256"]=Hash(receipt.dump());
    return {std::move(gate),std::move(receipt),std::move(original)};
}
void WriteNew(const fs::path& p,std::string_view bytes){
    Need(!fs::exists(p)&&!fs::is_symlink(p),"Candidate path already exists");
    std::ofstream f(p,std::ios::binary);Need(bool(f),"Cannot write candidate file");
    f.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));f.close();Need(bool(f),"Incomplete candidate file");
}
struct Pending {fs::path path;bool owned=false;~Pending(){if(owned){std::error_code ec;fs::remove_all(path,ec);}}};
}
int main(int argc,char** argv){
    try{
        Need(argc>=2,"Expected review or apply");std::string_view mode=argv[1];
        const bool v03=mode=="review-body-v03"||mode=="apply-body-v03";
        const bool hair=mode=="review-hair-l04-v03"||mode=="apply-hair-l04-v03";
        const bool fringe=mode=="review-hair-f02-v03"||mode=="apply-hair-f02-v03";
        const bool body=mode=="review-body"||mode=="apply-body"||v03||hair||fringe,
                   review_only=mode=="review"||mode=="review-body"||mode=="review-body-v03"||mode=="review-hair-l04-v03"||mode=="review-hair-f02-v03";
        Need((mode=="review"&&argc==6)||(mode=="apply"&&argc==8)||(body&&review_only&&argc==11)||(body&&!review_only&&argc==13),
             "review/apply PROJECT MOVE_ARTIST_DRAFT ARTIST_RECEIPT RECEIPT_SHA [APPROVAL_SHA OUTPUT]; review-body/apply-body or review-body-v03/apply-body-v03 or review-hair-l04-v03/apply-hair-l04-v03 or review-hair-f02-v03/apply-hair-f02-v03 additionally ORIGINAL_RIG BODY_RECEIPT BODY_SHA COOK_RECEIPT COOK_SHA [APPROVAL_SHA OUTPUT]");
        auto source=fs::canonical(fs::u8path(argv[2])),clip=fs::u8path(argv[3]),artist=fs::u8path(argv[4]);
        std::optional<BodyCompatibility> compatibility;
        if(body)compatibility=BodyCompatibility{fs::u8path(argv[6]),fs::u8path(argv[7]),fs::u8path(argv[9]),argv[8],argv[10],v03,hair,fringe};
        auto reviewed=Inspect(source,clip,artist,argv[5],compatibility?&*compatibility:nullptr);
        if(review_only){std::cout<<reviewed.receipt.dump(2)<<'\n';return 0;}
        auto approval=argv[body?11:6];
        Need(Digest(approval)&&reviewed.receipt.at("review_sha256")==approval,"Explicit exact reviewed Move approval missing/stale");
        auto out=fs::absolute(fs::u8path(argv[body?12:7])).lexically_normal();
        Need(fs::canonical(out.parent_path())==out.parent_path()&&!fs::exists(out)&&!fs::is_symlink(out),
             "Choose new private diagnostic output directory");
        auto rel=out.lexically_relative(reviewed.closure.root);
        Need(rel.empty()||*rel.begin()=="..","Output must remain outside reviewed source root");
        Pending pending{fs::path(out).concat(".fate-move-pending")};
        Need(fs::create_directory(pending.path),"Move staging directory occupied");pending.owned=true;
        for(const auto& [path,digest]:reviewed.closure.files){
            auto dest=pending.path/Relative(path);fs::create_directories(dest.parent_path());
            WriteNew(dest,reviewed.closure.Exact(reviewed.closure.root/Relative(path)));
        }
        auto candidate_sha=reviewed.receipt.at("candidate_move_sha256").get<std::string>();
        auto baseline_sha=reviewed.receipt.at("baseline_move_sha256").get<std::string>();
        auto bytes=Read(clip,4U*1024U*1024U);Need(Hash(bytes)==candidate_sha,"Reviewed Move changed before staging");
        auto candidate=pending.path/("artist-reviewed-move-"+candidate_sha+".motion.json");
        WriteNew(candidate,bytes);
        auto project=pending.path/source.filename();std::string error;
        auto edit=NativeEditSession::Open(Text(project).c_str(),error);
        if(!edit)throw std::runtime_error("Private physical Project reopen rejected: "+error);
        auto changed=edit->BindReviewedOriginalMoveMotion(candidate.filename(),baseline_sha,candidate_sha,error);
        if(!changed)throw std::runtime_error("Existing native descriptor transaction rejected: "+error);
        Closure cold_gate(project);auto cold=LoadNativeProjectWithFileAccess(Text(project).c_str(),error,cold_gate);
        if(!cold)throw std::runtime_error("Cold reviewed Move Project rejected: "+error);
        auto before=J::parse(reviewed.closure.Exact(source)),after=J::parse(cold_gate.Exact(project));
        auto replacement=after.at("character").at("locomotion").at("move");
        Need(replacement.at("sha256")==candidate_sha&&replacement.at("path")==candidate.filename().string(),
             "Cold native reviewed Move binding mismatch");
        after["character"]["locomotion"]["move"]=before.at("character").at("locomotion").at("move");
        Need(after==before&&cold->character_pose_hz==12&&cold->character_walk_support&&
             cold->character_locomotion&&cold->character_binds_player&&!cold->character->garment_contacts.empty(),
             "Non-Move descriptor settings, physical or pose clock changed");
        auto old_move_rel=Text(reviewed.original.lexically_relative(reviewed.closure.root));
        for(const auto& [path,digest]:reviewed.closure.files)
            if(path!=old_move_rel&&path!=source.filename().string()){
                auto i=cold_gate.files.find(path);Need(i!=cold_gate.files.end()&&i->second==digest,"Protected Project dependency changed");
            }
        auto again=Inspect(source,clip,artist,argv[5],compatibility?&*compatibility:nullptr);Need(again.receipt==reviewed.receipt,"Reviewed source changed during Move staging");
        J receipt={{"version",1},{"kind","private_original_move_diagnostic"},{"approved_review_sha256",approval},
            {"candidate_project_sha256",Hash(cold_gate.Exact(project))},{"candidate_closure_sha256",Hash(J(cold_gate.files).dump())},
            {"candidate_move_sha256",candidate_sha},{"baseline_move_sha256",baseline_sha},
            {"project_filename",source.filename().string()},{"protected_leg_native_poses_exact",true},{"native_ozz_move_varies",true},
            {"non_move_descriptor_and_dependencies_exact",true},{"native_loader_verified",true},{"private_digest_revision",true},
            {"automatic_signing",false},{"physical_simulation_verified",false},{"visual_accepted",false},{"diagnostic_only",true}};
        if(body)receipt["body_compatibility"]=reviewed.receipt.at("body_compatibility");
        WriteNew(pending.path/"reviewed-original-move-receipt.json",receipt.dump(2)+'\n');
        Need(fs::create_directory(out),"Fresh output occupied during publish");
        std::vector<fs::path> moved;
        try{
            for(const auto& entry:fs::directory_iterator(pending.path)){
                auto dest=out/entry.path().filename();Need(!fs::exists(dest)&&!fs::is_symlink(dest),"Output changed during publication");
                fs::rename(entry.path(),dest);moved.push_back(dest);
            }
        }catch(...){for(auto i=moved.rbegin();i!=moved.rend();++i)fs::rename(*i,pending.path/i->filename());fs::remove(out);throw;}
        fs::remove(pending.path);pending.owned=false;
        std::cout<<receipt.dump(2)<<'\n';return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
