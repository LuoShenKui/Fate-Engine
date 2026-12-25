#include "native_edit_session.h"
#include "native_project_files.h"

#include <json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>

int main(int argc,char** argv)
{
    if (argc!=2) return 1;
    const auto path=std::filesystem::path(argv[1]);
    const auto snapshot=[&] {
        std::map<std::filesystem::path,std::string> files;
        for (const auto& entry:std::filesystem::directory_iterator(path.parent_path()))
            if (entry.is_regular_file() && entry.path()!=path)
                files.emplace(entry.path().filename(),ReadNativeSourceFile(entry.path()));
        return files;
    };
    const auto sources=snapshot();
    const auto before=ReadNativeSourceFile(path);
    std::string error;
    const auto original=NativeEditSession::Open(argv[1],error);
    if (!original || !original->Project().character_binds_player ||
        !original->Project().character_locomotion || original->Project().character_sprint) return 2;
    const NativeSprintSettings settings{{6,18,3.6F},
        NativeActionSmear{"J_Bip_R_Hand",{.04F,0.F,0.F},{.25F,.1F,.05F,.25F,1.5F}}};
    auto bad=settings;
    bad.burst.active_ticks=0;
    if (original->ConfigurePlayerSprint(bad,error) || ReadNativeSourceFile(path)!=before) return 3;
    bad=settings;
    bad.smear->attachment_node="Missing";
    if (original->ConfigurePlayerSprint(bad,error) || ReadNativeSourceFile(path)!=before) return 4;
    bool inspected=false;
    if (original->ConfigurePlayerSprint(settings,error,[&](const NativeProject& next,std::string& diagnostic) {
        inspected=next.character_sprint==settings.burst && next.character_sprint_smear==settings.smear;
        diagnostic="Deliberate renderer preflight failure";
        return false;
    }) || !inspected || ReadNativeSourceFile(path)!=before || snapshot()!=sources) return 5;
    const auto saved=original->ConfigurePlayerSprint(settings,error);
    const auto reopened=NativeEditSession::Open(argv[1],error);
    if (!saved || !reopened || reopened->Project().character_sprint!=settings.burst ||
        reopened->Project().character_sprint_smear!=settings.smear || snapshot()!=sources)
    {
        std::cerr<<error<<'\n';
        return 6;
    }
    const auto after=ReadNativeSourceFile(path);
    if (original->ConfigurePlayerSprint(settings,error) || ReadNativeSourceFile(path)!=after) return 7;
    const auto clip_file=std::filesystem::path("fixture_air.json");
    if (reopened->ConfigurePlayerSprintMotion("../unrelated.motion.json",error) ||
        reopened->ConfigurePlayerSprintMotion("missing.motion.json",error) ||
        reopened->ConfigurePlayerSprintMotion(clip_file,error,[](const NativeProject&,std::string& why) {
            why="Rejected before the atomic save."; return false;
        }) ||
        ReadNativeSourceFile(path)!=after || snapshot()!=sources) return 10;
    const auto action=reopened->ConfigurePlayerSprintMotion(clip_file,error);
    const auto reloaded=NativeEditSession::Open(argv[1],error);
    if (!action || !reloaded || !reloaded->Project().character_locomotion ||
        !reloaded->Project().character_locomotion->sprint_clip || reloaded->Project().character_sprint!=settings.burst ||
        reloaded->Project().character_sprint_smear!=settings.smear || snapshot()!=sources) return 11;
    // Seed the runtime-authored field in this temporary fixture; the sprint
    // tuning panel must not drop or alter a child it doesn't edit yet.
    auto descriptor=nlohmann::ordered_json::parse(ReadNativeSourceFile(path));
    descriptor.at("character").at("sprint")["ribbon"]=nlohmann::ordered_json::parse(R"({
        "base":{"node":"J_Bip_R_Hand","offset_meters":[0,0,0]},
        "tip":{"node":"J_Bip_R_Hand","offset_meters":[0,0.35,0]},
        "duration_seconds":0.25,"lifetime_seconds":0.2,"teleport_meters":1.0
    })");
    {
        std::ofstream output(path,std::ios::binary | std::ios::trunc);
        output<<descriptor.dump(2)<<'\n';
        if (!output) return 14;
    }
    const auto authored=NativeEditSession::Open(argv[1],error);
    if (!authored || !authored->Project().character_sprint_ribbon) return 15;
    const auto tuned=authored->ConfigurePlayerSprint(NativeSprintSettings{settings.burst,{}},error);
    if (!tuned || !tuned->Project().character_locomotion->sprint_clip ||
        tuned->Project().character_sprint_smear ||
        tuned->Project().character_sprint_ribbon!=authored->Project().character_sprint_ribbon) return 12;
    const auto plain=tuned->ConfigurePlayerSprintMotion(std::nullopt,error);
    if (!plain || plain->Project().character_locomotion->sprint_clip ||
        plain->Project().character_sprint_ribbon!=authored->Project().character_sprint_ribbon) return 13;
    if (!plain || plain->Project().character_sprint!=settings.burst || plain->Project().character_sprint_smear)
        return 8;
    const auto cleared=plain->ConfigurePlayerSprint(std::nullopt,error);
    const auto cold=NativeEditSession::Open(argv[1],error);
    if (!cleared || !cold || cold->Project().character_sprint || cold->Project().character_sprint_smear ||
        cold->Project().character_sprint_ribbon ||
        ReadNativeSourceFile(path).find("\"sprint\"")!=std::string::npos || snapshot()!=sources) return 9;
    const auto walk_before=ReadNativeSourceFile(path);
    const auto speed=cold->Project().character_locomotion->move_speed_mps;
    if (cold->ConfigureWalkCycleDistance(0.F,error) ||
        cold->ConfigureWalkCycleDistance(std::numeric_limits<float>::quiet_NaN(),error) ||
        ReadNativeSourceFile(path)!=walk_before) return 16;
    bool walk_inspected=false;
    if (cold->ConfigureWalkCycleDistance(1.22F,error,
          [&](const NativeProject& next,std::string& diagnostic) {
              walk_inspected=next.character_locomotion->walk_cycle_meters==1.22F &&
                  next.character_locomotion->move_speed_mps==speed;
              diagnostic="Rejected by test viewport.";
              return false;
          }) || !walk_inspected || error!="Rejected by test viewport." ||
          ReadNativeSourceFile(path)!=walk_before) return 17;
    const auto calibrated=cold->ConfigureWalkCycleDistance(1.22F,error);
    const auto walk_cold=NativeEditSession::Open(argv[1],error);
    if (!calibrated || !walk_cold || walk_cold->Project().character_locomotion->walk_cycle_meters!=1.22F ||
        walk_cold->Project().character_locomotion->move_speed_mps!=speed || snapshot()!=sources) return 18;
    const auto walk_after=ReadNativeSourceFile(path);
    auto without_calibration=nlohmann::ordered_json::parse(walk_after);
    without_calibration.at("character").at("locomotion").erase("walk_cycle_meters");
    if (without_calibration!=nlohmann::ordered_json::parse(walk_before) ||
        cold->ConfigureWalkCycleDistance(1.50F,error) || ReadNativeSourceFile(path)!=walk_after) return 19;
    const auto automatic=walk_cold->ConfigureWalkCycleDistance(std::nullopt,error);
    const auto walk_reset=NativeEditSession::Open(argv[1],error);
    if (!automatic || !walk_reset || walk_reset->Project().character_locomotion->walk_cycle_meters ||
        ReadNativeSourceFile(path)!=walk_before || snapshot()!=sources) return 20;
    const auto& nodes=walk_reset->Project().character->node_names;
    const auto find_node=[&](const std::string& name) {
        return static_cast<std::uint32_t>(std::ranges::find(nodes,name)-nodes.begin());
    };
    const auto leg=[&](const std::string& prefix,SupportWindow window) {
        return SupportSkinChain{{find_node(prefix+"UpperLeg"),find_node(prefix+"LowerLeg"),
            find_node(prefix+"Foot")},window,.08F};
    };
    std::array contacts{leg("J_Bip_L_",{.24F,.36F,.02F}),leg("J_Bip_R_",{.74F,.87F,.02F})};
    contacts[0].contact_offset_m={-.002F,-.104F,-.160F};
    contacts[1].contact_offset_m={.002F,-.104F,-.160F};
    contacts[0].max_knee_swivel_degrees=6.F;
    contacts[0].reproject_springs_on_publication=true;
    contacts[0].max_planted_slip_mps=.12F;
    contacts[0].max_support_edge_slip_mps=.60F;
    auto invalid_contacts=contacts;
    invalid_contacts[1]=invalid_contacts[0];
    if (walk_reset->ConfigureWalkSupport(invalid_contacts,error) ||
        error.find("overlap")==std::string::npos || ReadNativeSourceFile(path)!=walk_before) return 21;
    invalid_contacts=contacts;
    std::swap(invalid_contacts[0].nodes[0],invalid_contacts[0].nodes[2]);
    if (walk_reset->ConfigureWalkSupport(invalid_contacts,error) ||
        ReadNativeSourceFile(path)!=walk_before) return 22;
    invalid_contacts=contacts;invalid_contacts[0].max_planted_slip_mps=.01F;
    if (walk_reset->ConfigureWalkSupport(invalid_contacts,error) || ReadNativeSourceFile(path)!=walk_before) return 46;
    invalid_contacts=contacts;invalid_contacts[0].max_support_edge_slip_mps=.23F;
    if (walk_reset->ConfigureWalkSupport(invalid_contacts,error) || ReadNativeSourceFile(path)!=walk_before) return 132;
    invalid_contacts=contacts;invalid_contacts[0].max_support_edge_slip_mps=3.61F;
    if (walk_reset->ConfigureWalkSupport(invalid_contacts,error) || ReadNativeSourceFile(path)!=walk_before) return 133;
    bool observed_contacts=false;
    if (walk_reset->ConfigureWalkSupport(contacts,error,
        [&](const NativeProject& next,std::string& diagnostic) {
            observed_contacts=next.character_walk_support==contacts;
            diagnostic="Rejected contacts in test viewport.";
            return false;
        }) || !observed_contacts || ReadNativeSourceFile(path)!=walk_before) return 23;
    const auto contact_saved=walk_reset->ConfigureWalkSupport(contacts,error);
    const auto contact_cold=NativeEditSession::Open(argv[1],error);
    if (!contact_saved || !contact_cold || contact_cold->Project().character_walk_support!=contacts ||
        snapshot()!=sources) return 24;
    const auto contact_bytes=ReadNativeSourceFile(path);
    auto without_contacts=nlohmann::ordered_json::parse(contact_bytes);
    without_contacts.at("character").at("locomotion").erase("walk_support");
    if (without_contacts!=nlohmann::ordered_json::parse(walk_before) ||
        walk_reset->ConfigureWalkSupport(contacts,error) ||
        error.find("changed on disk")==std::string::npos ||
        ReadNativeSourceFile(path)!=contact_bytes) return 25;
    // DCC-authored JSON may use concise decimals. Editing a different
    // per-foot parameter must not widen every original numeric value.
    {
        auto short_document=nlohmann::ordered_json::parse(contact_bytes);
        auto& authored_support=short_document.at("character").at("locomotion").at("walk_support");
        // DCC may sign a different field order and explicit defaults. Adding
        // then clearing an unrelated numeric author option must restore keys
        // and numeric spelling rather than merely a semantically equal object.
        auto left=authored_support.at("left"),right=authored_support.at("right");
        auto reordered_left=nlohmann::ordered_json::object();
        for (const auto* key:{"nodes","phase","max_correction_m","reproject_springs_on_publication","contact_offset_m",
            "max_knee_swivel_degrees","max_planted_slip_mps","max_support_edge_slip_mps"})
            if(left.contains(key))reordered_left[key]=left.at(key);
        right["max_support_edge_slip_mps"]=3.6;
        right["max_knee_swivel_degrees"]=0;
        right["reproject_springs_on_publication"]=false;
        authored_support=nlohmann::ordered_json{{"right",right},{"left",reordered_left}};
        auto& authored_left=authored_support.at("left");
        authored_left["phase"]={.24,.36,.02};
        authored_left["max_correction_m"]=.08;
        authored_left["contact_offset_m"]={-.002,-.104,-.160};
        authored_left["max_planted_slip_mps"]=.12;
        authored_left["max_support_edge_slip_mps"]=.60;
        const auto short_bytes=short_document.dump(2)+'\n';
        {std::ofstream f(path,std::ios::binary|std::ios::trunc);f<<short_bytes;}
        auto precise=NativeEditSession::Open(argv[1],error);
        if (!precise || precise->Project().character_walk_support!=contacts) return 90;
        auto changed=contacts;changed[0].max_knee_swivel_degrees=3.F;
        const auto precision_save=precise->ConfigureWalkSupport(changed,error);
        if (!precision_save) return 91;
        auto changed_document=nlohmann::ordered_json::parse(ReadNativeSourceFile(path));
        auto& changed_left=changed_document.at("character").at("locomotion").at("walk_support").at("left");
        const auto& changed_support=changed_document.at("character").at("locomotion").at("walk_support");
        if (changed_support.at("right")!=right || changed_support.begin().key()!="right" ||
            changed_left.at("phase")!=authored_left.at("phase") ||
            changed_left.at("max_correction_m")!=authored_left.at("max_correction_m") ||
            changed_left.at("contact_offset_m")!=authored_left.at("contact_offset_m") ||
            changed_left.at("max_support_edge_slip_mps")!=authored_left.at("max_support_edge_slip_mps")) return 92;
        auto precise_cold=NativeEditSession::Open(argv[1],error);
        if (!precise_cold || !precise_cold->ConfigureWalkSupport(contacts,error) ||
            ReadNativeSourceFile(path)!=short_bytes || snapshot()!=sources) return 93;
        {std::ofstream f(path,std::ios::binary|std::ios::trunc);f<<contact_bytes;}
    }
    const VisualSwingArcStyle arc{50.F,62.F,25.F,38.F},invalid_arc{60.F,60.F};
    const int original_cadence=contact_cold->Project().character_pose_hz;
    auto arc_base=NativeEditSession::Open(argv[1],error);
    if (!original_cadence) arc_base=contact_cold->ConfigureCharacterPoseExposure(12,error);
    if (!arc_base) return 34;
    const auto arc_base_bytes=ReadNativeSourceFile(path);
    if (arc_base->ConfigureMoveVisualSwingArc(invalid_arc,error) ||
        ReadNativeSourceFile(path)!=arc_base_bytes) return 35;
    bool arc_inspected=false;
    if (arc_base->ConfigureMoveVisualSwingArc(arc,error,
        [&](const NativeProject& next,std::string& diagnostic) {
            arc_inspected=next.character_visual_swing_arc==arc &&
                next.character_walk_support==contacts;
            diagnostic="Rejected arc in test viewport.";return false;
        }) || !arc_inspected || ReadNativeSourceFile(path)!=arc_base_bytes) return 36;
    const auto arc_saved=arc_base->ConfigureMoveVisualSwingArc(arc,error);
    auto arc_cold=NativeEditSession::Open(argv[1],error);
    if (!arc_saved || !arc_cold || arc_cold->Project().character_visual_swing_arc!=arc ||
        snapshot()!=sources) return 37;
    const auto arc_bytes=ReadNativeSourceFile(path);
    auto without_arc=nlohmann::ordered_json::parse(arc_bytes);
    without_arc.at("character").at("locomotion").erase("move_visual_swing_arc");
    if (without_arc!=nlohmann::ordered_json::parse(arc_base_bytes) ||
        arc_base->ConfigureMoveVisualSwingArc(arc,error) ||
        ReadNativeSourceFile(path)!=arc_bytes) return 38;
    if (arc_cold->ConfigureWalkSupport(std::nullopt,error) ||
        error.find("swing arc")==std::string::npos ||
        arc_cold->ConfigureCharacterPoseExposure(0,error) ||
        error.find("swing arc")==std::string::npos ||
        ReadNativeSourceFile(path)!=arc_bytes) return 39;
    const auto arc_paths=arc_cold->PlayerMotionPaths();
    if (!arc_paths) return 40;
    const std::array<std::filesystem::path,3> replacement{arc_paths->locomotion[0],arc_paths->locomotion[2],arc_paths->locomotion[2]};
    if (arc_cold->ConfigurePlayerLocomotion(replacement,speed,.15F,error) ||
        error.find("swing arc")==std::string::npos || ReadNativeSourceFile(path)!=arc_bytes) return 41;
    auto arc_reset=arc_cold->ConfigureMoveVisualSwingArc(std::nullopt,error);
    if (!arc_reset || arc_reset->Project().character_visual_swing_arc ||
        ReadNativeSourceFile(path)!=arc_base_bytes) return 42;
    if (!original_cadence) arc_reset=arc_reset->ConfigureCharacterPoseExposure(0,error);
    if (!arc_reset || ReadNativeSourceFile(path)!=contact_bytes || snapshot()!=sources) return 43;
    const auto contact_clear=arc_reset->ConfigureWalkSupport(std::nullopt,error);
    const auto contact_clear_cold=NativeEditSession::Open(argv[1],error);
    if (!contact_clear || !contact_clear_cold || contact_clear_cold->Project().character_walk_support ||
        ReadNativeSourceFile(path)!=walk_before || snapshot()!=sources) return 26;
    const std::vector<std::array<float,2>> curve{{0.F,0.F},{.5F,-.04F},{1.F,0.F}};
    const std::vector<std::array<float,2>> invalid_height{{0.F,0.F},{1.F,.01F}};
    if (contact_clear_cold->ConfigureMoveVisualRootYCurve(invalid_height,error) ||
        ReadNativeSourceFile(path)!=walk_before) return 27;
    bool curve_inspected=false;
    if (contact_clear_cold->ConfigureMoveVisualRootYCurve(curve,error,
        [&](const NativeProject& next,std::string& diagnostic) {
            curve_inspected=next.character_locomotion->move_visual_root_y_curve==curve;
            diagnostic="Rejected curve in test viewport.";return false;
        }) || !curve_inspected || ReadNativeSourceFile(path)!=walk_before) return 28;
    const auto curve_saved=contact_clear_cold->ConfigureMoveVisualRootYCurve(curve,error);
    const auto curve_cold=NativeEditSession::Open(argv[1],error);
    if (!curve_saved || !curve_cold || curve_cold->Project().character_locomotion->move_visual_root_y_curve!=curve ||
        snapshot()!=sources) return 29;
    const auto curve_bytes=ReadNativeSourceFile(path);
    if (contact_clear_cold->ConfigureMoveVisualRootYCurve(curve,error) || ReadNativeSourceFile(path)!=curve_bytes) return 30;
    const auto paths=curve_cold->PlayerMotionPaths();
    if (!paths) return 32;
    const std::array<std::filesystem::path,3> different_move{paths->locomotion[0],paths->locomotion[2],paths->locomotion[2]};
    if (curve_cold->ConfigurePlayerLocomotion(different_move,speed,.15F,error) ||
        error.find("visual height")==std::string::npos || ReadNativeSourceFile(path)!=curve_bytes) return 33;
    const auto curve_clear=curve_cold->ConfigureMoveVisualRootYCurve({},error);
    const auto curve_reset=NativeEditSession::Open(argv[1],error);
    if (!curve_clear || !curve_reset || !curve_reset->Project().character_locomotion->move_visual_root_y_curve.empty() ||
        ReadNativeSourceFile(path)!=walk_before || snapshot()!=sources) return 31;
    const auto air_paths=curve_reset->PlayerMotionPaths();
    if (!air_paths || curve_reset->Project().character_locomotion->air_one_shot) return 44;
    const std::array<std::filesystem::path,3> air_clips{air_paths->locomotion[0],air_paths->locomotion[1],air_paths->locomotion[2]};
    bool air_inspected=false;
    const auto blend=curve_reset->Project().character_locomotion->blend_seconds;
    if (curve_reset->ConfigurePlayerLocomotion(air_clips,speed,blend,error,
        [&](const NativeProject& next,std::string& why) {
            air_inspected=next.character_locomotion->air_one_shot; why="Air preflight rejected."; return false;
        },true) || !air_inspected || ReadNativeSourceFile(path)!=walk_before || snapshot()!=sources) return 45;
    const auto air_saved=curve_reset->ConfigurePlayerLocomotion(air_clips,speed,blend,error,{},true);
    const auto air_cold=NativeEditSession::Open(argv[1],error);
    if (!air_saved || !air_cold || !air_cold->Project().character_locomotion->air_one_shot || snapshot()!=sources) return 46;
    const auto air_bytes=ReadNativeSourceFile(path);
    auto air_json=nlohmann::ordered_json::parse(air_bytes);
    air_json.at("character").at("locomotion").erase("air_playback");
    if (air_json!=nlohmann::ordered_json::parse(walk_before) ||
        curve_reset->ConfigurePlayerLocomotion(air_clips,speed,blend,error,{},true) ||
        ReadNativeSourceFile(path)!=air_bytes) return 47;
    const auto preserve=air_cold->ConfigurePlayerLocomotion(air_clips,speed,blend,error);
    if (!preserve || !preserve->Project().character_locomotion->air_one_shot || ReadNativeSourceFile(path)!=air_bytes) return 48;
    const auto air_clear=preserve->ConfigurePlayerLocomotion(air_clips,speed,blend,error,{},false);
    if (!air_clear || air_clear->Project().character_locomotion->air_one_shot || ReadNativeSourceFile(path)!=walk_before || snapshot()!=sources) return 49;
    for (const nlohmann::ordered_json bad_air : {nlohmann::ordered_json("bad"),nlohmann::ordered_json(true),nlohmann::ordered_json(7)})
    {
        auto broken=nlohmann::ordered_json::parse(walk_before);
        broken.at("character").at("locomotion")["air_playback"]=bad_air;
        { std::ofstream file(path,std::ios::binary|std::ios::trunc); file<<broken.dump(2)<<'\n'; }
        if (NativeEditSession::Open(argv[1],error) || error.find("air_playback")==std::string::npos || snapshot()!=sources) return 50;
    }
    { std::ofstream file(path,std::ios::binary|std::ios::trunc); file<<walk_before; }
    if (!NativeEditSession::Open(argv[1],error) || snapshot()!=sources) return 51;
    auto transition_base=NativeEditSession::Open(argv[1],error);
    const CharacterLocomotionTransitionBlend transition{.08F,.10F};
    bool transition_inspected=false;
    if (!transition_base || transition_base->ConfigurePlayerLocomotion(air_clips,speed,blend,error,
        [&](const NativeProject& candidate,std::string& why) {
            transition_inspected=candidate.character_locomotion->transition_blend==transition;
            why="Rejected transition.";return false;
        },std::nullopt,transition) || !transition_inspected || ReadNativeSourceFile(path)!=walk_before || snapshot()!=sources) return 120;
    auto transition_saved=transition_base->ConfigurePlayerLocomotion(air_clips,speed,blend,error,{},std::nullopt,transition);
    auto transition_cold=NativeEditSession::Open(argv[1],error);
    if (!transition_saved || !transition_cold || transition_cold->Project().character_locomotion->transition_blend!=transition || snapshot()!=sources) return 121;
    auto transition_bytes=ReadNativeSourceFile(path);
    auto transition_json=nlohmann::ordered_json::parse(transition_bytes);
    auto& transition_modes=transition_json.at("character").at("locomotion");
    // Human compact decimals must not be expanded by an unrelated save.
    transition_modes["idle_to_move_blend_seconds"]=.08;
    transition_modes["move_to_idle_blend_seconds"]=.10;
    transition_bytes=transition_json.dump(2)+'\n';
    { std::ofstream file(path,std::ios::binary|std::ios::trunc); file<<transition_bytes; }
    transition_cold=NativeEditSession::Open(argv[1],error);
    if (!transition_cold || !transition_cold->ConfigurePlayerLocomotion(air_clips,speed,blend,error) ||
        !transition_cold->ConfigurePlayerLocomotion(air_clips,speed,blend,error,{},std::nullopt,transition) ||
        ReadNativeSourceFile(path)!=transition_bytes || snapshot()!=sources) return 122;
    if (transition_cold->ConfigurePlayerLocomotion(air_clips,speed,blend,error,{},std::nullopt,CharacterLocomotionTransitionBlend{.01F,.10F}) ||
        ReadNativeSourceFile(path)!=transition_bytes) return 123;
    auto transition_clear=transition_cold->ConfigurePlayerLocomotion(air_clips,speed,blend,error,{},std::nullopt,CharacterLocomotionTransitionBlend{});
    if (!transition_clear || transition_clear->Project().character_locomotion->transition_blend!=CharacterLocomotionTransitionBlend{} ||
        ReadNativeSourceFile(path)!=walk_before || snapshot()!=sources) return 124;
    for (const nlohmann::ordered_json bad : {nlohmann::ordered_json("fast"),nlohmann::ordered_json(true),
        nlohmann::ordered_json(nullptr),nlohmann::ordered_json(.024),nlohmann::ordered_json(2.01)})
    {
        auto broken=nlohmann::ordered_json::parse(walk_before);
        broken.at("character").at("locomotion")["idle_to_move_blend_seconds"]=bad;
        { std::ofstream file(path,std::ios::binary|std::ios::trunc); file<<broken.dump(2)<<'\n'; }
        if (NativeEditSession::Open(argv[1],error) || snapshot()!=sources) return 125;
    }
    { std::ofstream file(path,std::ios::binary|std::ios::trunc); file<<walk_before; }
    auto phase_base=NativeEditSession::Open(argv[1],error);
    const CharacterLocomotionTransitionBlend entry{.08F,.10F,.85F};
    bool phase_inspected=false;
    if (!phase_base || phase_base->ConfigurePlayerLocomotion(air_clips,speed,blend,error,
        [&](const NativeProject& candidate,std::string& why) {
            phase_inspected=candidate.character_locomotion->transition_blend==entry;
            why="Rejected Move phase.";return false;
        },std::nullopt,entry) || !phase_inspected || ReadNativeSourceFile(path)!=walk_before || snapshot()!=sources) return 126;
    auto phase_saved=phase_base->ConfigurePlayerLocomotion(air_clips,speed,blend,error,{},std::nullopt,entry);
    auto phase_cold=NativeEditSession::Open(argv[1],error);
    if (!phase_saved || !phase_cold || phase_cold->Project().character_locomotion->transition_blend!=entry || snapshot()!=sources) return 127;
    auto phase_bytes=ReadNativeSourceFile(path);
    auto phase_json=nlohmann::ordered_json::parse(phase_bytes);
    phase_json.at("character").at("locomotion")["idle_to_move_phase"]=.85;
    phase_bytes=phase_json.dump(2)+'\n';
    {std::ofstream file(path,std::ios::binary|std::ios::trunc);file<<phase_bytes;}
    phase_cold=NativeEditSession::Open(argv[1],error);
    if (!phase_cold || !phase_cold->ConfigurePlayerLocomotion(air_clips,speed,blend,error,{},std::nullopt,entry) ||
        ReadNativeSourceFile(path)!=phase_bytes || snapshot()!=sources) return 128;
    if (phase_cold->ConfigurePlayerLocomotion(air_clips,speed,blend,error,{},std::nullopt,CharacterLocomotionTransitionBlend{.08F,.10F,1.F}) ||
        ReadNativeSourceFile(path)!=phase_bytes) return 129;
    auto phase_clear=phase_cold->ConfigurePlayerLocomotion(air_clips,speed,blend,error,{},std::nullopt,CharacterLocomotionTransitionBlend{});
    if (!phase_clear || phase_clear->Project().character_locomotion->transition_blend!=CharacterLocomotionTransitionBlend{} ||
        ReadNativeSourceFile(path)!=walk_before || snapshot()!=sources) return 130;
    for (const nlohmann::ordered_json bad : {nlohmann::ordered_json("phase"),nlohmann::ordered_json(true),
        nlohmann::ordered_json(nullptr),nlohmann::ordered_json(-.01),nlohmann::ordered_json(1)})
    {
        auto broken=nlohmann::ordered_json::parse(walk_before);
        broken.at("character").at("locomotion")["idle_to_move_phase"]=bad;
        {std::ofstream file(path,std::ios::binary|std::ios::trunc);file<<broken.dump(2)<<'\n';}
        if (NativeEditSession::Open(argv[1],error) || snapshot()!=sources) return 131;
    }
    {std::ofstream file(path,std::ios::binary|std::ios::trunc);file<<walk_before;}
    auto state_base=NativeEditSession::Open(argv[1],error);
    if(!state_base)return 52;
    const auto old_hz=state_base->Project().character_pose_hz;
    if(!old_hz){
        if(state_base->ConfigureCharacterStatePoseExposure(std::array<int,4>{12,30,24,30},error)||ReadNativeSourceFile(path)!=walk_before)return 53;
        state_base=state_base->ConfigureCharacterPoseExposure(30,error);
    }
    if(!state_base)return 54;
    const auto state_before=ReadNativeSourceFile(path);
    const std::array<int,4> desired_rates{12,30,24,30};
    if(state_base->ConfigureCharacterStatePoseExposure(std::array<int,4>{12,29,24,30},error)||
       state_base->ConfigureCharacterStatePoseExposure(std::nullopt,error)||ReadNativeSourceFile(path)!=state_before)return 55;
    bool state_inspected=false;
    if(state_base->ConfigureCharacterStatePoseExposure(desired_rates,error,[&](const NativeProject& candidate,std::string& why){
        state_inspected=candidate.character_pose_hz_by_state==desired_rates;why="Rejected state cadence.";return false;
    })||!state_inspected||ReadNativeSourceFile(path)!=state_before||snapshot()!=sources)return 56;
    auto state_saved=state_base->ConfigureCharacterStatePoseExposure(desired_rates,error);
    auto state_cold=NativeEditSession::Open(argv[1],error);
    if(!state_saved||!state_cold||state_cold->Project().character_pose_hz_by_state!=desired_rates||snapshot()!=sources)return 57;
    const auto state_after=ReadNativeSourceFile(path);
    auto state_json=nlohmann::ordered_json::parse(state_after);state_json["character"].erase("presentation_pose_hz_by_state");
    if(state_json!=nlohmann::ordered_json::parse(state_before)||
        state_cold->ConfigureCharacterPoseExposure(0,error)||
        state_base->ConfigureCharacterStatePoseExposure(desired_rates,error)||
        ReadNativeSourceFile(path)!=state_after)return 58;
    // A refinement is invalid unless the same Project has authored support and stride.
    if(state_cold->ConfigureCharacterStatePoseExposure(desired_rates,error,{},true)||
        ReadNativeSourceFile(path)!=state_after)return 134;
    auto refine_cal=state_cold->ConfigureWalkCycleDistance(1.22F,error);
    auto refine_support=refine_cal?refine_cal->ConfigureWalkSupport(contacts,error):std::nullopt;
    if(!refine_support)return 135;
    const auto refine_before=ReadNativeSourceFile(path);
    bool refinement_seen=false;
    if(refine_support->ConfigureCharacterStatePoseExposure(desired_rates,error,
        [&](const NativeProject& candidate,std::string& diagnostic){
            refinement_seen=candidate.character_move_swing_refinement;
            diagnostic="Rejected refinement by viewport.";return false;
        },true)||!refinement_seen||ReadNativeSourceFile(path)!=refine_before||snapshot()!=sources)return 136;
    auto refine_on=refine_support->ConfigureCharacterStatePoseExposure(desired_rates,error,{},true);
    auto refine_cold=NativeEditSession::Open(argv[1],error);
    if(!refine_on||!refine_cold||!refine_cold->Project().character_move_swing_refinement||
        refine_cold->Project().character_pose_hz_by_state!=desired_rates||snapshot()!=sources)return 137;
    const auto refine_after=ReadNativeSourceFile(path);
    auto refine_doc=nlohmann::ordered_json::parse(refine_after);
    refine_doc.at("character").erase("presentation_move_swing_refinement");
    if(refine_doc!=nlohmann::ordered_json::parse(refine_before)||
        refine_support->ConfigureCharacterStatePoseExposure(desired_rates,error,{},true)||
        refine_cold->ConfigureCharacterStatePoseExposure(std::array<int,4>{12,24,24,30},error,{},true)||
        ReadNativeSourceFile(path)!=refine_after)return 138;
    for(const nlohmann::ordered_json bad : {nlohmann::ordered_json("true"),nlohmann::ordered_json(1),
        nlohmann::ordered_json(nullptr)})
    {
        auto invalid=nlohmann::ordered_json::parse(refine_after);
        invalid.at("character")["presentation_move_swing_refinement"]=bad;
        {std::ofstream file(path,std::ios::binary|std::ios::trunc);file<<invalid.dump(2)<<'\n';}
        if(NativeEditSession::Open(argv[1],error)||snapshot()!=sources)return 139;
    }
    {std::ofstream file(path,std::ios::binary|std::ios::trunc);file<<refine_after;}
    refine_cold=NativeEditSession::Open(argv[1],error);
    bool stop_seen=false;
    if(!refine_cold||refine_cold->ConfigureCharacterStatePoseExposure(desired_rates,error,
        [&](const NativeProject& candidate,std::string& why){
            stop_seen=candidate.character_stop_transition_refinement&&candidate.character_move_swing_refinement;
            why="Rejected stop refinement by viewport.";return false;
        },true,true)||!stop_seen||ReadNativeSourceFile(path)!=refine_after||snapshot()!=sources)return 145;
    auto stop_on=refine_cold->ConfigureCharacterStatePoseExposure(desired_rates,error,{},true,true);
    auto stop_cold=NativeEditSession::Open(argv[1],error);
    if(!stop_on||!stop_cold||!stop_cold->Project().character_stop_transition_refinement||
        !stop_cold->Project().character_move_swing_refinement||snapshot()!=sources)return 146;
    const auto stop_after=ReadNativeSourceFile(path);
    auto stop_doc=nlohmann::ordered_json::parse(stop_after);
    stop_doc.at("character").erase("presentation_stop_transition_refinement");
    if(stop_doc!=nlohmann::ordered_json::parse(refine_after)||
        stop_cold->ConfigureCharacterStatePoseExposure(std::array<int,4>{24,30,24,30},error,{},true,true)||
        ReadNativeSourceFile(path)!=stop_after)return 147;
    for(const nlohmann::ordered_json bad : {nlohmann::ordered_json("true"),nlohmann::ordered_json(1),nlohmann::ordered_json(nullptr)})
    {
        auto invalid=nlohmann::ordered_json::parse(stop_after);
        invalid.at("character")["presentation_stop_transition_refinement"]=bad;
        {std::ofstream file(path,std::ios::binary|std::ios::trunc);file<<invalid.dump(2)<<'\n';}
        if(NativeEditSession::Open(argv[1],error)||snapshot()!=sources)return 148;
    }
    {std::ofstream file(path,std::ios::binary|std::ios::trunc);file<<stop_after;}
    stop_cold=NativeEditSession::Open(argv[1],error);
    auto stop_off=stop_cold?stop_cold->ConfigureCharacterStatePoseExposure(desired_rates,error,{},true,false):std::nullopt;
    if(!stop_off||stop_off->Project().character_stop_transition_refinement||
        ReadNativeSourceFile(path)!=refine_after||snapshot()!=sources)return 149;
    refine_cold=NativeEditSession::Open(argv[1],error);
    MoveExposureRefinement move_profile{true,std::array<std::array<float,2>,2>{{{.09F,.175F},{.60F,.65F}}}};
    bool phase_seen=false;
    if(!refine_cold||refine_cold->ConfigureCharacterStatePoseExposure(desired_rates,error,
        [&](const NativeProject& candidate,std::string& why){
            phase_seen=candidate.character_move_exposure_refinement==move_profile;
            why="Rejected Move profile.";return false;
        },true,false,move_profile)||!phase_seen||ReadNativeSourceFile(path)!=refine_after||snapshot()!=sources)return 150;
    auto phase_on=refine_cold->ConfigureCharacterStatePoseExposure(desired_rates,error,{},true,false,move_profile);
    auto move_refinement_cold=NativeEditSession::Open(argv[1],error);
    if(!phase_on||!move_refinement_cold||move_refinement_cold->Project().character_move_exposure_refinement!=move_profile||snapshot()!=sources)return 151;
    const auto phase_after=ReadNativeSourceFile(path);
    auto phase_doc=nlohmann::ordered_json::parse(phase_after);
    phase_doc.at("character").erase("presentation_move_exposure_refinement");
    if(phase_doc!=nlohmann::ordered_json::parse(refine_after))return 152;
    for(auto bad : {nlohmann::ordered_json{{"startup",1}},nlohmann::ordered_json{{"startup",true},{"settled_windows",{{.1,.2},{.15,.25}}}},nlohmann::ordered_json{{"startup",true},{"settled_windows",{{.1,.7},{.8,.9}}}}})
    {
        auto invalid=nlohmann::ordered_json::parse(phase_after);
        invalid.at("character")["presentation_move_exposure_refinement"]=bad;
        {std::ofstream file(path,std::ios::binary|std::ios::trunc);file<<invalid.dump(2)<<'\n';}
        if(NativeEditSession::Open(argv[1],error)||snapshot()!=sources)return 153;
    }
    {std::ofstream file(path,std::ios::binary|std::ios::trunc);file<<phase_after;}
    move_refinement_cold=NativeEditSession::Open(argv[1],error);
    auto phase_off=move_refinement_cold?move_refinement_cold->ConfigureCharacterStatePoseExposure(desired_rates,error,{},true,false,MoveExposureRefinement{}):std::nullopt;
    if(!phase_off||phase_off->Project().character_move_exposure_refinement.Enabled()||
        ReadNativeSourceFile(path)!=refine_after||snapshot()!=sources)return 154;
    refine_cold=NativeEditSession::Open(argv[1],error);
    auto incompatible=refine_cold->ConfigureCharacterStatePoseExposure(std::array<int,4>{12,24,24,30},error);
    if(!incompatible||incompatible->Project().character_move_swing_refinement||
        ReadNativeSourceFile(path).find("presentation_move_swing_refinement")!=std::string::npos)return 140;
    auto restore_rates=incompatible->ConfigureCharacterStatePoseExposure(desired_rates,error);
    if(!restore_rates||ReadNativeSourceFile(path)!=refine_before)return 141;
    refine_on=restore_rates->ConfigureCharacterStatePoseExposure(desired_rates,error,{},true);
    auto refine_off=refine_on?refine_on->ConfigureCharacterStatePoseExposure(desired_rates,error,{},false):std::nullopt;
    if(!refine_off||refine_off->Project().character_move_swing_refinement||
        ReadNativeSourceFile(path)!=refine_before||snapshot()!=sources)return 142;
    auto remove_support=refine_off->ConfigureWalkSupport(std::nullopt,error);
    auto remove_cal=remove_support?remove_support->ConfigureWalkCycleDistance(std::nullopt,error):std::nullopt;
    if(!remove_cal||ReadNativeSourceFile(path)!=state_after||snapshot()!=sources)return 143;
    state_cold=NativeEditSession::Open(argv[1],error);
    if(!state_cold)return 144;
    auto state_clear=state_cold->ConfigureCharacterStatePoseExposure(std::nullopt,error);
    if(!state_clear||state_clear->Project().character_pose_hz_by_state||ReadNativeSourceFile(path)!=state_before||snapshot()!=sources)return 59;
    if(!old_hz)state_clear=state_clear->ConfigureCharacterPoseExposure(0,error);
    if(!state_clear||ReadNativeSourceFile(path)!=walk_before||snapshot()!=sources)return 60;
    for(const nlohmann::ordered_json invalid_rates : {nlohmann::ordered_json::parse(R"({"idle":12,"move":30,"air":24})"),
        nlohmann::ordered_json::parse(R"({"idle":12,"move":30,"air":24.0,"sprint":30})"),
        nlohmann::ordered_json::parse(R"({"idle":12,"move":50,"air":24,"sprint":30})")}){
        auto bad=nlohmann::ordered_json::parse(state_before);bad["character"]["presentation_pose_hz_by_state"]=invalid_rates;
        {std::ofstream f(path,std::ios::binary|std::ios::trunc);f<<bad.dump(2)<<'\n';}
        if(NativeEditSession::Open(argv[1],error)||snapshot()!=sources)return 61;
    }
    {std::ofstream f(path,std::ios::binary|std::ios::trunc);f<<walk_before;}
    if(!NativeEditSession::Open(argv[1],error))return 62;
    std::cout<<"Per-state cadence saved, cold-opened, cleared; stale/invalid/preflight and continuous-base conflicts rejected.\n";
    std::cout<<"Air one-shot saved, cold reopened, preserved, cleared; invalid, stale and failed preflight rejected.\n";
    std::cout<<"Move swing arc saved, reopened and cleared; invalid, stale, preflight and dependency edits rejected.\n";
    std::cout<<"Move visual height curve saved, reopened and cleared; invalid, stale and failed preflight rejected.\n";
    std::cout<<"Authored support contacts saved, cold-opened and cleared; invalid pairs rejected.\n";
    std::cout<<"Walk-cycle distance calibrated and reset without modifying movement speed or dependencies.\n";
    std::cout<<"Player sprint settings saved, reopened, removed effect, then removed sprint without rewriting assets. Invalid, stale and failed preflight rejected.\n";
}
