#include "native_environment_revision_fixture_guard.h"
#include <cmath>
#include <cerrno>
#include <fcntl.h>
#include <fstream>
#include <vector>
using namespace fate::test::environment_revision;
namespace {
struct FixtureIdentity {
    struct stat first{};
    std::string original;
};
std::map<fs::path,FixtureIdentity> owned_mutations;
bool SameFixtureFile(const struct stat& a,const struct stat& b){
    return a.st_dev==b.st_dev&&a.st_ino==b.st_ino&&a.st_mode==b.st_mode&&a.st_uid==b.st_uid&&
        a.st_gid==b.st_gid&&a.st_nlink==b.st_nlink;
}
bool FixtureOwner(const struct stat& st){
    return S_ISREG(st.st_mode)&&st.st_uid==::geteuid()&&st.st_nlink==1&&(st.st_mode&0022)==0;
}
bool SameFixtureSnapshot(const struct stat& a,const struct stat& b){
    return SameFixtureFile(a,b)&&a.st_size==b.st_size&&a.st_mtim.tv_sec==b.st_mtim.tv_sec&&
        a.st_mtim.tv_nsec==b.st_mtim.tv_nsec&&a.st_ctim.tv_sec==b.st_ctim.tv_sec&&a.st_ctim.tv_nsec==b.st_ctim.tv_nsec;
}
std::string ReadFixtureFd(int fd,std::size_t size){
    Need(size>0&&size<=max_file,"Fixture mutation bounded byte count.");
    std::string bytes(size,'\0');std::size_t offset=0;
    while(offset<size){
        const auto n=::pread(fd,bytes.data()+offset,size-offset,static_cast<off_t>(offset));
        if(n<0&&errno==EINTR)continue;
        Need(n>0,"Fixture mutation FD read failed.");offset+=static_cast<std::size_t>(n);
    }
    char extra{};ssize_t tail;do{tail=::pread(fd,&extra,1,static_cast<off_t>(size));}while(tail<0&&errno==EINTR);
    Need(tail==0,"Fixture FD has unexpected trailing bytes.");return bytes;
}
void WriteExact(const fs::path& path,const std::string& expected,const std::string& next){
    struct stat before{},opened{},same{},after{},named{};
    Need(Regular(path)&&::lstat(path.c_str(),&before)==0&&FixtureOwner(before)&&
         before.st_size==static_cast<off_t>(expected.size())&&next.size()<=max_file,
         "Only mutate exact private generated fixture bytes.");
    const int fd=::open(path.c_str(),O_RDWR|O_NOFOLLOW|O_CLOEXEC);
    Need(fd>=0,"Cannot open exact mutation fixture inode.");
    struct Close{int fd;~Close(){::close(fd);}} close{fd};
    Need(::fstat(fd,&opened)==0&&FixtureOwner(opened)&&SameFixtureSnapshot(before,opened)&&
         ReadFixtureFd(fd,expected.size())==expected&&::fstat(fd,&same)==0&&SameFixtureSnapshot(opened,same)&&
         ::lstat(path.c_str(),&named)==0&&SameFixtureSnapshot(opened,named),
         "Exact mutation fixture FD/path or bytes differ.");
    auto [it,inserted]=owned_mutations.try_emplace(path,FixtureIdentity{opened,expected});
    Need(inserted||SameFixtureFile(it->second.first,opened),"Mutation fixture inode/owner changed since first custody check.");
    std::size_t written=0;
    while(written<next.size()){
        const auto n=::pwrite(fd,next.data()+written,next.size()-written,static_cast<off_t>(written));
        if(n<0&&errno==EINTR)continue;
        Need(n>0,"Fixture mutation FD write failed.");written+=static_cast<std::size_t>(n);
    }
    Need(::ftruncate(fd,static_cast<off_t>(next.size()))==0,"Fixture mutation FD length failed.");
    if(next==it->second.original){
        const timespec times[]{it->second.first.st_atim,it->second.first.st_mtim};
        Need(::futimens(fd,times)==0,"Restore exact original fixture modification time.");
    }
    Need(::fsync(fd)==0&&ReadFixtureFd(fd,next.size())==next&&::fstat(fd,&after)==0&&
         FixtureOwner(after)&&SameFixtureFile(opened,after)&&after.st_size==static_cast<off_t>(next.size())&&
         ::lstat(path.c_str(),&named)==0&&SameFixtureSnapshot(after,named)&&Regular(path),
         "Exact fixture mutation FD readback or identity failed.");
    if(next==it->second.original)
        Need(after.st_mtim.tv_sec==it->second.first.st_mtim.tv_sec&&after.st_mtim.tv_nsec==it->second.first.st_mtim.tv_nsec,
             "Original fixture mtime did not restore.");
}
}
int main(int argc,char** argv){
 try{
    if(argc==4&&std::string_view(argv[1])=="--read-refuse"){
        std::string error;
        Need(!NativeEditSession::OpenStaticPropLayout(fs::u8path(argv[2]),argv[3],error)&&!error.empty(),
             "Malformed exact marker was admitted.");
        std::cout<<"Malformed static layout refused.\n";return 0;
    }
    Need(argc==5,"Two exact private generated Projects and inventory digests required.");
    const auto a=VerifyFixture(argv[1],argv[2]),b=VerifyFixture(argv[3],argv[4]);
    Need(a.root!=b.root,"Distinct source and target Projects.");
    const auto marker=a.root.parent_path()/(a.root.filename().string()+".fate-prop-layout.json");
    Need(!fs::exists(fs::symlink_status(marker)),"Fresh exact generated marker destination.");
    std::string error;
    auto from=NativeEditSession::Open(argv[1],error);Need(bool(from),error);
    auto target=NativeEditSession::Open(argv[3],error);Need(bool(target),error);
    const auto source_rows=from->Project().static_instances;
    const auto source_geometry=from->Project().geometry.positions;
    const auto source_rev=from->GeometryRevision();
    const std::vector<std::string> selected{"visual","prop"}; // deterministic Recipe order
    Need(source_rows.size()==4&&source_rows[0].id=="prop"&&source_rows[1].id=="visual"&&
         source_rows[0].runtime_sha256!=source_rows[1].runtime_sha256&&target->Project().static_instances.empty(),
         "Actual distinct two source assets; independent target has no props.");
    const auto source_unchanged=[&](){
        return from->Project().static_instances==source_rows&&from->Project().geometry.positions==source_geometry&&
            from->GeometryRevision()==source_rev&&!from->IsDirty()&&ReadNativeSourceFile(a.project)==a.descriptor&&
            ReadNativeSourceFile(a.recipe)==a.recipe_before;
    };
    Need(!from->SaveStaticPropLayout(std::vector<std::string>{"prop","box"},source_rev,marker,error)&&
         !from->SaveStaticPropLayout(std::vector<std::string>{"prop","missing"},source_rev,marker,error)&&
         !from->SaveStaticPropLayout(std::vector<std::string>{"prop","prop"},source_rev,marker,error)&&
         !from->SaveStaticPropLayout(selected,source_rev+1,marker,error)&&
         !from->SaveStaticPropLayout(selected,source_rev,a.root/"private.fate-prop-layout.json",error)&&
         !fs::exists(marker)&&source_unchanged(),"Invalid capture or inside source publication refused.");
    const auto digest=from->SaveStaticPropLayout(selected,source_rev,marker,error);
    Need(bool(digest)&&source_unchanged(),error);
    const auto original=BoundedRead(marker,64*1024);
    Need(Hash(original)==*digest&&!from->SaveStaticPropLayout(selected,source_rev,marker,error)&&
         BoundedRead(marker,64*1024)==original,"Actual fresh exclusive marker, occupied file retained.");
    Need(!NativeEditSession::OpenStaticPropLayout(marker,std::string(64,'0'),error),"Wrong marker SHA refused.");
    const auto layout=NativeEditSession::OpenStaticPropLayout(marker,*digest,error);
    Need(layout&&layout->Rows().size()==2&&layout->Slots().size()==2&&layout->Rows()[0].offset==std::array<float,3>{}&&
         layout->Rows()[1].offset==std::array<float,3>{20.F,1.F,0.F}&&
         layout->Slots()[0].runtime_sha256==source_rows[0].runtime_sha256&&
         layout->Slots()[1].runtime_sha256==source_rows[1].runtime_sha256,"Actual independent marker parse, anchor and pin order.");
    const auto baseline=target->Project().geometry.positions;
    const auto base_tri=target->Project().geometry.triangles;
    const auto base_collision=std::vector<float>(target->Project().geometry.CollisionPositions().begin(),target->Project().geometry.CollisionPositions().end());
    const auto base_ci=std::vector<int>(target->Project().geometry.CollisionTriangles().begin(),target->Project().geometry.CollisionTriangles().end());
    const auto rev=target->GeometryRevision();
    constexpr std::array<float,3> anchor{1.F,2.F,3.F};
    using Mapping=NativeEditSession::StaticPropLayoutMapping;
    const std::vector<Mapping> mapping{{1,"installed/beta/navigation.asset.json"},{0,"installed/alpha/navigation.asset.json"}};
    const auto unchanged=[&](){
        return target->Project().static_instances.empty()&&target->Project().geometry.positions==baseline&&
            target->Project().geometry.triangles==base_tri&&std::ranges::equal(target->Project().geometry.CollisionPositions(),base_collision)&&
            std::ranges::equal(target->Project().geometry.CollisionTriangles(),base_ci)&&
            target->GeometryRevision()==rev&&!target->IsDirty()&&!target->NextUndoIsStaticPropGroup()&&
            ReadNativeSourceFile(b.project)==b.descriptor&&ReadNativeSourceFile(b.recipe)==b.recipe_before;
    };
    const auto refuse=[&](std::vector<Mapping> m,std::array<float,3> at,std::size_t r){
        return !target->PlaceStaticPropLayout(*layout,m,at,r,error)&&!error.empty()&&unchanged();
    };
    Need(refuse({mapping[0]},anchor,rev)&&refuse({mapping[0],mapping[0]},anchor,rev)&&
         refuse({{2,mapping[0].manifest},mapping[1]},anchor,rev)&&
         refuse({{0,mapping[0].manifest},{1,mapping[1].manifest}},anchor,rev)&&
         refuse({{0,"../outside.asset.json"},mapping[0]},anchor,rev)&&
         refuse({{0,"absent.asset.json"},mapping[0]},anchor,rev)&&
         refuse(mapping,{1001,0,0},rev)&&refuse(mapping,anchor,rev+1),
         "Missing, duplicate, unknown, wrong digest, traversal, absent, extreme and stale mapping rejected.");
    const auto mapped=b.root/"installed/beta/navigation.asset.json";
    const auto exact=BoundedRead(mapped,max_file);
    WriteExact(mapped,exact,exact+" ");
    const bool stale=refuse(mapping,anchor,rev);
    WriteExact(mapped,exact+" ",exact);
    Need(stale,"Hash-consistent stale installed asset manifest refused.");
    WriteExact(marker,original,original+" ");
    const bool stale_marker=refuse(mapping,anchor,rev);
    WriteExact(marker,original+" ",original);
    Need(stale_marker,"Stale external layout marker refused.");
    const bool denied=!target->PlaceStaticPropLayout(*layout,mapping,anchor,rev,error,
        [](const NativeProject&,std::string& diagnostic){diagnostic="Explicit fixture candidate refusal";return false;})&&unchanged();
    Need(denied,"Actual composed preflight refusal leaves target unchanged.");
    const bool late=!target->PlaceStaticPropLayout(*layout,mapping,anchor,rev,error,
        [&](const NativeProject&,std::string&){WriteExact(mapped,exact,exact+" ");return true;})&&unchanged();
    WriteExact(mapped,exact+" ",exact);
    Need(late,"Actual late installed dependency change refused before adoption.");
    const bool late_marker=!target->PlaceStaticPropLayout(*layout,mapping,anchor,rev,error,
        [&](const NativeProject&,std::string&){WriteExact(marker,original,original+" ");return true;})&&unchanged();
    WriteExact(marker,original+" ",original);
    Need(late_marker,"Actual late external marker change refused before adoption.");
    const auto added=target->PlaceStaticPropLayout(*layout,mapping,anchor,rev,error);
    Need(added&&*added==std::vector<std::string>{"static-1","static-2"},error);
    std::vector<NativeStaticInstance> expected;
    for(unsigned i=0;i<2;++i){
        auto row=source_rows[i];row.id=added->at(i);
        row.manifest=i==0?"installed/alpha/navigation.asset.json":"installed/beta/navigation.asset.json";
        for(unsigned axis=0;axis<3;++axis)row.position[axis]=source_rows[i].position[axis]-source_rows[0].position[axis]+anchor[axis];
        expected.push_back(std::move(row));
    }
    const auto& g=target->Project().geometry;
    const auto after=g.positions;
    const auto ai=g.triangles;
    const auto cp=std::vector<float>(g.CollisionPositions().begin(),g.CollisionPositions().end());
    const auto ci=std::vector<int>(g.CollisionTriangles().begin(),g.CollisionTriangles().end());
    const auto accepted=[&](){
        return target->Project().static_instances==expected&&target->Project().geometry.positions==after&&
            target->Project().geometry.triangles==ai&&std::ranges::equal(target->Project().geometry.CollisionPositions(),cp)&&
            std::ranges::equal(target->Project().geometry.CollisionTriangles(),ci);
    };
    Need(accepted()&&target->GeometryRevision()==rev+1&&target->IsDirty()&&target->NextUndoIsStaticPropGroup()&&
         after.size()==baseline.size()+192&&ai.size()==base_tri.size()+96&&cp.size()==base_collision.size()+96&&ci.size()==base_ci.size()+48&&
         std::equal(baseline.begin(),baseline.end(),after.begin())&&std::equal(base_tri.begin(),base_tri.end(),ai.begin())&&
         std::equal(base_collision.begin(),base_collision.end(),cp.begin())&&std::equal(base_ci.begin(),base_ci.end(),ci.begin())&&
         ReadNativeSourceFile(b.recipe)==b.recipe_before&&source_unchanged(),"Actual atomic cross-scene render/collision composition.");
    // Independent source-to-target actual vertex rows, not just counts.
    for(unsigned i=0;i<2;++i)for(unsigned component=0;component<96;++component){
        const unsigned axis=component%3;const std::size_t source=96+i*96+component,target_index=baseline.size()+i*96+component;
        const double expected_position=double(source_geometry[source])-source_rows[0].position[axis]+anchor[axis];
        Need(std::abs(double(after[target_index])-expected_position)<.00002,"Actual source-to-target relative geometry differs.");
    }
    WriteExact(mapped,exact,exact+" ");
    const bool stale_history=!target->Undo(&error)&&accepted()&&!target->Save(error)&&accepted()&&
         ReadNativeSourceFile(b.recipe)==b.recipe_before;
    WriteExact(mapped,exact+" ",exact);
    Need(stale_history,"Actual mapped dependency stale history/Save refused.");
    // Marker is an import input only; after acceptance the ordinary Recipe
    // is independent of it and retains only exact installed asset bindings.
    WriteExact(marker,original,original+" ");
    Need(target->Undo(&error)&&!target->IsDirty()&&target->GeometryRevision()==rev+2&&
         target->Project().static_instances.empty()&&target->Project().geometry.positions==baseline&&
         !target->Undo(&error)&&target->Redo(&error)&&target->GeometryRevision()==rev+3&&accepted()&&
         target->IsDirty()&&!target->Redo(&error),"Actual one Undo/Redo and independent local Recipe history after import.");
    Need(target->Save(error)&&!target->IsDirty()&&ReadNativeSourceFile(b.project)==b.descriptor,error);
    WriteExact(marker,original+" ",original);
    const auto cold=NativeEditSession::Open(argv[3],error);
    Need(cold&&cold->Project().static_instances==expected&&cold->Project().geometry.positions==after&&
         cold->Project().geometry.triangles==ai&&std::ranges::equal(cold->Project().geometry.CollisionPositions(),cp)&&
         std::ranges::equal(cold->Project().geometry.CollisionTriangles(),ci)&&source_unchanged(),"Actual cold target, source immutable.");
    Need(target->Undo(&error)&&target->IsDirty()&&target->Redo(&error)&&!target->IsDirty()&&accepted(),
         "Actual one group history retained after Save.");
    std::cout<<"Actual static prop layout marker,"<<*digest<<",2 slots,2 rows, independent local mapping, exact geometry and collision, one UndoRedo/Save/cold.\n";
    return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
