#include "anime_ramp.h"
#include "artist_material_region.h"
#include <json.hpp>
#include <iostream>
#include <stdexcept>
using nlohmann::json;
int main()
{
    const auto ramp=[](float v){return json{{"colors",json::array({{{"r",v},{"g",v},{"b",v}}})},
        {"thresholds",json::array()},{"softness",json::array()},{"antialias",true}};};
    json doc={{"schemaVersion",1},{"id","fate.artist.region"},{"version","1.0.0"},{"track","NPR_ARTISTIC"},
        {"style","ANIME"},{"defaultRamp",ramp(.2F)},{"materialOverrides",json::array({
        {{"semantic","Cloth"},{"region",""},{"ramp",ramp(.4F)}},
        {{"semantic","Cloth"},{"region","Artist.DarkFabric"},{"ramp",ramp(.8F)}}})}};
    auto parse=[&](const json& d){return ParseAnimeRampProfile(d.dump(),"artist-region-test");};
    auto p=parse(doc);
    if(p.ForMaterial("Cloth","Artist.DarkFabric").colors[0][0]!=.8F||
       p.ForMaterial("Cloth","Artist.Other").colors[0][0]!=.4F||
       p.ForMaterial("Cloth").colors[0][0]!=.4F||
       p.ForMaterial("Hair","Artist.DarkFabric").colors[0][0]!=.2F||
       !ValidArtistMaterialRegion("Artist.A_b-9")||
       !ValidArtistMaterialRegion("Artist."+std::string(24,'A')))return 1;
    auto reject=[&](const json& d){try{(void)parse(d);return false;}catch(const std::exception&){return true;}};
    for(const std::string bad:{"Artist.","Artist.1fabric","Artist.Dark/Fabric","Artist.Dark\n","Artist.暗布","artist.DarkFabric"})
    {
        auto q=doc;q["materialOverrides"][1]["region"]=bad;
        if(ValidArtistMaterialRegion(bad)||!reject(q))return 2;
    }
    auto q=doc;q["materialOverrides"][1]["region"]="Artist."+std::string(25,'A');
    if(!reject(q))return 3;
    q=doc;q["materialOverrides"].push_back(q["materialOverrides"][1]);
    if(!reject(q))return 4;
    q=doc;q["materialOverrides"][1]["region"]="Face";
    if(!reject(q))return 5;
    std::cout<<"Artist-specific exact binding, semantic fallback and nine malformed/duplicate cases passed\n";
}
