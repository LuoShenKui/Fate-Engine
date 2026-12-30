#pragma once
#include "native_project.h"
#include <array>
#include <memory>

class SceneRenderer;
// Defined/linked only in the editor executable. No capture path in the player.
class NativePresentedBodySkinAudit
{
public:
    static constexpr const char* environment="FATE_NATIVE_QA_PRESENTED_BODY";
    static constexpr std::array<unsigned,25> frames{0,1,10,11,12,13,14,15,16,26,40,49,60,71,82,105,132,143,144,145,146,147,148,155,167};
    NativePresentedBodySkinAudit(const NativeProject& project,const NativeProjectSource& source,const char* output_directory);
    ~NativePresentedBodySkinAudit();
    bool Capture(const SceneRenderer& renderer,unsigned logical_frame,unsigned live_motion_state,
        std::array<float,4> live_blend_weights,bool grounded) noexcept;
    bool Finish(unsigned submitted_frames) noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
