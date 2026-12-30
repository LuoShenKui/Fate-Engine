#pragma once
#include <string>
#include <string_view>

// Independent native byte/metadata proof of the artist tool's single
// canonical opaque HeadSkin base-color append. No signing or filesystem writes.
bool ValidateReviewedOriginalBaseColorDelta(std::string_view original,std::string_view candidate,
    std::string_view png_sha256,std::string& error);
