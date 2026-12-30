#include "physics_world.h"
#include "player_camera.h"
#include "scene_geometry.h"
#include <SDL3/SDL.h>

#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>
#include <vector>

namespace
{
void Wheel(PlayerCamera& camera,float amount,SDL_MouseWheelDirection direction=SDL_MOUSEWHEEL_NORMAL)
{
    SDL_Event wheel{};
    wheel.type=SDL_EVENT_MOUSE_WHEEL;
    wheel.wheel.y=amount;
    wheel.wheel.direction=direction;
    camera.HandleEvent(wheel);
}

void Drag(PlayerCamera& camera,float horizontal,SDL_MouseButtonFlags buttons,float vertical=0.F)
{
    SDL_Event drag{};
    drag.type=SDL_EVENT_MOUSE_MOTION;
    drag.motion.xrel=horizontal;
    drag.motion.yrel=vertical;
    drag.motion.state=buttons;
    camera.HandleEvent(drag);
}

void Press(PlayerCamera& camera,SDL_Keycode key,bool repeat=false)
{
    SDL_Event event{};
    event.type=SDL_EVENT_KEY_DOWN;
    event.key.key=key;
    event.key.repeat=repeat;
    camera.HandleEvent(event);
}

float BoomLength(const CameraPlacement& camera)
{
    return std::hypot(camera.eye[0]-camera.target[0],camera.eye[1]-camera.target[1],camera.eye[2]-camera.target[2]);
}

struct MotionRow
{
    std::array<float,3> feet;
    float speed;
    bool grounded;
    bool operator==(const MotionRow&) const = default;
};

bool RunOrbit(const SceneGeometry& floor,bool orbit,std::vector<MotionRow>& rows,
    PlayerCamera::ReviewLens lens=PlayerCamera::ReviewLens::None)
{
    PhysicsWorld world;
    if (!world.AddPlayer(floor,{0,.05F,0})) return false;
    PlayerCamera camera;
    if (orbit) Wheel(camera,100.F);
    auto previous=camera.Place(world,lens);
    double swept=0;
    unsigned grounded_running=0;
    constexpr double round=2*std::numbers::pi;
    for (int frame=0;frame<148;++frame)
    {
        // World-space drive is deliberate: keyboard movement remains camera-relative.
        const bool run=frame>=12 && frame<132;
        world.SetPlayerInput(run ? -1.F : 0.F,0.F,false);
        if (orbit && frame==16)
        {
            const auto baseline=camera.Place(world);
            Drag(camera,500.F,0);
            if (camera.Place(world).eye!=baseline.eye) return false;
        }
        if (orbit && frame>=24 && frame<120) Drag(camera,10.F,SDL_BUTTON_RMASK);
        if (!world.Advance(PhysicsWorld::fixed_step)) return false;
        const auto position=world.PlayerFeet();
        const auto motion=world.ReadPlayerMotion();
        const auto speed=std::hypot(motion.world_x,motion.world_z);
        rows.push_back({position,speed,motion.grounded});
        const auto ordinary=camera.Place(world);
        const auto placed=camera.Place(world,lens);
        const auto unchanged=camera.Place(world);
        if (ordinary.eye!=unchanged.eye || ordinary.target!=unchanged.target || ordinary.follow!=unchanged.follow)
            return false;
        const auto angle=[](const CameraPlacement& p) {
            return std::atan2(p.target[0]-p.eye[0],p.target[2]-p.eye[2]);
        };
        const auto step=std::remainder(angle(placed)-angle(previous),round);
        if (!placed.follow || !std::isfinite(step) || std::abs(step)>.10) return false;
        if (frame>=24 && frame<120)
        {
            if (orbit ? step<.05 : std::abs(step)>1e-5) return false;
            grounded_running+=motion.grounded && speed>2.F;
            swept+=step;
        }
        if (orbit)
        {
            const bool review=lens!=PlayerCamera::ReviewLens::None;
            const auto pitch=std::asin((placed.eye[1]-placed.target[1])/BoomLength(placed));
            const float expected_pitch=lens==PlayerCamera::ReviewLens::LowAngle ?
                -12.F*std::numbers::pi_v<float>/180.F : review ? 0.F : .47F;
            if (std::abs(BoomLength(placed)-(review ? .56F : .95F))>1e-4F ||
                std::abs(placed.target[1]-position[1]-(review ? 1.50F : 1.48F))>1e-4F ||
                std::abs(pitch-expected_pitch)>1e-4F) return false;
        }
        previous=placed;
    }
    std::cout<<"Measured orbit: "<<(swept*180/std::numbers::pi)<<" degrees across "<<grounded_running
        <<" grounded moving frames.\n";
    return grounded_running==96 && (orbit ? swept>round && swept<round+.6 : std::abs(swept)<1e-4);
}
}

