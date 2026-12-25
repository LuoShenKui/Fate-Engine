#include "native_motion_smear.h"
#include "native_smear_attachment.h"

#include <cmath>
#include <iostream>
#include <limits>

int main()
{
    NativeMotionSmear gate;
    constexpr SmearActionProfile profile{.19F,4.F,.025F,.25F,1.5F};
    if (gate.Publish(0,{0,0,0}) || gate.Publish(.05,{1,0,0})) return 1; // not an action
    if (!gate.BeginAction(.05,profile) || gate.BeginAction(.049,profile) || gate.Publish(.10,{1.01F,0,0}) ||
        gate.Publish(.10,{1.40F,0,0})) return 2; // insufficient motion / same exposure
    const auto trail=gate.Publish(.15,{1.51F,0,0});
    if (!trail || std::abs((*trail)[0]+.25F)>1e-6F || (*trail)[1]!=0 || (*trail)[2]!=0) return 3;
    if (gate.Publish(.25,{2.0F,0,0})) return 4; // action expired
    if (!gate.BeginAction(.26,profile) ||
        gate.Publish(.30,{20,0,0}) || gate.Publish(.31,{20.5F,0,0})) return 5; // teleport cancels cue
    if (!gate.BeginAction(.32,profile)) return 6;
    gate.ResetDiscontinuity(); // camera cut/scene switch explicitly resets; motion alone cannot re-arm.
    if (gate.Publish(.34,{20.7F,0,0}) || gate.Publish(.38,{21.2F,0,0})) return 7;
    auto invalid=profile;
    invalid.shutter_seconds=std::numeric_limits<float>::infinity();
    if (gate.BeginAction(.4,invalid) || !gate.BeginAction(.67,profile) ||
        gate.Publish(.68,{21.7F,0,0})) return 8; // expired prior pose history
    const auto renewed=gate.Publish(.73,{21.7F,.30F,0});
    if (!renewed || std::abs((*renewed)[1]+.15F)>1e-5F) return 9;
    if (gate.Publish(.70,{22,0,0}) || gate.Publish(.74,{22.1F,0,0})) return 10; // timeline rollback
    // In the original glTF matrix order: local offset, published bone, then actor placement.
    constexpr CharacterMatrix identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    constexpr CharacterMatrix actor{0,0,-1,0,0,1,0,0,1,0,0,0,10,2,4,1};
    SkinnedCharacter rig;
    rig.node_names={"Pelvis","Hand.R"};
    rig.bind_world={identity,identity};
    NativeSmearAttachment attachment;
    if (!attachment.Bind(rig,"Hand.R",{1,0,0})) return 11;
    auto pose=rig.bind_world;
    pose[1][13]=2.F;
    const auto a=attachment.WorldPoint(pose,actor);
    if (!a || *a!=NativeMotionSmear::V{10,4,3}) return 12;
    gate.ResetDiscontinuity();
    if (gate.Publish(1.0,*a) || !gate.BeginAction(1.01,profile) ||
        gate.Publish(1.03,*attachment.WorldPoint(pose,actor))) return 13; // actor idle
    pose[1][12]=.6F;
    const auto b=attachment.WorldPoint(pose,actor);
    if (!b) return 14;
    const auto limb_only=gate.Publish(1.08,*b);
    if (!limb_only || (*limb_only)[0]!=0.F || (*limb_only)[1]!=0.F || (*limb_only)[2]!=.25F) return 15;
    pose[1][15]=0.F;
    if (attachment.WorldPoint(pose,actor) ||
        attachment.WorldPoint(std::span<const CharacterMatrix>{pose}.first(1),actor)) return 16;
    rig.node_names[0]="Hand.R";
    if (attachment.Bind(rig,"Hand.R") || attachment.WorldPoint(rig.bind_world,actor) ||
        attachment.Bind(rig,"missing") || attachment.Bind(rig,"")) return 17;
    // Presentation holds one shape, not fifty synthetic motion samples per second.
    NativeSmearExposure exposure;
    rig.node_names[0]="Pelvis";
    pose[1]=identity;
    if (exposure.BeginAction(0,profile) || !exposure.Bind(rig,"Pelvis")) return 18;
    exposure.Publish(1.0,pose,actor);
    if (!exposure.BeginAction(1.01,profile) || exposure.BeginAction(1.02,profile)) return 19;
    pose[0][12]=1.F;
    exposure.Publish(1.08,pose,actor);
    const auto first=exposure.Visible(1.08);
    if (!first || first->origin!=NativeMotionSmear::V{10,2,3} ||
        first->tail!=NativeMotionSmear::V{10,2,3.25F}) return 20;
    pose[0][12]=2.F;
    exposure.Publish(1.08,pose,actor); // repeated paint frame, different caller input cannot overwrite
    const auto held=exposure.Visible(1.13);
    if (!held || held->origin!=first->origin || held->tail!=first->tail ||
        exposure.Visible(1.201) || exposure.Visible(1.079)) return 21;
    exposure.Reset(); // explicit cut/reload
    exposure.Publish(2.0,pose,actor);
    pose[0][12]=3.F;
    exposure.Publish(2.08,pose,actor);
    if (exposure.Visible(2.08)) return 22;
    if (!exposure.BeginAction(2.09,profile)) return 23;
    pose[0][15]=0.F;
    exposure.Publish(2.10,pose,actor); // lost/incompatible rig, do not re-arm on recovery
    pose[0][15]=1.F;
    exposure.Publish(2.11,pose,actor);
    pose[0][12]=4.F;
    exposure.Publish(2.16,pose,actor);
    if (exposure.Visible(2.16)) return 24;
    const auto first_marker=SmearClipMarkerCrossing(.21,.31,1.0,.30);
    const auto repeated=SmearClipMarkerCrossing(1.22,1.31,1.0,.30);
    if (!first_marker || !repeated || std::abs(*first_marker-.30)>1e-9 ||
        std::abs(*repeated-1.30)>1e-9 || SmearClipMarkerCrossing(.30,.31,1.0,.30) ||
        SmearClipMarkerCrossing(.31,.31,1.0,.30) || SmearClipMarkerCrossing(1.10,.31,1.0,.30) ||
        SmearClipMarkerCrossing(.5,1.31,1.0,.30) || SmearClipMarkerCrossing(.29,.31,1.0,0)) return 25;
    std::cout<<"smear gate: explicit cue, low/fast speed, held pose, clamped direction, timeout/cut/teleport/rollback, rig attachments, held exposure and authored clip marker all passed\n";
}
