#pragma once

#include <cstdint>

struct NativeSprintProfile
{
    // Whole simulation ticks at 60 Hz, never measured in character exposures.
    unsigned active_ticks{10};
    unsigned recovery_ticks{24};
    float speed_mps{5.2F};
    bool operator==(const NativeSprintProfile&) const = default;
};

class NativeSprintBurst
{
public:
    struct Tick
    {
        bool began{};
        float speed_mps{}; // zero leaves ordinary locomotion unchanged
    };
    bool Configure(const NativeSprintProfile& profile);
    // The input adapter supplies press edges. Multiple events before a
    // fixed step coalesce, and rejected requests are not carried forward.
    void Request() { if (enabled_) pending_=true; }
    Tick Step(bool grounded,bool moving);
    void Reset(); // checkpoint load, respawn, or ownership change

private:
    NativeSprintProfile profile_{};
    unsigned remaining_{},recovery_{};
    bool enabled_{},pending_{};
};
