#pragma once
#include <vector>
#include <utility>

namespace fate::npr {
// A frame owns its pending simulation ticks exactly once. Move the batch
// out before processing so a failure can never replay the consumed prefix.
template <class Tick, class Advance>
bool ConsumePresentedClothTicks(std::vector<Tick>& pending, Advance&& advance)
{
    auto batch=std::exchange(pending,{});
    for(const auto& tick:batch)
        if(!advance(tick))return false;
    return true;
}
}
