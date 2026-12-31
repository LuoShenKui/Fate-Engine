#pragma once
#include <optional>
#include <string>
#include <string_view>

// Review-only digest receipt. No NativeProject or playable session can escape
// the opt-in audit. The supplied digest must come from explicit prior review.
std::optional<std::string> AuditNativeProjectV2(const char* path,
    std::string_view reviewed_project_sha256,std::string& error);
