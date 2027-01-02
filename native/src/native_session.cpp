#include "native_art_scale_guard.h"
#include "native_heading_turn.h"
#include "native_peer_garment_audit.h"
#include "native_impact_frame.h"
#include "native_frame_cost.h"
#include "native_actor_prepare_policy.h"
#include "native_actor_motion_registry.h"
#include "native_actor_simulation_registry.h"
#include "native_actor_frame_inputs.h"
#include "native_character_cloth.h"
#include "native_presented_cloth_ticks.h"
#include "stereo_inspection_camera.h"
#include "stereo_capture_evidence.h"
#include "locomotion_surface_probe.h"
#include "actor_hitstop.h"
#include "character_pose_exposure.h"
#include "native_smear_attachment.h"
#include "character_secondary_clock.h"
#include "native_character_spring_pose.h"
#include "native_support_skin.h"
#include "native_stop_swing_clearance.h"
#include "native_routed_support_presentation.h"
#include "animation_pose.h"
#include "audio_engine.h"
#include "navigation_mesh.h"
#include "native_project.h"
#include "physics_world.h"
#include "player_camera.h"
#include "scene_geometry.h"
#include "scene_renderer.h"
#include "editor_environment_revision_frame.h" // shared completed native frame/readback helper, no ImGui
#include "world_kernel.h"

#define SDL_MAIN_HANDLED

#include <SDL3/SDL.h>
#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <flecs.h>
#include <picosha2.h>

#include <algorithm>
#include <charconv>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <iomanip>
#include <limits>
#include <memory>
#include <numbers>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <vector>
#include <utility>
#include <future>
#include <functional>
#include <thread>

#include "native_session.h"
#include "native_window.h"
#include "native_presentation_overlay.h"
#ifdef FATE_NATIVE_EDITOR
#include "editor_imgui_renderer.h"
#include "native_presented_body_skin_audit.h"
#include "native_reviewed_sole_trace.h"
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
#include "native_npr_pass_schedule.h"
#endif
#endif

#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
bool NativeEditorPreviewStopControl::AwaitStop(const WorldKernel& kernel,unsigned completed_frames) const
{
    const auto pid=kernel.LocalPreviewProcessId();
    return pid>0&&wait_for_stop&&wait_for_stop(completed_frames,pid);
}
#endif