int CheckOcclusion(const SceneGeometry& floor)
{
    PhysicsWorld world;
    if (!world.AddPlayer(floor,{0,.05F,0}) || !world.SetDoorPose({{0,1,3.F},0.F})) return 1;
    PlayerCamera camera;
    const auto wide=camera.Place(world);
    const auto initial=world.CapturePlayerCheckpoint(0);
    if (std::abs(wide.target[2]-initial.feet[2]-.7F)>1e-5F) return 2;
    if (!world.SetDoorPose({{0,1,.45F},0.F})) return 3;
    const float hit=world.CameraBoomFraction({initial.feet[0],initial.feet[1]+1.F,initial.feet[2]},
        {0.F,0.F,.7F});
    if (!(hit>0.F && hit<1.F)) return 4;
    const auto close=camera.Place(world);
    if (close.target[2]>=initial.feet[2]+.7F*hit ||
        close.target[2]<initial.feet[2] || close.eye[2]>=close.target[2]) return 5;
    if (!world.SetDoorPose({{2,1,.45F},0.F})) return 6;
    const auto restored=camera.Place(world);
    const auto after=world.CapturePlayerCheckpoint(0);
    if (restored.eye!=wide.eye || restored.target!=wide.target ||
        after.feet!=initial.feet || after.velocity!=initial.velocity) return 7;
    std::cout<<"Camera target stayed in front of the door; moving the door restored the exact open-space camera without moving the player.\n";
    Wheel(camera,100.F);
    const auto near=camera.Place(world);
    if (std::abs(BoomLength(near)-.95F)>1e-4F || near.target[2]!=initial.feet[2]) return 8;
    Wheel(camera,std::numeric_limits<float>::quiet_NaN());
    if (camera.Place(world).eye!=near.eye) return 9;
    Wheel(camera,100.F,SDL_MOUSEWHEEL_FLIPPED);
    if (std::abs(BoomLength(camera.Place(world))-7.2F)>1e-4F) return 10;

    PlayerCamera close_probe;
    Wheel(close_probe,100.F);
    if (!world.SetDoorPose({{-.6F,1.F,-.5F},0.F})) return 11;
    const auto obstructed=close_probe.Place(world);
    if (!(BoomLength(obstructed)<.95F && BoomLength(obstructed)>0.F) ||
        obstructed.target!=near.target) return 12;
    return 0;
}


int CheckPlayableInspection(const SceneGeometry& floor)
{
    PhysicsWorld world;
    if (!world.AddPlayer(floor,{0,.05F,0})) return 1;
    PlayerCamera camera;
    Wheel(camera,5.F);
    Drag(camera,0.F,SDL_BUTTON_RMASK,19.F);
    const auto ordinary=camera.Place(world);
    const auto before=world.CapturePlayerCheckpoint(0);
    Press(camera,SDLK_V,true);
    if (camera.FaceInspection()) return 2;
    Press(camera,SDLK_V);
    if (!camera.FaceInspection()) return 3;
    const auto level=camera.Place(world);
    const auto review=camera.Place(world,PlayerCamera::ReviewLens::EyeLevel);
    if (level.eye!=review.eye || level.target!=review.target || level.eye[1]!=level.target[1]) return 4;
    Press(camera,SDLK_V,true);
    if (!camera.FaceInspection()) return 5;
    Drag(camera,0.F,0,-35.F);
    if (camera.Place(world).eye!=level.eye) return 6;
    Drag(camera,0.F,SDL_BUTTON_RMASK,-12.F*std::numbers::pi_v<float>/180.F/.006F);
    const auto low=camera.Place(world);
    const auto low_review=camera.Place(world,PlayerCamera::ReviewLens::LowAngle);
    for (std::size_t i=0;i<low.eye.size();++i)
        if (std::abs(low.eye[i]-low_review.eye[i])>1e-5F || low.target[i]!=low_review.target[i]) return 7;
    Wheel(camera,100.F);
    if (std::abs(BoomLength(camera.Place(world))-.42F)>1e-5F) return 8;
    Wheel(camera,-100.F);
    if (std::abs(BoomLength(camera.Place(world))-1.10F)>1e-5F) return 9;
    if (!world.SetDoorPose({{-.6F,1.F,-.5F},0.F})) return 10;
    const auto occluded=camera.Place(world);
    if (!(BoomLength(occluded)<1.10F && BoomLength(occluded)>0.F) || occluded.target!=low.target) return 11;
    if (!world.SetDoorPose({{4.F,1.F,-.5F},0.F})) return 12;
    Press(camera,SDLK_V);
    const auto after=camera.Place(world);
    if (camera.FaceInspection() || after.eye!=ordinary.eye || after.target!=ordinary.target) return 13;
    const auto checkpoint=world.CapturePlayerCheckpoint(0);
    if (checkpoint.feet!=before.feet || checkpoint.velocity!=before.velocity) return 14;
    Press(camera,SDLK_C);
    Press(camera,SDLK_V);
    if (camera.FaceInspection() || camera.Place(world).follow) return 15;
    std::cout<<"V switches to the proven face lens, supports a low angle and a blocking wall, then restores the exact prior gameplay lens.\n";
    return 0;
}

