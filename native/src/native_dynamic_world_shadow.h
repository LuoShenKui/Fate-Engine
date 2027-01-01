#pragma once
#include "native_cpu_scene_presentation.h"
#include "door_pose.h"
#include <algorithm>
#include <cmath>
#include <set>

// A value-only immutable-layout fit and exact per-frame pose key. Renderer
// calls it only with a complete verified/scheduler-issued scene; by itself it
// is not a source/admission authority.
struct NativeDynamicWorldShadowPose {
    std::array<float,3> center{};
    float yaw{};
    bool operator==(const NativeDynamicWorldShadowPose&)const=default;
};
class NativeDynamicWorldShadowLayout {
public:
    static std::optional<NativeDynamicWorldShadowLayout> Build(const NativeDoorTriggerWorldTable& world,
        const std::array<float,6>& static_bounds){
        if(world.doors.empty()||world.doors.size()>64||!Bounded(static_bounds))return {};
        NativeDynamicWorldShadowLayout out;out.bounds_=static_bounds;
        for(unsigned a=0;a<3;++a)if(static_bounds[a]>static_bounds[a+3])return {};
        std::set<std::string> ids;
        for(unsigned i=0;i<world.doors.size();++i){
            const auto& d=world.doors[i];
            if(d.id.empty()||!ids.insert(d.id).second||d.door_index!=i||!ValidDoor(d))return {};
            out.rows_.push_back({d.id,d.recipe_index,d.door_index,d.hinge});
            // Both canonical closed and open poses are included once. The
            // conservative projection never changes just because a Door moves.
            for(bool open:{false,true}){
                const auto p=PoseFromDoorHinge(d.hinge,open);
                const float c=std::abs(std::cos(p.yaw)),s=std::abs(std::sin(p.yaw));
                const std::array ext{c*door_half_size[0]+s*door_half_size[2],door_half_size[1],
                                     s*door_half_size[0]+c*door_half_size[2]};
                for(unsigned a=0;a<3;++a){
                    out.bounds_[a]=std::min(out.bounds_[a],p.center[a]-ext[a]);
                    out.bounds_[a+3]=std::max(out.bounds_[a+3],p.center[a]+ext[a]);
                }
            }
        }
        if(!Bounded(out.bounds_))return {};
        return out;
    }
    std::optional<std::vector<NativeDynamicWorldShadowPose>> Poses(const NativeDoorTriggerWorldTable& world)const{
        if(world.doors.size()!=rows_.size())return {};
        std::vector<NativeDynamicWorldShadowPose> key;key.reserve(rows_.size());
        for(unsigned i=0;i<rows_.size();++i){
            const auto& row=rows_[i];const auto& d=world.doors[i];
            if(d.id!=row.id||d.recipe_index!=row.recipe_index||d.door_index!=row.door_index||
                d.hinge!=row.hinge||!ValidDoor(d))return {};
            key.push_back({d.center,d.yaw});
        }
        return key;
    }
    const std::array<float,6>& Bounds()const{return bounds_;}
private:
    struct Row {std::string id;std::size_t recipe_index{},door_index{};std::array<float,3> hinge{};};
    std::vector<Row> rows_;
    std::array<float,6> bounds_{};
    static bool Bounded(const auto& rows){
        return std::ranges::all_of(rows,[](float v){return std::isfinite(v)&&std::abs(v)<=128.F;});
    }
    static bool ValidDoor(const NativeDoorTriggerWorldTable::Door& d){
        if(!d.enabled||!d.has_collision||!d.has_trigger||(d.locked&&d.open)||!Bounded(d.hinge)||
            !Bounded(d.center)||!std::isfinite(d.yaw))return false;
        const auto p=PoseFromDoorHinge(d.hinge,d.open);
        return p.center==d.center&&p.yaw==d.yaw;
    }
};
