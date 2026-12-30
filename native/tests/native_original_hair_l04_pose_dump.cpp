#include "native_project.h"
#include "native_character_motion.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <set>
#include <stdexcept>

using J=nlohmann::json;
constexpr std::string_view Wrap="Fate_Hair_BackSideShell_Study",Fringe="Fate_Hair_AsymmetricFringe_Study";
void Need(bool b,const char* s){if(!b)throw std::runtime_error(s);}
const SkinnedPrimitive& Mesh(const SkinnedCharacter& c,std::string_view name){
    auto p=std::ranges::find_if(c.primitives,[&](const auto& q){return c.node_names.at(q.node)==name;});
    Need(p!=c.primitives.end(),"Actual named mesh missing");return *p;
}
bool Vertex(const SkinVertex& a,const SkinVertex& b){
    return a.position==b.position&&a.normal==b.normal&&a.uv0==b.uv0&&a.joints==b.joints&&a.weights==b.weights&&
        a.outline_vertex_alpha==b.outline_vertex_alpha&&a.shadow_bias==b.shadow_bias;
}
bool Retired(std::string_view n){return n.starts_with("Fate_BackLock_")||n.starts_with("Fate_SideLock_");}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
std::string Read(const char* p){std::ifstream f(p,std::ios::binary);Need(bool(f),"Input open failed");return {std::istreambuf_iterator<char>{f},{}};}
std::vector<std::uint32_t> Unique(const SkinnedPrimitive& p){
    auto r=p.indices;std::ranges::sort(r);r.erase(std::unique(r.begin(),r.end()),r.end());return r;
}
int main(int argc,char** argv){
    try{
        Need(argc==5||(argc==7&&std::string_view(argv[5])=="--fringe"),"usage: prior Project, new Project, exact authored GLB, fresh pose dump JSON [--fringe exact prior L04 authored GLB]");
        const bool f02=argc==7;const auto Hair=f02?Fringe:Wrap;
        const auto retired=[&](std::string_view n){return f02?n.starts_with("Fate_Fringe_"):Retired(n);};
        const unsigned removed_expected=f02?7U:15U,retained_expected=f02?32U:38U,vertices_expected=f02?1252U:3938U,triangles_expected=f02?2496U:7104U;
        std::filesystem::path dest=argv[4];Need(!std::filesystem::exists(dest),"Pose dump already exists");
        std::string error;NativeProjectSource captured,prior_captured;
        auto prior=LoadNativeProject(argv[1],error,&prior_captured);
        auto next=LoadNativeProject(argv[2],error,&captured);
        const auto raw=Read(argv[3]);auto authored=LoadSkinnedCharacterBytes(raw,error);
        Need(prior&&next&&authored&&prior->character&&next->character&&next->character_locomotion&&next->character_binds_player,"Actual separate original native physical Projects and L04 source required");
        const auto& a=*prior->character;const auto& b=*next->character;
        Need(J::parse(prior_captured.project_bytes)["character"]["locomotion"]["move"]["sha256"]==
             J::parse(captured.project_bytes)["character"]["locomotion"]["move"]["sha256"],
             "Prior/current actual native signed Move must match for semantic composition audit");
        Need(a.skins.size()==1&&b.skins.size()==1&&a.skins[0].size()==b.skins[0].size(),"Original skin palette count changed");
        for(std::size_t i=0;i<a.skins[0].size();++i){
            const auto x=a.skins[0][i],y=b.skins[0][i];
            Need(a.node_names[x.node]==b.node_names[y.node]&&a.bind_local[x.node]==b.bind_local[y.node]&&
                 a.bind_world[x.node]==b.bind_world[y.node]&&x.inverse_bind==y.inverse_bind,"Actual native named rig palette/bind changed");
            for(std::optional<std::uint32_t> p=x.node,q=y.node;p||q;){
                Need(p&&q&&a.node_names[*p]==b.node_names[*q]&&a.bind_local[*p]==b.bind_local[*q],"Actual named rig hierarchy changed");
                p=a.node_parents[*p];q=b.node_parents[*q];
            }
        }
        // The original GLB has no authored VRM spring extension. Preserve that
        // fact rather than claim the new Head/Neck/Chest weighted shell has spring simulation.
        Need(!a.authored_vrm0_springs&&!b.authored_vrm0_springs,"Unexpected numeric legacy spring metadata");
        Need(prior->character_material_sha256==next->character_material_sha256&&a.materials.size()==b.materials.size(),"Original signed material profile changed");
        for(std::size_t i=0;i<a.materials.size();++i){
            const auto& x=a.materials[i];const auto& y=b.materials[i];
            Need(x.name==y.name&&x.semantic==y.semantic&&x.region==y.region&&x.base_color==y.base_color&&
                 x.base_texcoord==y.base_texcoord&&x.alpha==y.alpha&&x.alpha_cutoff==y.alpha_cutoff&&
                 x.outline_width_scale==y.outline_width_scale&&x.use_outline_vertex_alpha==y.use_outline_vertex_alpha&&
                 x.hair_band==y.hair_band&&x.hair_view_response==y.hair_view_response&&x.hair_highlight_tint==y.hair_highlight_tint,
                 "Original material/NPR outline role changed");
            Need(x.base_texture.has_value()==y.base_texture.has_value(),"Original material texture reference changed");
            if(x.base_texture){
                const auto& u=a.textures.at(*x.base_texture);const auto& v=b.textures.at(*y.base_texture);
                Need(a.images.at(u.image).encoded==b.images.at(v.image).encoded&&u.wrap_s==v.wrap_s&&u.wrap_t==v.wrap_t&&u.min_filter==v.min_filter&&u.mag_filter==v.mag_filter,
                     "Original material image/sampler changed");
            }
        }
        unsigned removed=0,retained=0;
        for(const auto& p:a.primitives){
            const auto name=a.node_names.at(p.node);
            if(retired(name)){++removed;continue;}
            const auto& q=Mesh(b,name);++retained;
            Need(p.indices.size()==q.indices.size()&&p.morph_targets.size()==q.morph_targets.size()&&
                 a.materials.at(*p.material).name==b.materials.at(*q.material).name,"Existing semantic mesh role or triangle count changed");
            for(std::size_t i=0;i<p.indices.size();++i)
                Need(Vertex(a.vertex_streams[p.vertex_stream][p.indices[i]],b.vertex_streams[q.vertex_stream][q.indices[i]]),"Existing cooked mesh semantic corner changed");
        }
        Need(removed==removed_expected&&retained==retained_expected&&b.primitives.size()==retained_expected+1&&
             std::ranges::none_of(b.node_names,retired),"Exact retired/retained native graph required");
        const auto& h=Mesh(b,Hair);const auto& sh=Mesh(*authored,Hair);
        const auto& hv=b.vertex_streams[h.vertex_stream];const auto& sv=authored->vertex_streams[sh.vertex_stream];
        Need(h.indices==sh.indices&&hv.size()==vertices_expected&&sv.size()==vertices_expected&&h.indices.size()==triangles_expected*3&&
             std::equal(hv.begin(),hv.end(),sv.begin(),Vertex)&&b.materials[*h.material].name=="Fate_Hair_Base"&&
             b.materials[*h.material].semantic=="Hair","Native Cook changed reviewed L04 source geometry/UV/skin/role or vertex ordering");
        std::string wrap_source_hash=Hash(raw);
        if(f02){
            const auto oldraw=Read(argv[6]);wrap_source_hash=Hash(oldraw);
            auto oldwrap=LoadSkinnedCharacterBytes(oldraw,error);Need(bool(oldwrap),"Actual prior L04 authored source missing");
            const auto& x=Mesh(*oldwrap,Wrap);const auto& y=Mesh(b,Wrap);
            const auto& vx=oldwrap->vertex_streams[x.vertex_stream];const auto& vy=b.vertex_streams[y.vertex_stream];
            Need(x.indices==y.indices&&vx.size()==3938&&vy.size()==3938&&std::equal(vx.begin(),vx.end(),vy.begin(),Vertex),
                 "F02 changed actual original L04 wrap source stream or order");
        }
        // Validate actual native expression owners and every mixed vertex sample.
        Need(a.expressions.size()==2&&b.expressions.size()==2,"Original semantic expression catalog changed");
        std::set<std::string> owners;
        for(const auto& e:b.expressions)for(const auto& bind:e.binds){
            const auto p=std::ranges::find_if(b.primitives,[&](const auto& q){return q.mesh==bind.mesh;});
            Need(p!=b.primitives.end(),"Expression owner missing");owners.insert(b.node_names[p->node]);
        }
        Need(owners.size()==10,"Expected exact eight blink/two smile owners");
        unsigned samples=0,moved=0;
        for(const auto& name:owners){
            const auto& p=Mesh(a,name);const auto& q=Mesh(b,name);
            const auto& v=a.vertex_streams[p.vertex_stream];const auto& w=b.vertex_streams[q.vertex_stream];
            Need(v.size()==w.size()&&p.indices==q.indices,"Face expression topology changed");
            for(float blink:{0.F,.25F,.5F,1.F})for(float smile:{0.F,.5F,1.F}){
                const std::array mix{CharacterExpressionAmount{"blink",blink},CharacterExpressionAmount{"smile",smile}};
                auto x=CharacterExpressionWeights(a,p,mix),y=CharacterExpressionWeights(b,q,mix);Need(x&&y,"Actual mixed morph missing");
                for(std::size_t i=0;i<v.size();++i){
                    auto m=BlendCharacterVertex(a,p,i,*x),n=BlendCharacterVertex(b,q,i,*y);
                    Need(m&&n&&Vertex(*m,*n),"Actual mixed expression vertex changed after hair graph compaction");
                    ++samples;moved+=m->position!=v[i].position;
                }
            }
        }
        Need(samples==41376&&moved>1000,"Insufficient actual original expression proof");
        const auto& clip=next->character_locomotion->clips[1];
        NativeCharacterMotion motion;Need(motion.Initialize(b,clip),"Actual Ozz Move init failed");
        std::map<std::string,std::vector<std::uint32_t>> index_map;J geom=J::object();
        for(const auto& p:b.primitives){
            const auto& name=b.node_names.at(p.node);const auto& verts=b.vertex_streams.at(p.vertex_stream);
            const auto& skin=b.skins.at(p.skin);auto ix=Unique(p);
            std::map<std::uint32_t,std::uint32_t> compact;J rest=J::array(),weights=J::array(),source=J::array(),tri=J::array();
            for(unsigned i=0;i<ix.size();++i){
                compact[ix[i]]=i;const auto& v=verts.at(ix[i]);auto w=SkinPosition(v,skin,b.bind_world);Need(bool(w),"Actual native bind skin failed");
                rest.push_back(*w);source.push_back(v.position);
                if(name==Hair||name==Wrap){J row=J::array();for(unsigned j=0;j<4;++j)if(v.weights[j]>0)row.push_back({v.joints[j],v.weights[j]});weights.push_back(row);}
            }
            for(std::size_t i=0;i<p.indices.size();i+=3)tri.push_back({compact.at(p.indices[i]),compact.at(p.indices[i+1]),compact.at(p.indices[i+2])});
            geom[name]={{"rest",rest},{"source_position",(name==Hair||name==Wrap)?source:J::array()},{"weights",weights},{"triangles",tri},
                        {"material",b.materials.at(*p.material).name},{"semantic",b.materials.at(*p.material).semantic}};
            index_map[name]=std::move(ix);
        }
        J joints=J::array();for(const auto& j:b.skins[0])joints.push_back({{"name",b.node_names[j.node]},{"node",j.node},{"inverse_bind",j.inverse_bind}});
        J poses=J::array();
        for(unsigned step=0;step<=32;++step){
            const float phase=static_cast<float>(step)/32.F;
            Need(motion.SampleLoop(clip.duration_seconds*phase),"Actual Ozz Move sample failed");
            auto pose=motion.WorldPose();J row=J::object();
            for(const auto& p:b.primitives){
                const auto& name=b.node_names[p.node];const auto& verts=b.vertex_streams[p.vertex_stream];
                J uv=J::array();
                for(auto i:index_map.at(name)){auto w=SkinPosition(verts[i],b.skins[p.skin],pose);Need(bool(w),"Actual native pose vertex failed");uv.push_back(*w);}
                row[name]=std::move(uv);
            }
            J sample={{"phase",phase},{"world_matrices",pose},{"positions",row}};
            if(f02){
                J mixes=J::array();
                for(const auto& bs:std::array<std::array<float,2>,4>{{{1,0},{0,1},{1,1},{.5F,.5F}}}){
                    const std::array mix{CharacterExpressionAmount{"blink",bs[0]},CharacterExpressionAmount{"smile",bs[1]}};
                    J face=J::object();
                    for(const auto& name:owners){
                        const auto& p=Mesh(b,name);auto weights=CharacterExpressionWeights(b,p,mix);
                        Need(bool(weights),"Actual F02 mixed expression weight evaluation failed");J positions=J::array();
                        for(auto i:index_map.at(name)){
                            auto v=BlendCharacterVertex(b,p,i,*weights);
                            Need(bool(v),"Actual F02 expression vertex blend failed");
                            auto q=SkinPosition(*v,b.skins[p.skin],pose);Need(bool(q),"Actual mixed native face pose failed");positions.push_back(*q);
                        }
                        face[name]=std::move(positions);
                    }
                    mixes.push_back({{"blink",bs[0]},{"smile",bs[1]},{"positions",face}});
                }
                sample["actual_expression_face_poses"]=std::move(mixes);
            }
            poses.push_back(std::move(sample));
        }
        J d={{"schema",f02?"fate.native.F02.actual-ozz-hair-contact.v1":"fate.native.L04.actual-ozz-hair-contact.v1"},{"project_sha256",Hash(captured.project_bytes)},
             {"character_sha256",next->character_runtime_sha256},{"source_L04_glb_sha256",wrap_source_hash},{"source_replacement_glb_sha256",Hash(raw)},
             {"move_sha256",J::parse(captured.project_bytes)["character"]["locomotion"]["move"]["sha256"]},
             {"material_sha256",next->character_material_sha256},{"meshes",geom},{"skin_joints",joints},{"poses",poses},
             {"retired_hair_roles",removed},{"retained_meshes_exact",retained},{"mixed_expression_vertex_samples_exact",samples},
             {"expression_displaced_samples",moved},{"original_no_authored_vrm_spring_preserved",true},
             {"new_hair_uses_explicit_rig_weighting_not_spring",true},{"art_accepted",false}};
        std::ofstream f(dest,std::ios::binary);f<<d.dump()<<'\n';Need(bool(f),"Write pose dump failed");
        std::cout<<"Actual original native retired "<<removed<<" -> one canonical HairBase; retained "<<retained<<" meshes (semantic corners exact); "
                 <<samples<<" exact mixed expression vertex samples, 33 actual Ozz Move phase dumps; no authored old spring metadata\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
