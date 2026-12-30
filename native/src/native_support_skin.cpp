#include "native_support_skin.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <numbers>

namespace
{
using P = SupportPoint;
P Add(P a,P b) { return {a[0]+b[0],a[1]+b[1],a[2]+b[2]}; }
P Sub(P a,P b) { return {a[0]-b[0],a[1]-b[1],a[2]-b[2]}; }
P Scale(P p,float t) { return {p[0]*t,p[1]*t,p[2]*t}; }
P Cross(P a,P b) { return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]}; }
float Dot(P a,P b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
float Length(P p) { return std::hypot(p[0],p[1],p[2]); }
P Pos(const CharacterMatrix& m) { return {m[12],m[13],m[14]}; }
P Yaw(P p,float c,float s) { return {c*p[0]-s*p[2],p[1],s*p[0]+c*p[2]}; }

bool ValidPivotBasis(const CharacterMatrix& m)
{
    if(!std::ranges::all_of(m,[](float v){return std::isfinite(v);})||
        std::abs(m[3])>1e-5F||std::abs(m[7])>1e-5F||std::abs(m[11])>1e-5F||std::abs(m[15]-1.F)>1e-5F)return false;
    const P a{m[0],m[1],m[2]},b{m[4],m[5],m[6]},c{m[8],m[9],m[10]};
    const float la=Length(a),lb=Length(b),lc=Length(c);
    const float determinant=std::abs(Dot(a,Cross(b,c)));
    // No silent zero/singular finite basis mapping a verified sole to the
    // ankle. Permit actual non-unit rig scale, require a valid affine basis.
    return la>1e-4F&&lb>1e-4F&&lc>1e-4F&&std::isfinite(determinant)&&
        determinant>.01F*la*lb*lc;
}

struct Swing
{
    P cross;
    float divisor;
    P Rotate(P p) const
    {
        const auto a=Cross(cross,p);
        return Add(Add(p,a),Scale(Cross(cross,a),1.F/divisor));
    }
};

std::optional<Swing> Between(P old,P next)
{
    const float a=std::hypot(old[0],old[1],old[2]), b=std::hypot(next[0],next[1],next[2]);
    if (!(a>1e-5F && b>1e-5F) || !std::isfinite(a+b)) return {};
    old=Scale(old,1.F/a);
    next=Scale(next,1.F/b);
    const float divisor=1.F+Dot(old,next);
    if (!(divisor>1e-3F)) return {}; // No arbitrary axis for an antipodal leg.
    return Swing{Cross(old,next),divisor};
}
}

