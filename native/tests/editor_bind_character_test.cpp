#include "native_edit_session.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string_view>

int main(int argc,char** argv)
{
    if (argc!=4 && (argc!=8 || !std::string_view(argv[3]).starts_with("peer-"))) return 1;
    std::string error;
    auto edit=NativeEditSession::Open(argv[1],error);
    if (!edit) { std::cerr << error << '\n'; return 2; }
    const auto project=std::filesystem::u8path(argv[1]);
    std::string_view mode=argv[3];
    const bool raw=mode.starts_with("raw-");
    const bool player=mode.starts_with("player-");
    if (raw) mode.remove_prefix(4);
    if (player) mode.remove_prefix(7);
    const auto append=[](const auto& path) {
        std::ofstream file(path,std::ios::binary|std::ios::app);
        return bool(file << '\n');
    };
    if (mode=="dirty" && (!edit->MoveStaticInstance("prop",{9.F,0.F,0.F},error) || !edit->IsDirty()))
        return 3;
    if (mode=="stale-project" && !append(project)) return 3;
    if (mode=="stale-recipe" && !append(project.parent_path()/"navigation.recipe.json")) return 3;
    if (mode=="drift-environment")
    {
        const auto dir=project.parent_path();
        std::filesystem::copy_file(dir/"replacement.asset.json",dir/"navigation.asset.json",
            std::filesystem::copy_options::overwrite_existing);
    }

    // Exercise the transaction API without a renderer; caller may independently
    // pass the resulting descriptor to runtime or package-closure verification.
    if(mode.starts_with("peer-"))
    {
        mode.remove_prefix(5);
        using Asset=NativeEditSession::SceneCharacterAsset;
        Asset asset{std::filesystem::u8path(argv[2]),{},{}};
        if(argc==8)
        {
            asset.material=NativeEditSession::SignedActorProfile{std::filesystem::u8path(argv[4]),argv[5]};
            asset.identity=NativeEditSession::SignedActorProfile{std::filesystem::u8path(argv[6]),argv[7]};
        }
        const auto& before=edit->Project();
        if(mode=="dirty"&&(!edit->MoveStaticInstance("prop",{9.F,0.F,0.F},error)||!edit->IsDirty()))return 30;
        if(mode=="stale-project"&&!append(project))return 31;
        if(mode=="stale-recipe"&&!append(project.parent_path()/"navigation.recipe.json"))return 31;
        const bool removing=mode.starts_with("remove");
        auto prepare=[&](const NativeProject&,std::string& diagnostic){
            if(mode=="drift-profile"||mode=="drift-manifest"||mode=="drift-payload")
            {
                const auto file=mode=="drift-profile"?asset.material->path:
                    mode=="drift-manifest"?asset.manifest:std::filesystem::path("characters/peer.glb");
                if(!append(project.parent_path()/file)){diagnostic="fixture could not change selected file";return false;}
            }
            if(mode!="refuse"&&mode!="remove-refuse")return true;
            diagnostic="simulated peer preflight refusal";return false;
        };
        const std::string_view id=mode=="invalid-id"||mode=="remove-missing"?"primary":
            mode=="existing-other"?"peer_2":"peer_1";
        std::array<float,3> pos{3.25F,1.F,0.25F};
        if(mode=="nonfinite")pos[0]=std::numeric_limits<float>::infinity();
        auto next=removing?edit->RemoveAdditionalSceneCharacter(id,error,prepare):
            edit->BindAdditionalSceneCharacter(id,asset,pos,mode=="bad-yaw"?181.F:45.F,error,prepare);
        if(mode!="success"&&mode!="remove-success")
        {
            if(next||error.empty())return 32;
            std::cout<<mode<<": "<<error<<'\n';return 0;
        }
        if(!next){std::cerr<<error<<'\n';return 33;}
        auto reopened=NativeEditSession::Open(argv[1],error);
        if(!reopened){std::cerr<<error<<'\n';return 34;}
        for(const auto* candidate:{&*next,&*reopened})
        {
            const auto& after=candidate->Project();
            if(candidate->IsDirty()||after.recipe_sha256!=before.recipe_sha256||
                after.scene_runtime_sha256!=before.scene_runtime_sha256||
                after.character_runtime_sha256!=before.character_runtime_sha256||
                after.character_material_sha256!=before.character_material_sha256||
                after.character_identity_sha256!=before.character_identity_sha256||
                after.character_motion_sha256!=before.character_motion_sha256)return 35;
            if(removing){if(!after.additional_actors.empty())return 36;continue;}
            if(after.additional_actors.size()!=1)return 37;
            const auto& peer=after.additional_actors.front();
            if(peer.id!=id||peer.yaw_degrees!=45.F||peer.binding.character_position!=pos||
                !peer.binding.character||peer.binding.character_binds_player||
                peer.binding.character_runtime_sha256.empty()||
                peer.binding.character_runtime_sha256==before.character_runtime_sha256||
                peer.binding.character_material_sha256!=(asset.material?asset.material->sha256:std::string{})||
                peer.binding.character_identity_sha256!=(asset.identity?asset.identity->sha256:std::string{}))return 38;
        }
        std::cout<<(removing?"Peer removed, source assets retained and cold reopen succeeded.\n":
            "Independent signed scene character bound and cold reopen succeeded.\n");
        return 0;
    }

    if (mode=="inspect-motion-paths")
    {
        const auto paths=edit->PlayerMotionPaths();
        if (!paths) { std::cout << "unbound\n"; return 0; }
        for (const auto& name:paths->locomotion) std::cout << name << '\n';
        std::cout << "sprint=" << paths->sprint << '\n';
        return 0;
    }

    if (mode=="inspect-retarget")
    {
        const auto& p=edit->Project();
        if (!p.character || !p.character_locomotion) return 10;
        const auto& clip=p.character_locomotion->clips[1];
        NativeCharacterMotion motion;
        if (clip.tracks.size()!=22 || !motion.Initialize(*p.character,clip) || !motion.SampleLoop(0.F)) return 11;
        const auto initial=motion.WorldPose();
        const std::vector<CharacterMatrix> base(initial.begin(),initial.end());
        const std::array<std::string_view,7> names{"J_Bip_C_Head","J_Bip_L_Hand","J_Bip_R_Hand",
            "J_Bip_L_LowerLeg","J_Bip_R_LowerLeg","J_Bip_L_Foot","J_Bip_R_Foot"};
        for (const auto name:names)
        {
            const auto& list=p.character->node_names;
            const auto found=std::find(list.begin(),list.end(),name);
            if (found==list.end()) return 12;
            const auto node=static_cast<std::size_t>(found-list.begin());
            float max_delta=0.F;
            for (int frame=1;frame<32;++frame)
            {
                if (!motion.SampleLoop(clip.duration_seconds*frame/32.F)) return 13;
                for (int j=0;j<16;++j)
                    max_delta=std::max(max_delta,std::abs(motion.WorldPose()[node][j]-base[node][j]));
            }
            if (!(max_delta>0.01F) || !std::isfinite(max_delta)) return 14;
            std::cout << name << " node=" << node << " max-pose-delta=" << max_delta << '\n';
        }
        return 0;
    }
    if (mode.starts_with("motion-"))
    {
        mode.remove_prefix(7);
        const bool retarget=mode=="retarget";
        const std::array<std::filesystem::path,3> paths{"idle.motion.json",
            std::filesystem::u8path(argv[2]),"air.motion.json"};
        auto next = edit->ConfigurePlayerLocomotion(paths,mode=="invalid-speed" ? -1.F : 2.2F,0.15F,error,
            [&](const NativeProject&,std::string& diagnostic) {
                if (mode!="refuse-preview") return true;
                diagnostic="simulated preview refusal";
                return false;
            });
        if (mode!="success" && !retarget)
        {
            if (next || error.empty()) return 8;
            std::cout << error << '\n';
            return 0;
        }
        auto reopened=NativeEditSession::Open(argv[1],error);
        if (!next || !reopened || !next->Project().character_locomotion ||
            !reopened->Project().character_locomotion ||
            !reopened->Project().character_binds_player ||
            reopened->Project().character_runtime_sha256!=edit->Project().character_runtime_sha256 ||
            reopened->Project().recipe_sha256!=edit->Project().recipe_sha256 ||
            (retarget ? reopened->Project().character_locomotion->clips[1].tracks.size()!=22 :
                reopened->Project().character_locomotion->clips[1].tracks.front().keys.size()!=2))
        {
            std::cerr << "Motion save/reopen did not preserve the expected rig, Recipe and keys: " << error << '\n';
            return 9;
        }
        std::cout << "Verified complete Ozz motion set saved and reopened.\n";
        return 0;
    }

    constexpr std::array<float,3> position{2.125F,1.F,0.25F};
    auto target=position;
    if (mode=="nonfinite") target[0]=std::numeric_limits<float>::infinity();
    const auto prepare=[&](const NativeProject&,std::string& diagnostic) {
        if (mode!="renderer-refuses") return true;
        diagnostic="simulated renderer refusal";
        return false;
    };
    NativeEditSession::AssetImportMetadata metadata{
        "Original Rig","Fate fixture","Repository synthetic fixture","MIT",true,true,true,true
    };
    if (mode=="no-rights") metadata.license_id.clear();
    if (mode=="restricted") metadata.redistribution=false;
    const bool real_cc0=raw && mode=="retarget";
    if (real_cc0)
    {
        metadata={"VRoid acceptance rig","pixiv Inc.",
            "https://vroid.pixiv.help/hc/en-us/sections/360000364962","CC0-1.0",true,true,true,true};
        mode="success";
    }
    const auto path=std::filesystem::u8path(argv[2]);
    auto next=player ? edit->AssignCharacterToPlayer(error,prepare) :
        raw ? edit->ImportFirstCharacter(path,metadata,target,error,prepare) :
        edit->BindFirstCharacter(path,target,error,prepare);
    if (mode!="success" && mode!="restricted")
    {
        if (next || error.empty() || (mode=="dirty" && !edit->IsDirty())) return 4;
        std::cout << mode << ": " << error << '\n';
        return 0;
    }
    if (!next)
    {
        std::cerr << error << '\n';
        return 5;
    }
    auto reopened=NativeEditSession::Open(argv[1],error);
    for (const auto* candidate : {&*next,reopened ? &*reopened : nullptr})
    {
        if (!candidate) { std::cerr << error << '\n'; return 6; }
        const auto& loaded=candidate->Project();
        if (!loaded.character || loaded.character_position!=(player ? std::array<float,3>{} : position) ||
            loaded.character_binds_player!=player ||
            (player && (!loaded.player_spawn || loaded.player_spawn!=edit->Project().player_spawn ||
                loaded.character_runtime_sha256!=edit->Project().character_runtime_sha256)) ||
            loaded.character_runtime_sha256.empty() || loaded.scene_runtime_sha256!=edit->Project().scene_runtime_sha256 ||
            loaded.recipe_sha256!=edit->Project().recipe_sha256 || candidate->IsDirty()) return 7;
    }
    if (player) std::cout << "Existing rig assigned to player at saved Recipe spawn and reopened.\n";
    else std::cout << "Cooked character placed and reopened with exact XYZ, rig, scene role and unchanged Recipe.\n";
}
