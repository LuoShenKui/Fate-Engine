#include "editor_local_draft_window.h"
#include <SDL3/SDL.h>
#include "editor_local_draft_window_protocol.h"
#include <array>
#include <charconv>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <limits>
#include <sys/syscall.h>
#include <sys/stat.h>
#include <poll.h>
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>

namespace {
namespace fs=std::filesystem;
void Need(bool b,const char* s){if(!b)throw std::runtime_error(s);}
std::string Text(const fs::path& p){const auto u=p.u8string();return {u.begin(),u.end()};}
struct Proc {pid_t pid{},parent{},group{};std::uint64_t start{};bool operator==(const Proc&)const=default;};
fs::path ProcFile(pid_t p,const char* file){return fs::path("/proc")/std::to_string(p)/file;}
std::optional<Proc> ReadProc(pid_t pid){
    std::ifstream in(ProcFile(pid,"stat"),std::ios::binary);
    std::array<char,8192> bytes{};in.read(bytes.data(),bytes.size());
    const auto count=in.gcount();if(count<=0||count==static_cast<std::streamsize>(bytes.size()))return {};
    const std::string row(bytes.data(),static_cast<std::size_t>(count));const auto end=row.rfind(')');
    if(end==std::string::npos||end+2>=row.size())return {};
    std::istringstream fields(row.substr(end+2));char state{};Proc p;p.pid=pid;
    if(!(fields>>state>>p.parent>>p.group))return {};
    std::string skip;for(int i=0;i<16;++i)if(!(fields>>skip))return {};
    if(!(fields>>p.start)||!p.start)return {};
    return p;
}
struct FileId{dev_t dev{};ino_t ino{};};
FileId FileIdentity(const fs::path& p){
    struct stat s{};Need(::stat(p.c_str(),&s)==0&&S_ISREG(s.st_mode),"Cannot verify actual executable inode.");
    return {s.st_dev,s.st_ino};
}
bool SameFile(const fs::path& p,FileId id){
    struct stat s{};return ::stat(p.c_str(),&s)==0&&S_ISREG(s.st_mode)&&s.st_dev==id.dev&&s.st_ino==id.ino;
}
struct ProcessIdentity{
    Proc proc{};int fd=-1;
    ~ProcessIdentity(){if(fd>=0)::close(fd);}
    bool Capture(pid_t pid,pid_t parent,pid_t group,FileId executable){
        const auto before=ReadProc(pid);
        if(!before||before->parent!=parent||before->group!=group||!SameFile(ProcFile(pid,"exe"),executable))return false;
#ifdef SYS_pidfd_open
        const int handle=static_cast<int>(::syscall(SYS_pidfd_open,pid,0));
        if(handle<0)return false;
        const auto after=ReadProc(pid);pollfd p{handle,POLLIN,0};
        if(after!=before||!SameFile(ProcFile(pid,"exe"),executable)||::poll(&p,1,0)!=0){::close(handle);return false;}
        proc=*before;fd=handle;return true;
#else
        return false;
#endif
    }
    bool Gone()const{
        if(fd<0)return false;pollfd p{fd,POLLIN,0};
        if(::poll(&p,1,0)!=1||!(p.revents&POLLIN))return false;
        // A zombie with the same starttime is not a reaped child.
        const auto now=ReadProc(proc.pid);
        if(now)return now->start!=proc.start;
        struct stat st{};return ::stat(ProcFile(proc.pid,"stat").c_str(),&st)!=0&&(errno==ENOENT||errno==ESRCH);
    }
};

}
struct EditorLocalDraftWindow::State{
    SDL_Process* process{};std::optional<NativeBoundedActorDraftSession> opened;
    std::string sha,line,diagnostics;std::size_t actors{},bytes{};
    ProcessIdentity host,kernel;FileId editor_file,kernel_file;
    pid_t host_pid{},group{};std::uint64_t deadline{};
    std::optional<EditorLocalDraftWindowProtocol> protocol;
    bool observed{},ready{},closed{},stopping{},invalid{},exited{},out_eof{},err_eof{},stop_requested{};
    int code{};
    void EndInput(bool send_stop){
        if(stopping)return;stopping=true;
        auto* pipe=SDL_GetProcessInput(process);
        if(!pipe){invalid=true;return;}
        // Before ACK use bare EOF only. After ACK but before READY, bare EOF
        // avoids pipelining STOP with observation; after READY send STOP+EOF.
        if(send_stop&&ready){constexpr std::string_view token="STOP\n";if(SDL_WriteIO(pipe,token.data(),token.size())!=token.size())invalid=true;}
        if(!SDL_CloseIO(pipe))invalid=true;
    }
    void Fail(std::string_view error){
        invalid=true;diagnostics=std::string(error).substr(0,8192);EndInput(false);
    }
    bool CaptureKernel(std::uint64_t kp){
        if(kernel.fd>=0)return kernel.proc.pid==static_cast<pid_t>(kp);
        return kp>0&&kp<=static_cast<unsigned>(std::numeric_limits<pid_t>::max())&&
            ReadProc(host_pid)==std::optional{host.proc}&&SameFile(ProcFile(host_pid,"exe"),editor_file)&&
            kernel.Capture(static_cast<pid_t>(kp),host_pid,group,kernel_file);
    }
    void Line(std::string_view data,std::string& status){
        // Cancellation/invalid startup may race a real booted kernel's
        // already-written identity line. Observe it for reap even after stop,
        // without advancing protocol authority or sending any ACK.
        if(stopping||invalid){
            if(protocol&&kernel.fd<0){
                if(const auto kp=protocol->ProbeKernel(data);kp&&CaptureKernel(*kp)){
                    if(!observed){
                        invalid=true;
                        status="Live stop before observation acknowledgment; verified kernel identity retained until actual reap.";
                    }
                }
            }
            // An ACK already sent before stop permits normal CLOSED/READY
            // drain; wholly unobserved or invalid startup cannot accept one.
            if(!observed||invalid)return;
        }
        try{
            Need(protocol.has_value(),"Live process protocol unavailable.");
            std::string error;
            const auto event=protocol->Consume(data,error);
            using Event=EditorLocalDraftWindowProtocol::Event;
            if(event==Event::Refused)throw std::runtime_error(error);
            if(event==Event::Kernel){
                Need(CaptureKernel(protocol->KernelPid()),"Cannot independently verify actual live kernel process.");
                Need(!stopping&&!invalid,"Live observation acknowledgment refused after stop.");
                auto* input=SDL_GetProcessInput(process);constexpr std::string_view ack="OBSERVED\n";
                Need(input&&SDL_WriteIO(input,ack.data(),ack.size())==ack.size()&&protocol->ConfirmKernelObserved(),
                     "Cannot acknowledge exact kernel observation.");
                observed=true;status="Verified local companion/kernel; waiting for actual native window presentation acknowledgment.";
            }else if(event==Event::Ready){
                ready=true;
                if(!stopping)status="Local unreviewed preview window: native backbuffer presentation acknowledged. Close its window or request stop. No review or Play.";
            }else if(event==Event::Closed){
                closed=true;EndInput(false);status="Local companion reported shutdown; waiting for actual process exit and verified reap.";
            }
        }catch(const std::exception& e){Fail(e.what());status="Live preview protocol refused; waiting for orderly exit.";}
    }
    void Drain(bool err,std::string& status){
        auto& eof=err?err_eof:out_eof;if(eof)return;
        auto* pipe=err?static_cast<SDL_IOStream*>(SDL_GetPointerProperty(SDL_GetProcessProperties(process),SDL_PROP_PROCESS_STDERR_POINTER,nullptr)):SDL_GetProcessOutput(process);
        if(!pipe){eof=true;Fail("Missing live companion pipe.");return;}
        for(unsigned pass=0;pass<16;++pass){
            char block[4096];const auto n=SDL_ReadIO(pipe,block,sizeof(block));
            if(!n){const auto s=SDL_GetIOStatus(pipe);if(s==SDL_IO_STATUS_EOF)eof=true;else if(s!=SDL_IO_STATUS_NOT_READY){eof=true;Fail("Live pipe read failed.");}break;}
            if(n>1024*1024-bytes){bytes=1024*1024;Fail("Live output budget exceeded.");}else bytes+=n;
            if(err){diagnostics.append(block,n);if(diagnostics.size()>8192)diagnostics.erase(0,diagnostics.size()-8192);continue;}
            for(std::size_t i=0;i<n;++i){
                if(block[i]=='\n'){Line(line,status);line.clear();}
                else if(line.size()<65536)line+=block[i];
                else Fail("Live line exceeds budget.");
            }
        }
    }
};
EditorLocalDraftWindow::EditorLocalDraftWindow()=default;
EditorLocalDraftWindow::~EditorLocalDraftWindow(){
    std::string ignored;if(Running())Stop(ignored);
    while(Running()){Poll(ignored);if(Running())SDL_Delay(10);}
}
bool EditorLocalDraftWindow::Running()const noexcept{return state_&&state_->process;}
bool EditorLocalDraftWindow::Start(const fs::path& path,std::string_view sha,std::size_t actors,std::string& status){
    if(Running())return false;
    try{
        Need(actors>=1&&actors<=4&&path.is_absolute()&&path==path.lexically_normal()&&path.filename()=="bounded.draft.project.json"&&fs::canonical(path)==path,"Live preview requires exact saved local draft.");
        auto draft=NativeBoundedActorDraftSession::Open(path,status);if(!draft)return false;
        auto typed=draft->PrepareLocalPreview(sha,status);if(!typed)return false;
        Need(typed->RequiresExternalReview()&&typed->CandidateSha256()==sha&&typed->ActorCount()==actors,"Live draft identity/count changed.");
        typed.reset();
        const auto executable=fs::canonical("/proc/self/exe");
        Need(executable.filename()=="fate_native_room"&&fs::is_regular_file(fs::symlink_status(executable)),"Live preview needs exact installed Editor.");
        const auto kernel=executable.parent_path()/"fate_world_kernel";
        Need(fs::canonical(kernel)==kernel&&fs::is_regular_file(fs::symlink_status(kernel)),"Live preview requires installed WorldKernel sibling.");
        auto next=std::make_unique<State>();next->opened=std::move(draft);next->sha=sha;next->actors=actors;
        next->editor_file=FileIdentity(executable);next->kernel_file=FileIdentity(kernel);next->group=::getpgrp();
        const auto launch=ProcFile(::getpid(),"exe");Need(SameFile(launch,next->editor_file),"Installed Editor inode changed.");
        const std::array<std::string,5> values{Text(launch),"--local-draft-preview-window",Text(path),std::string(sha),"--parent-observed-kernel"};
        std::array<const char*,6> argv{values[0].c_str(),values[1].c_str(),values[2].c_str(),values[3].c_str(),values[4].c_str(),nullptr};
        const auto props=SDL_CreateProperties();Need(props!=0,"Cannot configure live companion.");
        const bool ok=SDL_SetPointerProperty(props,SDL_PROP_PROCESS_CREATE_ARGS_POINTER,argv.data())&&
            SDL_SetNumberProperty(props,SDL_PROP_PROCESS_CREATE_STDIN_NUMBER,SDL_PROCESS_STDIO_APP)&&
            SDL_SetNumberProperty(props,SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER,SDL_PROCESS_STDIO_APP)&&
            SDL_SetNumberProperty(props,SDL_PROP_PROCESS_CREATE_STDERR_NUMBER,SDL_PROCESS_STDIO_APP);
        next->process=ok?SDL_CreateProcessWithProperties(props):nullptr;SDL_DestroyProperties(props);
        if(!next->process){status="Could not start exact live Editor companion.";return false;}
        state_=std::move(next);auto& s=*state_;s.deadline=SDL_GetTicks()+120000;
        const auto pid=SDL_GetNumberProperty(SDL_GetProcessProperties(s.process),SDL_PROP_PROCESS_PID_NUMBER,0);
        if(pid<=0||pid>std::numeric_limits<pid_t>::max()||!s.host.Capture(static_cast<pid_t>(pid),::getpid(),s.group,s.editor_file))
            s.Fail("Cannot independently verify exact live Editor companion.");
        else {s.host_pid=static_cast<pid_t>(pid);s.protocol.emplace(s.sha,s.actors,static_cast<std::uint64_t>(pid));}
        status=s.invalid?"Live companion identity refused; waiting for orderly exit.":"Starting local unreviewed companion; no native presentation yet.";
        return true;
    }catch(const std::exception& e){if(Running()){state_->Fail(e.what());status="Live companion refused; waiting for exit.";return true;}status=e.what();return false;}
}
void EditorLocalDraftWindow::Stop(std::string& status){
    if(!Running())return;state_->stop_requested=true;state_->EndInput(true);status="Local preview stop requested; editor remains occupied until orderly shutdown and reap.";
}
void EditorLocalDraftWindow::Poll(std::string& status){
    if(!Running())return;auto& s=*state_;
    s.Drain(false,status);s.Drain(true,status);
    if(!s.exited)s.exited=SDL_WaitProcess(s.process,false,&s.code);
    if(!s.ready&&!s.stopping&&SDL_GetTicks()>s.deadline){s.Fail("Live startup timed out.");status="Live startup timed out; occupied until actual shutdown.";}
    if(!s.exited||!s.out_eof||!s.err_eof)return;
    // If a verified kernel identity is still live (or not demonstrably
    // reaped), retain the occupied editor while polling. No signal/kill.
    if(s.kernel.fd>=0&&!s.kernel.Gone()){
        status="Live companion exited; verified WorldKernel is not yet demonstrably reaped. Editor remains occupied.";return;
    }
    SDL_DestroyProcess(s.process);s.process=nullptr;
    if(s.code!=0||s.invalid||!s.closed||!s.line.empty()||!s.host.Gone()||!s.kernel.Gone()){
        status="Local live preview ended without verified complete lifecycle; no presentation/closure acceptance. "+s.diagnostics;return;
    }
    try{
        std::string error;auto typed=s.opened->PrepareLocalPreview(s.sha,error);
        Need(typed&&typed->RequiresExternalReview()&&typed->ActorCount()==s.actors&&typed->CandidateSha256()==s.sha,"Saved draft no longer validates after live preview.");
        status=s.ready?"Local unreviewed preview closed and exact processes reaped; saved draft revalidated.":"Local preview stopped before any window presentation; exact processes reaped.";
    }catch(const std::exception& e){status="Local companion closed and reaped; no current saved-draft result accepted. "+std::string(e.what());}
}
