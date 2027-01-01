#pragma once
#include <string_view>
// Actual same Player CPU check only, opt-in reviewed private package.
int CheckReviewedPackage(std::string_view manifest_sha,std::string_view project_sha);
