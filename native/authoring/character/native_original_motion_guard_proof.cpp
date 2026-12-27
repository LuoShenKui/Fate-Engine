#include "native_original_motion_guard.h"
#include <fstream>
#include <iostream>
using namespace FateOriginalMotionGuard;
Json Read(const char* p){std::ifstream s(p);Json j;s>>j;return j;}
int main(int argc,char** argv){
 if(argc!=3)return 2;
 auto a=Read(argv[1]),b=Read(argv[2]);std::string e;
 if(!Validate(a,b,e)){std::cerr<<e<<"\n";return 1;}
 unsigned rejected=0;
 auto reject=[&](Json c,const char* why){std::string x;if(Validate(a,c,x))throw std::runtime_error(std::string("Guard accepted ")+why);++rejected;std::cout<<why<<": "<<x<<"\n";};
 auto track=[&](Json& j,const char* n)->Json&{for(auto& t:j.at("tracks"))if(t.at("node")==n)return t;throw std::runtime_error("Missing track");};
 auto c=b;{auto& key=track(c,"Fate_Foot.L")["rotation_xyzw"][1]; const double x=key[1].get<double>(),w=key[4].get<double>(); key[1]=x*std::cos(.01)+w*std::sin(.01);key[4]=w*std::cos(.01)-x*std::sin(.01);}reject(c,"sole altered");
 c=b;track(c,"Fate_Head")["rotation_xyzw"][1][0]=0.04;reject(c,"time altered");
 c=b;track(c,"Fate_Head")["rotation_xyzw"][1][4]=100;reject(c,"nonunit orientation");
 c=b;track(c,"Fate_Head")["translation_xyz"]=Json::array();reject(c,"translation injected");
 c=b;c["tracks"].push_back(c["tracks"][0]);reject(c,"duplicate");
 c=b;track(c,"Fate_Head")["node"]="Fate_Pelvis";reject(c,"pelvis injected");
 c=b;c["duration_seconds"]=0.75;reject(c,"duration altered");
 c=b;auto& ts=c["tracks"];for(auto i=ts.begin();i!=ts.end();++i)if(i->at("node")=="Fate_UpperArm.L"){ts.erase(i);break;}reject(c,"baseline arm omitted");
 reject(a,"unchanged baseline");
 std::cout<<"PASS exact protected leg tracks and original pose clock; "<<rejected<<" negative cases\n";return rejected==9?0:1;
}
