#include "native_motion_audition.h"
#include <json.hpp>
#include <filesystem>
#include <chrono>
#include <iterator>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <picosha2.h>
namespace {
using J=nlohmann::json;
namespace fs=std::filesystem;
void Need(bool b,const char* e){if(!b)throw std::runtime_error(e);}
void Write(const fs::path& p,std::string_view data){std::ofstream f(p,std::ios::binary);f.write(data.data(),data.size());Need(bool(f),"write test fixture");}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
}
int main(int argc,char** argv)
{
    try
    {
        Need(argc==2,"new temporary audition test directory");
        const auto base=fs::absolute(argv[1]).lexically_normal();
        fs::create_directories(base);
        const auto root=fs::canonical(base)/("run-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        Need(fs::create_directory(root),"new isolated test directory only");
        struct Cleanup { fs::path owned; ~Cleanup(){std::error_code ec;fs::remove_all(owned,ec);} } cleanup{root};
        SkinnedCharacter rig;rig.node_names={"root","hand"};rig.node_parents={std::nullopt,0U};
        rig.bind_local={{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},{1,0,0,0,0,1,0,0,0,0,1,0,0,.4F,0,1}};
        const J a={{"version",1},{"duration_seconds",1.F},{"tracks",J::array({{{"node","hand"},{"rotation_xyzw",J::array({J::array({0,0,0,0,1}),J::array({1,0,0,0,1})})}}})}};
        auto b=a;b["duration_seconds"]=2.F;
        b["tracks"][0]["rotation_xyzw"]=J::array({J::array({0,0,0,0,1}),J::array({1,0,0,.707106781,.707106781}),J::array({2,0,0,0,1})});
        const auto candidate=root/"candidate.motion.json",baseline=root/"original.motion.json",project=root/"fate.project.json";
        Write(candidate,b.dump());Write(baseline,a.dump());Write(project,"immutable test project sentinel");
        std::string error;
        const auto snapshot=NativeMotionAudition::Open(root,"candidate.motion.json",rig,error);
        const auto original=NativeMotionAudition::Open(root,baseline,rig,error);
        Need(snapshot&&original&&snapshot->source_name=="candidate.motion.json"&&snapshot->sha256==Hash(b.dump()),"explicit relative snapshot and file digest");
        const auto canonical_utf8=fs::canonical(candidate).u8string();
        const std::string expected_path(canonical_utf8.begin(),canonical_utf8.end());
        Need(snapshot->source_path_utf8==expected_path&&original->source_path_utf8!=expected_path,
            "captured exact canonical UTF-8 path independently of editable input");
        NativeCharacterMotion x,y;
        Need(x.Initialize(rig,original->clip)&&y.Initialize(rig,snapshot->clip),"actual Ozz source preview");
        Need(x.SampleLoop(NativeMotionAudition::SecondsAtPhase(.5F,original->clip.duration_seconds))&&
            y.SampleLoop(NativeMotionAudition::SecondsAtPhase(.5F,snapshot->clip.duration_seconds)),"same normalized A/B phase");
        Need(x.WorldPose()[1]!=y.WorldPose()[1],"actual Ozz pose difference at same normalized phase");
        Need(NativeMotionAudition::SecondsAtPhase(1.F,2.F)<2.F,"endpoint scrub not wrapped");
        const auto before=y.WorldPose()[1];
        auto same_size=b;
        same_size["tracks"][0]["rotation_xyzw"][1]=J::array({1,.707106781,0,0,.707106781});
        Need(same_size.dump().size()==b.dump().size()&&same_size.dump()!=b.dump(),"equal-sized changed file fixture");
        Write(candidate,same_size.dump()); // Explicit external user edit, not audition.
        Need(y.SampleLoop(NativeMotionAudition::SecondsAtPhase(.5F,snapshot->clip.duration_seconds))&&
            y.WorldPose()[1]==before&&snapshot->sha256==Hash(b.dump()),"snapshot unaffected by external file edit");
        const auto fresh=NativeMotionAudition::Open(root,candidate,rig,error);
        Need(fresh&&fresh->sha256==Hash(same_size.dump())&&fresh->source_path_utf8==expected_path&&
            snapshot->source_path_utf8==expected_path&&snapshot->sha256==Hash(b.dump()),"explicit reload reads same-size new bytes, preserves old provenance");
        NativeCharacterMotion fresh_motion;
        Need(fresh_motion.Initialize(rig,fresh->clip)&&fresh_motion.SampleLoop(NativeMotionAudition::SecondsAtPhase(.5F,fresh->clip.duration_seconds))&&
            fresh_motion.WorldPose()[1]!=before,"same-size edit only changes pose upon explicit reload");
        unsigned rejected=0;
        auto reject=[&](const fs::path& f){
            Need(!NativeMotionAudition::Open(root,f,rig,error)&&!error.empty(),"malformed source must reject");
            ++rejected;
        };
        auto bad=a;bad["version"]=2;Write(root/"bad.motion.json",bad.dump());reject("bad.motion.json");
        bad=a;bad["tracks"].push_back(bad["tracks"][0]);Write(root/"duplicate.motion.json",bad.dump());reject("duplicate.motion.json");
        bad=a;bad["tracks"][0]["node"]="unknown";Write(root/"unknown.motion.json",bad.dump());reject("unknown.motion.json");
        bad=a;bad["tracks"][0]["rotation_xyzw"][1][0]=0;Write(root/"clock.motion.json",bad.dump());reject("clock.motion.json");
        reject("../candidate.motion.json");reject("missing.motion.json");reject("fate.project.json");
        Write(root/"bad-json.motion.json","{");reject("bad-json.motion.json");
        Write(root/"large.motion.json",std::string(4U*1024U*1024U+1U,'x'));reject("large.motion.json");
        std::error_code ec;fs::create_symlink(baseline,root/"linked.motion.json",ec);if(!ec)reject("linked.motion.json");
        std::ifstream immutable(project);std::string s((std::istreambuf_iterator<char>(immutable)),{});
        Need(s=="immutable test project sentinel"&&rejected>=9,"no Project write and malformed cases");
        std::cout<<"Actual Ozz normalized audition A/B snapshot, canonical source and same-size reload, immutable Project, "<<rejected<<" negative cases PASS\n";
        return 0;
    }
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
