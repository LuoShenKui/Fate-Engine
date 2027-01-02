#include "native_glb_motion.h"
#include "native_motion_json.h"
#include <picosha2.h>
#include <algorithm>
#include <filesystem>
#include <cerrno>
#include <fcntl.h>
#include <map>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>

namespace {
namespace fs=std::filesystem;
constexpr std::string_view shino_sha="1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5";
constexpr std::string_view motion_sha="d861387b036211b68859c29d218a5538de35e7e425fb5d6700b4d286e53f94e2";
void Need(bool ok,std::string_view msg){if(!ok)throw std::runtime_error(std::string(msg));}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
bool SameStamp(const struct stat& a,const struct stat& b){
    return a.st_dev==b.st_dev&&a.st_ino==b.st_ino&&a.st_mode==b.st_mode&&a.st_uid==b.st_uid&&a.st_gid==b.st_gid&&
        a.st_nlink==b.st_nlink&&a.st_size==b.st_size&&a.st_mtim.tv_sec==b.st_mtim.tv_sec&&a.st_mtim.tv_nsec==b.st_mtim.tv_nsec&&
        a.st_ctim.tv_sec==b.st_ctim.tv_sec&&a.st_ctim.tv_nsec==b.st_ctim.tv_nsec;
}
std::map<fs::path,struct stat> observed;
struct FileOwner {int fd;~FileOwner(){if(fd>=0)::close(fd);}};
std::string Read(const fs::path& p,std::size_t cap){
    struct stat pre{},opened{},after{},final{};
    Need(p.is_absolute()&&p.lexically_normal()==p&&fs::canonical(p)==p&&::lstat(p.c_str(),&pre)==0&&
        S_ISREG(pre.st_mode)&&pre.st_uid==::getuid()&&pre.st_nlink==1&&(pre.st_mode&0022)==0&&pre.st_size>0&&
        static_cast<std::uintmax_t>(pre.st_size)<=cap,"Bounded canonical owner-local single-link test input required.");
    const FileOwner file{::open(p.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC)};
    Need(file.fd>=0&&::fstat(file.fd,&opened)==0&&SameStamp(pre,opened),"Exact input descriptor identity differs.");
    std::string b(static_cast<std::size_t>(pre.st_size),'\0');std::size_t done=0;
    while(done<b.size()){
        const auto n=::read(file.fd,b.data()+done,b.size()-done);
        if(n<0&&errno==EINTR)continue;
        Need(n>0,"Exact bounded read failed.");done+=static_cast<std::size_t>(n);
    }
    char extra{};ssize_t n;do{n=::read(file.fd,&extra,1);}while(n<0&&errno==EINTR);
    Need(n==0&&::fstat(file.fd,&after)==0&&SameStamp(pre,after)&&fs::canonical(p)==p&&
        ::lstat(p.c_str(),&final)==0&&SameStamp(pre,final),"Actual input changed while reading.");
    const auto [it,added]=observed.emplace(p,pre);
    Need(added||SameStamp(it->second,pre),"Pinned source identity/mtime changed since first read.");
    return b;
}
void SameTrack(const CharacterMotionClip& a,const CharacterMotionClip& b){
    Need(a.duration_seconds==b.duration_seconds&&a.duration_seconds==1.F&&a.tracks.size()==1&&b.tracks.size()==1,
        "Exact one-second original clip and one track.");
    const auto& x=a.tracks.front();const auto& y=b.tracks.front();
    Need(x.node==y.node&&x.keys.size()==3&&y.keys.size()==3,"Exact native unique track identity.");
    for(unsigned i=0;i<3;++i)
        Need(x.keys[i].time_seconds==y.keys[i].time_seconds&&x.keys[i].local_rotation_xyzw==y.keys[i].local_rotation_xyzw,
            "Exact native FLOAT32 authored local rotation keys.");
}
void CheckPose(const SkinnedCharacter& rig,const CharacterMotionClip& a,const CharacterMotionClip& b,NativeClipSamplingMode mode){
    NativeCharacterMotion aa,bb;
    Need(aa.Initialize(rig,a,mode)&&bb.Initialize(rig,b,mode),"Actual native sampler initialization refused.");
    std::vector<CharacterMatrix> first;
    for(float t:{0.F,.25F,.5F,.75F,1.F}){
        Need(aa.SampleLoop(t)&&bb.SampleLoop(t)&&aa.WorldPose().size()==rig.node_names.size()&&
            std::ranges::equal(aa.WorldPose(),bb.WorldPose()),"Actual native full rig world pose differs.");
        if(t==0)first.assign(aa.WorldPose().begin(),aa.WorldPose().end());
        if(t==.5F)Need(!std::ranges::equal(aa.WorldPose(),first),"Actual original clip changes pose.");
    }
}
}
int main(int argc,char** argv){
 try{
    Need(argc==6,"Exact generated private conversion fixture arguments required.");
    const auto base=fs::path(argv[1]);struct stat st{};
    Need(base.is_absolute()&&fs::canonical(base)==base&&base.parent_path()==fs::canonical(fs::temp_directory_path())&&
        base.filename().string().starts_with("fate-shino-clip-conversion-")&&::lstat(base.c_str(),&st)==0&&
        S_ISDIR(st.st_mode)&&st.st_uid==::getuid()&&(st.st_mode&0777)==0700&&
        std::distance(fs::directory_iterator(base),fs::directory_iterator{})==3,
        "Exact fresh owned private temp root required.");
    Need(Read(base/".owner",128)=="FATE_SHINO_CLIP_CONVERSION_V1\n","Exact owner marker.");
    const auto shino=fs::path(argv[2]),old=fs::path(argv[3]),source=base/"converted.glb",bad=base/"wrong-rest.glb";
    const auto rig_bytes=Read(shino,32*1024*1024),receipt=Read(old,4096),good=Read(source,16384),wrong=Read(bad,16384);
    Need(Hash(rig_bytes)==shino_sha&&Hash(receipt)==motion_sha&&Hash(good)==argv[4]&&Hash(wrong)==argv[5],
        "Exact pinned input digests.");
    std::string error;const auto rig=LoadSkinnedCharacterBytes(rig_bytes,error);Need(bool(rig),error);
    const auto prior=DecodeNativeMotionV1(nlohmann::json::parse(receipt),*rig);
    const auto imported=ReadSameRigGlbMotion(good,0,*rig,error);Need(bool(imported),error);
    SameTrack(prior,*imported);
    Need(rig->node_names.at(imported->tracks.front().node)=="J_Bip_R_UpperArm","Exact existing native track name.");
    CheckPose(*rig,prior,*imported,NativeClipSamplingMode::Compressed);
    Need(!ReadSameRigGlbMotion(wrong,0,*rig,error)&&error.find("rest transform")!=std::string::npos,
        "Actual deliberately wrong-rest source refusal.");
    const auto catalog=NativeGlbMotionSource::Open(source,error);
    Need(catalog&&catalog->ClipNames()==std::vector<std::string>{"Existing Shino arm technical clip"},error);
    const auto output=base/"staged";Need(fs::create_directory(output),"Fresh owned stage destination.");
    const auto staged=catalog->Stage(output,0,*rig,error);Need(bool(staged),error);
    Need(!staged->has_parent_path()&&staged->filename()==*staged,"Exact local staged filename.");
    const auto bytes=Read(output/ *staged,4096),sha=Hash(bytes);
    Need(*staged==fs::path("motion-"+sha+".motion.json")&&sha!=motion_sha,"New canonical staged digest distinct from original JSON bytes.");
    const auto cold=DecodeNativeMotionV1(nlohmann::json::parse(bytes),*rig);
    SameTrack(prior,cold);
    CheckPose(*rig,prior,cold,NativeClipSamplingMode::Compressed);
    Need(catalog->Stage(output,0,*rig,error)==staged&&Read(output/ *staged,4096)==bytes&&
        std::distance(fs::directory_iterator(output),fs::directory_iterator{})==1,"Actual exact immutable Stage reuse.");
    const auto bad_catalog=NativeGlbMotionSource::Open(bad,error);
    Need(bad_catalog&&!bad_catalog->Stage(output,0,*rig,error)&&error.find("rest transform")!=std::string::npos&&
        std::distance(fs::directory_iterator(output),fs::directory_iterator{})==1&&Read(output/ *staged,4096)==bytes,
        "Actual bad-rest Stage does not write.");
    Need(Read(shino,32*1024*1024)==rig_bytes&&Read(old,4096)==receipt&&Read(source,16384)==good&&Read(bad,16384)==wrong&&
        Read(base/".owner",128)=="FATE_SHINO_CLIP_CONVERSION_V1\n",
        "Original and converted source bytes unchanged.");
    std::cout<<"ACTUAL_SHINO_EXISTING_CLIP_CONVERSION exact existing 3 local keys and every native world matrix at five times in existing compressed mode; actual immutable Stage/cold/reuse and wrong-rest refusal. No Project or Play.\n";
    return 0;
 }catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
}
