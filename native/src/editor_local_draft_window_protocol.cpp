#include "editor_local_draft_window_protocol.h"
#include <json.hpp>
#include <set>
#include <stdexcept>
#include <limits>
#include <utility>
namespace {
using J=nlohmann::json;
void Need(bool b,const char* s){if(!b)throw std::runtime_error(s);}
J Strict(std::string_view bytes,std::size_t count){
    Need(bytes.size()<=4096,"Live protocol line too large.");
    std::set<std::string> keys;bool unique=true;
    auto j=J::parse(bytes,[&](int depth,J::parse_event_t event,J& p){
        if(event==J::parse_event_t::key)unique=unique&&depth==1&&keys.insert(p.get<std::string>()).second;
        return true;
    });
    Need(unique&&j.is_object()&&j.size()==count&&keys.size()==count,"Invalid live protocol fields.");
    return j;
}
std::uint64_t Num(const J& j,const char* k){const auto& v=j.at(k);Need(v.is_number_unsigned(),"Invalid live protocol integer.");return v.get<std::uint64_t>();}
bool Flag(const J& j,const char* k,bool v){return j.at(k).is_boolean()&&j.at(k).get<bool>()==v;}
void Source(const J& j,std::string_view sha,std::size_t n){
    Need(j.at("local_sha256").get<std::string>()==sha&&Num(j,"actors")==n,"Live protocol source mismatch.");
}
void Mode(const J& j){
    Need(j.at("kind")=="local_draft_preview"&&j.at("mode")=="window"&&Flag(j,"requires_external_review",true)&&
         Flag(j,"reviewed",false)&&Flag(j,"production",false),"Live protocol authority mismatch.");
}
bool Size(const J& j){return Num(j,"width")>=1&&Num(j,"width")<=1280&&Num(j,"height")>=1&&Num(j,"height")<=800;}
}
EditorLocalDraftWindowProtocol::EditorLocalDraftWindowProtocol(std::string sha,std::size_t actors,std::uint64_t host)
    :sha_(std::move(sha)),actors_(actors),host_(host){}
bool EditorLocalDraftWindowProtocol::ConfirmKernelObserved(){
    if(phase_!=Phase::KernelProposed){phase_=Phase::Failed;return false;}
    phase_=Phase::Observed;return true;
}
std::optional<std::uint64_t> EditorLocalDraftWindowProtocol::ProbeKernel(std::string_view data)const{
    constexpr std::string_view tag="LocalDraftWindowKernelStart ";
    try{
        if(!data.starts_with(tag))return {};
        const auto j=Strict(data.substr(tag.size()),4);Source(j,sha_,actors_);
        const auto pid=Num(j,"kernel_pid");
        Need(Num(j,"host_pid")==host_&&pid>0&&pid!=host_&&pid<=std::numeric_limits<std::int32_t>::max(),"Live kernel PID mismatch.");
        return pid;
    }catch(const std::exception&){return {};}
}
EditorLocalDraftWindowProtocol::Event EditorLocalDraftWindowProtocol::Consume(std::string_view data,std::string& error){
    constexpr std::string_view kernel_tag="LocalDraftWindowKernelStart ",ready_tag="LocalDraftWindowReady ",closed_tag="LocalDraftWindowClosed ";
    try{
        Need(phase_!=Phase::Failed,"Live protocol already refused.");
        if(data.starts_with(kernel_tag)){
            Need(phase_==Phase::Initial,"Unexpected live kernel observation.");
            const auto pid=ProbeKernel(data);Need(pid.has_value(),"Invalid live kernel identity fields.");
            kernel_pid_=*pid;
            phase_=Phase::KernelProposed;error.clear();return Event::Kernel;
        }
        if(data.starts_with(ready_tag)){
            Need(phase_==Phase::Observed,"Unexpected live READY.");
            const auto j=Strict(data.substr(ready_tag.size()),14);Source(j,sha_,actors_);Mode(j);
            const auto sf=Num(j,"source_frame"),pf=Num(j,"present_frame");
            Need(Size(j)&&Flag(j,"window",true)&&Num(j,"tick")>0&&Num(j,"revision")>0&&sf>0&&pf>sf&&
                 pf<=UINT32_MAX,"Invalid actual live presentation counters.");
            tick_=Num(j,"tick");revision_=Num(j,"revision");present_=pf;
            ready_=true;phase_=Phase::Ready;error.clear();return Event::Ready;
        }
        if(data.starts_with(closed_tag)){
            Need(phase_==Phase::Observed||phase_==Phase::Ready,"Unexpected live CLOSED.");
            const auto j=Strict(data.substr(closed_tag.size()),15);Source(j,sha_,actors_);Mode(j);
            const auto reason=j.at("reason").get<std::string>();
            Need(reason=="stop"||reason=="eof"||reason=="close"||reason=="escape"||reason=="time_limit","Unknown live closure reason.");
            Need(Flag(j,"shutdown_complete",true)&&Flag(j,"window",ready_),"Invalid live shutdown flags.");
            const auto tick=Num(j,"tick"),rev=Num(j,"revision"),pf=Num(j,"present_frame");
            Need(ready_?(Size(j)&&tick>=tick_&&rev>=revision_&&pf>=present_&&pf<=UINT32_MAX):
                 (tick==0&&rev==0&&pf==0&&Num(j,"width")==0&&Num(j,"height")==0),"Live closed presentation counters mismatch.");
            phase_=Phase::Closed;error.clear();return Event::Closed;
        }
        if(data.starts_with("LocalDraftHostReceipt")||data.starts_with("LocalDraftWindowKernelStart")||
           data.starts_with("LocalDraftWindowReady")||data.starts_with("LocalDraftWindowClosed"))
            throw std::runtime_error("Foreign or malformed live protocol line.");
        error.clear();return Event::Other;
    }catch(const std::exception& e){phase_=Phase::Failed;error=e.what();return Event::Refused;}
}
