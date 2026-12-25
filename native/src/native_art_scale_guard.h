#pragma once
#include "native_art_pose_scale.h"
#include <algorithm>

// Optional conservative recovery of an authored scale when the full pose
// fails the existing topology/contact predicate. Every candidate uses that
// same predicate; never commits a rejected pose or lowers its thresholds.
class NativeArtScaleGuard
{
public:
    struct Trace{float factor=1.F;unsigned attempts=0;bool rejected_full=false;};
    void Reset(){ceiling_=1.F;trace_={};}
    const Trace& Last() const{return trace_;}
    ArtPoseScaleResult Apply(const NativeArtPoseScale& layer,std::span<CharacterMatrix> pose,
        float phase,float weight,bool publication,
        const std::function<bool(std::span<const CharacterMatrix>)>& accepts)
    {
        trace_={};
        if(!accepts)return layer.Apply(pose,phase,weight); // hard rejection as before
        float factor=publication?std::min(1.F,ceiling_+.125F):ceiling_;
        for(;;)
        {
            ++trace_.attempts;
            const auto r=layer.Apply(pose,phase,weight*factor,accepts);
            if(r==ArtPoseScaleResult::Invalid)return r;
            if(r==ArtPoseScaleResult::Unchanged){Reset();return r;}
            if(r==ArtPoseScaleResult::Applied)
            {
                trace_.factor=factor;ceiling_=factor;
                return r;
            }
            if(factor>=1.F)trace_.rejected_full=true;
            if(factor<=.125F){trace_.factor=0;return ArtPoseScaleResult::ConstraintRejected;}
            factor=std::max(.125F,factor-.125F);
        }
    }
private:
    float ceiling_=1.F;
    Trace trace_{};
};
