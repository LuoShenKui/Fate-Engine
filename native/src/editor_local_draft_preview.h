#pragma once
#include "native_bounded_actor_draft.h"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

struct SDL_Process;

// Linux editor-only finite offscreen companion. Owns no renderer, runtime
// session, signed review authority, or arbitrary executable selection.
class EditorLocalDraftPreview final
{
public:
    ~EditorLocalDraftPreview();
    EditorLocalDraftPreview()=default;
    EditorLocalDraftPreview(const EditorLocalDraftPreview&)=delete;
    EditorLocalDraftPreview& operator=(const EditorLocalDraftPreview&)=delete;
    bool Start(const std::filesystem::path&,std::string_view fingerprint,std::size_t actors,std::string& status);
    void Poll(std::string& status);
    void DiscardResult(std::string& status);
    bool Running()const noexcept{return process_!=nullptr;}
private:
    void Drain(bool stderr_pipe);
    SDL_Process* process_{};
    // Retain only the typed opened descriptor and its exact byte seal, not
    // the decoded runtime/physics/render owner. Revalidate after reap.
    std::optional<NativeBoundedActorDraftSession> opened_;
    std::string expected_sha_,line_,receipt_,diagnostics_;
    std::size_t expected_actors_{},output_bytes_{};
    std::uint64_t deadline_{};
    bool receipt_seen_{},invalid_output_{},discarded_{},timed_out_{},exited_{},stdout_eof_{},stderr_eof_{};
    int exit_code_{};
};
