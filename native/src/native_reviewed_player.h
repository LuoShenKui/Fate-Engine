#pragma once
#include <string_view>
// Optional actual native Player diagnostic entry, not product admission.
int RunReviewedNativePlayer(const char*,std::string_view,bool,std::string_view,bool,bool headless=false,bool supersample=false,bool static_world_shadows=false,bool actor_cast=false,bool exact_classic=false,bool mask_diagnostic=false,bool causal_correctness=false,bool nearest_door=false);

class NativeReviewedPackageOrigin;
// Only the privately issued exact closure token can enter this host route.
int RunReviewedNativePlayerCausalPackage(const NativeReviewedPackageOrigin&);

// Explicit existing Player host, reviewed bounded doorless/no-shadow 1x only.
int RunReviewedBoundedNativePlayerHeadless(const char*,std::string_view);
// Separate exact verified tagged+shadow 2x headless diagnostic, no window.
int RunReviewedBoundedNativePlayerTagged2xHeadless(const char*,std::string_view);
// Explicit bounded 1x reviewed window only; full signed admission remains false.
int RunReviewedBoundedNativePlayerWindow(const char*,std::string_view,bool smoke);
