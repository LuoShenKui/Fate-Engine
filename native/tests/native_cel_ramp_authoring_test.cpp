#include "native_environment_revision_fixture_guard.h"
#include <limits>
#include <cerrno>
#include <fcntl.h>
using namespace fate::test::environment_revision;
int main(int argc,char** argv){
 try{
    Need(argc==3,"Exact private generated Cel Ramp fixture and inventory pin required.");
    const auto f=VerifyFixture(argv[1],argv[2]);
    const auto pins=PinInventory(f.root,argv[2]);
    std::string error;auto edit=NativeEditSession::Open(argv[1],error);
    Need(bool(edit),error);
    const auto& old=edit->Project();Need(old.character&&old.additional_actors.size()==1&&old.fidelity_profiles.size()==3,"Actual composed actor roster.");
    const auto rows=edit->ReviewCelRampTargets(error);
    Need(error.empty()&&rows.size()==1&&rows[0].semantic=="Skin"&&rows[0].region=="Face"&&
        rows[0].material_slots==std::vector<std::string>{"primary / AuthoredFace"},"Actual exact indexed Skin/Face target, no unused/peer roles.");
    const auto review=rows.front();auto draft=review.original;
    Need(draft.count==2,"Original two-band authoring ramp.");
    draft.count=3;draft.colors[0]={.12F,.22F,.31F,1.F};draft.colors[1]={.47F,.56F,.67F,1.F};draft.colors[2]={.8F,.9F,1.1F,1.F};
    draft.stops[0]={.32F,.04F,0,0};draft.stops[1]={.71F,.08F,0,0};draft.antialias=false;
    auto preview=edit->PreviewCelRamp(review,draft,error);
    Need(preview&&preview->ForMaterial("Skin","Face").count==3&&preview->ForMaterial("Skin","Face").colors[2]==draft.colors[2]&&
        preview->ForMaterial("Eye","").count==review.original.count&&old.SelectedFidelity()->ramp.ForMaterial("Skin","Face").count==2,
        "Actual independent preview changed only selected override, not source.");
    const auto disk=[&]{return ReadNativeSourceFile(f.project)==f.descriptor&&ReadNativeSourceFile(f.recipe)==f.recipe_before;};
    const auto no_save=[&](const auto& r,const auto& d,std::string_view id){
        return !edit->SaveCelRamp(r,d,id,"Local test palette",error,[](const auto&,auto&){return true;})&&!error.empty()&&disk();
    };
    Need(disk(),"Preview is not a source mutation.");
    auto wrong=review;wrong.source_closure_sha256=std::string(64,'0');
    Need(!edit->PreviewCelRamp(wrong,draft,error)&&no_save(wrong,draft,"stale"),"Wrong closure token refused.");
    wrong=review;wrong.semantic="Hair";Need(!edit->PreviewCelRamp(wrong,draft,error)&&no_save(wrong,draft,"wrong-role"),"Unknown exact used role refused.");
    wrong=review;wrong.material_slots={"peer / AuthoredHair"};Need(no_save(wrong,draft,"wrong-slot"),"Wrong roster refused.");
    Need(no_save(review,review.original,"no-op")&&no_save(review,draft,"classic-cel")&&
        no_save(review,draft,"../bad")&&no_save(review,draft,"occupied"),"No-op, duplicate, traversal and occupied directory refused.");
    for(unsigned k=0;k<7;++k){
        auto bad=draft;
        switch(k){
            case 0:bad.count=0;break;case 1:bad.count=9;break;
            case 2:bad.colors[1][0]=std::numeric_limits<float>::quiet_NaN();break;
            case 3:bad.colors[0][3]=.5F;break;
            case 4:bad.stops[0][0]=bad.stops[1][0];break;
            case 5:bad.stops[1][1]=.51F;break;
            case 6:bad.colors[2][2]=4.01F;break;
        }
        Need(!edit->PreviewCelRamp(review,bad,error)&&no_save(review,bad,"bad-number"),"Invalid Ramp preview/save refused.");
    }
    Need(!edit->SaveCelRamp(review,draft,"missing-preflight","Local test palette",error,{})&&disk(),"Required preflight absent.");
    const auto selected=[&](const NativeProject& p){
        const auto* a=p.SelectedFidelity();
        return a&&a->id=="local-test"&&a->ramp.ForMaterial("Skin","Face").count==3&&
            a->ramp.ForMaterial("Skin","Face").colors[0]==draft.colors[0]&&
            a->ramp.ForMaterial("Skin","Face").stops[1]==draft.stops[1]&&!a->ramp.ForMaterial("Skin","Face").antialias&&
            a->ramp.ForMaterial("Eye","").colors==old.SelectedFidelity()->ramp.ForMaterial("Eye","").colors&&
            p.recipe_sha256==old.recipe_sha256&&p.scene_runtime_sha256==old.scene_runtime_sha256&&
            p.character_runtime_sha256==old.character_runtime_sha256&&p.character_material_sha256==old.character_material_sha256&&
            p.additional_actors.size()==1&&p.additional_actors[0].binding.character_runtime_sha256==old.additional_actors[0].binding.character_runtime_sha256&&
            p.geometry.positions==old.geometry.positions&&p.geometry.triangles==old.geometry.triangles&&p.static_instances==old.static_instances;
    };
    bool preflight=false;
    Need(!edit->SaveCelRamp(review,draft,"local-test","Local test palette",error,[&](const auto& p,auto& e){
        preflight=selected(p)&&disk();e="deliberate renderer preflight rejection";return false;
    })&&preflight&&error=="deliberate renderer preflight rejection"&&disk()&&!fs::exists(f.root/"fidelity/cel-local-test"),
        "Refused candidate restores exact prior descriptor; owned unpublished files removed.");
    // Mutate only this operation's newly-created private candidate after
    // the real loader consumed it, and independently prove stale rejection.
    // Original source inputs are never opened writable by this test.
    preflight=false;
    const auto candidate_dir=f.root/"fidelity/cel-local-test";
    const auto candidate_ramp=candidate_dir/"ramp.json";
    Need(!edit->SaveCelRamp(review,draft,"local-test","Local test palette",error,[&](const auto& p,auto&){
        preflight=selected(p)&&disk();
        Need(preflight&&Regular(candidate_ramp),"Exact generated late candidate required.");
        struct stat named{},opened{},after{},final{};
        Need(::lstat(candidate_ramp.c_str(),&named)==0&&(named.st_mode&0777)==0600&&
            named.st_size>0&&named.st_size<static_cast<off_t>(max_file),"Private late candidate bounds.");
        const auto original=BoundedRead(candidate_ramp,max_file);
        Need(p.SelectedFidelity()->signed_ramp_sha256==Hash(original),"Actual consumed late candidate pin.");
        const int fd=::open(candidate_ramp.c_str(),O_RDWR|O_APPEND|O_NOFOLLOW|O_CLOEXEC);
        Need(fd>=0,"Cannot open owned staged late candidate.");
        struct Close{int fd;~Close(){::close(fd);}} close{fd};
        const auto same=[](const struct stat& a,const struct stat& b){
            return a.st_dev==b.st_dev&&a.st_ino==b.st_ino&&a.st_mode==b.st_mode&&a.st_uid==b.st_uid&&
                a.st_gid==b.st_gid&&a.st_nlink==b.st_nlink&&a.st_nlink==1;
        };
        Need(::fstat(fd,&opened)==0&&same(named,opened)&&opened.st_size==named.st_size&&
            opened.st_mtim.tv_sec==named.st_mtim.tv_sec&&opened.st_mtim.tv_nsec==named.st_mtim.tv_nsec,
            "Owned opened late candidate identity changed.");
        std::string checked(original.size(),'\0');std::size_t off=0;
        while(off<checked.size()){
            const auto n=::pread(fd,checked.data()+off,checked.size()-off,static_cast<off_t>(off));
            if(n<0&&errno==EINTR)continue;
            Need(n>0,"Cannot read exact late candidate FD.");off+=static_cast<std::size_t>(n);
        }
        Need(checked==original,"Late candidate FD bytes differ.");
        ssize_t wrote;do{wrote=::write(fd," ",1);}while(wrote<0&&errno==EINTR);
        Need(wrote==1&&::fsync(fd)==0&&::fstat(fd,&after)==0&&same(opened,after)&&after.st_size==opened.st_size+1&&
            ::lstat(candidate_ramp.c_str(),&final)==0&&same(after,final)&&final.st_size==after.st_size&&
            BoundedRead(candidate_ramp,max_file)==original+" ","Exact owned candidate late mutation failed.");
        std::cout<<"Actual late candidate original SHA "<<Hash(original)<<" mutated SHA "<<Hash(original+" ")<<" inode "<<opened.st_ino<<'\n';
        return true;
    })&&preflight&&error=="Character revision dependency exceeds bounded read budget."&&disk()&&!fs::exists(candidate_dir),
        "Late actual consumed candidate dependency changed before CAS; prior descriptor exact, owned staged files removed.");
    std::cout<<"Actual late candidate refusal "<<error<<'\n';
    preflight=false;
    auto saved=edit->SaveCelRamp(review,draft,"local-test","Local test palette",error,[&](const auto& p,auto&){
        preflight=selected(p)&&disk();return preflight;
    });
    Need(saved&&preflight&&selected(saved->Project())&&ReadNativeSourceFile(f.recipe)==f.recipe_before,"Actual append/default CAS.");
    auto cold=NativeEditSession::Open(argv[1],error);
    Need(cold&&selected(cold->Project())&&cold->Project().fidelity_profiles.size()==4&&cold->SavedFidelity()->id=="local-test","Actual cold reload.");
    for(const auto& [path,pin]:pins)if(path!=f.project)
        Need(Hash(BoundedRead(path,max_file))==pin.sha,"Original fixture dependency changed.");
    Need(!edit->SaveCelRamp(review,draft,"stale-after","Local test palette",error,[](const auto&,auto&){return true;})&&
        !fs::exists(f.root/"fidelity/cel-stale-after"),"Stale original owner after publication refused.");
    std::cout<<"Actual Native Cel Ramp authoring CPU, exact existing Skin/Face, immutable two-file append, cold reload and refusals\n";
    return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
