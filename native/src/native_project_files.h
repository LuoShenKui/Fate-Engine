#pragma once

#include <filesystem>
#include <string>
#include <string_view>

// Read bytes verbatim for revision checks rather than comparing parsed JSON.
std::string ReadNativeSourceFile(const std::filesystem::path& file);

class NativeProjectFileAccess
{
public:
    virtual ~NativeProjectFileAccess() = default;
    virtual void BeforeRead(const std::filesystem::path& file) = 0;
    virtual void AfterRead(const std::filesystem::path& file,std::string_view bytes) = 0;
};
