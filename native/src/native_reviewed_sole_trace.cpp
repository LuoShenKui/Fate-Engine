#include "native_reviewed_sole_trace.h"
#include "native_support_pivot_geometry.h"
#include "scene_renderer.h"
#include "physics_world.h"
#include <bx/math.h>
#include <picosha2.h>
#include <iostream>
#include <stdexcept>

namespace
{
using J=nlohmann::json;
using P=SupportPoint;
void Require(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
bool Finite(const auto& p){return std::ranges::all_of(p,[](float v){return std::isfinite(v);});}
P Transform(const CharacterMatrix& m,P p)
{
    return {m[0]*p[0]+m[4]*p[1]+m[8]*p[2]+m[12],
        m[1]*p[0]+m[5]*p[1]+m[9]*p[2]+m[13],
        m[2]*p[0]+m[6]*p[1]+m[10]*p[2]+m[14]};
}
P Sub(P a,P b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
float Length(P p){return std::hypot(p[0],p[1],p[2]);}
CharacterMatrix Compose(const CharacterMatrix& model,const CharacterMatrix& ankle)
{
    // Both matrices are column-major; world = actual renderer model ×
    // actual published ankle. No solver matrices or camera-space override.
    CharacterMatrix world{};
    for(unsigned c=0;c<4;++c)for(unsigned r=0;r<4;++r)
        world[c*4+r]=model[r]*ankle[c*4]+model[4+r]*ankle[c*4+1]+
            model[8+r]*ankle[c*4+2]+model[12+r]*ankle[c*4+3];
    return world;
}
J Optional(const std::optional<CharacterWalkPoseSample>& s,auto member)
{return s?J((*s).*member):J(nullptr);}
J State(const std::optional<CharacterWalkPoseSample>& s)
{return s?J(static_cast<unsigned>(s->state)):J(nullptr);}
}

struct NativeReviewedSoleTrace::Impl
{
    struct Previous {unsigned frame;P local,world;};
    struct Side
    {
        SupportSkinChain chain;
        std::array<ReviewedSupportRigidMarker,3> markers;
        std::optional<Previous> previous;
    };
    const SkinnedCharacter* asset{};
    std::array<Side,2> sides;
    unsigned frames{};
    std::optional<std::uint32_t> visual_root,visual_root_parent;
    std::vector<std::array<float,2>> lateral_keys,height_keys;
};

NativeReviewedSoleTrace::NativeReviewedSoleTrace(const NativeProject& project,const NativeProjectSource& source)
{
    Require(project.character&&project.character_locomotion&&project.character_binds_player&&
        project.character_pose_hz==12&&!project.character_pose_hz_by_state&&
        project.character_locomotion->walk_cycle_meters&&project.character_walk_support,
        "reviewed sole trace requires actual signed player with fixed 12Hz exposure and reviewed pair");
    Require(!source.project_bytes.empty(),"exact loaded Project source required");
    auto candidate=std::make_unique<Impl>();
    candidate->asset=project.character.get();
    const auto character=J::parse(source.project_bytes).at("character");
    const auto& locomotion=character.at("locomotion");
    const auto move=locomotion.at("move").at("sha256").get<std::string>();
    const auto project_digest=picosha2::hash256_hex_string(source.project_bytes.begin(),source.project_bytes.end());
    for(unsigned side=0;side<2;++side)
    {
        auto& record=candidate->sides[side];
        record.chain=(*project.character_walk_support)[side];
        const auto ankle=record.chain.nodes[2];
        const auto& signed_chain=locomotion.at("walk_support").at(side?"right":"left");
        Require(record.chain.contact_pivot.has_value(),"both reviewed contact contracts required");
        const auto& raw=signed_chain.at("contact_pivot");
        Require(ParseReviewedSupportPivot(raw,*candidate->asset,ankle,move)==*record.chain.contact_pivot&&
            ValidateReviewedSupportPivotGeometry(*candidate->asset,ankle,*record.chain.contact_pivot,&record.markers),
            "loaded reviewed signed geometry does not match trace contract");
        const J contract={{"schema","fate.native.reviewed-sole-contract.v1"},{"side",side},{"actor","primary"},
            {"project_sha256",project_digest},{"character_sha256",project.character_runtime_sha256},
            {"material_sha256",project.character_material_sha256},{"move_sha256",move},
            {"window",signed_chain.at("phase")},{"contact_pivot",raw},
            {"ankle_name",candidate->asset->node_names.at(ankle)},{"ankle_node",ankle},
            {"landmark_vertices",J::array({J::array({record.markers[0].primitive,record.markers[0].vertex}),
                J::array({record.markers[1].primitive,record.markers[1].vertex}),
                J::array({record.markers[2].primitive,record.markers[2].vertex})})}};
        std::cout<<"ReviewedSoleContract,"<<contract.dump()<<'\n';
    }
    // Preserve exact old rolling v1 contract. Optional reviewed lateral root
    // gets a separate diagnostic family, not new mandatory old-schema keys.
    if(!project.character_locomotion->reviewed_move_visual_root_x_curve.empty())
    {
        const auto& names=candidate->asset->node_names;
        const auto found=std::ranges::find(names,"Fate_Root");
        Require(found!=names.end()&&std::ranges::count(names,"Fate_Root")==1,
            "reviewed visual root trace needs exact named original root");
        const auto node=static_cast<std::uint32_t>(found-names.begin());
        const auto parent=candidate->asset->node_parents.at(node);
        const CharacterMatrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const auto near_identity=[&](const CharacterMatrix& m)
        {
            if(!Finite(m))return false;
            for(unsigned i=0;i<16;++i)if(std::abs(m[i]-identity[i])>1e-5F)return false;
            return true;
        };
        Require(parent&&names.at(*parent)=="Fate_HeadRig_v01"&&
            near_identity(candidate->asset->bind_world.at(node))&&near_identity(candidate->asset->bind_world.at(*parent)),
            "reviewed visual root and armature frame does not match verified original native identity");
        candidate->visual_root=node;candidate->visual_root_parent=parent;
        candidate->lateral_keys=project.character_locomotion->reviewed_move_visual_root_x_curve;
        candidate->height_keys=project.character_locomotion->move_visual_root_y_curve;
        const auto& raw=locomotion.at("reviewed_move_visual_root_x_curve");
        Require(raw.at("move_sha256")==move&&
            raw.at("keys").get<std::vector<std::array<float,2>>>()==candidate->lateral_keys&&
            locomotion.at("move_visual_root_y_curve").get<std::vector<std::array<float,2>>>()==candidate->height_keys,
            "reviewed visual root trace requires exact loaded source curves");
        const J contract={{"schema","fate.native.reviewed-visual-root-contract.v1"},{"actor","primary"},
            {"project_sha256",project_digest},{"character_sha256",project.character_runtime_sha256},{"move_sha256",move},
            {"root_node",node},{"root_name",names.at(node)},{"parent_node",*parent},{"parent_name",names.at(*parent)},
            {"root_bind_model",candidate->asset->bind_world.at(node)},{"parent_bind_model",candidate->asset->bind_world.at(*parent)},
            {"lateral_profile",raw},{"height_curve",locomotion.at("move_visual_root_y_curve")}};
        std::cout<<"ReviewedVisualRootContract,"<<contract.dump()<<'\n';
    }
    impl_=std::move(candidate);
}
NativeReviewedSoleTrace::~NativeReviewedSoleTrace()=default;

bool NativeReviewedSoleTrace::Capture(const SceneRenderer& renderer,const PhysicsWorld& physics,const FrameInput& frame) noexcept
{
    try
    {
        auto& self=*impl_;
        Require(frame.frame==self.frames&&frame.frame<168,"missing or duplicate reviewed logical frame");
        const auto& gpu=renderer.character_;
        Require(renderer.draw_character_&&gpu.asset_==self.asset&&
            gpu.current_pose_.size()==self.asset->bind_world.size(),"actual primary published pose unavailable");
        const auto& asset=*gpu.asset_;
        CharacterMatrix model{};
        bx::mtxSRT(model.data(),1,1,1,0,renderer.character_yaw_,0,
            renderer.character_position_[0],renderer.character_position_[1],renderer.character_position_[2]);
        Require(Finite(model)&&Finite(frame.actor_feet)&&std::isfinite(frame.display_dt)&&std::isfinite(frame.speed),
            "nonfinite actual actor transform or physical state");
        for(unsigned side=0;side<2;++side)
        {
            auto& record=self.sides[side];
            const auto& chain=record.chain;
            const auto& pivot=*chain.contact_pivot;
            const auto& ankle=gpu.current_pose_.at(chain.nodes[2]);
            const auto world=Compose(model,ankle);
            Require(Finite(ankle)&&Finite(world),"actual published ankle transform nonfinite");
            std::array<P,3> markers;
            for(unsigned i=0;i<3;++i)
            {
                const auto marker=record.markers[i];
                const auto& primitive=asset.primitives.at(marker.primitive);
                const auto stream=primitive.vertex_stream;
                Require(marker.primitive<gpu.expression_weights_.size()&&gpu.expression_weights_[marker.primitive].empty()&&
                    primitive.camera_morphs.empty()&&bgfx::isValid(gpu.streams_.at(stream)),
                    "actual sole primitive is not an unchanged published base stream");
                const auto draw=std::ranges::find_if(gpu.draws_,[&](const auto& d){return d.primitive==marker.primitive;});
                Require(draw!=gpu.draws_.end()&&draw->stream==stream&&!draw->expression_stream&&!draw->camera_correction,
                    "actual sole draw has alternate geometry");
                const auto first=std::ranges::find_if(asset.primitives,[&](const auto& p){return p.vertex_stream==stream;});
                Require(first!=asset.primitives.end()&&first->skin==primitive.skin,"sole shared stream uses a different skin");
                for(const auto& g:asset.garment_contacts)if(g.stream==stream)
                {
                    Require(std::ranges::find(g.garment_indices,marker.vertex)==g.garment_indices.end(),
                        "sole marker altered by garment overlay");
                    Require(!g.under_layer||std::ranges::find(g.under_layer->outer_indices,marker.vertex)==
                        g.under_layer->outer_indices.end(),"sole marker altered by garment outer overlay");
                }
                const auto values=gpu.ReadPublishedBaseSkinPositions(marker.primitive,std::span(&marker.vertex,1));
                Require(values&&values->size()==1,"actual published rigid sole marker unavailable");
                markers[i]=Transform(model,values->front());
                // Same rigid point computed independently through the
                // renderer CPU skin kernel must match the reviewed affine.
                Require(Length(Sub(markers[i],Transform(world,pivot.landmarks[i])))<=.00051F,
                    "actual published sole marker differs from reviewed rigid affine");
            }
            J row={{"schema","fate.native.reviewed-sole-pivot.v1"},{"frame",frame.frame},{"side",side},
                {"actor","primary"},{"pose_revision",gpu.PoseRevision()},
                {"live_phase",Optional(frame.live,&CharacterWalkPoseSample::phase)},
                {"shown_phase",Optional(frame.shown,&CharacterWalkPoseSample::phase)},
                {"live_weight",Optional(frame.live,&CharacterWalkPoseSample::weight)},
                {"shown_weight",Optional(frame.shown,&CharacterWalkPoseSample::weight)},
                {"live_state",State(frame.live)},{"shown_state",State(frame.shown)},
                {"motion_state",static_cast<unsigned>(frame.motion_state)},{"grounded",frame.grounded},
                {"sprint_applied",frame.sprint_applied},{"turn_step_active",frame.turn_step_active},
                {"hitstop",frame.hitstop},{"discontinuity",frame.discontinuity},{"support_evaluated",frame.support_evaluated},
                {"eligible",frame.eligible},{"published",frame.published},{"applied",frame.applied[side]},
                {"display_dt",frame.display_dt},{"speed",frame.speed},{"actor_feet",frame.actor_feet},
                {"actor_model",model},{"ankle_pose",ankle},{"world_ankle_matrix",world},{"published_landmarks_world",markers},
                {"contact_local",nullptr},{"contact_world",nullptr},{"ground_y",nullptr},{"ground_normal",nullptr},
                {"previous_contact_local",nullptr},{"previous_contact_world",nullptr},
                {"previous_local_at_current_world",nullptr},{"same_point_delta",nullptr},{"pivot_migration",nullptr}};
            // Do NOT use applied to choose active samples: an unsolved
            // eligible support contact still needs to expose its actual drift.
            std::optional<P> local;
            if(frame.support_evaluated&&frame.eligible&&!frame.hitstop&&!frame.discontinuity&&frame.live&&frame.shown&&
                frame.display_dt>0.F&&frame.display_dt<=.05F&&
                SampleReviewedSupportContactPivot(pivot,chain.window,frame.live->phase))
                local=SampleReviewedSupportContactPivot(pivot,chain.window,frame.shown->phase);
            if(local)
            {
                const auto current=Transform(world,*local);
                row["contact_local"]=*local;row["contact_world"]=current;
                if(const auto ground=physics.ReadGroundSurfaceAt(current))
                {row["ground_y"]=ground->y;row["ground_normal"]=ground->normal;}
                if(record.previous&&record.previous->frame+1==frame.frame)
                {
                    const auto old_here=Transform(world,record.previous->local);
                    row["previous_contact_local"]=record.previous->local;
                    row["previous_contact_world"]=record.previous->world;
                    row["previous_local_at_current_world"]=old_here;
                    row["same_point_delta"]=Sub(old_here,record.previous->world);
                    row["pivot_migration"]=Sub(current,old_here);
                }
                record.previous=Impl::Previous{frame.frame,*local,current};
            }
            else record.previous.reset(); // Adjacent active sample only; every inactive row remains in trace.
            std::cout<<"ReviewedSolePivot,"<<row.dump()<<'\n';
        }
        if(self.visual_root)
        {
            const auto& root=gpu.current_pose_.at(*self.visual_root);
            const auto& parent=gpu.current_pose_.at(*self.visual_root_parent);
            const auto world=Compose(model,root);
            Require(Finite(root)&&Finite(parent)&&Finite(world),"nonfinite final renderer reviewed visual root");
            // Sampled expectations are explicitly distinct from the actual
            // final renderer matrix. No substitution/clamp; verifier measures
            // actual presented root, including held samples and transitions.
            J x=nullptr,y=nullptr;
            if(frame.shown)
            {
                x=SampleMoveVisualRootYCurve(self.lateral_keys,frame.shown->phase)*frame.shown->weight;
                y=SampleMoveVisualRootYCurve(self.height_keys,frame.shown->phase)*frame.shown->weight;
            }
            const J row={{"schema","fate.native.reviewed-visual-root-pose.v1"},{"frame",frame.frame},{"actor","primary"},
                {"pose_revision",gpu.PoseRevision()},{"shown_phase",Optional(frame.shown,&CharacterWalkPoseSample::phase)},
                {"shown_weight",Optional(frame.shown,&CharacterWalkPoseSample::weight)},{"shown_state",State(frame.shown)},
                {"published",frame.published},{"discontinuity",frame.discontinuity},{"hitstop",frame.hitstop},
                {"actor_model",model},{"parent_pose",parent},{"root_pose",root},{"root_world",world},{"actor_feet",frame.actor_feet},
                {"sampled_root_x",x},{"sampled_root_y",y}};
            std::cout<<"ReviewedVisualRootPose,"<<row.dump()<<'\n';
        }
        ++self.frames;
        return true;
    }
    catch(const std::exception& error){std::cerr<<"Reviewed sole trace failed: "<<error.what()<<'\n';return false;}
}
bool NativeReviewedSoleTrace::Finish(unsigned submitted_frames) noexcept
{
    const bool complete=impl_&&submitted_frames==168&&impl_->frames==submitted_frames;
    std::cout<<"ReviewedSoleTraceSummary,"<<J{{"frames",impl_?impl_->frames:0},{"submitted_frames",submitted_frames},
        {"rows",impl_?impl_->frames*2:0},{"complete",complete}}.dump()<<'\n';
    return complete;
}
