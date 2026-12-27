#pragma once
#include <json.hpp>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <stdexcept>
namespace FateOriginalMotionGuard {
using Json=nlohmann::json;
inline const std::set<std::string>& Protected(){
 static const std::set<std::string> p{"Fate_Foot.L","Fate_Foot.R","Fate_Shin.L","Fate_Shin.R","Fate_Thigh.L","Fate_Thigh.R"};
 return p;
}
inline bool Upper(const std::string& name){
 static const std::set<std::string> u=[]{
  std::set<std::string> r{"Fate_Spine","Fate_Chest","Fate_Head"};
  for(const std::string side:{".L",".R"})
   for(const std::string bone:{"UpperArm","ForeArm","Thumb1","Index1","Index2","Middle1","Middle2","Ring1","Ring2","Little1","Little2"})
    r.insert("Fate_"+bone+side);
  return r;
 }();
 return u.contains(name);
}
inline bool Validate(const Json& baseline,const Json& candidate,std::string& error){
 try{
  auto check=[](const Json& clip){
   if(!clip.is_object()||clip.size()!=3||clip.at("version")!=1||!clip.at("duration_seconds").is_number()||
      !std::isfinite(clip.at("duration_seconds").get<double>())||clip.at("duration_seconds").get<double>()<=0||
      !clip.at("tracks").is_array())throw std::runtime_error("Invalid original motion clip.");
   std::map<std::string,Json> out;
   for(const auto& t:clip.at("tracks")){
    if(!t.is_object()||t.size()!=2||!t.at("rotation_xyzw").is_array())throw std::runtime_error("Only original rotation tracks may vary.");
    auto node=t.at("node").get<std::string>();
    if((!Protected().contains(node)&&!Upper(node))||!out.emplace(node,t.at("rotation_xyzw")).second)
      throw std::runtime_error("Unknown or duplicate original motion track: "+node);
    if(t.at("rotation_xyzw").size()<2||t.at("rotation_xyzw").size()>2401)throw std::runtime_error("Invalid key count.");
    double prev=-1;
    for(const auto& row:t.at("rotation_xyzw")){
     if(!row.is_array()||row.size()!=5)throw std::runtime_error("Invalid rotation key.");
     for(const auto& v:row)if(!v.is_number()||!std::isfinite(v.get<double>()))throw std::runtime_error("Nonfinite rotation key.");
     const double time=row[0].get<double>();
     if(time<0||time<=prev||time>clip.at("duration_seconds").get<double>())throw std::runtime_error("Invalid motion time.");
     prev=time;
     double norm=0;for(int i=1;i<5;++i)norm+=row[i].get<double>()*row[i].get<double>();
     if(std::abs(norm-1)>0.0002)throw std::runtime_error("Nonunit rotation key.");
    }
   }
   return out;
  };
  const auto a=check(baseline),b=check(candidate);
  if(baseline.at("duration_seconds")!=candidate.at("duration_seconds"))throw std::runtime_error("Original motion duration changed.");
  for(const auto& n:Protected())if(!a.contains(n)||!b.contains(n)||a.at(n)!=b.at(n))
    throw std::runtime_error("Protected sole/leg rotation changed: "+n);
  const auto& clock=a.at("Fate_Foot.L");
  for(const auto& [n,track]:b){
   if(track.size()!=clock.size())throw std::runtime_error("Original phase/key count changed: "+n);
   for(size_t i=0;i<track.size();++i)if(track[i][0]!=clock[i][0])
      throw std::runtime_error("Original pose key clock changed: "+n);
  }
  for(const auto& [n,track]:a)if(!b.contains(n))throw std::runtime_error("Baseline motion track omitted: "+n);
  if(a==b)throw std::runtime_error("No distinct authored motion.");
  return true;
 }catch(const std::exception& ex){error=ex.what();return false;}
}
}
