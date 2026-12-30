#include "native_support_pivot_geometry.h"
#include "native_support_skin.h"
#include "native_character_motion.h"
#ifdef FATE_NATIVE_REVIEWED_SUPPORT_FULL_PROJECT
#include "native_project.h"
#endif
#include <picosha2.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace
{
using P=SupportPoint;
using nlohmann::json;
void Require(bool x,const char* why){if(!x)throw std::runtime_error(why);}
P Add(P a,P b){return {a[0]+b[0],a[1]+b[1],a[2]+b[2]};}
P Sub(P a,P b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
float Length(P p){return std::hypot(p[0],p[1],p[2]);}
bool Near(P a,P b,float eps=1e-5F){return Length(Sub(a,b))<=eps;}
constexpr SupportWindow left{0.F,.4F,.015F},right{.5F,.9F,.015F};
ReviewedSupportContactPivot Pivot(bool r,std::string move)
{
    // Actual source Body-v03 rigid vertices L1026/1038/1010, R1427/1455/1443
    // from reviewed offline contact receipt; never pretend these are GLB indices.
    const float side=r?1.F:-1.F;
    ReviewedSupportContactPivot p; p.sole_material="Fate_BaseBody_Neutral";p.move_sha256=std::move(move);
    p.landmarks={P{side*.0021942561F,-.0019689472F,.0795630068F},
        P{0,.0781256706F,.0410046466F},P{side*.0022510723F,.1439239532F,.0052401926F}};
    // Authored 24Hz gait phases: 0/.0625 heel, .125/.1875/.25 flat,
    // .3125/.375 toe, expressed relative to the .4 stance length.
    p.keys={{0,0},{.15625F,0},{.3125F,1},{.46875F,1},{.625F,1},{.78125F,2},{.9375F,2},{1,2}};
    return p;
}
const std::array<float,17> v03_heights{-.04F,-.058F,-.055F,-.0465F,-.038F,-.0325F,-.027F,-.005F,
    -.04F,-.058F,-.055F,-.0465F,-.038F,-.0325F,-.027F,-.005F,-.04F};
const std::array<float,17> v03_laterals{.018F,.02F,.018F,.014F,.01F,.005F,0.F,-.006F,
    -.018F,-.02F,-.018F,-.014F,-.01F,-.005F,0.F,.006F,.018F};
std::vector<std::array<float,2>> Curve(const std::array<float,17>& values)
{
    std::vector<std::array<float,2>> result;
    for(std::size_t i=0;i<values.size();++i)result.push_back({float(i)/16.F,values[i]});
    return result;
}
void CheckReviewedLateral(const SkinnedCharacter& rig,CharacterLocomotion locomotion)
{
    locomotion.move_visual_root_y_curve=Curve(v03_heights);
    locomotion.reviewed_move_visual_root_x_curve.clear();
    auto proposed=locomotion;proposed.reviewed_move_visual_root_x_curve=Curve(v03_laterals);
    NativeCharacterMotion ordinary,reviewed;
    Require(ordinary.InitializeLocomotion(rig,locomotion)&&reviewed.InitializeLocomotion(rig,proposed),
        "actual Ozz reviewed lateral initialization");
    unsigned nonzero=0,held=0;std::vector<CharacterMatrix> exposed;
    for(unsigned frame=0;frame<200;++frame)
    {
        const bool grounded=!(frame>=80&&frame<90);
        const float speed=(frame>=15&&frame<125)||(frame>=150&&frame<190)?locomotion.move_speed_mps:0.F;
        Require(ordinary.AdvanceLocomotion(1.F/60.F,speed,grounded)&&reviewed.AdvanceLocomotion(1.F/60.F,speed,grounded),
            "actual Ozz lateral frame");
        const auto a=ordinary.WalkPoseSample(),b=reviewed.WalkPoseSample();
        Require(a&&b&&a->phase==b->phase&&a->weight==b->weight&&a->state==b->state&&ordinary.State()==reviewed.State()&&
            ordinary.BlendWeights()==reviewed.BlendWeights(),"visual lateral cannot change logical clock/blend/state");
        const float x=SampleMoveVisualRootYCurve(proposed.reviewed_move_visual_root_x_curve,b->phase)*b->weight;
        nonzero+=std::abs(x)>.001F;
        const auto old=ordinary.WorldPose(),next=reviewed.WorldPose();
        Require(old.size()==next.size()&&!old.empty(),"actual Ozz lateral matrix count");
        for(std::size_t i=0;i<old.size();++i)
        {
            auto expected=old[i];if(x!=0.F)expected[12]+=x;
            Require(expected==next[i],"actual Ozz lateral changes only model-X translation; all other bytes exact");
        }
        // Isolated 60/12 sample-hold control; NOT native session/physical closure.
        if(frame%5U==0)exposed.assign(next.begin(),next.end());
        else {Require(!exposed.empty(),"held exposure exists");++held;}
    }
    Require(nonzero>50&&held==160,"actual meaningful Ozz reviewed lateral samples");
    auto invalid=proposed;invalid.reviewed_move_visual_root_x_curve[1][1]=.021F;
    Require(!reviewed.InitializeLocomotion(rig,invalid),"reject lateral beyond 20mm");
    invalid=proposed;invalid.reviewed_move_visual_root_x_curve.back()[1]=.01F;
    Require(!reviewed.InitializeLocomotion(rig,invalid),"reject nonperiodic lateral");
    invalid=proposed;invalid.reviewed_move_visual_root_x_curve[1][0]=.03F;
    Require(!reviewed.InitializeLocomotion(rig,invalid),"reject different lateral clock");
    invalid=proposed;invalid.move_visual_root_y_curve.clear();
    Require(!reviewed.InitializeLocomotion(rig,invalid),"reject missing height clock");
    std::cout<<"Actual Ozz 200 samples, lateral-only matrix equivalence and invalid profiles PASS\n";
}
void CheckMath(const ReviewedSupportContactPivot& pivot)
{
    Require(ValidReviewedSupportContactPivot(pivot),"actual reviewed phase/landmarks");
    for(const auto [phase,marker]:std::array<std::pair<float,unsigned>,7>{{
        {0,0},{.0625F,0},{.125F,1},{.1875F,1},{.25F,1},{.3125F,2},{.375F,2}}})
    {
        const auto point=SampleReviewedSupportContactPivot(pivot,left,phase);
        Require(point&&Near(*point,pivot.landmarks[marker]),"exact authored phase keys");
    }
    const auto interp=SampleReviewedSupportContactPivot(pivot,left,.09375F);
    const auto mid=Add(pivot.landmarks[0],{(pivot.landmarks[1][0]-pivot.landmarks[0][0])*.5F,
        (pivot.landmarks[1][1]-pivot.landmarks[0][1])*.5F,(pivot.landmarks[1][2]-pivot.landmarks[0][2])*.5F});
    Require(interp&&Near(*interp,mid),"linear pivot interpolation");
    for(const auto phase:{.40625F,.4375F,.46875F,.90625F,.9375F,.96875F})
        Require(!SampleReviewedSupportContactPivot(pivot,left,phase)&&!SampleReviewedSupportContactPivot(pivot,right,phase),
            "actual six v03 flight phases non-contact");
    auto bad=pivot;bad.keys[3][0]=bad.keys[2][0];Require(!ValidReviewedSupportContactPivot(bad),"duplicate phase");
    bad=pivot;bad.keys[4][1]=0;Require(!ValidReviewedSupportContactPivot(bad),"reverse pivot");
    bad=pivot;bad.keys[0][1]=1;Require(!ValidReviewedSupportContactPivot(bad),"no heel start");
    bad=pivot;bad.version=2;Require(!ValidReviewedSupportContactPivot(bad),"unknown version");
    bad=pivot;bad.landmarks[2]=bad.landmarks[1];Require(!ValidReviewedSupportContactPivot(bad),"coincident markers");

    // Actual DCC rest landmark travel axes from receipt, converted Blender
    // Z-up/-Y-forward to native Y-up/+Z-forward. Controlled leg test, not a
    // claim that the full unadmitted run clip has passed world presentation.
    const P heel{-.00219427F,-.070F,-.037870109F},flat{0,-.072F,.050999999F},toe{-.00225108F,-.070F,.125863284F};
    NativeSupportFoot foot;
    const auto leg=[](float x){return SupportLeg{{x,.8F,0},{x,.4F,.15F},{x,0,0}};};
    const auto step=[&](float x,float phase,P current,P migration) {
        return foot.StepContactPivot(leg(x),phase,left,.08F,true,false,current,current,migration);
    };
    Require(!step(0,.0625F,heel,{}),"initial heel capture");
    Require(!step(0,.125F,flat,Sub(flat,heel)),"pure same-pose heel to flat is not actor slip");
    Require(!step(0,.3125F,toe,Sub(toe,flat)),"pure flat to toe is not actor slip");
    const auto correction=step(.02F,.33F,toe,{});
    Require(correction&&std::abs(correction->ankle[0])<1e-5F&&correction->hip==leg(.02F).hip&&
        std::abs(correction->ankle[1]-leg(.02F).ankle[1])<=.003F,
        "actual translational slip is measured and constrained, authored vertical preserved");
    // Same toe stays selected; genuine motion beyond the original .08 cap
    // leaves >12mm residual instead of falsely migrating the anchor.
    const auto capped=step(.10F,.34F,toe,{});
    Require(capped&&Length(Sub(capped->ankle,leg(.10F).ankle))<=.08001F&&
        std::abs(capped->ankle[0])>.012F,"real drift remains measurable above 12mm gate");
    std::cout<<"Controlled rolling contact corrected residual "<<std::abs(correction->ankle[0])*1000.F
        <<" mm; beyond cap same toe residual "<<std::abs(capped->ankle[0])*1000.F<<" mm (>12 mm gate)\n";
    Require(!step(.20F,.4375F,toe,{})&&!step(.3F,.0625F,heel,{}),"flight releases and next stance reanchors");

    // Existing vertical root curve exactly as authored in v03 receipt. It
    // uses the original locomotion sampling contract; no second root layer.
    const std::array heights{-.04F,-.058F,-.055F,-.0465F,-.038F,-.0325F,-.027F,-.005F,
        -.04F,-.058F,-.055F,-.0465F,-.038F,-.0325F,-.027F,-.005F,-.04F};
    std::vector<std::array<float,2>> keys;
    for(std::size_t i=0;i<heights.size();++i)keys.push_back({float(i)/16.F,heights[i]});
    Require(ValidMoveVisualRootYCurve(keys),"17 periodic reviewed root keys");
    for(std::size_t i=0;i<keys.size();++i)
    {
        Require(SampleMoveVisualRootYCurve(keys,keys[i][0])==keys[i][1],"exact root key");
        if(i)Require(std::abs(SampleMoveVisualRootYCurve(keys,(keys[i][0]+keys[i-1][0])*.5F)-
            (keys[i][1]+keys[i-1][1])*.5F)<1e-6F,"existing root interpolation");
    }
    keys.back()[1]=-.03F;Require(!ValidMoveVisualRootYCurve(keys),"nonperiodic root rejected");
    std::cout<<"v03 actual authored phases/landmark offsets, unchanged root curve, rolling migration vs measurable real drift and caps PASS\n";
}

CharacterMatrix At(float x,float y,float z)
{return {1,0,0,0,0,1,0,0,0,0,1,0,x,y,z,1};}
void CheckHeld(const ReviewedSupportContactPivot& pivot,const CharacterMatrix* actual_ankle=nullptr)
{
    const std::array<std::optional<std::uint32_t>,4> parents{std::nullopt,0,1,2};
    SupportSkinChain chain{{1,2,3},left,.08F};
    chain.contact_pivot=pivot;chain.max_planted_slip_mps=.12F;chain.max_support_edge_slip_mps=.6F;
    NativeSupportSkin skin;
    Require(skin.Bind(parents,chain),"bind reviewed chain");
    auto bad=chain;bad.contact_offset_m={0,0,.1F};Require(!skin.Bind(parents,bad),"cannot alias fixed offset");
    bad=chain;bad.max_correction_m=.1F;Require(!skin.Bind(parents,bad),"reviewed correction cap not raised");
    bad=chain;bad.max_planted_slip_mps=.24F;Require(!skin.Bind(parents,bad),"reviewed slip cap not raised");
    auto base=std::array{At(0,0,0),At(0,.8F,0),At(0,.4F,.15F),At(0,0,0)};
    if(actual_ankle)
    {
        base[3]=*actual_ankle;base[3][12]=base[3][13]=base[3][14]=0;
    }
    auto pose=base;
    constexpr HeldSupportTiming publish{1.F/60.F,true},held{1.F/60.F,false};
    Require(!skin.Apply(pose,{0,0,0},0,.0625F,true,false,base,0,publish,{},nullptr,.0625F)&&pose==base,
        "first real displayed heel remains immutable");
    pose=base;
    Require(skin.Apply(pose,{.02F,0,0},0,.125F,true,false,base,.18F,held,{},nullptr,.0625F)&&
        pose[0]==base[0]&&std::abs(pose[3][13]-base[3][13])<=.003F,
        "held exposed heel stays selected across unexposed live phase");
    for(unsigned i=0;i<12;++i)Require(pose[3][i]==base[3][i],"authored foot orientation preserved");
    auto invalid_reference=base;invalid_reference[3][0]=std::numeric_limits<float>::quiet_NaN();
    pose=base;
    Require(!skin.Apply(pose,{.02F,0,0},0,.125F,true,false,invalid_reference,.18F,held,{},nullptr,.125F)&&pose==base,
        "invalid same-pose basis fails closed");
    Require(!skin.Apply(pose,{.02F,0,0},0,.125F,true,false,base,0,publish,{},nullptr,.125F)&&pose==base,
        "invalid reference does not poison new contact anchor");
    pose=base;
    // A finite but degenerate displayed or reference basis is equally
    // invalid, even if it maps a landmark to the ankle without NaNs.
    auto singular=base;singular[3][0]=singular[3][1]=singular[3][2]=0;
    pose=singular;
    Require(!skin.Apply(pose,{.02F,0,0},0,.125F,true,false,base,0,publish,{},nullptr,.125F)&&pose==singular,
        "singular displayed ankle fails closed");
    pose=base;
    Require(!skin.Apply(pose,{.02F,0,0},0,.125F,true,false,singular,0,publish,{},nullptr,.125F)&&pose==base,
        "singular reference ankle fails closed");
    Require(!skin.Apply(pose,{.02F,0,0},0,.125F,true,false,base,0,publish,{},nullptr,.125F)&&pose==base,
        "singular basis does not poison anchor");
    pose=base;

    Require(!skin.Apply(pose,{.03F,0,0},0,.4375F,true,false,base,.18F,held,{},nullptr,.375F)&&
        pose==base&&!skin.InRelease(),"live airborne no hidden held bridge");
    Require(!skin.Apply(pose,{.04F,0,0},0,.125F,true,false,base,.18F,held,{},nullptr,.4375F)&&
        pose==base&&!skin.InRelease(),"exposed airborne no hidden support");
    Require(!skin.Apply(pose,{.05F,0,0},0,.125F,true,false,base,.18F,held)&&pose==base,
        "missing exposed phase rejected in held path");
    for(float invalid_dt:{0.F,.06F,std::numeric_limits<float>::quiet_NaN()})
    {
        skin.Reset();pose=base;
        Require(!skin.Apply(pose,{0,0,0},0,.125F,true,false,base,0,publish,{},nullptr,.125F),"valid contact before invalid timing");
        Require(skin.Apply(pose,{.02F,0,0},0,.14F,true,false,base,0,held,{},nullptr,.125F),"prior support before invalid timing");
        pose=base;
        Require(!skin.Apply(pose,{.1F,0,0},0,.15F,true,false,base,0,HeldSupportTiming{invalid_dt,false},{},nullptr,.125F)&&
            pose==base&&!skin.InRelease(),"invalid display timing fails before contact mutation");
        Require(!skin.Apply(pose,{.1F,0,0},0,.15F,true,false,base,0,publish,{},nullptr,.125F)&&pose==base,
            "invalid timing does not preserve stale anchor");
    }

    skin.Reset();pose=base;
    Require(!skin.Apply(pose,{0,0,0},0,.3125F,true)&&pose==base,"initial same toe capture");
    Require(skin.Apply(pose,{.10F,0,0},0,.33F,true)&&std::abs(pose[3][12]+.10F)>.012F&&
        std::abs(pose[3][12])<=.08001F,"real production Skin pivot cannot hide same-toe actor drift over cap");
    // Exercise the actual production held and publication bridge with
    // a real previous correction/grace, but zero measured reference rebase.
    // A large caller allowance does NOT expand the verified cap on its own.
    for(const auto timing:{held,publish})
    {
        skin.Reset();pose=base;
        Require(!skin.Apply(pose,{0,0,0},0,.3125F,true,false,base,.18F,publish,{},nullptr,.3125F),"capture shown toe");
        Require(skin.Apply(pose,{.02F,0,0},0,.32F,true,false,base,.18F,held,{},nullptr,.3125F),"establish real prior support");
        pose=base;
        Require(skin.Apply(pose,{.10F,0,0},0,.33F,true,false,base,.18F,timing,{},nullptr,.3125F)&&
            skin.LastSolve().bridge_requested&&!skin.LastSolve().bridge_solved&&
            std::abs(pose[3][12])<=.08001F&&std::abs(pose[3][12]+.10F)>.012F,
            "held/publication bridge cannot mask actual drift without measured rebase");
    }

    std::cout<<"12Hz exposed phase controls pivot; actual named landmark basis, immutable flight/root/orientation and strict cap PASS\n";
}

std::string Read(const std::filesystem::path& path)
{std::ifstream f(path,std::ios::binary);if(!f)throw std::runtime_error("missing signed fixture file");return {std::istreambuf_iterator<char>(f),{}};}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
std::uint32_t Node(const SkinnedCharacter& rig,std::string_view name)
{auto i=std::ranges::find(rig.node_names,name);Require(i!=rig.node_names.end(),"actual uniquely named ankle");return i-rig.node_names.begin();}
void CheckAsset(const std::filesystem::path& path)
{
    const auto descriptor=json::parse(Read(path));
    const auto& actor=descriptor.at("character");
    const auto manifest_path=path.parent_path()/actor.at("asset_manifest").get<std::string>();
    const auto manifest=json::parse(Read(manifest_path));
    const auto& runtime=manifest.at("runtime");
    const auto bytes=Read(manifest_path.parent_path()/runtime.at("entry").get<std::string>());
    Require(Hash(bytes)==runtime.at("sha256").get<std::string>(),"exact signed cooked asset bytes");
    const auto& move=actor.at("locomotion").at("move");
    const auto digest=move.at("sha256").get<std::string>();
    Require(Hash(Read(path.parent_path()/move.at("path").get<std::string>()))==digest,"exact existing signed Move bytes");
    std::string error;const auto rig=LoadSkinnedCharacterBytes(bytes,error);
    if(!rig)throw std::runtime_error(error);
    for(unsigned side=0;side<2;++side)
    {
        const auto ankle=Node(*rig,side?"Fate_Foot.R":"Fate_Foot.L");
        const auto pivot=Pivot(side!=0,digest);
        const auto authored=SerializeReviewedSupportPivot(pivot);
        Require(ParseReviewedSupportPivot(authored,*rig,ankle,digest)==pivot,"actual signed rigid native geometry and parser");
        Require(ValidateReviewedSupportPivotGeometry(*rig,ankle,pivot),"bind/inverse-bind 0.5mm exact source geometry");
        auto bad=authored;bad["heel_flat_toe_local_m"]["toe"][1]=.16;
        const auto reject=[&](const nlohmann::ordered_json& value,std::uint32_t bone,std::string_view hash) {
            try{(void)ParseReviewedSupportPivot(value,*rig,bone,hash);return false;}
            catch(const std::exception&){return true;}
        };
        Require(reject(bad,ankle,digest),"unverified local point rejected");
        bad=authored;bad["sole_material"]="missing";Require(reject(bad,ankle,digest),"unverified material rejected");
        bad=authored;std::swap(bad["heel_flat_toe_local_m"]["heel"],bad["heel_flat_toe_local_m"]["toe"]);
        Require(reject(bad,ankle,digest),"reverse heel/toe rejected");
        Require(reject(authored,Node(*rig,side?"Fate_Thigh.R":"Fate_Thigh.L"),digest),"wrong rigid bone rejected");
        Require(reject(authored,ankle,std::string(64,'0')),"stale reviewed Move hash rejected");
        if(!side)CheckHeld(pivot,&rig->bind_world[ankle]);
    }
    std::cout<<"Actual signed cooked GLB "<<Hash(bytes)<<" named foot rigid material geometry and malformed contracts PASS; no gait admitted\n";
#ifdef FATE_NATIVE_REVIEWED_SUPPORT_FULL_PROJECT
    // Exact original descriptor is read-only. Validate an in-memory variant
    // against the existing signed asset/Move. This proves Project schema
    // admission only, not approval of a new gait, and never renders or saves it.
    const auto original_bytes=Read(path);
    auto proposed=descriptor;
    auto& modes=proposed["character"]["locomotion"];
    auto& support=modes["walk_support"];
    for(unsigned i=0;i<2;++i)
    {
        auto& chain=support[i?"right":"left"];
        chain.erase("contact_offset_m");
        chain["contact_pivot"]=SerializeReviewedSupportPivot(Pivot(i!=0,digest));
        chain["phase"]=i?json{.5,.9,.015}:json{0,.4,.015};
    }
    const auto verify=[&](const json& candidate) {
        std::string diagnostic;NativeProjectSource source;
        return ValidateNativeProjectDescriptor(path.string().c_str(),candidate.dump(),diagnostic,source);
    };
    const auto loaded=verify(proposed);
    Require(loaded&&loaded->character_walk_support&&(*loaded->character_walk_support)[0].contact_pivot&&
        (*loaded->character_walk_support)[1].contact_pivot&&loaded->character_runtime_sha256==Hash(bytes),
        "actual full native Project loader recognizes optional reviewed pair and preserves signed runtime");
    auto malformed=proposed;malformed["character"]["locomotion"]["walk_support"]["right"].erase("contact_pivot");
    Require(!verify(malformed),"full loader rejects single new pivot");
    malformed=proposed;malformed["character"]["locomotion"]["walk_support"]["left"]["contact_offset_m"]={0,0,0};
    Require(!verify(malformed),"full loader rejects legacy and reviewed contact alias");
    malformed=proposed;malformed["character"]["locomotion"]["walk_support"]["left"]["contact_pivot"]["move_sha256"]=std::string(64,'0');
    Require(!verify(malformed),"full loader rejects stale signed Move");
    malformed=proposed;malformed["character"]["locomotion"]["walk_support"]["left"]["max_correction_m"]=.1;
    Require(!verify(malformed),"full loader rejects increased reviewed correction cap");
    auto lateral=proposed;
    auto& m=lateral["character"]["locomotion"];
    m["move_visual_root_y_curve"]=Curve(v03_heights);
    m["reviewed_move_visual_root_x_curve"]={{"version",1},{"move_sha256",digest},{"keys",Curve(v03_laterals)}};
    const auto loaded_lateral=verify(lateral);
    Require(loaded_lateral&&loaded_lateral->character_locomotion&&
        loaded_lateral->character_locomotion->reviewed_move_visual_root_x_curve==Curve(v03_laterals),
        "actual signed Project parser accepts explicit lateral profile with both rolling contracts");
    CheckReviewedLateral(*loaded_lateral->character,*loaded_lateral->character_locomotion);
    for(unsigned invalid=0;invalid<7;++invalid)
    {
        auto bad=lateral;auto& modes=bad["character"]["locomotion"];
        auto& profile=modes["reviewed_move_visual_root_x_curve"];
        if(invalid==0)profile["move_sha256"]=std::string(64,'0');
        else if(invalid==1)profile["version"]=2;
        else if(invalid==2)profile["keys"][1][1]=.021;
        else if(invalid==3)profile["keys"][1][0]=.03;
        else if(invalid==4)profile["keys"][16][1]=0;
        else if(invalid==5)modes.erase("walk_support");
        else modes.erase("move_visual_root_y_curve");
        Require(!verify(bad),"reject malformed/unbound reviewed lateral profile in actual Project");
    }

    Require(Read(path)==original_bytes,"in-memory parser tests must not modify fixture");
    std::cout<<"Real native Project in-memory reviewed schema positive and negative cases PASS; original descriptor exact\n";
#endif
}
}
int main(int argc,char** argv)
{
    try
    {
        Require(argc==1||argc==2,"optional signed actual diagnostic Project");
        const auto p=Pivot(false,std::string(64,'0'));
        CheckMath(p);CheckHeld(p);
        // Default CPU test also exercises actual Ozz sampling. The signed
        // Project fixture below repeats this test against all actual V03 joints.
        SkinnedCharacter rig;rig.bind_local={At(0,0,0),At(.1F,.3F,0)};
        rig.node_parents={std::nullopt,0U};
        const CharacterMotionClip still{.66666665F,{{0,{{0,{0,0,0,1}},{.66666665F,{0,0,0,1}}}}}};
        CharacterLocomotion loc{};loc.clips={still,still,still};loc.move_speed_mps=1.875F;loc.blend_seconds=.12F;
        loc.walk_cycle_meters=1.25F;CheckReviewedLateral(rig,loc);
        if(argc==2)CheckAsset(std::filesystem::u8path(argv[1]));
        return 0;
    }
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
