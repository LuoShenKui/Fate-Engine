#pragma once

#include <cmath>
#include <numbers>
#include <optional>

// Recipe-authored starting lens. Runtime user orbit/zoom never rewrites it.
struct FollowCameraSettings
{
    static constexpr float rad=std::numbers::pi_v<float>/180.F;
    static constexpr float min_pitch=.18F, max_pitch=1.05F;
    static constexpr float near_distance=.95F, far_distance=7.2F;
    float yaw_degrees=0.F;
    float pitch_degrees=.47F/rad;
    float boom_meters=3.6F;
    static constexpr float default_face_focus_height=1.50F,min_face_focus_height=.65F,max_face_focus_height=2.50F;
    // A character-specific height relative to the player feet. Omitted legacy
    // settings retain the original lens and are never implicitly re-authored.
    float face_focus_height_meters=default_face_focus_height;
    struct BodyFraming
    {
        static constexpr float min_height=.25F,max_height=2.00F,max_lead=1.50F;
        float focus_height_meters=.90F;
        float lead_meters=0.F;
        bool operator==(const BodyFraming&) const = default;
        bool Valid() const
        {
            return std::isfinite(focus_height_meters) && focus_height_meters>=min_height &&
                focus_height_meters<=max_height && std::isfinite(lead_meters) &&
                lead_meters>=0.F && lead_meters<=max_lead;
        }
    };
    // Optional art-directed body target at the authored starting boom, separate
    // from V inspection. Omission retains the original follow camera exactly.
    std::optional<BodyFraming> body_framing;
    // Opt-in so existing authored shots remain exact. The free orbit remains
    // the user's angle; only the closest unobstructed boom length is selected.
    bool avoid_peer_obstruction=false;
    bool operator==(const FollowCameraSettings&) const = default;
    bool Valid() const
    {
        return std::isfinite(yaw_degrees) && yaw_degrees>=-180.F && yaw_degrees<=180.F &&
            std::isfinite(pitch_degrees) && pitch_degrees>=min_pitch/rad && pitch_degrees<=max_pitch/rad &&
            std::isfinite(boom_meters) && boom_meters>=near_distance && boom_meters<=far_distance &&
            std::isfinite(face_focus_height_meters) && face_focus_height_meters>=min_face_focus_height &&
            face_focus_height_meters<=max_face_focus_height &&
            (!body_framing || (body_framing->Valid() && boom_meters>near_distance));
    }
};
