#include "npr_stage_compare.h"
#include "npr_stage_output.h"
#include <array>
#include <iostream>
#include <chrono>
#include <fstream>
#include <string>

namespace
{
bool VerifyStageOutput()
{
    using namespace fate::npr;
    const auto suffix=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const auto base=fs::temp_directory_path()/("fate-npr-stage-output-"+suffix);
    if(!fs::create_directory(base))return false;
    struct Cleanup{fs::path root;~Cleanup(){std::error_code ec;fs::remove_all(root,ec);}} cleanup{base};
    const auto source=base/"source",away=base/"away";
    fs::create_directory(source);fs::create_directory(away);fs::create_directory(source/"nested");
    const auto project=source/"project.json";
    {std::ofstream f(project);f<<"{}";}
    if(StageReviewOutputPath(project,source/"new")||StageReviewOutputPath(project,source/"nested"/"new")||
        StageReviewOutputPath(project,source/"missing"/"new")||StageReviewOutputPath(project,away/"..")||
        StageReviewOutputPath({},away/"new")||StageReviewOutputPath(project,{}))return false;
    const auto accepted=StageReviewOutputPath(project,away/"new");
    if(!accepted||*accepted!=fs::canonical(away)/"new"||!fs::create_directory(*accepted))return false;
    std::error_code ec;
    fs::create_directory_symlink(source,base/"alias",ec);
    if(!ec)
    {
        if(StageReviewOutputPath(project,base/"alias"/"new"))return false;
        fs::create_symlink(project,away/"linked.project.json",ec);
        if(!ec && (StageReviewOutputPath(away/"linked.project.json",away/"other")||
            StageReviewOutputPath(away/"linked.project.json",source/"other")))return false;
    }
#ifndef _WIN32
    else return false; // The cloud Linux fixture must exercise the actual alias.
#endif
    const auto read=[](const fs::path& p){
        std::ifstream f(p,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{});
    };
    const auto final=*accepted/"npr-stage-review.json";
    if(!PublishStageJson(*accepted,"npr-stage-review.json","complete\n")||read(final)!="complete\n"||
        fs::exists(*accepted/"npr-stage-review.json.pending"))return false;
    if(PublishStageJson(*accepted,"npr-stage-review.json","overwrite")||read(final)!="complete\n")return false;
    {std::ofstream f(*accepted/"aborted.json.pending");f<<"private partial";}
    if(PublishStageJson(*accepted,"aborted.json","overwrite")||fs::exists(*accepted/"aborted.json")||
        read(*accepted/"aborted.json.pending")!="private partial")return false;
    if(PublishStageJson(*accepted,"../source/project.json","overwrite")||read(project)!="{}")return false;
    return true;
}
}

int main()
{
    using namespace fate::npr;
    const std::array<std::uint8_t,24> original{};
    auto altered=original;
    // Actual raw bottom-origin pixels (0,0 RGB) and (1,1 RGB+alpha),
    // plus separate alpha-only (2,0). PNG top-left bounds [0,0,1,1].
    altered[0]=12;altered[(3+1)*4+2]=220;altered[(3+1)*4+3]=1;altered[2*4+3]=3;
    const auto diff=CompareStagePixels(original,altered,3,2,true);
    if(!diff||diff->changed_rgb!=2||diff->changed_alpha!=2||diff->maximum_rgb_delta!=220||
        diff->rgb_bounds!=std::array<std::uint32_t,4>{0,0,1,1})return 1;
    auto candidate=original;candidate[4]=200;
    const auto top=CompareStagePixels(original,candidate,3,2,false);
    const auto bottom=CompareStagePixels(original,candidate,3,2,true);
    const auto same=CompareStagePixels(original,original,3,2,true);
    if(!top||!bottom||!same||top->rgb_bounds!=std::array<std::uint32_t,4>{1,0,1,0}||
        bottom->rgb_bounds!=std::array<std::uint32_t,4>{1,1,1,1}||same->rgb_bounds||
        same->changed_rgb||same->changed_alpha||same->maximum_rgb_delta)return 2;
    if(CompareStagePixels(original,candidate,2,2,true)||CompareStagePixels({}, {},0,2,false)||
        CompareStagePixels({}, {},0xffffffffU,0xffffffffU,false))return 3;
    if(StageReviewStatus(false,true,true,*same)!="inactive"||
        StageReviewStatus(true,true,true,*same)!="unobserved"||
        StageReviewStatus(true,true,true,*top)!="observed"||
        StageReviewStatus(true,true,true,*diff)!="failed"||
        StageReviewStatus(true,true,false,*diff)!="observed"||
        StageReviewStatus(true,false,false,*same)!="failed")return 4;
    std::array<std::uint8_t,16> samples{0,1,16,99,64,128,254,17,255,0,1,255,32,200,20,4};
    if(!EncodeLinearRgba8Srgb(samples)||
        samples!=std::array<std::uint8_t,16>{0,13,71,99,137,188,255,17,255,0,13,255,99,229,79,4})return 5;
    std::array<std::uint8_t,3> malformed{1,2,3};
    if(EncodeLinearRgba8Srgb(malformed)||malformed!=std::array<std::uint8_t,3>{1,2,3})return 6;
    if(!VerifyStageOutput())return 7;
    std::cout<<"Stage RGB/alpha, PNG transfer/bounds, output containment/alias and exclusive receipt publication passed.\n";
}
