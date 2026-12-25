#pragma once
#include "native_heading_turn.h"

struct NativePlayerTurnDriveProfile
{
    float rate_degrees_per_second{};
    float hold_angle_degrees=90.F;
    float release_angle_degrees=15.F;
    bool operator==(const NativePlayerTurnDriveProfile&)const=default;
    bool Valid()const
    {
        return NativeHeadingTurn::ValidRate(rate_degrees_per_second)&&
            std::isfinite(hold_angle_degrees)&&hold_angle_degrees>=60.F&&hold_angle_degrees<=135.F&&
            std::isfinite(release_angle_degrees)&&release_angle_degrees>=0.F&&release_angle_degrees<=45.F&&
            release_angle_degrees<hold_angle_degrees;
    }
};

// Input-facing and horizontal drive advance together at the 60 Hz gameplay
// tick. The pivot is an explicit, opt-in locomotion phase: no backward skating
// at full run velocity while the character is still facing the other way.
// Jump/sprint keep their existing velocity and collision policies.
struct NativePlayerTurnDriveSample
{
    float heading_yaw{},target_yaw{},drive_scale=1.F;
    bool pivoting{},input_active{};
};
class NativePlayerTurnDrive
{
public:
    bool Configure(NativePlayerTurnDriveProfile p,float initial_world_yaw)
    {
        if(!p.Valid()||!std::isfinite(initial_world_yaw))return false;
        profile_=p;spawn_yaw_=initial_world_yaw;Reset(initial_world_yaw);return true;
    }
    void Reset(float world_yaw)
    {
        heading_.Reset(world_yaw);
        sample_={world_yaw,world_yaw,1.F,false,false};
    }
    void ResetSpawn(){Reset(spawn_yaw_);}
    bool Step(float input_x,float input_z,float delta,bool grounded,bool action_bypass)
    {
        if(!profile_.Valid()||!std::isfinite(input_x)||!std::isfinite(input_z))return false;
        const float length=std::hypot(input_x,input_z);
        std::optional<float> desired;
        if(length>.08F)desired=std::atan2(input_x,input_z); // world +Z forward, +X positive yaw
        if(!heading_.Step(desired,delta,profile_.rate_degrees_per_second))return false;
        const auto angle=std::abs(NativeHeadingTurn::ShortestDelta(heading_.Yaw(),heading_.Target()))*
            180.0/std::numbers::pi_v<double>;
        const bool pivoting=grounded&&!action_bypass&&desired.has_value()&&angle>profile_.release_angle_degrees;
        float scale=1.F;
        if(pivoting)
        {
            const float t=std::clamp((profile_.hold_angle_degrees-static_cast<float>(angle))/
                (profile_.hold_angle_degrees-profile_.release_angle_degrees),0.F,1.F);
            scale=t*t*(3.F-2.F*t);
        }
        sample_={heading_.Yaw(),heading_.Target(),scale,pivoting,desired.has_value()};
        return true;
    }
    const NativePlayerTurnDriveSample& Sample() const{return sample_;}
private:
    NativePlayerTurnDriveProfile profile_{};
    NativeHeadingTurn heading_;
    float spawn_yaw_{};
    NativePlayerTurnDriveSample sample_{};
};
