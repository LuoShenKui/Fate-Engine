#include "native_generic_display_scale_draft.h"
#include "native_art_pose_scale.h"
#include "native_art_pose_topology.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <numeric>
#include <stdexcept>
#ifdef __linux__
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cerrno>
#endif

namespace {
namespace fs=std::filesystem;
using J=nlohmann::json;
using V=std::array<float,3>;
constexpr V one{1,1,1};
constexpr std::uintmax_t max_bytes=128U*1024U;
void Need(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
std::string Text(const fs::path& path){const auto bytes=path.u8string();return {bytes.begin(),bytes.end()};}
bool CanonicalFile(const fs::path& p){
    return p.is_absolute()&&p==p.lexically_normal()&&fs::is_regular_file(fs::symlink_status(p))&&fs::canonical(p)==p;
}
bool LayerPath(const fs::path& p,const fs::path& source){
    if(!p.is_absolute()||p!=p.lexically_normal()||!p.filename().string().ends_with(".fate-display-scale.json")||
       !fs::is_directory(fs::symlink_status(p.parent_path()))||fs::canonical(p.parent_path())!=p.parent_path())return false;
    // No source root changes, even unconsumed neighbours. Relocated exact
    // reviewed projects can use the same standalone draft by matching bytes.
    const auto relative=p.lexically_relative(source.parent_path());
    return !relative.empty()&&*relative.begin()=="..";
}
J Provenance(const NativeVerifiedGenericCreator::Provenance& p){
    return {{"project_sha256",p.project_sha256},{"manifest_sha256",p.manifest_sha256},{"glb_sha256",p.glb_sha256},
        {"material_sha256",p.material_sha256},{"motion_sha256",p.motion_sha256},{"wrapper_sha256",p.wrapper_sha256},
        {"plan_sha256",p.plan_sha256},{"scene_sha256",p.scene_sha256},{"recipe_sha256",p.recipe_sha256},
        {"dependency_sha256",p.dependency_sha256},{"motion_track_bone_ids",p.motion_track_bone_ids}};
}
std::string Encode(const NativeVerifiedGenericCreator& source,const NativeGenericDisplayScaleDraft::Evaluation& layer){
    auto keys=J::array();for(std::size_t i=0;i<5;++i)keys.push_back({{"seconds",layer.frames[i].seconds},{"scale_xyz",layer.scales[i]}});
    return J{{"schema","fate.local.generic-display-scale-draft.v1"},{"source",Provenance(source.Source())},
        {"group_id",layer.group_id},{"root_bone_id",layer.root_bone_id},{"interpolation","linear"},
        {"keys",keys},{"unsigned",true},{"production_admitted",false}}.dump(2)+'\n';
}
std::string Read(const fs::path& p){
    Need(CanonicalFile(p)&&fs::hard_link_count(p)==1,"Scale layer needs a canonical regular single-link file.");
    const auto size=fs::file_size(p);Need(size>0&&size<=max_bytes,"Scale layer file exceeds local draft byte budget.");
    std::ifstream in(p,std::ios::binary);std::string bytes(static_cast<std::size_t>(size),'\0');
    in.read(bytes.data(),static_cast<std::streamsize>(bytes.size()));
    Need(bool(in)&&in.peek()==std::char_traits<char>::eof()&&CanonicalFile(p)&&
         fs::hard_link_count(p)==1&&fs::file_size(p)==size,"Scale layer changed while reading.");
    return bytes;
}
#ifdef __linux__
// Local trusted-quiescent destination only: private exclusive stage and
// actual inode witnesses. Never truncate/open an existing file, follow a
// replacement link, recursively clean a directory, or unlink an unowned entry.
struct ScaleSlot {
    fs::path dir,file;
    struct stat dir_id{},file_id{};
    bool owned_dir=false,owned_file=false;
    static bool Same(const fs::path& path,const struct stat& identity)noexcept{
        struct stat now{};
        return ::lstat(path.c_str(),&now)==0&&now.st_dev==identity.st_dev&&now.st_ino==identity.st_ino&&
            (now.st_mode&S_IFMT)==(identity.st_mode&S_IFMT);
    }
    void Create(const fs::path& path){
        dir=path;file=dir/"layer.json";
        Need(::mkdir(dir.c_str(),0700)==0,"Scale layer staging slot occupied or unavailable.");
        Need(::lstat(dir.c_str(),&dir_id)==0&&S_ISDIR(dir_id.st_mode),"Scale layer cannot verify private staging directory.");
        owned_dir=true;
    }
    void Write(std::string_view bytes){
        Need(owned_dir&&Same(dir,dir_id),"Scale layer staging directory changed.");
        const int fd=::open(file.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
        Need(fd>=0,"Could not exclusively create unsigned staged layer.");
        struct Close{int fd;~Close(){if(fd>=0)::close(fd);}} close{fd};
        Need(::fstat(fd,&file_id)==0&&S_ISREG(file_id.st_mode)&&file_id.st_nlink==1,"Cannot identify exclusively created staged layer.");
        owned_file=true;
        std::size_t written=0;
        while(written<bytes.size()){
            const auto n=::write(fd,bytes.data()+written,bytes.size()-written);
            if(n<0&&errno==EINTR)continue;
            Need(n>0,"Could not write unsigned staged layer.");written+=static_cast<std::size_t>(n);
        }
        Need(::fsync(fd)==0,"Could not flush unsigned staged layer.");
        const int result=::close(fd);close.fd=-1;
        Need(result==0&&OwnedFile(),"Staged scale layer changed.");
    }
    bool OwnedFile()const noexcept{return owned_dir&&owned_file&&Same(dir,dir_id)&&Same(file,file_id);}
    bool UnlinkOwned()noexcept{
        if(!OwnedFile()||::unlink(file.c_str())!=0)return false;
        owned_file=false;return true;
    }
    ~ScaleSlot(){
        if(owned_file)(void)UnlinkOwned();
        if(owned_dir&&Same(dir,dir_id))(void)::rmdir(dir.c_str()); // empty only
    }
};
#endif
void RequireFinite(const V& v){Need(std::ranges::all_of(v,[](float x){return std::isfinite(x);}),"Nonfinite scale layer skin point.");}
NativeGenericInspectionBounds Bounds(const NativeVerifiedGenericCreator& source,const NativeGenericDisplayScaleDraft::Evaluation& e){
    NativeGenericInspectionBounds result;
    std::array<double,3> lo,hi;lo.fill(std::numeric_limits<double>::infinity());hi.fill(-std::numeric_limits<double>::infinity());
    const auto each=[&](auto&& visit){
        const auto frame=[&](const auto& f){for(const auto& stream:f.skin)for(const auto& p:stream.positions)visit(p);};
        frame(source.Bind());for(const auto& f:source.Keys())frame(f);for(const auto& f:e.frames)frame(f);
    };
    each([&](const V& p){RequireFinite(p);for(unsigned i=0;i<3;++i){lo[i]=std::min(lo[i],double(p[i]));hi[i]=std::max(hi[i],double(p[i]));}});
    for(unsigned i=0;i<3;++i)result.center[i]=std::midpoint(lo[i],hi[i]);
    each([&](const V& p){result.radius=std::max(result.radius,std::hypot(p[0]-result.center[0],p[1]-result.center[1],p[2]-result.center[2]));});
    Need(result.FitDistance(1.).has_value(),"Scale layer inspection bounds cannot fit.");
    for(double x:result.center)Need(std::abs(x)<=10000.&&std::abs(double(float(x))-x)<=result.radius*1e-4,"Scale layer center cannot be represented safely.");
    return result;
}
}

std::optional<NativeGenericDisplayScaleDraft> NativeGenericDisplayScaleDraft::OpenSource(const fs::path& p,std::string_view sha,std::string& error){
    try{
        Need(CanonicalFile(p),"Open a canonical reviewed generic Project.");
        const auto path=Text(p);auto owner=OpenReviewedGenericCreatorV2(path.c_str(),sha,error);
        if(!owner)return {};
        return NativeGenericDisplayScaleDraft(p,std::move(owner));
    }catch(const std::exception& e){error=e.what();return {};}
}
bool NativeGenericDisplayScaleDraft::Current(std::string& error)const{
    auto fresh=OpenSource(project_,owner_->Source().project_sha256,error);
    if(!fresh)return false;
    if(Provenance(fresh->Source().Source())!=Provenance(owner_->Source())||
       fresh->Source().Semantics()!=owner_->Semantics()){
        error="Reviewed generic source changed; reopen before editing or saving.";return false;
    }
    return true;
}
std::optional<NativeGenericDisplayScaleDraft::Evaluation> NativeGenericDisplayScaleDraft::Evaluate(
    std::string_view id,const Scales& scales,std::string& error)const{
    try{
        const auto& source=*owner_;const auto& asset=source.Asset();const auto& semantic=source.Semantics();
        const auto it=std::ranges::find(semantic.groups,id,&NativeGenericRigSemantics::Group::id);
        Need(it!=semantic.groups.end(),"Select one exact reviewed semantic group.");
        const auto& group=*it;const auto root=std::ranges::find(semantic.bones,group.root,&NativeGenericRigSemantics::Bone::node);
        Need(root!=semantic.bones.end()&&group.root<asset.node_parents.size()&&asset.node_parents[group.root]&&
             !group.nodes.empty()&&!group.protected_nodes.empty(),"Scale layer requires one complete non-root deform subtree.");
        // A direct root of the deform rig is a skeleton root even if the
        // glTF rig object itself is its parent.
        Need(root->parent_id.has_value(),"Scale layer cannot target a deform skeleton root.");
        std::vector<bool> inside(asset.node_parents.size());
        for(auto n:group.nodes){Need(n<inside.size()&&!inside[n],"Invalid semantic group member.");inside[n]=true;}
        Need(inside[group.root]&&group.nodes.size()+group.protected_nodes.size()==inside.size(),"Incomplete semantic branch/protection.");
        for(auto n:group.protected_nodes)Need(n<inside.size()&&!inside[n],"Invalid semantic branch protection.");
        Need(source.Keys().size()==5&&source.Keys().front().seconds==0&&source.Keys().back().seconds>0&&
             scales.front()==one&&scales.back()==one,"Scale layer requires five exact reviewed phases and neutral loop endpoints.");
        ArtPoseScaleTrack track{group.root,{},ArtPoseScaleInterpolation::Linear,true};
        for(std::size_t i=0;i<5;++i){
            const auto seconds=source.Keys()[i].seconds;
            Need(std::isfinite(seconds)&&(!i||seconds>source.Keys()[i-1].seconds),"Invalid reviewed pose clock.");
            const float phase=float(i)*.25F;
            Need(std::abs(seconds-source.Keys().back().seconds*phase)<=1e-6F*std::max(1.F,source.Keys().back().seconds),
                 "Reviewed pose clock differs from exact normalized five samples.");
            track.keys.push_back({phase,scales[i]});
        }
        NativeArtPoseScale component;
        Need(component.Bind(asset.node_parents,std::array{track},group.protected_nodes),"Scale layer branch, keys or .75..1.25 limits refused.");
        Evaluation out;out.group_id=group.id;out.root_bone_id=root->id;out.scales=scales;
        for(std::size_t i=0;i<5;++i){
            const auto& base=source.Keys()[i];auto& f=out.frames[i];f=base;
            const bool active=scales[i]!=one;
            const auto applied=component.Apply(f.pose,float(i)*.25F,1.F,[&](std::span<const CharacterMatrix> proposal){
                for(auto n:group.protected_nodes)if(proposal[n]!=base.pose[n])return false;
                const auto topology=MeasureArtPoseSkinTopology(asset,base.pose,proposal);
                return topology&&topology->Accepted();
            });
            Need(applied==(active?ArtPoseScaleResult::Applied:ArtPoseScaleResult::Unchanged),"Scale layer skin topology or pose guard refused.");
            for(auto n:group.protected_nodes)Need(f.pose[n]==base.pose[n],"Scale layer modified unrelated pose.");
            std::size_t affected=0,unaffected=0,moved=0;
            for(auto& row:f.skin){
                const auto& vertices=asset.vertex_streams.at(row.stream);const auto& skin=asset.skins.at(row.skin);
                Need(vertices.size()==row.positions.size(),"Scale layer skin stream mismatch.");
                for(std::size_t j=0;j<vertices.size();++j){
                    const auto& v=vertices[j];bool related=false;
                    for(std::size_t k=0;k<v.weights.size();++k)if(v.weights[k]>0){
                        Need(v.joints[k]<skin.size()&&skin[v.joints[k]].node<inside.size(),"Scale layer skin joint outside palette.");
                        related=related||inside[skin[v.joints[k]].node];
                    }
                    auto point=SkinPosition(v,skin,f.pose);Need(point.has_value(),"Scale layer actual skin calculation failed.");RequireFinite(*point);
                    if(related){++affected;if(*point!=row.positions[j])++moved;}
                    else {++unaffected;Need(*point==row.positions[j],"Scale layer changed unrelated skinned vertex.");}
                    if(!active)Need(*point==row.positions[j],"Neutral scale did not retain exact native skin.");
                    row.positions[j]=*point;
                }
            }
            Need(affected>0&&unaffected>0&&(!active||moved>0),"Scale layer needs actual nontrivial isolated branch skin.");
            if(i==0){out.affected_vertices=affected;out.unaffected_vertices=unaffected;}
            else Need(affected==out.affected_vertices&&unaffected==out.unaffected_vertices,"Scale layer skin ownership changed across keys.");
            out.changed_frames+=active;
        }
        Need(out.frames.front().pose==source.Keys().front().pose&&out.frames.back().pose==source.Keys().back().pose,
             "Scale layer changed neutral endpoint poses.");
        out.bounds=Bounds(source,out);error.clear();return out;
    }catch(const std::exception& e){error=e.what();return {};}
}
std::optional<std::string> NativeGenericDisplayScaleDraft::SaveAs(
    const fs::path& p,std::string_view group,const Scales& scales,std::string& error)const{
    try{
        Need(LayerPath(p,project_)&&fs::symlink_status(p).type()==fs::file_type::not_found,
             "Choose a fresh canonical standalone .fate-display-scale.json outside the reviewed Project.");
        if(!Current(error))return {};
        auto e=Evaluate(group,scales,error);if(!e)return {};
        Need(e->changed_frames>0,"Save requires an actual non-neutral artist scale key.");
        const auto bytes=Encode(*owner_,*e);Need(bytes.size()<=max_bytes,"Scale layer draft byte budget exceeded.");
#ifndef __linux__
        error="Exclusive local scale layer publication is currently supported on Linux trusted local filesystems only.";
        return {};
#else
        // Both source and destination must be trusted quiescent local paths.
        // The private stage and identity-checked cleanup protect ordinary
        // cooperating writers; this is not a hostile concurrent-path sandbox.
        auto pending=p;pending+=".pending";
        ScaleSlot slot;slot.Create(pending);slot.Write(bytes);
        Need(Read(slot.file)==bytes&&slot.OwnedFile(),"Staged scale layer bytes or ownership mismatch.");
        if(!Current(error))return {};
        Need(LayerPath(p,project_)&&slot.OwnedFile(),"Scale layer destination or stage changed.");
        fs::create_hard_link(slot.file,p); // atomic no replace; no fallback
        // Once published, never delete the visible result, including on final
        // validation failure. Disarm staging entry only after owned unlink.
        try{
            Need(slot.UnlinkOwned(),"Could not release owned scale layer staging link.");
            Need(Read(p)==bytes,"Published scale layer bytes mismatch.");
            if(!Current(error))throw std::runtime_error(error);
        }catch(const std::exception& failure){
            error="Unsigned scale layer published but final validation failed; destination retained. "+std::string(failure.what());return {};
        }
        error.clear();return Hash(bytes);
#endif
    }catch(const std::exception& e){error=e.what();return {};}
}
std::optional<NativeGenericDisplayScaleDraft::Evaluation> NativeGenericDisplayScaleDraft::OpenSaved(
    const fs::path& p,std::string_view digest,std::string& error)const{
    try{
        Need(LayerPath(p,project_),"Open a canonical standalone scale layer outside the reviewed Project.");
        if(!Current(error))return {};
        const auto bytes=Read(p);Need(Hash(bytes)==digest,"Unsigned scale layer digest mismatch.");
        const auto j=J::parse(bytes);Need(j.is_object()&&j.at("keys").is_array()&&j.at("keys").size()==5,"Invalid scale layer keys.");
        Scales scales;
        for(std::size_t i=0;i<5;++i)scales[i]=j.at("keys").at(i).at("scale_xyz").get<V>();
        auto e=Evaluate(j.at("group_id").get<std::string>(),scales,error);if(!e)return {};
        // Exact canonical reproduction rejects duplicate/unknown fields,
        // altered source/root/clock/schema/flags and foreign review data.
        Need(e->changed_frames>0&&Encode(*owner_,*e)==bytes,"Unsigned scale layer source, canonical fields or clock mismatch.");
        if(!Current(error))return {};
        error.clear();return e;
    }catch(const std::exception& e){error=e.what();return {};}
}
