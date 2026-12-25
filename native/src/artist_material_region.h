#pragma once
#include <string_view>

// Explicit, host-neutral opt-in artist material region. Existing built-in
// regions are unchanged; arbitrary legacy material labels still use fallback.
// ASCII prevents case/Unicode normalization and path syntax ambiguities.
inline bool ValidArtistMaterialRegion(std::string_view region)
{
    constexpr std::string_view prefix="Artist.";
    if (!region.starts_with(prefix) || region.size()<=prefix.size() || region.size()>31) return false;
    const auto name=region.substr(prefix.size());
    const auto letter=[](char c){return (c>='A'&&c<='Z')||(c>='a'&&c<='z');};
    if(!letter(name.front()))return false;
    for(const char c:name)
        if(!letter(c)&&!(c>='0'&&c<='9')&&c!='_'&&c!='-')return false;
    return true;
}
