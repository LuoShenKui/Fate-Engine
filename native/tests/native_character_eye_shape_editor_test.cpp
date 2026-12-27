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
int main(int argc,char** argv){
 if(argc!=2)return 1;
 const fs::path path=argv[1];auto original=bytes(path);auto listed=names(path.parent_path());std::string err;
 auto edit=NativeEditSession::Open(argv[1],err);if(!edit){std::cerr<<err;return 2;}
 auto controls=edit->CharacterIdentityControls(err);if(!controls||controls->size()!=3){std::cerr<<err;return 3;}
 auto zero=*controls;for(auto& c:zero)c.weight=0;
 auto eye=std::ranges::find(zero,EyeAlmondIdentityTarget,&NativeEditSession::CharacterIdentityControl::target);
 if(eye==zero.end())return 4;
 auto idx=std::size_t(eye-zero.begin());auto half=zero,full=zero,combined=zero;
 half[idx].weight=.5F;full[idx].weight=1.F;combined[idx].weight=1.F;for(auto& v:combined){if(v.target==FaceWidthIdentityTarget)v.weight=1.F;else if(v.target=="FATE_ID_ChinLength")v.weight=.5F;}
 auto n=edit->PreviewCharacterIdentity(zero,err);if(!n){std::cerr<<err;return 5;}
 auto h=edit->PreviewCharacterIdentity(half,err);if(!h){std::cerr<<err;return 6;}
 auto f=edit->PreviewCharacterIdentity(full,err);if(!f){std::cerr<<err;return 7;}
 auto c=edit->PreviewCharacterIdentity(combined,err);if(!c){std::cerr<<err;return 8;}
 if(!same(*n->character,*edit->Project().character)||same(*n->character,*h->character)||same(*h->character,*f->character)||
    same(*f->character,*c->character)||bytes(path)!=original||names(path.parent_path())!=listed)return 9;
 auto invalid=combined;invalid[idx].weight=1.01F;if(edit->PreviewCharacterIdentity(invalid,err)||bytes(path)!=original)return 10;
 auto next=edit->ConfigureCharacterIdentity(combined,err);if(!next){std::cerr<<err;return 11;}
 if(!same(*next->Project().character,*c->character)||next->Project().character_identity_sha256.empty())return 12;
 auto cold=NativeEditSession::Open(argv[1],err);if(!cold||!same(*cold->Project().character,*c->character))return 13;
 auto before=bytes(path);auto restored=cold->PreviewCharacterIdentity(zero,err);if(!restored||!same(*restored->character,*n->character)||bytes(path)!=before)return 14;
 std::cout<<"Three continuous identity controls; real eyes neutral/half/full + face width/chin; private draft/no write; commit/cold reload exact; invalid rejected; no double apply.\n";
}
