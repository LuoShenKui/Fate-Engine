#include "native_motion_audition.h"
#include "native_motion_json.h"
#include <picosha2.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <string_view>

std::optional<NativeMotionAudition> NativeMotionAudition::Open(const std::filesystem::path& project_folder,
    const std::filesystem::path& explicit_file,const SkinnedCharacter& rig,std::string& error)
{
    namespace fs=std::filesystem;
    try
    {
        if(explicit_file.empty()||explicit_file.filename().empty()||
            std::ranges::any_of(explicit_file.relative_path(),[](const auto& p){return p==".."||p=="."||p.empty();}))
            throw std::runtime_error("Choose an explicit ordinary .motion.json file; no path traversal.");
        const auto root=fs::canonical(project_folder);
        if(!fs::is_directory(root))throw std::runtime_error("Project folder unavailable.");
        const auto path=explicit_file.is_absolute()?explicit_file:root/explicit_file;
        const auto name=path.filename().u8string();
        const auto canonical=fs::canonical(path);
        if(!std::u8string_view(name).ends_with(u8".motion.json")||
            canonical!=path.lexically_normal()||!fs::is_regular_file(fs::symlink_status(path)))
            throw std::runtime_error("Motion audition requires an ordinary .motion.json file, no symlink.");
        constexpr std::uintmax_t limit=4U*1024U*1024U;
        const auto size=fs::file_size(path);
        if(!size||size>limit)throw std::runtime_error("Motion audition file must be 1 byte to 4 MiB.");
        std::ifstream input(path,std::ios::binary);
        if(!input)throw std::runtime_error("Motion audition file cannot be opened.");
        std::string bytes(static_cast<std::size_t>(size),'\0');
        input.read(bytes.data(),static_cast<std::streamsize>(bytes.size()));
        if(!input||input.peek()!=std::char_traits<char>::eof()||fs::file_size(path)!=size||
            fs::canonical(path)!=path.lexically_normal())
            throw std::runtime_error("Motion audition source changed while reading; choose it again.");
        // Shared production v1 decoding semantics, but explicit unsigned
        // editor snapshot only. The digest identifies the exact buffer decoded,
        // not a guarantee of concurrent writer exclusion or current file bytes.
        // No verified Project wrapper or write path.
        auto clip=DecodeNativeMotionV1(nlohmann::json::parse(bytes),rig);
        const auto canonical_utf8=canonical.u8string();
        NativeMotionAudition result{std::move(clip),std::string(name.begin(),name.end()),
            std::string(canonical_utf8.begin(),canonical_utf8.end()),
            picosha2::hash256_hex_string(bytes.begin(),bytes.end())};
        error.clear();
        return result;
    }
    catch(const std::exception& e){error=e.what();return std::nullopt;}
}
float NativeMotionAudition::SecondsAtPhase(float phase,float duration)
{
    if(!std::isfinite(phase)||!std::isfinite(duration)||duration<=0.F)return 0.F;
    // Existing raw SampleLoop wraps at exact duration; endpoint scrub must
    // display the last representable authored pose instead of jumping to zero.
    return std::min(std::clamp(phase,0.F,1.F)*duration,std::nextafter(duration,0.F));
}
