#include "app_paths.h"

#include <SDL3/SDL.h>

#include <filesystem>

namespace
{
std::filesystem::path BaseDirectory()
{
    const char* base = SDL_GetBasePath();
    return base == nullptr ? std::filesystem::path{} : std::filesystem::u8path(base).parent_path();
}

bool IsBundleResources(const std::filesystem::path& base)
{
#ifdef __APPLE__
    return base.filename() == "Resources" && base.parent_path().filename() == "Contents";
#else
    (void)base;
    return false;
#endif
}

std::string Utf8(const std::filesystem::path& path)
{
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}
}

std::string BundledProjectPath()
{
    const auto base = BaseDirectory();
    return IsBundleResources(base) ? Utf8(base / "native/fixtures/navigation.project.json") : std::string{};
}

std::string PortableBundleRoot()
{
    const auto base=BaseDirectory();
    if (base.empty() || base.filename()!="bin") return {};
    const auto root=base.parent_path();
    std::error_code io;
    const auto descriptor=std::filesystem::symlink_status(root/"bundle.json",io);
    if (!io && std::filesystem::exists(descriptor)) return Utf8(root);
    if (std::filesystem::is_directory(root/"project",io)) return Utf8(root);
    return {};
}

std::string WorldKernelPath()
{
    const auto base = BaseDirectory();
    if (base.empty())
    {
        return {};
    }
    const auto binaries = IsBundleResources(base) ? base.parent_path() / "MacOS" : base;
#ifdef _WIN32
    return Utf8(binaries / "fate_world_kernel.exe");
#else
    return Utf8(binaries / "fate_world_kernel");
#endif
}
