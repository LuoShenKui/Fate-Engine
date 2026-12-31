#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <numeric>
#include <optional>
#include <span>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// Pure actor-local blend ordering. Not a signed authoring schema, material
// importer, render pass, depth override, or cross-actor transparency solver.
namespace fate::npr
{
inline constexpr int MaxOverlayRank=15;
inline constexpr std::size_t MaxOverlayGroupLength=32;
// Native skinned-character loader already limits primitives to 4096.
inline constexpr std::size_t MaxOverlayDraws=4096;

struct OverlayDrawOrder
{
    // A unique draw identity in this actor's complete blend candidate list.
    // Slots identify draws, not necessarily shared material indices.
    std::uint32_t slot{};
    std::optional<float> depth;
    std::optional<std::string_view> group;
    std::optional<int> rank;
};

inline constexpr bool ValidOverlayGroup(std::string_view group)
{
    const auto alnum=[](char c)
    {
        return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9');
    };
    if(group.empty()||group.size()>MaxOverlayGroupLength||!alnum(group.front()))return false;
    for(char c:group)if(!alnum(c)&&c!='_'&&c!='-'&&c!='.')return false;
    return true;
}

// Complete input contract: either both explicit group and rank present, or
// neither; a group selects >=2 unique ranked draws in this one actor. Ranks
// need not be contiguous. Multiple draws sharing a signed material require
// a later reviewed adapter that resolves distinct actual draw identities.
// The helper deliberately does not infer group or ranks from slot names.
// Return absent on invalid input, never partial/fallback ordering.
inline std::optional<std::vector<std::uint32_t>> OrderActorOverlayDraws(
    std::span<const OverlayDrawOrder> draws)
{
    struct Bucket
    {
        std::optional<std::string_view> group;
        float minimum{}, maximum{};
        std::vector<std::size_t> members;
    };
    if(draws.size()>MaxOverlayDraws)return std::nullopt;
    std::vector<Bucket> buckets;
    buckets.reserve(draws.size());
    std::unordered_set<std::uint32_t> slots;
    std::unordered_map<std::string_view,std::size_t> groups;
    slots.reserve(draws.size());
    for(std::size_t i=0;i<draws.size();++i)
    {
        const auto& draw=draws[i];
        if(!draw.depth||!std::isfinite(*draw.depth)||
            draw.group.has_value()!=draw.rank.has_value()||
            (draw.group&&(!ValidOverlayGroup(*draw.group)||*draw.rank<0||*draw.rank>MaxOverlayRank)))
            return std::nullopt;
        if(!slots.insert(draw.slot).second)return std::nullopt;
        if(!draw.group)
        {
            buckets.push_back({{},*draw.depth,*draw.depth,{i}});
            continue;
        }
        // Hash containers are lookup only; the bucket vector preserves
        // first occurrence independently of hash iteration order.
        const auto [found,inserted]=groups.try_emplace(*draw.group,buckets.size());
        if(inserted)
        {
            buckets.push_back({draw.group,*draw.depth,*draw.depth,{i}});
            continue;
        }
        auto& group=buckets[found->second];
        for(auto j:group.members)if(draws[j].rank==draw.rank)return std::nullopt;
        group.minimum=std::min(group.minimum,*draw.depth);
        group.maximum=std::max(group.maximum,*draw.depth);
        group.members.push_back(i);
    }

    for(auto& bucket:buckets)
    {
        if(!bucket.group)continue;
        if(bucket.members.size()<2)return std::nullopt;
        std::stable_sort(bucket.members.begin(),bucket.members.end(),[&](auto a,auto b)
            {return *draws[a].rank<*draws[b].rank;});
    }
    // Each bucket has a single finite representative. No mixed
    // rank-or-depth pairwise comparison (which can violate transitivity).
    // Midpoint avoids overflow for extreme finite member depths.
    // All-ungrouped input is exactly the old stable descending depth sort.
    std::stable_sort(buckets.begin(),buckets.end(),[](const Bucket& a,const Bucket& b)
        {return std::midpoint(a.minimum,a.maximum)>std::midpoint(b.minimum,b.maximum);});
    std::vector<std::uint32_t> result;
    result.reserve(draws.size());
    for(const auto& bucket:buckets)for(auto i:bucket.members)result.push_back(draws[i].slot);
    return result;
}
}
