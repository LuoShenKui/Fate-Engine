#include "editor_local_draft_preview.h"
#include "editor_local_draft_preview_receipt.h"
#include "native_bounded_actor_draft.h"
#include "native_local_draft_preview_source.h"
#include <SDL3/SDL.h>
#include <array>
#include <stdexcept>
#include <unistd.h>

namespace
{
namespace fs=std::filesystem;
constexpr std::string_view prefix="LocalDraftHostReceipt ";
constexpr std::size_t output_limit=1024*1024,line_limit=65536,receipt_limit=4096;
std::string Utf8(const fs::path& path)
{
    const auto bytes=path.u8string();return {bytes.begin(),bytes.end()};
}
void Need(bool v,const char* message){if(!v)throw std::runtime_error(message);}
}

EditorLocalDraftPreview::~EditorLocalDraftPreview()
{
    // Normal editor close is blocked until reap. Even exceptional workspace
    // teardown must not kill the host and orphan its owned WorldKernel.
    std::string ignored;
    while(Running()){Poll(ignored);if(Running())SDL_Delay(10);}
}

bool EditorLocalDraftPreview::Start(const fs::path& path,std::string_view fingerprint,std::size_t actors,std::string& status)
{
    if(Running()){status="An offscreen preview check is still occupied.";return false;}
    try{
        Need(actors>=1&&actors<=4&&path.is_absolute()&&path==path.lexically_normal()&&
             path.filename()=="bounded.draft.project.json"&&fs::canonical(path)==path,
             "Preview requires the exact saved local bounded draft.");
        // A fresh strict decoder plus current byte-seal revalidation, no
        // reviewed opener and no authority passed across process boundary.
        auto draft=NativeBoundedActorDraftSession::Open(path,status);
        if(!draft)return false;
        auto typed=draft->PrepareLocalPreview(fingerprint,status);
        if(!typed)return false;
        Need(typed->RequiresExternalReview()&&typed->CandidateSha256()==fingerprint&&typed->ActorCount()==actors,
             "Saved draft identity/count changed; reopen or save a new candidate.");
        typed.reset();
        // Never use argv[0], PATH, shell, user-selected executable, or a
        // sibling binary. Revalidate the running image's canonical inode.
        const auto executable=fs::canonical("/proc/self/exe");
        Need(executable.filename()=="fate_native_room"&&
             fs::is_regular_file(fs::symlink_status(executable))&&fs::equivalent(executable,"/proc/self/exe"),
             "Offscreen check requires the same installed Fate Editor executable.");
        // Launch through this alive parent's procfs executable reference,
        // not a mutable directory entry (nor /proc/self in child context).
        const auto launch=fs::path("/proc")/std::to_string(::getpid())/"exe";
        Need(fs::equivalent(launch,"/proc/self/exe")&&fs::equivalent(launch,executable),
             "Cannot bind the installed editor to its running executable inode.");
        const std::array<std::string,4> values{Utf8(launch),"--smoke-local-draft-preview-headless",Utf8(path),std::string(fingerprint)};
        std::array<const char*,5> args{values[0].c_str(),values[1].c_str(),values[2].c_str(),values[3].c_str(),nullptr};
        // Prepare every allocating state before the child can exist.
        opened_=std::move(draft);
        expected_sha_=fingerprint;expected_actors_=actors;
        line_.clear();receipt_.clear();diagnostics_.clear();output_bytes_=0;
        receipt_seen_=invalid_output_=discarded_=timed_out_=exited_=stdout_eof_=stderr_eof_=false;exit_code_=0;
        status="Offscreen local draft check running. No window, review or Play.";
        Need(fs::equivalent(launch,"/proc/self/exe")&&fs::equivalent(launch,executable),
             "Installed Fate Editor changed before launch.");
        const auto props=SDL_CreateProperties();
        Need(props!=0,"Cannot configure offscreen preview child.");
        const bool configured=SDL_SetPointerProperty(props,SDL_PROP_PROCESS_CREATE_ARGS_POINTER,args.data())&&
            SDL_SetNumberProperty(props,SDL_PROP_PROCESS_CREATE_STDIN_NUMBER,SDL_PROCESS_STDIO_NULL)&&
            SDL_SetNumberProperty(props,SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER,SDL_PROCESS_STDIO_APP)&&
            SDL_SetNumberProperty(props,SDL_PROP_PROCESS_CREATE_STDERR_NUMBER,SDL_PROCESS_STDIO_APP);
        process_=configured?SDL_CreateProcessWithProperties(props):nullptr;
        SDL_DestroyProperties(props);
        if(!process_){opened_.reset();status="Could not start the same installed Editor offscreen check: "+std::string(SDL_GetError());return false;}
        deadline_=SDL_GetTicks()+120000;
        return true;
    }catch(const std::exception& e){opened_.reset();status=e.what();return false;}
}
void EditorLocalDraftPreview::Drain(bool stderr_pipe)
{
    auto& eof=stderr_pipe?stderr_eof_:stdout_eof_;
    if(eof)return;
    auto* pipe=stderr_pipe?static_cast<SDL_IOStream*>(SDL_GetPointerProperty(SDL_GetProcessProperties(process_),SDL_PROP_PROCESS_STDERR_POINTER,nullptr)):
        SDL_GetProcessOutput(process_);
    if(!pipe){invalid_output_=eof=true;return;}
    for(unsigned pass=0;pass<16;++pass){
        char block[4096];
        const auto n=SDL_ReadIO(pipe,block,sizeof(block));
        if(!n){
            const auto s=SDL_GetIOStatus(pipe);
            if(s==SDL_IO_STATUS_EOF)eof=true;
            else if(s!=SDL_IO_STATUS_NOT_READY){invalid_output_=true;eof=true;}
            break;
        }
        if(n>output_limit-output_bytes_){invalid_output_=true;output_bytes_=output_limit;}
        else output_bytes_+=n;
        if(stderr_pipe){
            diagnostics_.append(block,n);
            if(diagnostics_.size()>8192)diagnostics_.erase(0,diagnostics_.size()-8192);
            continue;
        }
        for(std::size_t i=0;i<n;++i){
            if(block[i]=='\n'){
                if(line_.starts_with(prefix)){
                    if(receipt_seen_||line_.size()>receipt_limit)invalid_output_=true;
                    else receipt_=line_.substr(prefix.size());
                    receipt_seen_=true;
                }
                line_.clear();
            }else if(line_.size()<line_limit)line_+=block[i];
            else invalid_output_=true;
        }
    }
}
void EditorLocalDraftPreview::DiscardResult(std::string& status)
{
    if(!Running())return;
    discarded_=true;
    status="Result discarded. Waiting for orderly child shutdown; editor remains occupied.";
}
void EditorLocalDraftPreview::Poll(std::string& status)
{
    if(!Running())return;
    Drain(false);Drain(true);
    if(!exited_)exited_=SDL_WaitProcess(process_,false,&exit_code_);
    if(!timed_out_&&SDL_GetTicks()>deadline_){
        timed_out_=true;
        status="Offscreen check timed out; still occupied until orderly child exit and reap. No forced termination.";
    }
    if(!exited_||!stdout_eof_||!stderr_eof_)return;
    SDL_DestroyProcess(process_);process_=nullptr;
    auto opened=std::move(opened_);opened_.reset();
    if(discarded_||timed_out_){
        status="Offscreen check ended and reaped; no result accepted (discarded or timed out).";return;
    }
    if(exit_code_!=0||invalid_output_||!line_.empty()||!receipt_seen_||!fate::editor_local_draft_detail::ReceiptMatches(receipt_,expected_sha_,expected_actors_)){
        status="Offscreen local draft check failed; no review, launch, or result accepted.";
        if(!diagnostics_.empty())status+="\n"+diagnostics_;
        return;
    }
    // Success is current only if the original opened local byte seal
    // still validates after the actual child has exited and been reaped.
    // No new hash/authority is minted and no file is modified.
    try{
        std::string error;
        Need(opened.has_value()&&opened->CandidateSha256()==expected_sha_&&
             fs::canonical(opened->ProjectFile())==opened->ProjectFile(),
             "The saved candidate path or fingerprint changed.");
        auto current=opened->PrepareLocalPreview(expected_sha_,error);
        if(!current)throw std::runtime_error(error);
        Need(current->RequiresExternalReview()&&current->CandidateSha256()==expected_sha_&&
             current->ActorCount()==expected_actors_,"The saved candidate actor identity changed.");
    }catch(const std::exception& e){
        status="Offscreen child ended and reaped, but the saved draft no longer validates. No current result accepted. "+std::string(e.what());
        return;
    }
    status="Offscreen local draft check completed (CPU/Vulkan, child exited and reaped; saved draft revalidated). Still UNREVIEWED; no window, Play or production admission.";
}
