#include "native_edit_session.h"
#include "native_project_files.h"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <map>
#include <string_view>

namespace fs=std::filesystem;

int main(int argc,char** argv)
{
    if (argc!=3) return 1;
    const auto path=fs::u8path(argv[1]);
    const auto slot=std::string(argv[2]);
    const auto snapshot=[&] {
        std::map<fs::path,std::string> values;
        for (const auto& entry:fs::recursive_directory_iterator(path.parent_path()))
            if (entry.is_regular_file()) values.emplace(entry.path(),ReadNativeSourceFile(entry.path()));
        return values;
    };
    std::string error;
    auto edit=NativeEditSession::Open(argv[1],error);
    if (!edit || !edit->Project().character) {std::cerr<<error<<'\n';return 2;}
    const auto before=snapshot();
    const auto original=edit->CurrentCharacterCameraMorphs(slot);
    if (original.empty() || original.front().peak_weight>=.99F) return 3;
    auto higher=original;
    higher.front().peak_weight+=.01F;
    if (edit->ConfigureCharacterCameraMorphs(slot,higher,error) ||
        error.find("topology guard limits")==std::string::npos || snapshot()!=before)
    {
        std::cerr<<"Guarded authoring overshoot accepted or mutated sources: "<<error<<'\n';return 4;
    }
    auto reduced=original;
    reduced.front().peak_weight*=.8F;
    auto saved=edit->ConfigureCharacterCameraMorphs(slot,reduced,error);
    auto cold=NativeEditSession::Open(argv[1],error);
    if (!saved || !cold || cold->CurrentCharacterCameraMorphs(slot)!=reduced)
    {std::cerr<<"Valid decrease was rejected: "<<error<<'\n';return 5;}
    auto restored=cold->ConfigureCharacterCameraMorphs(slot,original,error);
    auto reopened=NativeEditSession::Open(argv[1],error);
    if (!restored || !reopened || reopened->CurrentCharacterCameraMorphs(slot)!=original)
    {std::cerr<<"Certified peak restoration failed: "<<error<<'\n';return 6;}
    const auto after=snapshot();
    for (const auto& [file,bytes]:before)
        if (file!=path && (!after.contains(file)||after.at(file)!=bytes)) return 7;
    std::cout<<"Actual native authoring retained all original assets, rejected a certified overshoot without writes, saved lower peak and restored permitted peak after cold reopen.\n";
}
