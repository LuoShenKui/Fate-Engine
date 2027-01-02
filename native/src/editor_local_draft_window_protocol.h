#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// Pure value protocol only. No process, renderer, OS window or review
// authority. The actual supervisor confirms independent kernel observation.
class EditorLocalDraftWindowProtocol final
{
public:
    enum class Event { Other, Kernel, Ready, Closed, Refused };
    EditorLocalDraftWindowProtocol(std::string sha,std::size_t actors,std::uint64_t host);
    Event Consume(std::string_view line,std::string& error);
    bool ConfirmKernelObserved();
    // Value-only identity hint for shutdown observation even after refusal.
    // Does not advance the protocol or permit an ACK/READY.
    std::optional<std::uint64_t> ProbeKernel(std::string_view line)const;
    std::uint64_t KernelPid()const noexcept{return kernel_pid_;}
    bool Observed()const noexcept{return phase_==Phase::Observed||phase_==Phase::Ready||phase_==Phase::Closed;}
    bool Ready()const noexcept{return ready_;}
    bool Closed()const noexcept{return phase_==Phase::Closed;}
private:
    enum class Phase { Initial, KernelProposed, Observed, Ready, Closed, Failed };
    std::string sha_;
    std::size_t actors_{};
    std::uint64_t host_{},kernel_pid_{},tick_{},revision_{},present_{};
    Phase phase_=Phase::Initial;
    bool ready_{};
};
