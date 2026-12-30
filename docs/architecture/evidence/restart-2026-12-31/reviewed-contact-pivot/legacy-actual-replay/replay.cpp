#include "native_character_motion.h"
#include "native_support_skin.h"
#ifdef CAPTURE_REAL_OZZ
#include "native_project.h"
#endif
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <cmath>
#include <vector>
using P=SupportPoint;
void Check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class T>void Write(std::ostream& out,const T& value){out.write(reinterpret_cast<const char*>(&value),sizeof(T));}
template<class T>T Read(std::istream& in){T value{};in.read(reinterpret_cast<char*>(&value),sizeof(T));Check(bool(in),"truncated capture");return value;}
void WriteChain(std::ostream& out,const SupportSkinChain& c){
    Write(out,c.nodes);Write(out,c.window.begin);Write(out,c.window.end);Write(out,c.window.fade);Write(out,c.max_correction_m);
    Write(out,c.contact_offset_m);Write(out,c.max_knee_swivel_degrees);Write(out,std::uint8_t(c.reproject_springs_on_publication));
    Write(out,c.max_planted_slip_mps);Write(out,c.max_support_edge_slip_mps);
}
SupportSkinChain ReadChain(std::istream& in){
    SupportSkinChain c{};
    c.nodes=Read<std::array<std::uint32_t,3>>(in);c.window={Read<float>(in),Read<float>(in),Read<float>(in)};
    c.max_correction_m=Read<float>(in);c.contact_offset_m=Read<P>(in);c.max_knee_swivel_degrees=Read<float>(in);
    c.reproject_springs_on_publication=bool(Read<std::uint8_t>(in));c.max_planted_slip_mps=Read<float>(in);c.max_support_edge_slip_mps=Read<float>(in);
    return c;
}
constexpr unsigned count=200;constexpr float dt=1.F/60.F;
#ifdef CAPTURE_REAL_OZZ
int main(int argc,char** argv){
 try{
    Check(argc==3,"signed source Project and raw actual Ozz trace");
    std::string error;auto p=LoadNativeProject(argv[1],error);
    Check(p&&p->character&&p->character_locomotion&&p->character_walk_support,"actual signed legacy Project");
    const auto& rig=*p->character; NativeCharacterMotion motion;
    Check(motion.InitializeLocomotion(rig,*p->character_locomotion),"actual Ozz initialization");
    std::ofstream out(argv[2],std::ios::binary);
    Write(out,std::uint32_t(rig.node_parents.size()));
    for(const auto& parent:rig.node_parents)Write(out,parent?int(*parent):-1);
    Write(out,std::uint32_t(p->character_spring_roots.size()));
    for(auto node:p->character_spring_roots)Write(out,node);
    for(auto& chain:*p->character_walk_support)WriteChain(out,chain);
    const float yaw=CharacterFacingYaw(rig.faces_negative_z,0,1);Write(out,yaw);
    P origin{};
    for(unsigned frame=0;frame<count;++frame){
        const bool grounded=!(frame>=80&&frame<90);
        const float speed=(frame>=15&&frame<125)||(frame>=150&&frame<190)?p->player_move_speed_mps:0.F;
        Check(motion.AdvanceLocomotion(dt,speed,grounded),"actual signed Ozz sample");
        origin[2]+=speed*dt;
        const auto sample=motion.WalkPoseSample().value_or(CharacterWalkPoseSample{});
        Write(out,origin);Write(out,speed);Write(out,std::uint8_t(grounded));Write(out,sample.phase);Write(out,sample.weight);
        Write(out,std::uint32_t(sample.state));Write(out,std::uint32_t(motion.State()));
        for(const auto& m:motion.WorldPose())Write(out,m);
    }
    out.close();Check(bool(out),"capture exact actual Ozz stream");
    std::cout<<"200 actual signed old Ozz pose samples, exact rig/legacy support parameters\\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\\n";return 1;}
}
#else
int main(int argc,char** argv){
 try{
    Check(argc==3,"actual Ozz input and output");
    std::ifstream in(argv[1],std::ios::binary);const auto nodes=Read<std::uint32_t>(in);
    std::vector<std::optional<std::uint32_t>> parents(nodes);
    for(auto& p:parents){const int i=Read<int>(in);if(i>=0)p=static_cast<unsigned>(i);}
    std::vector<std::uint32_t> protected_roots(Read<std::uint32_t>(in));
    for(auto& n:protected_roots)n=Read<std::uint32_t>(in);
    std::array<NativeSupportSkin,2> solver;
    for(auto& s:solver)Check(s.Bind(parents,ReadChain(in),protected_roots),"bind actual signed fixed support");
    const float yaw=Read<float>(in);std::ofstream out(argv[2],std::ios::binary);
    std::vector<CharacterMatrix> ordinary(nodes),held,corrected;
    CharacterWalkPoseSample exposed{};unsigned applied=0,pubs=0;float unexposed=0;
    for(unsigned frame=0;frame<count;++frame){
        const auto origin=Read<P>(in);const auto speed=Read<float>(in);const bool grounded=bool(Read<std::uint8_t>(in));
        const auto phase=Read<float>(in),weight=Read<float>(in);
        CharacterWalkPoseSample sample{phase,weight,static_cast<CharacterMotionState>(Read<std::uint32_t>(in))};
        const auto state=static_cast<CharacterMotionState>(Read<std::uint32_t>(in));
        for(auto& m:ordinary)m=Read<CharacterMatrix>(in);
        const bool publication=frame%5==0;
        if(publication){held=ordinary;exposed=sample;unexposed=0;++pubs;}
        else unexposed=std::min(.18F,unexposed+speed*dt);
        corrected=held;const float rebase=std::min(.18F,unexposed+.015F);
        const bool eligible=grounded&&state==CharacterMotionState::Moving&&sample.state==CharacterMotionState::Moving&&sample.weight>=.95F&&
            exposed.state==CharacterMotionState::Moving&&exposed.weight>=.95F;
        for(auto& s:solver){
#ifdef REVIEWED_NEW
            const auto changed=s.Apply(corrected,origin,yaw,sample.phase,eligible,false,ordinary,rebase,
                HeldSupportTiming{dt,publication},{},nullptr,exposed.phase);
#else
            const auto changed=s.Apply(corrected,origin,yaw,sample.phase,eligible,false,ordinary,rebase,HeldSupportTiming{dt,publication});
#endif
            Write(out,std::uint8_t(changed));applied+=changed;
        }
        for(auto& m:corrected)Write(out,m);
    }
    Check(in.peek()==std::char_traits<char>::eof(),"no extra actual capture rows");
    out.close();Check(bool(out)&&applied>0,"actual active fixed support corrections");
    std::cout<<"200 actual signed old Ozz inputs, "<<pubs<<" 12Hz publications, "<<applied<<" fixed support corrections\\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\\n";return 1;}
}
#endif
