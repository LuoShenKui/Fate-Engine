#include "editor_local_draft_preview_receipt.h"
#include <json.hpp>
#include <iostream>
#include <string>
#include <utility>
#include <cstdint>
#include <limits>

int main()
{
    using fate::editor_local_draft_detail::ReceiptMatches;
    using nlohmann::json;
    const std::string sha(64,'a');
    const json actual={{"kind","local_draft_preview"},{"mode","headless"},{"local_sha256",sha},{"actors",3u},
        {"tick",9u},{"frame",42u},{"revision",4u},{"width",640u},{"height",360u},{"nonuniform_rgb",65u},
        {"moved_rgb",90u},{"paused",true},{"resized",true},{"quit",true},{"shutdown_complete",true},
        {"requires_external_review",true},{"reviewed",false},{"production",false},{"window",false}};
    if(!ReceiptMatches(actual.dump(),sha,3))return 1;
    const auto bad=[&](const char* key,json value){auto j=actual;j[key]=std::move(value);return !ReceiptMatches(j.dump(),sha,3);};
    if(!bad("kind","other")||!bad("mode","window")||!bad("local_sha256",std::string(64,'b'))||
       !bad("actors",2u)||!bad("tick",0u)||!bad("tick",6u)||!bad("tick",53u)||!bad("tick",std::numeric_limits<std::uint64_t>::max())||
       !bad("frame",-1)||!bad("frame",3u)||!bad("frame",std::uint64_t{1}<<32)||!bad("revision",1u)||!bad("revision",3u)||!bad("revision",5u)||!bad("width",768u)||
       !bad("height",0u)||!bad("nonuniform_rgb",15u)||!bad("moved_rgb",768u*432u+1u)||!bad("paused",1)||
       !bad("resized",false)||!bad("quit",false)||!bad("shutdown_complete",false)||
       !bad("requires_external_review",false)||!bad("reviewed",true)||!bad("production",true)||!bad("window",true)||
       ReceiptMatches(actual.dump(),sha,4)||ReceiptMatches(actual.dump(),"wrong",3))return 2;
    auto missing=actual;missing.erase("quit");
    auto extra=actual;extra["extra"]=true;
    const auto duplicate=std::string("{\"actors\":3,")+actual.dump().substr(1);
    if(ReceiptMatches(missing.dump(),sha,3)||ReceiptMatches(extra.dump(),sha,3)||
       ReceiptMatches(duplicate,sha,3)||ReceiptMatches(actual.dump()+"\n{}",sha,3)||
       ReceiptMatches("",sha,3)||ReceiptMatches(std::string(4097,' '),sha,3))return 3;
    std::cout<<"Strict finite local draft receipt value protocol passed; no child/runtime execution.\n";
}
