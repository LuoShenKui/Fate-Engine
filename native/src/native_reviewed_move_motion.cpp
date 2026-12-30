#include "native_edit_session.h"
#include "native_original_motion_guard.h"
#include "native_project_files.h"
#include <picosha2.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <stdexcept>

namespace {
namespace fs=std::filesystem;
using J=nlohmann::json;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
std::string Text(const fs::path& p){auto raw=p.generic_u8string();return {raw.begin(),raw.end()};}
fs::path Local(const fs::path& root,const fs::path& ref){
    Need(!ref.empty()&&!ref.has_root_path()&&std::ranges::none_of(ref,[](const auto& p){return p.empty()||p=="."||p=="..";}),
         "Expected portable Project-local motion path");
    auto p=(root/ref).lexically_normal();
    Need(fs::canonical(p)==p&&fs::is_regular_file(fs::symlink_status(p)),"Motion must be a Project-local ordinary file");
    auto rel=p.lexically_relative(root);Need(!rel.empty()&&*rel.begin()!="..","Motion path outside Project");
    return p;
}
std::string ReadClip(const fs::path& p){
    Need(fs::file_size(p)>0&&fs::file_size(p)<=4U*1024U*1024U,"Motion file exceeds bounded read");
    return ReadNativeSourceFile(p);
}
bool SameClip(const CharacterMotionClip& a,const CharacterMotionClip& b){
    if(a.duration_seconds!=b.duration_seconds||a.tracks.size()!=b.tracks.size())return false;
    for(std::size_t i=0;i<a.tracks.size();++i){
        const auto& s=a.tracks[i];const auto& t=b.tracks[i];if(s.node!=t.node||s.keys.size()!=t.keys.size())return false;
        for(std::size_t j=0;j<s.keys.size();++j)if(s.keys[j].time_seconds!=t.keys[j].time_seconds||
            s.keys[j].local_rotation_xyzw!=t.keys[j].local_rotation_xyzw)return false;
    }
    return true;
}
bool ValidatePose(const NativeProject& old,const NativeProject& next,std::string& error){
    try{
        Need(old.character&&next.character&&old.character_locomotion&&next.character_locomotion&&
            next.character_binds_player&&next.character_runtime_sha256==old.character_runtime_sha256&&
            next.character_identity_sha256==old.character_identity_sha256&&next.character_material_sha256==old.character_material_sha256&&
            next.scene_runtime_sha256==old.scene_runtime_sha256&&next.recipe_sha256==old.recipe_sha256&&
            next.character_position==old.character_position&&next.character_pose_hz==old.character_pose_hz&&
            next.character_pose_hz_by_state==old.character_pose_hz_by_state&&next.active_fidelity==old.active_fidelity,
            "Reviewed Move changed protected actor/scene or presentation clock");
        const auto& a=*old.character_locomotion;const auto& b=*next.character_locomotion;
        Need(SameClip(a.clips[0],b.clips[0])&&SameClip(a.clips[2],b.clips[2])&&
            a.move_speed_mps==b.move_speed_mps&&a.blend_seconds==b.blend_seconds&&a.walk_cycle_meters==b.walk_cycle_meters&&
            a.move_visual_root_y_curve==b.move_visual_root_y_curve&&
            a.reviewed_move_visual_root_x_curve==b.reviewed_move_visual_root_x_curve&&a.transition_blend==b.transition_blend&&
            a.air_one_shot==b.air_one_shot&&a.clips[1].duration_seconds==b.clips[1].duration_seconds&&
            bool(a.sprint_clip)==bool(b.sprint_clip)&&bool(a.turn_steps)==bool(b.turn_steps),
            "Reviewed Move changed Idle/Air, speed, phase or transition settings");
        if(a.sprint_clip)Need(SameClip(*a.sprint_clip,*b.sprint_clip),"Sprint changed");
        if(a.turn_steps)for(std::size_t i=0;i<2;++i)Need(SameClip(a.turn_steps->at(i),b.turn_steps->at(i)),"Turn step changed");
        const auto& rig=*old.character;const auto& new_rig=*next.character;
        Need(rig.node_names==new_rig.node_names&&rig.node_parents==new_rig.node_parents&&rig.bind_local==new_rig.bind_local&&
             rig.bind_world==new_rig.bind_world&&rig.garment_contacts.size()==new_rig.garment_contacts.size()&&
             !rig.garment_contacts.empty(),"Original rest rig or Jolt garment roles changed");
        NativeCharacterMotion x,y,locomotion;
        Need(x.Initialize(rig,a.clips[1])&&y.Initialize(new_rig,b.clips[1])&&locomotion.InitializeLocomotion(new_rig,b),
             "Original Ozz Move or locomotion initialization rejected");
        unsigned changed=0;
        for(unsigned i=0;i<17;++i){
            const float t=a.clips[1].duration_seconds*static_cast<float>(i)/16.F;
            Need(x.SampleLoop(t)&&y.SampleLoop(t),"Native original Move pose sampling failed");
            auto xp=x.WorldPose(),yp=y.WorldPose();
            Need(xp.size()==rig.node_names.size()&&yp.size()==xp.size(),"Original pose palette changed");
            for(std::size_t j=0;j<xp.size();++j){
                for(const auto v:yp[j])Need(std::isfinite(v),"Nonfinite original Move pose");
                if(FateOriginalMotionGuard::Protected().contains(rig.node_names[j]))
                    Need(xp[j]==yp[j],"Actual native protected leg world pose changed");
                else if(xp[j]!=yp[j])++changed;
            }
        }
        Need(changed>0,"Reviewed Move did not alter actual native samples");
        return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
}

std::optional<NativeEditSession> NativeEditSession::BindReviewedOriginalMoveMotion(
    const fs::path& clip,std::string_view baseline_sha,std::string_view reviewed_sha,
    std::string& error,const DescriptorPreflight& prepare) const{
    try{
        Need(source_&&project_.character&&project_.character_binds_player&&project_.character_locomotion&&
             !project_.character->garment_contacts.empty()&&project_.additional_actors.empty()&&!project_.empty_scene&&
             !IsDirty()&&project_.active_fidelity==saved_fidelity_,"Open saved original physical player Project; finish other editor changes");
        auto root=fs::canonical(source_->project_path.parent_path());auto d=J::parse(source_->project_bytes);
        auto manifest=Local(root,fs::u8path(d.at("character").at("asset_manifest").get<std::string>()));
        auto meta=J::parse(ReadNativeSourceFile(manifest));
        Need(meta.at("license").at("id")=="Fate-Internal-Original"&&meta.at("license").at("redistribution")==false&&
             meta.at("runtime").at("sha256")==project_.character_runtime_sha256,"Owner-private original rig required");
        auto& move=d.at("character").at("locomotion").at("move");
        Need(move.at("sha256")==baseline_sha,"Signed source Move digest differs from artist baseline");
        auto original=Local(root,fs::u8path(move.at("path").get<std::string>())),candidate=Local(root,clip);
        auto before=ReadClip(original),after=ReadClip(candidate);
        Need(Hash(before)==baseline_sha&&Hash(after)==reviewed_sha,"Exact reviewed original Move hash mismatch");
        if(!FateOriginalMotionGuard::Validate(J::parse(before),J::parse(after),error))return std::nullopt;
        move={{"path",Text(candidate.lexically_relative(root))},{"sha256",reviewed_sha}};
        return PublishVerifiedDescriptor(d.dump(2)+'\n',error,[&](const NativeProject& next,std::string& diagnostic){
            if(Hash(ReadClip(original))!=baseline_sha||Hash(ReadClip(candidate))!=reviewed_sha){
                diagnostic="Reviewed Move changed on disk.";return false;
            }
            if(!ValidatePose(project_,next,diagnostic))return false;
            return !prepare||prepare(next,diagnostic);
        });
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