int CheckPeerClearance(const SceneGeometry& floor)
{
    NavigationMesh mesh;
    PhysicsWorld world;
    if(!mesh.Bake(floor.CollisionPositions(),floor.CollisionTriangles())||
        !world.AddPlayer(floor,{0,.05F,0})||
        !world.AddNavigator("peer",floor,mesh,{0,.05F,-1.3F},{0,.05F,-3.F}))return 71;
    FollowCameraSettings settings{0,11.F,3.6F};
    PlayerCamera legacy(settings);
    const auto legacy_shot=legacy.Place(world);
    settings.avoid_peer_obstruction=true;
    PlayerCamera camera(settings);
    const auto feet_before=world.PlayerFeet(),peer_before=world.NavigatorFeet();
    const auto clipped=camera.Place(world);
    if(!(BoomLength(clipped)+.2F<BoomLength(legacy_shot))||clipped.target!=legacy_shot.target)return 72;
    const std::array<float,3> remaining{clipped.eye[0]-clipped.target[0],clipped.eye[1]-clipped.target[1],clipped.eye[2]-clipped.target[2]};
    if(world.CameraPeerFraction(clipped.target,remaining)!=1.F ||
        world.PlayerFeet()!=feet_before || world.NavigatorFeet()!=peer_before)return 73;
    Drag(camera,std::numbers::pi_v<float>/.007F,SDL_BUTTON_RMASK);
    Drag(legacy,std::numbers::pi_v<float>/.007F,SDL_BUTTON_RMASK);
    const auto away=camera.Place(world),original=legacy.Place(world);
    if(away.eye!=original.eye||away.target!=original.target)return 74;
    std::cout<<"Actual routed actor clips follow boom without moving either role; opposite free orbit is exact.\n";
    return 0;
}