bool NativeSupportSkin::Bind(std::span<const std::optional<std::uint32_t>> parents, SupportSkinChain chain,
    std::span<const std::uint32_t> protected_roots)
{
    const auto [hip,knee,ankle]=chain.nodes;
    const auto [begin,end,fade]=chain.window;
    const float length=end>=begin ? end-begin : (1.F-begin)+end;
    if (hip>=parents.size() || knee>=parents.size() || ankle>=parents.size() ||
        hip==knee || knee==ankle || hip==ankle || parents[knee]!=hip || parents[ankle]!=knee ||
        !(begin>=0 && begin<1 && end>=0 && end<1 && fade>0 && fade<=length*.5F) ||
        !(chain.max_correction_m>0 && chain.max_correction_m<=.12F) ||
        !std::isfinite(Length(chain.contact_offset_m)) || Length(chain.contact_offset_m)>.4F ||
        (chain.contact_pivot&&(chain.contact_offset_m!=SupportPoint{}||!ValidReviewedSupportContactPivot(*chain.contact_pivot)||
            chain.max_correction_m>.08F||chain.max_planted_slip_mps>.12F||chain.max_support_edge_slip_mps>.6F)) ||
        !std::isfinite(chain.max_knee_swivel_degrees) || chain.max_knee_swivel_degrees<0.F ||
        chain.max_knee_swivel_degrees>12.F ||
        !std::isfinite(chain.max_planted_slip_mps) || chain.max_planted_slip_mps<.06F || chain.max_planted_slip_mps>.24F ||
        !std::isfinite(chain.max_support_edge_slip_mps) || chain.max_support_edge_slip_mps<.24F || chain.max_support_edge_slip_mps>3.6F) return false;
    std::vector<bool> protected_node(parents.size(),false);
    for (auto root:protected_roots)
    {
        if (root>=parents.size()) return false;
        protected_node[root]=true;
    }
    std::vector<unsigned char> roles(parents.size());
    for (std::size_t node=0;node<parents.size();++node)
    {
        std::optional<std::size_t> cursor=node;
        bool protected_branch=false;
        for (std::size_t steps=0;cursor;++steps)
        {
            if (steps>=parents.size() || *cursor>=parents.size()) return false;
            protected_branch=protected_branch || protected_node[*cursor];
            if (roles[node]==0)
            {
                if (*cursor==ankle) roles[node]=3;
                else if (*cursor==knee) roles[node]=2;
                else if (*cursor==hip) roles[node]=1;
            }
            cursor=parents[*cursor]; // Also reject cycles above the selected chain.
        }
        // Spring-owned branches are a separate authored presentation layer.
        // A 60 Hz support-foot correction must not overwrite their held matrices.
        if (protected_branch)
        {
            if (node==hip || node==knee || node==ankle) return false;
            roles[node]=0;
        }
    }
    roles_=std::move(roles);
    pending_.resize(roles_.size());
    chain_=chain;
    Reset();
    return true;
}

bool NativeSupportSkin::Disjoint(const NativeSupportSkin& first,const NativeSupportSkin& second)
{
    if (first.roles_.empty() || first.roles_.size()!=second.roles_.size()) return false;
    for (std::size_t i=0;i<first.roles_.size();++i)
        if (first.roles_[i] && second.roles_[i]) return false;
    return true;
}

