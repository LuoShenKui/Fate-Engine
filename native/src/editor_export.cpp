#include "editor_export.h"

#include <SDL3/SDL.h>

#include <array>
#include <system_error>

namespace
{
namespace fs = std::filesystem;

std::string Utf8(const fs::path& path)
{
    const auto bytes=path.u8string();
    return {bytes.begin(),bytes.end()};
}
}

EditorExport::~EditorExport()
{
    Stop();
}

void EditorExport::Stop()
{
    if (!process_) return;
    SDL_KillProcess(process_,true);
    SDL_WaitProcess(process_,true,nullptr);
    SDL_DestroyProcess(process_);
    process_=nullptr;
}

bool EditorExport::Start(const NativeEditSession& edit,const fs::path& root,
    const fs::path& destination,std::string& status)
{
    if (Running()) return false;
    const auto revision=edit.SavedExportRevision();
    if (!revision)
    {
        status="Export requires a saved Project with an environment. Save Recipe changes first.";
        return false;
    }
    if (!root.is_absolute() || !destination.is_absolute() || destination.filename().empty())
    {
        status="Choose an absolute Project root and a new absolute output folder.";
        return false;
    }

    try
    {
        const auto* base=SDL_GetBasePath();
        if (!base) { status="Cannot locate Fate's export tools."; return false; }
        auto directory=fs::u8path(base).lexically_normal();
        if (directory.filename().empty()) directory=directory.parent_path();
        const auto script=directory/"stage_native_project.py";
        auto executables=directory;
#ifdef _WIN32
        constexpr char python[]="python.exe", runtime[]="fate_native_player.exe", kernel[]="fate_world_kernel.exe";
#else
        constexpr char python[]="python3", runtime[]="fate_native_player", kernel[]="fate_world_kernel";
#ifdef __APPLE__
        if (directory.filename()=="Resources" && directory.parent_path().filename()=="Contents")
            executables=directory.parent_path()/"MacOS";
#endif
#endif
        if (!fs::is_regular_file(script) || !fs::is_regular_file(executables/runtime) ||
            !fs::is_regular_file(executables/kernel))
        {
            status="Export requires the player-only runtime, world kernel and staging tool beside this editor build.";
            return false;
        }
        // No shell, and user-chosen paths are passed as opaque arguments.
        const std::array<std::string,16> values{
            python,"-I",Utf8(script),"--root",Utf8(root),"--project",Utf8(revision->project),
            "--runtime",Utf8(executables/runtime),"--kernel",Utf8(executables/kernel),
            "--output",Utf8(destination),"--verify","--expected-project-sha256="+revision->project_sha256,
            "--expected-recipe-sha256="+revision->recipe_sha256
        };
        std::array<const char*,17> args{};
        for (std::size_t i=0;i<values.size();++i) args[i]=values[i].c_str();
        const auto properties=SDL_CreateProperties();
        if (!properties) { status=SDL_GetError(); return false; }
        const bool configured=
            SDL_SetPointerProperty(properties,SDL_PROP_PROCESS_CREATE_ARGS_POINTER,args.data()) &&
            SDL_SetNumberProperty(properties,SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER,SDL_PROCESS_STDIO_APP) &&
            SDL_SetBooleanProperty(properties,SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN,true);
        process_=configured ? SDL_CreateProcessWithProperties(properties) : nullptr;
        SDL_DestroyProperties(properties);
        if (!process_)
        {
            status="Cannot start Python 3.11+ to export: "+std::string(SDL_GetError());
            return false;
        }
        output_.clear();
        deadline_=SDL_GetTicks()+120000;
        status="Export running. Verifying the saved Project and its staged runtime...";
        return true;
    }
    catch (const fs::filesystem_error& error)
    {
        status=error.what();
        return false;
    }
}

void EditorExport::Poll(std::string& status)
{
    if (!process_) return;
    const auto drain=[&] {
        if (auto* pipe=SDL_GetProcessOutput(process_))
        {
            for (unsigned i=0;i<16;++i)
            {
                char block[4096];
                const auto size=SDL_ReadIO(pipe,block,sizeof(block));
                if (!size) break;
                output_.append(block,size);
                if (output_.size()>8192) output_.erase(0,output_.size()-8192);
            }
        }
    };
    drain();
    int code{};
    if (SDL_WaitProcess(process_,false,&code))
    {
        drain();
        SDL_DestroyProcess(process_);
        process_=nullptr;
        if (code==0) status="Verified standalone bundle exported.";
        else
        {
            const auto marker=output_.rfind("Export failed:");
            status=marker==std::string::npos ? "Export failed. "+output_ : output_.substr(marker);
        }
    }
    else if (SDL_GetTicks()>deadline_)
    {
        Stop();
        status="Export timed out. Check the destination and try a new folder.";
    }
}
