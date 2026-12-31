#include "native_skinned_character.h"
#include "native_glb_motion.h"
#include "native_character_motion.h"
#include "native_art_pose_scale.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <numbers>
#include <stdexcept>
using V=std::array<float,3>;
using M=CharacterMatrix;
namespace {
constexpr M I{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
constexpr std::array<unsigned,7> roots{2,4,6,8,10,13,16};
constexpr std::array<unsigned,19> actual_to_logical{0,1,13,8,3,16,10,4,14,2,18,5,6,12,15,7,9,17,11};
constexpr unsigned actual(unsigned logical){for(unsigned i=0;i<actual_to_logical.size();++i)if(actual_to_logical[i]==logical)return i;return 99;}
constexpr std::array<unsigned,19> parents{99,99,1,2,1,4,1,6,1,8,1,10,11,1,13,13,1,16,16};
constexpr std::array<std::string_view,19> names{"TechnicalMesh","Chassis","GraspA","GraspA_End","GraspB","GraspB_End","GraspC","GraspC_End","GraspD","GraspD_End","TailPivot","TailLink","TailEnd","WingA","WingA_Ray1","WingA_Ray2","WingB","WingB_Ray1","WingB_Ray2"};
constexpr std::array<V,19> local{{{0,0,0},{0,0,0},{-.75F,.5F,0},{-.5F,0,.125F},{.75F,.5F,0},{.5F,0,.125F},
 {-.625F,-.5F,0},{-.5F,0,-.125F},{.625F,-.5F,0},{.5F,0,-.125F},{0,-.75F,-.25F},{0,-.375F,-.25F},{0,-.375F,-.25F},
 {-.875F,.75F,-.125F},{-.625F,.375F,0},{-.625F,.0625F,-.25F},{.875F,.75F,-.125F},{.625F,.375F,0},{.625F,.0625F,-.25F}}};
constexpr float eps=3e-4F;
void Need(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
V add(V a,V b){for(int i=0;i<3;++i)a[i]+=b[i];return a;}
V sub(V a,V b){for(int i=0;i<3;++i)a[i]-=b[i];return a;}
V mul(V a,float b){for(auto& v:a)v*=b;return a;}
V scale(V a,V b){for(int i=0;i<3;++i)a[i]*=b[i];return a;}
template<class A> bool close(const A& a,const A& b,float tol=eps){return std::ranges::equal(a,b,[&](float x,float y){return std::isfinite(x)&&std::isfinite(y)&&std::abs(x-y)<=tol;});}
V rot(V x,float t){return {std::cos(t)*x[0]-std::sin(t)*x[1],std::sin(t)*x[0]+std::cos(t)*x[1],x[2]};}
bool inside(unsigned n,unsigned root){while(n<parents.size()){if(n==root)return true;n=parents[n];}return false;}
V origin(const M& m){return {m[12],m[13],m[14]};}
std::string read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);Need(bool(f),"Open fixture");return {std::istreambuf_iterator<char>(f),{}};}
}
int main(int argc,char**argv)
{
 try{
  Need(argc==2,"fixture directory required");const auto d=std::filesystem::path(argv[1]);
  std::string error;const auto bytes=read(d/"nonhuman.glb");
  const auto a=LoadSkinnedCharacterBytes(bytes,error);if(!a)throw std::runtime_error(error);
  Need(a->node_names.size()==names.size()&&a->node_parents.size()==names.size()&&a->skins.size()==1&&a->skins[0].size()==18&&a->primitives.size()==1,"Actual arbitrary skeleton, mesh and palette counts");
  Need(a->expressions.empty()&&!a->authored_vrm0_springs,"Fixture has no expression/humanoid requirements");
  std::array<V,19> world{};
  for(unsigned n=0;n<names.size();++n){
   const unsigned id=actual(n);
   Need(a->node_names[id]==names[n]&&a->node_parents[id]==(parents[n]==99?std::nullopt:std::optional<std::uint32_t>{actual(parents[n])}),"Expected named graph topology after actual node-ID permutation");
   world[n]=parents[n]==99?local[n]:add(world[parents[n]],local[n]);
   Need(close(origin(a->bind_local[id]),local[n])&&close(origin(a->bind_world[id]),world[n]),"Expected actual rest geometry");
   if(n>0){
    const auto& j=a->skins[0][18-n];Need(j.node==id&&close(origin(j.inverse_bind),mul(world[n],-1)),"Intentionally reversed skin palette and permuted node/inverse-bind");
   }
  }
  // Production reconstructs children by ascending actual node ID. The
  // input fixture forces a nonidentity traversal; independent hardcoded
  // expected order (not from external fixture metadata).
  constexpr std::array<unsigned,19> expected_dfs{0,1,2,8,14,3,16,5,10,17,6,18,13,7,11,9,4,12,15};
  std::vector<unsigned> dfs;
  const auto walk=[&](auto&& self,unsigned id)->void{
   dfs.push_back(id);
   for(unsigned n=0;n<a->node_parents.size();++n)if(a->node_parents[n]==id)self(self,n);
  };
  for(unsigned n=0;n<a->node_parents.size();++n)if(!a->node_parents[n])walk(walk,n);
  Need(std::ranges::equal(dfs,expected_dfs)&&!std::ranges::is_sorted(dfs),"Actual fixture does not force expected nonidentity glTF/Ozz DFS indexing");
  const auto& p=a->primitives[0];const auto& v=a->vertex_streams.at(p.vertex_stream);
  Need(p.skin==0&&v.size()==54&&p.indices.size()==54&&p.morph_targets.size()==1&&p.morph_targets[0].name=="TailAccent","Generic primitive, owner and morph");
  for(unsigned i=0;i<v.size();++i){
   const unsigned owner=i/3+1,parent=parents[owner]==99?owner:parents[owner];
   const std::array<std::uint32_t,4> expected_slots{18-owner,18-parent,0,0};
   const std::array<float,4> expected_weights=i%3==1&&owner!=parent?std::array{.5F,.5F,0.F,0.F}:std::array{1.F,0.F,0.F,0.F};
   Need(v[i].joints==expected_slots&&v[i].weights==expected_weights&&a->skins[0].at(v[i].joints[0]).node==actual(owner)&&a->skins[0].at(v[i].joints[1]).node==actual(parent),"All four actual palette slots and full normalized weights");
   const auto q=SkinPosition(v[i],a->skins[0],a->bind_world);Need(q&&close(*q,v[i].position),"Bind/inverse-bind neutral identity");
  }
  std::vector<M> neutral;std::size_t samples=0,checks=0;
  const auto skin_oracle=[&](const SkinVertex& x,auto transform){
   V expected{};for(unsigned k=0;k<4;++k)if(x.weights[k]>0){
    const auto n=actual_to_logical.at(a->skins[0].at(x.joints[k]).node);expected=add(expected,mul(transform(n,x.position),x.weights[k]));
   }return expected;
  };
  for(std::size_t j=0;j<roots.size();++j){
   const unsigned root=roots[j];const auto clip=ReadSameRigGlbMotion(bytes,j,*a,error);
   Need(clip&&clip->tracks.size()==1&&clip->tracks.front().node==actual(root)&&clip->duration_seconds==1.F,"Actual same-rig GLB clip import");
   NativeCharacterMotion motion;Need(motion.Initialize(*a,*clip),"Actual Ozz nonhuman hierarchy initialize");
   for(float t:{0.F,.25F,.5F,.75F,1.F}){
    Need(motion.SampleLoop(t),"Actual Ozz sample");auto pose=motion.WorldPose();Need(pose.size()==names.size(),"All nodes survive Ozz map");
    if(neutral.empty())neutral.assign(pose.begin(),pose.end());
    const float theta=(t==.5F?1.F:(t==.25F||t==.75F?.5F:0.F))*std::numbers::pi_v<float>*.5F;
    auto xform=[&](unsigned n,V q){return inside(n,root)?add(world[root],rot(sub(q,world[root]),theta)):q;};
    for(unsigned n=0;n<pose.size();++n){
     const unsigned id=actual(n);
     auto expected=I;
     if(inside(n,root)){expected[0]=std::cos(theta);expected[1]=std::sin(theta);expected[4]=-std::sin(theta);expected[5]=std::cos(theta);}
     auto q=xform(n,world[n]);std::copy(q.begin(),q.end(),expected.begin()+12);
     Need(close(pose[id],expected),"Actual Ozz branch matrix != independent analytical oracle");
     if(!inside(n,root))Need(pose[id]==neutral[id],"Unrelated branch Ozz matrix not exact neutral");
    }
    unsigned moved=0;
    for(const auto& x:v){
     auto q=SkinPosition(x,a->skins[0],pose);Need(q&&close(*q,skin_oracle(x,xform)),"Actual weighted SkinPosition != independent oracle");++checks;
     if(!close(*q,x.position,1e-5F))++moved;
     bool related=false;for(unsigned k=0;k<4;++k)if(x.weights[k]>0&&inside(actual_to_logical.at(a->skins[0][x.joints[k]].node),root))related=true;
     if(!related)Need(close(*q,x.position,1e-5F),"Nonrelated vertex moved");
    }
    if(theta!=0)Need(moved>0,"Selected limb/tail/branched wing did not actually move");
    if(root==10&&t==.5F){
     constexpr unsigned idx=33; // TailEnd (node 12), first vertex.
     auto base=BlendCharacterVertex(*a,p,idx,std::array{0.F});auto morph=BlendCharacterVertex(*a,p,idx,std::array{.5F});
     Need(base&&morph&&base->position==v[idx].position&&close(morph->position,add(v[idx].position,{.0375F,.0125F,0}))&&morph->weights==v[idx].weights&&morph->joints==v[idx].joints,"Actual independent generic tail morph");
     auto q=SkinPosition(*morph,a->skins[0],pose);Need(q&&close(*q,skin_oracle(*morph,xform)),"Morph before nonhuman animated skin");
    }
    ++samples;
   }
  }
  // Separate generic display-scale branch with explicit protection, no runtime
  // physics ownership inference. The original Ozz neutral pose stays immutable.
  NativeArtPoseScale layer;
  ArtPoseScaleTrack tr{actual(13),{{0,{1,1,1}},{.5F,{1.25F,.75F,1}},{1,{1,1,1}}},ArtPoseScaleInterpolation::Hold,true};
  std::array<std::uint32_t,1> protect{actual(16)};
  Need(layer.Bind(a->node_parents,std::array{tr},protect),"Actual generic branched wing display scale bind");
  auto scaled=neutral;Need(layer.Apply(scaled,.5F,1.F,[&](auto q){return q[actual(16)]==neutral[actual(16)];})==ArtPoseScaleResult::Applied,"Actual generic wing branch scale apply");
  auto sf=[&](unsigned n,V q){return inside(n,13)?add(world[13],scale(sub(q,world[13]),{1.25F,.75F,1})):q;};
  for(unsigned n=0;n<scaled.size();++n){const unsigned id=actual(n);Need(close(origin(scaled[id]),sf(n,world[n])),"Scaled actual wing branch endpoint");if(!inside(n,13))Need(scaled[id]==neutral[id],"Scale modified unrelated/protected branch");}
  for(const auto& x:v){auto q=SkinPosition(x,a->skins[0],scaled);Need(q&&close(*q,skin_oracle(x,sf)),"Actual scaled skin oracle");}
  auto atomic=neutral;Need(layer.Apply(atomic,.5F,1.F,[](auto){return false;})==ArtPoseScaleResult::ConstraintRejected&&atomic==neutral,"Scale rejection atomic");
  const auto clip=ReadSameRigGlbMotion(bytes,0,*a,error);Need(bool(clip),"Expected positive clip");
  auto bad=*a;bad.node_parents[actual(1)]=actual(2);NativeCharacterMotion runtime;
  Need(!runtime.Initialize(bad,*clip),"Cyclic rig accepted");
  bad=*a;bad.bind_local.resize(1025,I);bad.node_parents.resize(1025);Need(!runtime.Initialize(bad,*clip),"Ozz total node limit not enforced");
  bad=*a;bad.node_names[actual(2)]=bad.node_names[actual(4)];Need(!ReadSameRigGlbMotion(bytes,0,bad,error),"Ambiguous/missing animated name accepted");
  Need(!LoadSkinnedCharacterBytes(read(d/"unsupported-eight-weight.glb"),error),"Unsupported additional influences accepted");
  auto other=tr;other.node=actual(14);Need(!layer.Bind(a->node_parents,std::array{tr,other},protect),"Overlapping art-scale branch accepted");
  std::cout<<"Technical nonhuman actual importer/Ozz/skin: nodes=19 joints=18 nonidentity_dfs=true all_four_influences=true four-arm+tail+two-branched-wings clips="<<roots.size()<<" samples="<<samples<<" weighted_vertex_oracle_checks="<<checks<<" generic_morph=pass generic_branch_scale=pass negatives=6 art=false\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
}
