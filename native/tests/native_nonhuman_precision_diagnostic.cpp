#include "native_skinned_character.h"
#include "native_glb_motion.h"
#include "native_character_motion.h"
#include "animation_pose.h"

#include <ozz/animation/offline/animation_builder.h>
#include <ozz/animation/offline/raw_animation.h>
#include <ozz/animation/offline/raw_animation_utils.h>
#include <ozz/animation/offline/raw_skeleton.h>
#include <ozz/animation/offline/skeleton_builder.h>
#include <ozz/animation/runtime/animation.h>
#include <ozz/animation/runtime/blending_job.h>
#include <ozz/animation/runtime/local_to_model_job.h>
#include <ozz/animation/runtime/skeleton.h>
#include <ozz/base/maths/soa_quaternion.h>
#include <ozz/base/maths/transform.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
using V=std::array<float,3>;
using Q=std::array<double,4>;
using M=CharacterMatrix;
namespace om=ozz::math;
namespace oa=ozz::animation;
namespace oo=ozz::animation::offline;
constexpr M I{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
constexpr float eps=3e-4F;
constexpr std::array<unsigned,7> roots{2,4,6,8,10,13,16};
constexpr std::array<unsigned,19> actual_to_logical{0,1,13,8,3,16,10,4,14,2,18,5,6,12,15,7,9,17,11};
constexpr std::array<unsigned,19> expected_dfs{0,1,2,8,14,3,16,5,10,17,6,18,13,7,11,9,4,12,15};
constexpr std::array<unsigned,19> parents{99,99,1,2,1,4,1,6,1,8,1,10,11,1,13,13,1,16,16};
constexpr std::array<std::string_view,19> names{"TechnicalMesh","Chassis","GraspA","GraspA_End","GraspB","GraspB_End","GraspC","GraspC_End","GraspD","GraspD_End","TailPivot","TailLink","TailEnd","WingA","WingA_Ray1","WingA_Ray2","WingB","WingB_Ray1","WingB_Ray2"};
constexpr std::array<V,19> local{{{0,0,0},{0,0,0},{-.75F,.5F,0},{-.5F,0,.125F},{.75F,.5F,0},{.5F,0,.125F},
 {-.625F,-.5F,0},{-.5F,0,-.125F},{.625F,-.5F,0},{.5F,0,-.125F},{0,-.75F,-.25F},{0,-.375F,-.25F},{0,-.375F,-.25F},
 {-.875F,.75F,-.125F},{-.625F,.375F,0},{-.625F,.0625F,-.25F},{.875F,.75F,-.125F},{.625F,.375F,0},{.625F,.0625F,-.25F}}};
constexpr unsigned actual(unsigned logical){for(unsigned i=0;i<actual_to_logical.size();++i)if(actual_to_logical[i]==logical)return i;return 99;}
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
bool inside(unsigned n,unsigned root){while(n<parents.size()){if(n==root)return true;n=parents[n];}return false;}
V add(V a,V b){for(unsigned i=0;i<3;++i)a[i]+=b[i];return a;}
V sub(V a,V b){for(unsigned i=0;i<3;++i)a[i]-=b[i];return a;}
template<class A,class B> double delta(const A& a,const B& b){
    Need(a.size()==b.size(),"diagnostic dimensions");
    double err=0.;for(std::size_t k=0;k<a.size();++k){
        Need(std::isfinite(a[k])&&std::isfinite(b[k]),"finite actual/oracle value");
        err=std::max(err,std::abs(double(a[k])-double(b[k])));
    }return err;
}
Q normalize(Q q){double sum=0;for(auto x:q)sum+=x*x;Need(sum>0&&std::isfinite(sum),"finite quaternion norm");for(auto& x:q)x/=std::sqrt(sum);return q;}
Q expected_rotation(float seconds){
    // Independent authored fixture values and exact shortest normalized
    // linear interpolation; not extracted from sampled/decoded Ozz output.
    const double t=std::fmod(double(seconds),1.);
    const double w=t<=.5?t*2.:(1.-t)*2.;
    const double h=double(static_cast<float>(std::sqrt(.5)));
    return normalize({0,0,w*h,(1.-w)+w*h});
}
Q lane_rotation(const om::SoaTransform& s,unsigned lane){
    std::array<std::array<float,4>,4> a{};
    om::StorePtrU(s.rotation.x,a[0].data());om::StorePtrU(s.rotation.y,a[1].data());
    om::StorePtrU(s.rotation.z,a[2].data());om::StorePtrU(s.rotation.w,a[3].data());
    return {a[0][lane],a[1][lane],a[2][lane],a[3][lane]};
}
V lane_vec(const om::SoaFloat3& s,unsigned lane){
    std::array<float,4>x{},y{},z{};om::StorePtrU(s.x,x.data());om::StorePtrU(s.y,y.data());om::StorePtrU(s.z,z.data());return {x[lane],y[lane],z[lane]};
}
double angle_error(Q a,Q b){a=normalize(a);b=normalize(b);return 2.*std::acos(std::clamp(std::abs(std::inner_product(a.begin(),a.end(),b.begin(),0.)),0.,1.));}
std::vector<M> remap(std::span<const om::Float4x4> m){
    Need(m.size()==expected_dfs.size(),"Ozz model count");
    std::vector<M> out(m.size());
    for(unsigned j=0;j<m.size();++j)for(unsigned c=0;c<4;++c)
        om::StorePtrU(m[j].cols[c],out[expected_dfs[j]].data()+c*4);
    return out;
}
std::vector<M> model(const oa::Skeleton& rig,std::span<const om::SoaTransform> pose){
    std::vector<om::Float4x4> m(rig.num_joints());
    oa::LocalToModelJob job;job.skeleton=&rig;job.input={pose.data(),pose.size()};job.output={m.data(),m.size()};
    Need(job.Run(),"actual Ozz LocalToModel");return remap(m);
}
std::vector<om::SoaTransform> pack(std::span<const om::Transform> v){
    std::vector<om::SoaTransform> out((v.size()+3)/4);
    // Same AoS->SoA transpose convention as actual Ozz SkeletonBuilder.
    for(unsigned i=0;i<out.size();++i){
        om::SimdFloat4 translations[4],rotations[4],scales[4];
        for(unsigned k=0;k<4;++k){
            const auto n=i*4+k;const auto t=n<v.size()?v[n]:om::Transform::identity();
            translations[k]=om::simd_float4::Load3PtrU(&t.translation.x);
            rotations[k]=om::simd_float4::LoadPtrU(&t.rotation.x);
            scales[k]=om::simd_float4::Load3PtrU(&t.scale.x);
        }
        om::Transpose4x3(translations,&out[i].translation.x);om::Transpose4x4(rotations,&out[i].rotation.x);
        om::Transpose4x3(scales,&out[i].scale.x);
    }return out;
}
struct Stats { double matrix{},skin{},angle{},ts{},weighted_vs_direct{};unsigned matrix_fail{},skin_fail{},matrix_isolation{},skin_isolation{}; };
}

