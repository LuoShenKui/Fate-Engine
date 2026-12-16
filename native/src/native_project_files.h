#pragma once

#include <filesystem>
#include <string>

// Read bytes verbatim for revision checks rather than comparing parsed JSON.
std::string ReadNativeSourceFile(const std::filesystem::path& file);
