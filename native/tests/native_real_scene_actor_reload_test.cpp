#include "native_edit_session.h"
#include "native_project_files.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
constexpr std::string_view id="qa-peer-original";
namespace fs=std::filesystem;
void Require(bool good,const std::string& reason){if(!good)throw std::runtime_error(reason);}
void Inspect(const NativeProject& p)
{
    Require(p.character&&p.character_binds_player&&!p.empty_scene,"expected real primary player scene");
    std::cout<<"primary,"<<p.character_runtime_sha256<<','<<p.character_material_sha256<<','
        <<p.recipe_sha256<<','<<p.scene_runtime_sha256<<'\n';
    Require(p.additional_actors.size()<=1,"peer budget exceeded");
    for(const auto& a:p.additional_actors){
        Require(a.id==id&&a.binding.character&&!a.binding.character_binds_player,"bad cold peer identity");
        const auto& b=a.binding;
        std::cout<<"peer,"<<a.id<<','<<b.character_runtime_sha256<<','<<b.character_material_sha256
            <<','<<b.character_position[0]<<','<<b.character_position[1]<<','<<b.character_position[2]
            <<','<<a.yaw_degrees<<'\n';
    }
}
}

int main(int argc,char** argv)
{
    try {
        Require(argc>=3,"usage: PROJECT mode [peer_manifest material material_sha]");
        std::string error;auto edit=NativeEditSession::Open(argv[1],error);
        Require(bool(edit),error);
        const fs::path path=argv[1];const auto old=ReadNativeSourceFile(path);
        const std::string_view mode=argv[2];
        if(mode=="inspect"){Inspect(edit->Project());return 0;}
        const auto preflight=[](const NativeProject&,std::string& e){e="deliberate real asset preflight failure";return false;};
        std::optional<NativeEditSession> result;
        if(mode=="bind"||mode=="reject-bind"||mode=="reject-second") {
            Require(argc==6,"peer material and manifest required");
            using Asset=NativeEditSession::SceneCharacterAsset;
            using Profile=NativeEditSession::SignedActorProfile;
            Asset asset{fs::u8path(argv[3]),Profile{fs::u8path(argv[4]),argv[5]},std::nullopt};
            result=edit->BindAdditionalSceneCharacter(mode=="reject-second"?"other-peer":id,asset,
                {0.F,-.02F,1.4F},45.F,error,mode=="reject-bind"?preflight:NativeEditSession::DescriptorPreflight{});
        } else if(mode=="place"||mode=="reject-place"||mode=="reject-unknown") {
            result=edit->ConfigureAdditionalActorPlacement(mode=="reject-unknown"?"unknown":id,{.5F,-.02F,1.9F},-45.F,error,
                mode=="reject-place"?preflight:NativeEditSession::DescriptorPreflight{});
        } else if(mode=="remove")result=edit->RemoveAdditionalSceneCharacter(id,error);
        else throw std::runtime_error("unknown step");
        if(mode.starts_with("reject-")){
            Require(!result&&ReadNativeSourceFile(path)==old,"rejected edit mutated descriptor");
            if(mode=="reject-bind"||mode=="reject-place")Require(error=="deliberate real asset preflight failure",error);
            std::cout<<"rejected,"<<mode<<','<<error<<'\n';return 0;
        }
        Require(bool(result),error);
        // A new open in this process; the harness also launches separate
        // native runtime and authoring cold processes after each commit.
        auto cold=NativeEditSession::Open(argv[1],error);Require(bool(cold),error);
        Inspect(cold->Project());
        return 0;
    } catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
}
