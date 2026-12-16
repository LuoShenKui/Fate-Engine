#pragma once

#include "native_project_files.h"

#include <cstdint>
#include <map>

class NativeBundle final : public NativeProjectFileAccess
{
public:
    explicit NativeBundle(const std::filesystem::path& root, std::string* manifest_sha256 = nullptr);
    const std::filesystem::path& ProjectPath() const { return project_; }
    std::size_t FileCount() const { return files_.size(); }
    void BeforeRead(const std::filesystem::path& file) override;
    void AfterRead(const std::filesystem::path& file,std::string_view bytes) override;
    void CheckProjectClosure() const;

private:
    struct Item
    {
        std::string digest;
        bool project_input{};
        bool consumed{};
    };
    std::filesystem::path root_;
    std::filesystem::path project_;
    std::map<std::string,Item> files_;
    const std::filesystem::path ResolveRegular(std::string_view relative) const;
    std::string RelativeInput(const std::filesystem::path& file) const;
};
