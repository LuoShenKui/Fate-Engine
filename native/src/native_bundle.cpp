#include "native_bundle.h"

#include <json.hpp>
#include <picosha2.h>

#include <algorithm>
#include <array>
#include <fstream>
#include <stdexcept>

namespace
{
using std::filesystem::path;
constexpr std::uintmax_t file_limit=2ULL*1024U*1024U*1024U;
constexpr std::uintmax_t manifest_limit=2U*1024U*1024U;
constexpr std::size_t entry_limit=4096;
#ifdef _WIN32
constexpr std::string_view runtime="bin/fate_native_room.exe", kernel="bin/fate_world_kernel.exe";
#else
constexpr std::string_view runtime="bin/fate_native_room", kernel="bin/fate_world_kernel";
#endif

std::string Utf8(const path& p)
{
    const auto u=p.generic_u8string();
    return {u.begin(),u.end()};
}

bool PortableRelative(std::string_view file)
{
    if (file.empty() || file.size()>1024 || file.find_first_of("\\:")!=std::string_view::npos) return false;
    if (std::ranges::any_of(file,[](unsigned char c){return c<32 || c==127;})) return false;
    for (std::size_t from=0; from<=file.size();)
    {
        const auto end=file.find('/',from);
        const auto name=file.substr(from,end==std::string_view::npos?end:end-from);
        if (name.empty() || name=="." || name=="..") return false;
        if (end==std::string_view::npos) break;
        from=end+1;
    }
    return true;
}

bool DigestText(std::string_view text)
{
    return text.size()==64 && std::ranges::all_of(text,[](char c){
        return (c>='0' && c<='9') || (c>='a' && c<='f');
    });
}

std::string DigestFile(const path& file)
{
    std::ifstream stream(file,std::ios::binary);
    if (!stream) throw std::runtime_error("cannot open for integrity check: "+Utf8(file.filename()));
    picosha2::hash256_one_by_one hash;
    std::array<unsigned char,64U*1024U> block{};
    std::uintmax_t total=0;
    while (stream)
    {
        stream.read(reinterpret_cast<char*>(block.data()),block.size());
        const auto count=stream.gcount();
        total+=static_cast<std::uintmax_t>(count);
        if (total>file_limit) throw std::runtime_error("file exceeds bundle read limit: "+Utf8(file.filename()));
        hash.process(block.begin(),block.begin()+count);
    }
    if (stream.bad() || !stream.eof()) throw std::runtime_error("read failed: "+Utf8(file.filename()));
    hash.finish();
    return picosha2::get_hash_hex_string(hash);
}
}

NativeBundle::NativeBundle(const path& root, std::string* manifest_sha256) : root_(std::filesystem::canonical(root))
{
    const auto manifest=ResolveRegular("bundle.json");
    if (std::filesystem::file_size(manifest)>manifest_limit) throw std::runtime_error("bundle.json exceeds size limit");
    std::ifstream input(manifest,std::ios::binary);
    if (!input) throw std::runtime_error("cannot open bundle.json");
    // Bound the actual read and hash the very bytes used for parsing, not a second read.
    std::string bytes(static_cast<std::size_t>(manifest_limit)+1, '\0');
    input.read(bytes.data(),static_cast<std::streamsize>(bytes.size()));
    if (input.bad() || !input.eof()) throw std::runtime_error("bundle.json could not be read within its size limit");
    bytes.resize(static_cast<std::size_t>(input.gcount()));
    if (manifest_sha256) *manifest_sha256=picosha2::hash256_hex_string(bytes.begin(),bytes.end());
    const auto data=nlohmann::json::parse(bytes);
    const auto& entries=data.at("files");
    if (data.at("format")!=1 || !entries.is_array() || entries.empty() || entries.size()>entry_limit)
        throw std::runtime_error("bundle.json has an unsupported format or file count");
    const auto project=data.at("project").get<std::string>();
    if (!PortableRelative(project) || !project.starts_with("project/"))
        throw std::runtime_error("the bundle entry must be inside project/");
    for (const auto& entry : entries)
    {
        auto relative=entry.at("path").get<std::string>();
        auto digest=entry.at("sha256").get<std::string>();
        const bool project_input=relative.starts_with("project/");
        if (!PortableRelative(relative) || (!project_input && relative!=runtime && relative!=kernel) ||
            !DigestText(digest))
            throw std::runtime_error("invalid file entry in bundle.json: "+relative);
        if (!files_.emplace(relative,Item{std::move(digest),project_input}).second)
            throw std::runtime_error("duplicate bundle entry: "+relative);
    }
    for (const auto required : {runtime,kernel,std::string_view(project)})
        if (!files_.contains(std::string(required)))
            throw std::runtime_error("required bundle entry is not listed: "+std::string(required));
    for (const auto& [relative,item] : files_)
    {
        const auto file=ResolveRegular(relative);
        if (DigestFile(file)!=item.digest)
            throw std::runtime_error("bundle checksum mismatch: "+relative);
    }
    project_=root_/std::filesystem::u8path(project);
}

const path NativeBundle::ResolveRegular(std::string_view relative) const
{
    const auto file=root_/std::filesystem::u8path(relative);
    std::error_code io;
    const auto resolved=std::filesystem::canonical(file,io);
    if (io || resolved!=file || !std::filesystem::is_regular_file(resolved,io) || io)
        throw std::runtime_error("missing or non-regular bundle file (links not allowed): "+std::string(relative));
    if (const auto size=std::filesystem::file_size(resolved,io); io || size>file_limit)
        throw std::runtime_error("invalid bundle file size: "+std::string(relative));
    return file;
}

std::string NativeBundle::RelativeInput(const path& file) const
{
    const auto relative=Utf8(file.lexically_normal().lexically_relative(root_));
    if (!PortableRelative(relative) || !relative.starts_with("project/"))
        throw std::runtime_error("project reference is outside the packaged project directory");
    return relative;
}

void NativeBundle::BeforeRead(const path& file)
{
    const auto relative=RelativeInput(file);
    if (!files_.contains(relative))
        throw std::runtime_error("project dependency is not listed in bundle.json: "+relative);
    ResolveRegular(relative);
}

void NativeBundle::AfterRead(const path& file,std::string_view bytes)
{
    const auto relative=RelativeInput(file);
    auto& item=files_.at(relative);
    if (picosha2::hash256_hex_string(bytes.begin(),bytes.end())!=item.digest)
        throw std::runtime_error("project dependency changed while loading: "+relative);
    item.consumed=true;
}

void NativeBundle::CheckProjectClosure() const
{
    for (const auto& [relative,item] : files_)
        if (item.project_input && !item.consumed)
            throw std::runtime_error("unused project dependency listed in bundle.json: "+relative);
}