bool NativeSupportSkin::Apply(std::span<CharacterMatrix> pose,SupportPoint origin,float yaw,
    float phase,bool eligible,bool discontinuity,std::span<const CharacterMatrix> reference,float max_rebase_m,
    std::optional<HeldSupportTiming> timing,
    const std::function<bool(std::span<const CharacterMatrix>)>& accepts_pose,const SupportSurfaceFeedback* surface,
    std::optional<float> exposed_phase)
{
    in_release_=false;
    last_solve_={};
    if(chain_.contact_pivot&&surface){Reset();return false;} // Fixed-toe routed feedback is a different contract.
    if(surface&&(!surface->contact||!accepts_pose||!std::isfinite(surface->max_lift_m)||
                 surface->max_lift_m<0.F||surface->max_lift_m>.003F))
    {Reset();return false;}
    if (roles_.empty() || pose.size()!=roles_.size() || (!reference.empty() && reference.size()!=pose.size()) || !std::isfinite(yaw))
    {
        Reset();
        return false;
    }
    const auto [hip,knee,ankle]=chain_.nodes;
    const float c=std::cos(yaw),s=std::sin(yaw);
    const auto world=[&](P p) { return Add(Yaw(p,c,s),origin); };
    const auto model=[&](P p) { return Yaw(Sub(p,origin),c,-s); };
    const auto h=Pos(pose[hip]),k=Pos(pose[knee]),a=Pos(pose[ankle]);
    const SupportLeg animated{world(h),world(k),world(a)};
    auto offset=chain_.contact_offset_m;
    P reference_pivot_offset{},migration{};
    if(chain_.contact_pivot)
    {
        // The rig is held at its exposed phase; never move a pivot using a
        // future unexposed foot orientation. Both the live and exposed phase
        // must lie in contact, otherwise release immediately (no grace).
        const auto& pivot=*chain_.contact_pivot;
        const auto current=SampleReviewedSupportContactPivot(pivot,chain_.window,phase);
        const auto shown=SampleReviewedSupportContactPivot(pivot,chain_.window,exposed_phase.value_or(phase));
        if(!eligible||discontinuity||!current||!shown||
            (timing&&(!exposed_phase||!std::isfinite(timing->display_delta_seconds)||
                !(timing->display_delta_seconds>0.F&&timing->display_delta_seconds<=.05F)))||
            !std::isfinite(Length(animated.hip))||!std::isfinite(Length(animated.knee))||
            !std::isfinite(Length(animated.ankle))||!ValidPivotBasis(pose[ankle])||
            (!reference.empty()&&(!ValidPivotBasis(reference[ankle])||
                !(max_rebase_m>=0.F&&max_rebase_m<=.18F))))
        {Reset();return false;}
        auto progress=phase-chain_.window.begin;if(progress<0.F)progress+=1.F;
        if(last_pivot_progress_&&progress<*last_pivot_progress_)Reset();
        offset=*shown;
        const auto& basis=reference.empty()?pose[ankle]:reference[ankle];
        const auto transform=[&](P local) {
            return Yaw({basis[0]*local[0]+basis[4]*local[1]+basis[8]*local[2],
                basis[1]*local[0]+basis[5]*local[1]+basis[9]*local[2],
                basis[2]*local[0]+basis[6]*local[1]+basis[10]*local[2]},c,s);
        };
        reference_pivot_offset=transform(offset);
        if(last_pivot_)migration=transform(Sub(offset,*last_pivot_));
        if(!std::isfinite(Length(reference_pivot_offset))||Length(reference_pivot_offset)>.4F||
            !std::isfinite(Length(migration))||Length(migration)>.4F)
        {Reset();return false;}
        migration[1]=0.F;
        if(last_pivot_&&last_shown_contact_)last_shown_contact_=Add(*last_shown_contact_,migration);
        last_pivot_=offset;last_pivot_progress_=progress;
    }
    const auto& ankle_matrix=pose[ankle];
    const P contact_offset_model{
        ankle_matrix[0]*offset[0]+ankle_matrix[4]*offset[1]+ankle_matrix[8]*offset[2],
        ankle_matrix[1]*offset[0]+ankle_matrix[5]*offset[1]+ankle_matrix[9]*offset[2],
        ankle_matrix[2]*offset[0]+ankle_matrix[6]*offset[1]+ankle_matrix[10]*offset[2]};
    auto contact_offset_world=Yaw(contact_offset_model,c,s);
    if(chain_.contact_pivot&&(!std::isfinite(Length(contact_offset_world))||Length(contact_offset_world)>.4F))
    {Reset();return false;}
    if(surface)
    {
        const auto actual=surface->contact(pose,ankle);
        if(!actual){Reset();return false;}
        contact_offset_world=Sub(*actual,animated.ankle);
    }
    const auto contact_point=[&](P ankle_world) { return Add(ankle_world,contact_offset_world); };
    // The reviewed contract may only add the actual bounded reference
    // rebase, never a blanket .18m allowance in held/publication bridging.
    // Both contact points are evaluated at the same actor origin.
    float correction_cap=chain_.max_correction_m+.18F; // byte-identical legacy arithmetic
    if(chain_.contact_pivot)
    {
        float measured_rebase=0.F;
        if(!reference.empty())
        {
            auto travel=Sub(Add(world(Pos(reference[ankle])),reference_pivot_offset),contact_point(animated.ankle));
            travel[1]=0.F;const auto d=Length(travel);
            if(!std::isfinite(d)){Reset();return false;}
            measured_rebase=std::min(max_rebase_m,d);
        }
        correction_cap=chain_.max_correction_m+measured_rebase;
    }
    const auto calibrated=reference.empty() ? std::nullopt :
        std::optional{SupportFootReference{world(Pos(reference[ankle])),max_rebase_m}};
    auto correction=chain_.contact_pivot ?
        foot_.StepContactPivot(animated,phase,chain_.window,chain_.max_correction_m,eligible,discontinuity,
            contact_offset_world,reference_pivot_offset,migration,calibrated) :
        foot_.Step(animated,phase,chain_.window,chain_.max_correction_m,eligible,discontinuity,calibrated);
    const auto advance_held_bridge=[&] {
        if (!timing || !eligible || discontinuity ||
            !(timing->display_delta_seconds>0 && timing->display_delta_seconds<=.05F))
        {
            last_shown_contact_.reset();
            grace_seconds_=0;
            return;
        }
        constexpr float max_held_speed_mps=3.6F;
        constexpr float release_grace_seconds=.08F;
        const bool previously_supported=grace_seconds_>0.F;
        if (correction) grace_seconds_=release_grace_seconds;
        else grace_seconds_=std::max(0.F,grace_seconds_-timing->display_delta_seconds);
        // A planted sole must not teleport when a new authored pose is exposed.
        // Bridge the horizontal authored contact only during an ongoing support correction.
        // Release on a published swing remains immediate and unmodified.
        const bool bridge_publication=timing->published && correction && previously_supported;
        if ((!timing->published || bridge_publication) && last_shown_contact_ && (correction || grace_seconds_>0.F))
        {
            const auto previous=*last_shown_contact_;
            const auto raw=correction ? correction->ankle : animated.ankle;
            const auto raw_contact=contact_point(raw);
            auto travel=Sub(raw_contact,previous);
            travel[1]=0; // Do not smooth vertical pose or change foot orientation.
            const float distance=Length(travel);
            auto progress=phase-chain_.window.begin;
            if (progress<0.F) progress+=1.F;
            auto window_length=chain_.window.end-chain_.window.begin;
            if (window_length<0.F) window_length+=1.F;
            const bool planted_core=correction && previously_supported &&
                progress>=chain_.window.fade && progress<=window_length-chain_.window.fade;
            // During the fully planted phase, preserve the last displayed contact.
            // Only the horizontal contact is bridged; authored Y and orientation
            // are still sampled at 12 Hz. Near lift-off keep the previous release rate.
            const float edge_rate=correction && previously_supported ? chain_.max_support_edge_slip_mps : max_held_speed_mps;
            const float budget=(planted_core ? chain_.max_planted_slip_mps : edge_rate)*timing->display_delta_seconds;
            if (distance>budget)
            {
                last_solve_.bridge_requested=true;
                auto target=Sub(Add(previous,Scale(travel,budget/distance)),contact_offset_world);
                target[1]=raw[1];
                // Cap the bridge independently and do not carry large offsets into swing.
                const float cap=correction_cap;
                const auto offset=Sub(target,animated.ankle);
                if (Length(offset)<=cap)
                    if (auto solved=SolveSupportLeg(animated,target,cap))
                    {
                        in_release_=!correction;
                        last_solve_.bridge_solved=true;
                        correction=std::move(solved);
                    }
            }
        }
        if (!correction && timing->published) grace_seconds_=0;
        last_shown_contact_=contact_point(animated.ankle); // Updated below only after a successful matrix publication candidate.
    };
    advance_held_bridge();
    if (!correction) return false;

    const auto stage=[&](const SupportLeg& leg) {
        if(chain_.contact_pivot&&std::abs(leg.ankle[1]-animated.ankle[1])>.003F)return false;
        if (accepts_pose) pending_.assign(pose.begin(),pose.end());
    const auto k2=model(leg.knee),a2=model(leg.ankle);
    const auto thigh=Between(Sub(k,h),Sub(k2,h));
    const auto shin=Between(Sub(a,k),Sub(a2,k2));
    if (!thigh || !shin) return false;
    for (std::size_t i=0;i<pose.size();++i)
    {
        const auto role=roles_[i];
        if (!role) continue;
        const Swing* swing=role==1 ? &*thigh : role==2 ? &*shin : nullptr;
        const auto before=role==1 ? h : role==2 ? k : a;
        const auto after=role==1 ? h : role==2 ? k2 : a2;
        auto m=pose[i];
        if (swing)
            for (int col=0;col<12;col+=4)
            {
                const auto basis=swing->Rotate({m[col],m[col+1],m[col+2]});
                for (int axis=0;axis<3;++axis) m[col+axis]=basis[axis];
            }
        const auto relative=Sub(Pos(m),before);
        const auto translated=Add(after,swing ? swing->Rotate(relative) : relative);
        for (int axis=0;axis<3;++axis) m[12+axis]=translated[axis];
        for (const auto v:m) if (!std::isfinite(v)) return false;
        pending_[i]=m;
    }
        return !accepts_pose || accepts_pose(pending_);
    };
    if (!stage(*correction))
    {
        if (!accepts_pose) return false;
        // A published cloth branch may intersect after an independent leg edit.
        // Retreat along the ankle correction without moving the cloth, root, or
        // authored foot orientation. Every staged alternative is solved with
        // the original leg lengths and measured against the real published pose.
        const auto requested=*correction;
        // A two-bone leg admits a circle of possible knees for the same
        // ankle. Try only small, authored bend-plane swivels before giving
        // up the contact. Both segment lengths and the ankle are unchanged.
        bool accepted=false;
        // Signed-surface retry: test the same requested ankle XZ
        // with a tiny vertical correction; this is a two-bone solve, never
        // a translation of the rendered shoe or the root. The caller's
        // real surface gate must accept all affected markers.
        for (float lift=.00025F;surface&&!accepted && lift<=surface->max_lift_m+.00001F;lift+=.00025F)
        {
            auto target=requested.ankle;
            target[1]+=lift;
            if (auto alternate=SolveSupportLeg(animated,target,correction_cap);alternate&&stage(*alternate))
            {
                correction=std::move(alternate);
                accepted=true;
            }
        }
        const auto axis_vector=Sub(requested.ankle,requested.hip);
        const auto axis_length=Length(axis_vector);
        if (!accepted && chain_.max_knee_swivel_degrees>0.F && axis_length>1e-5F)
        {
            const auto axis=Scale(axis_vector,1.F/axis_length);
            const auto h_to_k=Sub(requested.knee,requested.hip);
            const auto parallel=Scale(axis,Dot(h_to_k,axis));
            const auto radial=Sub(h_to_k,parallel);
            const auto tangent=Cross(axis,radial);
            for (float magnitude=std::min(3.F,chain_.max_knee_swivel_degrees);; magnitude=std::min(magnitude+3.F,chain_.max_knee_swivel_degrees))
            {
                for (const float sign:{1.F,-1.F})
                {
                    const auto degrees=sign*magnitude;
                    const auto radians=degrees*std::numbers::pi_v<float>/180.F;
                    auto alternate=requested;
                    alternate.knee=Add(Add(requested.hip,parallel),Add(Scale(radial,std::cos(radians)),Scale(tangent,std::sin(radians))));
                    if (stage(alternate))
                    {
                        last_solve_.swivel_degrees=degrees;
                        correction=alternate;
                        accepted=true;
                        break;
                    }
                }
                if (accepted || magnitude==chain_.max_knee_swivel_degrees) break;
            }
        }
        const auto delta=Sub(requested.ankle,animated.ankle);
        const float cap=correction_cap;
        for (unsigned step=1;!accepted && step<8;++step)
        {
            const auto factor=static_cast<float>(8-step)/8.F;
            auto candidate=SolveSupportLeg(animated,Add(animated.ankle,Scale(delta,factor)),cap);
            if (candidate && stage(*candidate))
            {
                correction=std::move(candidate);
                last_solve_.retreat_steps=step;
                accepted=true;
                break;
            }
        }
        // Keep the intact input pose if no feasible correction is available.
        if (!accepted) { last_solve_.collision_rejected=true; in_release_=false; return false; }
    }
    for (std::size_t i=0;i<pose.size();++i)
        if (roles_[i]) pose[i]=pending_[i];
    if(last_shown_contact_)
    {
        if(surface)last_shown_contact_=surface->contact(pose,ankle);
        else last_shown_contact_=contact_point(correction->ankle);
    }
    return true;
}
