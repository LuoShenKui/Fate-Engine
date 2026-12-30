#include "native_project.h"
#include "native_character_motion.h"
#include "native_original_skin_audit.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

using namespace fate::qa::original_skin;

int main(int argc,char** argv)
{
    try
    {
        Require(argc==3,"usage: signed Project new output JSON");
        const std::filesystem::path destination=argv[2];
        Require(!std::filesystem::exists(destination),"output already exists");
        std::string error;
        NativeProjectSource captured;
        auto p=LoadNativeProject(argv[1],error,&captured);
        Require(bool(p),error);
        Require(p->character&&p->character_locomotion&&p->character_binds_player,"signed original player Move required");
        const auto& ch=*p->character;
        Geometry geo(ch);
        const auto& body=ch.primitives.at(geo.primitive);
        const auto& verts=ch.vertex_streams.at(body.vertex_stream);
        const auto& skin=ch.skins.at(body.skin);
        const auto& clip=p->character_locomotion->clips[1];
        NativeCharacterMotion motion;
        Require(motion.Initialize(ch,clip),"actual Ozz Move initialization");
        J samples=J::array();
        // 17 native authored key phases plus 16 midpoint phases (48 Hz).
        constexpr unsigned divisions=32;
        for(unsigned index=0;index<=divisions;++index)
        {
            const float phase=static_cast<float>(index)/divisions;
            Require(motion.SampleLoop(clip.duration_seconds*phase),"actual Ozz sampled Move");
            const auto pose=motion.WorldPose();
            std::vector<V> positions;
            for(auto id:geo.indices)
            {
                const auto point=SkinPosition(verts.at(id),skin,pose);
                Require(bool(point),"actual native skin position");
                positions.push_back(Read(*point));
            }
            auto sample=geo.Sample(index,phase,pose,positions);
            std::cout<<"SkinSample,"<<index<<','<<phase<<','<<sample.at("inverted").size()<<','
                <<sample.at("inverted_arm_count").get<unsigned>()<<','<<sample.at("min_arm_normal_dot").get<double>()<<'\n';
            samples.push_back(std::move(sample));
        }
        const auto descriptor=J::parse(captured.project_bytes);
        const auto move_digest=descriptor.at("character").at("locomotion").at("move").at("sha256");
        const auto project_digest=picosha2::hash256_hex_string(captured.project_bytes.begin(),captured.project_bytes.end());
        J audit={{"schema","fate.native.original-skin-pose-audit.v1"},{"character_sha256",p->character_runtime_sha256},
            {"project_sha256",project_digest},{"signed_move_sha256",move_digest},
            {"material_sha256",p->character_material_sha256},{"primitive","Fate_BaseBody_v01"},
            {"duration_seconds",clip.duration_seconds},{"pose_source","actual NativeCharacterMotion Ozz Move / SkinPosition"},
            {"samples",samples}};
        audit.update(geo.Fields());
        std::ofstream output(destination,std::ios::binary);output<<audit.dump()<<'\n';Require(bool(output),"write proof");
        return 0;
    }
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
