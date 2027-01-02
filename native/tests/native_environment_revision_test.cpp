#include "native_environment_revision_fixture_guard.h"

using namespace fate::test::environment_revision;
int main(int argc,char** argv){
 try {
    Need(argc==3||argc==4||argc==6,"Exact disposable fixture, inventory pin and optional review/stale mode.");
    const auto fixture=VerifyFixture(argv[1],argv[2]);
    const auto& [p,root,recipe,descriptor,recipe_before]=fixture;
    std::string error;
    auto edit=NativeEditSession::Open(argv[1],error);Need(bool(edit),error);
    const auto& old=edit->Project();
    Need(!edit->IsDirty()&&old.character&&old.additional_actors.size()==1&&old.static_instances.size()==1&&
         old.bricks.size()==2&&old.bricks[1].trigger_zone&&old.bricks[1].trigger_zone->enter_door=="door_ui"&&
         old.fidelity_profiles.size()==3,"Actual composed local source with primary/peer/prop/door/trigger/Fidelity.");
    auto current=edit->CurrentEnvironmentRevision(error);Need(bool(current),error);
    const auto same_disk=[&](){return ReadNativeSourceFile(p)==descriptor&&ReadNativeSourceFile(recipe)==recipe_before;};
    if(argc==4){
        Need(std::string_view(argv[3])=="review","Exact read-only review mode.");
        auto r=edit->ReviewEnvironmentRevision("candidate/navigation.asset.json",error);Need(bool(r)&&same_disk(),error);
        std::cout<<"EnvironmentReviewed,"<<r->manifest_sha256<<','<<r->runtime_sha256<<'\n';return 0;
    }
    if(argc==6){
        Need(std::string_view(argv[3])=="stale","Exact externally stale fixture mode.");
        NativeEditSession::EnvironmentRevision reviewed{"candidate/navigation.asset.json",argv[4],argv[5]};
        Need(!edit->ReplaceReviewedEnvironment(*current,reviewed,error)&&error.find("stale")!=std::string::npos&&same_disk(),
             "Exact prior reviewed token must refuse changed candidate bytes.");
        std::cout<<"EnvironmentStaleRefused\n";return 0;
    }
    const auto original_positions=old.geometry.positions;const auto original_triangles=old.geometry.triangles;
    const auto original_colors=old.geometry.color_ranges;
    const auto original_collision=std::vector<float>(old.geometry.CollisionPositions().begin(),old.geometry.CollisionPositions().end());
    const auto original_indices=std::vector<int>(old.geometry.CollisionTriangles().begin(),old.geometry.CollisionTriangles().end());
    const auto original_partitions=std::vector<std::size_t>(old.geometry.CollisionPartitions().begin(),old.geometry.CollisionPartitions().end());
    const auto exact_composed=[&](const NativeProject& q){
        return q.geometry.positions==original_positions&&q.geometry.triangles==original_triangles&&
            std::ranges::equal(q.geometry.CollisionPositions(),original_collision)&&
            std::ranges::equal(q.geometry.CollisionTriangles(),original_indices)&&
            std::ranges::equal(q.geometry.CollisionPartitions(),original_partitions)&&q.static_instances==old.static_instances&&
            q.character_runtime_sha256==old.character_runtime_sha256&&q.additional_actors.size()==1&&
            q.additional_actors[0].id==old.additional_actors[0].id&&
            q.additional_actors[0].binding.character_runtime_sha256==old.additional_actors[0].binding.character_runtime_sha256&&
            q.additional_actors[0].binding.character_position==old.additional_actors[0].binding.character_position&&
            q.bricks.size()==2&&q.bricks[1].trigger_zone&&q.bricks[1].trigger_zone->enter_door=="door_ui"&&
            q.recipe_sha256==old.recipe_sha256&&q.active_fidelity==old.active_fidelity;
    };
    auto reviewed=edit->ReviewEnvironmentRevision("candidate/navigation.asset.json",error);
    Need(bool(reviewed)&&same_disk(),error);
    Need(!edit->ReviewEnvironmentRevision("collision/navigation.asset.json",error)&&error.find("collision")!=std::string::npos&&same_disk(),"Actual collision-changing candidate refused.");
    Need(!edit->ReviewEnvironmentRevision("tamper/navigation.asset.json",error)&&same_disk(),"Actual wrong payload SHA refused.");
    Need(!edit->ReviewEnvironmentRevision("license/navigation.asset.json",error)&&same_disk(),"Actual metadata/rights change refused.");
    Need(!edit->ReviewEnvironmentRevision("actor/actor.asset.json",error)&&same_disk(),"CharacterAsset refused.");
    Need(!edit->ReviewEnvironmentRevision("../outside.asset.json",error)&&same_disk(),"Path escape refused.");
    if(fs::is_symlink(fs::symlink_status(root/"candidate-link.asset.json")))
        Need(!edit->ReviewEnvironmentRevision("candidate-link.asset.json",error)&&same_disk(),"Symlink refused.");
    auto stale=*reviewed;stale.manifest_sha256=std::string(64,'0');
    Need(!edit->ReplaceReviewedEnvironment(*current,stale,error)&&same_disk()&&exact_composed(edit->Project()),"False candidate receipt refused.");
    bool saw_preflight=false;
    Need(!edit->ReplaceReviewedEnvironment(*current,*reviewed,error,[&](const NativeProject& q,std::string& why){
        saw_preflight=exact_composed(q)&&q.geometry.color_ranges!=original_colors;
        why="Explicit renderer preflight refusal";return false;
    })&&saw_preflight&&error=="Explicit renderer preflight refusal"&&same_disk()&&exact_composed(edit->Project()),
       "Candidate actual decoder reached preflight; refusal left descriptor and active session exact.");
    Need(edit->PreviewFidelity(1)&&!edit->ReviewEnvironmentRevision(reviewed->manifest,error)&&same_disk(),"Unsaved Fidelity preview refused.");
    edit=NativeEditSession::Open(argv[1],error);Need(bool(edit),error);
    Need(edit->PreviewSceneWind({.1F,0.F,0.F})&&!edit->ReplaceReviewedEnvironment(*current,*reviewed,error)&&same_disk(),"Unsaved wind draft refused.");
    edit=NativeEditSession::Open(argv[1],error);Need(bool(edit),error);
    Need(edit->SetSceneWind(std::array<float,3>{.1F,0.F,0.F})&&edit->IsDirty()&&!edit->ReplaceReviewedEnvironment(*current,*reviewed,error)&&same_disk(),"Dirty Recipe refused.");
    Need(edit->Undo(&error)&&!edit->IsDirty()&&!edit->ReplaceReviewedEnvironment(*current,*reviewed,error)&&same_disk(),"Clean but nonempty redo history refused.");
    edit=NativeEditSession::Open(argv[1],error);Need(bool(edit)&&edit->SelectStep(1),error);
    const auto expect_actor=edit->Project().character_runtime_sha256;
    const auto selection=edit->SelectedStep();
    // Rebind in place, then reverse explicitly with the exact old token.
    auto next=edit->ReplaceReviewedEnvironment(*current,*reviewed,error);
    Need(bool(next)&&!next->IsDirty()&&next->SelectedStep()==selection&&next->Project().character_runtime_sha256==expect_actor&&
         next->Project().scene_runtime_sha256==reviewed->runtime_sha256&&next->Project().geometry.color_ranges!=original_colors&&
         ReadNativeSourceFile(p)!=descriptor&&ReadNativeSourceFile(recipe)==recipe_before, error);
    Need(std::ranges::equal(next->Project().geometry.CollisionPositions(),original_collision)&&
         std::ranges::equal(next->Project().geometry.CollisionTriangles(),original_indices)&&
         std::ranges::equal(next->Project().geometry.CollisionPartitions(),original_partitions),"Actual replacement collision unchanged.");
    auto cold=NativeEditSession::Open(argv[1],error);Need(bool(cold)&&cold->CurrentEnvironmentRevision(error)==reviewed&&
         cold->Project().geometry.color_ranges==next->Project().geometry.color_ranges,"Actual cold replacement.");
    auto reversed=cold->ReplaceReviewedEnvironment(*reviewed,*current,error);
    Need(bool(reversed)&&reversed->Project().geometry.color_ranges==original_colors&&reversed->Project().scene_runtime_sha256==current->runtime_sha256&&
        ReadNativeSourceFile(recipe)==recipe_before,"Actual exact old revision restored.");
    auto redo=reversed->ReplaceReviewedEnvironment(*current,*reviewed,error);
    Need(bool(redo)&&redo->Project().scene_runtime_sha256==reviewed->runtime_sha256&&
        redo->Project().geometry.color_ranges==next->Project().geometry.color_ranges&&
        ReadNativeSourceFile(recipe)==recipe_before,"Actual exact reviewed revision reapplied.");
    std::cout<<"EnvironmentVisualRevision,"<<current->runtime_sha256<<','<<reviewed->runtime_sha256
             <<",collision-positions="<<original_collision.size()<<",indices="<<original_indices.size()
             <<",partitions="<<original_partitions.size()<<"; exact collision and visual color change, review/restore/reapply/cold, no checkpoint migration\n";
    return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
