#pragma once

#include <optional>
#include <string_view>

// Auto overlaps only the verified independent player/NPC simulation pair.
// Unknown core count and single-core hosts conservatively remain serial.
enum class NativeActorPreparePolicy { Auto, Serial, Parallel };
enum class NativeActorPrepareMode { Serial, Parallel };

inline std::optional<NativeActorPreparePolicy> ParseNativeActorPreparePolicy(const char* value)
{
    if(!value) return NativeActorPreparePolicy::Auto;
    if(std::string_view(value)=="0") return NativeActorPreparePolicy::Serial;
    if(std::string_view(value)=="1") return NativeActorPreparePolicy::Parallel;
    return std::nullopt;
}

inline std::optional<NativeActorPrepareMode> ResolveNativeActorPrepare(
    NativeActorPreparePolicy policy, bool independent_pair, unsigned hardware_threads)
{
    if(policy==NativeActorPreparePolicy::Serial) return NativeActorPrepareMode::Serial;
    if(policy==NativeActorPreparePolicy::Parallel)
        return independent_pair ? std::optional{NativeActorPrepareMode::Parallel} : std::nullopt;
    return independent_pair && hardware_threads>1 ? NativeActorPrepareMode::Parallel :
        NativeActorPrepareMode::Serial;
}
