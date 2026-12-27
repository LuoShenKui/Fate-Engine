#include "native_edit_session.h"
#include "native_character_identity.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
namespace fs=std::filesystem;
namespace {
std::string bytes(const fs::path& p){std::ifstream in(p,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
std::set<fs::path> names(const fs::path& p){std::set<fs::path> n;for(auto& e:fs::directory_iterator(p))n.insert(e.path().filename());return n;}
bool same(const SkinnedCharacter& a,const SkinnedCharacter& b){
 if(a.vertex_streams.size()!=b.vertex_streams.size()||a.bind_local!=b.bind_local||
    a.bind_world!=b.bind_world||a.morph_delta_streams!=b.morph_delta_streams||a.skins.size()!=b.skins.size()||
    a.primitives.size()!=b.primitives.size())return false;
 for(std::size_t i=0;i<a.skins.size();++i){if(a.skins[i].size()!=b.skins[i].size())return false;for(std::size_t j=0;j<a.skins[i].size();++j)if(a.skins[i][j].node!=b.skins[i][j].node||a.skins[i][j].inverse_bind!=b.skins[i][j].inverse_bind)return false;}
 for(std::size_t i=0;i<a.vertex_streams.size();++i){if(a.vertex_streams[i].size()!=b.vertex_streams[i].size())return false;for(std::size_t j=0;j<a.vertex_streams[i].size();++j)if(a.vertex_streams[i][j].position!=b.vertex_streams[i][j].position||a.vertex_streams[i][j].normal!=b.vertex_streams[i][j].normal)return false;}
 for(std::size_t i=0;i<a.primitives.size();++i){const auto& x=a.primitives[i].morph_targets;const auto& y=b.primitives[i].morph_targets;if(x.size()!=y.size())return false;for(std::size_t j=0;j<x.size();++j)if(x[j].position!=y[j].position||x[j].normal!=y[j].normal)return false;}
 return true;
}
}
namespace {
bool appearance_equal(const SkinnedCharacter& a,const SkinnedCharacter& b)
{
    if(a.materials.size()!=b.materials.size())return false;
    for(std::size_t i=0;i<a.materials.size();++i){
        auto& x=a.materials[i];auto& y=b.materials[i];
        if(x.base_color!=y.base_color||x.hair_highlight_tint!=y.hair_highlight_tint||x.texture_palette!=y.texture_palette)return false;
    }
    return true;
}
bool only_scoped(const SkinnedCharacter& a,const SkinnedCharacter& b)
{
    if(!same(a,b)||a.images.size()!=b.images.size()||!a.appearance_identity||a.appearance_identity!=b.appearance_identity||a.materials.size()!=b.materials.size())return false;
    for(std::size_t i=0;i<a.images.size();++i)if(a.images[i].encoded!=b.images[i].encoded)return false;
    std::set<std::uint32_t> slots;
    for(auto& s:a.appearance_identity->hair_and_brow)slots.insert(s.material);
    for(std::uint32_t i=0;i<a.materials.size();++i)
    {
        const auto& x=a.materials[i];const auto& y=b.materials[i];
        if(x.base_color[3]!=y.base_color[3]||x.alpha!=y.alpha||x.alpha_cutoff!=y.alpha_cutoff||x.base_texture!=y.base_texture||x.hair_image!=y.hair_image||x.hair_band!=y.hair_band||x.face_layer!=y.face_layer)return false;
        if(!slots.contains(i)&&(x.base_color!=y.base_color||x.hair_highlight_tint!=y.hair_highlight_tint))return false;
        if(i!=a.appearance_identity->iris_material&&x.texture_palette!=y.texture_palette)return false;
    }
    return true;
}
}
int main(int argc,char** argv){
 if(argc!=2)return 1;const fs::path path=argv[1];auto original=bytes(path);auto listed=names(path.parent_path());std::string e;
 auto edit=NativeEditSession::Open(argv[1],e);if(!edit){std::cerr<<e;return 2;}
 auto controls=edit->CharacterIdentityControls(e);if(!controls||controls->size()!=7)return 3;
 auto natural=*controls,half=natural,full=natural,silver=natural,bad=natural;
 const auto set=[](auto& vv,std::string_view t,float w){for(auto& v:vv)if(v.target==t){v.weight=w;return true;}return false;};
 if(!set(half,HairChestnutIdentityTarget,.5F)||!set(half,IrisTealIdentityTarget,.5F)||
    !set(full,HairChestnutIdentityTarget,1.F)||!set(full,IrisTealIdentityTarget,1.F)||
    !set(silver,HairSilverIdentityTarget,1.F)||!set(silver,IrisVioletIdentityTarget,1.F))return 4;
 bad=full;set(bad,HairSilverIdentityTarget,1.F);
 const auto n=edit->PreviewCharacterIdentity(natural,e),h=edit->PreviewCharacterIdentity(half,e),f=edit->PreviewCharacterIdentity(full,e),s=edit->PreviewCharacterIdentity(silver,e);
 if(!n||!h||!f||!s){std::cerr<<e;return 5;}
 const auto& x=*n->character;
 if(!only_scoped(x,*h->character)||!only_scoped(x,*f->character)||!only_scoped(x,*s->character)||
    appearance_equal(x,*h->character)||appearance_equal(*h->character,*f->character)||appearance_equal(*f->character,*s->character)||
    bytes(path)!=original||names(path.parent_path())!=listed)return 6;
 if(edit->PreviewCharacterIdentity(bad,e)||bytes(path)!=original||names(path.parent_path())!=listed)return 7;
 auto saved=edit->ConfigureCharacterIdentity(full,e);if(!saved){std::cerr<<e;return 8;}
 auto cold=NativeEditSession::Open(argv[1],e);
 if(!cold||!appearance_equal(*cold->Project().character,*f->character)||!same(*cold->Project().character,*f->character)||bytes(path)==original)return 9;
 const auto before=bytes(path);auto restored=cold->PreviewCharacterIdentity(natural,e);
 if(!restored||!appearance_equal(*restored->character,x)||!same(*restored->character,x)||bytes(path)!=before)return 10;
 std::cout<<"Seven-control native palette transaction: half/full/alternate, conflicting endpoint rejection, source alpha/geometry/images invariant, atomic commit and cold reopen.\n";
}
