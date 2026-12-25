#pragma once

#include "native_ribbon_history.h"
#include "native_smear_attachment.h"

#include <utility>

// Two authored bone offsets, resolved from the exact pose presented on screen.
// Calls use the presentation clock; a held render frame only calls Visible().
class NativeRibbonExposure
{
public:
    using Point=NativeRibbonHistory::Point;
    struct Socket { std::string_view node; Point offset{}; };
    struct Profile { float duration_seconds{}, lifetime_seconds{}, max_jump_metres{}; bool operator==(const Profile&) const = default; };

    bool Bind(const SkinnedCharacter& rig,Socket base,Socket tip)
    {
        Reset();
        bound_=base_.Bind(rig,base.node,base.offset) && tip_.Bind(rig,tip.node,tip.offset);
        return bound_;
    }

    bool BeginAction(double time,Profile profile)
    {
        const double end=time+profile.duration_seconds;
        if (!bound_ || !std::isfinite(time) || time<0 || !std::isfinite(end) || end<=time ||
            profile.duration_seconds<.025F || profile.duration_seconds>1.5F ||
            (now_ && time<*now_) || (end_ && time<*end_))
            return false;
        NativeRibbonHistory next;
        if (!next.Begin(time,profile.lifetime_seconds,profile.max_jump_metres)) return false;
        history_=std::move(next);
        now_=time;
        last_publication_.reset();
        end_=end;
        return true;
    }

    bool Publish(double time,std::span<const CharacterMatrix> pose,const CharacterMatrix& actor_to_world)
    {
        if (!Advance(time) || !end_ || last_publication_==time) return false;
        last_publication_=time;
        const auto base=base_.WorldPoint(pose,actor_to_world);
        const auto tip=tip_.WorldPoint(pose,actor_to_world);
        if (!base || !tip)
        {
            // An invalid rig or placement cannot reconnect to previous geometry.
            ClearAction();
            return false;
        }
        return history_.Publish(time,{*base,*tip});
    }

    std::vector<NativeRibbonHistory::Vertex> Visible(double time)
    {
        return Advance(time) ? history_.Build(time) : std::vector<NativeRibbonHistory::Vertex>{};
    }

    void Reset()
    {
        ClearAction();
        now_.reset();
    }

private:
    bool Advance(double time)
    {
        if (!std::isfinite(time) || time<0 || (now_ && time<*now_)) return false;
        now_=time;
        if (end_ && time>=*end_)
        {
            history_.End(); // The old tail remains while its vertices expire.
            end_.reset();
        }
        return true;
    }
    void ClearAction()
    {
        history_.Reset();
        last_publication_.reset();
        end_.reset();
    }

    NativeSmearAttachment base_,tip_;
    NativeRibbonHistory history_;
    std::optional<double> now_,end_,last_publication_;
    bool bound_{};
};
