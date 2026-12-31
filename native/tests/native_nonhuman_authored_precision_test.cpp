#include "native_skinned_character.h"
#include "native_glb_motion.h"
#include "native_character_motion.h"
#include "native_art_pose_scale.h"
#include <algorithm>
#include <chrono>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <iomanip>
#include <sstream>
#include <numbers>
#include <limits>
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
float max_delta(V a,V b){return std::max({std::abs(a[0]-b[0]),std::abs(a[1]-b[1]),std::abs(a[2]-b[2])});}
void NeedVertex(bool ok,const char* what,unsigned root,float t,std::size_t i,V measured,V expected){
 if(ok)return;
 std::ostringstream msg;msg<<std::setprecision(9)<<what<<" branch="<<names[root]<<" sample="<<t<<" vertex="<<i
  <<" max_component_delta_m="<<max_delta(measured,expected)
  <<" actual=("<<measured[0]<<","<<measured[1]<<","<<measured[2]<<") expected=("<<expected[0]<<","<<expected[1]<<","<<expected[2]<<")";
 throw std::runtime_error(msg.str());
}
// Reporting only: this does not produce the expected pose used by any
// assertion. Recompute the ideal source quaternion nlerp in double from
// the actual independently validated GLB key rows, for failure diagnosis.
void NeedMatrix(bool ok,const char* what,const CharacterMotionClip& clip,unsigned root,float t,unsigned logical,unsigned id,const M& measured,const M& expected,float theta){
 if(ok)return;
 std::size_t worst=0;float maximum=0.F;
 for(std::size_t k=0;k<measured.size();++k){
  const float delta=(std::isfinite(measured[k])&&std::isfinite(expected[k]))?std::abs(measured[k]-expected[k]):std::numeric_limits<float>::infinity();
  if(delta>maximum){maximum=delta;worst=k;}
 }
 const double wrapped=std::fmod(static_cast<double>(t),static_cast<double>(clip.duration_seconds));
 const auto& keys=clip.tracks.front().keys;
 auto high=std::upper_bound(keys.begin(),keys.end(),wrapped,[](double x,const CharacterRotationKey& k){return x<k.time_seconds;});
 if(high==keys.begin())++high;
 if(high==keys.end())--high;
 const auto& a=*(high-1);const auto& b=*high;
 const double denominator=static_cast<double>(b.time_seconds)-a.time_seconds;
 const double numerator=wrapped-a.time_seconds;
 const double ratio=numerator/denominator;
 double dot=0.;for(std::size_t k=0;k<4;++k)dot+=static_cast<double>(a.local_rotation_xyzw[k])*b.local_rotation_xyzw[k];
 std::array<double,4> q{};double len=0.;
 for(std::size_t k=0;k<4;++k){
  q[k]=(1.-ratio)*a.local_rotation_xyzw[k]+ratio*(dot<0.?-b.local_rotation_xyzw[k]:b.local_rotation_xyzw[k]);len+=q[k]*q[k];
 }
 for(double& x:q)x/=std::sqrt(len);
 const auto ideal_z=std::atan2(2.*(q[3]*q[2]+q[0]*q[1]),1.-2.*(q[1]*q[1]+q[2]*q[2]));
 std::ostringstream msg;msg<<std::setprecision(12)<<what
  <<" branch="<<names[root]<<" branch_logical_id="<<root<<" branch_glb_node_id="<<actual(root)
  <<" sample_seconds="<<t<<" wrapped_seconds="<<wrapped<<" logical_node="<<logical<<" glb_node="<<id<<" node_name="<<names[logical]
  <<" maximum_component_delta="<<maximum<<" matrix_component_index="<<worst<<" column="<<worst/4<<" row="<<worst%4
  <<" actual_component="<<measured[worst]<<" expected_component="<<expected[worst]<<" unchanged_analytical_epsilon="<<eps
  <<" theoretical_theta_rad="<<theta<<" observed_matrix_z_angle_rad="<<std::atan2(measured[1],measured[0])
  <<" expected_matrix_z_angle_rad="<<std::atan2(expected[1],expected[0])
  <<" actual_GLTF_key_interval=["<<a.time_seconds<<","<<b.time_seconds<<"]"
  <<" ideal_lerp_fraction="<<numerator<<"/"<<denominator<<" ideal_nlerp_z_angle_rad="<<ideal_z<<" ideal_nlerp_xyzw=("<<q[0]<<","<<q[1]<<","<<q[2]<<","<<q[3]<<")";
 msg<<" actual_matrix_column_major=[";for(auto x:measured)msg<<x<<",";
 msg<<"] expected_matrix_column_major=[";for(auto x:expected)msg<<x<<",";
 msg<<"]";
 throw std::runtime_error(msg.str());
}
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
  float raw_bind_max_error=0.F;unsigned max_nonzero_slots=0;
  for(unsigned i=0;i<v.size();++i){
   const unsigned owner=i/3+1,parent=parents[owner]==99?owner:parents[owner];
   const std::array<std::uint32_t,4> expected_slots{18-owner,18-parent,0,0};
   const std::array<float,4> expected_weights=i%3==1&&owner!=parent?std::array{.5F,.5F,0.F,0.F}:std::array{1.F,0.F,0.F,0.F};
   Need(v[i].joints==expected_slots&&v[i].weights==expected_weights&&a->skins[0].at(v[i].joints[0]).node==actual(owner)&&a->skins[0].at(v[i].joints[1]).node==actual(parent),"All four actual palette slots and full normalized weights");
   max_nonzero_slots=std::max(max_nonzero_slots,static_cast<unsigned>(std::ranges::count_if(v[i].weights,[](float w){return w>0.F;})));
   const auto q=SkinPosition(v[i],a->skins[0],a->bind_world);Need(q&&close(*q,v[i].position),"Bind/inverse-bind neutral identity");
   raw_bind_max_error=std::max(raw_bind_max_error,max_delta(*q,v[i].position));
  }
  Need(max_nonzero_slots==2,"Fixture must exercise mixed weights but no more than two nonzero per vertex");
  std::vector<M> neutral;std::vector<V> neutral_skin;std::size_t samples=0,checks=0,exact_unrelated_checks=0,neutral_max_index=0;
  float ozz_neutral_raw_max_error=0.F,old_unrelated_raw_max_error=0.F;
  bool old_guard_exceeded=false;unsigned old_first_root=0;float old_first_t=0.F,old_first_delta=0.F;std::size_t old_first_vertex=0;
  const auto skin_oracle=[&](const SkinVertex& x,auto transform){
   V expected{};for(unsigned k=0;k<4;++k)if(x.weights[k]>0){
    const auto n=actual_to_logical.at(a->skins[0].at(x.joints[k]).node);expected=add(expected,mul(transform(n,x.position),x.weights[k]));
   }return expected;
  };
  for(std::size_t j=0;j<roots.size();++j){
   const unsigned root=roots[j];const auto clip=ReadSameRigGlbMotion(bytes,j,*a,error);
   Need(clip&&clip->tracks.size()==1&&clip->tracks.front().node==actual(root)&&clip->duration_seconds==1.F,"Actual same-rig GLB clip import");
   NativeCharacterMotion motion;Need(motion.Initialize(*a,*clip,NativeClipSamplingMode::AuthoredPrecision),"Actual explicit authored-precision Ozz nonhuman hierarchy initialize");
   for(float t:{0.F,.125F,.25F,.4999F,.5F,.5001F,.625F,.75F,.875F,1.F}){
    Need(motion.SampleLoop(t),"Actual Ozz sample");auto pose=motion.WorldPose();Need(pose.size()==names.size(),"All nodes survive Ozz map");
    if(neutral.empty()){
     neutral.assign(pose.begin(),pose.end());neutral_skin.reserve(v.size());
     for(std::size_t i=0;i<v.size();++i){
      const auto q=SkinPosition(v[i],a->skins[0],neutral);Need(bool(q),"Actual Ozz neutral skin unavailable");
      // Independent mathematical rest check retains the original oracle epsilon.
      NeedVertex(close(*q,v[i].position),"Actual Ozz neutral vs analytical raw rest",root,t,i,*q,v[i].position);
      neutral_skin.push_back(*q);const float delta=max_delta(*q,v[i].position);
      if(delta>ozz_neutral_raw_max_error){ozz_neutral_raw_max_error=delta;neutral_max_index=i;}
     }
    }
    // Independent authored 0->90->0 z-rotation keys. Exact shortest
    // normalized linear interpolation; no compressed/Ozz values in oracle.
    const double phase=std::fmod(double(t),1.);
    const double blend=phase<=.5?phase*2.:(1.-phase)*2.;
    const double h=double(static_cast<float>(std::sqrt(.5)));
    const float theta=float(2.*std::atan2(blend*h,1.-blend+blend*h));
    auto xform=[&](unsigned n,V q){return inside(n,root)?add(world[root],rot(sub(q,world[root]),theta)):q;};
    for(unsigned n=0;n<pose.size();++n){
     const unsigned id=actual(n);
     auto expected=I;
     if(inside(n,root)){expected[0]=std::cos(theta);expected[1]=std::sin(theta);expected[4]=-std::sin(theta);expected[5]=std::cos(theta);}
     auto q=xform(n,world[n]);std::copy(q.begin(),q.end(),expected.begin()+12);
     NeedMatrix(close(pose[id],expected),"Actual Ozz branch matrix != independent analytical oracle",*clip,root,t,n,id,pose[id],expected,theta);
     if(!inside(n,root))NeedMatrix(pose[id]==neutral[id],"Unrelated branch Ozz matrix not exact neutral",*clip,root,t,n,id,pose[id],neutral[id],theta);
    }
    unsigned moved=0;
    for(std::size_t i=0;i<v.size();++i){
     const auto& x=v[i];const auto expected=skin_oracle(x,xform);
     auto q=SkinPosition(x,a->skins[0],pose);Need(bool(q),"Actual weighted SkinPosition unavailable");
     NeedVertex(close(*q,expected),"Actual weighted SkinPosition != independent oracle",root,t,i,*q,expected);++checks;
     bool related=false;for(unsigned k=0;k<4;++k)if(x.weights[k]>0&&inside(actual_to_logical.at(a->skins[0][x.joints[k]].node),root))related=true;
     if(related){
      if(!close(*q,neutral_skin[i],1e-5F))++moved;
     }else{
      // The old test conflated raw bind identity with Ozz's compressed
      // animation-neutral pose (already analytically bounded above).
      // Preserve its actual observed raw error in diagnostics; assert the
      // stronger isolation invariant, EXACT same actual neutral skin value.
      const float raw=max_delta(*q,x.position);
      old_unrelated_raw_max_error=std::max(old_unrelated_raw_max_error,raw);
      if(!close(*q,x.position,1e-5F)&&!old_guard_exceeded){
       old_guard_exceeded=true;old_first_root=root;old_first_t=t;old_first_vertex=i;old_first_delta=raw;
       std::cout<<std::setprecision(9)<<"Observed historical raw-guard condition: branch="<<names[root]<<" sample="<<t
        <<" vertex="<<i<<" raw_bind_max_component_delta_m="<<raw
        <<" actual_neutral_max_component_delta_m="<<max_delta(*q,neutral_skin[i])<<std::endl;
      }
      NeedVertex(*q==neutral_skin[i],"Unrelated vertex differs from actual Ozz neutral",root,t,i,*q,neutral_skin[i]);++exact_unrelated_checks;
     }
    }
    if(theta!=0)Need(moved>0,"Selected limb/tail/branched wing did not actually move relative to actual Ozz neutral");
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
  Need(samples==70&&!old_guard_exceeded,"Authored precision retains original raw unrelated 1e-5 guard in addition to exact isolation");
  // Explicit invalid mode or source rejection must not replace valid backend
  // or alter its last complete pose; invalid sample/locomotion likewise.
  NativeCharacterMotion precise;
  Need(precise.Initialize(*a,*clip,NativeClipSamplingMode::AuthoredPrecision)&&precise.SampleLoop(.375F),"explicit precision positive");
  const std::vector<M> accepted(precise.WorldPose().begin(),precise.WorldPose().end());
  const auto unchanged=[&]{return std::ranges::equal(accepted,precise.WorldPose());};
  Need(!precise.Initialize(*a,*clip,static_cast<NativeClipSamplingMode>(99))&&unchanged(),"unknown mode rejected without replacing backend");
  auto badclip=*clip;badclip.tracks[0].keys[1].time_seconds=std::numeric_limits<float>::quiet_NaN();
  Need(!precise.Initialize(*a,badclip,NativeClipSamplingMode::AuthoredPrecision)&&unchanged(),"invalid source key rejected atomically");
  badclip=*clip;badclip.tracks[0].keys.resize(241,badclip.tracks[0].keys.back());
  Need(!precise.Initialize(*a,badclip,NativeClipSamplingMode::AuthoredPrecision)&&unchanged(),"oversized raw source track rejected atomically");
  badclip=*clip;badclip.duration_seconds=121.F;
  Need(!precise.Initialize(*a,badclip,NativeClipSamplingMode::AuthoredPrecision)&&unchanged(),"oversized raw duration rejected atomically");
  badclip=*clip;badclip.tracks.push_back(badclip.tracks[0]);
  Need(!precise.Initialize(*a,badclip,NativeClipSamplingMode::AuthoredPrecision)&&unchanged(),"duplicate raw track rejected atomically");
  badclip=*clip;badclip.tracks[0].keys[0].local_rotation_xyzw={0,0,0,0};
  Need(!precise.Initialize(*a,badclip,NativeClipSamplingMode::AuthoredPrecision)&&unchanged(),"invalid raw quaternion rejected atomically");
  Need(!precise.SampleLoop(std::numeric_limits<float>::infinity())&&!precise.SampleLoop(-.01F)&&unchanged(),"invalid precision clock leaves prior output");
  // Ozz ToAffine orthogonalizes finite shear and ignores projective row
  // components. Explicit precision may not silently change the source rest.
  auto malformed=*a;
  malformed.bind_local[actual(2)][4]=.1F;
  Need(!precise.Initialize(malformed,*clip,NativeClipSamplingMode::AuthoredPrecision)&&unchanged(),"nonrepresentable shear rejected atomically");
  malformed=*a;malformed.bind_local[actual(2)][3]=.001F;
  Need(!precise.Initialize(malformed,*clip,NativeClipSamplingMode::AuthoredPrecision)&&unchanged(),"projective homogeneous row rejected atomically");
  malformed=*a;malformed.bind_local[actual(2)][0]=0.F;
  Need(!precise.Initialize(malformed,*clip,NativeClipSamplingMode::AuthoredPrecision)&&unchanged(),"degenerate axis rejected atomically");
  malformed=*a;malformed.bind_local[actual(2)][12]=10001.F;
  Need(!precise.Initialize(malformed,*clip,NativeClipSamplingMode::AuthoredPrecision)&&unchanged(),"unbounded authored local component rejected atomically");
  // Independent valid in-memory rig: nonidentity rest orientations and
  // nonuniform scales, preserving parent composition and child's bind T/S
  // while an absolute authored rotation track changes only the child.
  const auto trs=[](V translation,float angle,V scale){
    M m=I;const float c=std::cos(angle),s=std::sin(angle);
    m[0]=c*scale[0];m[1]=s*scale[0];m[4]=-s*scale[1];m[5]=c*scale[1];m[10]=scale[2];
    std::copy(translation.begin(),translation.end(),m.begin()+12);return m;
  };
  const auto multiply=[](const M& left,const M& right){
    M result{};for(unsigned c=0;c<4;++c)for(unsigned row=0;row<4;++row)
      for(unsigned k=0;k<4;++k)result[c*4+row]+=left[k*4+row]*right[c*4+k];
    return result;
  };
  SkinnedCharacter proper;
  proper.node_names={"Base","Tip"};proper.node_parents={std::nullopt,0U};
  const V base_t{.25F,-.125F,.5F},base_s{.75F,1.25F,1.5F},tip_t{.375F,.25F,-.125F},tip_s{1.125F,.875F,1.25F};
  const float base_angle=std::numbers::pi_v<float>/6.F,tip_angle=-std::numbers::pi_v<float>/9.F;
  proper.bind_local={trs(base_t,base_angle,base_s),trs(tip_t,tip_angle,tip_s)};
  proper.bind_world={proper.bind_local[0],multiply(proper.bind_local[0],proper.bind_local[1])};
  const float sq=static_cast<float>(std::sqrt(.5));
  CharacterMotionClip proper_clip{1.F,{{1,{{0.F,{0,0,0,1}},{.5F,{0,0,sq,sq}},{1.F,{0,0,0,1}}}}}};
  NativeCharacterMotion trs_probe;
  Need(trs_probe.Initialize(proper,proper_clip,NativeClipSamplingMode::AuthoredPrecision),"actual nonidentity proper TRS accepted");
  for(float t:{0.F,.25F,.5F,.75F,1.F}){
    const float angle=(t==.5F?1.F:(t==.25F||t==.75F?.5F:0.F))*std::numbers::pi_v<float>*.5F;
    Need(trs_probe.SampleLoop(t)&&close(trs_probe.WorldPose()[0],proper.bind_local[0],4e-6F)&&
      close(trs_probe.WorldPose()[1],multiply(proper.bind_local[0],trs(tip_t,angle,tip_s)),4e-6F),
      "actual parent rest TRS and child authored rotation + source bind T/S matrix");
  }
  Need(!precise.AdvanceLocomotion(.016F,2.F,true)&&unchanged(),"precise standalone does not enable locomotion");
  Need(precise.SampleLoop(.375F)&&unchanged(),"failed reinitialization retains actual usable precise backend");
  // Nonmonotonic time, first/last key clamping and shortest antipodal
  // interpolation: exact same authored orientation, no fake end pose.
  NativeCharacterMotion antipodal;auto sign_clip=*clip;
  for(auto& q:sign_clip.tracks[0].keys[1].local_rotation_xyzw)q=-q;
  Need(antipodal.Initialize(*a,sign_clip,NativeClipSamplingMode::AuthoredPrecision),"valid antipodal source");
  for(float t:{.999F,.001F,.375F,.9F,.5F,0.F,1.F})
    Need(precise.SampleLoop(t)&&antipodal.SampleLoop(t)&&std::ranges::equal(precise.WorldPose(),antipodal.WorldPose(),[](const M& x,const M& y){return close(x,y,1e-6F);}),"precise shortest sign and arbitrary seek");
  auto clamped=*clip;clamped.tracks[0].keys[0].time_seconds=.1F;clamped.tracks[0].keys.back().time_seconds=.9F;
  NativeCharacterMotion clamp_probe;Need(clamp_probe.Initialize(*a,clamped,NativeClipSamplingMode::AuthoredPrecision),"valid non-endpoint source key clock");
  Need(clamp_probe.SampleLoop(0.F),"before first authored key");const std::vector<M> first(clamp_probe.WorldPose().begin(),clamp_probe.WorldPose().end());
  Need(clamp_probe.SampleLoop(.099F)&&std::ranges::equal(first,clamp_probe.WorldPose())&&clamp_probe.SampleLoop(.95F)&&std::ranges::equal(first,clamp_probe.WorldPose()),"hold exact first/last authored values outside track interval");
  // Old default and explicit compressed mode remain exactly interchangeable.
  NativeCharacterMotion legacy,explicit_compressed;
  Need(legacy.Initialize(*a,*clip)&&explicit_compressed.Initialize(*a,*clip,NativeClipSamplingMode::Compressed),"legacy compressed modes");
  for(float t:{0.F,.25F,.5F,.75F,1.F})Need(legacy.SampleLoop(t)&&explicit_compressed.SampleLoop(t)&&std::ranges::equal(legacy.WorldPose(),explicit_compressed.WorldPose()),"default legacy compressed exact parity");
  // Bounded actual microbenchmark, not hardware throughput qualification.
  // Timing goes to stderr so independent cold stdout remains deterministic.
  constexpr unsigned iterations=2048;
  const auto benchmark=[&](NativeCharacterMotion& sampler){
    const auto start=std::chrono::steady_clock::now();
    for(unsigned i=0;i<iterations;++i)Need(sampler.SampleLoop(float(i%1001)*.001F),"benchmark actual sample");
    return std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/iterations;
  };
  const auto legacy_us=benchmark(legacy),precise_us=benchmark(precise);
  std::cerr<<"Standalone microbenchmark: nodes=19 samples="<<iterations<<" legacy_us_per_sample="<<legacy_us
    <<" precise_us_per_sample="<<precise_us<<" (diagnostic host timing, not shipping FPS)\n";

  auto bad=*a;bad.node_parents[actual(1)]=actual(2);NativeCharacterMotion runtime;
  Need(!runtime.Initialize(bad,*clip,NativeClipSamplingMode::AuthoredPrecision),"Cyclic rig accepted");
  bad=*a;bad.bind_local.resize(1025,I);bad.node_parents.resize(1025);Need(!runtime.Initialize(bad,*clip,NativeClipSamplingMode::AuthoredPrecision),"Ozz total node limit not enforced");
  bad=*a;bad.node_names[actual(2)]=bad.node_names[actual(4)];Need(!ReadSameRigGlbMotion(bytes,0,bad,error),"Ambiguous/missing animated name accepted");
  Need(!LoadSkinnedCharacterBytes(read(d/"unsupported-eight-weight.glb"),error),"Unsupported additional influences accepted");
  auto other=tr;other.node=actual(14);Need(!layer.Bind(a->node_parents,std::array{tr,other},protect),"Overlapping art-scale branch accepted");
  std::cout<<"Technical nonhuman actual authored-precision API/Ozz/skin: nodes=19 joints=18 nonidentity_dfs=true all_four_slots_checked=true max_nonzero_slots=2 four-arm+tail+two-branched-wings clips="<<roots.size()<<" samples="<<samples<<" weighted_vertex_oracle_checks="<<checks<<" generic_morph=pass generic_branch_scale=pass legacy_negatives=6 precision_mode_rollback=pass strict_affine_rejection=pass proper_nonidentity_trs=pass shortest_seek=pass bounded_clock=pass legacy_compressed_parity=pass art=false\n";
  std::cout<<std::setprecision(9)<<"Actual neutral/rest diagnostics: raw_bind_max_component_error_m="<<raw_bind_max_error
   <<" ozz_neutral_raw_max_component_error_m="<<ozz_neutral_raw_max_error<<" neutral_max_vertex="<<neutral_max_index
   <<" old_unrelated_raw_max_component_error_m="<<old_unrelated_raw_max_error<<" old_raw_1e-5_guard_exceeded="<<std::boolalpha<<old_guard_exceeded
   <<" exact_unrelated_vertex_checks="<<exact_unrelated_checks;
  if(old_guard_exceeded)std::cout<<" old_first_branch="<<names[old_first_root]<<" old_first_sample="<<old_first_t
   <<" old_first_vertex="<<old_first_vertex<<" old_first_max_component_delta_m="<<old_first_delta;
  std::cout<<'\n';
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
}
