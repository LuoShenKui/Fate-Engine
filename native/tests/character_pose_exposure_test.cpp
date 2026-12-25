#include "character_pose_exposure.h"
#include "character_secondary_clock.h"
#include "character_facial_presentation.h"

#include <array>
#include <iostream>
#include <limits>

int main()
{
    for (int hz : {0,8,12,24,30})
    for (int display_hz : {60,120})
    {
        CharacterPoseExposure clock(hz);
        int published=0;
        for (int i=0; i<display_hz; ++i)
        {
            const auto show=clock.PublishThisFrame(1.0/display_hz);
            const auto expected=hz==0 || i==0 || i*hz/display_hz!=(i-1)*hz/display_hz;
            if (show!=expected) return 1;
            published+=show;
        }
        if (published!=(hz ? hz : display_hz)) return 2;
    }
    CharacterPoseExposure paused(12);
    if (!paused.PublishThisFrame(0.0) || paused.PublishThisFrame(0.0) ||
        paused.PublishThisFrame(std::numeric_limits<double>::infinity()) ||
        paused.PublishThisFrame(-0.1) || paused.PublishThisFrame(0.3)) return 3;
    // A dropped frame traverses several exposures but republishes at most once.
    if (paused.PublishThisFrame(.25) || !paused.PublishThisFrame(0.0) ||
        paused.PublishThisFrame(0.0)) return 4;
    CharacterPoseExposure jitter(12);
    unsigned exposures=0;
    constexpr std::array jitter_frames{.011,.022,.013,.020,.017,.017};
    for (int i=0;i<60;++i) exposures+=jitter.PublishThisFrame(jitter_frames[i%jitter_frames.size()]);
    if (exposures!=12) return 5;
    CharacterFacialPresentation profile{CharacterExpressionSetting{"joy",.5F},
        CharacterBlinkSetting{"blink",1.5,.25}};
    const auto run_facial=[&](int display_hz) {
        CharacterPoseExposure exposure(12);
        double seconds=0.;
        float held=0.F;
        std::vector<float> values;
        for (int frame=0;frame<display_hz*3;++frame)
        {
            if (exposure.PublishThisFrame(1./display_hz))
            {
                const auto sampled=SampleFacialPresentation(profile,seconds);
                if (sampled.size()!=2 || sampled[0].weight!=.5F*(1.F-sampled[1].weight) || sampled[1].id!="blink")
                    return std::vector<float>{};
                held=sampled[1].weight;
                // Round away harmless sub-ULP clock summation differences.
                held=std::round(held*1000.F)/1000.F;
                values.push_back(held);
            }
            seconds+=1./display_hz;
        }
        return values;
    };
    const auto sixty=run_facial(60), one_twenty=run_facial(120);
    if (sixty.size()!=36 || sixty!=one_twenty ||
        std::ranges::count(sixty,1.F)<2 || sixty.front()!=0.F ||
        std::ranges::find(sixty,0.F)==sixty.end()) return 6;
    profile.blink->preserve_expression="mouth";
    const auto keep=[&](double seconds) {
        const auto v=SampleFacialPresentation(profile,seconds);
        return v.size()==3 && v[0].id=="joy" && v[1].id=="blink" && v[2].id=="mouth" &&
            v[2].weight==.5F*v[1].weight && std::abs(v[0].weight+v[2].weight-.5F)<1e-6F;
    };
    if (!keep(0.) || !keep(1.28) || !keep(1.4) || !keep(1.5)) return 7;
    const auto closed=SampleFacialPresentation(profile,1.4);
    if (closed[0].weight!=0.F || closed[1].weight!=1.F || closed[2].weight!=.5F) return 8;
    profile.motion_expressions[0]=CharacterMotionFacialExpression{{"focus",.25F},std::nullopt};
    profile.motion_expressions[2]=CharacterMotionFacialExpression{{"breath",.4F},std::nullopt};
    const auto get=[](const auto& mix,std::string_view id) {
        const auto it=std::ranges::find(mix,id,&CharacterExpressionAmount::id);
        return it==mix.end() ? 0.F : it->weight;
    };
    const auto close=[](float a,float b){return std::abs(a-b)<1e-6F;};
    const auto mixed=SampleMotionFacialPresentation(profile,0.,{.25F,.5F,0.F,.25F});
    if (!close(get(mixed,"joy"),.125F) || !close(get(mixed,"focus"),.125F) ||
        !close(get(mixed,"breath"),.1F) || get(mixed,"blink")!=0.F) return 9;
    const auto blink_mixed=SampleMotionFacialPresentation(profile,1.4,{.25F,.5F,0.F,.25F});
    if (!close(get(blink_mixed,"mouth"),.125F) || get(blink_mixed,"blink")!=1.F ||
        get(blink_mixed,"joy")!=0.F || get(blink_mixed,"focus")!=0.F || get(blink_mixed,"breath")!=0.F) return 10;
    // Early expression transfer: preserve the exact authored mouth amount,
    // but release the smile's eyelid component before full blink.
    profile.blink->preserve_transfer_end=.55F;
    for (const float b : {0.F,.1F,.25F,.5F,.55F,.6F,.8F,1.F})
    {
        const auto t=1.25+double(b)*.25/4.;
        const auto actual=SampleFacialPresentation(profile,t);
        const float transition=std::clamp(actual[1].weight/.55F,0.F,1.F);
        if (!close(actual[1].weight,b) || !close(actual[0].weight,.5F*(1.F-transition)) ||
            !close(actual[2].weight,.5F*transition) || !close(actual[0].weight+actual[2].weight,.5F)) return 70;
        const auto blend=SampleMotionFacialPresentation(profile,t,{.5F,.5F,0.F,0.F});
        if (!close(get(blend,"joy"),.25F*(1.F-transition)) ||
            !close(get(blend,"mouth"),.25F*transition) ||
            !close(get(blend,"focus"),.125F*(1.F-b)) || !close(get(blend,"blink"),b)) return 71;
        // A motion state without a preserve binding retains the old crossfade.
    }
    profile.blink->preserve_transfer_end=1.F;
    // Air without an override falls back to idle; repeated groups merge.
    const auto fallback=SampleMotionFacialPresentation(profile,0.,{.5F,0.F,.5F,0.F});
    if (fallback.size()!=1 || !close(get(fallback,"joy"),.5F)) return 11;
    profile.motion_expressions[0]=CharacterMotionFacialExpression{{"joy",.25F},std::nullopt};
    const auto same=SampleMotionFacialPresentation(profile,0.,{.5F,.5F,0.F,0.F});
    if (same.size()!=1 || !close(get(same,"joy"),.375F)) return 12;
    // Same published body state samples yield same expression at both display rates.
    const auto motion_trace=[&](int display_hz) {
        CharacterPoseExposure exposure(12);double seconds=0;std::vector<std::array<int,3>> result;
        for (int frame=0;frame<display_hz*3;++frame)
        {
            if (exposure.PublishThisFrame(1./display_hz))
            {
                const float blend=std::clamp(static_cast<float>(seconds-.5),0.F,1.F);
                const auto mix=SampleMotionFacialPresentation(profile,seconds,{1.F-blend,0.F,0.F,blend});
                result.push_back({int(std::round(get(mix,"joy")*1000)),int(std::round(get(mix,"breath")*1000)),int(std::round(get(mix,"blink")*1000))});
            }
            seconds+=1./display_hz;
        }
        return result;
    };
    if (motion_trace(60)!=motion_trace(120) || motion_trace(60).size()!=36) return 13;
    const auto adaptive=[](int hz){
        CharacterPoseExposure clock(30);
        const std::array rates{12,30,24,12,0,30};
        std::vector<int> counts;
        for(int rate:rates){
            int shown=0;
            for(int i=0;i<hz;++i){
                const auto expected=!rate||i==0||i*rate/hz!=(i-1)*rate/hz;
                const auto actual=clock.PublishThisFrame(1./hz,rate);
                if(actual!=expected||clock.ActiveRate()!=rate)return std::vector<int>{};
                shown+=actual;
            }
            counts.push_back(shown);
        }
        return counts;
    };
    if(adaptive(60)!=std::vector<int>{12,30,24,12,60,30}||adaptive(120)!=std::vector<int>{12,30,24,12,120,30})return 14;
    CharacterPoseExposure rate_switch(12),unchanged(12);
    if(!rate_switch.PublishThisFrame(1./60.,12)||!unchanged.PublishThisFrame(1./60.))return 15;
    if(rate_switch.PublishThisFrame(0.,15)||rate_switch.PublishThisFrame(-.01,30)||
        rate_switch.PublishThisFrame(std::numeric_limits<double>::infinity(),30)||rate_switch.ActiveRate()!=12)return 16;
    if(rate_switch.PublishThisFrame(1./60.,12)!=unchanged.PublishThisFrame(1./60.))return 17;
    if(!rate_switch.PublishThisFrame(0.,30)||rate_switch.PublishThisFrame(0.,30)||rate_switch.ActiveRate()!=30)return 18;
    if(rate_switch.PublishThisFrame(.25,30)||!rate_switch.PublishThisFrame(0.,30)||rate_switch.PublishThisFrame(0.,30))return 19;
    CharacterSecondaryClock secondary;
    unsigned earned=0;
    for(unsigned i=0;i<240;++i){
        const auto predicted=secondary.WillStep(1./120.);
        const auto due=secondary.StepsDue(1./120.);
        auto prior=earned;
        if(!secondary.Advance(1./120.,[&](float){++earned;return true;})||predicted!=(earned>prior)||due!=earned-prior)return 20;
    }
    if(earned!=120||secondary.WillStep(0.)||secondary.WillStep(-1.))return 21;
    if(!secondary.WillStep(.25)||!secondary.Advance(.25,[&](float){++earned;return true;})||earned!=124)return 22;
    // Confirm new publication guard protects both authored support intervals
    // including wraparound, does not alter the base clock or tick count.
    const std::array<SupportWindow,2> feet{{{.515F,.686F,.015F},{.08F,.26F,.015F}}};
    const auto eligible=[&](float phase,float weight=1.F,float dt=1.F/60.F) {
        return CanRefineUnplantedMovePose(phase,weight,dt,feet,3.F);
    };
    if(!eligible(.4F)||!eligible(.8F)||eligible(.56F)||eligible(.15F)||
        eligible(.47F)||eligible(.25F)||eligible(.08F)||eligible(.4F,.94F)||
        eligible(.4F,1.F,0.F)||eligible(.4F,1.F,.03F)||eligible(-.1F)||
        eligible(std::numeric_limits<float>::quiet_NaN()))return 23;
    auto wrapped=feet;wrapped[0]={.9F,.1F,.02F};
    if(CanRefineUnplantedMovePose(.98F,1.F,1.F/60.F,wrapped,3.F)||
        CanRefineUnplantedMovePose(.02F,1.F,1.F/60.F,wrapped,3.F)||
        !CanRefineUnplantedMovePose(.55F,1.F,1.F/60.F,wrapped,3.F))return 24;
    CharacterSecondaryClock rapid;
    const auto predicted_tick=[&](double dt){
        const auto due=rapid.StepsDue(dt);unsigned actual=0;
        return rapid.Advance(dt,[&](float){++actual;return true;})&&due==actual;
    };
    for(int i=0;i<240;++i)if(!predicted_tick(1./240.))return 25;
    if(!predicted_tick(.024)||!predicted_tick(.25)||rapid.StepsDue(0.)||
        rapid.StepsDue(std::numeric_limits<double>::infinity()))return 26;
    CharacterPoseExposure base_a(30),base_b(30);
    unsigned extra=0,expected=0;
    for(int frame=0;frame<120;++frame)
    {
        const auto a=base_a.PublishThisFrame(1./60.),b=base_b.PublishThisFrame(1./60.);
        if(a!=b)return 27;
        const float phase=std::fmod(float(frame)/60.F,1.F);
        const bool refined=a||(!a&&eligible(phase));
        extra+=refined;expected+=b;
    }
    if(extra<=expected||expected!=60||extra>=120)return 28;
    if(!CanRefineStopTransition(.8F,0.F,1.F/60.F)||
       !CanRefineStopTransition(0.F,.6F,1.F/60.F)||
       !CanRefineStopTransition(.03F,.03F,1.F/60.F)||
       CanRefineStopTransition(.05F,0.F,1.F/60.F)||
       CanRefineStopTransition(.8F,.5F,1.F/60.F)||
       CanRefineStopTransition(-.01F,.6F,1.F/60.F)||
       CanRefineStopTransition(.5F,0.F,0.F)||
       CanRefineStopTransition(.5F,0.F,.1F)||
       CanRefineStopTransition(std::numeric_limits<float>::quiet_NaN(),0.F,1.F/60.F))return 29;
    CharacterPoseExposure stop_base(12),stop_control(12);
    unsigned stop_extras=0;
    for(unsigned i=0;i<60;++i)
    {
        const auto a=stop_base.PublishThisFrame(1./60.),b=stop_control.PublishThisFrame(1./60.);
        if(a!=b)return 30;
        const float weight=i<15?1.F-float(i)/15.F:0.F;
        stop_extras+=!a&&CanRefineStopTransition(weight,0.F,1.F/60.F);
    }
    if(!stop_extras||stop_extras>=15)return 31;
    MoveExposureRefinement selected{true,std::array<std::array<float,2>,2>{{{.09F,.175F},{.60F,.65F}}}};
    if(!ValidMoveExposureRefinement(selected)||!CanRefineSettledMove(.121F,1.F,1.F/60.F,selected)||
        CanRefineSettledMove(.121F,.9999F,1.F/60.F,selected)||CanRefineSettledMove(.4F,1.F,1.F/60.F,selected)||
        CanRefineSettledMove(.121F,1.F,0.F,selected))return 32;
    auto bad=selected;(*bad.settled_windows)[1]={.12F,.20F};
    if(ValidMoveExposureRefinement(bad)||CanRefineSettledMove(.121F,1.F,1.F/60.F,bad))return 33;
    if(!CanRefineStartupMove(.8F,{.2F,.8F,0.F,0.F},1.F/60.F,.08F)||
        CanRefineStartupMove(.94F,{.06F,.94F,0.F,0.F},1.F/60.F,.08F)||
        !CanRefineStartupMove(.8F,{.1F,.8F,.1F,0.F},1.F/60.F,.08F)||
        CanRefineStartupMove(.8F,{.2F,.8F,0.F,0.F},0.F,.08F))return 34;
    std::cout << "Move swing refinement: protected/wrapped support windows, valid step prediction and unchanged base exposure.\n";
    std::cout << "Adaptive per-state exposure: exact 60/120 counts, immediate transitions, dropped/paused and invalid controls.\n";
    std::cout << "Motion expression mixing: native blend weights, unique groups, blink-preservation, 60/120 identical publication.\n";
    std::cout << "Facial blink exposure: equal 12 Hz samples at 60/120, actual open/closed states.\n";
    std::cout << "Pose exposure: 8/12/24/30 Hz at 60/120 display Hz; legacy, jitter, pause and dropped-frame cases passed.\n";
}
