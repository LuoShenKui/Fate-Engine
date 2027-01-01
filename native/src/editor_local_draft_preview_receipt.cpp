#include "editor_local_draft_preview_receipt.h"
#include <json.hpp>
#include <cstdint>
#include <algorithm>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>

bool fate::editor_local_draft_detail::ReceiptMatches(std::string_view bytes,std::string_view sha,std::size_t actors)
{
    if(bytes.empty()||bytes.size()>4096||sha.size()!=64||actors<1||actors>4||
       !std::ranges::all_of(sha,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');}))return false;
    try{
        using json=nlohmann::json;
        std::set<std::string> keys;
        bool unique=true;
        auto j=json::parse(bytes,[&](int depth,json::parse_event_t event,json& parsed){
            if(event==json::parse_event_t::key)
                unique=unique&&depth==1&&keys.emplace(parsed.get<std::string>()).second;
            return true;
        });
        const auto number=[&](const char* key){const auto& v=j.at(key);if(!v.is_number_unsigned())throw std::runtime_error("nonunsigned receipt value");return v.get<std::uint64_t>();};
        const auto flag=[&](const char* key,bool value){const auto& v=j.at(key);return v.is_boolean()&&v.get<bool>()==value;};
        return unique&&j.is_object()&&j.size()==19&&keys.size()==19&&
            j.at("kind").get<std::string>()=="local_draft_preview"&&j.at("mode").get<std::string>()=="headless"&&
            j.at("local_sha256").get<std::string>()==sha&&number("actors")==actors&&
            number("tick")>=5&&number("tick")<=49&&(number("tick")-1)%4==0&&
            number("frame")>=4&&number("frame")<=std::numeric_limits<std::uint32_t>::max()&&
            number("revision")==4&&number("width")==640&&number("height")==360&&
            number("nonuniform_rgb")>=16&&number("nonuniform_rgb")<=640*360&&
            number("moved_rgb")>=16&&number("moved_rgb")<=768*432&&
            flag("paused",true)&&flag("resized",true)&&flag("quit",true)&&flag("shutdown_complete",true)&&
            flag("requires_external_review",true)&&flag("reviewed",false)&&flag("production",false)&&flag("window",false);
    }catch(const std::exception&){return false;}
}
