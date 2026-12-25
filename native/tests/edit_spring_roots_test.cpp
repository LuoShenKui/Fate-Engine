#include "native_edit_session.h"
#include "native_project_files.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <iostream>
#include <map>

namespace fs=std::filesystem;
int main(int argc,char** argv)
{
    if (argc!=2) return 1;
    const auto project_path=fs::u8path(argv[1]);
    const auto snapshot=[&] {
        std::map<fs::path,std::string> files;
        for (const auto& f : fs::directory_iterator(project_path.parent_path()))
            if (f.is_regular_file() && f.path()!=project_path)
                files.emplace(f.path().filename(),ReadNativeSourceFile(f.path()));
        return files;
    };
    const auto original=ReadNativeSourceFile(project_path);
    const auto dependencies=snapshot();
    std::string error;
    auto edit=NativeEditSession::Open(argv[1],error);
    if (!edit || !edit->Project().character || !edit->Project().character_spring_roots.empty()) return 2;
    const auto& nodes=edit->Project().character->node_names;
    const auto find=[&](std::string_view name) { return std::ranges::find(nodes,name)-nodes.begin(); };
    const auto hair=find("HairJoint-1906a1ce-1b58-4a73-8500-32a1e759a35c");
    const auto skirt=find("J_Sec_L_SkirtBack");
    const auto head=find("J_Bip_C_Head");
    const std::array roots{std::uint32_t(hair),std::uint32_t(skirt)};
    const std::array invalid{std::uint32_t(head)};
    if (edit->ConfigureCharacterSpringRoots(invalid,error) || error.empty() ||
        ReadNativeSourceFile(project_path)!=original) return 3;
    bool prompted=false;
    if (edit->ConfigureCharacterSpringRoots(roots,error,[&](const NativeProject& staged,std::string& diagnostic) {
        prompted=std::ranges::equal(roots,staged.character_spring_roots);
        diagnostic="Synthetic viewport rejection.";
        return false;
    }) || !prompted || error!="Synthetic viewport rejection." ||
        ReadNativeSourceFile(project_path)!=original || snapshot()!=dependencies) return 4;

    auto saved=edit->ConfigureCharacterSpringRoots(roots,error);
    auto cold=NativeEditSession::Open(argv[1],error);
    if (!saved || !cold || !std::ranges::equal(roots,cold->Project().character_spring_roots) ||
        snapshot()!=dependencies)
    {
        std::cerr<<error<<'\n'; return 5;
    }
    const auto revised=ReadNativeSourceFile(project_path);
    if (edit->ConfigureCharacterSpringRoots(std::span(roots).first(1),error) ||
        error.find("changed on disk")==std::string::npos || ReadNativeSourceFile(project_path)!=revised) return 6;
    auto cleared=cold->ConfigureCharacterSpringRoots({},error);
    auto reopened=NativeEditSession::Open(argv[1],error);
    if (!cleared || !reopened || !reopened->Project().character_spring_roots.empty() ||
        ReadNativeSourceFile(project_path).find("secondary_spring_roots")!=std::string::npos ||
        snapshot()!=dependencies) return 7;
    std::cout<<"native spring authoring rejects unsupported/stale/preflight writes and saves, reopens, clears without modifying dependencies\n";
}
