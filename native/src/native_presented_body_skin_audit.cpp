#include "native_presented_body_skin_audit.h"
#include "native_original_skin_audit.h"
#include "scene_renderer.h"
#include <picosha2.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <ranges>

using namespace fate::qa::original_skin;
struct NativePresentedBodySkinAudit::Impl
{
    Geometry geo;
    const SkinnedCharacter* asset;
    std::filesystem::path directory;
    J dump;
    explicit Impl(const NativeProject& p):geo(*p.character),asset(p.character.get()){}
};

NativePresentedBodySkinAudit::NativePresentedBodySkinAudit(const NativeProject& project,const NativeProjectSource& source,
    const char* output_directory)
{
    Require(project.character&&project.character_locomotion&&project.character_binds_player,"actual original bound player required");
    Require(!source.project_bytes.empty()&&output_directory&&*output_directory,"actual signed loaded Project bytes and new output directory required");
    auto candidate=std::make_unique<Impl>(project);
    const auto character=J::parse(source.project_bytes).at("character");
    const auto move=character.at("locomotion").at("move").at("sha256");
    const auto project_digest=picosha2::hash256_hex_string(source.project_bytes.begin(),source.project_bytes.end());
    candidate->dump={{"schema","fate.native.original-presented-body-audit.v1"},
        {"character_sha256",project.character_runtime_sha256},{"material_sha256",project.character_material_sha256},
        {"project_sha256",project_digest},{"signed_move_sha256",move},
        {"pose_source","actual CharacterGpu published matrices / same renderer CPU skin position path"},
        {"scope","actual final held/blended/IK body primitive geometry immediately before normal viewport submission; no GPU readback"},
        {"phase_semantics","logical_frame / 167; NOT authored Move phase"},{"samples",J::array()}};
    candidate->dump.update(candidate->geo.Fields());
    candidate->directory=std::filesystem::u8path(output_directory);
    // A fresh directory is reserved atomically. Never replace existing proof
    // or project bytes. Its private contents belong to the calling QA process.
    Require(std::filesystem::create_directory(candidate->directory),"capture directory must be new with existing parent");
    std::filesystem::permissions(candidate->directory,std::filesystem::perms::owner_all,std::filesystem::perm_options::replace);
    impl_=std::move(candidate);
}
NativePresentedBodySkinAudit::~NativePresentedBodySkinAudit()=default;

bool NativePresentedBodySkinAudit::Capture(const SceneRenderer& renderer,unsigned logical_frame,unsigned live_motion_state,
    std::array<float,4> live_blend_weights,bool grounded) noexcept
{
    if(!std::ranges::binary_search(frames,logical_frame))return true;
    try
    {
        auto& self=*impl_;
        auto& samples=self.dump.at("samples");
        Require(samples.size()<frames.size()&&logical_frame==frames[samples.size()],"missing or duplicate expected submitted frame");
        const auto& gpu=renderer.character_;
        Require(renderer.draw_character_&&gpu.asset_==self.asset,"submitted primary asset differs from signed diagnostic");
        const auto& asset=*gpu.asset_;
        const auto& body=asset.primitives.at(self.geo.primitive);
        const auto stream=body.vertex_stream;
        const auto& source=asset.vertex_streams.at(stream);
        const auto pose=std::span<const CharacterMatrix>(gpu.current_pose_);
        Require(pose.size()==asset.bind_world.size()&&bgfx::isValid(gpu.streams_.at(stream)),"no actual published body stream/pose");
        // Only audit the exact CPU base-stream path. Fail explicitly rather
        // than ignore an active alternate expression/camera/body overlay.
        Require(self.geo.primitive<gpu.expression_weights_.size()&&gpu.expression_weights_[self.geo.primitive].empty(),"active body expression stream unsupported");
        Require(body.camera_morphs.empty(),"body camera morph unsupported");
        const auto draw=std::ranges::find_if(gpu.draws_,[&](const auto& d){return d.primitive==self.geo.primitive;});
        Require(draw!=gpu.draws_.end()&&draw->stream==stream&&!draw->expression_stream&&!draw->camera_correction,
            "body draw missing or alternate camera/expression geometry unsupported");
        const auto first=std::ranges::find_if(asset.primitives,[&](const auto& p){return p.vertex_stream==stream;});
        Require(first!=asset.primitives.end()&&first->skin==body.skin,"shared body stream uses a different skin");
        for(const auto& g:asset.garment_contacts)if(g.stream==stream)
        {
            const auto overlaps=[&](const auto& indices){return std::ranges::any_of(indices,[&](auto i){return std::ranges::binary_search(self.geo.indices,i);});};
            Require(!overlaps(g.garment_indices),"body stream modified through garment overlay");
            Require(!g.under_layer||!overlaps(g.under_layer->outer_indices),"body stream modified through outer garment overlay");
        }
        const auto& cached=gpu.bind_points_.at(stream);
        // Evaluate with the renderer's exact CPU kernel in the renderer TU;
        // editor/Jolt may use different FP ISA flags. No GPU readback claimed.
        const auto published=gpu.ReadPublishedBaseSkinPositions(self.geo.primitive,self.geo.indices);
        Require(bool(published),"final published body skin position unavailable");
        std::vector<V> positions;
        positions.reserve(published->size());
        for(const auto& p:*published)positions.push_back(Read(p));
        const auto index=static_cast<unsigned>(samples.size());
        auto sample=self.geo.Sample(index,static_cast<float>(logical_frame)/167.F,pose,positions);
        sample["logical_frame"]=logical_frame;
        sample["pose_revision"]=gpu.PoseRevision();
        sample["published_pose_matrices"]=gpu.current_pose_;
        sample["live_motion_state"]=live_motion_state; // live state, distinct from held published matrices
        sample["live_blend_weights"]=live_blend_weights;
        sample["grounded"]=grounded;
        sample["position_kernel"]=cached.size()==source.size()?"SkinCharacterBindPoint":"SkinPosition";
        std::cout<<"PresentedBodySkin,"<<logical_frame<<','<<gpu.PoseRevision()<<','<<live_motion_state<<','<<grounded<<','
            <<sample.at("inverted").size()<<'\n';
        samples.push_back(std::move(sample));
        return true;
    }
    catch(const std::exception& error){std::cerr<<"PresentedBodySkin capture failed: "<<error.what()<<'\n';return false;}
}

bool NativePresentedBodySkinAudit::Finish(unsigned submitted_frames) noexcept
{
    try
    {
        auto& self=*impl_;
        Require(submitted_frames==168&&self.dump.at("samples").size()==frames.size(),"incomplete actual native smoke frame sequence");
        self.dump["submitted_frames"]=submitted_frames;
        const auto staged=self.directory/"snapshot.pending";
        Require(!std::filesystem::exists(staged)&&!std::filesystem::exists(self.directory/"snapshot.json"),"capture output unexpectedly exists");
        std::ofstream output(staged,std::ios::binary);
        output<<self.dump.dump()<<'\n';output.close();Require(bool(output),"write final presented proof");
        std::filesystem::rename(staged,self.directory/"snapshot.json");
        return true;
    }
    catch(const std::exception& error){std::cerr<<"PresentedBodySkin finish failed: "<<error.what()<<'\n';return false;}
}
