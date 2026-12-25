#include "native_edit_session.h"
#include "native_project_files.h"

#include <filesystem>
#include <iostream>
#include <map>
#include <limits>
#include <string_view>
#include <json.hpp>

namespace fs=std::filesystem;
int BaseFace(const char* source)
{
    const auto path=fs::u8path(source);
    const auto snapshot=[&] {
        std::map<fs::path,std::string> files;
        for (const auto& e:fs::directory_iterator(path.parent_path()))
            if (e.is_regular_file() && e.path()!=path)
                files.emplace(e.path().filename(),ReadNativeSourceFile(e.path()));
        return files;
    };
    const auto bytes=ReadNativeSourceFile(path);
    const auto dependencies=snapshot();
    std::string error;
    auto edit=NativeEditSession::Open(source,error);
    if (!edit || !edit->Project().character_facial_presentation ||
        !edit->Project().character_facial_presentation->expression) return 10;
    const auto original=*edit->Project().character_facial_presentation->expression;
    for (const float invalid:{-.01F,1.01F,std::numeric_limits<float>::quiet_NaN(),original.weight})
        if (edit->ConfigureBaseFacialStrength(invalid,error) || error.empty() ||
            ReadNativeSourceFile(path)!=bytes || snapshot()!=dependencies) return 11;
    bool called=false;
    auto reject=edit->ConfigureBaseFacialStrength(.04F,error,[&](const NativeProject& candidate,std::string& why) {
        called=candidate.character_facial_presentation &&
            candidate.character_facial_presentation->expression->weight==.04F;
        why="Rejected nested viewport on purpose";
        return false;
    });
    if (reject || !called || error!="Rejected nested viewport on purpose" ||
        ReadNativeSourceFile(path)!=bytes || snapshot()!=dependencies) return 12;
    auto next=edit->ConfigureBaseFacialStrength(.04F,error);
    auto reopened=NativeEditSession::Open(source,error);
    if (!next || !reopened || reopened->Project().character_facial_presentation->expression->weight!=.04F ||
        snapshot()!=dependencies) return 13;
    auto a=nlohmann::json::parse(bytes),b=nlohmann::json::parse(ReadNativeSourceFile(path));
    a["character"]["facial_presentation"]["expression"]["weight"]=b["character"]["facial_presentation"]["expression"]["weight"];
    if (a!=b) return 14;
    const auto revised=ReadNativeSourceFile(path);
    if (edit->ConfigureBaseFacialStrength(.08F,error) || error.find("changed on disk")==std::string::npos ||
        ReadNativeSourceFile(path)!=revised) return 15;
    auto clear=reopened->ConfigureBaseFacialStrength(original.weight,error);
    auto cold=NativeEditSession::Open(source,error);
    if (!clear || !cold || cold->Project().character_facial_presentation->expression->weight!=original.weight ||
        snapshot()!=dependencies) return 16;
    b=nlohmann::json::parse(ReadNativeSourceFile(path)); a=nlohmann::json::parse(bytes);
    b["character"]["facial_presentation"]["expression"]["weight"]=a["character"]["facial_presentation"]["expression"]["weight"];
    if (a!=b) return 17;
    std::cout<<"Base expression strength saved, cold-opened, restored; other facial states and dependencies exact; invalid, stale and failed preflight rejected.\n";
    return 0;
}
int main(int argc,char** argv)
{
    if (argc==3 && std::string_view(argv[2])=="--base-face") return BaseFace(argv[1]);
    if (argc!=2) return 1;
    const auto path=fs::u8path(argv[1]);
    const auto snapshot=[&] {
        std::map<fs::path,std::string> files;
        for (const auto& entry : fs::directory_iterator(path.parent_path()))
            if (entry.is_regular_file() && entry.path()!=path)
                files.emplace(entry.path().filename(),ReadNativeSourceFile(entry.path()));
        return files;
    };
    const auto dependencies=snapshot();
    const auto bytes=ReadNativeSourceFile(path);
    std::string error;
    auto edit=NativeEditSession::Open(argv[1],error);
    if (!edit || !edit->Project().character_motion || edit->Project().character_pose_hz!=0)
    {
        std::cerr<<error<<'\n';
        return 2;
    }
    auto invalid=edit->ConfigureCharacterPoseExposure(13,error);
    if (invalid || error.empty() || ReadNativeSourceFile(path)!=bytes) return 3;
    bool checked=false;
    auto rejected=edit->ConfigureCharacterPoseExposure(12,error,
        [&](const NativeProject& candidate,std::string& diagnostic) {
            checked=candidate.character_pose_hz==12;
            diagnostic="Preview failed on purpose.";
            return false;
        });
    if (rejected || !checked || error!="Preview failed on purpose." ||
        ReadNativeSourceFile(path)!=bytes || snapshot()!=dependencies) return 4;

    auto saved=edit->ConfigureCharacterPoseExposure(12,error);
    auto reopened=NativeEditSession::Open(argv[1],error);
    if (!saved || !reopened || reopened->Project().character_pose_hz!=12 || snapshot()!=dependencies)
    {
        std::cerr<<error<<'\n';
        return 5;
    }
    const auto revised=ReadNativeSourceFile(path);
    if (revised==bytes || edit->ConfigureCharacterPoseExposure(8,error) ||
        error.find("changed on disk")==std::string::npos || ReadNativeSourceFile(path)!=revised) return 6;
    auto thirty=reopened->ConfigureCharacterPoseExposure(30,error);
    auto thirty_cold=NativeEditSession::Open(argv[1],error);
    if (!thirty || !thirty_cold || thirty_cold->Project().character_pose_hz!=30 ||
        snapshot()!=dependencies) return 8;
    const auto thirty_bytes=ReadNativeSourceFile(path);
    for (int invalid_rate : {25,29,31,60})
        if (thirty_cold->ConfigureCharacterPoseExposure(invalid_rate,error) || error.empty() ||
            ReadNativeSourceFile(path)!=thirty_bytes || snapshot()!=dependencies) return 9;
    auto clear=thirty_cold->ConfigureCharacterPoseExposure(0,error);
    auto reset=NativeEditSession::Open(argv[1],error);
    if (!clear || !reset || reset->Project().character_pose_hz ||
        ReadNativeSourceFile(path).find("presentation_pose_hz")!=std::string::npos || snapshot()!=dependencies)
    {
        std::cerr<<error<<'\n';
        return 7;
    }
    std::cout << "Pose exposure saved, cold-opened and cleared; invalid/stale/failed preflight writes rolled back; dependencies byte-identical.\n";
}
