#include "editor_local_draft_window_protocol.h"
#include <json.hpp>
#include <iostream>
#include <stdexcept>
#include <string>
using P=EditorLocalDraftWindowProtocol;using E=P::Event;using J=nlohmann::json;
void Need(bool b){if(!b)throw std::runtime_error("Live value protocol sequence assertion.");}
int main(){
    try{
        const std::string sha(64,'a');std::string error;
        const J k={{"host_pid",10},{"kernel_pid",11},{"local_sha256",sha},{"actors",2}};
        const J r={{"kind","local_draft_preview"},{"mode","window"},{"local_sha256",sha},{"actors",2},
            {"tick",1},{"revision",1},{"source_frame",2},{"present_frame",3},{"width",768},{"height",432},
            {"requires_external_review",true},{"reviewed",false},{"production",false},{"window",true}};
        J c=r;c.erase("source_frame");c["reason"]="stop";c["shutdown_complete"]=true;
        auto kernel=[&](const J& j){return "LocalDraftWindowKernelStart "+j.dump();};
        auto ready=[&](const J& j){return "LocalDraftWindowReady "+j.dump();};
        auto closed=[&](const J& j){return "LocalDraftWindowClosed "+j.dump();};
        auto observe=[&](P& p){Need(p.Consume(kernel(k),error)==E::Kernel&&p.KernelPid()==11&&!p.Observed());Need(p.ConfirmKernelObserved());};
        P p(sha,2,10);Need(p.Consume("ordinary diagnostic",error)==E::Other);observe(p);
        Need(p.Consume(ready(r),error)==E::Ready&&p.Ready());
        Need(p.Consume(closed(c),error)==E::Closed&&p.Closed());
        Need(p.Consume(ready(r),error)==E::Refused&&!error.empty());
        P early(sha,2,10);observe(early);auto z=c;z["window"]=false;
        for(auto key:{"tick","revision","present_frame","width","height"})z[key]=0;
        Need(early.Consume(closed(z),error)==E::Closed&&!early.Ready());
        const auto reject=[&](std::string line,int phase=0){
            P q(sha,2,10);
            if(phase>=1)observe(q);
            if(phase>=2)Need(q.Consume(ready(r),error)==E::Ready);
            Need(q.Consume(line,error)==E::Refused&&!error.empty());
            Need(q.Consume(kernel(k),error)==E::Refused);
        };
        reject(ready(r));reject(closed(c));reject(kernel(k),1);reject(ready(r),2);
        P pending(sha,2,10);Need(pending.Consume(kernel(k),error)==E::Kernel);
        Need(pending.Consume(ready(r),error)==E::Refused&&!pending.ConfirmKernelObserved());
        // A later exact identity hint can be used for independent process
        // observation/reap only; it never resurrects a refused protocol.
        Need(pending.ProbeKernel(kernel(k))==11&&!pending.Observed()&&!pending.Closed());
        Need(pending.Consume(ready(r),error)==E::Refused);
        auto wrong_hint=k;wrong_hint["host_pid"]=12;Need(!pending.ProbeKernel(kernel(wrong_hint)));
        P stop_before_ack(sha,2,10);
        Need(stop_before_ack.ProbeKernel(kernel(k))==11&&!stop_before_ack.Observed()&&!stop_before_ack.Ready());
        Need(stop_before_ack.Consume(ready(r),error)==E::Refused);
        auto bad=k;bad["host_pid"]=12;reject(kernel(bad));bad=k;bad["kernel_pid"]=10;reject(kernel(bad));
        bad=k;bad["actors"]=3;reject(kernel(bad));bad=k;bad["local_sha256"]=std::string(64,'b');reject(kernel(bad));
        reject("LocalDraftWindowKernelStart {bad");reject("LocalDraftWindowKernelStart "+std::string(4097,' '));
        reject("LocalDraftWindowKernelStart {\"host_pid\":10,"+k.dump().substr(1));
        bad=r;bad["window"]=false;reject(ready(bad),1);bad=r;bad["reviewed"]=true;reject(ready(bad),1);
        bad=r;bad["present_frame"]=2;reject(ready(bad),1);bad=r;bad["width"]=1281;reject(ready(bad),1);
        bad=c;bad["shutdown_complete"]=false;reject(closed(bad),2);bad=c;bad["reason"]="other";reject(closed(bad),2);
        bad=c;bad["revision"]=0;reject(closed(bad),2);reject("LocalDraftHostReceipt {}",1);
        P dup(sha,2,10);observe(dup);Need(dup.Consume(closed(z),error)==E::Closed);
        Need(dup.Consume(closed(z),error)==E::Refused);
        std::cout<<"Pure live JSON sequence validation only; no process, OS or renderer receipt generated.\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
