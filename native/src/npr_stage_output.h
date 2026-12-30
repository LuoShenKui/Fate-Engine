#pragma once

#include <filesystem>
#include <cstdio>
#include <optional>
#include <string_view>
#include <system_error>

namespace fate::npr
{
namespace fs=std::filesystem;

// Both paths must identify existing directories. File identity (rather
// than textual prefix) handles symlinks and case-insensitive filesystems.
inline std::optional<bool> ExistingDirectoryWithin(const fs::path& candidate,const fs::path& root)
{
    std::error_code ec;
    for(auto current=candidate;;)
    {
        const bool same=fs::equivalent(current,root,ec);
        if(ec)return {};
        if(same)return true;
        const auto parent=current.parent_path();
        if(parent.empty()||parent==current)return false;
        current=parent;
    }
}

// Stage capture creates exactly one new output directory. Canonicalize its
// already-existing parent and reject the actual source project tree before
// any create. The loader resolves refs relative to descriptor's input
// directory, so guard both that directory and any descriptor symlink target.
inline std::optional<fs::path> StageReviewOutputPath(const fs::path& project,const fs::path& requested)
{
    if(project.empty()||requested.empty())return {};
    std::error_code ec;
    const auto source=fs::absolute(project,ec);
    if(ec)return {};
    const auto input_root=fs::canonical(source.parent_path(),ec);
    if(ec||!fs::is_directory(input_root,ec)||ec)return {};
    const auto resolved_source=fs::canonical(source,ec);
    if(ec||!fs::is_regular_file(resolved_source,ec)||ec)return {};
    const auto target_root=resolved_source.parent_path();
    auto output=fs::absolute(requested,ec);
    if(ec)return {};
    while(output.filename().empty()&&output.has_relative_path())output=output.parent_path();
    const auto leaf=output.filename();
    if(leaf.empty()||leaf=="."||leaf=="..")return {};
    const auto parent=fs::canonical(output.parent_path(),ec);
    if(ec||!fs::is_directory(parent,ec)||ec)return {};
    const auto in_input=ExistingDirectoryWithin(parent,input_root);
    const auto in_target=ExistingDirectoryWithin(parent,target_root);
    if(!in_input||!in_target||*in_input||*in_target)return {};
    return parent/leaf;
}

// Completion publication is atomic and never replaces an existing receipt.
// Keep the temporary JSON on failure for diagnosis; no recursive cleanup or
// unlink of unrelated output. A hard link publishes only complete closed
// bytes in the same newly-created directory, and fails closed on filesystems
// which do not support it. The successful publication removes only its own
// pending link to the same file.
inline bool PublishStageJson(const fs::path& directory,std::string_view filename,std::string_view bytes)
{
    const fs::path name(filename);
    if(name.empty()||name.filename()!=name||name=="."||name=="..")return false;
    const auto dest=directory/name;
    auto pending=dest;pending+=".pending";
    std::error_code ec;
    const auto occupied=[&](const fs::path& p) {
        const auto status=fs::symlink_status(p,ec);
        if(ec)
        {
            if(ec==std::errc::no_such_file_or_directory){ec.clear();return false;}
            return true;
        }
        return status.type()!=fs::file_type::not_found;
    };
    if(occupied(dest)||occupied(pending))return false;
    // C11 exclusive creation also refuses a competing file or symlink
    // appearing after the status check.
#ifdef _WIN32
    auto* f=_wfopen(pending.c_str(),L"wbx");
#else
    auto* f=std::fopen(pending.c_str(),"wbx");
#endif
    if(!f)return false;
    const auto wrote=std::fwrite(bytes.data(),1,bytes.size(),f);
    const bool closed=std::fclose(f)==0;
    if(wrote!=bytes.size()||!closed)return false;
    fs::create_hard_link(pending,dest,ec);
    if(ec)return false;
    // The completed entry is already published. Remove only a pending
    // link that still identifies those exact bytes; on unusual filesystem
    // cleanup failure keep the diagnostic link, never label the complete
    // report aborted or delete an unrelated entry.
    if(fs::equivalent(pending,dest,ec)&&!ec)fs::remove(pending,ec);
    return true;
}
}
