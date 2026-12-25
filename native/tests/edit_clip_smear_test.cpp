#include "native_edit_session.h"
#include "native_project_files.h"

#include <filesystem>
#include <iostream>
#include <map>

int main(int argc,char** argv)
{
    if (argc!=2) return 1;
    const auto path=std::filesystem::path(argv[1]);
    const auto snapshot=[&] {
        std::map<std::filesystem::path,std::string> files;
        for (const auto& entry:std::filesystem::directory_iterator(path.parent_path()))
            if (entry.is_regular_file() && entry.path()!=path)
                files.emplace(entry.path().filename(),ReadNativeSourceFile(entry.path()));
        return files;
    };
    const auto sources=snapshot();
    const auto before=ReadNativeSourceFile(path);
    std::string error;
    const auto original=NativeEditSession::Open(argv[1],error);
    if (!original || !original->Project().character_motion || original->Project().character_clip_smear) return 2;
    const NativeClipSmear value{"J_Bip_R_Hand",{.04F,0.F,0.F},.16,{.27F,.05F,.03F,.16F,1.5F}};
    auto bad=value;
    bad.attachment_node="Missing";
    if (original->ConfigureClipSmear(bad,error) || ReadNativeSourceFile(path)!=before) return 3;
    bad=value;
    bad.action.shutter_seconds=.9F;
    if (original->ConfigureClipSmear(bad,error) || ReadNativeSourceFile(path)!=before) return 4;
    bool inspected=false;
    if (original->ConfigureClipSmear(value,error,[&](const NativeProject& next,std::string& diagnostic) {
        inspected=next.character_clip_smear==value;
        diagnostic="Deliberate renderer preflight failure";
        return false;
    }) || !inspected || ReadNativeSourceFile(path)!=before || snapshot()!=sources) return 5;
    const auto saved=original->ConfigureClipSmear(value,error);
    const auto reopened=NativeEditSession::Open(argv[1],error);
    if (!saved || !reopened || reopened->Project().character_clip_smear!=value || snapshot()!=sources)
    {
        std::cerr<<error<<'\n';
        return 6;
    }
    const auto after=ReadNativeSourceFile(path);
    if (original->ConfigureClipSmear(value,error) || ReadNativeSourceFile(path)!=after) return 7;
    const auto cleared=reopened->ConfigureClipSmear(std::nullopt,error);
    const auto cold=NativeEditSession::Open(argv[1],error);
    if (!cleared || !cold || cold->Project().character_clip_smear ||
        ReadNativeSourceFile(path).find("clip_smear")!=std::string::npos || snapshot()!=sources) return 8;
    const auto with_smear=cold->ConfigureClipSmear(value,error);
    if (!with_smear) return 9;
    const auto before_hitstop=ReadNativeSourceFile(path);
    const NativeClipHitstop hitstop{.25,6};
    if (with_smear->ConfigureClipHitstop(NativeClipHitstop{.25,31},error) ||
        ReadNativeSourceFile(path)!=before_hitstop) return 10;
    inspected=false;
    if (with_smear->ConfigureClipHitstop(hitstop,error,[&](const NativeProject& next,std::string& diagnostic) {
        inspected=next.character_clip_hitstop==hitstop && next.character_clip_smear==value;
        diagnostic="Deliberate hitstop renderer preflight failure";
        return false;
    }) || !inspected || ReadNativeSourceFile(path)!=before_hitstop || snapshot()!=sources) return 11;
    const auto stored=with_smear->ConfigureClipHitstop(hitstop,error);
    const auto reread=NativeEditSession::Open(argv[1],error);
    if (!stored || !reread || reread->Project().character_clip_hitstop!=hitstop ||
        reread->Project().character_clip_smear!=value || snapshot()!=sources) return 12;
    const auto after_hitstop=ReadNativeSourceFile(path);
    if (with_smear->ConfigureClipHitstop(NativeClipHitstop{.5,4},error) ||
        ReadNativeSourceFile(path)!=after_hitstop) return 13;
    const auto removed=reread->ConfigureClipHitstop(std::nullopt,error);
    const auto final=NativeEditSession::Open(argv[1],error);
    if (!removed || !final || final->Project().character_clip_hitstop ||
        final->Project().character_clip_smear!=value || snapshot()!=sources) return 14;
    std::cout<<"Hitstop marker saved, reopened and removed; Smear and pinned asset bytes unchanged.\n";
    std::cout<<"Smear authoring saved, reopened and removed without rewriting assets; invalid, stale and failed preflight rejected.\n";
}
