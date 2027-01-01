#include "native_reviewed_classic_causal_result.h"
#include <iostream>
using namespace fate::npr::reviewed_classic;
int main(){
    const RoleObservation direct{100,16,16,100,99},zero{100,0,0,100,99};
    MaskChecks m;m.named_ranges=2;m.eligible_bounds_compared=14;m.compared_fits=m.replay_fits=m.replay_images=7;
    m.replay_pixels=7*raw_pixels;m.common_receiver_pixels=1000;
    m.role[1]=m.role[2]={16,16,0,0,0};m.alternate_positive.fill(16);m.alternate_marginal.fill(16);
    m.original_positive[0]=m.original_marginal[0]=834;
    unsigned n=0;
    const auto need=[&](bool ok){if(!ok)throw ++n;++n;};
    try {
        need(ClassifyRole("","primary",direct)==Visibility::DirectVisible);
        need(ClassifyRole("sunset-backlight","beta",zero,&m)==Visibility::ProvedStaticMasked);
        need(ClassifyRole("sunset-backlight","primary",zero,&m)==Visibility::ProvedStaticMasked);
        need(ClassifyRole("sunset-backlight","alpha",zero,&m)==Visibility::Unknown);
        need(ClassifyRole("oppressive-overcast","beta",zero,&m)==Visibility::Unknown);
        need(ClassifyRole("sunset-backlight","beta",zero)==Visibility::Unknown);
        need(ClassifyRole("missing","beta",direct)==Visibility::Unknown);
        need(ClassifyRole("","foreign",direct)==Visibility::Unknown);
        auto r=zero;r.positive=r.marginal=14;need(ClassifyRole("sunset-backlight","beta",r,&m)==Visibility::Unknown);
        r=zero;r.positive=16;need(ClassifyRole("sunset-backlight","beta",r,&m)==Visibility::Unknown);
        r=direct;r.same=98;need(ClassifyRole("","primary",r)==Visibility::Unknown);
        r=direct;r.marginal=17;need(ClassifyRole("","primary",r)==Visibility::Unknown);
        for(unsigned i=0;i<16;++i){
            auto bad=m;switch(i){
            case 0:bad.named_ranges=1;break;case 1:bad.eligible_bounds_mismatch=1;break;
            case 2:bad.fit_mismatch=1;break;case 3:bad.replay_fit_mismatch=1;break;
            case 4:bad.replay_pixel_mismatch=1;break;case 5:bad.replay_pixels--;break;
            case 6:bad.receiver_alpha_mismatch=1;break;case 7:bad.role[1].restored=15;break;
            case 8:bad.role[1].marginal=15;break;case 9:bad.role[1].not_already_shaded=1;break;
            case 10:bad.role[1].original_changed=1;break;case 11:bad.alternate_marginal[0]=15;break;
            case 12:bad.original_positive[0]=833;break;case 13:bad.original_marginal[0]=833;break;
            case 14:bad.alternate_positive[0]=1001;break;case 15:bad.alternate_marginal[1]=17;break;}
            need(ClassifyRole("sunset-backlight","beta",zero,&bad)==Visibility::Unknown);
        }
        m.role[0]={16,16,0,0,0};m.alternate_positive[1]=m.alternate_marginal[1]=16;
        m.original_positive=m.original_marginal={0,5073,0};
        need(ClassifyRole("extreme-dramatic","alpha",zero,&m)==Visibility::ProvedStaticMasked);
        need(ClassifyRole("extreme-dramatic","primary",zero,&m)==Visibility::ProvedStaticMasked);
        NativeDoorTriggerWorldTable world;
        const auto row=[](std::size_t i,const char* id,std::array<float,3> hinge,bool locked,bool open){
            const auto pose=PoseFromDoorHinge(hinge,open);
            return NativeDoorTriggerWorldTable::Door{i,i,id,hinge,pose.center,pose.yaw,true,locked,open,true,true};
        };
        world.doors={row(0,"interactive-door",{1.9F,-.15F,1.2F},true,false),
            row(1,"remote-door",{4.5F,-.15F,2.4F},false,false)};
        need(KnownB4DoorRows(world));
        auto bad_world=world;bad_world.doors.pop_back();need(!KnownB4DoorRows(bad_world));
        bad_world=world;bad_world.doors[1].center[0]+=.1F;need(!KnownB4DoorRows(bad_world));
        bad_world=world;bad_world.doors[1]=row(1,"remote-door",{4.5F,-.15F,2.4F},false,true);need(!KnownB4DoorRows(bad_world));
        bad_world=world;bad_world.doors[1].locked=true;need(!KnownB4DoorRows(bad_world));
        bad_world=world;bad_world.doors[1].door_index=0;need(!KnownB4DoorRows(bad_world));
        world.doors[0]=row(0,"interactive-door",{1.9F,-.15F,1.2F},false,true);need(KnownB4DoorRows(world));
        std::string error;need(!Receipt::Evaluate(Observation{},error)&&!error.empty());
        std::cout<<"Exact Classic causal numeric classifier "<<n<<" checks; no actual GPU/owner acceptance\n";
    }catch(unsigned failure){std::cerr<<"classifier assertion "<<failure<<'\n';return 1;}
}