int RunNativeSession(
    const std::optional<NativeProject>& project, const std::optional<SceneGeometry>& geometry,
    const ProjectBrick* door_brick, std::unique_ptr<WorldKernel> world_kernel,
    const char* project_path, bool requested_smoke, bool headless_smoke, NativeSmokeEvidence* evidence,
    NativeSessionPurpose purpose,const NativeProjectSource* presented_skin_source
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
    ,NativeEditorPreviewStopControl* stop_check
#endif
    )
{
    const bool editor_preview=purpose==NativeSessionPurpose::EditorPreview;
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
    const bool operator_stop=stop_check!=nullptr;
    if(operator_stop&&(!editor_preview||!headless_smoke||requested_smoke||!project||!door_brick||
        !geometry||!world_kernel||project_path||!evidence||!stop_check->wait_for_stop||
        stop_check->consumed_frames||stop_check->completed_world_steps||stop_check->same_kernel_snapshot))
        return EXIT_FAILURE;
    constexpr unsigned stop_after_frames=4;
    bool operator_escape_queued=false;
    nlohmann::json stop_snapshot;
#else
    constexpr bool operator_stop=false;
#endif
    const auto peer_audit=fate::npr::ParsePeerGarmentAudit(std::getenv("FATE_NATIVE_PEER_GARMENT_AUDIT"),
        std::getenv("FATE_NATIVE_PEER_GARMENT_POSITIVE_CONTROL"));
    if(!peer_audit){std::cerr<<"Peer garment audit requires 1 or clear; positive control requires audit and value 1.\n";return EXIT_FAILURE;}
    const bool peer_garment_audit_flag=peer_audit->mode!=fate::npr::PeerGarmentAuditMode::Off;
    unsigned peer_audit_frames=0;
    std::size_t peer_audit_peak=0;
    std::array<bool,2> peer_positive_detected{};
    unsigned peer_positive_cases=0;

    const char* feature_probe_pin=std::getenv("FATE_NATIVE_SMOKE_SCENE_FEATURE_BINDING_SHA256");
    const bool feature_probe=feature_probe_pin!=nullptr&&!operator_stop;
    if(feature_probe_pin&&((!requested_smoke&&!operator_stop)||!headless_smoke||!door_brick||!geometry||!world_kernel||
        !project||project->additional_actors.size()!=1||!project->additional_actors.front().binding.character_scene_features||
        project->additional_actors.front().binding.character_scene_feature_sha256!=feature_probe_pin||
        std::getenv("FATE_NATIVE_SMOKE_PAIRED_MOOD_PRESET_SHA256"))){
        std::cerr<<"Scene feature causal smoke requires exact ordinary stationary feature binding pin and finite Door headless smoke.\n";return EXIT_FAILURE;
    }
    const auto* cost_flag=std::getenv("FATE_NATIVE_FRAME_COST_TRACE");
    if(cost_flag && std::string_view(cost_flag)!="1")
    {
        std::cerr<<"FATE_NATIVE_FRAME_COST_TRACE requires value 1.\n";
        return EXIT_FAILURE;
    }
    NativeFrameCostTrace frame_cost(cost_flag!=nullptr);
    const auto* parallel_actor_flag=std::getenv("FATE_NATIVE_PARALLEL_ACTOR_PREP");
    const auto actor_prepare_policy=ParseNativeActorPreparePolicy(parallel_actor_flag);
    if(!actor_prepare_policy)
    {std::cerr<<"FATE_NATIVE_PARALLEL_ACTOR_PREP requires 0 (serial) or 1 (parallel).\n";return EXIT_FAILURE;}

    // Keep scripted door/animation/collision assertions specific to their
    // fixture. Arbitrary projects exercise their real runtime render path.
    const bool preview_probe=operator_stop || (project && !door_brick && (requested_smoke || (editor_preview && headless_smoke)));
    const bool smoke_test=requested_smoke && !preview_probe;
    if (preview_probe && (!geometry || !world_kernel)) return EXIT_FAILURE;
    // Read-only extension of the existing explicit headless smoke path.
    // Never changes its 132 world steps, gameplay input, old pixel probes,
    // project files or production/window launch. Require an external pin of
    // the actual selected Fidelity, not a profile name or implicit default.
    const char* paired_smoke_pin=std::getenv("FATE_NATIVE_SMOKE_PAIRED_MOOD_PRESET_SHA256");
    const bool paired_smoke=paired_smoke_pin!=nullptr;
    const auto* paired_control_flag=std::getenv("FATE_NATIVE_SMOKE_PAIRED_MOOD_CONTROL");
    const bool paired_control=paired_control_flag!=nullptr;
    if(paired_control&&(!paired_smoke||std::string_view(paired_control_flag)!="1")){
        std::cerr<<"Paired mood control requires value 1 and the exact paired smoke pin.\n";return EXIT_FAILURE;
    }
    constexpr std::array<std::string_view,4> paired_ids{"sunny-afternoon","sunset-backlight","oppressive-overcast","extreme-dramatic"};
    if(paired_smoke){
        const std::string_view pin(paired_smoke_pin);
        const auto* selected=project?project->SelectedFidelity():nullptr;
        if(!smoke_test||!requested_smoke||!headless_smoke||!door_brick||operator_stop||!geometry||!world_kernel||
           !project||!project->character||!project->character_binds_player||!project->player_spawn||
           project->additional_actors.size()!=1||project->character_route_goal||
           project->additional_actors.front().binding.character_route_goal||!selected||
           selected->signed_preset_sha256!=pin||pin.size()!=64||
           !std::ranges::all_of(pin,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');})||
           selected->viewport_samples!=1||selected->runtime_supersample||selected->EffectiveSceneShadows()||
           !selected->IndependentActorKeyLight()||selected->actor_moods.size()!=paired_ids.size()||
           selected->scene_moods.size()!=paired_ids.size()){
            std::cerr<<"Paired mood smoke requires the exact selected paired preset pin and ordinary two-actor 132-frame Door headless smoke (1x, no Base world cast).\n";return EXIT_FAILURE;
        }
        for(std::size_t i=0;i<paired_ids.size();++i)
            if(selected->actor_moods[i].id!=paired_ids[i]||
               std::ranges::find(selected->scene_moods,paired_ids[i],&NativeSceneMood::id)==selected->scene_moods.end()){
                std::cerr<<"Paired mood smoke requires all four specific ordered actor/scene pairs.\n";return EXIT_FAILURE;
            }
    }

    if(peer_garment_audit_flag&&(!preview_probe||!requested_smoke||!headless_smoke||editor_preview))
    {std::cerr<<"Peer garment audit requires native doorless headless smoke.\n";return EXIT_FAILURE;}

    const char* probe_flag=std::getenv("FATE_NATIVE_SMOKE_SOLE_TRACE");
    const bool sole_probe=preview_probe && requested_smoke && headless_smoke && !editor_preview &&
        probe_flag && std::string_view(probe_flag)=="1";
    // Original Fate rigs have their own semantic nodes (no VRM requirement).
    // Gate the long headless gait/camera capture by the exact original rig;
    // VRM fixtures retain their existing secondary-spring probe contract.
    const bool original_gait_probe=sole_probe&&project&&project->character&&
        std::ranges::find(project->character->node_names,"Fate_Head")!=project->character->node_names.end()&&
        std::ranges::find(project->character->node_names,"Fate_Foot.L")!=project->character->node_names.end()&&
        std::ranges::find(project->character->node_names,"Fate_Foot.R")!=project->character->node_names.end();
    const char* secondary_flag=std::getenv("FATE_NATIVE_SMOKE_STREET_SECONDARY");
    const bool secondary_probe=sole_probe && secondary_flag && std::string_view(secondary_flag)=="1" &&
        project && project->character && project->character->authored_vrm0_springs &&
        !project->character->bind_world.empty() && project->character->bind_world.size()<=512 &&
        !std::getenv("FATE_NATIVE_SMOKE_STREET_PRESENTATION");
    if (secondary_flag && !secondary_probe)
    {
        std::cerr << "Secondary trace requires a doorless sole probe, an authored VRM0 spring rig, and at most 512 pose nodes.\n";
        return EXIT_FAILURE;
    }
    const char* idle_air_flag=std::getenv("FATE_NATIVE_SMOKE_STREET_IDLE_AIR");
    const bool idle_air_probe=sole_probe && idle_air_flag && std::string_view(idle_air_flag)=="1";
    if (idle_air_flag && (!idle_air_probe || std::getenv("FATE_NATIVE_SMOKE_STREET_SPRINT") ||
        std::getenv("FATE_NATIVE_SMOKE_STREET_MOODS") || std::getenv("FATE_NATIVE_SMOKE_STREET_PRESENTATION") ||
        std::getenv("FATE_NATIVE_SMOKE_STREET_CAMERA_MORPH") || std::getenv("FATE_NATIVE_SMOKE_STREET_FACE_LAYERS")))
    {
        std::cerr << "Idle/air trace needs a dedicated doorless sole probe.\n";
        return EXIT_FAILURE;
    }
    const char* actor_shadow_flag=std::getenv("FATE_NATIVE_SMOKE_ACTOR_SHADOW_TRACE");
    const bool actor_shadow_probe=sole_probe && actor_shadow_flag && std::string_view(actor_shadow_flag)=="1";
    const char* street_sprint_mode=std::getenv("FATE_NATIVE_SMOKE_STREET_SPRINT");
    if (street_sprint_mode && (!sole_probe || !project || !project->character_sprint ||
        !project->character_sprint_smear ||
        (std::string_view(street_sprint_mode)!="sprint" && std::string_view(street_sprint_mode)!="control")))
    {
        std::cerr << "Street sprint requires the doorless gait fixture, configured sprint and smear, and sprint or control.\n";
        return EXIT_FAILURE;
    }
    const char* hand_probe_flag=std::getenv("FATE_NATIVE_SMOKE_HAND_GARMENT");
    const bool hand_probe=hand_probe_flag && (std::string_view(hand_probe_flag)=="measure"||std::string_view(hand_probe_flag)=="clear") && secondary_probe;
    const bool hand_probe_strict=hand_probe && std::string_view(hand_probe_flag)=="clear";
    std::vector<std::uint32_t> hand_probe_roots;
    unsigned hand_probe_frames=0;std::size_t hand_probe_peak=0;
    bool hand_probe_ok=true;
    if(hand_probe_flag){
        if(!hand_probe||!project||!project->character||project->character->garment_contacts.empty())return EXIT_FAILURE;
        const auto& names=project->character->node_names;
        for(const std::string_view name:{"J_Bip_L_LowerArm","J_Bip_R_LowerArm"}){
            const auto found=std::ranges::find(names,name);
            if(found==names.end()||std::ranges::count(names,name)!=1)return EXIT_FAILURE;
            hand_probe_roots.push_back(static_cast<std::uint32_t>(found-names.begin()));
        }
    }
    const char* orbit_flag=std::getenv("FATE_NATIVE_SMOKE_STREET_CAMERA");
    const std::string_view orbit_mode=orbit_flag ? orbit_flag : "";
    const auto review_lens=orbit_mode=="orbit-eye" ? PlayerCamera::ReviewLens::EyeLevel :
        orbit_mode=="orbit-low" ? PlayerCamera::ReviewLens::LowAngle : PlayerCamera::ReviewLens::None;
    const bool face_optics=review_lens!=PlayerCamera::ReviewLens::None;
    const bool moving_orbit=orbit_mode=="orbit-near" || orbit_mode=="orbit-wide" || face_optics;
    const bool camera_probe=sole_probe && (moving_orbit || orbit_mode=="fixed-near" || orbit_mode=="fixed-wide");
    if (orbit_flag && !camera_probe)
    {
        std::cerr << "Street camera requires the doorless gait fixture and fixed-near, fixed-wide, orbit-near, orbit-wide, orbit-eye or orbit-low.\n";
        return EXIT_FAILURE;
    }
    const char* idle_orbit_flag=std::getenv("FATE_NATIVE_SMOKE_STREET_IDLE_ORBIT");
    const bool idle_orbit_probe=idle_orbit_flag && std::string_view(idle_orbit_flag)=="1" &&
        camera_probe && !idle_air_probe && !street_sprint_mode;
    if (idle_orbit_flag && !idle_orbit_probe)
    {
        std::cerr << "Idle orbit requires a doorless camera trace without action probes.\n";
        return EXIT_FAILURE;
    }
    const auto* mood_flag=std::getenv("FATE_NATIVE_SMOKE_STREET_MOODS");
    const std::string_view mood_mode=mood_flag ? mood_flag : "";
    const auto paired_mood_count=project && project->SelectedFidelity() ?
        project->SelectedFidelity()->actor_moods.size() : 0U;
    const bool mood_probe=mood_flag && camera_probe && (mood_mode=="cycle" || mood_mode=="control") &&
        (paired_mood_count==4 || paired_mood_count==6) &&
        project->SelectedFidelity()->scene_moods.size()==paired_mood_count;
    // Preserve original 4-mode fixtures exactly. Six mode night fixtures
    // use 24 ticks per mood and reset at tick 145, within the same 168 frames.
    const auto mood_probe_interval=paired_mood_count==6?24U:32U;
    const auto mood_probe_last=1U+paired_mood_count*mood_probe_interval;
    if (mood_flag && !mood_probe)
    {
        std::cerr << "Street mood trace requires four or six paired moods and the doorless camera fixture.\n";
        return EXIT_FAILURE;
    }
    const auto* compare_flag=std::getenv("FATE_NATIVE_SMOKE_STREET_PRESENTATION");
    const std::string_view compare_mode=compare_flag ? compare_flag : "";
    const bool compare_probe=compare_flag && camera_probe && !street_sprint_mode &&
        (compare_mode=="toggle" || compare_mode=="control");
    if (compare_flag && !compare_probe)
    {
        std::cerr << "Street presentation requires a doorless camera trace and toggle or control mode.\n";
        return EXIT_FAILURE;
    }
    const char* face_probe_flag=std::getenv("FATE_NATIVE_SMOKE_STREET_FACE_LAYERS");
    const bool face_probe=face_probe_flag && std::string_view(face_probe_flag)=="1" &&
        camera_probe && moving_orbit;
    if (face_probe_flag && !face_probe)
    {
        std::cerr << "Street face-layer trace requires the doorless moving orbit fixture.\n";
        return EXIT_FAILURE;
    }
    const char* morph_probe_flag=std::getenv("FATE_NATIVE_SMOKE_STREET_CAMERA_MORPH");
    const std::string_view morph_mode=morph_probe_flag ? morph_probe_flag : "";
    const bool morph_probe=morph_probe_flag && !face_probe && !compare_probe && camera_probe &&
        moving_orbit &&
        (morph_mode=="bound" || morph_mode=="unbound");
    if (morph_probe_flag && !morph_probe)
    {
        std::cerr << "Street camera-morph trace requires a dedicated moving orbit and bound or unbound mode.\n";
        return EXIT_FAILURE;
    }
    // Optional evidence sink for the existing deterministic diagnostics. Raw RGBA
    // preserves linear light and uses the same pixels counted/hashed by the probe.
    const char* sequence_flag=std::getenv("FATE_NATIVE_SMOKE_STREET_MORPH_SEQUENCE");
    const char* hd_flag=std::getenv("FATE_NATIVE_SMOKE_STREET_MORPH_HD");
    const bool hd_morph=hd_flag && std::string_view(hd_flag)=="1";
    // A bounded six-view 720p diagnostic, using actual native rasterization
    // at the same logical ticks as the legacy 360p full sweep.
    constexpr std::array<unsigned,6> hd_frames{26,49,60,71,82,93};
    const std::uint16_t morph_width=hd_morph ? 1280 : 640;
    const std::uint16_t morph_height=hd_morph ? 720 : 360;
    if (hd_flag && (!hd_morph || !morph_probe || !sequence_flag || !headless_smoke))
    {
        std::cerr << "HD morph capture needs a dedicated headless morph sequence and value 1.\n";
        return EXIT_FAILURE;
    }
    // Independent full-body pose evidence: no assumption that a face morph
    // must be visible at a distant camera, and no diagnostic material toggle.
    const char* pose_capture_flag=std::getenv("FATE_NATIVE_SMOKE_STREET_POSE_CAPTURE");
    const auto* npc_capture_mode=std::getenv("FATE_NATIVE_SMOKE_NPC_CLOTH");
    const bool npc_pose_capture=pose_capture_flag && *pose_capture_flag && requested_smoke && headless_smoke && !editor_preview &&
        project && project->character_route_goal && npc_capture_mode && std::string_view(npc_capture_mode)=="1" &&
        !camera_probe && !morph_probe && !face_probe && !compare_probe && !sequence_flag;
    const bool pose_capture=npc_pose_capture || (pose_capture_flag && *pose_capture_flag && (secondary_probe||original_gait_probe) &&
        camera_probe && !morph_probe && !face_probe && !compare_probe && !sequence_flag);
    constexpr std::array<unsigned,6> npc_pose_capture_frames{30,90,150,210,300,599};
    constexpr std::array<unsigned,12> street_pose_capture_frames{26,40,49,60,71,82,93,105,118,140,155,167};
    constexpr std::array<unsigned,12> idle_air_capture_frames{0,80,140,220,248,256,264,276,290,304,330,359};
    const auto& pose_capture_frames=idle_air_probe ? idle_air_capture_frames : street_pose_capture_frames;
    const char* sequence_all_flag=std::getenv("FATE_NATIVE_SMOKE_STREET_POSE_CAPTURE_ALL");
    const bool pose_capture_all=sequence_all_flag && std::string_view(sequence_all_flag)=="1";
    unsigned pose_capture_prefix=0;
    if(const auto* prefix=std::getenv("FATE_NATIVE_SMOKE_STREET_POSE_CAPTURE_PREFIX");prefix)
    {
        const std::string_view input(prefix);
        const auto parsed=std::from_chars(input.data(),input.data()+input.size(),pose_capture_prefix);
        if(sequence_all_flag||!pose_capture||npc_pose_capture||idle_air_probe||street_sprint_mode||
            idle_orbit_probe||std::getenv("FATE_NATIVE_SMOKE_HEM_SETTLING")||
            parsed.ec!=std::errc{}||parsed.ptr!=input.data()+input.size()||
            pose_capture_prefix<1||pose_capture_prefix>168)
        {
            std::cerr<<"Pose capture prefix requires the ordinary 168-frame probe and an integer 1..168, without all-frame capture.\n";
            return EXIT_FAILURE;
        }
    }
    unsigned pose_capture_start=0;
    if(const auto* start=std::getenv("FATE_NATIVE_SMOKE_STREET_POSE_CAPTURE_START");start)
    {
        const std::string_view input(start);
        const auto parsed=std::from_chars(input.data(),input.data()+input.size(),pose_capture_start);
        if(!pose_capture_prefix||parsed.ec!=std::errc{}||parsed.ptr!=input.data()+input.size()||
            pose_capture_start>=168||pose_capture_prefix>168-pose_capture_start)
        {
            std::cerr<<"Pose capture start needs the ordinary contiguous capture count and a valid 0..167 frame window.\n";
            return EXIT_FAILURE;
        }
    }
    const auto* hem_settling_flag=std::getenv("FATE_NATIVE_SMOKE_HEM_SETTLING");
    const bool hem_settling_probe=hem_settling_flag && std::string_view(hem_settling_flag)=="1" &&
        pose_capture && pose_capture_all && orbit_mode=="fixed-wide" && !idle_air_probe && !street_sprint_mode &&
        !idle_orbit_probe && secondary_probe && project && project->character &&
        project->character->garment_contacts.size()==1;
    if(hem_settling_flag&&!hem_settling_probe)
    {
        std::cerr<<"Hem settling requires the dedicated fixed-wide run/stop continuous pose and secondary probe.\n";
        return EXIT_FAILURE;
    }
    const auto* stereo_flag=std::getenv("FATE_NATIVE_SMOKE_STEREO_CAPTURE");
    const bool stereo_capture=stereo_flag && std::string_view(stereo_flag)=="1" && pose_capture && !pose_capture_all && !pose_capture_prefix &&
        moving_orbit && !street_sprint_mode;
    if(stereo_flag && !stereo_capture)
    {
        std::cerr<<"Stereo motion evidence needs twelve dedicated orbit pose exposures without extra action probes.\n";
        return EXIT_FAILURE;
    }
#ifdef FATE_NATIVE_EDITOR
    std::unique_ptr<NativePresentedBodySkinAudit> presented_skin;
    if(const auto* output=std::getenv(NativePresentedBodySkinAudit::environment))
    {
        if(!original_gait_probe||idle_air_probe||hem_settling_probe||idle_orbit_probe||street_sprint_mode||
           npc_capture_mode||compare_flag||!presented_skin_source||!project||!project->character_binds_player)
        {std::cerr<<"Presented body QA requires actual original 168-frame sole smoke and exact loaded source.\n";return EXIT_FAILURE;}
        try{presented_skin=std::make_unique<NativePresentedBodySkinAudit>(*project,*presented_skin_source,output);}
        catch(const std::exception& error){std::cerr<<"Presented body QA setup failed: "<<error.what()<<'\n';return EXIT_FAILURE;}
    }
    std::unique_ptr<NativeReviewedSoleTrace> reviewed_sole;
    if(const auto* value=std::getenv(NativeReviewedSoleTrace::environment))
    {
        if(std::string_view(value)!="1"||!original_gait_probe||idle_air_probe||hem_settling_probe||
            idle_orbit_probe||street_sprint_mode||npc_capture_mode||compare_flag||
            std::getenv("FATE_NATIVE_SMOKE_STREET_CAMERA_MORPH")||std::getenv("FATE_NATIVE_SMOKE_STREET_FACE_LAYERS")||
            std::getenv("FATE_NATIVE_SMOKE_STREET_MOODS")||!presented_skin_source||!project||!project->character_binds_player)
        {std::cerr<<"Reviewed sole trace requires actual original 168-frame signed player sole smoke; no alternate geometry.\n";return EXIT_FAILURE;}
        try{reviewed_sole=std::make_unique<NativeReviewedSoleTrace>(*project,*presented_skin_source);}
        catch(const std::exception& error){std::cerr<<"Reviewed sole trace setup failed: "<<error.what()<<'\n';return EXIT_FAILURE;}
    }
    // Separate original Fate forearm/hand evidence. Existing VRM secondary
    // hand probe and its names/acceptance stay untouched. Measure both sides
    // independently on actual final renderer garment/skin storage.
    std::optional<std::array<std::uint32_t,2>> original_hand_roots;
    unsigned original_hand_frames=0,original_hand_rows=0;
    std::size_t original_hand_peak=0,original_hand_slots=0;
    if(const auto* flag=std::getenv("FATE_NATIVE_QA_ORIGINAL_HAND_GARMENT"))
    {
        if(std::string_view(flag)!="1"||!original_gait_probe||!presented_skin_source||!project||
            !project->character||!project->character_binds_player||project->character_runtime_sha256.empty()||
            project->character->garment_contacts.empty()||secondary_probe||hand_probe_flag||idle_air_probe||
            hem_settling_probe||idle_orbit_probe||street_sprint_mode||npc_capture_mode||compare_flag||
            std::getenv("FATE_NATIVE_SMOKE_STREET_CAMERA_MORPH")||std::getenv("FATE_NATIVE_SMOKE_STREET_FACE_LAYERS")||
            std::getenv("FATE_NATIVE_SMOKE_STREET_MOODS"))
        {std::cerr<<"Original hand audit requires signed original doorless 168-frame gait QA.\n";return EXIT_FAILURE;}
        const auto& names=project->character->node_names;const auto& parents=project->character->node_parents;
        std::array<std::uint32_t,2> roots{};
        for(unsigned side=0;side<2;++side)
        {
            const std::string_view forearm=side?"Fate_ForeArm.R":"Fate_ForeArm.L";
            const std::string_view hand=side?"Fate_Hand.R":"Fate_Hand.L";
            const auto x=std::ranges::find(names,forearm),y=std::ranges::find(names,hand);
            if(x==names.end()||y==names.end()||std::ranges::count(names,forearm)!=1||std::ranges::count(names,hand)!=1||
               parents.at(static_cast<std::size_t>(y-names.begin()))!=static_cast<std::uint32_t>(x-names.begin()))
            {std::cerr<<"Original hand audit requires unique signed forearm/hand hierarchy on both sides.\n";return EXIT_FAILURE;}
            roots[side]=static_cast<std::uint32_t>(x-names.begin());
        }
        original_hand_roots=roots;original_hand_slots=project->character->garment_contacts.size();
    }
#else
    (void)presented_skin_source;
#endif
    std::ofstream stereo_stream;
    unsigned stereo_frames=0;
    bool stereo_exact=true;

    if(frame_cost.Enabled() && (smoke_test || pose_capture_flag || std::getenv("FATE_NATIVE_SMOKE_STREET_CAMERA_MORPH") ||
        std::getenv("FATE_NATIVE_SMOKE_STREET_FACE_LAYERS") || std::getenv("FATE_NATIVE_SMOKE_STREET_PRESENTATION") ||
        std::getenv("FATE_NATIVE_SMOKE_STREET_SPRINT")))
    {
        std::cerr<<"Frame-cost trace excludes pixel-readback/diagnostic comparison probes.\n";
        return EXIT_FAILURE;
    }

    if (sequence_all_flag && (!pose_capture_all || !pose_capture || npc_pose_capture))
    {
        std::cerr << "Continuous pose capture needs the dedicated pose capture probe and value 1.\n";
        return EXIT_FAILURE;
    }
    // Bound the full logical-frame sequence to 960x540. The existing 720p
    // still-frame diagnostic remains exactly unchanged.
    const std::uint16_t pose_capture_width=(pose_capture_all||pose_capture_prefix) ? 960 : 1280;
    const std::uint16_t pose_capture_height=(pose_capture_all||pose_capture_prefix) ? 540 : 720;
    std::ofstream pose_capture_stream;
    if (pose_capture_flag)
    {
        if (!pose_capture || !project_path)
        {
            std::cerr << "Pose capture needs a secondary camera or routed actor probe and a dedicated new evidence directory.\n";
            return EXIT_FAILURE;
        }
        std::error_code ec;
        const auto project_dir=std::filesystem::canonical(std::filesystem::path(project_path),ec).parent_path();
        if (ec) return EXIT_FAILURE;
        const std::filesystem::path requested(pose_capture_flag);
        const auto parent=std::filesystem::canonical(requested.has_parent_path() ? requested.parent_path() : std::filesystem::path{"."},ec);
        if (ec || requested.filename().empty() || requested.filename()=="." || requested.filename()=="..") return EXIT_FAILURE;
        const auto relative=parent.lexically_relative(project_dir);
        if (relative.empty() || (relative.begin()!=relative.end() && *relative.begin()!="..")) return EXIT_FAILURE;
        const auto output=parent/requested.filename();
        if (!std::filesystem::create_directory(output,ec) || ec) return EXIT_FAILURE;
        pose_capture_stream.open(output/"pose.rgba",std::ios::binary);
        if (!pose_capture_stream) return EXIT_FAILURE;
        if(stereo_capture)
        {
            stereo_stream.open(output/"stereo.rgba",std::ios::binary);
            if(!stereo_stream)return EXIT_FAILURE;
            std::cout<<"StereoPoseCaptureResolution,960,540,0.064\n";
        }
        std::cout << "StreetPoseCaptureResolution," << pose_capture_width << ',' << pose_capture_height << '\n';
    }
    std::ofstream sequence_on,sequence_off;
    if (sequence_flag)
    {
        if (!morph_probe || !headless_smoke || !*sequence_flag || !project_path)
        {
            std::cerr << "Morph sequence needs a dedicated headless probe and an output directory.\n";
            return EXIT_FAILURE;
        }
        std::error_code path_error;
        const auto project_dir=std::filesystem::canonical(std::filesystem::path(project_path),path_error).parent_path();
        if (path_error) return EXIT_FAILURE;
        const auto requested=std::filesystem::path(sequence_flag);
        const auto parent=std::filesystem::canonical(requested.has_parent_path() ?
            requested.parent_path() : std::filesystem::path{"."},path_error);
        if (path_error || requested.filename().empty() || requested.filename()=="." || requested.filename()=="..")
            return EXIT_FAILURE;
        const auto relative=parent.lexically_relative(project_dir);
        if (relative.empty() || (relative.begin()!=relative.end() && *relative.begin()!=".."))
        {
            std::cerr << "Morph sequence output must be outside the project.\n";
            return EXIT_FAILURE;
        }
        const auto output=parent/requested.filename();
        if (!std::filesystem::create_directory(output,path_error) || path_error)
        {
            std::cerr << "Morph sequence output must be a new directory.\n";
            return EXIT_FAILURE;
        }
        sequence_on.open(output/"enabled.rgba",std::ios::binary);
        sequence_off.open(output/"disabled.rgba",std::ios::binary);
        if (!sequence_on || !sequence_off) return EXIT_FAILURE;
        if (hd_morph) std::cout << "StreetCameraMorphResolution," << morph_width << ',' << morph_height << '\n';
    }
    const char* phase_probe_flag=sole_probe ? std::getenv("FATE_NATIVE_SMOKE_GAIT_PHASE") : nullptr;
    const bool gait_phase_probe=phase_probe_flag && std::string_view(phase_probe_flag)=="1";
    const char* reverse_probe_flag=gait_phase_probe ? std::getenv("FATE_NATIVE_SMOKE_GAIT_REVERSE") : nullptr;
    const float sole_probe_direction=reverse_probe_flag && std::string_view(reverse_probe_flag)=="1" ? 1.F : -1.F;
    const char* stagger_probe_flag=gait_phase_probe ? std::getenv("FATE_NATIVE_SMOKE_GAIT_STAGGER") : nullptr;
    const int sole_probe_start=stagger_probe_flag && std::string_view(stagger_probe_flag)=="1" ? 14 : 12;
    // SDL_MAIN_HANDLED 表示应用自行提供 main()；SDL3 不需要旧版 SDL_SetMainReady()。
#if defined(__APPLE__)
    if (!smoke_test) SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "0");
#endif
    if (!SDL_Init(headless_smoke ? SDL_INIT_EVENTS : (SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)))
    {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return EXIT_FAILURE;
    }

    SDL_Window* window = nullptr;
    NativeWindowHandles native_handles;
    int width = 1280;
    int height = 720;
    if (!headless_smoke)
    {
        window = SDL_CreateWindow(editor_preview ? "Fate Play | Esc to stop" : "Fate Native Room - GPU Bootstrap", width, height,
            SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
        if (window == nullptr)
        {
            std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << '\n';
            SDL_Quit();
            return EXIT_FAILURE;
        }
        if (!GetNativeWindowHandles(window, native_handles))
        {
            SDL_DestroyWindow(window);
            SDL_Quit();
            return EXIT_FAILURE;
        }
        if (!SDL_GetWindowSizeInPixels(window, &width, &height) || width <= 0 || height <= 0)
        {
            std::cerr << "SDL_GetWindowSizeInPixels returned an invalid size.\n";
            SDL_DestroyWindow(window);
            SDL_Quit();
            return EXIT_FAILURE;
        }
    }

    const auto quit_sdl = [window]
    {
        if (window != nullptr) SDL_DestroyWindow(window);
        SDL_Quit();
    };

    // 配置 bgfx 的真实平台句柄、目标后端和交换链尺寸。
    bgfx::Init init;
    init.type = GetRequestedRenderer();
    init.platformData.type = native_handles.handle_type;
    init.swapChain.nwh = native_handles.native_window;
    init.swapChain.ndt = native_handles.native_display;
    init.swapChain.width = headless_smoke ? 0u : static_cast<std::uint32_t>(width);
    init.swapChain.height = headless_smoke ? 0u : static_cast<std::uint32_t>(height);
    constexpr auto presentation = NativeWindowPresentation::LinearScene;
    init.reset = headless_smoke ? BGFX_RESET_NONE : NativeWindowResetFlags;
    if (!headless_smoke) init.swapChain.flags = NativeWindowSwapChainFlags(presentation);

    if (!headless_smoke) init.swapChain.formatDepthStencil = NativeWindowDepthFormat(init.type);
    if (!bgfx::init(init))
    {
        std::cerr << "bgfx initialization failed for the requested renderer.\n";
        quit_sdl();
        return EXIT_FAILURE;
    }

    if (bgfx::getRendererType() != init.type)
    {
        std::cerr << "bgfx did not initialize the requested renderer.\n";
        bgfx::shutdown();
        quit_sdl();
        return EXIT_FAILURE;
    }

    if (window && !smoke_test && !SDL_RaiseWindow(window))
    {
        std::cerr << "Could not bring the Native Room window forward: " << SDL_GetError() << '\n';
    }
    if (evidence) evidence->backend=bgfx::getRendererName(bgfx::getRendererType());
    std::cout << "Fate Native Room GPU bootstrap started.\n";
    std::cout << "Actual renderer: " << bgfx::getRendererName(bgfx::getRendererType()) << '\n';
    if (headless_smoke)
    {
        std::cout << "Vulkan offscreen rendering; no desktop swap chain.\n";
    }
    else
    {
        std::cout << "Window size: " << width << " x " << height << " pixels\n";
    }

    if (!headless_smoke)
    {
        // 设置窗口渲染通道的颜色与深度清除值。
        bgfx::setViewClear(
            NativeWindowSceneView,
            BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH | BGFX_CLEAR_STENCIL,
            scene_clear_color,
            1.0F,
            0
        );
        bgfx::setViewRect(NativeWindowSceneView, 0, 0, static_cast<std::uint16_t>(width), static_cast<std::uint16_t>(height));
    }

    NativeActorMotionRegistry actor_states;
    if(!actor_states.Initialize(project?&*project:nullptr))
    {
        std::cerr<<"Native actor state requires at most one uniquely keyed secondary actor and a primary rig.\n";
        bgfx::shutdown();quit_sdl();return EXIT_FAILURE;
    }
    const auto* additional=actor_states.PeerBinding();
    auto* additional_state=additional?actor_states.Find(additional->id):nullptr;
    std::unique_ptr<SceneRenderer> renderer;
    if (geometry)
    {
        renderer = std::make_unique<SceneRenderer>();
        if (!renderer->Initialize(*geometry, smoke_test) || (project && project->character &&
            !renderer->SetCharacter(*project->character, project->character_position,project->character_binds_player))||
            (additional&&(!additional->binding.character||!renderer->SetAdditionalActor(additional->id,*additional->binding.character,
                additional->binding.character_position,additional->yaw_degrees*.017453292519943295F))))
        {
            std::cerr << "GLB GPU drawing could not initialize; check the renderer shader bundle and offscreen attachment support.\n";
            renderer.reset();
            bgfx::shutdown();
            quit_sdl();
            return EXIT_FAILURE;
        }
    }

    const auto* fidelity = project ? project->SelectedFidelity() : nullptr;
    const auto* ramp = fidelity ? &fidelity->ramp : project && project->anime_ramp ? &*project->anime_ramp : nullptr;
    std::size_t runtime_fidelity = project && project->active_fidelity ? *project->active_fidelity : 0;
    std::size_t mood_cycle = 0;
    bool anime_active = false;
    bool plain_presentation=false;
    bool refresh_presentation_pose=false;
    if (renderer && ramp)
    {
        if (fidelity)
        {
            renderer->ApplyFidelity(*fidelity);
            if (editor_preview && project && !project->initial_presentation_mood.empty())
            {
                const auto it=std::ranges::find(fidelity->actor_moods,project->initial_presentation_mood,&NativeActorMood::id);
                if (it!=fidelity->actor_moods.end() && renderer->ApplyPresentationMood(*fidelity,it->id))
                {
                    mood_cycle=std::size_t(it-fidelity->actor_moods.begin())+1;
                    std::cout << "Editor Play mood: " << it->id << std::endl;
                }
                else std::cerr << "Requested Editor Play emotion is unavailable on this renderer.\n";
            }
        }
        else renderer->SetAnimeProfile(ramp);
        anime_active = renderer->SetAnimeEnabled(!smoke_test);
        renderer->SetOutlineEnabled(!smoke_test && (!fidelity || fidelity->outlines));
        std::cout << "Fate Anime Ramp profile: " << ramp->id << '\n';
    }

    AudioEngine audio(smoke_test || preview_probe);
    if (!smoke_test && !preview_probe)
    {
        if (audio.Ready())
        {
            std::cout << "miniaudio playback device started." << std::endl;
        }
        else
        {
            std::cerr << "miniaudio playback device could not start.\n";
        }
    }

    PhysicsWorld physics;
    // Construct after physics registration; function-scope jobs and this
    // registry are destroyed before Jolt's global registration.
    NativeActorSimulationRegistry actor_simulations(physics);
    if(!actor_simulations.Initialize(project?&*project:nullptr,actor_states))
    {
        std::cerr<<"Native actor simulation ownership could not initialize.\n";
        renderer.reset();bgfx::shutdown();quit_sdl();return EXIT_FAILURE;
    }
    if (smoke_test)
    {
        physics.AddCollisionProbe();
    }

    std::vector<const ProjectBrick*> doors;
    if (project)
        for (const auto& brick : project->bricks)
            if (brick.locked.has_value()) doors.push_back(&brick);

    bool door_cues_ready=doors.empty()||audio.InitializeDoorCues();
    for(std::size_t i=0;i<doors.size();++i)if(doors[i]->door_audio)
    {
        const bool ready=audio.InitializeReviewedDoorCue(i,doors[i]->door_audio->pcm);
        if(!ready)std::cerr<<"Reviewed Door audio could not initialize for "<<doors[i]->door_instance_id<<".\n";
        door_cues_ready=door_cues_ready&&ready;
    }
    if (!door_cues_ready) std::cerr << "Door audio is unavailable.\n";
    const auto apply_door_state = [&](const nlohmann::json& state, std::size_t index = 0,bool physics_already_applied=false)
    {
        if (index >= doors.size()) return false;
        const bool locked = state.at("locked").get<bool>();
        const bool open = !locked && state.at("open").get<bool>();
        const auto pose = PoseFromDoorHinge(doors[index]->position, open);
        if (window != nullptr)
        {
            SDL_SetWindowTitle(window, locked ? "Fate Native Room | Door locked" :
                open ? "Fate Native Room | Door open" : "Fate Native Room | Door closed");
        }
        return (physics_already_applied||physics.SetDoorPose(pose,index)) && renderer->SetDoorPose(pose,index);
    };

    const auto sync_door = [&]()
    {
        const auto reply = world_kernel->Request({{"op", "snapshot"}});
        if (!reply.value("ok", false)) return false;
        const auto& states = reply.at("snapshot").at("doors");
        if (!states.is_array() || states.size() != doors.size()) return false;
        renderer->ClearDoorUseFeedback();
        if(!audio.StopReviewedDoorCues())
        {
            std::cerr<<"Reviewed Door audio could not stop during snapshot synchronization.\n";
            if(smoke_test)return false;
        }
        for (std::size_t i = 0; i < doors.size(); ++i)
            if (!apply_door_state(states[i],i)) return false;
        return true;
    };
    std::filesystem::path save_path;
    if (world_kernel && !smoke_test && !preview_probe && project_path)
    {
        save_path = WorldSavePath(project_path);
    }
    bool door_ok = (!world_kernel || sync_door()) && (!smoke_test || door_cues_ready);
    const auto apply_use = [&](const nlohmann::json& reply, std::size_t index,bool physics_already_applied=false)
    {
        if (!reply.value("ok",false) || !apply_door_state(reply.at("state"),index,physics_already_applied)) return false;
        if (reply.at("event").at("event") == "OnUsed")
        {
            const auto open = reply.at("state").at("open").get<bool>();
            if (project && project->door_use_feedback &&
                !renderer->StartDoorUseFeedback(index,open,*project->door_use_feedback)) return false;
            const auto origin = PoseFromDoorHinge(doors[index]->position,false).center;
            if (door_cues_ready && !audio.PlayDoorEvent(reply.at("event").at("event").get<std::string>(),open,origin,index))
            {
                std::cerr << "Door audio playback could not start.\n";
                return !smoke_test;
            }
            if(smoke_test&&door_cues_ready&&audio.HasReviewedDoorCue(index))
                std::cout<<"Reviewed Door audio OnUsed,"<<doors[index]->door_instance_id<<','<<(open?"open":"close")<<'\n';
        }
        return true;
    };
    const bool has_player = project && project->player_spawn.has_value();
    const bool has_triggers=project&&std::ranges::any_of(project->bricks,[](const auto& brick){return brick.trigger_zone.has_value();});
    const bool has_trigger_actions=project&&std::ranges::any_of(project->bricks,[](const auto& b){
        return b.trigger_zone&&(!b.trigger_zone->enter_door.empty()||!b.trigger_zone->leave_door.empty());});
    if(has_triggers&&(!has_player||!world_kernel))
    {
        std::cerr<<"Trigger zones require the configured player and World Kernel.\n";
        renderer.reset();bgfx::shutdown();quit_sdl();return EXIT_FAILURE;
    }
    const auto* sprint_profile=project && project->character_sprint ? &*project->character_sprint : nullptr;
    if (has_player)
    {
        door_ok = door_ok && physics.AddPlayer(*geometry, *project->player_spawn) &&
            physics.ConfigurePlayerMoveSpeed(project->player_move_speed_mps) &&
            renderer->SetPlayerFeet(physics.PlayerFeet());
        if(door_ok&&project->character_turn_drive)
            door_ok=physics.ConfigurePlayerTurnDrive(*project->character_turn_drive,
                project->player_spawn_facing_degrees.value_or(0.F)*std::numbers::pi_v<float>/180.F);
    }
    const bool scene_navigation = project && project->character_route_goal.has_value();
    const bool additional_navigation=additional&&additional->binding.character_route_goal.has_value();
    const auto* npc_cloth_flag=std::getenv("FATE_NATIVE_SMOKE_NPC_CLOTH");
    const bool npc_cloth_probe=requested_smoke && headless_smoke && !editor_preview && scene_navigation &&
        npc_cloth_flag && std::string_view(npc_cloth_flag)=="1";
    NavigationMesh scene_navmesh;
    const auto routed_position=additional_navigation?additional->binding.character_position:
        (scene_navigation?project->character_position:std::array<float,3>{});
    const auto routed_goal=additional_navigation?*additional->binding.character_route_goal:
        (scene_navigation?*project->character_route_goal:std::array<float,3>{});
    const auto routed_actor_id=additional_navigation?std::string_view(additional->id):NativeActorMotionRegistry::PrimaryId;
    // The loader already prevents two routed characters. Fail closed here as
    // well for in-memory editor snapshots instead of assigning both to one capsule.
    if ((scene_navigation&&additional_navigation)||((scene_navigation||additional_navigation) && (!geometry ||
        !actor_states.Find(routed_actor_id) ||
        !scene_navmesh.Bake(geometry->CollisionPositions(),geometry->CollisionTriangles()) ||
        !physics.AddNavigator(routed_actor_id,*geometry,scene_navmesh,routed_position,routed_goal,true))))
    {
        std::cerr << "Authored scene character route is unreachable; actor was not moved.\n";
        renderer.reset();
        bgfx::shutdown();
        quit_sdl();
        return EXIT_FAILURE;
    }
    const auto initial_navigation=(scene_navigation||additional_navigation)?physics.ReadNavigator(routed_actor_id):std::nullopt;
    if((scene_navigation||additional_navigation)&&!initial_navigation)
    {
        std::cerr<<"Authored route owner was not bound.\n";renderer.reset();bgfx::shutdown();quit_sdl();return EXIT_FAILURE;
    }
    const auto distance_to_door = [&](std::size_t index)
    {
        const auto feet = physics.PlayerFeet();
        const auto& hinge = doors[index]->position;
        return std::hypot(feet[0] - hinge[0] - door_half_size[0],feet[1] - hinge[1],feet[2] - hinge[2]);
    };
    const auto nearest_door = [&]()
    {
        std::size_t best = 0;
        if (has_player)
            for (std::size_t i = 1; i < doors.size(); ++i)
                if (distance_to_door(i) < distance_to_door(best)) best = i;
        return best;
    };
    const auto interact = [&](const char* actor, std::size_t door = 0)
    {
        nlohmann::json request{{"op", "interact"}, {"door", door}, {"actor", actor}};
        if (has_player) request["distance_m"] = distance_to_door(door);
        return world_kernel->Request(request);
    };
    if (smoke_test)
        for (std::size_t i = 0; i < doors.size(); ++i)
            door_ok = physics.DoorBlocksPassage(doors[i]->position,i) && door_ok;
    if (smoke_test && has_player && world_kernel)
    {
        if (*door_brick->locked)
        {
            door_ok = door_ok && world_kernel->Request({{"op", "toggle_lock"}, {"door", 0}}).value("ok", false);
        }
        const auto far = interact("native-smoke");
        door_ok = door_ok && far.value("ok", false) && far.at("event").at("event") == "OnDenied" &&
            far.at("event").at("payload").get<std::string>().ends_with("reason=out_of_trigger") &&
            apply_use(far,0) && audio.VerifyDoorOutput(false);
    }

    if (sprint_profile) door_ok=physics.ConfigurePlayerSprint(*sprint_profile) && door_ok;
    const auto* practice=project && project->character_practice_hitstop ? &*project->character_practice_hitstop : nullptr;
    if (practice) door_ok=physics.ConfigurePracticeTarget({1,practice->target_center}) && door_ok;
    // Empty-scene smoke has no actor and keeps an inert local pose state.
    // Real actors own separate state by descriptor identity for this session.
    NativeActorMotionState no_primary_actor(project?project->character_pose_hz:0);
    auto* primary_state=actor_states.Find(NativeActorMotionRegistry::PrimaryId);
    auto& primary_pose=primary_state?*primary_state:no_primary_actor;
    auto& motion=primary_pose.motion;
    const auto* additional_clip=additional?additional->binding.character_motion.get():nullptr;
    const auto additional_features=additional?additional->binding.character_scene_features:nullptr;
    const auto* additional_locomotion=additional?additional->binding.character_locomotion.get():nullptr;
    if(additional_state)additional_state->yaw=additional->yaw_degrees*.017453292519943295F;
    const bool additional_spring_enabled=additional&&!additional->binding.character_spring_roots.empty();
    const auto* additional_facial=additional&&additional->binding.character_facial_presentation?&*additional->binding.character_facial_presentation:nullptr;
    const auto* additional_walk_support=additional&&additional->binding.character_walk_support?
        &*additional->binding.character_walk_support:nullptr;
    if(additional)std::cout<<"AdditionalActorBinding,"<<additional->id<<','<<bool(additional_clip)<<','
        <<(additional_clip?additional_clip->duration_seconds:0.F)<<','<<additional->binding.character_motion_sha256<<','
        <<smoke_test<<','<<headless_smoke<<'\n';
    auto& pose_exposure=primary_pose.exposure;
    const auto* facial=project && project->character_facial_presentation ? &*project->character_facial_presentation : nullptr;
    auto& facial_seconds=primary_pose.facial_seconds;
    auto& facial_display=primary_pose.display_face;
    std::array<float,4> facial_motion_display{1.F,0.F,0.F,0.F};
    auto& authored_display_pose=primary_pose.display_pose;
    auto& spring_clock=primary_pose.spring_clock;
    auto& spring_pose=primary_pose.spring;
    auto& previous_story_frame=primary_pose.previous_frame;
    const bool spring_enabled=project && !project->character_spring_roots.empty();
    auto& character_seconds=primary_pose.clip_seconds;
    const auto* clip = project && project->character_motion ? project->character_motion.get() : nullptr;
    const auto* clip_smear=project && project->character_clip_smear ? &*project->character_clip_smear : nullptr;
    const auto* clip_hitstop=project && project->character_clip_hitstop ? &*project->character_clip_hitstop : nullptr;
    double clip_presentation_elapsed=0.0;
    unsigned clip_hitstop_cues=0,clip_hitstop_holds=0,clip_hitstop_publications=0;
    NativeSmearExposure smear;
    NativeSmearExposure player_smear;
    NativeSprintRibbonPlayer player_ribbon;
    const auto* sprint_ribbon=project && project->character_sprint_ribbon ? &*project->character_sprint_ribbon : nullptr;
    double sprint_ribbon_time=0.0;
    unsigned ribbon_cues=0,ribbon_strip_frames=0;
    const auto* sprint_smear=project && project->character_sprint_smear ? &*project->character_sprint_smear : nullptr;
    std::uint64_t seen_sprint=physics.PlayerSprintSequence();
    double sprint_smear_time=0.0;
    // Opt-in gate for the repository's SDL event and fixed-time sprint fixture.
    const bool door_sprint_probe=smoke_test && headless_smoke && sprint_profile && sprint_smear &&
        std::getenv("FATE_NATIVE_SMOKE_PLAYER_SPRINT")!=nullptr;
    const bool street_sprint_probe=street_sprint_mode!=nullptr;
    const bool inject_street_sprint=street_sprint_probe && std::string_view(street_sprint_mode)=="sprint";
    const bool sprint_probe=door_sprint_probe || street_sprint_probe;
    const auto* ribbon_probe_mode=std::getenv("FATE_NATIVE_SMOKE_PLAYER_RIBBON");
    const bool ribbon_probe=smoke_test && headless_smoke && sprint_profile && sprint_ribbon && ribbon_probe_mode;
    const bool ribbon_sprint_probe=ribbon_probe && std::string_view(ribbon_probe_mode)=="sprint";
    unsigned ribbon_pixel_attempts=0,ribbon_pixels=0,ribbon_expired=0;
    unsigned sprint_key_edges=0, sprint_cues=0, sprint_drawable=0, sprint_held=0, sprint_expired=0;
    CharacterMatrix smear_actor{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    double smear_elapsed=0.0, spring_clip_elapsed=0.0;
    unsigned smoke_smear_cues=0,smoke_smear_drawable=0,smoke_smear_held=0;
    std::optional<double> last_smear_evaluation;
    if (clip_smear)
        std::copy(project->character_position.begin(),project->character_position.end(),smear_actor.begin()+12);
    const auto* locomotion = project && project->character_locomotion ? project->character_locomotion.get() : nullptr;
    const bool player_actor = project && project->character_binds_player;
    ActorHitstop actor_hitstop;
    NativeImpactFrame impact_frame;
    bool impact_enabled=true;
    // A fixed test cue, deliberately unrelated to sprint, camera speed or a
    // fabricated hit. The gameplay event router is a separate integration.
    const bool hitstop_probe=smoke_test && headless_smoke && player_actor && locomotion &&
        std::getenv("FATE_NATIVE_SMOKE_ACTOR_HITSTOP")!=nullptr;
    constexpr int hitstop_cue_frame=65;
    unsigned hitstop_held_frames=0,hitstop_resume_publications=0;
    const bool practice_probe=practice && smoke_test && headless_smoke &&
        std::getenv("FATE_NATIVE_SMOKE_PRACTICE_CONTACT")!=nullptr;
    unsigned practice_key_edges=0,practice_cues=0,practice_held=0;
    unsigned impact_frames=0,impact_pixels=0;
    bool impact_restored=false;
    std::uint64_t observed_practice_tick=0;
    // An explicit no-input street control has no sprint pose to compare.
    // Keep the positive probe strict for the actual injected sprint and door fixture.
    const bool sprint_pose_probe=(door_sprint_probe || inject_street_sprint) &&
        player_actor && !spring_enabled && locomotion && locomotion->sprint_clip.has_value();
    NativeCharacterMotion sprint_walk_control;
    unsigned sprint_pose_pixels=0, sprint_pose_publications=0;
    const auto setup_sprint_pose_control=[&] {
        if (!sprint_pose_probe) return true;
        auto control=*locomotion;
        control.sprint_clip.reset();
        return project->character && sprint_walk_control.InitializeLocomotion(*project->character,control);
    };

    const bool negative_z_actor = project && project->character && project->character->faces_negative_z;
    bool support_reset_pending=false;
    auto& actor_yaw=primary_pose.yaw;
    actor_yaw=CharacterSpawnFacingYaw(negative_z_actor,
        player_actor ? project->player_spawn_facing_degrees : std::nullopt);
    NativeHeadingTurn heading_turn;
    NativeTurnStepClock turn_step_clock;
    heading_turn.Reset(actor_yaw);
    const auto turn_rate=player_actor ? project->character_turn_rate_degrees_per_second : std::nullopt;
    const auto save_session = [&](const std::filesystem::path& path)
    {
        if (!has_player) return world_kernel->Save(path);
        const auto checkpoint = physics.CapturePlayerCheckpoint(actor_yaw);
        return world_kernel->Save(path,&checkpoint);
    };
    const auto restore_session = [&](const std::filesystem::path& path)
    {
        PlayerCheckpoint checkpoint;
        if (!world_kernel->Load(path,has_player ? &checkpoint : nullptr)) return false;
        if (!sync_door())
        {
            door_ok = false; // An unusable host/collider cannot safely continue even before respawning.
            return false;
        }
        if (has_player)
        {
            physics.ApplyPlayerCheckpoint(checkpoint);
            player_smear.Reset();
            player_ribbon.Reset(physics.PlayerSprintSequence());
            if (renderer) renderer->SetSprintRibbon({});
            actor_hitstop.Reset();
            impact_frame.Reset();
            seen_sprint=physics.PlayerSprintSequence();
            actor_yaw = checkpoint.facing;
            heading_turn.Reset(actor_yaw);
            turn_step_clock.Reset();
            physics.ResetPlayerTurnDrive((negative_z_actor?std::numbers::pi_v<float>:0.F)-actor_yaw);
            spring_pose.Reset();
            spring_clock.Reset();
            previous_story_frame.reset();
            support_reset_pending=true;
        }
        return true;
    };
    std::array<unsigned,static_cast<std::size_t>(CharacterMotionState::Sprinting)+1> observed_states{};
    unsigned smoke_pose_publications=0;
    std::size_t smoke_spring_ticks=0,smoke_spring_reactions=0,smoke_spring_fallbacks=0;
    const auto scene_wind=project?project->scene_wind_acceleration.value_or(fate::npr::SceneWind{}):fate::npr::SceneWind{};
    const auto simulate_spring=[&](std::span<const CharacterMatrix> base_pose,
        std::optional<SpringActorFrame> actor_frame=std::nullopt) {
        if (!spring_pose.Advance60(base_pose,actor_frame,scene_wind)) return false;
        if (smoke_test || secondary_probe)
        {
            ++smoke_spring_ticks;
            smoke_spring_fallbacks+=spring_pose.ResetLinksLastStep();
            smoke_spring_reactions+=!std::ranges::equal(spring_pose.Pose(),base_pose);
        }
        return true;
    };
    std::uint64_t smoke_motion_trace=14695981039346656037ULL;
    const auto add_smoke_trace=[&](const std::array<float,3>& xyz) {
        for (const auto value : xyz)
        {
            smoke_motion_trace^=std::bit_cast<std::uint32_t>(value);
            smoke_motion_trace*=1099511628211ULL;
        }
    };
    bool observed_blend = false;
    bool observed_player_jump = false;
    bool observed_player_landing = false;
    unsigned actor_frames = 0;
    std::optional<SceneViewportTarget> actor_smoke_view;
    if (smoke_test && headless_smoke && ((locomotion && player_actor) || scene_navigation || clip_smear || clip_hitstop)) actor_smoke_view.emplace();
    const auto* walk_support=project && project->character_walk_support ? &*project->character_walk_support : nullptr;
    std::array<NativeSupportSkin,2> support_skin;
    NativeStopSwingClearance stop_swing;
    const bool stop_swing_enabled=project&&project->character_stop_swing_clearance_m.has_value();
    std::vector<CharacterMatrix> stop_swing_pose;
    bool stop_swing_was_submitted=false;

    const auto* swing_style=project && project->character_visual_swing_arc ? &*project->character_visual_swing_arc : nullptr;
    std::array<NativeVisualSwingArc,2> swing_arc;
    NativeArtPoseScale art_pose_scale;
    NativeArtScaleGuard art_scale_guard;
    const bool art_scale_guarded=project&&project->character_art_pose_scale_guarded_retreat;

    const bool art_scale_enabled=project&&!project->character_art_pose_scale.empty();
    std::vector<std::uint32_t> art_scale_roots;
    std::vector<CharacterMatrix> scaled_display_pose;
    bool art_scale_was_submitted=false;
    if(art_scale_enabled)
        for(const auto& track:project->character_art_pose_scale)art_scale_roots.push_back(track.node);
    bool swing_was_submitted=false;
    bool ordinary_hem_exposure=false;
    const bool hem_configured=project && project->character && std::ranges::any_of(project->character->garment_contacts,
        [](const auto& item){return item.hem_max_drop_metres>0.F;});
    std::vector<CharacterMatrix> displayed_base_pose, corrected_display_pose,art_display_pose;
    std::optional<CharacterWalkPoseSample> displayed_walk_sample;
    std::optional<SpringActorFrame> previous_support_actor;
    bool support_was_submitted=false;
    float support_unexposed_travel=0.F;
    const bool held_support=walk_support && locomotion && locomotion->walk_cycle_meters &&
        project->character_pose_hz!=0;
    const auto bind_support=[&] {
        return !walk_support || (project->character &&
            support_skin[0].Bind(project->character->node_parents,(*walk_support)[0],project->character_spring_roots) &&
            support_skin[1].Bind(project->character->node_parents,(*walk_support)[1],project->character_spring_roots) &&
            NativeSupportSkin::Disjoint(support_skin[0],support_skin[1]) &&
            (!swing_style || (swing_arc[0].Bind(project->character->node_parents,(*walk_support)[0].nodes[0],
                (*walk_support)[0].nodes[1],project->character->faces_negative_z,*swing_style) &&
                swing_arc[1].Bind(project->character->node_parents,(*walk_support)[1].nodes[0],
                (*walk_support)[1].nodes[1],project->character->faces_negative_z,*swing_style) &&
                NativeVisualSwingArc::Disjoint(swing_arc[0],swing_arc[1]))));
    };
    LocomotionSurfaceProbe sole_trace;
    std::vector<CharacterMatrix> published_probe_pose;
    std::array<std::string_view,2> feet_nodes{"J_Bip_L_Foot","J_Bip_R_Foot"};
    if(original_gait_probe){
        feet_nodes={"Fate_Foot.L","Fate_Foot.R"};
        if(walk_support){feet_nodes={project->character->node_names.at((*walk_support)[0].nodes[2]),
            project->character->node_names.at((*walk_support)[1].nodes[2])};}
    }
    const char* sole_material=sole_probe ? std::getenv("FATE_NATIVE_SMOKE_SOLE_MATERIAL") : nullptr;
    if (sole_probe && (!has_player || !player_actor || !locomotion || !project->character || !sole_material ||
        !sole_trace.Bind(*project->character,feet_nodes,sole_material)))
    {
        std::cerr << "Sole trace needs a bound player, locomotion, and distinct heel/toe mesh support.\n";
        renderer.reset();
        bgfx::shutdown();
        quit_sdl();
        return EXIT_FAILURE;
    }
    if ((additional_walk_support&&!actor_simulations.BindRoutedSupport(additional->id)) ||
        !bind_support() || (stop_swing_enabled&&(!walk_support||!project->character||
            !stop_swing.Bind(project->character->node_parents,{(*walk_support)[0].nodes,(*walk_support)[1].nodes},
                *project->character_stop_swing_clearance_m,project->character_spring_roots))) || (art_scale_enabled&&(!project->character||
        !art_pose_scale.Bind(project->character->node_parents,project->character_art_pose_scale,
            project->character_art_pose_protected_nodes))) ||
        !setup_sprint_pose_control() || (spring_enabled && (!project->character || !spring_pose.Bind(*project->character,project->character_spring_roots,project->character_spring_root_motion_scale,project->character_spring_bend_preference_degrees))) ||
        (clip_smear && (!project->character || !smear.Bind(*project->character,clip_smear->attachment_node,clip_smear->offset))) ||
        (sprint_ribbon && (!project->character ||
            !player_ribbon.Bind(*project->character,*sprint_ribbon,physics.PlayerSprintSequence()))) ||
        (sprint_smear && (!project->character || !player_smear.Bind(*project->character,sprint_smear->attachment_node,sprint_smear->offset))) ||
        (clip && (!project->character || !motion.Initialize(*project->character,*clip))) ||
        (additional_features&&(!additional_state||!additional_state->scene_features.Initialize(additional_features,
            additional->binding.character,additional->binding.character_scene_feature_sha256))) ||
        (additional_clip&&(!additional->binding.character||!additional_state->motion.Initialize(*additional->binding.character,*additional_clip))) ||
        (additional_locomotion&&(!additional->binding.character||!additional_state->motion.InitializeLocomotion(*additional->binding.character,*additional_locomotion))) ||
        (additional_spring_enabled&&!additional_state->spring.Bind(*additional->binding.character,additional->binding.character_spring_roots,
            additional->binding.character_spring_root_motion_scale,additional->binding.character_spring_bend_preference_degrees)) ||
        (locomotion && (!project->character || !motion.InitializeLocomotion(*project->character,*locomotion))))
    {
        std::cerr << "Character motion could not initialize on this rig.\n";
        renderer.reset();
        bgfx::shutdown();
        quit_sdl();
        return EXIT_FAILURE;
    }
    auto* additional_support=additional?actor_simulations.RoutedSupport(additional->id):nullptr;
    NativeCharacterCloth* garment_cloth=nullptr;
    // The authored cloth exposure is simulation data, not the selected
    // plain/NPR draw cache. Keep it while plain presentation is visible so
    // prospective art-pose guards and held restoration use the same sample.
    auto& canonical_cloth_exposure=primary_pose.display_cloth;
    if(project && project->character)
    {
        for(std::size_t i=0;i<project->character->garment_contacts.size();++i)
            if(project->character->garment_contacts[i].jolt_cloth)
            {
                if(garment_cloth || (!player_actor && !scene_navigation) || !locomotion)
                {
                    std::cerr<<"Jolt garment requires one player or routed scene locomotion cloth.\n";
                    renderer.reset();bgfx::shutdown();quit_sdl();return EXIT_FAILURE;
                }
                if(!actor_simulations.BindCloth(NativeActorMotionRegistry::PrimaryId,i,project->character->bind_world))
                {
                    std::cerr<<"Signed Jolt garment could not initialize.\n";
                    renderer.reset();bgfx::shutdown();quit_sdl();return EXIT_FAILURE;
                }
                garment_cloth=actor_simulations.Cloth(NativeActorMotionRegistry::PrimaryId);
                const auto topology=garment_cloth->Topology();
                std::cout<<"NativeJoltGarment,"<<topology.particles<<','<<topology.pinned<<','<<topology.faces<<','<<topology.edges<<','<<topology.bends<<'\n';
            }
    }
    NativeCharacterCloth* additional_cloth=nullptr;
    if(additional&&additional->binding.character)
        for(std::size_t i=0;i<additional->binding.character->garment_contacts.size();++i)
            if(additional->binding.character->garment_contacts[i].jolt_cloth)
            {
                if(additional_cloth||!additional_navigation||!additional_locomotion)
                {std::cerr<<"Additional physical garment requires one routed locomotion cloth.\n";renderer.reset();bgfx::shutdown();quit_sdl();return EXIT_FAILURE;}
                if(!actor_simulations.BindCloth(additional->id,i,additional->binding.character->bind_world))
                {std::cerr<<"Additional signed Jolt garment initialization failed.\n";renderer.reset();bgfx::shutdown();quit_sdl();return EXIT_FAILURE;}
                additional_cloth=actor_simulations.Cloth(additional->id);
                const auto t=additional_cloth->Topology();
                std::cout<<"AdditionalNativeJoltGarment,"<<additional->id<<','<<t.particles<<','<<t.pinned<<','<<t.faces<<','<<t.edges<<','<<t.bends<<'\n';
            }
    PlayerCamera camera(project ? project->follow_camera : std::nullopt);
    bool stereo_inspection=false,stereo_unavailable_warned=false;
    PresentationPointer compare_pointer;
#ifdef FATE_NATIVE_EDITOR
    // The runtime shares the native UI renderer, but owns an independent
    // context, never an editor document or a persisted setting.
    std::unique_ptr<EditorImguiRenderer> comparison_gui;
    std::unique_ptr<ImGuiContext,decltype(&ImGui::DestroyContext)> comparison_context(nullptr,ImGui::DestroyContext);
    constexpr bgfx::ViewId comparison_view=5;
    if (window && renderer && project && project->character && ramp && !requested_smoke)
    {
        comparison_context.reset(ImGui::CreateContext());
        ImGui::GetIO().IniFilename=nullptr;
        comparison_gui=std::make_unique<EditorImguiRenderer>();
        if (!comparison_gui->Initialize())
        {
            std::cerr<<"Presentation corner unavailable; F10 remains active.\n";
            comparison_gui.reset();
            comparison_context.reset();
        }
        else bgfx::setViewClear(comparison_view,BGFX_CLEAR_NONE);
    }
    const auto draw_comparison=[&] {
        if (!comparison_gui) return;
        int logical_w{},logical_h{};
        if (!SDL_GetWindowSize(window,&logical_w,&logical_h) || logical_w<=0 || logical_h<=0 ||
            width<=0 || height<=0 || width>UINT16_MAX || height>UINT16_MAX) return;
        auto& io=ImGui::GetIO();
        io.DisplaySize={float(logical_w),float(logical_h)};
        io.DisplayFramebufferScale={float(width)/logical_w,float(height)/logical_h};
        io.DeltaTime=1.F/60.F;
        ImGui::NewFrame();
        const auto r=PresentationCorner::ForSize(logical_w,logical_h);
        if (r.right>r.left)
        {
            auto* draw=ImGui::GetForegroundDrawList();
            // Colors are linear because the native swap chain applies sRGB.
            const auto col=[](float r,float g,float b,float a=1.F){return ImGui::ColorConvertFloat4ToU32({r,g,b,a});};
            draw->AddRectFilled({r.left,r.top},{r.right,r.bottom},col(.014F,.021F,.034F,.96F),8.F);
            draw->AddRect({r.left,r.top},{r.right,r.bottom},col(.11F,.24F,.30F),8.F);
            draw->AddText({r.left+12,r.top+8},col(.55F,.74F,.82F),"2D MAGIC  /  CHARACTER ONLY");
            draw->AddRectFilled({r.left+10,r.top+29},{r.right-10,r.bottom-9},
                plain_presentation?col(.16F,.10F,.07F):col(.035F,.20F,.24F),5.F);
            draw->AddText({r.left+18,r.top+36},col(.95F,.97F,.96F),
                plain_presentation?"PLAIN 3D  ->  NPR":"ANIME NPR  ->  PLAIN 3D");
            draw->AddText({r.left+18,r.top+51},col(.60F,.68F,.73F),plain_presentation?"Click or F10  |  F7 in NPR":"Click or F10  |  F7 mood");
        }
        ImGui::Render();
        if(!comparison_gui->Submit(*ImGui::GetDrawData(),comparison_view,width,height))
            std::cerr<<"Presentation corner draw failed.\n";
    };
#endif
    const int smoke_frame_count = scene_navigation ? 600 : 132;
    bool navigator_walk_animation = false;
    bool navigator_idle_animation = false;
    float navigation_travel_m = 0.F;
    float navigation_largest_step = 0.F;
    float route_min_z = std::numeric_limits<float>::infinity();
    float route_max_z = -route_min_z;
    auto previous_navigation_feet=scene_navigation?initial_navigation->feet:std::array<float,3>{};
    int smoke_frames = 0;
    const int preview_frame_count=npc_cloth_probe ? 600 : idle_air_probe ? 360 : hem_settling_probe ? 240 : sole_probe ? 168 : 8;
    int preview_frames=0;
    constexpr std::uint16_t preview_side=192;
    std::optional<SceneViewportTarget> preview_surface;
    if (preview_probe) preview_surface.emplace();
    // In a headless performance fixture render at the game viewport size,
    // without repeated readbacks. Ordinary smoke keeps the old 192px target.
    const bool profile_headless=frame_cost.Enabled() && headless_smoke && preview_probe;
    std::optional<SceneViewportTarget> profile_resolve_surface;
    if(profile_headless)profile_resolve_surface.emplace();
    const std::uint16_t profile_width=1280,profile_height=720;

    std::optional<SceneViewportTarget> sprint_pixel_surface;
    if (sprint_probe || ribbon_probe || (practice_probe && practice->impact_strength>0.F)) sprint_pixel_surface.emplace();
    unsigned sprint_pixel_attempts=0, sprint_pixels=0, sprint_crop_verified=0, sprint_depth_verified=0;
    const bool sprint_crop_control=camera_probe && orbit_mode=="fixed-near";
    using SprintPixel=std::array<std::uint8_t,4>;
    const std::uint16_t sprint_width=face_optics && street_sprint_mode ? 1280 : (camera_probe ? 384 : 256),
        sprint_height=face_optics && street_sprint_mode ? 720 : (camera_probe ? 216 : 256);
    std::optional<SceneViewportTarget> face_pixel_surface;
    if (face_probe) face_pixel_surface.emplace();
    unsigned face_samples=0,face_positive=0,face_changes=0;
    bool face_replay_exact=true;
    std::optional<SceneViewportTarget> morph_pixel_surface;
    if (morph_probe) morph_pixel_surface.emplace();
    unsigned morph_samples=0,morph_positive=0;
    bool morph_replay_exact=true;
    std::optional<SceneViewportTarget> probe_resolve_surface;
    probe_resolve_surface.emplace();
    bool eye_overlay_render_ok=true,eye_overlay_failure_drained=false;
    const auto reject_eye_overlay_submission=[&]() {
        if(!renderer||!renderer->EyeOverlaySubmissionFailed())return false;
        eye_overlay_render_ok=false;
        if(!eye_overlay_failure_drained)
        {
            renderer->EndFrame(bgfx::frame());
            eye_overlay_failure_drained=true;
        }
        return true;
    };
    const auto take_pixels=[&](SceneViewportTarget& surface,std::uint16_t width,std::uint16_t height,
        std::vector<CharacterGpu::CameraMorphEvaluation>* evaluations=nullptr,bool force_1x=false) -> std::vector<SprintPixel> {
        if(renderer->EyeOverlaySubmissionFailed()){eye_overlay_render_ok=false;return {};}
        const bool resolved=renderer->RuntimeSupersampling()&&!force_1x;
        // The resolved target survives submission and readback.
        const auto texture=resolved ? renderer->SubmitResolvedViewport(surface,*probe_resolve_surface,width,height,evaluations) :
            renderer->SubmitViewport(surface,width,height,false,evaluations);
        if (!bgfx::isValid(texture))
        {
            if(renderer->EyeOverlaySubmissionFailed())eye_overlay_render_ok=false;
            return {};
        }
        if (resolved) std::cout << "NativeProbe2xResolve," << width << ',' << height << '\n';
        const auto read=bgfx::createTexture2D(width,height,false,1,bgfx::TextureFormat::RGBA8,
            BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
        if (!bgfx::isValid(read)) return {};
        std::vector<SprintPixel> pixels(std::size_t(width)*height);
        bgfx::blit(resolved ? SceneRenderer::resolve_view+1 : SceneRenderer::viewport_view+1,{.handle=read},{.handle=texture});
        bgfx::frame();
        const auto ready=bgfx::read({.handle=read},pixels.data());
        if (ready==UINT32_MAX) pixels.clear();
        else while (bgfx::frame()<ready) {}
        bgfx::destroy(read);
        return pixels;
    };
    std::optional<std::array<SceneViewportTarget,2>> stereo_probe_targets;
    if(stereo_capture)stereo_probe_targets.emplace();
    std::optional<SceneViewportTarget> pose_capture_surface;
    if (pose_capture) pose_capture_surface.emplace();
    unsigned pose_capture_count=0;
    bool pose_capture_exact=true;
    std::optional<SceneViewportTarget> compare_surface;
    if (compare_probe) compare_surface.emplace();
    bool exact_compare_replay=false;
    unsigned compare_changed=0;
    const auto take_sprint_pixels=[&]() { return take_pixels(*sprint_pixel_surface,sprint_width,sprint_height); };
    bool physics_ok = true;
    bool jump_verified = !has_player;
    bool neutral_pixels_verified = false;
    bool first_anime_band_verified = false;
    bool second_anime_band_verified = false;
    bool completed_style_check = false;
    flecs::world world;
    world.system<>("Physics")
        .kind(flecs::OnUpdate)
        .run([&](flecs::iter& frame)
        {
            const auto started=frame_cost.Start();
            const auto seconds=(smoke_test || preview_probe) ? PhysicsWorld::fixed_step : frame.delta_time();
            const auto report_edges=[&](const nlohmann::json& reply,unsigned first_sample) {
                if(!reply.value("ok",false)||!reply.contains("events")||!reply.at("events").is_array())return false;
                for(const auto& edge:reply.at("events"))
                    std::cout<<"NativeTriggerZone,"<<edge.at("id").get<std::string>()<<','
                        <<(edge.at("occupied").get<bool>()?"enter":"leave")<<','
                        <<first_sample+edge.at("sample").get<unsigned>()<<'\n';
                return true;
            };
            if(has_trigger_actions)
            {
                std::vector<nlohmann::json> action_publications;
                physics_ok=physics.AdvanceWithPlayerTickAction(seconds,[&](const std::array<float,3>& feet,unsigned sample) {
                    const auto reply=world_kernel->SampleTriggerZones(std::span(&feet,1));
                    if(!report_edges(reply,sample)||!reply.contains("actions")||!reply.at("actions").is_array())return false;
                    for(const auto& action:reply.at("actions"))
                    {
                        const auto index=action.at("door").get<std::size_t>();
                        if(!action.value("ok",false)||index>=doors.size()||
                            doors[index]->door_instance_id!=action.at("target").get<std::string>())return false;
                        const auto& state=action.at("state");
                        const bool open=!state.at("locked").get<bool>()&&state.at("open").get<bool>();
                        // Jolt has completed this tick. Synchronize only the
                        // authoritative collider before another tick starts.
                        // Renderer/audio/title remain outside the callback.
                        if(!physics.SetDoorPose(PoseFromDoorHinge(doors[index]->position,open),index))return false;
                        action_publications.push_back(action);
                    }
                    return true;
                });
                if(physics_ok)
                    for(const auto& action:action_publications)
                    {
                        const auto index=action.at("door").get<std::size_t>();
                        // Never reapply an intermediate collider pose after
                        // later ticks have already committed a newer state.
                        if(!apply_use(action,index,true)){physics_ok=false;break;}
                        std::cout<<"NativeTriggerDoorAction,"<<action.at("source").get<std::string>()<<','
                            <<action.at("edge").get<std::string>()<<','<<action.at("target").get<std::string>()<<','
                            <<action.at("event").at("event").get<std::string>()<<'\n';
                    }
            }
            else
            {
                std::vector<std::array<float,3>> trigger_samples;
                physics_ok=physics.Advance(seconds,has_triggers?&trigger_samples:nullptr);
                if(physics_ok&&has_triggers&&!trigger_samples.empty())
                    physics_ok=report_edges(world_kernel->SampleTriggerZones(trigger_samples),0);
            }
            frame_cost.Physics(started);
        });
    // Only these two independent simulation owners were verified for overlap.
    // All input, renderer, scene/world access and publication stay on main.
    const bool independent_actor_pair=player_actor&&locomotion&&garment_cloth&&
        additional_navigation&&additional_locomotion&&additional_cloth;
    if(peer_garment_audit_flag&&!independent_actor_pair)
    {
        std::cerr<<"Peer garment audit requires two independent signed physical locomotion actors.\n";
        renderer.reset();bgfx::shutdown();quit_sdl();return EXIT_FAILURE;
    }
    const auto actor_prepare_mode=ResolveNativeActorPrepare(*actor_prepare_policy,
        independent_actor_pair,std::thread::hardware_concurrency());
    if(!actor_prepare_mode)
    {
        std::cerr<<"Parallel actor preparation requires two independent signed physical locomotion actors.\n";
        renderer.reset();bgfx::shutdown();quit_sdl();return EXIT_FAILURE;
    }
    const bool parallel_actor_ready=*actor_prepare_mode==NativeActorPrepareMode::Parallel;
    if(headless_smoke||smoke_test||cost_flag)
        std::cout<<"NativeParallelActorPrepare,"<<(parallel_actor_ready?"async":"serial")<<'\n';
    world.system<>("Present")
        .kind(flecs::PostFrame)
        .run([&](flecs::iter& frame)
        {
            if(!eye_overlay_render_ok||(has_trigger_actions&&!physics_ok))return; // Failed tick must not publish a partial frame.
            const auto preparation_start=frame_cost.Start();
            if (renderer)
            {
                // Reset before every diagnostic and production submission,
                // not after the sprint/face/morph/stereo probe routes.
                renderer->ResetEyeOverlaySubmissionFailure();
                eye_overlay_failure_drained=false;
                const auto& reject_overlay_frame=reject_eye_overlay_submission;
#ifdef FATE_NATIVE_EDITOR
                NativeReviewedSoleTrace::FrameInput reviewed_frame;
#endif
                // Capture actor-keyed physical state once after the fixed
                // update, before launching any presentation preparation.
                const auto physical_frame=NativeActorFrameInputs::Capture(actor_states,physics,player_actor,
                    scene_navigation,additional_navigation);
                if(!physical_frame){physics_ok=false;return;}
                const auto* primary_input=physical_frame->Find(NativeActorMotionRegistry::PrimaryId);
                const auto* peer_navigation=additional_navigation?physical_frame->Find(additional->id):nullptr;
                if((player_actor&&!primary_input)||(scene_navigation&&!primary_input)||(additional_navigation&&!peer_navigation)||
                    (project&&project->character_pose_hz_by_state&&locomotion&&!primary_input))
                {physics_ok=false;return;}
                if (sprint_ribbon) renderer->SetSprintRibbon({});
                CameraPlacement placed_camera{};
                if (has_player)
                {
                    physics_ok = renderer->SetPlayerFeet(physics.PlayerFeet()) && physics_ok;
                    const auto eye = camera.Place(physics,review_lens);
                    placed_camera=eye;
                    renderer->SetCamera(eye);
                    if (camera_probe)
                    {
                        std::cout << std::setprecision(9) << "StreetCamera," << preview_frames << ',' << eye.follow;
                        for (const auto v:eye.eye) std::cout << ',' << v;
                        for (const auto v:eye.target) std::cout << ',' << v;
                        std::cout << '\n';
                    }
                    if (smoke_test && player_actor && locomotion)
                    {
                        add_smoke_trace(physics.PlayerFeet());
                        add_smoke_trace(eye.eye);
                        add_smoke_trace(eye.target);
                    }
                    auto listener = physics.PlayerFeet();
                    listener[1] += 1.35F;
                    auto forward = std::array{eye.target[0]-eye.eye[0],0.F,eye.target[2]-eye.eye[2]};
                    if (!eye.follow || std::hypot(forward[0],forward[2]) < 1e-3F)
                        forward = {0.F,0.F,1.F};
                    audio.SetListener(listener,forward);
                }
                const float delta = (smoke_test || preview_probe) ? static_cast<float>(PhysicsWorld::fixed_step) :
                    std::clamp(static_cast<float>(frame.delta_time()),0.0F,0.1F);
                // The scene-bound standalone actor has its own Ozz playhead.
                // Primary hitstop, root motion, cloth and pose exposure never
                // advance or hold this clock implicitly.
                std::future<bool> additional_job;
                std::function<void(bool)> additional_publish;
                const auto finish_parallel_additional=[&]{
                    if(!additional_job.valid())return;
                    try {additional_publish(additional_job.get());}
                    catch(const std::exception& ex)
                    {
                        std::cerr<<"Additional actor preparation failed: "<<ex.what()<<'\n';
                        physics_ok=false;
                    }
                    catch(...)
                    {
                        std::cerr<<"Additional actor preparation failed with unknown exception.\n";
                        physics_ok=false;
                    }
                };
                if(additional_navigation)
                {
                    const auto feet=peer_navigation->feet;
                    const auto measured=peer_navigation->motion;
                    const bool arrived=peer_navigation->arrived;
                    const auto speed=std::hypot(measured.world_x,measured.world_z);
                    if(speed>.05F)additional_state->yaw=CharacterFacingYaw(additional->binding.character->faces_negative_z,measured.world_x,measured.world_z);
                    const SpringActorFrame current{feet,additional_state->yaw};
                    const bool published=additional_state->exposure.PublishThisFrame(delta);
                    const auto compute=[&,additional_state,additional_cloth,current,delta,speed,measured]() {
                        auto tick=[&](float dt,const SpringActorFrame& sampled){
                            if(!additional_locomotion||!additional_state->motion.AdvanceLocomotion(dt,speed,measured.grounded,false))return false;
                            if(additional_cloth&&!additional_cloth->Advance(additional_state->motion.WorldPose(),{sampled.origin,sampled.yaw_radians},dt,scene_wind))return false;
                            return !additional_spring_enabled||additional_state->spring.Advance60(additional_state->motion.WorldPose(),sampled,scene_wind);
                        };
                        bool advanced=false;
                        if(additional_spring_enabled)
                        {
                            auto prior=additional_state->previous_frame.value_or(current);
                            if(std::hypot(prior.origin[0]-current.origin[0],prior.origin[1]-current.origin[1],prior.origin[2]-current.origin[2])>3.F)
                            {additional_state->spring.Reset();additional_state->spring_clock.Reset();prior=current;}
                            additional_state->previous_frame=current;
                            const auto turn=std::remainder(current.yaw_radians-prior.yaw_radians,2.F*std::numbers::pi_v<float>);
                            advanced=additional_state->spring_clock.AdvanceInterpolated(delta,[&](float step,float fraction){
                                auto sampled=prior;
                                for(unsigned axis=0;axis<3;++axis)sampled.origin[axis]=std::lerp(prior.origin[axis],current.origin[axis],fraction);
                                sampled.yaw_radians+=fraction*turn;
                                return tick(step,sampled);
                            });
                        }
                        else advanced=tick(delta,current);
                        return advanced;
                    };
                    const bool additional_plain=plain_presentation,additional_refresh=refresh_presentation_pose;
                    const auto publish_additional=[&,additional_state,additional_cloth,additional_support,feet,measured,speed,published,additional_plain,additional_refresh,delta,arrived](bool advanced){
                        const auto pose=additional_spring_enabled&&!additional_state->spring.Pose().empty()?additional_state->spring.Pose():additional_state->motion.WorldPose();
                        physics_ok=advanced&&renderer->PlaceAdditionalActor(additional->id,feet,additional_state->yaw)&&physics_ok;
                        if(published)
                        {
                            additional_state->display_pose.assign(pose.begin(),pose.end());
                            if(additional_cloth)additional_state->display_cloth=additional_cloth->DisplayMesh();
                            if(additional_facial)additional_state->display_face=SampleFacialPresentation(*additional_facial,additional_state->facial_seconds);
                        }
                        additional_state->facial_seconds+=delta;
                        if(additional_walk_support)
                            physics_ok=advanced&&additional_support->Advance(additional_state->motion.WorldPose(),
                                additional_state->motion.WalkPoseSample(),feet,additional_state->yaw,delta,measured.grounded,published)&&physics_ok;
                        if(published||additional_plain||additional_refresh||additional_walk_support)
                        {
                            const auto display=additional_plain?additional_state->motion.WorldPose():
                                (additional_walk_support?additional_support->Pose():std::span<const CharacterMatrix>(additional_state->display_pose));
                            if(additional_cloth)
                            {
                                const auto cloth=additional_plain?std::span<const NativeCharacterCloth::Vec>{}:
                                    std::span<const NativeCharacterCloth::Vec>(additional_state->display_cloth);
                                physics_ok=renderer->SetAdditionalActorGarmentSimulation(additional->id,additional_cloth->GarmentIndex(),cloth)&&physics_ok;
                            }
                            if(additional_facial&&!additional_plain)
                                physics_ok=renderer->SetAdditionalActorPoseExpression(additional->id,display,additional_state->display_face)&&physics_ok;
                            else physics_ok=renderer->SetAdditionalActorPose(additional->id,display)&&physics_ok;
                        }
                        if(headless_smoke||smoke_test)
                        {
                            std::cout<<"AdditionalActorExposure,"<<preview_frames<<','<<published<<','<<additional_state->exposure.ActiveRate()<<'\n';
                            if(additional_walk_support)
                            {
                                const auto support_pose=additional_support->Pose();
                                const auto* bytes=reinterpret_cast<const std::uint8_t*>(support_pose.data());
                                std::cout<<"AdditionalActorSupportPose,"<<preview_frames<<','<<additional_support->Changed()<<','
                                    <<picosha2::hash256_hex_string(bytes,bytes+support_pose.size_bytes())<<'\n';
                            }
                            if(additional_cloth)
                            {
                                const auto& c=additional_cloth->LastStep();
                                std::cout<<"AdditionalActorCloth,"<<preview_frames<<','<<additional_cloth->Steps()<<','<<published
                                   <<','<<c.pin_error<<','<<c.max_displacement<<','<<c.max_edge_strain<<','<<c.min_capsule_clearance
                                   <<','<<additional_cloth->MappedStrain()<<','<<c.retries<<','<<c.iterations_used<<'\n';
                                const auto* contacts=renderer->AdditionalActorGarmentContactResults(additional->id);
                                if(!contacts)physics_ok=false;
                                else for(const auto& contact:*contacts)
                                    std::cout<<"AdditionalActorGarmentContact,"<<preview_frames<<','<<contact.initial_pairs<<','<<contact.remaining_pairs<<','<<contact.moved_vertices<<'\n';
                            }
                        }
                        if(smoke_test||headless_smoke)
                        {
                            const auto pose=additional_state->motion.WorldPose();const auto* bytes=reinterpret_cast<const std::uint8_t*>(pose.data());
                            std::cout<<"AdditionalActorRoute,"<<preview_frames<<','<<additional->id<<','<<feet[0]<<','<<feet[1]
                                <<','<<feet[2]<<','<<speed<<','<<measured.grounded<<','<<arrived<<','
                                <<static_cast<int>(additional_state->motion.State())<<','<<additional_state->yaw<<','
                                <<picosha2::hash256_hex_string(bytes,bytes+pose.size_bytes())<<'\n';
                        }
                    };
                    if(parallel_actor_ready)
                    {
                        additional_publish=publish_additional;
                        try {additional_job=std::async(std::launch::async,compute);}
                        catch(const std::system_error&)
                        {
                            // Thread resource denial does not omit the NPC.
                            publish_additional(compute());
                        }
                    }
                    else publish_additional(compute());
                }
                else if(additional_features)
                {
                    if(!physics_ok)return;
                    auto& features=additional_state->scene_features;
                    if(!features.Publish(delta,[&](auto pose){
                        if(!renderer->SetAdditionalActorPose(additional->id,pose))return false;
                        const auto actual=renderer->SnapshotAdditionalActorPublishedPose(additional->id);
                        return actual&&std::ranges::equal(*actual,pose);
                    })){physics_ok=false;return;}
                    if(smoke_test||headless_smoke||preview_probe){
                        const auto pose=features.PublishedPose();
                        nlohmann::json clocks=nlohmann::json::array(),skin=nlohmann::json::array();
                        const auto rows=additional_features->Sources();
                        for(std::size_t i=0;i<rows.size();++i)clocks.push_back({{"group",rows[i].group},{"seconds",features.PublishedSeconds()[i]},
                            {"next_seconds",features.NextSeconds()[i]},{"rate",rows[i].rate}});
                        const auto& asset=*additional->binding.character;
                        for(const auto& v:asset.vertex_streams.front()){
                            auto point=SkinPosition(v,asset.skins.front(),pose);
                            if(!point){physics_ok=false;return;}skin.push_back(*point);
                        }
                        std::cout<<"AdditionalSceneFeatureFrame,"<<nlohmann::json{{"actor",additional->id},{"binding_sha256",additional_features->Fingerprint()},
                            {"publication",features.Publications()},{"delta",delta},{"clocks",clocks},{"pose",std::vector<CharacterMatrix>(pose.begin(),pose.end())},{"skin",skin}}.dump()<<'\n';
                    }
                }
                else if(additional_clip)
                {
                    physics_ok=additional_state->motion.SampleLoop(additional_state->clip_seconds)&&
                        renderer->SetAdditionalActorPose(additional->id,additional_state->motion.WorldPose())&&physics_ok;
                    if(smoke_test||headless_smoke)
                    {
                        const auto pose=additional_state->motion.WorldPose();
                        const auto* bytes=reinterpret_cast<const std::uint8_t*>(pose.data());
                        std::cout<<"AdditionalActorPose,"<<preview_frames<<','<<additional->id<<','<<additional_state->clip_seconds<<','
                            <<picosha2::hash256_hex_string(bytes,bytes+pose.size_bytes())<<'\n';
                    }
                    additional_state->clip_seconds=std::fmod(additional_state->clip_seconds+delta,additional_clip->duration_seconds);
                }
                if (practice)
                {
                    const auto impact=physics.TakePracticeImpact();
                    if (impact)
                    {
                        if (practice_probe) { ++practice_cues; observed_practice_tick=impact->simulation_tick; }
                        if (!plain_presentation && impact_enabled) impact_frame.Begin(practice->impact_strength);
                        if (!plain_presentation && practice->duration_ticks)
                            physics_ok=actor_hitstop.Begin(practice->duration_ticks) && physics_ok;
                    }
                }
                const auto impact_amount=impact_enabled ? impact_frame.SampleAndAdvance(
                    practice_probe ? PhysicsWorld::fixed_step : frame.delta_time()) : 0.F;
                renderer->SetCharacterImpact(impact_amount);
                if (hitstop_probe && smoke_frames==hitstop_cue_frame)
                    physics_ok=actor_hitstop.Begin(6) && physics_ok;
                const auto actor_frame_time=actor_hitstop.Advance((practice_probe || hitstop_probe || (clip_hitstop && smoke_test)) ? PhysicsWorld::fixed_step : delta);
                if (practice_probe) practice_held+=actor_frame_time.held;
                const auto actor_delta=static_cast<float>(actor_frame_time.animation_delta);
                NativeTurnStepSample current_turn_step{};
                const bool turn_step_was_active=turn_step_clock.Sample().weight>0.F;
                if(player_actor&&locomotion&&locomotion->turn_steps)
                {
                    const auto feet=primary_input->feet;
                    if(previous_story_frame&&std::hypot(previous_story_frame->origin[0]-feet[0]-project->character_position[0],
                        previous_story_frame->origin[1]-feet[1]-project->character_position[1],
                        previous_story_frame->origin[2]-feet[2]-project->character_position[2])>3.F)
                        turn_step_clock.Reset();
                    const auto drive=primary_input->turn_drive;
                    const auto intent=drive?std::optional{NativeTurnStepIntent{drive->heading_yaw,drive->target_yaw,
                        drive->pivoting,drive->input_active}}:std::nullopt;
                    physics_ok=turn_step_clock.Advance(actor_delta,(*locomotion->turn_steps)[0].duration_seconds,
                        intent,primary_input->motion.grounded,primary_input->sprint_applied,actor_frame_time.held)&&physics_ok;
                    current_turn_step=turn_step_clock.Sample();
                    if(sole_probe)
                        std::cout<<std::setprecision(9)<<"StreetTurnStep,"<<preview_frames<<','<<current_turn_step.direction<<','
                            <<current_turn_step.ratio<<','<<current_turn_step.weight<<'\n';
                }
                const bool turn_step_active=current_turn_step.weight>0.F;
                // Advance the same authored exposure clock even during the plain view.
                // Leaving the overlay cannot rephase it or carry a stale plain pose.
                int selected_pose_hz=project ? project->character_pose_hz : 0;
                std::optional<CharacterMotionState> adaptive_state;
                float refine_advance=0.F;
                if(project&&project->character_pose_hz_by_state&&locomotion)
                {
                    // The same measured Jolt state and hysteresis that the
                    // motion mixer consumes below; no guessed camera/motion
                    // velocity, no changes to simulation.
                    const auto measured=primary_input->motion;
                    bool state_can_advance=!actor_frame_time.held;
                    if(state_can_advance&&spring_enabled)
                    {
                        auto position=primary_input->feet;
                        if(player_actor)for(unsigned i=0;i<3;++i)position[i]+=project->character_position[i];
                        const bool reset=previous_story_frame&&std::hypot(previous_story_frame->origin[0]-position[0],
                            previous_story_frame->origin[1]-position[1],previous_story_frame->origin[2]-position[2])>3.F;
                        state_can_advance=reset?static_cast<double>(actor_delta)+1.e-8>=CharacterSecondaryClock::StepSeconds:
                            spring_clock.WillStep(actor_delta);
                        if(!reset&&spring_clock.StepsDue(actor_delta)==1)
                            refine_advance=static_cast<float>(CharacterSecondaryClock::StepSeconds);
                    }
                    else if(state_can_advance)refine_advance=actor_delta;
                    adaptive_state=state_can_advance?
                        SelectCharacterMotionState(motion.State(),std::hypot(measured.world_x,measured.world_z),
                            measured.grounded,player_actor&&primary_input->sprint_applied,locomotion->sprint_clip.has_value()):motion.State();
                    selected_pose_hz=(*project->character_pose_hz_by_state)[static_cast<std::size_t>(*adaptive_state)];
                }
                const bool base_publication=!actor_frame_time.held &&
                    (adaptive_state?pose_exposure.PublishThisFrame(actor_delta,selected_pose_hz):pose_exposure.PublishThisFrame(actor_delta));
                bool extra_publication=false;
                if(project&&project->character_move_swing_refinement&&!base_publication&&!actor_frame_time.held&&
                    player_actor&&adaptive_state&&*adaptive_state==CharacterMotionState::Moving&&
                    selected_pose_hz==30&&walk_support&&actor_delta>0.F&&actor_delta<=1.F/45.F)
                {
                    const auto sample=motion.WalkPoseSample();
                    if(sample&&sample->state==CharacterMotionState::Moving)
                    {
                        const std::array windows{(*walk_support)[0].window,(*walk_support)[1].window};
                        extra_publication=CanRefineUnplantedMovePose(sample->phase,sample->weight,refine_advance,
                            windows,CharacterLocomotion::max_walk_cycles_per_second);
                    }
                }
                bool stop_publication=false;
                if(project&&project->character_stop_transition_refinement&&player_actor&&adaptive_state&&
                    *adaptive_state==CharacterMotionState::Idle&&selected_pose_hz==12&&
                    !base_publication&&!actor_frame_time.held)
                {
                    const auto weights=motion.BlendWeights();
                    stop_publication=CanRefineStopTransition(weights[1],weights[3],refine_advance);
                }
                bool support_publication=false,start_publication=false;
                if(project&&project->character_move_exposure_refinement.Enabled()&&
                    !base_publication&&!extra_publication&&!stop_publication&&!actor_frame_time.held&&
                    player_actor&&adaptive_state&&*adaptive_state==CharacterMotionState::Moving&&
                    selected_pose_hz==30&&walk_support)
                {
                    const auto sample=motion.WalkPoseSample();
                    if(sample&&sample->state==CharacterMotionState::Moving)
                    {
                        const auto& profile=project->character_move_exposure_refinement;
                        support_publication=CanRefineSettledMove(sample->phase,sample->weight,refine_advance,profile);
                        if(!support_publication&&profile.startup&&locomotion)
                        {
                            const float blend=std::min({motion.ActiveBlendSeconds(),locomotion->blend_seconds,
                                locomotion->transition_blend.idle_to_move_seconds.value_or(locomotion->blend_seconds)});
                            start_publication=CanRefineStartupMove(sample->weight,motion.BlendWeights(),refine_advance,blend);
                        }
                    }
                }
                const bool turn_step_publication=(turn_step_active||turn_step_was_active)&&!actor_frame_time.held&&
                    (!spring_enabled||spring_clock.WillStep(actor_delta));
                if(turn_step_publication&&requested_smoke)std::cout<<"StreetTurnStepPublication,"<<preview_frames<<'\n';
                const bool authored_publication=base_publication||extra_publication||stop_publication||support_publication||start_publication||turn_step_publication;
                if(support_publication&&requested_smoke)std::cout<<"StreetExtraSupportPublication,"<<preview_frames<<'\n';
                if(start_publication&&requested_smoke)std::cout<<"StreetExtraStartPublication,"<<preview_frames<<'\n';
                if(stop_publication&&requested_smoke)std::cout<<"StreetExtraStopPublication,"<<preview_frames<<'\n';
                if(extra_publication&&requested_smoke)
                    std::cout<<"StreetExtraSwingPublication,"<<preview_frames<<'\n';
                if(adaptive_state&&requested_smoke)
                    std::cout<<"StreetAdaptivePose,"<<(preview_probe?preview_frames:smoke_frames)<<','<<selected_pose_hz<<','
                             <<static_cast<unsigned>(*adaptive_state)<<','<<authored_publication<<','<<actor_frame_time.held<<'\n';
                frame_cost.Pose(authored_publication);
                const double facial_sample_seconds=facial_seconds;
                const bool motion_facial=facial && facial->UsesMotionExpressions();
                if (facial)
                {
                    if (authored_publication && !motion_facial)
                    {
                        facial_display=SampleFacialPresentation(*facial,facial_seconds);
                        physics_ok=renderer->SetCharacterExpressionMix(facial_display) && physics_ok;
                    }
                    if (!actor_frame_time.held) facial_seconds+=actor_delta;
                    if (!motion_facial && (smoke_test || preview_probe))
                    {
                        std::cout << std::setprecision(9) << "StreetExpression," << preview_frames << ',' << authored_publication;
                        for (const auto& sample:facial_display) std::cout << ',' << sample.id << ',' << sample.weight;
                        std::cout << '\n';
                    }
                }
                const bool refresh=std::exchange(refresh_presentation_pose,false);
                const bool publish_pose=!actor_frame_time.held &&
                    (plain_presentation || authored_publication || refresh);
                if (mood_probe)
                    std::cout << "StreetMood," << preview_frames << ',' << mood_cycle << ',' << publish_pose << '\n';
                if (compare_probe)
                    std::cout << "StreetPresentation," << preview_frames << ',' << plain_presentation
                              << ',' << publish_pose << ',' << authored_publication << '\n';
                if (hitstop_probe && smoke_frames>=hitstop_cue_frame)
                {
                    hitstop_held_frames+=actor_frame_time.held;
                    hitstop_resume_publications+=publish_pose;
                }
                // Signed presentation collision: the physics reference uses the
                // same supported/articulated body as the eventual renderer.
                // Defer the *existing* ticks, never advance extra time.
                const bool deferred_cloth=player_actor&&garment_cloth&&walk_support&&
                    project->character->garment_contacts[garment_cloth->GarmentIndex()].jolt_follow_presented_pose;
                std::vector<std::pair<float,SpringActorFrame>> pending_cloth_ticks;
                const auto advance_pending_cloth=[&](std::span<const CharacterMatrix> body_pose) {
                    if(!deferred_cloth)return true;
                    return fate::npr::ConsumePresentedClothTicks(pending_cloth_ticks,[&](const auto& entry){
                        const auto& [tick,frame]=entry;
                        return garment_cloth->Advance(body_pose,{frame.origin,frame.yaw_radians},tick,scene_wind);
                    });
                };
                const auto publish=[&](std::span<const CharacterMatrix> ordinary_pose) {
                    if (!publish_pose) return true;
                    if(garment_cloth && (!deferred_cloth||plain_presentation) &&
                        (plain_presentation || authored_publication || refresh))
                    {
                        const auto exposed=plain_presentation?std::span<const NativeCharacterCloth::Vec>{}:
                            std::span<const NativeCharacterCloth::Vec>(garment_cloth->DisplayMesh());
                        if(!renderer->SetCharacterGarmentSimulation(garment_cloth->GarmentIndex(),exposed))return false;
                    }
                    const auto pose=spring_enabled && !spring_pose.Pose().empty() ? spring_pose.Pose() : ordinary_pose;
                    if (authored_publication && (walk_support || gait_phase_probe))
                        displayed_walk_sample=motion.WalkPoseSample();
                    if (walk_support)
                    {
                        if (authored_publication)
                        {
                            displayed_base_pose.assign(pose.begin(),pose.end());
                            support_unexposed_travel=0.F;
                        }
                        // Preserve the authored support solve in parallel. The
                        // plain comparison shows the live rig without that edit.
                        if (!plain_presentation) return true;
                    }
                    if (!walk_support && authored_publication && project && project->character_pose_hz>0)
                        authored_display_pose.assign(pose.begin(),pose.end());
                    const auto presented=!plain_presentation && refresh && !authored_publication &&
                        !authored_display_pose.empty() ? std::span<const CharacterMatrix>(authored_display_pose) : pose;
                    if (!renderer->SetCharacterPose(presented)) return false;
                    if (sole_probe) published_probe_pose.assign(presented.begin(),presented.end());
                    return true;
                };
                // A collision caused by an IK change on a newly authored exposure
                // may be solved by replaying its exact last spring step, not
                // by advancing time twice or altering a held cloth pose.
                std::optional<NativeCharacterSpringPose> before_publication_spring;
                std::vector<CharacterMatrix> publication_animation;
                std::optional<SpringActorFrame> publication_spring_frame;
                bool publication_reaction=false;
                std::size_t publication_fallbacks=0;
                const bool reproject_publication=authored_publication && walk_support &&
                    std::ranges::any_of(*walk_support,[](const auto& chain) { return chain.reproject_springs_on_publication; });
                const auto advance_locomotion=[&](float speed,bool grounded,const SpringActorFrame& actor_frame,bool sprint_active) {
                    if (actor_frame_time.held)
                    {
                        // Don't inject root travel from frozen frames as a single
                        // spike into the spring solver when presentation resumes.
                        previous_story_frame=actor_frame;
                        return true;
                    }
                    const auto advance_cloth=[&](float dt,const SpringActorFrame& sampled){
                        if(deferred_cloth){pending_cloth_ticks.emplace_back(dt,sampled);return true;}
                        return !garment_cloth || garment_cloth->Advance(motion.WorldPose(),{sampled.origin,sampled.yaw_radians},dt,scene_wind);
                    };
                    if (!spring_enabled)
                        return motion.AdvanceLocomotion(actor_delta,speed,grounded,sprint_active,current_turn_step) && advance_cloth(actor_delta,actor_frame) && publish(motion.WorldPose());
                    auto prior=previous_story_frame.value_or(actor_frame);
                    if (std::hypot(prior.origin[0]-actor_frame.origin[0],prior.origin[1]-actor_frame.origin[1],
                        prior.origin[2]-actor_frame.origin[2])>3.F)
                    {
                        spring_pose.Reset();
                        spring_clock.Reset();
                        prior=actor_frame;
                    }
                    previous_story_frame=actor_frame;
                    const auto turn=std::remainder(actor_frame.yaw_radians-prior.yaw_radians,
                        2.F*std::numbers::pi_v<float>);
                    return spring_clock.AdvanceInterpolated(actor_delta,[&](float tick,float fraction) {
                        SpringActorFrame sampled=prior;
                        for (std::size_t axis=0;axis<3;++axis)
                            sampled.origin[axis]=std::lerp(prior.origin[axis],actor_frame.origin[axis],fraction);
                        sampled.yaw_radians+=fraction*turn;
                        if (!motion.AdvanceLocomotion(tick,speed,grounded,sprint_active,current_turn_step) || !advance_cloth(tick,sampled)) return false;
                        if (reproject_publication)
                        {
                            before_publication_spring=spring_pose;
                            publication_animation.assign(motion.WorldPose().begin(),motion.WorldPose().end());
                            publication_spring_frame=sampled;
                        }
                        if (!simulate_spring(motion.WorldPose(),sampled)) return false;
                        if (reproject_publication)
                        {
                            publication_fallbacks=spring_pose.ResetLinksLastStep();
                            publication_reaction=!std::ranges::equal(spring_pose.Pose(),publication_animation);
                        }
                        return true;
                    }) && publish(project->character->bind_world);
                };
                renderer->AdvanceDoorUseFeedback(delta);
                if (player_actor)
                {
                    const auto measured = primary_input->motion;
                    const auto speed = std::hypot(measured.world_x,measured.world_z);
                    const auto desired_yaw=speed>.08F ?
                        std::optional{CharacterFacingYaw(negative_z_actor,measured.world_x,measured.world_z)}:std::nullopt;
                    if(const auto drive=primary_input->turn_drive;drive)
                    {
                        actor_yaw=CharacterFacingYaw(negative_z_actor,std::sin(drive->heading_yaw),std::cos(drive->heading_yaw));
                        if(sole_probe)
                            std::cout<<std::setprecision(9)<<"StreetTurnDrive,"<<preview_frames<<','<<drive->heading_yaw<<','
                                <<drive->target_yaw<<','<<drive->drive_scale<<','<<drive->pivoting<<'\n';
                    }
                    else if(turn_rate)
                    {
                        if(!actor_frame_time.held)
                            physics_ok=heading_turn.Step(desired_yaw,actor_delta,*turn_rate)&&physics_ok;
                        actor_yaw=heading_turn.Yaw();
                        if(sole_probe)
                            std::cout<<std::setprecision(9)<<"StreetHeadingTurn,"<<preview_frames<<','<<actor_yaw<<','
                                <<heading_turn.Target()<<','<<heading_turn.Turning()<<'\n';
                    }
                    else if(desired_yaw) actor_yaw=*desired_yaw;
                    auto position = primary_input->feet;
                    for (std::size_t i = 0; i < 3; ++i) position[i] += project->character_position[i];
                    renderer->PlaceCharacter(position,actor_yaw);
                    if (locomotion)
                    {
                        physics_ok = advance_locomotion(speed,measured.grounded,{position,actor_yaw},primary_input->sprint_applied) && physics_ok;
                        // Worker has touched only the NPC's own simulation.
                        // Join on main before any shared renderer readback or submit.
                        finish_parallel_additional();
                        if(garment_cloth && !deferred_cloth && (secondary_probe || preview_probe))
                        {
                            const auto& r=garment_cloth->LastStep();
                            std::cout<<"StreetJoltCloth,"<<preview_frames<<','<<garment_cloth->Steps()<<','<<authored_publication<<','<<r.pin_error<<','<<r.max_displacement<<','<<r.max_edge_strain<<','<<r.min_capsule_clearance<<','<<garment_cloth->MappedStrain()<<','<<r.retries<<','<<r.iterations_used<<'\n';
                        }
                        bool deferred_expression=false;
                        if (motion_facial)
                        {
                            if (authored_publication)
                            {
                                facial_motion_display=motion.BlendWeights();
                                facial_display=SampleMotionFacialPresentation(*facial,facial_sample_seconds,facial_motion_display);
                                // Simulated garment + authored support pose has a
                                // guaranteed later geometry submission this frame.
                                // Avoid resolving new cloth against the previous pose
                                // just to immediately resolve the final pose again.
                                deferred_expression=garment_cloth && walk_support && publish_pose && !plain_presentation;
                                if(!deferred_expression)
                                    physics_ok=renderer->SetCharacterExpressionMix(facial_display) && physics_ok;
                            }
                            if (smoke_test || preview_probe)
                            {
                                std::cout << std::setprecision(9) << "StreetFaceMotion," << preview_frames << ',' << authored_publication;
                                for (const auto weight:facial_motion_display) std::cout << ',' << weight;
                                std::cout << '\n';
                                std::cout << std::setprecision(9) << "StreetExpression," << preview_frames << ',' << authored_publication;
                                for (const auto& sample:facial_display) std::cout << ',' << sample.id << ',' << sample.weight;
                                std::cout << '\n';
                            }
                        }
                        smoke_pose_publications+=smoke_test && publish_pose;
                        if (walk_support && !displayed_base_pose.empty())
                        {
                            if (!actor_frame_time.held)
                            {
                                const auto previous=previous_support_actor.value_or(SpringActorFrame{position,actor_yaw});
                                const bool discontinuity=std::exchange(support_reset_pending,false) || std::hypot(position[0]-previous.origin[0],
                                    position[1]-previous.origin[1],position[2]-previous.origin[2])>.35F ||
                                    std::abs(std::remainder(actor_yaw-previous.yaw_radians,
                                        2.F*std::numbers::pi_v<float>))>1.F;
                                const float travel=std::hypot(position[0]-previous.origin[0],position[2]-previous.origin[2]);
                                if (authored_publication || discontinuity) support_unexposed_travel=0.F;
                                else support_unexposed_travel=std::min(.18F,support_unexposed_travel+travel);
                                const auto exposed=displayed_walk_sample.value_or(CharacterWalkPoseSample{});
                                const auto sample=held_support ? motion.WalkPoseSample().value_or(CharacterWalkPoseSample{}) : exposed;
                                const bool eligible=!turn_step_active && measured.grounded && !primary_input->sprint_applied &&
                                    motion.State()==CharacterMotionState::Moving &&
                                    sample.state==CharacterMotionState::Moving && sample.weight>=.95F &&
                                    exposed.state==CharacterMotionState::Moving && exposed.weight>=.95F;
                                const auto reference=held_support ? motion.WorldPose() : std::span<const CharacterMatrix>{};
                                const float rebase=std::min(.18F,support_unexposed_travel+.015F);
                                const auto timing=held_support ?
                                    std::optional{HeldSupportTiming{actor_delta,authored_publication}} : std::nullopt;
#ifdef FATE_NATIVE_EDITOR
                                if(reviewed_sole)
                                {
                                    reviewed_frame.support_evaluated=true;
                                    reviewed_frame.discontinuity=discontinuity;
                                    reviewed_frame.eligible=eligible;
                                }
#endif
                                corrected_display_pose.assign(displayed_base_pose.begin(),displayed_base_pose.end());
                                const auto apply_support=[&](std::size_t side) {
                                    std::function<bool(std::span<const CharacterMatrix>)> accepts_pose;
                                    std::optional<NativeCharacterSpringPose> alternative;
                                    bool reprojected=false, alternative_reaction=false;
                                    if (spring_enabled)
                                    {
                                        const auto baseline=spring_pose.MaxContactPenetration(corrected_display_pose);
                                        if (!baseline) { physics_ok=false; return false; }
                                        // Never add visible contact residual to the current authored
                                        // spring pose. Existing authored residual is still measured
                                        // and separately rejected by the composition acceptance.
                                        const auto limit=std::max(.0005F,*baseline+1e-6F);
                                        accepts_pose=[&,limit](std::span<const CharacterMatrix> candidate) {
                                            alternative.reset();
                                            const auto residual=spring_pose.MaxContactPenetration(candidate);
                                            if (!residual) return false;
                                            if (*residual<=limit) return true;
                                            if (!(*walk_support)[side].reproject_springs_on_publication ||
                                                !before_publication_spring || !publication_spring_frame ||
                                                publication_animation.size()!=candidate.size()) return false;
                                            // The protected skirt branches are attached to the thighs.
                                            // Restore their animated local rest frames under the corrected parents.
                                            std::vector<CharacterMatrix> corrected_animation(candidate.begin(),candidate.end());
                                            if (!spring_pose.RebaseAnimatedBranches(corrected_animation,publication_animation)) return false;
                                            auto trial=*before_publication_spring;
                                            if (!trial.Advance60(corrected_animation,*publication_spring_frame,scene_wind) ||
                                                trial.ResetLinksLastStep()!=0) return false;
                                            const auto composed_residual=trial.MaxContactPenetration(trial.Pose());
                                            if (!composed_residual || *composed_residual>limit) return false;
                                            alternative_reaction=!std::ranges::equal(trial.Pose(),corrected_animation);
                                            alternative=std::move(trial);
                                            return true;
                                        };
                                    }
                                    const bool applied=support_skin[side].Apply(corrected_display_pose,position,actor_yaw,
                                        sample.phase,eligible,discontinuity,reference,rebase,timing,accepts_pose,nullptr,exposed.phase);
                                    if (applied && alternative)
                                    {
                                        // Keep all corrected non-spring bones, and publish only the
                                        // replacement spring matrices in the immutable authored base.
                                        if (!alternative->CopyBranches(corrected_display_pose,alternative->Pose()) ||
                                            !alternative->CopyBranches(displayed_base_pose,alternative->Pose()))
                                            { physics_ok=false; return false; }
                                        if (smoke_test || secondary_probe)
                                        {
                                            smoke_spring_fallbacks-=publication_fallbacks;
                                            smoke_spring_reactions-=publication_reaction;
                                            publication_fallbacks=alternative->ResetLinksLastStep();
                                            publication_reaction=alternative_reaction;
                                            smoke_spring_fallbacks+=publication_fallbacks;
                                            smoke_spring_reactions+=publication_reaction;
                                        }
                                        spring_pose=std::move(*alternative);
                                        reprojected=true;
                                    }
                                    if (sole_probe && reprojected)
                                        std::cout << "SpringSupportReproject," << preview_frames << ',' << side << '\n';
                                    return applied;
                                };
                                const bool left=apply_support(0);
                                const bool right=apply_support(1);
#ifdef FATE_NATIVE_EDITOR
                                if(reviewed_sole)reviewed_frame.applied={left,right};
#endif
                                std::span<const CharacterMatrix> presented=corrected_display_pose;
                                const bool ordinary_move= !discontinuity && measured.grounded && !primary_input->sprint_applied &&
                                    motion.State()==CharacterMotionState::Moving &&
                                    speed>=.95F*project->player_move_speed_mps && speed<=1.05F*project->player_move_speed_mps;
                                if (authored_publication || discontinuity) ordinary_hem_exposure=ordinary_move;
                                bool swing_active=false;
                                if (swing_style)
                                {
                                    art_display_pose=corrected_display_pose;
                                    // Keep the canonical authored art state advancing
                                    // during the plain F10 comparison; the plain draw
                                    // never consumes it. Returning while held must
                                    // restore the same authored exposure.
                                    const bool moving=motion.State()==CharacterMotionState::Moving&&
                                        speed>=.95F*project->player_move_speed_mps&&speed<=1.1F*project->player_move_speed_mps;
                                    const bool ordinary=!turn_step_active&&!discontinuity&&measured.grounded&&!primary_input->sprint_applied&&
                                        (moving||(!authored_publication&&swing_was_submitted));
                                    for (std::size_t side=0;side<2;++side)
                                    {
                                        const auto& window=(*walk_support)[side].window;
                                        const bool protected_stance=(side==0?left:right)||support_skin[side].InRelease()||
                                            (sample.phase>=window.begin-window.fade && sample.phase<=window.end+window.fade);
                                        std::function<bool(std::span<const CharacterMatrix>)> accepts;
                                        if (spring_enabled)
                                        {
                                            const auto baseline=spring_pose.MaxContactPenetration(art_display_pose);
                                            if (!baseline) physics_ok=false;
                                            const auto limit=baseline ? std::max(.0005F,*baseline+1e-6F) : 0.F;
                                            accepts=[&,limit](std::span<const CharacterMatrix> p) {
                                                const auto residual=spring_pose.MaxContactPenetration(p);
                                                return residual&&*residual<=limit;
                                            };
                                        }
                                        physics_ok=swing_arc[side].Apply(art_display_pose,ordinary&&!protected_stance,
                                            authored_publication,accepts)&&physics_ok;
                                        swing_active|=std::abs(swing_arc[side].AppliedDegrees())>1e-5F;
                                        if (sole_probe) std::cout << "StreetSwingArc," << preview_frames << ',' << side << ','
                                            << swing_arc[side].AppliedDegrees() << ',' << swing_arc[side].Retreated() << ',' << protected_stance << '\n';
                                        if(sole_probe&&swing_style->backward_onset_degrees>0.F)
                                            std::cout<<"StreetSwingRear,"<<preview_frames<<','<<side<<','<<swing_arc[side].RawFlexDegrees()<<','
                                                <<swing_arc[side].AppliedDegrees()<<','<<protected_stance<<','<<authored_publication<<'\n';
                                    }
                                    presented=art_display_pose;
                                }
                                bool art_scale_active=false;
                                if(art_scale_enabled)
                                {
                                    auto result=ArtPoseScaleResult::Unchanged;
                                    std::string_view reason="unchanged";
                                    std::string_view first_rejection;
                                    if(ordinary_hem_exposure&&!discontinuity&&displayed_walk_sample&&
                                        displayed_walk_sample->state==CharacterMotionState::Moving)
                                    {
                                        scaled_display_pose.assign(presented.begin(),presented.end());
                                        const auto hard_guard=[&](std::span<const CharacterMatrix> candidate){
                                                if(spring_enabled)
                                                {
                                                    const auto before=spring_pose.MaxContactPenetration(presented);
                                                    const auto after=spring_pose.MaxContactPenetration(candidate);
                                                    if(!before||!after||*after>std::max(.0005F,*before+1e-6F))
                                                    {reason="spring-contact";if(first_rejection.empty())first_rejection=reason;return false;}
                                                }
                                                const bool accepted=renderer->AcceptCharacterArtPoseScale(presented,candidate,art_scale_roots,&reason,
                                                    deferred_cloth?std::span<const NativeCharacterCloth::Vec>(canonical_cloth_exposure):std::span<const NativeCharacterCloth::Vec>{});
                                                if(!accepted&&first_rejection.empty())first_rejection=reason;
                                                return accepted;
                                            };
                                        result=art_scale_guarded?
                                            art_scale_guard.Apply(art_pose_scale,scaled_display_pose,displayed_walk_sample->phase,
                                                displayed_walk_sample->weight,authored_publication,hard_guard):
                                            art_pose_scale.Apply(scaled_display_pose,displayed_walk_sample->phase,
                                                displayed_walk_sample->weight,hard_guard);
                                        if(sole_probe&&art_scale_guarded&&result==ArtPoseScaleResult::Applied&&art_scale_guard.Last().factor<1.F)
                                            std::cout<<"StreetArtPoseRetreat,"<<preview_frames<<','<<art_scale_guard.Last().factor<<','
                                                <<art_scale_guard.Last().attempts<<','<<(first_rejection.empty()?"recovery":first_rejection)<<'\n';
                                        if(result==ArtPoseScaleResult::Invalid)physics_ok=false;
                                        art_scale_active=result==ArtPoseScaleResult::Applied;
                                        if(art_scale_active)presented=scaled_display_pose;
                                    }
                                    else if(art_scale_guarded)art_scale_guard.Reset();
                                    if(sole_probe)std::cout<<"StreetArtPoseScale,"<<preview_frames<<','<<static_cast<unsigned>(result)
                                        <<','<<authored_publication<<','<<plain_presentation<<'\n';
                                    if(sole_probe&&result==ArtPoseScaleResult::ConstraintRejected)
                                        std::cout<<"StreetArtPoseReject,"<<preview_frames<<','<<reason<<'\n';
                                }
                                bool stop_swing_active=false;
                                if(stop_swing_enabled)
                                {
                                    stop_swing_pose.assign(presented.begin(),presented.end());
                                    const auto state=motion.State();
                                    const auto result=stop_swing.AdvanceAndApply(stop_swing_pose,actor_delta,
                                        state==CharacterMotionState::Moving,state==CharacterMotionState::Idle,
                                        !turn_step_active&&!discontinuity&&measured.grounded&&!primary_input->sprint_applied,
                                        authored_publication,[&](std::span<const CharacterMatrix> candidate) {
                                            if(!spring_enabled)return true;
                                            const auto before=spring_pose.MaxContactPenetration(presented);
                                            const auto after=spring_pose.MaxContactPenetration(candidate);
                                            return before&&after&&*after<=std::max(.0005F,*before+1e-6F);
                                        });
                                    if(result==NativeStopSwingClearance::Result::Invalid)physics_ok=false;
                                    stop_swing_active=result==NativeStopSwingClearance::Result::Applied;
                                    if(stop_swing_active)presented=stop_swing_pose;
                                    if(sole_probe)
                                        std::cout<<"StreetStopSwing,"<<preview_frames<<','<<static_cast<unsigned>(result)<<','
                                            <<stop_swing.Side()<<','<<stop_swing.Weight()<<','<<stop_swing.EffectiveAmplitude()<<'\n';
                                    if(sole_probe&&result==NativeStopSwingClearance::Result::ConstraintRejected)
                                        std::cout<<"StreetStopSwingReject,"<<preview_frames<<'\n';
                                }
                                if(deferred_cloth)
                                {
                                    // Log actual differences in body-driving
                                    // matrices instead of assuming support or
                                    // swing geometry is unchanged.
                                    const auto animated=motion.WorldPose();
                                    const auto& g=project->character->garment_contacts[garment_cloth->GarmentIndex()];
                                    float max_translation=0.F,max_basis=0.F;
                                    for(auto pair:g.thighs)for(auto node:pair)
                                    {
                                        const auto& a=animated[node];const auto& b=presented[node];
                                        max_translation=std::max(max_translation,std::hypot(a[12]-b[12],a[13]-b[13],a[14]-b[14]));
                                        for(unsigned i=0;i<12;++i)max_basis=std::max(max_basis,std::abs(a[i]-b[i]));
                                    }
                                    if(secondary_probe)std::cout<<"StreetClothCollisionPose,"<<preview_frames<<','<<pending_cloth_ticks.size()<<','<<max_translation<<','<<max_basis<<'\n';
                                    const bool cloth_ok=advance_pending_cloth(presented);
                                    physics_ok=cloth_ok&&physics_ok;
                                    // A partially failed batch cannot become an exposure.
                                    // In both presentation modes the canonical cloth clock
                                    // publishes only on authored exposure, not on a visual
                                    // toggle. A held restore reuses the exact cached exposure.
                                    if(cloth_ok&&(authored_publication||(canonical_cloth_exposure.empty()&&refresh)))
                                        canonical_cloth_exposure=garment_cloth->DisplayMesh();
                                    if(cloth_ok&&!plain_presentation&&(authored_publication||refresh))
                                        physics_ok=!canonical_cloth_exposure.empty()&&renderer->SetCharacterGarmentSimulation(
                                            garment_cloth->GarmentIndex(),canonical_cloth_exposure)&&physics_ok;
                                }
                                if (!plain_presentation && (publish_pose || left || right || support_was_submitted || swing_active || swing_was_submitted ||
                                    art_scale_active || art_scale_was_submitted || stop_swing_active || stop_swing_was_submitted))
                                {
                                    // Support-only changes may adjust an already exposed
                                    // pose. Preserve the garment correction from that
                                    // exposure when it still clears the current skin.
                                    const bool preserve=!authored_publication && !refresh && !discontinuity;
                                    const bool hem=hem_configured && ordinary_hem_exposure;
                                    physics_ok=(deferred_expression ?
                                        renderer->SetCharacterPoseExpression(presented,facial_display,preserve,hem):
                                        renderer->SetCharacterPose(presented,preserve,hem)) && physics_ok;
                                    deferred_expression=false;
                                    if (sole_probe) published_probe_pose.assign(presented.begin(),presented.end());
                                }
                                stop_swing_was_submitted=stop_swing_active;
                                art_scale_was_submitted=art_scale_active;
                                swing_was_submitted=swing_active;
                                support_was_submitted=left || right;
                                previous_support_actor=SpringActorFrame{position,actor_yaw};
                                if (sole_probe)
                                    for (std::size_t side=0;side<support_skin.size();++side)
                                    {
                                        const auto& trace=support_skin[side].LastSolve();
                                        std::cout << "SupportSolve," << preview_frames << ',' << side << ','
                                            << trace.bridge_requested << ',' << trace.bridge_solved << ','
                                            << trace.retreat_steps << ',' << trace.collision_rejected << ','
                                            << trace.swivel_degrees << '\n';
                                    }
                                if (sole_probe)
                                    std::cout << std::setprecision(9) << "Support," << preview_frames << ','
                                              << sample.phase << ',' << eligible << ',' << left << ',' << right << ','
                                              << support_skin[0].InRelease() << ',' << support_skin[1].InRelease() << '\n';
                            }
                            else
                            {
                                // Leave the last displayed pose intact during hitstop.
                                // Resume with a fresh anchor, never with a frozen world point.
                                for (auto& foot:support_skin) foot.Reset();
                                support_unexposed_travel=0.F;
                                previous_support_actor=SpringActorFrame{position,actor_yaw};
                            }
                        }
                        if(deferred_cloth)
                        {
                            // Initial held frame before any presentation is
                            // available. Do not discard time or duplicate ticks.
                            if(!pending_cloth_ticks.empty())physics_ok=advance_pending_cloth(motion.WorldPose())&&physics_ok;
                            if(secondary_probe||preview_probe)
                            {
                                const auto& r=garment_cloth->LastStep();
                                std::cout<<"StreetJoltCloth,"<<preview_frames<<','<<garment_cloth->Steps()<<','<<authored_publication<<','<<r.pin_error<<','<<r.max_displacement<<','<<r.max_edge_strain<<','<<r.min_capsule_clearance<<','<<garment_cloth->MappedStrain()<<','<<r.retries<<','<<r.iterations_used<<'\n';
                            }
                        }
                        // A promised combined publication must actually happen.
                        if(deferred_expression)physics_ok=false;
                        if (sole_probe)
                        {
                            if (gait_phase_probe && displayed_walk_sample)
                                std::cout << std::setprecision(9) << "Gait," << preview_frames << ','
                                          << displayed_walk_sample->phase << ',' << displayed_walk_sample->weight << ','
                                          << (displayed_walk_sample->state==CharacterMotionState::Moving) << '\n';
                            if (published_probe_pose.empty()) published_probe_pose=project->character->bind_world;
                            if(compare_probe&&deferred_cloth&&project->character->garment_contacts.size()==1&&
                                project->character->garment_contacts.front().under_layer)
                            {
                                const auto& layers=renderer->CharacterGarmentLayerResults();
                                const bool has=layers.size()==1&&layers.front().has_value();
                                const bool accepted=has&&layers.front()->accepted;
                                const bool isolated=plain_presentation?!has:accepted;
                                std::cout<<"StreetPlainLayerIsolation,"<<preview_frames<<','<<plain_presentation<<','<<has<<','<<accepted<<','<<isolated<<'\n';
                                physics_ok=isolated&&physics_ok;
                            }
                            if(original_gait_probe && !secondary_probe)
                                for(const auto& result:renderer->CharacterGarmentContactResults())
                                    std::cout<<"StreetGarmentContact,"<<preview_frames<<','<<result.initial_pairs<<','
                                        <<result.remaining_pairs<<','<<result.moved_vertices<<','<<result.max_displacement<<','
                                        <<result.iterations<<'\n';
                            if (secondary_probe)
                            {
                                // Record the exact matrices consumed by SetCharacterPose, after the
                                // optional leg-support correction. Never sample unsent 60 Hz pose
                                // matrices as if they were displayed hair or cloth.
                                for(const auto& layer:renderer->CharacterGarmentLayerResults())if(layer)
                                {
                                    std::cout<<"StreetGarmentLayer,"<<preview_frames<<','<<layer->vertices<<','<<layer->moved<<','<<layer->missing
                                        <<','<<layer->upper_pairs_before<<','<<layer->upper_pairs_after<<','<<layer->body_pairs_before
                                        <<','<<layer->body_pairs_after<<','<<layer->max_inward<<','<<layer->max_edge_strain_before<<','<<layer->max_edge_strain_after<<','<<layer->flipped<<','<<layer->area_outside<<','<<layer->smoothing_limited<<','<<layer->body_repair_initial<<','<<layer->body_repair_remaining<<','<<layer->accepted<<'\n';
                                    if(layer->outer_moved)
                                        std::cout<<"StreetGarmentOuter,"<<preview_frames<<','<<layer->outer_moved<<','<<layer->max_outward<<','<<layer->outer_body_before<<','<<layer->outer_body_after<<','<<layer->outer_edge_after<<','<<layer->outer_flipped<<','<<layer->outer_area_outside<<','<<layer->accepted<<'\n';
                                    if(!layer->accepted)physics_ok=false;
                                }
                                for (const auto& result:renderer->CharacterGarmentContactResults())
                                    std::cout << "StreetGarmentContact," << preview_frames << ',' << result.initial_pairs << ','
                                        << result.remaining_pairs << ',' << result.moved_vertices << ',' << result.max_displacement << ','
                                        << result.iterations << '\n';
                                if(hand_probe){
                                    const auto audit=renderer->MeasureCharacterGarmentLimbContacts(hand_probe_roots);
                                    if(!audit||audit->empty())hand_probe_ok=false;
                                    else{
                                        ++hand_probe_frames;
                                        for(const auto& c:*audit){
                                            hand_probe_peak=std::max(hand_probe_peak,c.pairs);
                                            std::cout<<"StreetHandGarmentContact,"<<preview_frames<<','<<c.contact<<','<<c.triangles<<','<<c.pairs<<'\n';
                                        }
                                    }
                                }
                                if (hem_configured)
                                    for (const auto& hem:renderer->CharacterGarmentHemResults())
                                        std::cout << "StreetGarmentHem," << preview_frames << ',' << hem.moved_vertices << ','
                                            << hem.fallback << ',' << hem.max_art_displacement << ',' << hem.accepted_fraction << '\n';
                                if(hem_settling_probe)
                                {
                                    const auto hem_points=renderer->MeasureCharacterGarmentHem(0);
                                    if(!hem_points)physics_ok=false;
                                    else for(const auto& point:*hem_points)
                                    {
                                        std::cout<<std::setprecision(9)<<"StreetHemPoint,"<<preview_frames<<','<<point.vertex;
                                        for(auto v:point.waist_relative)std::cout<<','<<v;
                                        std::cout<<'\n';
                                    }
                                }
                                std::cout << "StreetSecondary," << preview_frames << ',' << authored_publication
                                    << ',' << spring_pose.LinkCount() << ',' << smoke_spring_ticks << ','
                                    << smoke_spring_reactions << ',' << smoke_spring_fallbacks << '\n';
                                for (std::size_t node=0;node<published_probe_pose.size();++node)
                                {
                                    std::cout << std::setprecision(9) << "StreetSecondaryNode," << preview_frames << ',' << node;
                                    for (const auto component:published_probe_pose[node]) std::cout << ',' << component;
                                    std::cout << '\n';
                                }
                            }
                            CharacterMatrix model{};
                            bx::mtxSRT(model.data(),1,1,1,0,actor_yaw,0,position[0],position[1],position[2]);
                            std::array<std::array<float,3>,4> points{};
                            if (sole_trace.Sample(*project->character,published_probe_pose,model,points))
                            {
                                // CSV: confirmed displayed pose plus actual Jolt root and walking state.
                                std::cout << std::setprecision(9) << "Sole," << preview_frames << ',' << publish_pose
                                          << ',' << measured.grounded << ',' << speed << ',' << actor_yaw;
                                for (const auto v:position) std::cout << ',' << v;
                                for (const auto& p:points) for (const auto v:p) std::cout << ',' << v;
                                std::cout << '\n';
                            }
                            else physics_ok=false;
                        }
                        if (sprint_pose_probe)
                        {
                            const bool control_ok=sprint_walk_control.AdvanceLocomotion(delta,speed,measured.grounded);
                            physics_ok=control_ok && physics_ok;
                            if (physics_ok && publish_pose && motion.State()==CharacterMotionState::Sprinting)
                            {
                                ++sprint_pose_publications;
                                if (!sprint_pose_pixels)
                                {
                                    // Same accepted burst, camera, geometry and frame. Only replace
                                    // the actor pose; remove both frames' procedural smear.
                                    renderer->SetAnimeEnabled(true);
                                    renderer->SetMotionSmear(std::nullopt);
                                    const auto authored=take_sprint_pixels();
                                    const bool control_drawn=renderer->SetCharacterPose(sprint_walk_control.WorldPose());
                                    const auto legacy=control_drawn ? take_sprint_pixels() : std::vector<SprintPixel>{};
                                    const bool restored_pose=renderer->SetCharacterPose(motion.WorldPose());
                                    const auto restored=restored_pose ? take_sprint_pixels() : std::vector<SprintPixel>{};
                                    renderer->SetAnimeEnabled(anime_active);
                                    physics_ok=restored_pose && control_drawn && physics_ok;
                                    if (!authored.empty() && legacy.size()==authored.size() && restored==authored)
                                        for (std::size_t i=0;i<authored.size();++i)
                                            sprint_pose_pixels+=authored[i][0]!=legacy[i][0] ||
                                                authored[i][1]!=legacy[i][1] || authored[i][2]!=legacy[i][2];
                                }
                            }
                        }

                        if (sprint_ribbon && !plain_presentation)
                        {
                            if (physics_ok)
                            {
                                CharacterMatrix model;
                                bx::mtxSRT(model.data(),1,1,1,0,actor_yaw,0,position[0],position[1],position[2]);
                                const auto posed=spring_enabled && !spring_pose.Pose().empty() ?
                                    spring_pose.Pose() : motion.WorldPose();
                                const auto opened=player_ribbon.Advance(sprint_ribbon_time,primary_input->sprint_sequence,
                                    publish_pose,posed,model);
                                const auto strip=player_ribbon.Visible(sprint_ribbon_time);
                                physics_ok=renderer->SetSprintRibbon(strip) && physics_ok;
                                if (smoke_test)
                                {
                                    ribbon_cues+=opened;
                                    ribbon_strip_frames+=!strip.empty();
                                }
                                if (ribbon_probe)
                                {
                                    ribbon_expired+=strip.empty() && ribbon_strip_frames>0;
                                    if (!strip.empty() && !ribbon_pixels && ribbon_pixel_attempts<12)
                                    {
                                        ++ribbon_pixel_attempts;
                                        const bool anime=renderer->SetAnimeEnabled(true);
                                        const auto on=anime ? take_sprint_pixels() : std::vector<SprintPixel>{};
                                        renderer->SetSprintRibbon({});
                                        const auto off=anime ? take_sprint_pixels() : std::vector<SprintPixel>{};
                                        physics_ok=renderer->SetSprintRibbon(strip) && physics_ok;
                                        const auto repeat=anime ? take_sprint_pixels() : std::vector<SprintPixel>{};
                                        renderer->SetAnimeEnabled(anime_active);
                                        if (!on.empty() && on.size()==off.size() && repeat==on)
                                            for (std::size_t i=0;i<on.size();++i)
                                                ribbon_pixels+=on[i][0]!=off[i][0] ||
                                                    on[i][1]!=off[i][1] || on[i][2]!=off[i][2];
                                    }
                                }
                            }
                            else player_ribbon.Reset(primary_input->sprint_sequence);
                            sprint_ribbon_time+=delta;
                        }

                        if (sprint_smear)
                        {
                            const auto sequence=primary_input->sprint_sequence;
                            if (sequence!=seen_sprint)
                            {
                                const bool armed=!plain_presentation && player_smear.BeginAction(sprint_smear_time,sprint_smear->action);
                                sprint_cues+=sprint_probe && armed;
                                seen_sprint=sequence;
                            }
                            if (physics_ok && publish_pose)
                            {
                                CharacterMatrix model;
                                bx::mtxSRT(model.data(),1,1,1,0,actor_yaw,0,position[0],position[1],position[2]);
                                const auto posed=spring_enabled && !spring_pose.Pose().empty() ?
                                    spring_pose.Pose() : motion.WorldPose();
                                player_smear.Publish(sprint_smear_time,posed,model);
                            }
                            const auto visible=physics_ok ? player_smear.Visible(sprint_smear_time) : std::nullopt;
                            constexpr float smear_half_width=0.035F;
                            const bool accepted=renderer->SetMotionSmear(visible,smear_half_width);
                            if (sprint_probe)
                            {
                                sprint_drawable+=visible.has_value() && accepted;
                                sprint_held+=visible.has_value() && accepted && !publish_pose;
                                sprint_expired+=sprint_drawable>0 && !visible;
                                // Isolate the visual effect: pose, camera, room and lighting never
                                // advance between the enabled, disabled and repeated renders.
                                if (visible && accepted && (camera_probe || !sprint_pixels) && sprint_pixel_attempts<(camera_probe ? 32U : 6U))
                                {
                                    ++sprint_pixel_attempts;
                                    // The shared smoke room starts in neutral mode for its
                                    // unrelated floor/door probes. This RGB A/B is an NPR check.
                                    renderer->SetAnimeEnabled(true);
                                    const auto on=take_sprint_pixels();
                                    renderer->SetMotionSmear(std::nullopt);
                                    const auto off=take_sprint_pixels();
                                    renderer->SetMotionSmear(visible,smear_half_width);
                                    const auto restored=take_sprint_pixels();
                                    renderer->SetAnimeEnabled(anime_active);
                                    unsigned changed=0;
                                    if (!on.empty() && off.size()==on.size() && restored==on)
                                        for (std::size_t i=0;i<on.size();++i)
                                            changed+=on[i][0]!=off[i][0] || on[i][1]!=off[i][1] || on[i][2]!=off[i][2];
                                    sprint_pixels+=changed;
                                    if (camera_probe)
                                    {
                                        const auto& [a,b]=*visible;
                                        const auto& eye=placed_camera.eye;
                                        const auto cross=bx::cross(bx::Vec3{b[0]-a[0],b[1]-a[1],b[2]-a[2]},
                                            bx::Vec3{eye[0]-a[0],eye[1]-a[1],eye[2]-a[2]});
                                        // Same three vertices and width as the depth-tested smear shader.
                                        // A lens crop is certified only if all project below the frame.
                                        if (placed_camera.follow && bx::dot(cross,cross)>=1.e-9F)
                                        {
                                            const auto side=bx::mul(bx::normalize(cross),smear_half_width);
                                            const auto lo=renderer->ProjectViewport(sprint_width,sprint_height,
                                                {a[0]-side.x,a[1]-side.y,a[2]-side.z});
                                            const auto hi=renderer->ProjectViewport(sprint_width,sprint_height,
                                                {a[0]+side.x,a[1]+side.y,a[2]+side.z});
                                            const auto tip=renderer->ProjectViewport(sprint_width,sprint_height,b);
                                            const auto min_y=lo && hi && tip ?
                                                std::min({(*lo)[1],(*hi)[1],(*tip)[1]}) : -1.F;
                                            const bool repeated=!on.empty() && off.size()==on.size() && restored==on;
                                            sprint_crop_verified+=min_y>1.F && repeated && !changed;
                                            std::cout << "StreetSmearCrop," << sprint_pixel_attempts << ',' << min_y
                                                << ',' << changed << ',' << repeated << '\n';
                                            // A partly in-frame face-lens effect may be completely
                                            // behind actual scene depth. Prove this with an isolated
                                            // same-frame counterfactual, never on a live game frame.
                                            // Require positive depth-off pixels and exact restoration;
                                            // a missing or non-repeatable renderer result is still a failure.
                                            if (face_optics && headless_smoke && !changed && repeated && min_y<=1.F)
                                            {
                                                renderer->SetAnimeEnabled(true);
                                                renderer->SetMotionSmearProbeDepthDisabled(true);
                                                const auto unoccluded=take_sprint_pixels();
                                                renderer->SetMotionSmearProbeDepthDisabled(false);
                                                const auto depth_restored=take_sprint_pixels();
                                                renderer->SetAnimeEnabled(anime_active);
                                                unsigned exposed=0;
                                                const bool restored_exact=depth_restored==on && unoccluded.size()==off.size();
                                                if (restored_exact)
                                                    for (std::size_t i=0;i<off.size();++i)
                                                        exposed+=unoccluded[i][0]!=off[i][0] || unoccluded[i][1]!=off[i][1] ||
                                                            unoccluded[i][2]!=off[i][2];
                                                sprint_depth_verified+=restored_exact && exposed>0;
                                                std::cout << "StreetSmearDepth," << sprint_pixel_attempts << ',' << exposed
                                                    << ',' << restored_exact << '\n';
                                            }
                                        }
                                    }
                                }
                            }
                            sprint_smear_time+=delta;
                        }
                        ++observed_states[static_cast<std::size_t>(motion.State())];
                        if(adaptive_state&&requested_smoke)
                            std::cout<<"StreetAdaptiveState,"<<(preview_probe?preview_frames:smoke_frames)<<','
                                     <<static_cast<unsigned>(motion.State())<<'\n';
                        if (idle_air_probe)
                        {
                            std::cout << "StreetIdleAir," << preview_frames << ',' << static_cast<unsigned>(motion.State())
                                      << ',' << publish_pose << '\n';
                            if (const auto air=motion.AirPoseSample();air && project->character_locomotion->air_one_shot)
                                std::cout << "StreetAirPhase," << preview_frames << ',' << air->phase << ',' << air->weight
                                          << ',' << static_cast<unsigned>(air->state) << '\n';
                        }
                        const auto foot_y = primary_input->feet[1];
                        if (motion.State() == CharacterMotionState::Airborne && foot_y > (*project->player_spawn)[1] + 0.30F)
                            observed_player_jump = true;
                        if (observed_player_jump && measured.grounded &&
                            foot_y < (*project->player_spawn)[1] + 0.12F) observed_player_landing = true;
                        const auto weights = motion.BlendWeights();
                        observed_blend = observed_blend ||
                            std::ranges::count_if(weights,[](float weight){ return weight > 0.01F; }) >= 2;
                    }
                }
                if (scene_navigation)
                {
                    const auto feet=primary_input->feet;
                    const auto measured=primary_input->motion;
                    if (std::hypot(measured.world_x,measured.world_z) > 0.05F)
                        actor_yaw = CharacterFacingYaw(negative_z_actor,measured.world_x,measured.world_z);
                    renderer->PlaceCharacter(feet,actor_yaw);
                    if (locomotion)
                    {
                        const auto speed = std::hypot(measured.world_x,measured.world_z);
                        physics_ok = advance_locomotion(speed,measured.grounded,{feet,actor_yaw},false) && physics_ok;
                        if(adaptive_state&&requested_smoke)
                            std::cout<<"StreetAdaptiveState,"<<(preview_probe?preview_frames:smoke_frames)<<','
                                     <<static_cast<unsigned>(motion.State())<<'\n';
                        if(npc_cloth_probe)
                        {
                            const auto npc_tick=preview_probe ? preview_frames : smoke_frames;
                            std::cout<<std::setprecision(9)<<"SceneRoutePose,"<<npc_tick<<','<<authored_publication<<','<<speed<<','<<measured.grounded
                                <<','<<feet[0]<<','<<feet[1]<<','<<feet[2]<<','<<actor_yaw<<','<<static_cast<int>(motion.State())<<'\n';
                            if(garment_cloth)
                            {
                                const auto& r=garment_cloth->LastStep();
                                std::cout<<"SceneNavigatorCloth,"<<npc_tick<<','<<garment_cloth->Steps()<<','<<authored_publication
                                    <<','<<r.pin_error<<','<<r.max_displacement<<','<<r.max_edge_strain<<','<<r.min_capsule_clearance
                                    <<','<<garment_cloth->MappedStrain()<<','<<r.retries<<','<<r.iterations_used<<'\n';
                                for(const auto& c:renderer->CharacterGarmentContactResults())
                                    std::cout<<"SceneNavigatorGarmentContact,"<<npc_tick<<','<<c.initial_pairs<<','<<c.remaining_pairs
                                        <<','<<c.moved_vertices<<','<<c.max_displacement<<','<<c.iterations<<'\n';
                                for(const auto& h:renderer->CharacterGarmentHemResults())
                                    std::cout<<"SceneNavigatorGarmentHem,"<<npc_tick<<','<<h.moved_vertices<<'\n';
                            }
                        }
                        navigator_walk_animation = navigator_walk_animation || motion.State() == CharacterMotionState::Moving;
                        navigator_idle_animation = primary_input->arrived && motion.State() == CharacterMotionState::Idle;
                    }
                    if (smoke_test || npc_cloth_probe)
                    {
                        const auto traveled = std::hypot(feet[0]-previous_navigation_feet[0],feet[2]-previous_navigation_feet[2]);
                        navigation_travel_m += traveled;
                        navigation_largest_step = std::max(navigation_largest_step,traveled);
                        route_min_z = std::min(route_min_z,feet[2]);
                        route_max_z = std::max(route_max_z,feet[2]);
                        previous_navigation_feet = feet;
                    }
                }
                if (clip)
                {
                    if (clip_hitstop)
                    {
                        const auto next=clip_presentation_elapsed+actor_frame_time.animation_delta;
                        // Queue after this frame crosses the authored marker. Held time
                        // cannot cross it again and never feeds back into world time.
                        if (!plain_presentation && SmearClipMarkerCrossing(clip_presentation_elapsed,next,
                            clip->duration_seconds,clip_hitstop->phase_seconds))
                        {
                            actor_hitstop.Begin(clip_hitstop->duration_ticks);
                            ++clip_hitstop_cues;
                        }
                        clip_presentation_elapsed=next;
                        clip_hitstop_holds+=actor_frame_time.held;
                        clip_hitstop_publications+=publish_pose;
                    }
                    const auto evaluate_smear_cue=[&](double time) {
                        if (!clip_smear || plain_presentation) return;
                        if (last_smear_evaluation)
                            if (const auto cue=SmearClipMarkerCrossing(*last_smear_evaluation,time,
                                clip->duration_seconds,clip_smear->phase_seconds))
                            {
                                const auto armed=smear.BeginAction(*cue,clip_smear->action);
                                smoke_smear_cues+=smoke_test && armed;
                            }
                        last_smear_evaluation=time;
                    };
                    if (spring_enabled)
                    {
                        if (!actor_frame_time.held)
                            physics_ok=spring_clock.Advance(actor_delta,[&](float tick) {
                            const auto time=character_seconds;
                            character_seconds=std::fmod(time+tick,clip->duration_seconds);
                            evaluate_smear_cue(spring_clip_elapsed);
                            spring_clip_elapsed+=tick;
                            return motion.SampleLoop(time) && simulate_spring(motion.WorldPose());
                        }) && publish(project->character->bind_world) && physics_ok;
                    }
                    else
                    {
                        if (publish_pose)
                        {
                            evaluate_smear_cue(smear_elapsed);
                            physics_ok=motion.SampleLoop(character_seconds) && publish(motion.WorldPose()) && physics_ok;
                        }
                        character_seconds=std::fmod(character_seconds+actor_delta,clip->duration_seconds);
                    }
                    if (clip_smear)
                    {
                        if (physics_ok && publish_pose && last_smear_evaluation)
                        {
                            const auto presented=spring_enabled && !spring_pose.Pose().empty() ?
                                spring_pose.Pose() : motion.WorldPose();
                            smear.Publish(*last_smear_evaluation,presented,smear_actor);
                        }
                        const auto visual=physics_ok ? smear.Visible(std::max(smear_elapsed,
                            last_smear_evaluation.value_or(0.0))) : std::nullopt;
                        // An unavailable cosmetic pass cannot change the action or simulation.
                        const bool accepted=renderer->SetMotionSmear(visual);
                        smoke_smear_drawable+=smoke_test && visual && accepted;
                        smoke_smear_held+=smoke_test && visual && accepted && !publish_pose;
                        smear_elapsed+=actor_delta;
                    }
                }
                if (spring_enabled && !clip && !locomotion)
                    physics_ok=spring_clock.Advance(delta,[&](float) {
                        return simulate_spring(project->character->bind_world);
                    }) && publish(project->character->bind_world) && physics_ok;
                if (practice_probe && impact_amount>0.F)
                {
                    ++impact_frames;
                    if (impact_frames==1)
                    {
                        renderer->SetAnimeEnabled(true);
                        const auto affected=take_sprint_pixels();
                        renderer->SetCharacterImpact(0.F);
                        const auto ordinary=take_sprint_pixels();
                        renderer->SetCharacterImpact(impact_amount);
                        const auto repeated=take_sprint_pixels();
                        impact_restored=!affected.empty() && affected==repeated && ordinary.size()==affected.size();
                        if (impact_restored)
                        {
                            const auto chroma=[](const SprintPixel& pixel) {
                                return std::max({pixel[0],pixel[1],pixel[2]})-std::min({pixel[0],pixel[1],pixel[2]});
                            };
                            for (std::size_t i=0;i<ordinary.size();++i)
                                impact_pixels+=chroma(ordinary[i])>chroma(affected[i])+3;
                        }
                        renderer->SetAnimeEnabled(anime_active);
                    }
                }
                if (compare_surface && preview_frames==32)
                {
                    // Pure visual A/B/A. Read the very same submitted pose and camera.
                    const auto take=[&] { return take_pixels(*compare_surface,640,360); };
                    const auto anime=take();
                    renderer->SetPlainCharacterPresentation(true);
                    std::vector<CharacterGpu::CameraMorphEvaluation> disabled_morphs;
                    const auto plain=take_pixels(*compare_surface,640,360,&disabled_morphs);
                    renderer->SetPlainCharacterPresentation(false);
                    exact_compare_replay=!anime.empty() && plain.size()==anime.size() &&
                        disabled_morphs.empty() && anime==take();
                    if (exact_compare_replay)
                        for (std::size_t i=0;i<anime.size();++i) compare_changed+=anime[i]!=plain[i];
                }
                if (compare_surface && (preview_frames==44 || preview_frames==60 ||
                    preview_frames==94 || preview_frames==96 || preview_frames==105))
                {
                    const auto pixels=take_pixels(*compare_surface,640,360);
                    if (pixels.empty()) physics_ok=false;
                    else
                    {
                        const auto* bytes=reinterpret_cast<const unsigned char*>(pixels.data());
                        std::cout << "StreetPresentationPixels," << preview_frames << ','
                            << picosha2::hash256_hex_string(bytes,bytes+pixels.size()*sizeof(SprintPixel)) << '\n';
                    }
                }
                if (face_pixel_surface && preview_frames>=24 && preview_frames<120 &&
                    (preview_frames-24)%4==0)
                {
                    // Sample after this logical step has published its pose,
                    // accumulated input and collision-adjusted camera. No
                    // simulation tick runs between these three GPU reads.
                    const bool supported=renderer->SupportsCharacterFaceLayerPreview();
                    ++face_samples;
                    const auto sample=[&](bool on) {
                        renderer->SetCharacterFaceLayersEnabled(on);
                        return take_pixels(*face_pixel_surface,640,360);
                    };
                    unsigned changed=0;
                    bool exact=false;
                    if (supported)
                    {
                        const auto off=sample(false);
                        const auto on=sample(true);
                        const auto restored=sample(false);
                        renderer->SetCharacterFaceLayersEnabled(true);
                        exact=!off.empty() && off.size()==on.size() && off==restored;
                        if (exact)
                            for (std::size_t i=0;i<off.size();++i)
                                changed+=off[i][0]!=on[i][0] || off[i][1]!=on[i][1] || off[i][2]!=on[i][2];
                    }
                    face_replay_exact &= exact;
                    face_positive+=changed>0;
                    face_changes+=changed;
                    std::cout << "StreetFaceLayers," << preview_frames << ',' << changed << ',' << exact << '\n';
                }
                const auto npc_capture_tick=static_cast<unsigned>(preview_probe?preview_frames:smoke_frames);
                const bool capture_npc_frame=npc_pose_capture &&
                    std::ranges::find(npc_pose_capture_frames,npc_capture_tick)!=npc_pose_capture_frames.end();
                if (pose_capture_surface && (capture_npc_frame || (!npc_pose_capture &&
                    (pose_capture_all || (pose_capture_prefix ? (static_cast<unsigned>(preview_frames)>=pose_capture_start &&
                        static_cast<unsigned>(preview_frames)<pose_capture_start+pose_capture_prefix) :
                        std::ranges::find(pose_capture_frames,preview_frames)!=pose_capture_frames.end())))))
                {
                    const auto old_camera=renderer->CurrentCamera();
                    if(capture_npc_frame)
                    {
                        // Inspection-only observer. Never steer the routed actor
                        // or change its pose, cloth state, or previous game camera.
                        const auto feet=primary_input->feet;
                        CameraPlacement observer{{feet[0]+2.1F,feet[1]+1.35F,feet[2]+1.2F},
                            {feet[0],feet[1]+.82F,feet[2]},true};
                        renderer->SetCamera(observer);
                        renderer->SetAnimeEnabled(true);
                        renderer->SetOutlineEnabled(!fidelity||fidelity->outlines);
                    }
                    const auto pixels=take_pixels(*pose_capture_surface,pose_capture_width,pose_capture_height);
                    const auto repeat=take_pixels(*pose_capture_surface,pose_capture_width,pose_capture_height);
                    if(capture_npc_frame)
                    {
                        renderer->SetCamera(old_camera);
                        renderer->SetAnimeEnabled(anime_active);
                        renderer->SetOutlineEnabled(!smoke_test&&(!fidelity||fidelity->outlines));
                    }
                    const bool exact=!pixels.empty() && pixels==repeat;
                    pose_capture_exact &= exact;
                    if (exact)
                    {
                        const auto* bytes=reinterpret_cast<const unsigned char*>(pixels.data());
                        const auto size=pixels.size()*sizeof(SprintPixel);
                        pose_capture_stream.write(reinterpret_cast<const char*>(bytes),static_cast<std::streamsize>(size));
                        ++pose_capture_count;
                        std::cout << (capture_npc_frame?"SceneNpcPoseCapture,":"StreetPoseCapture,")
                            << (capture_npc_frame?npc_capture_tick:static_cast<unsigned>(preview_frames)) << ','
                            << picosha2::hash256_hex_string(bytes,bytes+size) << '\n';
                    }
                }
                if(stereo_capture && pose_capture_surface &&
                    std::ranges::find(pose_capture_frames,static_cast<unsigned>(preview_frames))!=pose_capture_frames.end())
                {
                    const auto original=renderer->CurrentCamera();
                    auto observer=original;
                    // Review the same logical moving actor from human eye
                    // height, without moving the player or advancing pose.
                    observer.eye[1]=original.target[1]+.90F;observer.target[1]+=.22F;
                    const auto eyes=BuildStereoInspectionEyes(observer);
                    if(!eyes){stereo_exact=false;physics_ok=false;}
                    else
                    {
                        std::array<std::vector<SprintPixel>,2> pair;
                        const bool owned_pair=renderer->HasAdditionalActor();
                        for(unsigned i=0;i<2;++i)
                        {
                            renderer->SetCamera((*eyes)[i]);
                            const auto fix=renderer->ProjectViewport(960,540,observer.target);
                            pair[i]=take_pixels(*pose_capture_surface,960,540,nullptr,owned_pair);
                            const auto repeat=take_pixels(*pose_capture_surface,960,540,nullptr,owned_pair);
                            if(!fix || std::abs((*fix)[0]-.5F)>1e-4F || pair[i].empty() || pair[i]!=repeat)
                            {stereo_exact=false;physics_ok=false;break;}
                        }
                        if(owned_pair&&stereo_exact)
                        {
                            // Same published physics/cloth/Ozz state, two eye
                            // targets submitted before one bgfx graphics frame.
                            const auto colors=renderer->SubmitStereoInspectionPair(*stereo_probe_targets,observer,960,540);
                            std::array<bgfx::TextureHandle,2> reads{bgfx::TextureHandle BGFX_INVALID_HANDLE,bgfx::TextureHandle BGFX_INVALID_HANDLE};
                            std::array<std::vector<SprintPixel>,2> shared;
                            bool ok=colors.has_value();
                            if(colors)
                            {
                                for(unsigned i=0;i<2;++i)
                                {
                                    reads[i]=bgfx::createTexture2D(960,540,false,1,bgfx::TextureFormat::RGBA8,
                                        BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
                                    if(!bgfx::isValid(reads[i])){ok=false;continue;}
                                    bgfx::blit(static_cast<bgfx::ViewId>(12+i),{.handle=reads[i]},{.handle=(*colors)[i]});
                                    shared[i].resize(960ULL*540);
                                }
                                bgfx::frame();uint32_t ready=0;
                                for(unsigned i=0;i<2;++i)if(bgfx::isValid(reads[i]))
                                {
                                    const auto tick=bgfx::read({.handle=reads[i]},shared[i].data());
                                    if(tick==UINT32_MAX)ok=false;else ready=std::max(ready,tick);
                                }
                                while(bgfx::frame()<ready){}
                                for(auto read:reads)if(bgfx::isValid(read))bgfx::destroy(read);
                                bgfx::resetView(12);bgfx::resetView(13);
                            }
                            ok=ok&&shared==pair;
                            std::cout<<"OwnedStereoSameFrame,"<<preview_frames<<','<<ok<<'\n';
                            if(!ok){stereo_exact=false;physics_ok=false;}
                            else pair=std::move(shared);
                        }
                        if(stereo_exact)for(unsigned i=0;i<2;++i)
                        {
                            const auto* bytes=reinterpret_cast<const std::uint8_t*>(pair[i].data());
                            const auto size=pair[i].size()*sizeof(SprintPixel);
                            stereo_stream.write(reinterpret_cast<const char*>(bytes),static_cast<std::streamsize>(size));
                            std::cout<<"StereoPoseCapture,"<<preview_frames<<','<<i<<','<<picosha2::hash256_hex_string(bytes,bytes+size)<<'\n';
                            ++stereo_frames;
                        }
                        // Full blackout is not a failed binocular camera.
                        // Recognize it only from actual signed actor AND scene
                        // zero exposure, then require both independent images
                        // RGB=0. No other equal eye pair is permitted.
                        bool declared_blackout=false;
                        if(fidelity && mood_cycle && mood_cycle<=fidelity->actor_moods.size())
                        {
                            const auto& mood=fidelity->actor_moods[mood_cycle-1];
                            const auto scene=std::ranges::find(fidelity->scene_moods,mood.id,&NativeSceneMood::id);
                            const auto zero=[](const auto& v){return std::ranges::all_of(v,[](float x){return x==0.F;});};
                            declared_blackout=scene!=fidelity->scene_moods.end() && zero(mood.exposure_linear) &&
                                zero(scene->environment_tint_linear) && zero(scene->sky_tint_linear);
                        }
                        const bool content_ok=StereoEyePairContentValid(pair[0],pair[1],declared_blackout);
                        std::cout<<"StereoEyeContent,"<<preview_frames<<','<<declared_blackout<<','<<content_ok<<'\n';
                        if(!content_ok){stereo_exact=false;physics_ok=false;}
                    }
                    renderer->SetCamera(original);
                }
                if (morph_pixel_surface && preview_frames>=24 && preview_frames<120 &&
                    (!hd_morph || std::ranges::find(hd_frames,preview_frames)!=hd_frames.end()))
                {
                    // Replay the identical Jolt/Ozz logical frame. The renderer
                    // shares selected geometry across color, outline and depth.
                    std::vector<CharacterGpu::CameraMorphEvaluation> evaluations;
                    const auto on=take_pixels(*morph_pixel_surface,morph_width,morph_height,&evaluations);
                    for (const auto& e:evaluations)
                        std::cout << "StreetCameraMorphWeight," << preview_frames << ',' << e.primitive << ','
                                  << e.ray[0] << ',' << e.ray[1] << ',' << e.ray[2] << ',' << e.weight << ',' << e.target << '\n';
                    renderer->SetCharacterCameraMorphEnabled(false);
                    const auto off=take_pixels(*morph_pixel_surface,morph_width,morph_height);
                    renderer->SetCharacterCameraMorphEnabled(true);
                    const auto restored=take_pixels(*morph_pixel_surface,morph_width,morph_height);
                    const bool exact=!on.empty() && on.size()==off.size() && on==restored;
                    unsigned changed=0;
                    if (exact)
                        for (std::size_t i=0;i<on.size();++i) changed+=on[i]!=off[i];
                    ++morph_samples;
                    morph_positive+=changed>0;
                    morph_replay_exact &= exact;
                    if (exact)
                    {
                        const auto digest=[](const std::vector<SprintPixel>& pixels) {
                            const auto* bytes=reinterpret_cast<const unsigned char*>(pixels.data());
                            return picosha2::hash256_hex_string(bytes,bytes+pixels.size()*sizeof(SprintPixel));
                        };
                        if (sequence_flag)
                        {
                            sequence_on.write(reinterpret_cast<const char*>(on.data()),
                                static_cast<std::streamsize>(on.size()*sizeof(SprintPixel)));
                            sequence_off.write(reinterpret_cast<const char*>(off.data()),
                                static_cast<std::streamsize>(off.size()*sizeof(SprintPixel)));
                        }
                        std::cout << "StreetCameraMorphPixels," << preview_frames << ','
                                  << digest(on) << ',' << digest(off) << '\n';
                    }
                    std::cout << "StreetCameraMorph," << preview_frames << ',' << publish_pose << ','
                              << changed << ',' << exact << '\n';
                }
                finish_parallel_additional();
                if(reject_overlay_frame())return;
                if(peer_garment_audit_flag)
                {
                    const auto contacts=renderer->MeasurePairGarmentContacts();
                    if(!contacts){std::cerr<<"Peer garment audit unavailable for published actor pair.\n";physics_ok=false;}
                    else
                    {
                        ++peer_audit_frames;
                        for(std::size_t direction=0;direction<contacts->size();++direction)
                            for(const auto& m:(*contacts)[direction])
                            {
                                peer_audit_peak=std::max(peer_audit_peak,m.pairs);
                                std::cout<<"PeerGarmentAudit,"<<preview_frames<<','<<direction<<','<<m.garment<<','
                                    <<m.peer_body<<','<<m.body_triangles<<','<<m.pairs<<'\n';
                            }
                    }
                }
                if(peer_audit->positive_control && (preview_frames==26||preview_frames==70||preview_frames==110||preview_frames==145))
                {
                    // Positive sensitivity control: present identical published
                    // triangles to the diagnostic at hypothetical intersecting
                    // placements; never move either actual actor.
                    for(float offset:{0.F,.15F,.24F,.35F})
                    {
                        const auto control=renderer->MeasurePairGarmentPositiveControl(offset,0.F,0.F);
                        if(!control){std::cerr<<"Peer garment positive audit unavailable.\n";physics_ok=false;break;}
                        for(std::size_t direction=0;direction<control->size();++direction)
                            for(const auto& m:(*control)[direction])
                            {
                                ++peer_positive_cases;
                                peer_positive_detected[direction]|=m.pairs>0;
                                std::cout<<"PeerGarmentPositiveControl,"<<preview_frames<<','<<direction<<','<<offset<<','<<m.body_triangles<<','<<m.pairs<<'\n';
                            }
                    }
                }
#ifdef FATE_NATIVE_EDITOR
                if(presented_skin&&physics_ok)
                    physics_ok=presented_skin->Capture(*renderer,static_cast<unsigned>(preview_frames),
                        static_cast<unsigned>(motion.State()),motion.BlendWeights(),physics.ReadPlayerMotion().grounded);
                if(reviewed_sole&&physics_ok)
                {
                    if(!primary_input){physics_ok=false;return;}
                    reviewed_frame.frame=static_cast<unsigned>(preview_frames);
                    reviewed_frame.live=motion.WalkPoseSample();
                    reviewed_frame.shown=displayed_walk_sample;
                    reviewed_frame.motion_state=motion.State();
                    reviewed_frame.display_dt=actor_delta;
                    reviewed_frame.speed=std::hypot(primary_input->motion.world_x,primary_input->motion.world_z);
                    reviewed_frame.grounded=primary_input->motion.grounded;
                    reviewed_frame.sprint_applied=primary_input->sprint_applied;
                    reviewed_frame.turn_step_active=turn_step_active;
                    reviewed_frame.hitstop=actor_frame_time.held;
                    reviewed_frame.published=authored_publication;
                    reviewed_frame.actor_feet=primary_input->feet;
                    physics_ok=reviewed_sole->Capture(*renderer,physics,reviewed_frame);
                }
                if(original_hand_roots&&physics_ok)
                {
                    if(preview_frames<0||static_cast<unsigned>(preview_frames)!=original_hand_frames||original_hand_frames>=168)
                    {std::cerr<<"Original hand audit frame sequence mismatch.\n";physics_ok=false;return;}
                    for(unsigned side=0;side<2;++side)
                    {
                        const auto root=(*original_hand_roots)[side];
                        const auto measured=renderer->MeasureCharacterGarmentLimbContacts(std::span(&root,1));
                        if(!measured||measured->size()!=original_hand_slots)
                        {std::cerr<<"Original hand audit missing actual signed garment or skin side.\n";physics_ok=false;return;}
                        for(std::size_t slot=0;slot<measured->size();++slot)
                        {
                            const auto& item=measured->at(slot);
                            if(item.contact!=slot||!item.triangles)
                            {std::cerr<<"Original hand audit missing actual indexed skin triangles.\n";physics_ok=false;return;}
                            original_hand_peak=std::max(original_hand_peak,item.pairs);
                            ++original_hand_rows;
                            std::cout<<"OriginalHandGarmentContact,"<<preview_frames<<','<<side<<','<<item.contact<<','
                                <<item.triangles<<','<<item.pairs<<'\n';
                        }
                    }
                    ++original_hand_frames;
                }
#endif
                frame_cost.Prepare(preparation_start);
                const auto submit_start=frame_cost.Start();
                if(reject_overlay_frame())return;
                const bool stereo_drawn=stereo_inspection&&!headless_smoke&&
                    renderer->SubmitStereoInspectionWindow(width,height,renderer->CurrentCamera());
                if(reject_overlay_frame())return;
                if(!stereo_drawn)
                {
                    if(stereo_inspection&&!stereo_unavailable_warned)
                    {
                        std::cerr<<"Binocular inspection unavailable for this viewport; ordinary view retained.\n";
                        stereo_unavailable_warned=true;
                    }
                    renderer->Submit(width, height, !headless_smoke);
                    if(reject_overlay_frame())return;
                    if(additional&&renderer->AdditionalActorSubmissionFailed())
                    {
                        std::cerr<<"Additional actor scene rendering failed rather than omitting the actor.\n";
                        physics_ok=false;
                    }
#ifdef FATE_NATIVE_EDITOR
                    draw_comparison();
#endif
                    if(reject_overlay_frame())return;
                }
                if (preview_surface)
                {
                    const auto submitted=profile_headless ?
                        (renderer->RuntimeSupersampling() ? renderer->SubmitResolvedViewport(*preview_surface,*profile_resolve_surface,profile_width,profile_height) :
                            renderer->SubmitViewport(*preview_surface,profile_width,profile_height)) :
                        renderer->SubmitViewport(*preview_surface,preview_side,preview_side);
                    if (bgfx::isValid(submitted))
                    {
                        if (actor_shadow_probe)
                            std::cout << "StreetActorShadow," << preview_frames << ',' << renderer->ActorShadowActive()
                                << ',' << renderer->StaticShadowBuildCount() << ',' << renderer->ActorShadowBuildCount() << '\n';
                        ++preview_frames;
                    }
                    else physics_ok=false;
                }
                if (actor_smoke_view)
                {
                    const auto present = renderer->SubmitViewport(*actor_smoke_view,256,192);
                    if (bgfx::isValid(present)) ++actor_frames;
                    else physics_ok = false;
                }
                if(reject_overlay_frame())return;
                frame_cost.Submit(submit_start);
                const auto wait_start=frame_cost.Start();
                renderer->EndFrame(bgfx::frame());
                frame_cost.Wait(wait_start);
                if(frame_cost.Enabled())frame_cost.Backend(bgfx::getStats());
            }
            else
            {
                bgfx::touch(NativeWindowSceneView);
                bgfx::frame();
            }
            if (smoke_test) ++smoke_frames;
        });

    std::string window_title_before_face_inspection;
    constexpr std::string_view plain_suffix=" | Plain 3D (F10: NPR)";
    const auto present_compare_title=[&](SDL_Window* target) {
        if (!target) return;
        const auto* title=SDL_GetWindowTitle(target);
        std::string value=title ? title : "";
        if (value.ends_with(plain_suffix)) value.resize(value.size()-plain_suffix.size());
        if (plain_presentation) value+=plain_suffix;
        SDL_SetWindowTitle(target,value.c_str());
    };
    if (window && renderer && project && project->character && ramp)
        std::cout << "F10: compare the authored NPR character with ordinary continuous 3D. B: binocular observer.\n";
    const auto handle_presentation_mood=[&](const SDL_Event& event) -> bool {
        if (renderer && !plain_presentation && fidelity && !fidelity->actor_moods.empty() && event.type==SDL_EVENT_KEY_DOWN &&
            !event.key.repeat && event.key.key==SDLK_F7)
        {
            const auto next=(mood_cycle+1)%(fidelity->actor_moods.size()+1);
            const auto* mood=next ? &fidelity->actor_moods[next-1] : nullptr;
            if (renderer->ApplyPresentationMood(*fidelity,mood ? std::string_view(mood->id) : std::string_view{}))
            {
                mood_cycle=next;
                std::cout << "Character mood: " << (mood ? mood->id : "base") << std::endl;
                if (!fidelity->scene_moods.empty())
                    std::cout << "Scene mood: " << (mood ? mood->id : "base") << std::endl;
                return true;
            }
            else std::cerr << "Requested emotion lighting is unavailable; prior mood retained.\n";
        }
        return false;
    };
    // Explicit pinned control is observational: same ordinary 132 frames,
    // no additional render epochs or F7. Both runs hash every real completed
    // physics tick, published pose, camera and Rust snapshot in order.
    bool paired_smoke_ok=!paired_smoke||paired_control;
    bool paired_attempted=false,paired_trace_ok=true;
    unsigned paired_completed=0;
    std::string paired_trace;
    const auto paired_state=[&]() -> std::optional<nlohmann::json> {
        const auto primary=renderer->SnapshotCharacterPublishedPose();
        const auto peer=renderer->SnapshotAdditionalActorPublishedPose(project->additional_actors.front().id);
        const auto snapshot=world_kernel->Request({{"op","snapshot"}});
        const auto movement=physics.ReadPlayerMotion();
        const auto camera=renderer->CurrentCamera();
        if(!primary||!peer||!snapshot.value("ok",false)||camera.stereo)return std::nullopt;
        return nlohmann::json{{"frame",smoke_frames},{"tick",physics.SimulationTick()},
            {"feet",physics.PlayerFeet()},{"motion",{movement.world_x,movement.world_z,movement.grounded}},
            {"sprint",physics.PlayerSprintSequence()},{"sprint_applied",physics.PlayerSprintApplied()},
            {"primary",*primary},{"peer",*peer},{"eye",camera.eye},{"target",camera.target},
            {"follow",camera.follow},{"world",snapshot},{"pose_publications",smoke_pose_publications},
            {"input_camera_trace",smoke_motion_trace},{"actor_frames",actor_frames}};
    };
    const auto paired_airborne=[&](const nlohmann::json& before) -> std::pair<bool,bool> {
        using Raster=std::vector<fate::editor_environment_frame::RgbaPixel>;
        const auto old_camera=renderer->CurrentCamera();
        const bool old_anime=anime_active,old_outline=renderer->OutlineEnabled();
        if(old_anime||old_outline||mood_cycle!=0||plain_presentation)return {false,false};
        SceneViewportTarget legacy;std::uint32_t completed=0;std::string diagnostic;
        Raster old_pixels,restored_pixels;
        const auto legacy_read=[&](Raster& out){
            return fate::editor_environment_frame::Submit(*renderer,legacy,640,480,completed,diagnostic)&&
                fate::editor_environment_frame::Read(*renderer,legacy,completed,diagnostic,&out);
        };
        if(!legacy_read(old_pixels)||paired_state()!=std::optional<nlohmann::json>{before})return {false,false};
        const auto check=[&]() -> bool {
            if(!smoke_test||smoke_frames<13||smoke_frames>=62||smoke_frame_count!=132||!door_ok||!physics_ok||
               !eye_overlay_render_ok||!renderer||!world_kernel||!fidelity||fidelity!=project->SelectedFidelity()||
               mood_cycle!=0||anime_active||renderer->OutlineEnabled()||plain_presentation||bgfx::getRendererType()!=bgfx::RendererType::Vulkan)
                return false;
            const auto world_snapshot=world_kernel->Request({{"op","snapshot"}});
            const auto tick=physics.SimulationTick();const auto feet=physics.PlayerFeet();const auto movement=physics.ReadPlayerMotion();
            const auto sprint=physics.PlayerSprintSequence();const auto sprint_applied=physics.PlayerSprintApplied();
            const auto pose=renderer->SnapshotCharacterPublishedPose();
            const auto& peer_id=project->additional_actors.front().id;
            const auto peer_pose=renderer->SnapshotAdditionalActorPublishedPose(peer_id);
            if(!world_snapshot.value("ok",false)||!pose||!peer_pose)return false;
            if(feet[1]<=.3F||movement.grounded||tick!=static_cast<unsigned>(smoke_frames))return false;
            // Use the existing ordinary overview camera to keep the authored
            // scene and real already-placed actors visible. No pose/root,
            // world, or controller advances across the review frames.
            const CameraPlacement frozen{};
            renderer->SetCamera(frozen);
            renderer->ApplyFidelity(*fidelity);
            if(!renderer->SetAnimeEnabled(true)||!renderer->ApplyPresentationMood(*fidelity,{})||renderer->RuntimeSupersampling())return false;
            using Pixel=fate::editor_environment_frame::RgbaPixel;
            using Raster=std::vector<Pixel>;
            SceneViewportTarget target;std::uint32_t completed=0;unsigned readbacks=0;
            std::string diagnostic;
            constexpr unsigned width=640,height=480;
            const auto frozen_state=[&](){
                const auto& camera=renderer->CurrentCamera();const auto step=physics.ReadPlayerMotion();
                return camera.eye==frozen.eye&&camera.target==frozen.target&&camera.follow==frozen.follow&&!camera.stereo&&
                    renderer->SnapshotCharacterPublishedPose()==pose&&renderer->SnapshotAdditionalActorPublishedPose(peer_id)==peer_pose&&
                    physics.SimulationTick()==tick&&physics.PlayerFeet()==feet&&step.world_x==movement.world_x&&
                    step.world_z==movement.world_z&&step.grounded==movement.grounded&&physics.PlayerSprintSequence()==sprint&&
                    physics.PlayerSprintApplied()==sprint_applied&&world_kernel->Request({{"op","snapshot"}})==world_snapshot;
            };
            const auto take=[&](const std::optional<NativeSceneShadowStyle>& shadow,Raster& out){
                if(!frozen_state()||!fate::editor_environment_frame::Submit(*renderer,target,width,height,completed,diagnostic)||
                   !fate::editor_environment_frame::Read(*renderer,target,completed,diagnostic,&out)){
                    std::cerr<<"Paired mood actual native frame/readback refused: "<<diagnostic<<'\n';return false;
                }
                const bool cast=shadow&&shadow->strength>0.F;
                if(renderer->SceneShadowsActive()!=cast||renderer->ActorShadowActive()!=(cast&&shadow->actor_cast)||
                   reject_eye_overlay_submission()||!frozen_state())return false;
                ++readbacks;return true;
            };
            const auto sha=[](const Raster& raster){
                const auto* first=reinterpret_cast<const std::uint8_t*>(raster.data());
                return picosha2::hash256_hex_string(first,first+raster.size()*sizeof(Pixel));
            };
            const auto emit=[&](std::string_view id,const Raster& raster,std::size_t actors,std::size_t world_pixels,std::size_t changed,
                                const Raster* actor_control,const Raster* world_control,const Raster* full_restored){
                // The Base witnesses have no control frames; every non-Base
                // row includes the actual three extra readback digests.
                std::cout<<"NativePairedMoodAirborne,"<<fidelity->signed_preset_sha256<<','<<fidelity->signed_ramp_sha256
                    <<','<<id<<','<<sha(raster)<<','<<actors<<','<<world_pixels<<','<<changed<<','<<tick
                    <<','<<(actor_control?sha(*actor_control):"-")<<','<<(world_control?sha(*world_control):"-")
                    <<','<<(full_restored?sha(*full_restored):"-")<<'\n';
            };
            const auto f7=[&](){
                SDL_Event queued{};queued.type=SDL_EVENT_KEY_DOWN;queued.key.key=SDLK_F7;queued.key.scancode=SDL_SCANCODE_F7;queued.key.down=true;
                if(!SDL_PushEvent(&queued))return false;
                // Headless event queue: require exactly this one synthetic
                // key event; never accept a direct setter as a key gesture.
                SDL_Event actual{};
                if(!SDL_PollEvent(&actual)||actual.type!=SDL_EVENT_KEY_DOWN||actual.key.key!=SDLK_F7||
                   actual.key.scancode!=SDL_SCANCODE_F7||actual.key.repeat||!actual.key.down||!handle_presentation_mood(actual))return false;
                return !SDL_PollEvent(&actual);
            };
            Raster base,full,actor_base,world_base,restored;
            if(!take(fidelity->EffectiveSceneShadows(),base))return false;
            emit("base-start",base,0,0,0,nullptr,nullptr,nullptr);
            for(std::size_t i=0;i<paired_ids.size();++i){
                const auto id=paired_ids[i];
                const auto scene=std::ranges::find(fidelity->scene_moods,id,&NativeSceneMood::id);
                if(scene==fidelity->scene_moods.end()||!f7()||mood_cycle!=i+1||!take(scene->shadows,full))return false;
                // Independent causal controls on EXACT same source and
                // pose/camera. First undo only actor lighting while retaining
                // the current world (including cast maps). Then restore actor
                // mood and undo only the world. These are real draws, not
                // inferred color regions, geometry filtering or mock pixels.
                if(!renderer->ApplyActorMood(*fidelity,{})||!take(scene->shadows,actor_base)||
                   !renderer->ApplyActorMood(*fidelity,id)||!renderer->ApplySceneMood(*fidelity,{})||
                   !take(fidelity->EffectiveSceneShadows(),world_base)||
                   !renderer->ApplyPresentationMood(*fidelity,id)||!take(scene->shadows,restored)||
                   restored!=full||full.size()!=base.size()||actor_base.size()!=full.size()||world_base.size()!=full.size())return false;
                const auto differs=[](const Pixel& a,const Pixel& b){return a[0]!=b[0]||a[1]!=b[1]||a[2]!=b[2];};
                std::size_t actors=0,world_pixels=0,changed=0;
                for(std::size_t p=0;p<full.size();++p){
                    changed+=differs(full[p],base[p]);
                    if(full[p][3]!=255||actor_base[p][3]!=255||world_base[p][3]!=255)continue;
                    const bool a=differs(full[p],actor_base[p]),w=differs(full[p],world_base[p]);
                    actors+=a&&!w;world_pixels+=w&&!a;
                }
                emit(id,full,actors,world_pixels,changed,&actor_base,&world_base,&restored);
                if(actors<16||world_pixels<16||changed<=100||full==base)return false;
            }
            if(!f7()||mood_cycle!=0||!take(fidelity->EffectiveSceneShadows(),restored)||restored!=base||readbacks!=18||!frozen_state())return false;
            emit("base-return",restored,0,0,0,nullptr,nullptr,nullptr);
            std::cout<<"NativePairedMoodFrozen,"<<smoke_frames<<','<<tick<<','<<readbacks<<",5\n";
            return true;
        };
        bool accepted=false;
        try{accepted=check();}
        catch(const std::exception& ex){std::cerr<<"Paired mood native causal witness error: "<<ex.what()<<'\n';}
        catch(...){std::cerr<<"Paired mood native causal witness unknown exception.\n";}
        // The early legacy frame has initial selected Base settings: frame
        // 92 has not yet changed its ramp, and ordinary smoke disabled NPR
        // and outlines. Restore that exact state, even after a failed mood.
        renderer->ApplyFidelity(*fidelity);
        const bool base_restored=renderer->ApplyPresentationMood(*fidelity,{});
        anime_active=renderer->SetAnimeEnabled(old_anime);
        renderer->SetOutlineEnabled(old_outline);
        renderer->SetCamera(old_camera);
        mood_cycle=0;
        const auto restored=paired_state();
        const bool same=base_restored&&anime_active==old_anime&&renderer->OutlineEnabled()==old_outline&&
            restored&&*restored==before&&legacy_read(restored_pixels)&&restored_pixels==old_pixels&&
            !renderer->SceneShadowsActive()&&!renderer->ActorShadowActive()&&
            paired_state()==restored;
        if(!same)std::cerr<<"Actual ordinary pre-pause frame/state restore failed: "<<diagnostic<<'\n';
        if(same){
            const auto* first=reinterpret_cast<const std::uint8_t*>(old_pixels.data());
            std::cout<<"NativePairedMoodLegacyRestored,"<<smoke_frames<<','<<physics.SimulationTick()
                <<','<<picosha2::hash256_hex_string(first,first+old_pixels.size()*sizeof(Raster::value_type))
                <<','<<picosha2::hash256_hex_string(before.dump())<<'\n';
        }
        return {accepted&&same,same};
    };
    bool running = door_ok;
    while (running)
    {
        frame_cost.BeginFrame();
        SDL_Event event;
        bool jump = false;
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
        if(operator_stop&&preview_frames==stop_after_frames&&!operator_escape_queued)
        {
            // Reached only after real world.progress and renderer EndFrame.
            // The fixture externally observes the actual child kernel and
            // sends one bounded explicit token, never an automatic timer stop.
            stop_snapshot=world_kernel->Request({{"op","snapshot"}});
            if(!stop_snapshot.value("ok",false)||stop_check->completed_world_steps!=stop_after_frames||
               !stop_check->AwaitStop(*world_kernel,stop_after_frames)){physics_ok=false;break;}
            SDL_Event escape{};escape.type=SDL_EVENT_KEY_DOWN;
            escape.key.key=SDLK_ESCAPE;escape.key.scancode=SDL_SCANCODE_ESCAPE;escape.key.down=true;
            if(!SDL_PushEvent(&escape)){physics_ok=false;break;}
            operator_escape_queued=true;
        }
#endif
        if (camera_probe && preview_frames==0 && (orbit_mode=="fixed-near" || orbit_mode=="orbit-near"))
        {
            SDL_Event wheel{};
            wheel.type=SDL_EVENT_MOUSE_WHEEL;
            wheel.wheel.y=10.F;
            if (!SDL_PushEvent(&wheel)) { physics_ok=false; break; }
        }
        if (camera_probe && moving_orbit && preview_frames>=24 && preview_frames<120)
        {
            SDL_Event drag{};
            drag.type=SDL_EVENT_MOUSE_MOTION;
            drag.motion.state=SDL_BUTTON_RMASK;
            drag.motion.xrel=10.F;
            if (!SDL_PushEvent(&drag)) { physics_ok=false; break; }
        }
        if (door_sprint_probe || ribbon_sprint_probe || inject_street_sprint)
        {
            const auto movement=physics.ReadPlayerMotion();
            const bool in_motion=movement.grounded && std::hypot(movement.world_x,movement.world_z)>.35F;
            const bool first=!sprint_key_edges && in_motion && (inject_street_sprint
                ? preview_frames>=40 && preview_frames<80
                : door_brick && smoke_frames>=5 && smoke_frames<95 && smoke_frames!=12 &&
                    physics.PlayerFeet()[2]<door_brick->position[2]-.22F);
            const bool repeated=inject_street_sprint ? preview_frames==117 : smoke_frames==117;
            if (first || repeated)
            {
                SDL_Event shift{};
                shift.type=SDL_EVENT_KEY_DOWN;
                shift.key.key=SDLK_LSHIFT;
                shift.key.scancode=SDL_SCANCODE_LSHIFT;
                shift.key.down=true;
                shift.key.repeat=repeated;
                if (!SDL_PushEvent(&shift)) { physics_ok=false; break; }
            }
        }
        if (mood_probe && mood_mode=="cycle" && preview_frames>=1 && preview_frames<=mood_probe_last &&
            (preview_frames-1)%mood_probe_interval==0)
        {
            SDL_Event key{};
            key.type=SDL_EVENT_KEY_DOWN;
            key.key.key=SDLK_F7;
            key.key.down=true;
            if (!SDL_PushEvent(&key)) { physics_ok=false; break; }
        }
        if (compare_probe && (preview_frames==1 || preview_frames==2 ||
            (compare_mode=="toggle" && (preview_frames==45 || preview_frames==70 ||
                preview_frames==72 || preview_frames==96))))
        {
            SDL_Event key{};
            key.type=SDL_EVENT_KEY_DOWN;
            key.key.key=preview_frames==1 ? SDLK_F6 :
                (preview_frames==2 || preview_frames==72) ? SDLK_F7 : SDLK_F10;
            key.key.down=true;
            key.key.repeat=preview_frames==70;
            if (!SDL_PushEvent(&key)) { physics_ok=false; break; }
        }
        if (practice_probe && (smoke_frames==5 || smoke_frames==26))
        {
            SDL_Event key{};
            key.type=SDL_EVENT_KEY_DOWN;
            key.key.key=SDLK_J;
            key.key.scancode=SDL_SCANCODE_J;
            key.key.down=true;
            key.key.repeat=smoke_frames==26;
            if (!SDL_PushEvent(&key)) { physics_ok=false; break; }
        }
        while ((!headless_smoke || operator_stop || sprint_probe || ribbon_probe || practice_probe || camera_probe) && SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT ||
                event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
                (editor_preview && event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE))
            {
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
                if(operator_stop&&operator_escape_queued&&event.type==SDL_EVENT_KEY_DOWN&&event.key.key==SDLK_ESCAPE&&
                   event.key.scancode==SDL_SCANCODE_ESCAPE&&preview_frames==stop_after_frames)
                {
                    stop_check->consumed_frames=static_cast<unsigned>(preview_frames);
                    // Same actual kernel state, no further world.progress
                    // or gameplay tick between command and Escape consumption.
                    const auto after=world_kernel->Request({{"op","snapshot"}});
                    stop_check->same_kernel_snapshot=after==stop_snapshot;
                }
#endif
                running = false;
                break;
            }
#ifdef FATE_NATIVE_EDITOR
            if (comparison_gui)
            {
                const auto id=SDL_GetWindowID(window);
                if ((event.type==SDL_EVENT_WINDOW_FOCUS_LOST || event.type==SDL_EVENT_WINDOW_RESIZED ||
                    event.type==SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) && event.window.windowID==id)
                    compare_pointer.Cancel();
                if ((event.type==SDL_EVENT_MOUSE_BUTTON_DOWN || event.type==SDL_EVENT_MOUSE_BUTTON_UP) &&
                    event.button.windowID==id && event.button.button==SDL_BUTTON_LEFT)
                {
                    int w{},h{};
                    SDL_GetWindowSize(window,&w,&h);
                    const auto rect=PresentationCorner::ForSize(w,h);
                    if (event.type==SDL_EVENT_MOUSE_BUTTON_DOWN)
                    {
                        if (compare_pointer.Down(rect,event.button.x,event.button.y)) continue;
                    }
                    else if (compare_pointer.pressed)
                    {
                        if (!compare_pointer.Up(rect,event.button.x,event.button.y)) continue;
                        // Same event pathway as F10; no duplicated rendering state or gameplay mutation.
                        event={};
                        event.type=SDL_EVENT_KEY_DOWN;
                        event.key.type=SDL_EVENT_KEY_DOWN;
                        event.key.windowID=id;
                        event.key.key=SDLK_F10;
                        event.key.down=true;
                    }
                }
            }
#endif
            if (has_player && !smoke_test)
            {
                const auto inspecting=camera.FaceInspection();
                camera.HandleEvent(event);
                if (inspecting != camera.FaceInspection())
                {
                    const char* shot=camera.FaceInspection() ? "Face inspection (V to exit)" : "Follow camera";
                    if (window && camera.FaceInspection())
                    {
                        if (const auto* title=SDL_GetWindowTitle(window)) window_title_before_face_inspection=title;
                        SDL_SetWindowTitle(window, editor_preview ? "Fate Play | Face inspection (V to exit, Esc to stop)" :
                            "Fate Native Room | Face inspection (V to exit)");
                    }
                    else if (window && !window_title_before_face_inspection.empty())
                    {
                        SDL_SetWindowTitle(window,window_title_before_face_inspection.c_str());
                        window_title_before_face_inspection.clear();
                    }
                    present_compare_title(window);
                    std::cout << "Camera: " << shot << std::endl;
                }
            }
            if (sprint_profile && has_player && (!smoke_test || sprint_probe || ribbon_sprint_probe) && event.type==SDL_EVENT_KEY_DOWN &&
                !event.key.repeat && (event.key.key==SDLK_LSHIFT || event.key.key==SDLK_RSHIFT))
            {
                physics.RequestPlayerSprint();
                sprint_key_edges+=sprint_probe || ribbon_sprint_probe;
            }
            if (practice && !smoke_test && event.type==SDL_EVENT_KEY_DOWN &&
                !event.key.repeat && event.key.key==SDLK_F8)
            {
                impact_enabled=!impact_enabled;
                impact_frame.Reset();
            }
            if (practice && (!smoke_test || practice_probe) && event.type==SDL_EVENT_KEY_DOWN &&
                !event.key.repeat && event.key.key==SDLK_J)
            {
                physics.RequestPracticeContact();
                practice_key_edges+=practice_probe;
            }
            if (has_player && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_SPACE)
            {
                jump = true;
            }
            if(window&&renderer&&has_player&&!requested_smoke&&event.type==SDL_EVENT_KEY_DOWN&&
                !event.key.repeat&&event.key.key==SDLK_B)
            {
                stereo_inspection=!stereo_inspection;stereo_unavailable_warned=false;
                std::cout<<"Binocular observer: "<<(stereo_inspection?"ON":"OFF")<<std::endl;
            }
            if (renderer && project && project->character && ramp && event.type==SDL_EVENT_KEY_DOWN &&
                !event.key.repeat && event.key.key==SDLK_F10)
            {
                plain_presentation=!plain_presentation;
                refresh_presentation_pose=true;
                renderer->SetPlainCharacterPresentation(plain_presentation);
                // Discard render-only history; never replay a sprint, impact,
                // or cue from the other view. Do not reset animation or springs.
                actor_hitstop.Reset();
                impact_frame.Reset();
                renderer->SetCharacterImpact(0.F);
                player_smear.Reset();
                smear.Reset();
                last_smear_evaluation.reset();
                player_ribbon.Reset(physics.PlayerSprintSequence());
                renderer->SetMotionSmear(std::nullopt);
                renderer->SetSprintRibbon({});
                seen_sprint=physics.PlayerSprintSequence();
                present_compare_title(window);
                std::cout << "Character presentation: " <<
                    (plain_presentation ? "Plain 3D" : "Authored NPR") << std::endl;
            }
            if (renderer && !plain_presentation && project && !project->fidelity_profiles.empty() && event.type == SDL_EVENT_KEY_DOWN &&
                !event.key.repeat && event.key.key == SDLK_F6)
            {
                runtime_fidelity = (runtime_fidelity + 1) % project->fidelity_profiles.size();
                fidelity = &project->fidelity_profiles[runtime_fidelity];
                ramp = &fidelity->ramp;
                renderer->ApplyFidelity(*fidelity);
                mood_cycle=0;
                anime_active = true;
                std::cout << "Fidelity: " << fidelity->label << '\n';
            }
            (void)handle_presentation_mood(event);
            if (renderer && !plain_presentation && ramp && event.type == SDL_EVENT_KEY_DOWN &&
                !event.key.repeat && event.key.key == SDLK_N)
            {
                anime_active = renderer->SetAnimeEnabled(!anime_active);
                std::cout << (anime_active ? "NPR_ARTISTIC / ANIME" : "Neutral geometry") << std::endl;
            }
            if (renderer && !plain_presentation && ramp && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat && event.key.key == SDLK_O)
            {
                renderer->SetOutlineEnabled(!renderer->OutlineEnabled());
            }
            if (world_kernel && event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
            {
                if (!doors.empty() && (event.key.key == SDLK_E || event.key.key == SDLK_L))
                {
                    const auto index = nearest_door();
                    const auto reply = event.key.key == SDLK_E ? interact("player",index) :
                        world_kernel->Request({{"op", "toggle_lock"}, {"door", index}});
                    std::cout << reply.dump() << std::endl;
                    door_ok = event.key.key == SDLK_E ? apply_use(reply,index) :
                        (reply.value("ok",false) && apply_door_state(reply.at("state"),index));
                }
                else if (event.key.key == SDLK_F5 && !save_path.empty())
                {
                    const bool saved = save_session(save_path);
                    SDL_SetWindowTitle(window, saved ? "Fate Native Room | Snapshot saved" : "Fate Native Room | Save failed");
                }
                else if (event.key.key == SDLK_F9 && !save_path.empty())
                {
                    const bool loaded = restore_session(save_path);
                    SDL_SetWindowTitle(window, loaded ? "Fate Native Room | Snapshot restored" :
                        "Fate Native Room | Load failed");
                }
            }
        }

        if (!running)
        {
            break;
        }

        if (window != nullptr) ResizeSwapChain(window,native_handles,width,height,presentation);

        if (has_player)
        {
            if (sole_probe)
            {
                // Existing flat side of the navigation fixture, clear of its center hole.
                if (idle_orbit_probe)
                    physics.SetPlayerInput(0.F,0.F,false);
                else if (idle_air_probe)
                    physics.SetPlayerInput(preview_frames>=120 && preview_frames<180 ? sole_probe_direction : 0.F,
                                           0.F,preview_frames==240);
                else
                    physics.SetPlayerInput(preview_frames>=sole_probe_start && preview_frames<sole_probe_start+132 ? sole_probe_direction : 0.F,0.F,false);
            }
            else if (smoke_test && world_kernel)
            {
                const auto feet = physics.PlayerFeet();
                jump_verified = jump_verified || feet[1] > 0.3F;
                physics.SetPlayerInput(0, feet[2] < door_brick->position[2] + 0.24F ? 1.0F : 0.0F,
                    smoke_frames == 12);
            }
            else
            {
                camera.ApplyMovement(physics, jump);
            }
        }

        if (smoke_test && world_kernel && smoke_frames == (has_player ? 62 : 12))
        {
            door_ok = renderer->DoorPixelsVerified(false) && physics.DoorBlocksPassage(door_brick->position);
            if (!door_ok) std::cerr << "Closed door did not pass pixel or passage verification.\n";
            if (has_player)
            {
                const auto feet = physics.PlayerFeet();
                door_ok = door_ok && jump_verified && feet[2] > door_brick->position[2] - 0.6F &&
                    feet[2] < door_brick->position[2];
                if (!door_ok)
                {
                    std::cerr << "Closed-door character probe failed: feet y=" << feet[1] << ", z=" << feet[2]
                              << ", jump=" << jump_verified << '\n';
                }
            }
            else if (*door_brick->locked)
            {
                door_ok = world_kernel->Request({{"op", "toggle_lock"}, {"door", 0}}).value("ok", false) && door_ok;
            }
            const auto reply = interact("native-smoke");
            door_ok = door_ok && reply.value("ok", false) && reply.at("event").at("event") == "OnUsed" &&
                apply_use(reply,0) && !physics.DoorBlocksPassage(door_brick->position) &&
                audio.VerifyDoorOutput(true);
            if (!door_ok)
            {
                std::cerr << "Door opening probe failed: " << reply.dump() << '\n';
            }
            for (std::size_t i = 1; i < doors.size(); ++i)
                door_ok = physics.DoorBlocksPassage(doors[i]->position,i) && door_ok;
            if (doors.size() > 1 && door_ok)
                std::cout << "Opening door 0 left " << doors.size()-1 << " sibling collision bodies closed.\n";
            renderer->RestartProbe();
        }
        if (smoke_test && renderer && ramp && smoke_frames == 92)
        {
            neutral_pixels_verified = renderer->GapPixelsVerified() &&
                (!world_kernel || renderer->DoorPixelsVerified(true));
            anime_active=renderer->SetAnimeEnabled(true);
            renderer->SetRampLightY(0.5F);
            renderer->RestartProbe();
        }
        if (smoke_test && renderer && ramp && smoke_frames == 102)
        {
            first_anime_band_verified = renderer->AnimePixelsVerified();
            renderer->SetRampLightY(-0.8F);
            renderer->RestartProbe();
        }
        if (smoke_test && renderer && ramp && smoke_frames == 111)
        {
            second_anime_band_verified = renderer->AnimePixelsVerified() && renderer->OutlinePixelsVerified(false);
            renderer->SetOutlineEnabled(true);
            renderer->RestartProbe();
        }
        if (smoke_test && has_player && smoke_frames == 120)
        {
            completed_style_check = ramp
                ? renderer->AnimePixelsVerified() && (!world_kernel || renderer->OutlinePixelsVerified(true))
                : renderer->GapPixelsVerified() && (!world_kernel || renderer->DoorPixelsVerified(true));
            renderer->StartPerspectiveProbe();
        }
        const bool progressed=door_ok&&world.progress();
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
        if(operator_stop&&progressed&&physics_ok&&eye_overlay_render_ok)++stop_check->completed_world_steps;
#endif
        // A failed probe may have returned before the final submit section.
        // Preserve the distinct sticky alpha-order failure through any frame
        // retry or early exit, and drain queued GPU work once.
        reject_eye_overlay_submission();
        running = progressed && physics_ok && eye_overlay_render_ok && (!smoke_test || smoke_frames < smoke_frame_count) &&
            (!preview_probe || preview_frames < preview_frame_count);
        frame_cost.EndFrame();
        if(paired_smoke&&progressed&&physics_ok&&eye_overlay_render_ok){
            const auto state=paired_state();
            paired_trace_ok=paired_trace_ok&&state&&smoke_frames==static_cast<int>(paired_completed+1);
            if(state){
                paired_trace=picosha2::hash256_hex_string(paired_trace+state->dump());
                ++paired_completed;
                if(!paired_attempted&&smoke_frames>=13&&smoke_frames<62&&physics.PlayerFeet()[1]>.3F&&
                    !physics.ReadPlayerMotion().grounded){
                    paired_attempted=true;
                    std::cout<<"NativePairedMoodJump,"<<smoke_frames<<','<<physics.SimulationTick()<<','
                        <<picosha2::hash256_hex_string(state->dump())<<','<<nlohmann::json(physics.PlayerFeet()[1]).dump()<<'\n';
                    if(!paired_control){
                        // Never resume a changed ordinary presentation. A
                        // causal-only failure with proven restoration still
                        // completes the old132 gates for diagnostic evidence.
                        try{
                            const auto [accepted,restored]=paired_airborne(*state);
                            paired_smoke_ok=accepted;
                            if(!restored)running=false;
                        }catch(const std::exception& e){
                            std::cerr<<"Paired smoke restore exception: "<<e.what()<<'\n';
                            paired_smoke_ok=false;running=false;
                        }
                        if(!paired_smoke_ok)std::cerr<<"Exact airborne paired mood causal witness failed; ordinary smoke gates remain unchanged.\n";
                    }
                }
            }
        }
    }
    if(paired_smoke){
        std::cout<<"NativePairedMoodTrajectory,"<<paired_completed<<','<<physics.SimulationTick()<<','<<paired_trace<<'\n';
        paired_smoke_ok=paired_smoke_ok&&paired_attempted&&paired_trace_ok&&paired_completed==132&&smoke_frames==132;
    }
    if(frame_cost.Enabled())
    {
        std::cout<<"NativeFrameCostContext,"<<bgfx::getRendererName(bgfx::getRendererType())<<','
            <<(headless_smoke?"headless":"window")<<','<<(profile_headless?profile_width:width)<<','
            <<(profile_headless?profile_height:height)<<",gpu_frame_delayed,hardware_not_certified\n";
        frame_cost.Print(std::cout);
    }

    if (evidence&&eye_overlay_render_ok) evidence->frames=static_cast<unsigned>(preview_probe ? preview_frames : smoke_frames);
    const bool final_style_verified = !renderer || (has_player ? completed_style_check :
        (ramp ? renderer->AnimePixelsVerified() && (!world_kernel || renderer->OutlinePixelsVerified(true))
              : renderer->GapPixelsVerified()));
    const bool pixels_verified = final_style_verified &&
        (!ramp || (neutral_pixels_verified && first_anime_band_verified && second_anime_band_verified)) &&
        (!has_player || renderer->PerspectivePixelsVerified());
    if (eye_overlay_render_ok&&smoke_test && world_kernel)
    {
        door_ok = door_ok && (ramp ? neutral_pixels_verified : has_player ? completed_style_check : renderer->DoorPixelsVerified(true));
        if (has_player)
        {
            const auto feet = physics.PlayerFeet();
            door_ok = door_ok && feet[2] > door_brick->position[2] + 0.2F && std::abs(feet[1]) < 0.12F;
            if (!door_ok)
            {
                std::cerr << "Open-door character probe failed: feet y=" << feet[1] << ", z=" << feet[2] << '\n';
            }
        }
    }
    if (eye_overlay_render_ok&&smoke_test && door_ok && world_kernel)
    {
        const auto previous = world_kernel->Request({{"op","snapshot"}});
        const auto used = world_kernel->Request({{"op","interact"},{"door",0},
            {"actor","native-smoke-audio"},{"distance_m",0}});
        door_ok = previous.value("ok",false) && used.value("ok",false) &&
            used.at("event").at("event") == "OnUsed" && used.at("state").at("open") == false &&
            apply_use(used,0) && audio.VerifyDoorOutput(true) && physics.DoorBlocksPassage(door_brick->position);
        const bool restored = previous.value("ok",false) && world_kernel->Request(
            {{"op","restore"},{"snapshot",previous.at("snapshot")}}).value("ok",false);
        door_ok = door_ok && restored && sync_door() && audio.VerifyDoorOutput(false);
        if (door_ok) std::cout << "Door OnUsed open/close produced finite spatial PCM; denied or restored state did not play a cue.\n";
    }
    if (eye_overlay_render_ok&&smoke_test && door_ok && doors.size() > 1)
    {
        const auto original = world_kernel->Request({{"op","snapshot"}});
        if (!original.value("ok",false)) door_ok = false;
        else
        {
            const auto& before = original.at("snapshot").at("doors");
            if (before.at(1).at("locked").get<bool>())
                door_ok = world_kernel->Request({{"op","toggle_lock"},{"door",1}}).value("ok",false);
            if (door_ok)
            {
                const auto used = world_kernel->Request({{"op","interact"},{"door",1},{"actor","native-smoke-peer"},{"distance_m",0}});
                const auto after = world_kernel->Request({{"op","snapshot"}});
                door_ok = used.value("ok",false) && after.value("ok",false) &&
                    used.at("state").at("open").get<bool>() && apply_use(used,1) && audio.VerifyDoorOutput(true) &&
                    !physics.DoorBlocksPassage(doors[1]->position,1) &&
                    after.at("snapshot").at("doors").at(0) == before.at(0);
            }
            const bool restored = world_kernel->Request({{"op","restore"},{"snapshot",original.at("snapshot")}}).value("ok",false);
            door_ok = door_ok && restored && sync_door() && physics.DoorBlocksPassage(doors[1]->position,1);
            if (door_ok) std::cout << "Door 1 interaction changed only its own kernel state and Jolt collider; restored independently.\n";
        }
    }
    if (eye_overlay_render_ok&&smoke_test && door_ok && world_kernel && project && project->door_use_feedback)
    {
        const auto style=*project->door_use_feedback;
        const auto original=world_kernel->Request({{"op","snapshot"}});
        renderer->SetCamera({});
        SceneViewportTarget vfx_target;
        constexpr std::uint16_t side=192;
        using Pixel=std::array<std::uint8_t,4>;
        using Shot=std::vector<Pixel>;
        const auto take=[&] {
            if(reject_eye_overlay_submission())return Shot{};
            const auto texture=renderer->SubmitViewport(vfx_target,side,side);
            if(reject_eye_overlay_submission())return Shot{};
            const auto read=bgfx::createTexture2D(side,side,false,1,bgfx::TextureFormat::RGBA8,
                BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
            Shot shot;
            if (bgfx::isValid(texture) && bgfx::isValid(read))
            {
                bgfx::blit(SceneRenderer::viewport_view+1,{.handle=read},{.handle=texture});
                bgfx::frame();
                shot.resize(std::size_t(side)*side);
                const auto ready=bgfx::read({.handle=read},shot.data());
                if (ready==UINT32_MAX) shot.clear();
                else while (bgfx::frame()<ready) {}
            }
            if (bgfx::isValid(read)) bgfx::destroy(read);
            return shot;
        };
        const auto trigger=[&](std::size_t index,float distance) {
            return world_kernel->Request({{"op","interact"},{"door",index},
                {"actor","native-smoke-visual-feedback"},{"distance_m",distance}});
        };
        const auto verify=[&] {
            if (!original.value("ok",false) || doors.empty() || !sync_door()) return false;
            const auto quiet=take();
            const auto denied=trigger(0,100.F);
            if (quiet.empty() || !denied.value("ok",false) || denied.at("event").at("event")!="OnDenied" ||
                !apply_use(denied,0) || renderer->ActiveDoorUseFeedbackCount()!=0 || take()!=quiet) return false;
            std::array<std::size_t,2> pixels{};
            std::vector<bool> first(quiet.size());
            const auto total=std::min(doors.size(),std::size_t{2});
            for (std::size_t i=0;i<total;++i)
            {
                if (original.at("snapshot").at("doors").at(i).at("locked").get<bool>())
                {
                    const auto unlocked=world_kernel->Request({{"op","toggle_lock"},{"door",i}});
                    if (!unlocked.value("ok",false) || !apply_door_state(unlocked.at("state"),i)) return false;
                }
                const auto response=trigger(i,0.F);
                if (!response.value("ok",false) || response.at("event").at("event")!="OnUsed" ||
                    !apply_use(response,i) || renderer->ActiveDoorUseFeedbackCount()!=1) return false;
                const auto full=take();
                renderer->AdvanceDoorUseFeedback(style.seconds*0.5F);
                const auto midpoint=take();
                renderer->AdvanceDoorUseFeedback(style.seconds);
                const auto expired=take();
                if (full.size()!=quiet.size() || midpoint.size()!=full.size() || expired.size()!=full.size() ||
                    renderer->ActiveDoorUseFeedbackCount()!=0 || take()!=expired) return false;
                std::size_t start_delta=0, half_delta=0;
                for (std::size_t px=0;px<full.size();++px)
                {
                    if (full[px]!=expired[px])
                    {
                        if (i==0) first[px]=true;
                        else if (first[px]) return false;
                        ++pixels[i];
                    }
                    for (unsigned channel=0;channel<3;++channel)
                    {
                        start_delta+=std::abs(int(full[px][channel])-int(expired[px][channel]));
                        half_delta+=std::abs(int(midpoint[px][channel])-int(expired[px][channel]));
                    }
                }
                if (pixels[i]<12 || !half_delta || half_delta>=start_delta) return false;
            }
            // Verify that a live accent is explicitly discarded on snapshot
            // restore, and that restoration cannot replay the OnUsed cue.
            const auto again=trigger(0,0.F);
            if (!apply_use(again,0) || renderer->ActiveDoorUseFeedbackCount()!=1 ||
                !world_kernel->Request({{"op","restore"},{"snapshot",original.at("snapshot")}}).value("ok",false) ||
                !sync_door() || renderer->ActiveDoorUseFeedbackCount()!=0 || take()!=quiet) return false;
            std::cout << "Original Rust OnUsed door feedback: isolated pixels " << pixels[0] << '/' << pixels[1]
                << "; real denial unchanged, fade expires, snapshot restore exact and silent visually.\n";
            return true;
        };
        door_ok=verify();
        // Door feedback is a post-loop renderer consumer: retain its explicit
        // ordering rejection before preview evidence or renderer destruction.
        reject_eye_overlay_submission();
        bgfx::resetView(SceneRenderer::viewport_view+1);
    }
    // Explicit smoke-only causal observation at the completed ordinary
    // frame boundary. Same actual renderer, fixed physical world and primary
    // pose; only this exact display peer is temporarily returned to its
    // authored initial sample. Restore actual final pose/camera afterwards.
    if(feature_probe){
        const auto prove=[&]()->bool{
            if(!renderer||!additional||!additional_features||!additional_state||!physics_ok||!door_ok||
                !eye_overlay_render_ok||!pixels_verified||!smoke_test||smoke_frames!=132||
                bgfx::getRendererType()!=bgfx::RendererType::Vulkan||renderer->RuntimeSupersampling())return false;
            const auto final=renderer->SnapshotAdditionalActorPublishedPose(additional->id);
            const auto primary=renderer->SnapshotCharacterPublishedPose();
            const auto world_before=world_kernel->Request({{"op","snapshot"}});
            const auto feet=physics.PlayerFeet();const auto tick=physics.SimulationTick();
            const auto old_camera=renderer->CurrentCamera();
            if(!final||!primary||!world_before.value("ok",false)||!std::ranges::equal(*final,additional_state->scene_features.PublishedPose()))return false;
            const auto fixed=additional->binding.character_position;
            const float yaw=additional_state->yaw;
            const CameraPlacement camera{{fixed[0]-6.5F*std::sin(yaw),fixed[1]+.2F,fixed[2]+6.5F*std::cos(yaw)},fixed,true};
            struct Restore{
                SceneRenderer& renderer;std::string_view actor;const std::vector<CharacterMatrix>& pose;CameraPlacement camera;
                bool attempted=false;
                bool Now(){
                    attempted=true;renderer.SetCamera(camera);
                    const auto restored=renderer.SetAdditionalActorPose(actor,pose);
                    const auto observed=renderer.CurrentCamera();
                    const auto peer=renderer.SnapshotAdditionalActorPublishedPose(actor);
                    const auto same_stereo=bool(observed.stereo)==bool(camera.stereo)&&(!camera.stereo||
                        (observed.stereo->horizontal_shift_tangent==camera.stereo->horizontal_shift_tangent&&
                         observed.stereo->vertical_fov_degrees==camera.stereo->vertical_fov_degrees&&observed.stereo->observer_eye==camera.stereo->observer_eye));
                    return restored&&peer&&*peer==pose&&observed.eye==camera.eye&&observed.target==camera.target&&observed.follow==camera.follow&&same_stereo;
                }
                ~Restore(){if(!attempted){try{if(!Now())std::cerr<<"Scene feature probe restoration failed after rejection.\n";}
                    catch(...){std::cerr<<"Scene feature probe restoration threw after rejection.\n";}}}
            }restore{*renderer,additional->id,*final,old_camera};
            renderer->SetCamera(camera);
            using Pixel=fate::editor_environment_frame::RgbaPixel;
            using Raster=std::vector<Pixel>;
            SceneViewportTarget target;std::uint32_t completed=0;std::string diagnostic;
            const auto same_world=[&](){
                const auto observed=renderer->CurrentCamera();
                return observed.eye==camera.eye&&observed.target==camera.target&&observed.follow==camera.follow&&!observed.stereo&&
                    physics.SimulationTick()==tick&&physics.PlayerFeet()==feet&&renderer->SnapshotCharacterPublishedPose()==primary&&
                    world_kernel->Request({{"op","snapshot"}})==world_before;
            };
            const auto take=[&](Raster& pixels){
                renderer->ResetEyeOverlaySubmissionFailure();
                return same_world()&&fate::editor_environment_frame::Submit(*renderer,target,640,480,completed,diagnostic)&&
                    fate::editor_environment_frame::Read(*renderer,target,completed,diagnostic,&pixels)&&same_world();
            };
            Raster actual,initial,replay;
            if(!take(actual))return false;
            NativeSceneFeatureMotionPlayer base;
            if(!base.Initialize(additional_features,additional->binding.character,additional_features->Fingerprint())||
                !base.Publish(0.F,[&](auto pose){
                    if(!renderer->SetAdditionalActorPose(additional->id,pose))return false;
                    auto actual=renderer->SnapshotAdditionalActorPublishedPose(additional->id);
                    return actual&&std::ranges::equal(*actual,pose);
                })||
                std::ranges::equal(base.PublishedPose(),*final)||!take(initial))return false;
            if(!renderer->SetAdditionalActorPose(additional->id,*final)||renderer->SnapshotAdditionalActorPublishedPose(additional->id)!=final||
                !take(replay)||replay!=actual||actual.size()!=initial.size())return false;
            std::size_t changed=0,alpha=0;
            for(std::size_t i=0;i<actual.size();++i){
                changed+=actual[i][0]!=initial[i][0]||actual[i][1]!=initial[i][1]||actual[i][2]!=initial[i][2];
                alpha+=actual[i][3]!=initial[i][3];
            }
            const auto sha=[](const Raster& pixels){const auto* p=reinterpret_cast<const std::uint8_t*>(pixels.data());return picosha2::hash256_hex_string(p,p+pixels.size()*sizeof(Pixel));};
            const bool causal=changed>=16&&alpha==0&&same_world();
            const bool restored=restore.Now()&&physics.SimulationTick()==tick&&physics.PlayerFeet()==feet&&
                renderer->SnapshotCharacterPublishedPose()==primary&&world_kernel->Request({{"op","snapshot"}})==world_before;
            if(!restored)std::cerr<<"Scene feature probe did not restore actual camera/peer and frozen world.\n";
            if(!causal||!restored)return false;
            std::cout<<"AdditionalSceneFeatureRaster,"<<additional_features->Fingerprint()<<','<<changed<<','<<alpha<<','<<sha(actual)<<','<<sha(initial)<<','<<sha(replay)<<'\n';
            return true;
        };
        bool ok=false;try{ok=prove();}catch(const std::exception& e){std::cerr<<"Scene feature causal witness: "<<e.what()<<'\n';}
        if(!ok){std::cerr<<"Scene feature same-world actual visible/replay gate failed.\n";physics_ok=false;}
    }
    bool preview_pixels_ok = !preview_probe;
    bool complete_preview=preview_frames==preview_frame_count;
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
    if(operator_stop)complete_preview=operator_escape_queued&&stop_check->same_kernel_snapshot&&
        stop_check->consumed_frames==stop_after_frames&&stop_check->completed_world_steps==stop_after_frames&&preview_frames==stop_after_frames;
#endif
    if (preview_probe && renderer && complete_preview && door_ok && physics_ok && eye_overlay_render_ok)
    {
        // Use the actual runtime renderer and linear viewport output, not the
        // editor view or the legacy door fixture's synthetic pixel probes.
        const bool profile_resolved=profile_headless && renderer->RuntimeSupersampling();
        const auto color=profile_resolved ? profile_resolve_surface->Color() : preview_surface->Color();
        const auto read_width=profile_headless?profile_width:preview_side;
        const auto read_height=profile_headless?profile_height:preview_side;
        const auto read=bgfx::createTexture2D(read_width,read_height,false,1,bgfx::TextureFormat::RGBA8,
            BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
        if (bgfx::isValid(color) && bgfx::isValid(read))
        {
            bgfx::blit(profile_resolved?SceneRenderer::resolve_view+1:SceneRenderer::viewport_view+1,{.handle=read},{.handle=color});
            [[maybe_unused]] auto read_frame=bgfx::frame();
            using Pixel=std::array<std::uint8_t,4>;
            std::vector<Pixel> pixels(std::size_t(read_width)*read_height);
            const auto ready=bgfx::read({.handle=read},pixels.data());
            bool reached=ready!=UINT32_MAX;
#ifdef FATE_NATIVE_COMPOSED_EDITOR_OPERATOR_TEST
            if(operator_stop){
                // bgfx queued reads may legitimately wrap at UINT32_MAX.
                // Keep the CPU destination alive until the actual drain.
                unsigned advances=0;
                while(!fate::npr::TrioReadbackFrameReached(read_frame,ready)){
                    read_frame=bgfx::frame();if(advances<33)++advances;
                }
                reached=advances<=32;
            }
#endif
            if (reached)
            {
                if(!operator_stop)while (bgfx::frame()<ready) {}
                constexpr Pixel clear{0x26,0x34,0x45,0xff};
                const auto visible=std::ranges::count_if(pixels,[clear](const Pixel& px) { return px!=clear; });
                // A dressed scene may fill the whole viewport. Reject flat
                // clears (including the wrong clear color), not the lack of sky.
                const auto anchor=pixels.front();
                const auto varied=std::ranges::count_if(pixels,[anchor](const Pixel& px) {
                    return px[0]!=anchor[0] || px[1]!=anchor[1] || px[2]!=anchor[2];
                });
                preview_pixels_ok=visible>100 && varied>32;
                if (preview_pixels_ok)
                {
                    if (evidence)
                    {
                        const auto* bytes=reinterpret_cast<const std::uint8_t*>(pixels.data());
                        evidence->preview_digest=picosha2::hash256_hex_string(bytes,bytes+pixels.size()*sizeof(Pixel));
                    }
                    if(operator_stop)
                        std::cout<<"Active Editor Preview Stop: "<<preview_frames<<" runtime frames, "<<visible
                                 <<" non-clear pixels; actual Escape consumed before next world step.\n";
                    else std::cout << (editor_preview ? "Doorless Editor Play: " : "Doorless project smoke: ")
                              << preview_frames << " runtime frames, " << visible
                              << " non-clear pixels, Rust kernel started without door entities.\n";
                }
            }
        }
        if (bgfx::isValid(read)) bgfx::destroy(read);
        bgfx::resetView(SceneRenderer::viewport_view);
        bgfx::resetView(SceneRenderer::viewport_view+1);
    }
    // 先释放 GPU 资源和交换链，再销毁 SDL 原生窗口。
#ifdef FATE_NATIVE_EDITOR
    comparison_gui.reset();
    comparison_context.reset();
    bgfx::resetView(comparison_view);
#endif
    if(profile_resolve_surface && bgfx::isValid(profile_resolve_surface->Framebuffer()))bgfx::resetView(SceneRenderer::resolve_view);
    profile_resolve_surface.reset();
    renderer.reset();
    actor_smoke_view.reset();
    preview_surface.reset();
    sprint_pixel_surface.reset();
    face_pixel_surface.reset();
    morph_pixel_surface.reset();
    pose_capture_surface.reset();
    stereo_probe_targets.reset();
    if (probe_resolve_surface && bgfx::isValid(probe_resolve_surface->Framebuffer())) bgfx::resetView(SceneRenderer::resolve_view);
    probe_resolve_surface.reset();
    compare_surface.reset();
    world_kernel.reset();
    bgfx::shutdown();
    quit_sdl();

    if(!eye_overlay_render_ok)
    {
        std::cerr<<"Native eye overlay order submission failed; no legacy blend fallback or partial presentation accepted.\n";
        return EXIT_FAILURE;
    }
    if (!door_ok)
    {
        std::cerr << "Door state, collision, or GPU pose synchronization failed.\n";
        return EXIT_FAILURE;
    }
    if (!preview_pixels_ok)
    {
        std::cerr << "Doorless project did not submit its verified runtime frames.\n";
        return EXIT_FAILURE;
    }
    if (!physics_ok)
    {
        std::cerr << "Jolt could not complete a physics step.\n";
        return EXIT_FAILURE;
    }
    if (mood_probe && mood_cycle!=0)
    {
        std::cerr << "Street mood cycle did not restore base.\n";
        return EXIT_FAILURE;
    }
    if (compare_probe)
    {
        std::cout << "StreetPresentationSummary," << compare_changed << ',' << exact_compare_replay << '\n';
        if (!exact_compare_replay || compare_changed<32 || plain_presentation) return EXIT_FAILURE;
    }
    if (face_probe)
    {
        std::cout << "StreetFaceLayersSummary," << face_samples << ',' << face_positive << ','
                  << face_changes << ',' << face_replay_exact << '\n';
        if (face_samples!=24 || !face_replay_exact || !face_positive) return EXIT_FAILURE;
    }
    if (pose_capture)
    {
        pose_capture_stream.close();
        std::cout << (npc_pose_capture?"SceneNpcPoseCaptureSummary,":"StreetPoseCaptureSummary,") << pose_capture_count << ',' << pose_capture_exact << '\n';
        const auto expected=npc_pose_capture ? npc_pose_capture_frames.size() :
            (pose_capture_prefix ? pose_capture_prefix :
                (pose_capture_all ? static_cast<unsigned>(preview_frame_count) : pose_capture_frames.size()));
        if (!pose_capture_stream || !pose_capture_exact || pose_capture_count!=expected) return EXIT_FAILURE;
    }
    if(stereo_capture)
    {
        stereo_stream.close();
        std::cout<<"StereoPoseCaptureSummary,"<<stereo_frames<<','<<stereo_exact<<'\n';
        if(!stereo_stream || !stereo_exact || stereo_frames!=2U*pose_capture_frames.size())return EXIT_FAILURE;
    }
    if (morph_probe)
    {
        std::cout << "StreetCameraMorphSummary," << morph_samples << ',' << morph_positive << ','
                  << morph_replay_exact << '\n';
        if (sequence_flag)
        {
            sequence_on.close(); sequence_off.close();
            if (!sequence_on || !sequence_off)
            {
                std::cerr << "Morph sequence could not be written completely.\n";
                return EXIT_FAILURE;
            }
        }
        if (morph_samples!=(hd_morph ? hd_frames.size() : 96U) || !morph_replay_exact || (morph_mode=="bound")!=(morph_positive>0))
            return EXIT_FAILURE;
    }
    if (idle_air_probe)
    {
        std::cout << "StreetIdleAirSummary," << observed_states[0] << ',' << observed_states[1] << ','
                  << observed_states[2] << ',' << observed_blend << ',' << observed_player_jump
                  << ',' << observed_player_landing << '\n';
        if (!observed_states[0] || !observed_states[1] || !observed_states[2] ||
            !observed_blend || !observed_player_jump || !observed_player_landing)
            return EXIT_FAILURE;
    }
    if (smoke_test && locomotion && player_actor)
    {
        std::cout << "Player locomotion idle/move/air frames: "
                  << observed_states[0] << '/' << observed_states[1] << '/' << observed_states[2]
                  << "; blended=" << observed_blend << ", actual jump/land=" << observed_player_jump
                  << '/' << observed_player_landing << ", native actor-view frames=" << actor_frames << '\n';
        std::cout << "Native pose exposure: published=" << smoke_pose_publications
                  << "; frames=" << smoke_frames << "; input-camera-motion-trace=" << smoke_motion_trace << '\n';
        if (spring_enabled)
            std::cout<<"Native secondary springs: links="<<spring_pose.LinkCount()<<"; ticks="<<smoke_spring_ticks
                     <<"; reactions="<<smoke_spring_reactions<<"; fallback-links="<<smoke_spring_fallbacks<<'\n';
        if (!observed_states[0] || !observed_states[1] || !observed_states[2] || !observed_blend ||
            !observed_player_jump || !observed_player_landing ||
            (headless_smoke && actor_frames != static_cast<unsigned>(smoke_frames)))
            return EXIT_FAILURE;
    }
    if ((smoke_test || npc_cloth_probe) && scene_navigation)
    {
        const auto navigation=physics.ReadNavigator(NativeActorMotionRegistry::PrimaryId);
        if(!navigation)return EXIT_FAILURE;
        const auto end=navigation->feet;
        const auto expected = *project->character_route_goal;
        const auto remaining = std::hypot(end[0]-expected[0],end[2]-expected[2]);
        const auto routed_frames=preview_probe?static_cast<unsigned>(preview_frames):actor_frames;
        const auto expected_frames=preview_probe?static_cast<unsigned>(preview_frame_count):static_cast<unsigned>(smoke_frames);
        std::cout << "Scene navigator: arrived=" << navigation->arrived << ", remaining=" << remaining
            << " m, travelled=" << navigation_travel_m << " m, largest step=" << navigation_largest_step
            << " m, z range=" << route_min_z << '/' << route_max_z << ", native actor-view frames=" << routed_frames << '\n';
        std::cout<<"SceneNavigatorLocalDetours,"<<navigation->detours<<'\n';
        if (locomotion)
            std::cout << "Scene navigator animation walk and idle after arrival: " << navigator_walk_animation
                << '/' << navigator_idle_animation << '\n';
        if (!navigation->arrived || remaining > 0.25F || navigation_largest_step > 0.05F ||
            (locomotion && (!navigator_walk_animation || !navigator_idle_animation)) ||
            (headless_smoke && routed_frames!=expected_frames)) return EXIT_FAILURE;
    }
    if (sprint_probe)
    {
        const auto accepted=physics.PlayerSprintSequence();
        std::cout << "Native player sprint: key-edges=" << sprint_key_edges << "; accepted=" << accepted
            << "; cues=" << sprint_cues << "; drawable=" << sprint_drawable << "; held=" << sprint_held
            << "; expired=" << sprint_expired << "; effect-only pixels=" << sprint_pixels << '\n';
        if (street_sprint_probe && !inject_street_sprint)
        {
            if (sprint_key_edges || accepted || sprint_cues || sprint_drawable || sprint_held || sprint_expired ||
                sprint_pixels) return EXIT_FAILURE;
        }
        else if (sprint_key_edges!=1 || accepted!=1 || sprint_cues!=1 || !sprint_drawable || !sprint_expired ||
            (project->character_pose_hz==12 && !sprint_held)) return EXIT_FAILURE;
        else if (sprint_crop_control)
        {
            if (sprint_pixels || sprint_crop_verified!=sprint_drawable) return EXIT_FAILURE;
            std::cout << "Street smear fully clipped on all " << sprint_crop_verified << " drawable frames.\n";
        }
        else if (!sprint_pixels)
        {
            // A true face close-up may crop the streak or correctly hide
            // it behind depth. Every invisible drawable needs positive
            // per-frame proof; normal lenses still require visible smear.
            if (!face_optics || sprint_crop_verified+sprint_depth_verified!=sprint_drawable) return EXIT_FAILURE;
            if (!sprint_depth_verified)
                std::cout << "Street face lens fully cropped smear on all " << sprint_crop_verified << " drawable frames.\n";
            else
                std::cout << "Street face lens verified smear: " << sprint_crop_verified << " cropped, "
                          << sprint_depth_verified << " depth-occluded; production depth restored.\n";
        }
    }
    if (sprint_pose_probe)
    {
        std::cout << "Native sprint pose: publications=" << sprint_pose_publications
            << "; pose-only pixels=" << sprint_pose_pixels << '\n';
        if (!sprint_pose_publications || !sprint_pose_pixels) return EXIT_FAILURE;
    }
    if (smoke_test && sprint_ribbon)
        std::cout << "Native sprint ribbon geometry: cues=" << ribbon_cues
                  << "; strip-frames=" << ribbon_strip_frames << '\n';
    if (ribbon_probe)
    {
        const auto accepted=physics.PlayerSprintSequence();
        std::cout<<"Native player ribbon A/B: key-edges="<<sprint_key_edges<<"; accepted="<<accepted
            <<"; cues="<<ribbon_cues<<"; strip-frames="<<ribbon_strip_frames
            <<"; expired="<<ribbon_expired<<"; effect-only pixels="<<ribbon_pixels<<'\n';
        if (ribbon_sprint_probe)
        {
            if (sprint_key_edges!=1 || accepted!=1 || ribbon_cues!=1 ||
                !ribbon_strip_frames || !ribbon_expired || !ribbon_pixels) return EXIT_FAILURE;
        }
        else if (sprint_key_edges || accepted || ribbon_cues || ribbon_strip_frames || ribbon_pixels)
            return EXIT_FAILURE;
    }
    if (practice_probe)
        std::cout<<"Native practice contact: key-edges="<<practice_key_edges<<"; cues="<<practice_cues
                 <<"; tick="<<observed_practice_tick<<"; held="<<practice_held<<'\n';
    if (practice_probe && practice->impact_strength>0.F)
        std::cout<<"Native impact frame: active="<<impact_frames<<"; desaturated-pixels="<<impact_pixels
                 <<"; repeat-identical="<<static_cast<unsigned>(impact_restored)<<'\n';
    if (hitstop_probe)
    {
        std::cout << "Native actor hitstop: held=" << hitstop_held_frames
            << "; resume-publications=" << hitstop_resume_publications << '\n';
        if (hitstop_held_frames!=6 || !hitstop_resume_publications) return EXIT_FAILURE;
    }
    if (smoke_test && clip_hitstop)
        std::cout << "Native clip hitstop: cues=" << clip_hitstop_cues << "; held=" << clip_hitstop_holds
            << "; published=" << clip_hitstop_publications << "; actor-view frames=" << actor_frames
            << "; spring-ticks=" << smoke_spring_ticks << "; spring-fallbacks=" << smoke_spring_fallbacks << '\n';
    if (smoke_test && clip_smear)
        std::cout << "Native clip smear: cues=" << smoke_smear_cues << "; drawable=" << smoke_smear_drawable
            << "; held=" << smoke_smear_held << "; actor-view frames=" << actor_frames << '\n';
    if (smoke_test && smoke_frames != smoke_frame_count)
    {
        std::cerr << "GPU smoke test exited before submitting all frames.\n";
        return EXIT_FAILURE;
    }
    if (smoke_test)
    {
        if (!physics.ProbeReachedFloor())
        {
            std::cerr << "Jolt collision probe did not settle on the floor.\n";
            return EXIT_FAILURE;
        }
        if (!audio.VerifyOfflineMix())
        {
            std::cerr << "miniaudio stereo mix did not produce the expected PCM signal.\n";
            return EXIT_FAILURE;
        }
        const bool navigation_ok = geometry
            ? VerifyNavigationDetour(geometry->CollisionPositions(), geometry->CollisionTriangles())
            : VerifyNavigationDetour();
        if (!navigation_ok)
        {
            std::cerr << "Recast/Detour navigation probe did not route around the gap.\n";
            return EXIT_FAILURE;
        }
        if (!VerifyAnimationPose())
        {
            std::cerr << "ozz-animation did not produce the expected blended joint pose.\n";
            return EXIT_FAILURE;
        }
        if (!pixels_verified)
        {
            std::cerr << "GPU readback did not match the expected geometry or Anime Ramp colors.\n";
            return EXIT_FAILURE;
        }
        if (geometry)
        {
            std::cout << "GPU readback verified the GLB floor and open gap pixels.\n";
            if (ramp)
            {
                std::cout << "GPU readback matched two Fate Anime Ramp bands and verified the outline toggle.\n";
            }
            if (project)
            {
                std::cout << "Closed and open door poses verified by GPU pixels and Jolt passage queries.\n";
                if (has_player)
                {
                    std::cout << "Player jumped, stopped at the closed door, then passed it after opening.\n"
                                 "Perspective GPU readback verified the tracked player.\n";
                }
            }
        }
        std::cout << "ozz-animation sampled, blended, and propagated the joint pose.\n";
        std::cout << "Recast/Detour found a route around the gap.\n";
        std::cout << "miniaudio produced a finite, nonzero stereo PCM mix.\n";
        std::cout << "Jolt collision probe settled on the floor.\n";
        std::cout << "GPU smoke test submitted " << smoke_frames << " frames.\n";
    }
    if(hand_probe){
        std::cout<<"HandGarmentSurfaceAudit,"<<hand_probe_frames<<','<<hand_probe_peak<<','<<hand_probe_ok<<'\n';
        if(!hand_probe_ok||hand_probe_frames!=static_cast<unsigned>(preview_frame_count)||(hand_probe_strict&&hand_probe_peak))return EXIT_FAILURE;
    }
    if(peer_garment_audit_flag)
    {
        const bool complete=peer_audit_frames==static_cast<unsigned>(preview_frame_count);
        const bool clear=peer_audit->mode!=fate::npr::PeerGarmentAuditMode::Clear||peer_audit_peak==0;
        const bool positive=!peer_audit->positive_control||(peer_positive_cases>=32&&peer_positive_detected[0]&&peer_positive_detected[1]);
        std::cout<<"PeerGarmentAuditSummary,"<<peer_audit_frames<<','<<peer_audit_peak<<','<<complete<<','<<clear<<','<<positive<<'\n';
        if(!complete||!clear||!positive)return EXIT_FAILURE;
    }
#ifdef FATE_NATIVE_EDITOR
    if(presented_skin&&!presented_skin->Finish(static_cast<unsigned>(preview_frames)))return EXIT_FAILURE;
    if(reviewed_sole&&!reviewed_sole->Finish(static_cast<unsigned>(preview_frames)))return EXIT_FAILURE;
    if(original_hand_roots)
    {
        const bool complete=original_hand_frames==168&&preview_frames==168&&
            original_hand_rows==168*2*original_hand_slots;
        std::cout<<"OriginalHandGarmentAuditSummary,"<<original_hand_frames<<','<<original_hand_rows<<','
            <<original_hand_peak<<','<<complete<<','<<(complete&&original_hand_peak==0)<<'\n';
        // Preserve complete actual geometric rejection evidence (nonzero
        // intersection count) for the separate strict offline QA gate.
        // Structural measurement failures cannot return success.
        if(!complete)return EXIT_FAILURE;
    }
#endif
    if (!paired_smoke_ok) return EXIT_FAILURE;
    std::cout << "Fate Native Room GPU bootstrap exited cleanly.\n";
    return EXIT_SUCCESS;
}
