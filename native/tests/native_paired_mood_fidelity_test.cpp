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
    Need(argc==3,"Exact generated fixture and inventory digest required.");
    const auto f=VerifyFixture(argv[1],argv[2]);
    const auto pins=PinInventory(f.root,argv[2]);
    const auto candidate=f.root/"fidelity/paired.json",ramp=f.root/"fidelity/paired.ramp.json";
    const auto exact=BoundedRead(candidate,max_file),ramp_bytes=BoundedRead(ramp,max_file);
    Need(pins.at(candidate).sha==Hash(exact)&&pins.at(ramp).sha==Hash(ramp_bytes),"Pinned candidate files required.");
    const auto pin=Hash(exact);
    std::string error;auto edit=NativeEditSession::Open(argv[1],error);
    Need(bool(edit)&&edit->SelectStep(1),error);
    const auto& old=edit->Project();
    Need(old.character&&old.additional_actors.size()==1&&old.static_instances.size()==1&&old.bricks.size()==2&&
         old.fidelity_profiles.size()==3&&edit->SavedFidelity()&&edit->SavedFidelity()->id=="classic-cel",
         "Actual composed saved scene with prior Fidelity.");
    const auto same_disk=[&](){return ReadNativeSourceFile(f.project)==f.descriptor&&ReadNativeSourceFile(f.recipe)==f.recipe_before;};
    const auto composed=[&](const NativeProject& p){
        return p.recipe_sha256==old.recipe_sha256&&p.scene_runtime_sha256==old.scene_runtime_sha256&&
            p.character_runtime_sha256==old.character_runtime_sha256&&p.character_material_sha256==old.character_material_sha256&&
            p.additional_actors.size()==1&&p.additional_actors[0].id==old.additional_actors[0].id&&
            p.additional_actors[0].binding.character_runtime_sha256==old.additional_actors[0].binding.character_runtime_sha256&&
            p.static_instances==old.static_instances&&p.geometry.positions==old.geometry.positions&&p.geometry.triangles==old.geometry.triangles&&
            p.geometry.color_ranges==old.geometry.color_ranges&&std::ranges::equal(p.geometry.CollisionPositions(),old.geometry.CollisionPositions())&&
            std::ranges::equal(p.geometry.CollisionTriangles(),old.geometry.CollisionTriangles())&&
            std::ranges::equal(p.geometry.CollisionPartitions(),old.geometry.CollisionPartitions())&&p.bricks.size()==2;
    };
    const auto selected=[&](const NativeProject& p){
        const auto* a=p.SelectedFidelity();
        if(!a||a->id!="paired-fixture"||a->signed_preset_sha256!=pin||a->signed_ramp_sha256!=Hash(ramp_bytes)||
           a->actor_moods.size()!=4||a->scene_moods.size()!=4||p.fidelity_profiles.size()!=4||!composed(p))return false;
        // Independent literal values from the authored paired street palette and
        // stock Bishoujo actor palette, not values returned by the review API.
        const std::array<std::string_view,4> ids{"sunny-afternoon","sunset-backlight","oppressive-overcast","extreme-dramatic"};
        const std::array<std::array<float,3>,4> actor{{{.42F,.68F,-.62F},{-.44F,.28F,.86F},{.1F,.86F,-.50F},{.81F,-.39F,-.43F}}};
        const std::array<std::array<float,3>,4> actor_tint{{{1.05F,.99F,.92F},{1.26F,.83F,.77F},{.76F,.85F,.98F},{.67F,.55F,1.19F}}};
        const std::array<std::array<float,3>,4> scene{{{-.45F,.83F,-.33F},{.82F,.34F,-.46F},{-.15F,.96F,.23F},{-.79F,.36F,.49F}}};
        const std::array<std::array<float,3>,4> tint{{{1.07F,1.03F,.93F},{1.18F,.88F,.69F},{.87F,.96F,1.04F},{1.09F,.81F,1.02F}}};
        const std::array<std::array<float,3>,4> sky{{{1.F,1.03F,1.12F},{2.F,.55F,.27F},{1.83F,.76F,.50F},{1.15F,.42F,.93F}}};
        const std::array<NativeSceneShadowStyle,4> shadows{{{.58F,1.1F,{.55F,.69F,.89F},true},{.74F,1.6F,{.47F,.51F,.78F},true},
            {.24F,2.8F,{.72F,.80F,.89F},true},{.87F,.85F,{.39F,.35F,.68F},true}}};
        for(std::size_t i=0;i<ids.size();++i){
            const auto x=std::ranges::find_if(a->actor_moods,[&](const auto& m){return m.id==ids[i];});
            const auto y=std::ranges::find_if(a->scene_moods,[&](const auto& m){return m.id==ids[i];});
            if(x==a->actor_moods.end()||y==a->scene_moods.end()||x->key!=actor[i]||x->shadow_tint_linear!=actor_tint[i]||
               x->space!=ActorKeySpace::Camera||x->exposure_linear!=std::array<float,3>{1,1,1}||
               y->key!=scene[i]||y->environment_tint_linear!=tint[i]||y->sky_tint_linear!=sky[i]||y->shadows!=shadows[i])return false;
        }
        return true;
    };
    const auto refuse=[&](const fs::path& rel,std::string_view sha){
        return !edit->ReviewPairedMoodFidelity(rel,sha,error)&&!error.empty()&&same_disk();
    };
    auto review=edit->ReviewPairedMoodFidelity("fidelity/paired.json",pin,error);
    Need(review&&review->ramp=="fidelity/paired.ramp.json"&&review->preset_sha256==pin&&review->ramp_sha256==Hash(ramp_bytes)&&same_disk(),error);
    Need(refuse("fidelity/paired.json",std::string(64,'0'))&&refuse("../outside.json",pin)&&refuse(candidate,pin)&&
        refuse("candidate-link.asset.json",pins.at(f.root/"candidate/navigation.asset.json").sha),"Wrong digest, nonlocal paths and symlink refused.");
    for(const auto* name:{"duplicate-id","missing-pair","wrong-pair","unknown-field","duplicate-key","wrong-ramp","wrong-ramp-schema","float-version","bad-direction","bad-type","traversal"}){
        const auto rel=fs::path("fidelity")/(std::string(name)+".json");
        Need(refuse(rel,pins.at(f.root/rel).sha),std::string("Malformed reviewed candidate admitted: ")+name);
    }
    auto wrong=*review;wrong.source_closure_sha256=std::string(64,'0');
    Need(!edit->InstallReviewedPairedMoodFidelity(wrong,error)&&same_disk(),"False reviewed source token refused.");
    wrong=*review;wrong.ramp_sha256=std::string(64,'0');
    Need(!edit->InstallReviewedPairedMoodFidelity(wrong,error)&&same_disk(),"False reviewed ramp token refused.");
    bool preflight=false;
    Need(!edit->InstallReviewedPairedMoodFidelity(*review,error,[&](const NativeProject& p,std::string& e){
        preflight=selected(p)&&same_disk();e="Explicit candidate refusal";return false;
    })&&preflight&&error=="Explicit candidate refusal"&&same_disk(),"Actual preflight refusal preserves original.");
    WriteExact(candidate,exact,exact+" ");
    const bool stale=!edit->InstallReviewedPairedMoodFidelity(*review,error)&&same_disk();
    WriteExact(candidate,exact+" ",exact);Need(stale,"Actual stale preset bytes refused.");
    const auto saved_preset=f.root/"fidelity/classic-cel.json";
    const auto saved_bytes=BoundedRead(saved_preset,max_file);
    Need(Hash(saved_bytes)==pins.at(saved_preset).sha,"Exact saved dependency control.");
    bool late_source_called=false;
    const bool late_source=!edit->InstallReviewedPairedMoodFidelity(*review,error,[&](const NativeProject& p,std::string&){
        late_source_called=selected(p)&&same_disk();WriteExact(saved_preset,saved_bytes,saved_bytes+" ");return true;
    })&&same_disk();
    WriteExact(saved_preset,saved_bytes+" ",saved_bytes);
    Need(late_source&&late_source_called,"Actual late saved source dependency change refused before descriptor CAS.");
    bool late_called=false;
    const bool late=!edit->InstallReviewedPairedMoodFidelity(*review,error,[&](const NativeProject& p,std::string&){
        late_called=selected(p)&&same_disk();WriteExact(ramp,ramp_bytes,ramp_bytes+" ");return true;
    })&&same_disk();
    WriteExact(ramp,ramp_bytes+" ",ramp_bytes);Need(late&&late_called,"Actual late ramp change refused before descriptor CAS.");
    auto draft=NativeEditSession::Open(argv[1],error);Need(bool(draft),error);
    const auto refuses_draft=[&](){return !draft->ReviewPairedMoodFidelity("fidelity/paired.json",pin,error)&&same_disk();};
    Need(draft->PreviewFidelity(1)&&refuses_draft(),"Unsaved Fidelity preview refused.");
    draft=NativeEditSession::Open(argv[1],error);Need(bool(draft),error);
    Need(draft->SetSceneWind(std::array<float,3>{.1F,0.F,0.F})&&draft->IsDirty()&&refuses_draft(),
        "Dirty Recipe refused.");
    Need(draft->Undo(&error)&&!draft->IsDirty()&&refuses_draft(),"Nonempty history refused.");
    auto reopened=NativeEditSession::Open(argv[1],error);Need(bool(reopened)&&reopened->SelectStep(1),error);
    // All dependent bytes are exactly restored; the same complete review token
    // remains valid in a separately reopened same saved local Project.
    const auto renewed=reopened->ReviewPairedMoodFidelity("fidelity/paired.json",pin,error);Need(renewed&&*renewed==*review,error);
    bool accepted=false;
    auto installed=reopened->InstallReviewedPairedMoodFidelity(*renewed,error,[&](const NativeProject& p,std::string&){
        accepted=selected(p)&&same_disk();return accepted;
    });
    Need(installed&&accepted&&selected(installed->Project())&&!installed->IsDirty()&&installed->SelectedStep()==edit->SelectedStep()&&
        installed->SavedFidelity()&&installed->SavedFidelity()->id=="paired-fixture"&&ReadNativeSourceFile(f.recipe)==f.recipe_before,error);
    auto cold=NativeEditSession::Open(argv[1],error);
    Need(cold&&selected(cold->Project())&&cold->SavedFidelity()&&cold->SavedFidelity()->id=="paired-fixture"&&
        !cold->ReviewPairedMoodFidelity("fidelity/paired.json",pin,error),"Cold independently decoded paired default and refused duplicate install.");
    const auto actual=J::parse(ReadNativeSourceFile(f.project));auto expected=J::parse(f.descriptor);
    expected["fidelity"]["presets"].push_back({{"path","fidelity/paired.json"},{"sha256",pin}});
    expected["fidelity"]["default"]="paired-fixture";
    Need(actual==expected,"Descriptor changed beyond explicit append/default.");
    std::cout<<"Actual reviewed paired Mood Fidelity,4 actor/scene pairs, exact closure, explicit new default, cold and strict refusals.\n";
    return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
