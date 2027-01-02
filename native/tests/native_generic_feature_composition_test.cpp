#include "native_generic_feature_composition.h"
#include <json.hpp>
#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using J=nlohmann::ordered_json;
using C=NativeGenericFeatureComposition;
void Need(bool b,const char* why){if(!b)throw std::runtime_error(why);}
J Pose(const C::Frame& f)
{
    J skin=J::array();
    for(const auto& r:f.skin)skin.push_back({{"stream",r.stream},{"skin",r.skin},{"positions",r.positions}});
    return {{"pose",f.pose},{"skin",skin}};
}
J Frame(const C::Frame& f)
{
    auto j=Pose(f);J clocks=J::object();
    for(const auto& c:f.clocks)clocks[c.group]=c.seconds;
    j["clocks"]=clocks;return j;
}
J Sources(const C& c)
{
    J out=J::array();for(const auto& s:c.Sources())
        out.push_back({{"group",s.group},{"project_sha256",s.project_sha256},
                       {"motion_sha256",s.motion_sha256},{"duration_seconds",s.duration_seconds}});
    return out;
}
}
int main(int argc,char** argv)
{
    try{
        Need(argc==11,"Three exact source Projects/pins, a valid foreign semantic Project/pin and an overlapping-plan Project/pin required.");
        const std::array<C::Selection,3> selection{{{"grasp-a",argv[1],argv[2]},
            {"tail",argv[3],argv[4]},{"wing-a",argv[5],argv[6]}}};
        std::string error;C composition;
        const auto active=OpenReviewedGenericCreatorV2(argv[1],argv[2],error);
        Need(bool(active)&&!composition.MatchesInspectionSource(*active),"Unconfigured feature inspection match refused.");
        auto configure=[&](std::span<const C::Selection> s){
            if(!composition.Configure(s,error))throw std::runtime_error(error);
            Need(composition.Current()!=nullptr,"Configured actual neutral front absent.");
            Need(composition.MatchesInspectionSource(*active),"Configured exact active inspection rig must match.");
        };
        auto sample=[&](std::array<float,3> seconds){
            std::vector<C::Clock> clocks;
            for(std::size_t i=0;i<composition.Sources().size();++i)
                clocks.push_back({composition.Sources()[i].group,seconds[i]});
            std::ranges::reverse(clocks);
            if(!composition.Sample(clocks,error))throw std::runtime_error(error);
            return Frame(*composition.Current());
        };
        // Real one/two/three source selection and actual weighted output.
        J counts=J::array();
        for(std::size_t n=1;n<=3;++n){
            configure(std::span(selection).first(n));
            // Capture that exact configuration's already evaluated zero front
            // BEFORE its staggered sample; unloaded joints use bind fallback,
            // not a different clip's authored near-neutral time-zero key.
            const auto own_zero=Frame(*composition.Current());
            counts.push_back({{"zero",own_zero},{"sample",sample({.25F,.5F,.75F})}});
        }
        const auto sources=Sources(composition);
        const auto zero=sample({0.F,0.F,0.F});
        J frames=J::array();
        const std::array<std::array<float,3>,7> times{{
            {0.F,0.F,0.F},{.25F,.5F,.75F},{.25F,1.5F,.75F},
            {.25F,1.F,.75F},{.125F,.375F,.875F},{.0625F,.3125F,.8125F},{1.F,2.F,3.F}}};
        for(auto t:times)frames.push_back(sample(t));
        Need(Pose(*composition.Current())==J({{"pose",zero["pose"]},{"skin",zero["skin"]}}),
             "All independently wrapped features must return exact initial pose.");
        const auto before=sample({.25F,.5F,.75F});
        auto reversed=selection;std::ranges::reverse(reversed);configure(reversed);
        Need(Sources(composition)==sources&&sample({.25F,.5F,.75F})==before,"Selection ordering must be exact.");
        const std::array<C::Clock,3> ordered{{{"grasp-a",.25F},{"tail",.5F},{"wing-a",.75F}}};
        Need(composition.Sample(ordered,error)&&Frame(*composition.Current())==before,"Clock ordering must be exact.");
        const auto unchanged=[&]{Need(Frame(*composition.Current())==before&&Sources(composition)==sources,
                                     "Invalid operation replaced prior committed feature front.");};
        J refusals=J::array();
        auto bad_selection=[&](std::vector<C::Selection> s,const char* label,std::string_view reason){
            Need(!composition.Configure(s,error)&&error.find(reason)!=std::string::npos,"Expected exact feature configuration refusal.");
            unchanged();refusals.push_back(label);
        };
        auto bad_clock=[&](std::vector<C::Clock> s,const char* label){
            Need(!composition.Sample(s,error)&&!error.empty(),"Expected invalid feature clock refusal.");
            unchanged();refusals.push_back(label);
        };
        bad_selection({},"empty","one to three");
        bad_selection({selection[0],selection[1],selection[2],selection[0]},"too-many","one to three");
        bad_selection({selection[0],selection[0]},"overlap","Distinct");
        auto duplicate_pin=selection[0];duplicate_pin.group="wing-a";
        bad_selection({selection[0],duplicate_pin},"duplicate-source","Distinct");
        auto wrong=selection[0];wrong.group="tail";
        bad_selection({wrong},"wrong-group-tracks","escapes");
        auto missing=selection[0];missing.group="not-a-feature";
        bad_selection({missing},"unknown-group","semantic group");
        auto foreign=selection[2];foreign.project=argv[7];foreign.reviewed_sha256=argv[8];
        C separate;Need(separate.Configure(std::array{foreign},error),"Foreign semantic source must independently open.");
        auto foreign_active=OpenReviewedGenericCreatorV2(argv[7],argv[8],error);
        auto other_active=OpenReviewedGenericCreatorV2(argv[5],argv[6],error);
        Need(bool(foreign_active)&&bool(other_active)&&separate.MatchesInspectionSource(*foreign_active)&&
             !separate.MatchesInspectionSource(*active)&&!composition.MatchesInspectionSource(*foreign_active)&&
             composition.MatchesInspectionSource(*other_active),"Exact retained inspection rig match or foreign refusal differs.");
        unchanged();
        bad_selection({selection[0],foreign},"foreign-semantics","exact reviewed asset/material/semantic rig");
        auto overlap=selection[2];overlap.project=argv[9];overlap.reviewed_sha256=argv[10];
        bad_selection({selection[0],overlap},"overlapping-source-plan","overlapping groups");
        foreign.reviewed_sha256=selection[2].reviewed_sha256;
        bad_selection({selection[0],foreign},"stale-pin","digest mismatch");
        std::vector<C::Clock> clock{{"grasp-a",.25F},{"tail",.5F},{"wing-a",.75F}};
        auto bad=clock;bad.pop_back();bad_clock(bad,"missing-clock");
        bad=clock;bad[1].group="grasp-a";bad_clock(bad,"duplicate-clock");
        bad=clock;bad[1].group="unknown";bad_clock(bad,"foreign-clock");
        bad=clock;bad[1].seconds=-1.F;bad_clock(bad,"negative-clock");
        bad=clock;bad[1].seconds=std::numeric_limits<float>::infinity();bad_clock(bad,"nonfinite-clock");
        bad=clock;bad[1].seconds=std::numeric_limits<float>::quiet_NaN();bad_clock(bad,"nan-clock");
        Need(sample({.25F,.5F,.75F})==before,"Failed operation affected later valid sample.");
        std::cout<<J({{"sources",sources},{"counts",counts},{"frames",frames},{"refusals",refusals},
                      {"exact_reorder_and_retained_front",true},{"exact_active_inspection_source_matching",true},{"production_admitted",false}}).dump()<<'\n';
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
