#pragma once
#include "native_character_motion.h"
#include "native_support_skin.h"
#include "locomotion_surface_probe.h"
#include <bx/math.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <span>
#include <vector>

// Presentation-only support for a routed character without secondary physical
// deformation. Keeps the autonomous navigation transform and exposure clock
// read-only. The caller remains responsible for rejecting incompatible
// cloth/spring configurations, not silently applying an unvalidated solve.
class NativeRoutedSupportPresentation
{
public:
    bool Bind(const SkinnedCharacter& rig,const std::array<SupportSkinChain,2>& chains,
              std::string_view sole_material)
    {
        Reset();
        bound_=false;
        if (chains[0].contact_pivot||chains[1].contact_pivot)return false; // Reviewed rolling contact is player-only.
        if (!skin_[0].Bind(rig.node_parents,chains[0]) ||
            !skin_[1].Bind(rig.node_parents,chains[1]) ||
            !NativeSupportSkin::Disjoint(skin_[0],skin_[1])) return false;
        ankles_={chains[0].nodes[2],chains[1].nodes[2]};
        const std::array<std::string_view,2> feet{rig.node_names[ankles_[0]],rig.node_names[ankles_[1]]};
        if(!probe_.Bind(rig,feet,sole_material))return false;
        rig_=&rig;
        return bound_=true;
    }

    void Reset()
    {
        for(auto& s:skin_)s.Reset();
        previous_.reset();exposed_.reset();base_.clear();corrected_.clear();travel_=0.F;
    }

    bool Advance(std::span<const CharacterMatrix> ordinary,
                 std::optional<CharacterWalkPoseSample> sample,
                 SupportPoint origin,float yaw,float dt,
                 bool grounded,bool publication,bool force_discontinuity=false)
    {
        if(!bound_||ordinary.empty()||!std::isfinite(yaw)||!std::isfinite(dt)||
           dt<=0.F||!std::ranges::all_of(origin,[](float x){return std::isfinite(x);}))return false;
        bool cut=force_discontinuity||!previous_;
        float travel=0.F;
        if(previous_)
        {
            const auto prev=previous_->origin;
            const float dx=origin[0]-prev[0],dy=origin[1]-prev[1],dz=origin[2]-prev[2];
            travel=std::hypot(dx,dz);
            cut=cut||std::hypot(dx,dy,dz)>.35F||
                std::abs(std::remainder(yaw-previous_->yaw,2.F*std::numbers::pi_v<float>))>1.F;
        }
        if(cut)for(auto& s:skin_)s.Reset();
        if(publication||base_.empty())
        {
            base_.assign(ordinary.begin(),ordinary.end());
            exposed_=sample;travel_=0.F;
        }
        else if(cut)travel_=0.F;
        else travel_=std::min(.18F,travel_+travel);
        if(ordinary.size()!=base_.size())return false;
        corrected_=base_;
        CharacterMatrix model{};
        bx::mtxSRT(model.data(),1,1,1,0,yaw,0,origin[0],origin[1],origin[2]);
        std::array<std::array<float,3>,4> uncorrected{};
        if(!rig_||!probe_.Sample(*rig_,base_,model,uncorrected))return false;
        const auto guard=[&](std::span<const CharacterMatrix> pose){
            std::array<std::array<float,3>,4> checked{};
            if(!probe_.Sample(*rig_,pose,model,checked))return false;
            for(size_t i=0;i<checked.size();++i)
            {
                const float dy=checked[i][1]-uncorrected[i][1];
                if(dy<-.0005F||dy>.003F)return false;
            }
            return true;
        };
        const SupportSurfaceFeedback feedback{[&](std::span<const CharacterMatrix> pose,std::uint32_t ankle)->std::optional<SupportPoint>{
            std::array<std::array<float,3>,4> checked{};
            if(!probe_.Sample(*rig_,pose,model,checked))return {};
            if(ankle==ankles_[0])return checked[1];
            if(ankle==ankles_[1])return checked[3];
            return {};
        },.003F};
        const auto moving=[](const std::optional<CharacterWalkPoseSample>& s){
            return s&&s->state==CharacterMotionState::Moving&&s->weight>=.95F;
        };
        if(sample&&exposed_)
            for(auto& s:skin_)
                s.Apply(corrected_,origin,yaw,sample->phase,grounded&&moving(sample)&&moving(exposed_),
                        cut,ordinary,std::min(.18F,travel_+.015F),HeldSupportTiming{dt,publication},guard,&feedback);
        else for(auto& s:skin_)s.Reset();
        previous_=Frame{origin,yaw};
        return true;
    }
    std::span<const CharacterMatrix> Pose() const {return corrected_;}
    bool Changed() const {return corrected_!=base_;}
private:
    struct Frame {SupportPoint origin;float yaw;};
    std::array<NativeSupportSkin,2> skin_;
    std::optional<Frame> previous_;
    std::optional<CharacterWalkPoseSample> exposed_;
    std::vector<CharacterMatrix> base_,corrected_;
    float travel_=0.F;
    bool bound_=false;
    const SkinnedCharacter* rig_=nullptr;
    std::array<std::uint32_t,2> ankles_{};
    LocomotionSurfaceProbe probe_;
};
