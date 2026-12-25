#pragma once
#include "native_skinned_character.h"

#include <algorithm>
#include <array>
#include <cmath>

struct CharacterExpressionSetting
{
    std::string id;
    float weight;
    bool operator==(const CharacterExpressionSetting&) const = default;
};
struct CharacterBlinkSetting
{
    std::string id;
    double period_seconds;
    double duration_seconds;
    bool binary{};
    std::optional<std::string> preserve_expression;
    // 1 is exact legacy behavior. Earlier release is valid only with a verified
    // independent subset and a continuous blink. It transfers the expression
    // into that subset before the eyelid is fully closed.
    float preserve_transfer_end{1.F};
};
struct CharacterMotionFacialExpression
{
    CharacterExpressionSetting expression;
    std::optional<std::string> preserve_expression;
    bool operator==(const CharacterMotionFacialExpression&) const = default;
};
struct CharacterFacialPresentation
{
    std::optional<CharacterExpressionSetting> expression;
    std::optional<CharacterBlinkSetting> blink;
    // The same Idle/Move/Air/Sprint blend weights consumed by the native
    // skeleton. Missing overrides fall back to the original base.
    std::array<std::optional<CharacterMotionFacialExpression>,3> motion_expressions{};
    bool UsesMotionExpressions() const
    {
        return std::ranges::any_of(motion_expressions,[](const auto& x){return x.has_value();});
    }
};

inline float FacialPreserveTransfer(float blink,const CharacterBlinkSetting* setting,bool has_preserve)
{
    // Keep the exact legacy evaluation for unbound states or default value.
    if (!setting || !has_preserve || setting->preserve_transfer_end==1.F) return blink;
    return std::clamp(blink/setting->preserve_transfer_end,0.F,1.F);
}

// Samples already-authored facial poses at exactly the presentation clock's
// publication. Continuous root motion and camera motion never resample it.
inline std::vector<CharacterExpressionAmount> SampleFacialPresentation(
    const CharacterFacialPresentation& profile,double seconds)
{
    std::vector<CharacterExpressionAmount> result;
    float blink=0.F;
    if (profile.blink)
    {
        const auto& b=*profile.blink;
        const double phase=std::fmod(seconds,b.period_seconds);
        const double t=(phase-(b.period_seconds-b.duration_seconds))/b.duration_seconds;
        blink=static_cast<float>(std::clamp(std::min(t*4.,(1.-t)*4.),0.,1.));
        if (b.binary) blink=blink>=.5F ? 1.F : 0.F;
    }
    // VRM0 does not author eyelid override masks. Adding a smile that already
    // narrows the eyes to a full blink can collapse the eyelid geometry.
    // Conservatively crossfade to the authored blink, then restore expression.
    // An explicitly validated independent subset can preserve the mouth.
    const float transfer=FacialPreserveTransfer(blink,profile.blink ? &*profile.blink : nullptr,
        profile.blink && profile.blink->preserve_expression.has_value());
    if (profile.expression)
        result.push_back({profile.expression->id,profile.expression->weight*(1.F-transfer)});
    if (profile.blink)
    {
        result.push_back({profile.blink->id,blink});
        if (profile.expression && profile.blink->preserve_expression)
            result.push_back({*profile.blink->preserve_expression,profile.expression->weight*transfer});
    }
    return result;
}

// Motion-aware face presentation. Use the actual evaluated blend weights at
// the posed publication, never a separate timer or camera-speed heuristic.
// Expression groups remain unique, bounded and share the authored blink clock.
inline std::vector<CharacterExpressionAmount> SampleMotionFacialPresentation(
    const CharacterFacialPresentation& profile,double seconds,const std::array<float,4>& weights)
{
    if (!profile.UsesMotionExpressions()) return SampleFacialPresentation(profile,seconds);
    const auto ordinary=SampleFacialPresentation(profile,seconds);
    float blink=0.F;
    if (profile.blink)
        for (const auto& s:ordinary) if (s.id==profile.blink->id) blink=s.weight;
    std::vector<CharacterExpressionAmount> result;
    const auto add=[&](const std::string& id,float weight) {
        if (weight<=0.F) return;
        const auto it=std::ranges::find(result,id,&CharacterExpressionAmount::id);
        if (it==result.end()) result.push_back({id,std::clamp(weight,0.F,1.F)});
        else it->weight=std::clamp(it->weight+weight,0.F,1.F);
    };
    float total=0.F;
    for (const auto w:weights) if (std::isfinite(w) && w>0.F) total+=w;
    if (!(total>0.F) || !std::isfinite(total)) return ordinary;
    for (std::size_t i=0;i<weights.size();++i)
    {
        if (!std::isfinite(weights[i]) || weights[i]<=0.F) continue;
        const auto amount=weights[i]/total;
        const auto* expression=profile.expression ? &*profile.expression : nullptr;
        const auto* preserve=profile.blink ? &profile.blink->preserve_expression : nullptr;
        if (i && profile.motion_expressions[i-1])
        {
            expression=&profile.motion_expressions[i-1]->expression;
            preserve=&profile.motion_expressions[i-1]->preserve_expression;
        }
        if (expression)
        {
            const float transfer=FacialPreserveTransfer(blink,profile.blink ? &*profile.blink : nullptr,
                preserve && preserve->has_value());
            add(expression->id,expression->weight*amount*(1.F-transfer));
            if (preserve && *preserve) add(**preserve,expression->weight*amount*transfer);
        }
    }
    if (profile.blink) add(profile.blink->id,blink);
    return result;
}
