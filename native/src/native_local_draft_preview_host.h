#pragma once
#include <string_view>
// Optional actual same-Editor executable headless preview only.
// Local fingerprint is not reviewed authority, signature or Play.
int RunLocalDraftPreviewHeadless(const char* path,std::string_view expected_local_sha,bool observe_kernel=false);
// Restricted Linux Editor companion only; inherited control pipe, actual
// Vulkan normal window, local unreviewed Base 1x/no shadows.
// Parent-observed mode uses a separate bounded kernel-identity handshake
// before any local window ticket, then the same private STOP/EOF channel.
int RunLocalDraftPreviewWindow(const char* path,std::string_view expected_local_sha,bool parent_observed=false);
