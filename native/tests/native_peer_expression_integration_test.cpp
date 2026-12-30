#include "native_edit_session.h"
#include "native_original_character_cook.h"
#include "native_project_files.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace
{
namespace fs=std::filesystem;
void Require(bool ok,const std::string& what)
{
    if(!ok)throw std::runtime_error(what);
}
const SkinnedPrimitive& Face(const SkinnedCharacter& asset)
{
    const auto p=std::ranges::find_if(asset.primitives,[&](const auto& v){
        return asset.node_names.at(v.node)=="Fate_AuthoredFace";
    });
    Require(p!=asset.primitives.end(),"Authored face missing");
    return *p;
}
}

int main(int argc,char** argv)
{
    try
    {
        if(argc!=11)return 1;
        const auto project=fs::u8path(argv[1]),root=project.parent_path();
        std::string error;
        auto edit=NativeEditSession::Open(argv[1],error);
        Require(bool(edit),error);
        auto first=edit->BindFirstCharacter(fs::u8path(argv[2]),{1,1,1},error);
        Require(bool(first),error);
        const auto primary=first->Project().character_runtime_sha256;
        const auto before=ReadNativeSourceFile(project),recipe=first->Project().recipe_sha256;
        using Asset=NativeEditSession::SceneCharacterAsset;
        using Profile=NativeEditSession::SignedActorProfile;
        Asset positive{fs::u8path(argv[3]),Profile{fs::u8path(argv[4]),argv[5]},Profile{fs::u8path(argv[6]),argv[7]}};
        Asset negative{fs::u8path(argv[8]),positive.material,Profile{fs::u8path(argv[9]),argv[10]}};

        auto rejected=first->BindAdditionalSceneCharacter("peer_1",negative,{2,1,1},45,error);
        Require(!rejected&&error.find("overlaps dynamic")!=std::string::npos,
            "Overlapping nonzero identity was not rejected specifically: "+error);
        Require(ReadNativeSourceFile(project)==before,"Failed identity published descriptor");
        std::cout<<"Combined source rejects overlapping nonzero identity atomically\n";

        auto bound=first->BindAdditionalSceneCharacter("peer_1",positive,{2,1,1},45,error);
        Require(bool(bound),error);
        auto reopened=NativeEditSession::Open(argv[1],error);
        Require(bool(reopened),error);
        const NativeProject& loaded=reopened->Project();
        Require(loaded.character_runtime_sha256==primary&&loaded.recipe_sha256==recipe&&loaded.additional_actors.size()==1,
            "Primary or Recipe changed");
        const auto& binding=loaded.additional_actors.front().binding;
        Require(binding.character_identity_sha256==argv[7]&&binding.character&&binding.character->expressions.size()==2,
            "Peer identity or expressions lost");
        const auto raw=ReadNativeSourceFile(root/"characters/expr.glb");
        auto base=LoadSkinnedCharacterBytes(raw,error);
        Require(bool(base),error);
        const auto& peer=*binding.character;
        const auto& p=Face(peer);
        const auto& neutral=Face(*base);
        Require(peer.vertex_streams[p.vertex_stream].size()==9,"Wrong fixture size");
        Require(peer.vertex_streams[p.vertex_stream][6].position!=base->vertex_streams[neutral.vertex_stream][6].position,
            "Nonzero static identity was not applied");

        NativeProject cook_project;
        static_cast<NativeActorBinding&>(cook_project)=binding;
        auto baked=CookOriginalCharacterGlb(cook_project,raw,error);
        Require(bool(baked),error);
        auto cooked=LoadSkinnedCharacterBytes(baked->glb,error);
        Require(bool(cooked),error);
        const auto& cp=Face(*cooked);
        Require(cp.morph_targets.size()==2,"Static target not compacted");
        // Exercise the data contract independent of routing, animation cadence,
        // renderer or character art quality: both channels must evaluate to the
        // same geometry before and after the nonzero identity has been baked.
        for(float blink:{0.F,.25F,.5F,1.F})for(float smile:{0.F,.5F,1.F})
        {
            const std::array mix{CharacterExpressionAmount{"blink",blink},CharacterExpressionAmount{"smile",smile}};
            auto w=CharacterExpressionWeights(peer,p,mix),cw=CharacterExpressionWeights(*cooked,cp,mix);
            Require(w&&cw&&*w==std::vector<float>{0,blink,smile}&&*cw==std::vector<float>{blink,smile},
                "Expression indices wrong");
            for(std::size_t i=0;i<9;++i)
            {
                auto x=BlendCharacterVertex(peer,p,i,*w),y=BlendCharacterVertex(*cooked,cp,i,*cw);
                Require(x&&y&&x->position==y->position&&x->normal==y->normal,"Cold peer and cooked blend differ");
            }
        }
        auto removed=reopened->RemoveAdditionalSceneCharacter("peer_1",error);
        Require(bool(removed),error);
        Require(ReadNativeSourceFile(project)==before,"Removal altered saved descriptor baseline");
        std::cout<<"Combined peer signed nonzero identity, 12 blink/smile samples with exact cooked index compaction, and removal passed\n";
        return 0;
    }
    catch(const std::exception& e)
    {
        std::cerr<<e.what()<<'\n';return 2;
    }
}
