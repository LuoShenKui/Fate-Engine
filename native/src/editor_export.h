#pragma once

#include "native_edit_session.h"

#include <cstdint>
#include <string>

struct SDL_Process;

// Own the project-staging subprocess; its CLI is also used by CI and developers.
class EditorExport
{
public:
    EditorExport() = default;
    ~EditorExport();
    EditorExport(const EditorExport&) = delete;
    EditorExport& operator=(const EditorExport&) = delete;

    bool Start(const NativeEditSession& edit, const std::filesystem::path& root,
               const std::filesystem::path& destination, std::string& status);
    void Poll(std::string& status);
    bool Running() const { return process_ != nullptr; }

private:
    void Stop();
    SDL_Process* process_{};
    std::uint64_t deadline_{};
    std::string output_;
};