int main()
{
    SceneGeometry floor;
    floor.positions={-10,0,-10,-10,0,10,10,0,-10,10,0,10};
    floor.triangles={0,1,2,1,3,2};
    const int peer=CheckPeerClearance(floor);
    if(peer)return peer;
    const int occlusion=CheckOcclusion(floor);
    if (occlusion) return occlusion;
    std::vector<MotionRow> fixed, orbit, eye, low;
    if (!RunOrbit(floor,false,fixed) || !RunOrbit(floor,true,orbit)) return 13;
    if (orbit!=fixed || orbit.back().speed>.01F || orbit.front().feet[0]-orbit.back().feet[0]<3.F) return 14;
    if (!RunOrbit(floor,true,eye,PlayerCamera::ReviewLens::EyeLevel) ||
        !RunOrbit(floor,true,low,PlayerCamera::ReviewLens::LowAngle) || eye!=fixed || low!=fixed) return 15;
    std::cout<<"Fixed, ordinary close-up, and both face-review orbits share every Jolt motion row and stop.\n";
    PhysicsWorld authored_world;
    if (!authored_world.AddPlayer(floor,{0,.05F,0})) return 40;
    const PlayerCamera old_default;
    const PlayerCamera absent(std::nullopt);
    if (old_default.Place(authored_world).eye!=absent.Place(authored_world).eye ||
        old_default.Place(authored_world).target!=absent.Place(authored_world).target) return 41;
    PlayerCamera authored(FollowCameraSettings{90.F,11.F,3.6F});
    const auto shot=authored.Place(authored_world);
    const auto expected_pitch=11.F*FollowCameraSettings::rad;
    if (std::abs(BoomLength(shot)-3.6F)>1e-4F ||
        std::abs(std::asin((shot.eye[1]-shot.target[1])/BoomLength(shot))-expected_pitch)>1e-4F ||
        std::abs(shot.target[2]-shot.eye[2])>1e-4F || shot.eye[0]>=shot.target[0]) return 42;
    Press(authored,SDLK_V);
    if (!authored.FaceInspection() || std::abs(BoomLength(authored.Place(authored_world))-.56F)>1e-4F) return 43;
    Press(authored,SDLK_V);
    if (authored.Place(authored_world).eye!=shot.eye || authored.Place(authored_world).target!=shot.target) return 44;
    Wheel(authored,100.F);
    if (std::abs(BoomLength(authored.Place(authored_world))-.95F)>1e-4F) return 45;
    Wheel(authored,-100.F);
    if (std::abs(BoomLength(authored.Place(authored_world))-7.2F)>1e-4F) return 46;
    const PlayerCamera taller(FollowCameraSettings{0.F,11.F,3.6F,1.75F});
    const PlayerCamera same_ordinary(FollowCameraSettings{0.F,11.F,3.6F});
    if (taller.Place(authored_world).eye!=same_ordinary.Place(authored_world).eye ||
        taller.Place(authored_world).target!=same_ordinary.Place(authored_world).target) return 47;
    for (const auto lens:{PlayerCamera::ReviewLens::EyeLevel,PlayerCamera::ReviewLens::LowAngle})
    {
        const auto tall=taller.Place(authored_world,lens),standard=same_ordinary.Place(authored_world,lens);
        if (std::abs(tall.target[1]-authored_world.PlayerFeet()[1]-1.75F)>1e-5F ||
            std::abs(tall.target[1]-standard.target[1]-.25F)>1e-5F ||
            std::abs(BoomLength(tall)-BoomLength(standard))>1e-5F) return 48;
    }
    FollowCameraSettings portrait{0.F,11.F,2.4F,1.75F};
    portrait.body_framing=FollowCameraSettings::BodyFraming{.90F,0.F};
    if (!portrait.Valid()) return 49;
    PlayerCamera body_camera(portrait);
    const auto initial_body=body_camera.Place(authored_world);
    const auto body_feet=authored_world.PlayerFeet();
    if (std::abs(BoomLength(initial_body)-2.4F)>1e-5F ||
        std::abs(initial_body.target[1]-body_feet[1]-.9F)>1e-5F ||
        initial_body.target[0]!=body_feet[0] || initial_body.target[2]!=body_feet[2]) return 50;
    Press(body_camera,SDLK_V);
    const auto face_body=body_camera.Place(authored_world);
    if (std::abs(face_body.target[1]-body_feet[1]-1.75F)>1e-5F ||
        std::abs(BoomLength(face_body)-.56F)>1e-5F) return 51;
    Press(body_camera,SDLK_V);
    if (body_camera.Place(authored_world).eye!=initial_body.eye ||
        body_camera.Place(authored_world).target!=initial_body.target) return 52;
    Wheel(body_camera,100.F);
    const auto zoom_body=body_camera.Place(authored_world);
    if (std::abs(BoomLength(zoom_body)-.95F)>1e-5F ||
        std::abs(zoom_body.target[1]-body_feet[1]-1.73F)>1e-5F) return 53;
    Wheel(body_camera,-100.F);
    const auto wide_body=body_camera.Place(authored_world);
    if (std::abs(BoomLength(wide_body)-7.2F)>1e-5F ||
        std::abs(wide_body.target[1]-body_feet[1]-.9F)>1e-5F) return 54;
    auto invalid_body=portrait;
    invalid_body.boom_meters=.95F;
    if (invalid_body.Valid()) return 55;
    invalid_body=portrait; invalid_body.body_framing->lead_meters=-.1F;
    if (invalid_body.Valid()) return 56;
    invalid_body=portrait; invalid_body.body_framing->focus_height_meters=std::numeric_limits<float>::quiet_NaN();
    if (invalid_body.Valid()) return 57;
    std::cout<<"Custom body target, exact V restoration, near face transition and wide framing passed.\n";
    std::cout<<"Authored 90-degree / 11-degree lens, default, V restore, zoom bounds and independent face focus height passed.\n";
    const int inspection=CheckPlayableInspection(floor);
    if (inspection)
    {
        std::cerr<<"Playable face inspection check failed: "<<inspection<<'\n';
        return 20+inspection;
    }
}
