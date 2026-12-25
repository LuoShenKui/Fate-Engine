#include "native_vrm_spring.h"

#include <json.hpp>

#include <cmath>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace
{
using Json=nlohmann::json;
constexpr std::size_t max_extension=512U*1024U,max_groups=128,max_roots=512,max_spheres=512;

std::uint32_t Index(const Json& value,std::size_t size)
{
    if (value.is_number_unsigned())
    {
        const auto index=value.get<std::uint64_t>();
        if (index<size) return static_cast<std::uint32_t>(index);
    }
    else if (value.is_number_integer())
    {
        const auto index=value.get<std::int64_t>();
        if (index>=0 && static_cast<std::uint64_t>(index)<size) return static_cast<std::uint32_t>(index);
    }
    throw std::runtime_error("Spring node or collider index out of range.");
}

float Bounded(const Json& value,float lo,float hi)
{
    if (!value.is_number()) throw std::runtime_error("Spring value must be numeric.");
    const auto n=value.get<double>();
    if (!std::isfinite(n) || n<lo || n>hi) throw std::runtime_error("Spring value out of range.");
    return static_cast<float>(n);
}

std::array<float,3> Vector(const Json& value,float limit)
{
    return {Bounded(value.at("x"),-limit,limit),Bounded(value.at("y"),-limit,limit),
        Bounded(value.at("z"),-limit,limit)};
}

const Json& Array(const Json& value,std::size_t limit)
{
    if (!value.is_array() || value.size()>limit) throw std::runtime_error("Spring array out of range.");
    return value;
}
}

std::optional<NativeVrmSpring> DecodeNativeVrmSpring(std::string_view extension,std::size_t nodes)
{
    if (extension.empty() || extension.size()>max_extension || !nodes || nodes>65'536) return std::nullopt;
    try
    {
        // Independent JSON limits: large metadata is ignored, as is deeply nested optional data.
        const auto json=Json::parse(extension,[&](int depth,Json::parse_event_t,const Json&) {
            if (depth>32) throw std::runtime_error("Spring metadata nested too deeply.");
            return true;
        });
        if (!json.contains("secondaryAnimation")) return std::nullopt;
        const auto& section=json.at("secondaryAnimation");
        NativeVrmSpring result;
        std::size_t spheres=0,roots=0;
        for (const auto& collider : Array(section.at("colliderGroups"),max_groups))
        {
            NativeSpringColliderGroup group{Index(collider.at("node"),nodes),{}};
            for (const auto& sphere : Array(collider.at("colliders"),max_spheres-spheres))
            {
                group.spheres.push_back({Vector(sphere.at("offset"),10.F),Bounded(sphere.at("radius"),0.F,10.F)});
                ++spheres;
            }
            result.collider_groups.push_back(std::move(group));
        }
        std::unordered_set<std::uint32_t> used_roots;
        for (const auto& entry : Array(section.at("boneGroups"),max_groups))
        {
            NativeSpringBoneGroup group{};
            if (entry.contains("center") && !(entry.at("center").is_number_integer() &&
                !entry.at("center").is_number_unsigned() && entry.at("center").get<std::int64_t>()==-1))
                group.center=Index(entry.at("center"),nodes);
            group.stiffness=Bounded(entry.at("stiffiness"),0.F,100.F);
            group.gravity=Bounded(entry.at("gravityPower"),0.F,100.F);
            group.drag=Bounded(entry.at("dragForce"),0.F,1.F);
            group.tip_radius=Bounded(entry.at("hitRadius"),0.F,10.F);
            group.gravity_direction=Vector(entry.at("gravityDir"),1.F);
            const auto& g=group.gravity_direction;
            const auto gravity_length=std::hypot(g[0],g[1],g[2]);
            if (group.gravity>0.F && gravity_length<1e-6F) return std::nullopt;
            if (gravity_length>=1e-6F)
                for (auto& component : group.gravity_direction) component/=gravity_length;
            for (const auto& root : Array(entry.at("bones"),max_roots-roots))
            {
                const auto index=Index(root,nodes);
                if (!used_roots.insert(index).second) return std::nullopt;
                group.roots.push_back(index);
                ++roots;
            }
            if (group.roots.empty()) return std::nullopt;
            for (const auto& collider : Array(entry.at("colliderGroups"),max_groups))
                group.collider_groups.push_back(Index(collider,result.collider_groups.size()));
            result.bone_groups.push_back(std::move(group));
        }
        return result.bone_groups.empty() ? std::nullopt : std::optional(std::move(result));
    }
    catch (const Json::exception&)
    {
        return std::nullopt;
    }
    catch (const std::runtime_error&)
    {
        return std::nullopt;
    }
}
