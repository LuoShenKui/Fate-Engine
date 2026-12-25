#include "native_edit_session.h"
#include "native_project_files.h"

#include <filesystem>
#include <iostream>
#include <limits>
#include <map>

int main(int argc,char** argv)
{
    if (argc!=2) return 1;
    const auto path=std::filesystem::path(argv[1]);
    const auto snapshot=[&] {
        std::map<std::filesystem::path,std::string> files;
        for (const auto& file:std::filesystem::recursive_directory_iterator(path.parent_path()))
            if (file.is_regular_file() && file.path()!=path)
                files.emplace(file.path().lexically_relative(path.parent_path()),ReadNativeSourceFile(file.path()));
        return files;
    };
    const auto dependencies=snapshot();
    const auto initial=ReadNativeSourceFile(path);
    const NativePracticeHitstop value{{5.25F,1.0F,1.35F},6,.65F};
    std::string error;
    auto original=NativeEditSession::Open(argv[1],error);
    if (!original || !original->Project().character_locomotion || original->Project().character_practice_hitstop)
        return 2;
    const auto unchanged=[&] { return ReadNativeSourceFile(path)==initial && snapshot()==dependencies; };
    auto invalid=value;
    invalid.duration_ticks=31;
    if (original->ConfigurePracticeHitstop(invalid,error) || !unchanged()) return 3;
    invalid=value;
    invalid.target_center[0]=std::numeric_limits<float>::infinity();
    if (original->ConfigurePracticeHitstop(invalid,error) || !unchanged() ||
        original->ConfigurePracticeHitstop(std::nullopt,error) || !unchanged()) return 4;
    bool inspected=false;
    if (original->ConfigurePracticeHitstop(value,error,[&](const NativeProject& candidate,std::string& reason) {
        inspected=candidate.character_practice_hitstop==value && candidate.character_locomotion!=nullptr;
        reason="Rejected by test viewport.";
        return false;
    }) || !inspected || !unchanged()) return 5;
    const auto committed=original->ConfigurePracticeHitstop(value,error);
    const auto cold=NativeEditSession::Open(argv[1],error);
    if (!committed || !cold || cold->Project().character_practice_hitstop!=value || snapshot()!=dependencies)
    {
        std::cerr<<error<<'\n';
        return 6;
    }
    const auto saved=ReadNativeSourceFile(path);
    auto changed=value;
    changed.duration_ticks=0;
    if (original->ConfigurePracticeHitstop(changed,error) || ReadNativeSourceFile(path)!=saved ||
        cold->ConfigurePracticeHitstop(value,error) || ReadNativeSourceFile(path)!=saved) return 7;
    const auto updated=cold->ConfigurePracticeHitstop(changed,error);
    const auto reopened=NativeEditSession::Open(argv[1],error);
    if (!updated || !reopened || reopened->Project().character_practice_hitstop!=changed ||
        snapshot()!=dependencies) return 8;
    const auto cleared=reopened->ConfigurePracticeHitstop(std::nullopt,error);
    const auto after=NativeEditSession::Open(argv[1],error);
    if (!cleared || !after || after->Project().character_practice_hitstop ||
        ReadNativeSourceFile(path).find("\"practice_hitstop\"")!=std::string::npos || snapshot()!=dependencies)
        return 9;
    std::cout<<"Practice target authoring: invalid and stale writes rejected; save, cold reopen, zero-tick control "
        "and remove preserve all fixture dependency bytes.\n";
}
