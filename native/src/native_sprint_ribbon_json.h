#pragma once

#include "native_sprint_ribbon.h"

#include <json.hpp>
#include <stdexcept>

inline NativeSprintRibbon ReadSprintRibbon(const nlohmann::json& value,const SkinnedCharacter& rig)
{
    using nlohmann::json;
    const auto number=[](const json& item)
    {
        if (!item.is_number()) throw std::runtime_error("ribbon values must be numeric");
        const auto n=item.get<float>();
        if (!std::isfinite(n)) throw std::runtime_error("nonfinite ribbon value");
        return n;
    };
    const auto read_socket=[&](const json& item)
    {
        if (!item.is_object() || item.size()!=2 || !item.at("node").is_string())
            throw std::runtime_error("ribbon socket needs node and offset_meters");
        NativeSprintRibbon::Socket socket;
        socket.node=item.at("node").get<std::string>();
        const auto& offset=item.at("offset_meters");
        if (socket.node.empty() || socket.node.size()>256 || !offset.is_array() || offset.size()!=3)
            throw std::runtime_error("invalid ribbon socket");
        for (std::size_t i=0;i<3;++i)
        {
            socket.offset[i]=number(offset.at(i));
            if (std::abs(socket.offset[i])>2.F) throw std::runtime_error("ribbon socket offset exceeds bounds");
        }
        return socket;
    };
    if (!value.is_object() || value.size()!=5) throw std::runtime_error("expected two ribbon sockets and three settings");
    NativeSprintRibbon settings{read_socket(value.at("base")),read_socket(value.at("tip")),
        {number(value.at("duration_seconds")),number(value.at("lifetime_seconds")),number(value.at("teleport_meters"))}};
    NativeRibbonExposure exposure;
    if (settings.base==settings.tip ||
        !exposure.Bind(rig,{settings.base.node,settings.base.offset},{settings.tip.node,settings.tip.offset}) ||
        !exposure.BeginAction(0.,settings.profile))
        throw std::runtime_error("invalid ribbon rig, action window, lifetime or distance");
    return settings;
}