int main(int argc,char** argv){
 try{
    Need(argc==2,"fixture directory required");
    std::ifstream f(std::string(argv[1])+"/nonhuman.glb",std::ios::binary);Need(bool(f),"fixture bytes");
    std::string bytes{std::istreambuf_iterator<char>(f),{}},error;
    const auto asset=LoadSkinnedCharacterBytes(bytes,error);Need(asset.has_value(),"actual GLB import");
    const auto& a=*asset;
    Need(a.node_names.size()==19&&a.node_parents.size()==19&&a.bind_local.size()==19&&a.bind_world.size()==19&&a.primitives.size()==1&&a.skins.size()==1&&a.skins[0].size()==18,"fixture graph dimensions");
    std::array<V,19> world{};
    for(unsigned n=0;n<19;++n){
        const auto id=actual(n);
        Need(a.node_names[id]==names[n]&&a.node_parents[id]==(parents[n]==99?std::nullopt:std::optional<std::uint32_t>{actual(parents[n])}),"actual permuted graph");
        world[n]=parents[n]==99?local[n]:add(world[parents[n]],local[n]);
        auto expected=I;std::copy(local[n].begin(),local[n].end(),expected.begin()+12);
        Need(a.bind_local[id]==expected,"exact authored rest local T/S/rotation");
        if(n){const auto& j=a.skins[0][18-n];auto inv=I;for(unsigned k=0;k<3;++k)inv[12+k]=-world[n][k];
            Need(j.node==id&&j.inverse_bind==inv,"actual reverse palette/inverse bind");}
    }
    const auto& p=a.primitives[0];const auto& vertices=a.vertex_streams.at(p.vertex_stream);
    Need(p.skin==0&&p.indices.size()==54&&vertices.size()==54,"actual indexed triangle fixture");
    for(unsigned i=0;i<vertices.size();++i){
        const unsigned owner=i/3+1,parent=parents[owner]==99?owner:parents[owner];
        Need(vertices[i].joints==std::array<std::uint32_t,4>{18-owner,18-parent,0,0}&&
             vertices[i].weights==(i%3==1&&owner!=parent?std::array{.5F,.5F,0.F,0.F}:std::array{1.F,0.F,0.F,0.F}),"actual mixed weights and four palette slots");
    }
    // Independently rebuild the same actual Ozz hierarchy and normalized
    // source RawAnimation as NativeCharacterMotion::InitializeClips.
    std::vector<unsigned> joint_to_node;oo::RawSkeleton raw_skeleton;raw_skeleton.roots.resize(2);
    std::array<om::Transform,19> bind{};
    const auto visit=[&](auto&& self,unsigned id,oo::RawSkeleton::Joint& j)->void{
        joint_to_node.push_back(id);j.name="FateNode_"+std::to_string(id);
        om::Float4x4 matrix;for(unsigned c=0;c<4;++c)matrix.cols[c]=om::simd_float4::LoadPtrU(a.bind_local[id].data()+4*c);
        Need(om::ToAffine(matrix,&j.transform),"same actual Ozz affine decomposition");bind[id]=j.transform;
        std::vector<unsigned> children;
        for(unsigned n=0;n<19;++n)if(a.node_parents[n]==id)children.push_back(n);
        j.children.resize(children.size());for(unsigned k=0;k<children.size();++k)self(self,children[k],j.children[k]);
    };
    unsigned root_count=0;for(unsigned i=0;i<19;++i)if(!a.node_parents[i]){Need(root_count<2,"two roots");visit(visit,i,raw_skeleton.roots[root_count++]);}
    Need(root_count==2&&std::ranges::equal(joint_to_node,expected_dfs),"independent expected nonidentity Ozz mapping");
    const auto rig=oo::SkeletonBuilder{}(raw_skeleton);Need(bool(rig),"actual Ozz SkeletonBuilder");
    for(unsigned j=0;j<19;++j)Need(std::string_view(rig->joint_names()[j])=="FateNode_"+std::to_string(expected_dfs[j]),"actual Ozz joint order");
    constexpr std::array<std::string_view,4> stage_names{"compressed-direct","compressed-weighted","compressed-exact-normalized","raw-offline-oracle"};
    std::array<Stats,4> stats{};
    std::array<std::vector<M>,4> neutral;
    std::array<std::vector<V>,4> neutral_skin;
    unsigned samples=0;double exact_raw_ts=0.,weighted_direct_delta=0.;bool reproduced=false;
    constexpr std::array times{0.F,.125F,.25F,.4999F,.5F,.5001F,.625F,.75F,.875F,1.F};
    std::cout<<std::setprecision(12);
    for(unsigned branch=0;branch<roots.size();++branch){
        const auto root=roots[branch];const auto clip=ReadSameRigGlbMotion(bytes,branch,a,error);
        Need(clip&&clip->tracks.size()==1&&clip->duration_seconds==1.F&&clip->tracks[0].node==actual(root),"actual same-rig source motion");
        const auto& keys=clip->tracks.front().keys;
        Need(keys.size()==3&&keys[0].time_seconds==0.F&&keys[1].time_seconds==.5F&&keys[2].time_seconds==1.F,"source exact clock");
        const float h=static_cast<float>(std::sqrt(.5));
        Need(keys[0].local_rotation_xyzw==std::array{0.F,0.F,0.F,1.F}&&keys[2].local_rotation_xyzw==keys[0].local_rotation_xyzw&&
            delta(keys[1].local_rotation_xyzw,std::array{0.F,0.F,h,h})<1e-6,"source actual key matches independent authored fixture");
        oo::RawAnimation raw;raw.duration=clip->duration_seconds;raw.tracks.resize(19);
        for(unsigned j=0;j<19;++j){
            auto& track=raw.tracks[j];const auto id=expected_dfs[j];const auto& b=bind[id];
            track.translations={{0,b.translation}};track.scales={{0,b.scale}};
            if(id!=actual(root))track.rotations={{0,b.rotation}};
            else for(const auto& key:keys){
                const auto& q=key.local_rotation_xyzw;
                const auto len=std::inner_product(q.begin(),q.end(),q.begin(),0.F);
                const float inv=1.F/std::sqrt(len);
                track.rotations.push_back({key.time_seconds,{q[0]*inv,q[1]*inv,q[2]*inv,q[3]*inv}});
            }
        }
        Need(raw.Validate(),"actual raw source clip validation");const auto compressed=oo::AnimationBuilder{}(raw);Need(bool(compressed),"actual pinned Ozz compressed build");
        oa::SamplingJob::Context context(rig->num_joints());
        std::vector<om::SoaTransform> direct(rig->num_soa_joints());
        std::vector<om::Transform> raw_locals(19);
        AnimationPose weighted(*rig);NativeCharacterMotion production;Need(production.Initialize(a,*clip),"actual production path init");
        const auto animated_joint=std::ranges::find(expected_dfs,actual(root))-expected_dfs.begin();
        for(float t:times){
            const auto ratio=std::fmod(t,1.F);const auto q=expected_rotation(t);
            const float theta=float(2.*std::atan2(q[2],q[3]));
            oa::SamplingJob sample;sample.animation=compressed.get();sample.ratio=ratio;sample.context=&context;sample.output={direct.data(),direct.size()};
            Need(sample.Run(),"actual direct compressed SamplingJob");
            auto normalized=direct;for(auto& lane:normalized)lane.rotation=om::Normalize(lane.rotation);
            // Inspect the exact local-stage BlendingJob used by AnimationPose,
            // without adding debug accessors to production code.
            std::vector<om::SoaTransform> blended(rig->num_soa_joints());
            oa::BlendingJob::Layer layer;layer.transform=sample.output;layer.weight=1.F;
            oa::BlendingJob blend;blend.rest_pose=rig->joint_rest_poses();blend.layers={&layer,1};
            blend.output={blended.data(),blended.size()};Need(blend.Run(),"actual direct one-layer BlendingJob");
            Need(weighted.SampleWeighted({compressed.get(),nullptr,nullptr,nullptr},{ratio,0,0,0},{1,0,0,0})&&production.SampleLoop(t),"actual weighted and production path");
            Need(oo::SampleAnimation(raw,ratio,{raw_locals.data(),raw_locals.size()}),"actual offline raw Ozz oracle sampling");
            const auto precise=pack(raw_locals);
            const std::array<std::vector<M>,4> poses{model(*rig,direct),remap(weighted.ModelTransforms()),model(*rig,normalized),model(*rig,precise)};
            Need(std::ranges::equal(poses[1],production.WorldPose())&&model(*rig,blended)==poses[1],"exact direct blend, existing weighted path and actual native sampler");
            const Q sampled=lane_rotation(direct[animated_joint/4],animated_joint%4),blended_q=lane_rotation(blended[animated_joint/4],animated_joint%4),norm=lane_rotation(normalized[animated_joint/4],animated_joint%4),
                raw_q=lane_rotation(precise[animated_joint/4],animated_joint%4);
            stats[0].angle=std::max(stats[0].angle,angle_error(sampled,q));stats[1].angle=std::max(stats[1].angle,angle_error(blended_q,q));stats[2].angle=std::max(stats[2].angle,angle_error(norm,q));
            stats[3].angle=std::max(stats[3].angle,angle_error(raw_q,q));
            // Compare exact source T/S independently for all 19 local rows.
            for(unsigned j=0;j<19;++j){
                const auto logical=actual_to_logical[expected_dfs[j]];
                const auto err=[&](const auto& v){return std::max(delta(lane_vec(v[j/4].translation,j%4),local[logical]),delta(lane_vec(v[j/4].scale,j%4),V{1,1,1}));};
                stats[0].ts=std::max(stats[0].ts,err(direct));stats[1].ts=std::max(stats[1].ts,err(blended));stats[2].ts=std::max(stats[2].ts,err(normalized));
                exact_raw_ts=std::max(exact_raw_ts,err(precise));
            }
            const auto transform=[&](unsigned n,V point){
                if(!inside(n,root))return point;
                const auto v=sub(point,world[root]);
                const double c=std::cos(double(theta)),s=std::sin(double(theta));
                return add(world[root],{float(c*v[0]-s*v[1]),float(s*v[0]+c*v[1]),v[2]});
            };
            for(unsigned stage=0;stage<poses.size();++stage){
                const auto& measured=poses[stage];auto& st=stats[stage];
                if(t==0.F){neutral[stage]=measured;neutral_skin[stage].clear();
                    for(const auto& vertex:vertices){const auto x=SkinPosition(vertex,a.skins[0],measured);Need(x.has_value(),"actual neutral skin");neutral_skin[stage].push_back(*x);}}
                unsigned moved=0;
                for(unsigned n=0;n<19;++n){
                    auto oracle=I;if(inside(n,root)){oracle[0]=std::cos(theta);oracle[1]=std::sin(theta);oracle[4]=-std::sin(theta);oracle[5]=std::cos(theta);}
                    const auto pt=transform(n,world[n]);std::copy(pt.begin(),pt.end(),oracle.begin()+12);
                    const auto err=delta(measured[actual(n)],oracle);st.matrix=std::max(st.matrix,err);st.matrix_fail+=err>eps;
                    if(!inside(n,root)){Need(measured[actual(n)]==neutral[stage][actual(n)],"unrelated actual matrix changed");++st.matrix_isolation;}
                    if(stage==1){weighted_direct_delta=std::max(weighted_direct_delta,delta(measured[actual(n)],poses[0][actual(n)]));
                        if(branch==0&&t==.5F&&n==root){reproduced=err>eps;
                            std::cout<<"ExactKey GraspA local_direct_q="<<sampled[0]<<','<<sampled[1]<<','<<sampled[2]<<','<<sampled[3]
                                <<" direct_angle="<<2.*std::atan2(sampled[2],sampled[3])<<" blended_angle="<<2.*std::atan2(blended_q[2],blended_q[3])<<" norm_angle="<<2.*std::atan2(norm[2],norm[3])
                                <<" raw_angle="<<2.*std::atan2(raw_q[2],raw_q[3])<<" weighted_model_delta="<<err
                                <<" actual_model_angle="<<std::atan2(measured[actual(n)][1],measured[actual(n)][0])<<" expected_model_angle="<<theta<<'\n';}}
                }
                for(unsigned i=0;i<vertices.size();++i){
                    const auto& v=vertices[i];V expected{};bool related=false;
                    for(unsigned k=0;k<4;++k)if(v.weights[k]>0){
                        const unsigned n=actual_to_logical[a.skins[0][v.joints[k]].node];
                        const auto pos=transform(n,v.position);for(unsigned axis=0;axis<3;++axis)expected[axis]+=v.weights[k]*pos[axis];
                        related|=inside(n,root);
                    }
                    const auto point=SkinPosition(v,a.skins[0],measured);Need(point.has_value(),"actual indexed SkinPosition");
                    const auto err=delta(*point,expected);st.skin=std::max(st.skin,err);st.skin_fail+=err>eps;
                    if(!related){Need(*point==neutral_skin[stage][i],"unrelated actual weighted vertex changed");++st.skin_isolation;}
                    else moved+=delta(*point,neutral_skin[stage][i])>1e-5;
                }
                if(t>0.F&&t<1.F)Need(moved>0,"selected branch did not actually move");
            }
            ++samples;
        }
    }
    for(unsigned i=0;i<stats.size();++i){
        const auto& s=stats[i];std::cout<<"PrecisionStage "<<stage_names[i]<<" matrix_max="<<s.matrix<<" skin_max_m="<<s.skin
            <<" local_angle_error_rad="<<s.angle<<" local_ts_max="<<(i==3?exact_raw_ts:s.ts)
            <<" matrix_fail="<<s.matrix_fail<<" skin_fail="<<s.skin_fail<<" exact_unrelated_matrix="<<s.matrix_isolation
            <<" exact_unrelated_skin="<<s.skin_isolation<<'\n';
    }
    std::cout<<"Diagnostic comparison weighted_vs_direct_model_max="<<weighted_direct_delta<<" historical_weighted_grasp_key_failure="<<reproduced
        <<" samples="<<samples<<" branches=7 raw_exact_ts="<<exact_raw_ts<<" epsilon="<<eps<<" production_admitted=false art=false\n";
    Need(samples==70&&reproduced&&stats[1].matrix_fail>0,"historical compressed exact-key failure not reproduced");
    Need(stats[3].matrix_fail==0&&stats[3].skin_fail==0&&exact_raw_ts==0.,"strict raw offline matrix/indexed skin/T/S acceptance failed");
    std::cout<<"Diagnostic only: compressed legacy failure retained; independently sampled raw Ozz offline oracle + same runtime hierarchy passed.\n";
    return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
