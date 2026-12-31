// Read-only comparison with actual committed Blender scale and rotation witnesses.
#include "native_art_pose_scale.h"
#include "native_motion_json.h"
#include <picosha2.h>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <stdexcept>

namespace {
using J=nlohmann::json;
using V=std::array<float,3>;
using M=CharacterMatrix;
using Pose=std::vector<M>;
namespace fs=std::filesystem;
constexpr float eps=3e-4F; // unchanged standalone authored precision gate
constexpr float scale_eps=3e-6F; // component math, on the actual input pose
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::string Read(const fs::path& p,std::string_view digest){
 Need(fs::is_regular_file(p)&&fs::file_size(p)<1024*1024,"bounded committed input");
 std::ifstream f(p,std::ios::binary);Need(bool(f),"open committed input");
 std::string bytes{std::istreambuf_iterator<char>(f),{}};Need(!f.bad(),"input read");
 Need(picosha2::hash256_hex_string(bytes.begin(),bytes.end())==digest,"exact source SHA");
 return bytes;
}
unsigned Node(const SkinnedCharacter& a,const std::string& name){
 const auto i=std::ranges::find(a.node_names,name);
 Need(i!=a.node_names.end()&&std::find(i+1,a.node_names.end(),name)==a.node_names.end(),"unique real GLB joint name");
 return static_cast<unsigned>(i-a.node_names.begin());
}
M Matrix(const J& rows){
 Need(rows.is_array()&&rows.size()==4,"4 matrix rows");
 M m{};for(unsigned r=0;r<4;++r){
  Need(rows.at(r).is_array()&&rows.at(r).size()==4,"4 matrix columns");
  for(unsigned c=0;c<4;++c)m[c*4+r]=rows.at(r).at(c).get<float>();
 }
 return m;
}
template<class A> void Compare(const A& a,const A& b,float threshold,float& maximum,const char* why){
 for(unsigned i=0;i<a.size();++i){
  Need(std::isfinite(a[i])&&std::isfinite(b[i]),"finite actual/reference");
  const auto d=std::abs(a[i]-b[i]);maximum=std::max(maximum,d);
  if(d>threshold){std::cerr<<why<<" component="<<i<<" observed="<<a[i]<<" expected="<<b[i]<<" delta="<<d<<'\n';throw std::runtime_error(why);}
 }
}
using D=std::array<double,16>;
D Mul(const D& a,const D& b){
 D c{};for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j)
  for(unsigned k=0;k<4;++k)c[i*4+j]+=a[k*4+j]*b[i*4+k];
 return c;
}
// Independent double Gauss-Jordan inverse; no calls to component math.
D Inverse(const D& m){
 std::array<std::array<double,8>,4> a{};
 for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c){a[r][c]=m[c*4+r];a[r][c+4]=(r==c);}
 for(unsigned c=0;c<4;++c){
  unsigned k=c;for(unsigned r=c+1;r<4;++r)if(std::abs(a[r][c])>std::abs(a[k][c]))k=r;
  Need(std::abs(a[k][c])>1e-10,"independent invertible branch root");
  std::swap(a[k],a[c]);const double d=a[c][c];for(double& x:a[c])x/=d;
  for(unsigned r=0;r<4;++r)if(r!=c){const double factor=a[r][c];for(unsigned j=0;j<8;++j)a[r][j]-=factor*a[c][j];}
 }
 D out{};for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)out[c*4+r]=a[r][c+4];return out;
}
D Double(const M& m){D d{};std::copy(m.begin(),m.end(),d.begin());return d;}
M Float(const D& m){M d{};std::copy(m.begin(),m.end(),d.begin());return d;}
bool Inside(const SkinnedCharacter& a,unsigned node,unsigned root){
 for(auto n=std::optional<std::uint32_t>{node};n;n=a.node_parents.at(*n))if(*n==root)return true;
 return false;
}
std::vector<V> Skin(const SkinnedCharacter& a,const SkinnedPrimitive& p,const Pose& pose){
 std::vector<V> out;for(const auto& v:a.vertex_streams.at(p.vertex_stream)){
  const auto x=SkinPosition(v,a.skins.at(p.skin),pose);Need(x.has_value(),"actual indexed native skin");out.push_back(*x);
 }return out;
}
}
int main(int argc,char** argv){
 try{
  Need(argc==2,"character authoring source directory required");const fs::path base=argv[1];
  const auto glb=Read(base/"generic-rig-handoff-import-proof/actual3/actual-technical-neutral.glb","f503a599050f25f01a827ff226faf3c156471b4c5af94fd2ba3f171d931799f8");
  const auto motion=Read(base/"generic-control-bake-proof/actual1/wing-a/bake/unsigned/motion.json","c1d0b98ff48d9c98ec5f16aa01608b59984b36a09fa08643677d1841c62249f3");
  const auto receipt=Read(base/"generic-display-scale-proof/actual1/receipt.json","6b61c630428f82f53f0f10dc0087b8f56a29fc1030a57b8d5820841875a8d31e");
  const auto r=J::parse(receipt);std::string error;
  const auto a=LoadSkinnedCharacterBytes(glb,error);if(!a)throw std::runtime_error(error);
  Need(a->node_names.size()==20&&a->skins.size()==1&&a->skins[0].size()==18&&a->primitives.size()==1,"real Blender-exported node and palette counts");
  const auto& p=a->primitives[0];Need(p.skin==0,"original skin");
  const auto& v=a->vertex_streams.at(p.vertex_stream);Need(v.size()==54&&p.indices.size()==54,"complete original indexed skin");
  std::vector<bool> covered(v.size());for(auto i:p.indices){Need(i<v.size(),"index range");covered[i]=true;}
  Need(std::ranges::all_of(covered,[](bool b){return b;}),"all 54 indexed vertices");
  const auto root=Node(*a,"WingA");const auto& track=r.at("component_track_draft");
  Need(track.at("node").get<std::string>()=="WingA"&&track.at("interpolation").get<std::string>()=="linear","exact source scale branch/clock");
  ArtPoseScaleTrack t{root,{},ArtPoseScaleInterpolation::Linear,true};
  for(const auto& k:track.at("keys")){Need(k.size()==4,"phase XYZ");t.keys.push_back({k.at(0).get<float>(),{k.at(1).get<float>(),k.at(2).get<float>(),k.at(3).get<float>()}});}
  Need(t.keys.size()==5,"five source scale keys");
  std::vector<std::uint32_t> protect;for(const auto& n:r.at("protected"))protect.push_back(Node(*a,n.get<std::string>()));
  Need(protect.size()==15&&r.at("branch").size()==3,"exact protected branch sizes");
  unsigned branch=0;for(unsigned i=0;i<a->node_names.size();++i)if(Inside(*a,i,root))++branch;
  Need(branch==3&&Inside(*a,Node(*a,"WingA_Ray1"),root)&&Inside(*a,Node(*a,"WingA_Ray2"),root),"actual WingA and two descendants");
  std::vector<bool> related(v.size());
  for(unsigned i=0;i<v.size();++i)for(unsigned k=0;k<4;++k){
   const auto j=v[i].joints[k];Need(j<a->skins[0].size(),"all four actual skin slots");
   if(v[i].weights[k]>0&&Inside(*a,a->skins[0][j].node,root))related[i]=true;
  }
  Need(std::ranges::count(related,true)==9,"nine affected, forty-five unrelated vertices");
  NativeArtPoseScale layer;Need(layer.Bind(a->node_parents,std::array{t},protect),"actual branch binding");
  NativeCharacterMotion sampler;const auto clip=DecodeNativeMotionV1(J::parse(motion),*a);
  Need(clip.duration_seconds==1&&clip.tracks.size()==3&&sampler.Initialize(*a,clip,NativeClipSamplingMode::AuthoredPrecision),"actual source-preserving rotation sampler");
  float base_matrix=0,scaled_matrix=0,base_skin=0,scaled_skin=0,oracle=0,mapping_error=0,skin_oracle=0;
  // Independent one-to-one source vertex correspondence on the actual reviewed
  // neutral skin positions (unique within 1e-5m); don't assume GLB ordering.
  const auto& samples=r.at("samples");Need(samples.size()==9,"all actual Blender samples");
  const auto& source_neutral=samples.at(0).at("unscaled_skin_rows");Need(source_neutral.size()==54,"source skin count");
  std::vector<unsigned> remap(v.size());std::vector<bool> matched(v.size());
  for(unsigned i=0;i<v.size();++i){
   unsigned count=0;
   for(unsigned j=0;j<v.size();++j){const auto x=source_neutral.at(j).get<V>();bool near=true;
    for(unsigned k=0;k<3;++k)near&=std::abs(v[i].position[k]-x[k])<=1e-5F;
    if(near){++count;remap[i]=j;}
   }
   Need(count==1&&!matched[remap[i]],"unique neutral source/export correspondence");matched[remap[i]]=true;
   Compare(v[i].position,source_neutral.at(remap[i]).get<V>(),1e-5F,mapping_error,"neutral correspondence");
  }
  Pose first;std::vector<V> first_skin;unsigned changed=0,guards=0;bool nontrivial=false,affine=false;
  for(unsigned si=0;si<9;++si){
   const auto& row=samples.at(si);const float phase=row.at("phase").get<float>();
   Need(phase==si/8.F&&sampler.SampleLoop(phase),"actual common nine sample clock");
   const Pose base_pose(sampler.WorldPose().begin(),sampler.WorldPose().end());auto out=base_pose;
   const auto baseline_skin=Skin(*a,p,base_pose);
   const V s=row.at("source_scale").get<V>();const bool active=s!=V{1,1,1};
   D diag{};diag[0]=s[0];diag[5]=s[1];diag[10]=s[2];diag[15]=1;
   const D w=Double(base_pose.at(root));const auto transform=Mul(Mul(w,diag),Inverse(w));
   const auto& before=row.at("unscaled_world_rows");const auto& after=row.at("actual_scaled_world_rows");
   Need(before.size()==18&&after.size()==18,"all actual Blender bone matrices");
   for(auto it=before.begin();it!=before.end();++it)Compare(base_pose[Node(*a,it.key())],Matrix(it.value()),eps,base_matrix,"actual unscaled Blender pose");
   const auto result=layer.Apply(out,phase,1,[&](std::span<const M> candidate){
    ++guards;for(unsigned i=0;i<candidate.size();++i)if(!Inside(*a,i,root)&&candidate[i]!=base_pose[i])return false;return true;
   });
   Need(result==(active?ArtPoseScaleResult::Applied:ArtPoseScaleResult::Unchanged),"actual guarded component result");
   changed+=active;
   for(auto it=after.begin();it!=after.end();++it)Compare(out[Node(*a,it.key())],Matrix(it.value()),eps,scaled_matrix,"actual Blender scaled pose");
   for(unsigned i=0;i<out.size();++i){
    const bool in=Inside(*a,i,root);
    if(!in)Need(out[i]==base_pose[i],"exact protected and unrelated matrices");
    else Compare(out[i],Float(Mul(transform,Double(base_pose[i]))),scale_eps,oracle,"independent double matrix oracle on actual native input");
    if(in&&i!=root){const auto& m=out[i];float dot=0;for(unsigned k=0;k<3;++k)dot+=m[k]*m[4+k];affine|=std::abs(dot)>.01F;}
   }
   Need(std::ranges::equal(sampler.WorldPose(),base_pose),"source rotation solver not mutated");
   const auto skinned=Skin(*a,p,out);
   // Independent full four-slot linear-blend skin from the actual imported
   // inverse bind and actual component pose. Compare every indexed vertex.
   for(unsigned i=0;i<v.size();++i){
    std::array<double,3> acc{};
    for(unsigned k=0;k<4;++k){
     const auto& j=a->skins[0].at(v[i].joints[k]);
     const auto m=Mul(Double(out.at(j.node)),Double(j.inverse_bind));
     for(unsigned c=0;c<3;++c)acc[c]+=v[i].weights[k]*(m[c]*v[i].position[0]+m[4+c]*v[i].position[1]+m[8+c]*v[i].position[2]+m[12+c]);
    }
    V expected{};std::copy(acc.begin(),acc.end(),expected.begin());
    Compare(skinned[i],expected,scale_eps,skin_oracle,"independent double LBS on actual native pose");
   }
   const auto& bs=row.at("unscaled_skin_rows");const auto& ss=row.at("actual_scaled_skin_rows");
   Need(bs.size()==54&&ss.size()==54,"all Blender skin rows");
   for(unsigned i=0;i<v.size();++i){
    Compare(baseline_skin[i],bs.at(remap[i]).get<V>(),eps,base_skin,"unscaled Blender indexed skin");
    Compare(skinned[i],ss.at(remap[i]).get<V>(),eps,scaled_skin,"scaled Blender indexed skin");
    if(!related[i])Need(skinned[i]==baseline_skin[i],"exact unaffected native skin");
    if(related[i])for(unsigned k=0;k<3;++k)nontrivial|=std::abs(skinned[i][k]-baseline_skin[i][k])>.01F;
   }
   if(si==0){first=out;first_skin=skinned;}
   if(si==8)Need(out==first&&skinned==first_skin,"exact completed loop pose and skin");
   if(active){
    auto rejected=base_pose;Need(layer.Apply(rejected,phase,1,[](auto){return false;})==ArtPoseScaleResult::ConstraintRejected&&rejected==base_pose,"actual guard rejection atomic");
    Need(layer.Apply(rejected,phase,0)==ArtPoseScaleResult::Unchanged&&rejected==base_pose,"zero weight exact bypass");
   }
  }
  Need(changed==7&&guards==7&&nontrivial&&affine,"nontrivial actual branch deformation and inherited world affine");
  auto bad=t;bad.node=Node(*a,"Chassis");Need(!layer.Bind(a->node_parents,std::array{bad},protect),"protected root rejected");
  bad=t;bad.keys[1].scale[0]=.74F;Need(!layer.Bind(a->node_parents,std::array{bad},protect),"sub-bound scale rejects");
  bad=t;bad.keys[1].scale[0]=1.26F;Need(!layer.Bind(a->node_parents,std::array{bad},protect),"over-bound scale rejects");
  bad=t;bad.keys.back().scale[0]=1.1F;Need(!layer.Bind(a->node_parents,std::array{bad},protect),"nonneutral loop rejects");
  auto more=protect;more.push_back(Node(*a,"WingA_Ray1"));Need(!layer.Bind(a->node_parents,std::array{t},more),"protected descendant rejects");
  auto invalid=first;Need(layer.Apply(invalid,std::numeric_limits<float>::quiet_NaN(),1)==ArtPoseScaleResult::Invalid&&invalid==first,"invalid clock atomic");
  Need(sampler.SampleLoop(.5F),"actual post-refusal sample");invalid.assign(sampler.WorldPose().begin(),sampler.WorldPose().end());
  Need(layer.Apply(invalid,.5F,1,[](auto){return true;})==ArtPoseScaleResult::Applied,"previous binding retained after failed rebind");
  std::cout<<std::setprecision(10)<<"native generic display scale: 9 samples, 18 Blender bones, 54 indexed skin vertices, 45 unaffected, 7 guarded deform samples; max unscaled_matrix="<<base_matrix<<" scaled_matrix="<<scaled_matrix<<" unscaled_skin_m="<<base_skin<<" scaled_skin_m="<<scaled_skin<<" component_oracle="<<oracle<<" independent_skin_oracle_m="<<skin_oracle<<" neutral_mapping_m="<<mapping_error<<'\n';
  return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
