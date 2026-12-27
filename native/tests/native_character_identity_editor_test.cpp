#include "native_edit_session.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cmath>
#include <set>

namespace fs=std::filesystem;
std::string read(const fs::path& p){std::ifstream in(p,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
std::set<fs::path> files(const fs::path& root){std::set<fs::path> out;for(auto& ent:fs::directory_iterator(root))if(ent.is_regular_file())out.insert(ent.path().filename());return out;}
int main(int argc,char** argv)
{
    if(argc!=2)return 1; // caller must prepare a disposable identity-ready Project
    const fs::path path=argv[1];const auto root=path.parent_path();const auto original=read(path);const auto initially=files(root);
    std::string e;auto initial=NativeEditSession::Open(argv[1],e);if(!initial){std::cerr<<e;return 2;}
    const auto controls=initial->CharacterIdentityControls(e);
    if(!controls||controls->size()!=1||controls->front().weight!=0.F)return 3;
    const auto base=initial->Project().character;auto full=*controls;full[0].weight=1.F;
    auto invalid=full;invalid[0].weight=1.5F;
    if(initial->ConfigureCharacterIdentity(invalid,e)||read(path)!=original||files(root)!=initially)return 4;
    if(initial->ConfigureCharacterIdentity(full,e,[](const NativeProject&,std::string& error){error="intentional preview refusal";return false;})||
       e!="intentional preview refusal"||read(path)!=original||files(root)!=initially)return 5;
    bool seen=false;
    auto next=initial->ConfigureCharacterIdentity(full,e,[&](const NativeProject& project,std::string&){seen=true;return project.character_identity_sha256.size()==64;});
    if(!next||!seen||read(path)==original||next->Project().character_runtime_sha256!=initial->Project().character_runtime_sha256||
        next->Project().character_material_sha256!=initial->Project().character_material_sha256){std::cerr<<e;return 6;}
    const auto applied=read(path);const auto after=files(root);if(after.size()!=initially.size()+1)return 7;
    auto reopened=NativeEditSession::Open(argv[1],e);if(!reopened||reopened->CharacterIdentityControls(e)!=std::optional{full})return 8;
    const auto played=reopened->CreatePlayProject();if(played.character_identity_sha256!=next->Project().character_identity_sha256)return 9;
    std::size_t moved=0;float maxdelta=0.F;
    for(std::size_t i=0;i<base->vertex_streams.size();++i)for(std::size_t j=0;j<base->vertex_streams[i].size();++j){
        const auto a=base->vertex_streams[i][j].position,b=played.character->vertex_streams[i][j].position;
        if(a!=b){++moved;float d=0;for(int k=0;k<3;++k)d+=(a[k]-b[k])*(a[k]-b[k]);maxdelta=std::max(maxdelta,std::sqrt(d));}}
    if(!moved||maxdelta<=0.F)return 10;
    auto clear=reopened->ConfigureCharacterIdentity(*controls,e);if(!clear||!clear->Project().character_identity_sha256.empty()||clear->CharacterIdentityControls(e)!=controls||files(root)!=after){std::cerr<<e;return 11;}
    for(std::size_t i=0;i<base->vertex_streams.size();++i)for(std::size_t j=0;j<base->vertex_streams[i].size();++j)
        if(base->vertex_streams[i][j].position!=clear->Project().character->vertex_streams[i][j].position)return 12;
    auto redo=clear->ConfigureCharacterIdentity(full,e);if(!redo||read(path)!=applied||files(root)!=after)return 13;
    // Stale descriptor: the preflight candidate may load, but publication must
    // refuse the external change and discard its newly generated revision.
    {std::ofstream o(path,std::ios::app);o<<'\n';}
    const auto stale=read(path);auto half=full;half[0].weight=.5F;
    if(redo->ConfigureCharacterIdentity(half,e)||read(path)!=stale||files(root)!=after||e.find("changed on disk")==std::string::npos)return 14;
    {std::ofstream o(path,std::ios::binary|std::ios::trunc);o<<applied;}
    std::cout<<"Identity editor transactions: preview refusal and invalid state atomic, save, cold reopen, Play project, neutral/redo exact, stale rollback; "<<moved<<" moved vertices, max "<<maxdelta*1000.F<<" mm.\n";
    return 0;
}
