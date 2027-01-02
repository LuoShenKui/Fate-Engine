#include "native_project.h"
#include "native_project_files.h"
#include "native_scene_feature_motion.h"
#include <picosha2.h>
#include <fstream>
#include <algorithm>
#ifdef __linux__
#include <sys/stat.h>
#include <unistd.h>
#endif
#include <json.hpp>
#include <iostream>
#include <stdexcept>
#include <string_view>
namespace {
struct ProjectOnly final:NativeProjectFileAccess {
    std::filesystem::path file;std::string expected;bool read=false;
    ProjectOnly(std::filesystem::path p,std::string digest):file(std::move(p)),expected(std::move(digest)){}
    void BeforeRead(const std::filesystem::path& p)override{
        if(p!=file)throw std::runtime_error("Test prevents any ordinary dependency read");
#ifdef __linux__
        struct stat info{},parent{};
        if(!p.is_absolute()||p.lexically_normal()!=p||std::filesystem::canonical(p)!=p||
            ::lstat(p.c_str(),&info)!=0||!S_ISREG(info.st_mode)||info.st_uid!=::geteuid()||info.st_nlink!=1||
            (info.st_mode&(S_IWGRP|S_IWOTH))||info.st_size<=0||info.st_size>1024*1024||
            ::lstat(p.parent_path().c_str(),&parent)!=0||!S_ISDIR(parent.st_mode)||parent.st_uid!=::geteuid()||
            (parent.st_mode&(S_IWGRP|S_IWOTH)))throw std::runtime_error("Test requires canonical owner-local Project");
#else
        throw std::runtime_error("Source audit test Linux only");
#endif
    }
    void AfterRead(const std::filesystem::path& p,std::string_view bytes)override{
        BeforeRead(p);
        if(picosha2::hash256_hex_string(bytes.begin(),bytes.end())!=expected)throw std::runtime_error("Test Project pin mismatch");
        read=true;
    }
    void CheckPin(){
        BeforeRead(file);
        std::ifstream f(file,std::ios::binary);std::string raw;
        char block[8192];while(f.read(block,sizeof block)||f.gcount()){
            if(raw.size()+static_cast<std::size_t>(f.gcount())>1024*1024)throw std::runtime_error("Test Project budget");
            raw.append(block,static_cast<std::size_t>(f.gcount()));
        }
        if(f.bad()||!f.eof())throw std::runtime_error("Test Project read failure");
        AfterRead(file,raw);read=false;
    }
};
}
int main(int argc,char** argv)
{
    try{
        if(argc<6||argc%2)throw std::runtime_error("Project, exact SHA, expected audit outcome and complete independent dependency pairs required");
        std::map<std::string,std::string> expected;
        for(int i=4;i<argc;i+=2)if(!expected.emplace(argv[i],argv[i+1]).second)throw std::runtime_error("Duplicate test dependency");
        ProjectOnly gate(argv[1],argv[2]);gate.CheckPin();
        std::string error;
        auto audit=AuditNativeSceneFeatureMotionV1(argv[1],argv[2],expected,error);
        const std::string result=argv[3];
        const bool audit_only=result.starts_with("audit-only:");
        if(result!="pass"){
            const auto reason=audit_only?result.substr(11):result;
            if(audit||error.find(reason)==std::string::npos)throw std::runtime_error("Unexpected negative audit: "+error);
            const auto rejected=error;
            auto product=LoadNativeProject(argv[1],error);
            if(bool(product)!=audit_only)throw std::runtime_error("Unexpected product negative/independent pin-only distinction: "+error);
            std::cout<<nlohmann::json{{"product_refused",!product},{"audit_refused",true},{"reason",rejected}}.dump()<<'\n';
            return 0;
        }
        if(!audit||audit->runtime_ready||!error.empty()||audit->project_sha256!=argv[2]||audit->project_dependency_sha256!=expected)
            throw std::runtime_error("Unexpected source audit: "+error);
        auto product=LoadNativeProject(argv[1],error);
        if(!product||product->additional_actors.size()!=1)throw std::runtime_error("Ordinary product binding refused: "+error);
        const auto& actor=product->additional_actors.front().binding;
        if(!actor.character_scene_features||actor.character_scene_feature_sha256!=audit->binding_sha256||
            actor.character_scene_features->Dependencies()!=audit->dependency_sha256||actor.character_route_goal||
            actor.character_locomotion||actor.character_motion)throw std::runtime_error("Actual ordinary immutable feature owner mismatch");
        NativeSceneFeatureMotionPlayer play;
        if(!play.Initialize(actor.character_scene_features,actor.character,actor.character_scene_feature_sha256)||
            !play.Publish(.05F,[](auto){return true;}))throw std::runtime_error("Actual feature initial sample failed");
        const auto accepted=std::vector<CharacterMatrix>(play.PublishedPose().begin(),play.PublishedPose().end());
        const auto held=std::vector<double>(play.NextSeconds().begin(),play.NextSeconds().end());
        if(play.Publish(.05F,[](auto){return false;})||play.Publications()!=1||
            !std::ranges::equal(play.PublishedPose(),accepted)||!std::ranges::equal(play.NextSeconds(),held)||
            play.Publish(-1.F,[](auto){return true;})||
            !play.Publish(.05F,[](auto){return true;})||play.Publications()!=2||std::ranges::equal(play.PublishedPose(),accepted))
            throw std::runtime_error("Actual feature publication rejection/clock retention or resumed motion failed");
        nlohmann::json rows=nlohmann::json::array();
        for(const auto& row:audit->features)rows.push_back({{"group",row.group},{"motion_sha256",row.motion_sha256},{"rate",row.rate},{"initial_seconds",row.initial_seconds},{"duration_seconds",row.duration_seconds}});
        std::cout<<nlohmann::json{{"actor_id",audit->actor_id},{"project_sha256",audit->project_sha256},{"binding_sha256",audit->binding_sha256},{"dependency_sha256",audit->dependency_sha256},{"project_dependency_sha256",audit->project_dependency_sha256},
            {"features",rows},{"runtime_ready",false},{"product_ready",true},{"publication_retained",true}}.dump()<<'\n';
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
