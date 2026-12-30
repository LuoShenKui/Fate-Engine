#include "native_bundle.h"
#include "native_original_character_cook.h"
#include "native_project.h"
#include "native_project_files.h"
#include "character_facial_presentation.h"

#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <ranges>
#include <stdexcept>

namespace
{
using J=nlohmann::ordered_json;
namespace fs=std::filesystem;
void Require(bool condition,const char* diagnostic)
{if(!condition)throw std::runtime_error(diagnostic);}
template<class Bytes>std::string Digest(const Bytes& bytes)
{return picosha2::hash256_hex_string(bytes.begin(),bytes.end());}
std::string JsonDigest(const J& value){return Digest(value.dump());}

J Snapshot(const NativeProject& project)
{
    Require(bool(project.character)&&bool(project.character_motion),"A signed character and external motion are required.");
    const auto& actor=*project.character;
    J rig=J::array();
    for(const auto& skin:actor.skins)
        for(const auto& joint:skin)
        {
            J ancestry=J::array();
            for(std::optional<std::uint32_t> n=joint.node;n;n=actor.node_parents[*n])
                ancestry.push_back({{"name",actor.node_names[*n]},{"local",actor.bind_local[*n]},{"world",actor.bind_world[*n]}});
            rig.push_back({{"ancestry",std::move(ancestry)},{"inverse_bind",joint.inverse_bind}});
        }
    Require(!rig.empty(),"No skinned joint data.");
    NativeCharacterMotion motion;
    Require(motion.Initialize(actor,*project.character_motion),"Actual Ozz motion initialization failed.");
    J poses=J::array();
    for(float time:{0.F,.125F,.25F,.5F,.75F})
    {
        Require(motion.SampleLoop(time),"Actual Ozz motion sample failed.");
        J pose=J::array();
        for(const auto& skin:actor.skins)
            for(const auto& joint:skin)pose.push_back(motion.WorldPose()[joint.node]);
        poses.push_back(std::move(pose));
    }
    Require(poses.front()!=poses[3],"Motion positive control did not move skeleton.");
    J face_fields=J::object();
    for(const auto& material:actor.materials)
        if(material.face_field)
            face_fields[material.name]=Digest(actor.images.at(material.face_field->image).encoded);
    Require(!face_fields.empty(),"Signed face field was not imported.");
    J expressions=J::object(),samples=J::object();
    std::size_t moved=0;
    for(const auto& expression:actor.expressions)
    {
        J binds=J::array();
        for(const auto& binding:expression.binds)
            for(const auto& primitive:actor.primitives)
                if(primitive.mesh==binding.mesh)
                    binds.push_back({{"node",actor.node_names[primitive.node]},
                        {"target",primitive.morph_targets.at(binding.target).name},{"weight",binding.weight}});
        Require(!binds.empty(),"An expression has no decoded primitive target.");
        expressions[expression.id]=std::move(binds);
    }
    if(!expressions.empty())
    {
        Require(bool(project.character_facial_presentation),"Authored expressions lost signed presentation binding.");
        for(const auto& primitive:actor.primitives)
        {
            if(!std::ranges::any_of(actor.expressions,[&](const auto& expression){
                return std::ranges::any_of(expression.binds,[&](const auto& bind){return bind.mesh==primitive.mesh;});
            }))continue;
            J frames=J::array();
            for(double time:{0.,.94,1.0,1.05,1.14,1.3})
            {
                const auto mix=SampleFacialPresentation(*project.character_facial_presentation,time);
                auto weights=CharacterExpressionWeights(actor,primitive,mix);
                Require(bool(weights),"Expression samples did not resolve authored morph targets.");
                J frame=J::array();
                for(std::size_t i=0;i<actor.vertex_streams[primitive.vertex_stream].size();++i)
                {
                    const auto vertex=BlendCharacterVertex(actor,primitive,i,*weights);
                    Require(bool(vertex),"Expression vertex did not decode.");
                    const auto& neutral=actor.vertex_streams[primitive.vertex_stream][i];
                    moved+=vertex->position!=neutral.position;
                    frame.push_back({{"position",vertex->position},{"normal",vertex->normal?J(*vertex->normal):J(nullptr)},
                        {"joints",vertex->joints},{"weights",vertex->weights}});
                }
                frames.push_back(JsonDigest(frame));
            }
            samples[actor.node_names[primitive.node]]=std::move(frames);
        }
        Require(moved>0,"Authored blink did not move any decoded vertex.");
    }
    return {{"scene",project.scene_runtime_sha256},{"recipe",project.recipe_sha256},
        {"character",project.character_runtime_sha256},{"material",project.character_material_sha256},
        {"motion",project.character_motion_sha256},{"skin_joint_count",rig.size()},
        {"rig_sha256",JsonDigest(rig)},{"motion_pose_sha256",JsonDigest(poses)},{"face_fields",face_fields},
        {"expressions",expressions},{"expression_samples",samples},{"moved_expression_samples",moved}};
}
NativeProject Load(const char* path)
{
    std::string error;
    auto project=LoadNativeProject(path,error);
    if(!project)throw std::runtime_error(error);
    return std::move(*project);
}
}

int main(int argc,char** argv)
{
    try
    {
        const std::string_view mode=argc>1?argv[1]:"";
        if(mode=="--check-bundle"&&argc==2)
        {
            // The staged test executable is named fate_native_room only to
            // exercise the existing packager entry path. No gameplay or GPU.
            NativeBundle bundle(fs::canonical(argv[0]).parent_path().parent_path());
            const auto project=bundle.ProjectPath().u8string();
            std::string error;
            auto loaded=LoadNativeProjectWithFileAccess(reinterpret_cast<const char*>(project.c_str()),error,bundle);
            if(!loaded)throw std::runtime_error(error);
            bundle.CheckProjectClosure();
            std::cout<<Snapshot(*loaded).dump()<<'\n';
            return 0;
        }
        if(mode=="inspect"&&argc==3)
        {std::cout<<Snapshot(Load(argv[2])).dump()<<'\n';return 0;}
        if(mode=="cook"&&argc==5)
        {
            auto saved=Load(argv[2]);
            // Exact signed source bytes pass through the original native cook,
            // distinct from the production physical Project cook transaction.
            const auto raw=ReadNativeSourceFile(fs::u8path(argv[3]));
            std::string error;
            auto cooked=CookOriginalCharacterGlb(saved,raw,error);
            if(!cooked)throw std::runtime_error(error);
            Require(!fs::exists(argv[4]),"Cook test output already exists.");
            std::ofstream out(argv[4],std::ios::binary);
            out.write(cooked->glb.data(),static_cast<std::streamsize>(cooked->glb.size()));out.close();
            Require(bool(out),"Cook test write failed.");
            std::cout<<J{{"source_asset_sha256",cooked->source_asset_sha256},
                {"source_identity_sha256",cooked->source_identity_sha256},{"cooked_asset_sha256",cooked->cooked_sha256}}.dump()<<'\n';
            return 0;
        }
        return 1;
    }
    catch(const std::exception& e)
    {std::cerr<<e.what()<<'\n';return 2;}
}
