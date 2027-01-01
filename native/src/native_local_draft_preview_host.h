#pragma once
#include <string_view>
// Optional actual same-Editor executable headless preview only.
// Local fingerprint is not reviewed authority, signature or Play.
int RunLocalDraftPreviewHeadless(const char* path,std::string_view expected_local_sha,bool observe_kernel=false);
