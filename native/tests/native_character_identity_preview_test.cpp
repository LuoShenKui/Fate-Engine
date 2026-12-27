#include "native_edit_session.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
namespace fs=std::filesystem;
std::string bytes(const fs::path& p){std::ifstream in(p,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
std::set<fs::path> names(const fs::path& p){std::set<fs::path> n;for(auto& e:fs::directory_iterator(p))n.insert(e.path().filename());return n;}
bool same(const SkinnedCharacter& a,const SkinnedCharacter& b){if(a.vertex_streams.size()!=b.vertex_streams.size())return false;for(std::size_t i=0;i<a.vertex_streams.size();++i){if(a.vertex_streams[i].size()!=b.vertex_streams[i].size())return false;for(std::size_t j=0;j<a.vertex_streams[i].size();++j)if(a.vertex_streams[i][j].position!=b.vertex_streams[i][j].position||a.vertex_streams[i][j].normal!=b.vertex_streams[i][j].normal)return false;}return true;}
int main(int argc,char** argv){if(argc!=2)return 1;const fs::path p=argv[1];const auto original=bytes(p);const auto listed=names(p.parent_path());std::string e;auto editor=NativeEditSession::Open(argv[1],e);if(!editor){std::cerr<<e;return 2;}auto controls=editor->CharacterIdentityControls(e);if(!controls||controls->size()!=1)return 3;auto zero=*controls;zero[0].weight=0.F;auto half=zero;half[0].weight=.5F;auto full=zero;full[0].weight=1.F;
 auto draft=editor->PreviewCharacterIdentity(half,e);if(!draft||!draft->character_identity_sha256.empty()||same(*draft->character,*editor->Project().character)||bytes(p)!=original||names(p.parent_path())!=listed||editor->CreatePlayProject().character_identity_sha256!=editor->Project().character_identity_sha256){std::cerr<<e;return 4;}
 auto neutral=editor->PreviewCharacterIdentity(zero,e);auto repeat=editor->PreviewCharacterIdentity(half,e);if(!neutral||!repeat||!same(*draft->character,*repeat->character)||bytes(p)!=original||names(p.parent_path())!=listed)return 5;
 auto bad=full;bad[0].weight=1.1F;if(editor->PreviewCharacterIdentity(bad,e)||bytes(p)!=original||names(p.parent_path())!=listed)return 6;
 // Commit must publish the exact preview geometry, not cumulatively apply it.
 auto commit=editor->ConfigureCharacterIdentity(half,e);if(!commit||!same(*draft->character,*commit->Project().character)||commit->Project().character_identity_sha256.empty()||bytes(p)==original){std::cerr<<e;return 7;}
 auto cold=NativeEditSession::Open(argv[1],e);if(!cold||!same(*draft->character,*cold->Project().character))return 8;
 auto before=bytes(p);auto before_names=names(p.parent_path());auto restored=cold->PreviewCharacterIdentity(zero,e);if(!restored||!same(*restored->character,*neutral->character)||bytes(p)!=before||names(p.parent_path())!=before_names)return 9;
 std::cout<<"Private neutral/half drafts exact, no files written; invalid draft rejected; Commit/cold reopen geometry matches draft; previously saved identity not double applied.\n";}
