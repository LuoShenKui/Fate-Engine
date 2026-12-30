#include "native_reviewed_base_color.h"
#include "native_edit_session.h"
#include "native_project_files.h"
#include <json.hpp>
#include <picosha2.h>
#include <algorithm>
#include <filesystem>
#include <stdexcept>

namespace {
using J=nlohmann::json;
namespace fs=std::filesystem;
void Need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::string Hash(std::string_view s){return picosha2::hash256_hex_string(s.begin(),s.end());}
std::uint32_t U32(std::string_view s,std::size_t i){
    Need(i<=s.size()&&s.size()-i>=4,"Truncated GLB");
    return std::uint32_t(static_cast<unsigned char>(s[i]))|
        std::uint32_t(static_cast<unsigned char>(s[i+1]))<<8|
        std::uint32_t(static_cast<unsigned char>(s[i+2]))<<16|
        std::uint32_t(static_cast<unsigned char>(s[i+3]))<<24;
}
struct Glb {
    J doc;std::string_view bin;
    explicit Glb(std::string_view s){
        Need(s.size()>=28&&s.size()<=64U*1024U*1024U&&s.substr(0,4)=="glTF"&&U32(s,4)==2&&U32(s,8)==s.size(),
             "Invalid reviewed GLB envelope");
        auto n=U32(s,12);Need(n%4==0&&n<=s.size()-28&&U32(s,16)==0x4e4f534a,"Invalid JSON GLB chunk");
        doc=J::parse(s.substr(20,n));auto b=U32(s,20+n);
        Need(b%4==0&&b==s.size()-28-n&&U32(s,24+n)==0x004e4942,"Invalid BIN GLB chunk");
        bin=s.substr(28+n,b);Need(doc.at("buffers").size()==1&&
            !doc.at("buffers")[0].contains("uri"),"Expected one embedded GLB buffer");
        auto declared=doc.at("buffers")[0].at("byteLength").get<std::size_t>();
        Need(declared<=bin.size()&&bin.size()-declared<=3,"Invalid BIN padding");
    }
};
fs::path Local(const fs::path& root,const fs::path& ref){
    Need(!ref.empty()&&!ref.has_root_path()&&std::ranges::none_of(ref,[](const auto& c){return c=="."||c==".."||c.empty();}),
        "Expected portable Project-local asset path");
    auto file=(root/ref).lexically_normal();
    Need(fs::canonical(file)==file&&fs::is_regular_file(fs::symlink_status(file)),"Reviewed asset must be an ordinary local file");
    const auto relative=file.lexically_relative(root);
    Need(!relative.empty()&&*relative.begin()!="..","Reviewed asset escaped Project");
    return file;
}
std::string Text(const fs::path& p){auto s=p.generic_u8string();return {s.begin(),s.end()};}
std::string Read(const fs::path& p,std::size_t limit){
    Need(fs::file_size(p)>0&&fs::file_size(p)<=limit,"Reviewed asset exceeds bounded read");
    return ReadNativeSourceFile(p);
}
const CharacterMaterial& Face(const NativeProject& p){
    Need(bool(p.character),"Missing reviewed character");
    auto it=std::ranges::find(p.character->materials,std::string("Fate_Head_Skin"),&CharacterMaterial::name);
    Need(it!=p.character->materials.end()&&it->semantic=="Skin"&&it->region=="Face"&&it->face_field&&
        !it->face_field->uv_rect&&it->alpha==CharacterMaterial::Alpha::Opaque,"Expected full UV0 signed opaque Skin/Face slot");
    return *it;
}
std::string ImageHash(const SkinnedCharacter& c,std::size_t i){
    const auto& b=c.images.at(i).encoded;return Hash({reinterpret_cast<const char*>(b.data()),b.size()});
}
bool PreservedFace(const NativeProject& p,const NativeProject& q,std::string_view base,std::string_view field){
    if(!p.character||!q.character||p.character_material_sha256!=q.character_material_sha256||
       p.character_identity_sha256!=q.character_identity_sha256||p.character_motion_sha256!=q.character_motion_sha256||
       p.character_position!=q.character_position||p.character_binds_player!=q.character_binds_player||
       p.scene_runtime_sha256!=q.scene_runtime_sha256||p.recipe_sha256!=q.recipe_sha256)return false;
    const auto& a=*p.character;const auto& b=*q.character;
    const auto& x=Face(p);const auto& y=Face(q);
    if(!y.base_texture||y.base_texcoord!=0||x.base_color!=y.base_color||x.alpha_cutoff!=y.alpha_cutoff||
       x.face_field->head!=y.face_field->head||x.face_field->parameters!=y.face_field->parameters||
       x.face_field->shadow_fill_luma!=y.face_field->shadow_fill_luma||
       x.face_field->painted_shadow!=y.face_field->painted_shadow||
       ImageHash(a,x.face_field->image)!=field||ImageHash(b,y.face_field->image)!=field||
       ImageHash(b,b.textures.at(*y.base_texture).image)!=base)return false;
    if(a.node_names!=b.node_names||a.node_parents!=b.node_parents||a.bind_local!=b.bind_local||
       a.bind_world!=b.bind_world||a.skins.size()!=b.skins.size()||a.vertex_streams.size()!=b.vertex_streams.size()||
       a.morph_delta_streams!=b.morph_delta_streams||a.primitives.size()!=b.primitives.size()||
       a.expressions.size()!=b.expressions.size()||a.materials.size()!=b.materials.size())return false;
    for(std::size_t i=0;i<a.skins.size();++i){
        const auto& s=a.skins[i];const auto& t=b.skins[i];if(s.size()!=t.size())return false;
        for(std::size_t j=0;j<s.size();++j)if(s[j].node!=t[j].node||s[j].inverse_bind!=t[j].inverse_bind)return false;
    }
    for(std::size_t i=0;i<a.vertex_streams.size();++i){
        const auto& s=a.vertex_streams[i];const auto& t=b.vertex_streams[i];if(s.size()!=t.size())return false;
        for(std::size_t j=0;j<s.size();++j){const auto& u=s[j];const auto& v=t[j];
            if(u.position!=v.position||u.normal!=v.normal||u.uv0!=v.uv0||u.joints!=v.joints||u.weights!=v.weights||
               u.outline_vertex_alpha!=v.outline_vertex_alpha||u.shadow_bias!=v.shadow_bias)return false;}
    }
    for(std::size_t i=0;i<a.primitives.size();++i){
        const auto& s=a.primitives[i];const auto& t=b.primitives[i];
        if(s.node!=t.node||s.skin!=t.skin||s.mesh!=t.mesh||s.material!=t.material||s.indices!=t.indices||
           s.vertex_stream!=t.vertex_stream||s.morph_targets.size()!=t.morph_targets.size())return false;
        for(std::size_t j=0;j<s.morph_targets.size();++j){const auto& u=s.morph_targets[j];const auto& v=t.morph_targets[j];
            if(u.name!=v.name||u.default_weight!=v.default_weight||u.position!=v.position||u.normal!=v.normal||u.tangent!=v.tangent)return false;}
    }
    for(std::size_t i=0;i<a.expressions.size();++i){const auto& s=a.expressions[i];const auto& t=b.expressions[i];
        if(s.id!=t.id||s.binary!=t.binary||s.binds.size()!=t.binds.size())return false;
        for(std::size_t j=0;j<s.binds.size();++j)if(s.binds[j].mesh!=t.binds[j].mesh||s.binds[j].target!=t.binds[j].target||
            s.binds[j].weight!=t.binds[j].weight)return false;
    }
    // The external reviewed Face field index shifts when the new embedded
    // image precedes it; compare bytes, not absolute image index.
    for(const auto& img:a.images){
        if(std::ranges::none_of(b.images,[&](const auto& v){return v.name==img.name&&v.media_type==img.media_type&&v.encoded==img.encoded;}))return false;
    }
    for(std::size_t i=0;i<a.materials.size();++i){const auto& s=a.materials[i];const auto& t=b.materials[i];
        if(s.name!=t.name||s.semantic!=t.semantic||s.region!=t.region||s.base_color!=t.base_color||s.alpha!=t.alpha||
           s.alpha_cutoff!=t.alpha_cutoff||s.texture_palette!=t.texture_palette)return false;
        if(s.name!="Fate_Head_Skin"){
            if(bool(s.base_texture)!=bool(t.base_texture))return false;
            if(s.base_texture&&ImageHash(a,a.textures.at(*s.base_texture).image)!=ImageHash(b,b.textures.at(*t.base_texture).image))return false;
        }
    }
    return true;
}
}

bool ValidateReviewedOriginalBaseColorDelta(std::string_view original,std::string_view candidate,
    std::string_view png_sha256,std::string& error){
    try{
        Glb a(original),b(candidate);auto d=b.doc;
        Need(b.bin.starts_with(a.bin),"Reviewed base revision changed original binary streams");
        auto& mats=a.doc.at("materials");
        auto it=std::ranges::find_if(mats,[](const auto& m){return m.value("name","")=="Fate_Head_Skin";});
        Need(it!=mats.end()&&std::ranges::count_if(mats,[](const auto& m){return m.value("name","")=="Fate_Head_Skin";})==1,
             "Expected unique canonical HeadSkin");
        auto si=static_cast<std::size_t>(std::distance(mats.begin(),it));
        Need(it->value("alphaMode","OPAQUE")=="OPAQUE","Opaque HeadSkin required");
        unsigned owners=0;
        for(const auto& mesh:a.doc.at("meshes"))for(const auto& p:mesh.at("primitives"))
            if(p.value("material",std::size_t(-1))==si){++owners;Need(p.at("attributes").contains("TEXCOORD_0"),"HeadSkin UV0 missing");}
        Need(owners==1,"Shared HeadSkin slot rejected");
        auto vi=a.doc.at("bufferViews").size(),ii=a.doc.value("images",J::array()).size(),ti=a.doc.value("textures",J::array()).size();
        Need(d.at("bufferViews").size()==vi+1&&d.at("images").size()==ii+1&&d.at("textures").size()==ti+1,
            "Expected one appended image, texture and bufferView");
        auto view=d.at("bufferViews").back();auto size=view.at("byteLength").get<std::size_t>();
        Need(view==J{{"buffer",0},{"byteOffset",a.bin.size()},{"byteLength",size}}&&size>0&&size<=32U*1024U*1024U&&
             size<=b.bin.size()-a.bin.size()&&b.bin.size()-a.bin.size()-size<=3,"Appended image buffer bounds mismatch");
        auto png=b.bin.substr(a.bin.size(),size);Need(png.starts_with("\x89PNG\r\n\x1a\n")&&Hash(png)==png_sha256,
            "Exact reviewed PNG bytes mismatch");
        auto image=d.at("images").back();
        Need(image==J{{"name","Fate_Head_Skin_ReviewedBase_"+std::string(png_sha256.substr(0,16))},
            {"bufferView",vi},{"mimeType","image/png"}},"Unexpected appended image metadata");
        auto& pbr=d.at("materials").at(si).at("pbrMetallicRoughness");
        Need(pbr.at("baseColorTexture")==J{{"index",ti},{"texCoord",0}},"New canonical UV0 material binding mismatch");
        J texture={{"source",ii}};
        auto original_pbr=it->value("pbrMetallicRoughness",J::object());
        if(original_pbr.contains("baseColorTexture")){
            auto old=original_pbr.at("baseColorTexture");Need(old.value("texCoord",0)==0&&!old.contains("extensions"),"Unsupported prior base texture");
            auto tex=a.doc.at("textures").at(old.at("index").get<std::size_t>());if(tex.contains("sampler"))texture["sampler"]=tex.at("sampler");
            pbr["baseColorTexture"]=old;
        }else pbr.erase("baseColorTexture");
        Need(d.at("textures").back()==texture,"Existing base sampler changed");
        if(!it->contains("pbrMetallicRoughness"))d.at("materials").at(si).erase("pbrMetallicRoughness");
        d.at("bufferViews").erase(vi);d.at("images").erase(ii);d.at("textures").erase(ti);
        for(auto k:{"images","textures"})if(!a.doc.contains(k)){Need(d.at(k).empty(),"Unexpected original metadata");d.erase(k);}
        Need(d.at("buffers")[0].at("byteLength")==a.bin.size()+size,"New declared buffer size mismatch");
        d.at("buffers")[0]["byteLength"]=a.doc.at("buffers")[0].at("byteLength");
        Need(d==a.doc,"Candidate altered non-target original GLB metadata");
        error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}

std::optional<NativeEditSession> NativeEditSession::BindReviewedOriginalBaseColorAsset(
    const fs::path& manifest,std::string_view old_sha,std::string_view new_sha,
    std::string_view png_sha,std::string_view field_sha,std::string& error,const DescriptorPreflight& prepare) const{
    try{
        Need(source_&&project_.character&&!IsDirty()&&!project_.empty_scene&&!project_.character_binds_player&&
             project_.additional_actors.empty()&&project_.character->garment_contacts.empty()&&
             project_.character_identity_sha256.empty()&&project_.character_runtime_sha256==old_sha&&
             !project_.character_material_sha256.empty(),"Choose saved editable single original actor; identity re-sign is not automatic");
        auto root=fs::canonical(source_->project_path.parent_path());auto doc=J::parse(source_->project_bytes);
        auto old_manifest=Local(root,fs::u8path(doc.at("character").at("asset_manifest").get<std::string>()));
        auto new_manifest=Local(root,manifest);
        const auto old_mbytes=Read(old_manifest,8U*1024U*1024U),new_mbytes=Read(new_manifest,8U*1024U*1024U);
        auto old_m=J::parse(old_mbytes),new_m=J::parse(new_mbytes);
        Need(old_m.at("asset").at("type")=="CharacterAsset"&&old_m.at("license").at("id")=="Fate-Internal-Original"&&
             old_m.at("license").at("redistribution")==false&&old_m.at("runtime").at("sha256")==old_sha&&
             new_m.at("runtime").at("sha256")==new_sha,"Private original asset manifest required");
        auto old_path=Local(root,old_manifest.parent_path().lexically_relative(root)/fs::u8path(old_m.at("runtime").at("entry").get<std::string>()));
        auto new_path=Local(root,new_manifest.parent_path().lexically_relative(root)/fs::u8path(new_m.at("runtime").at("entry").get<std::string>()));
        auto comparison=new_m;comparison["runtime"]=old_m.at("runtime");
        auto runtime=new_m.at("runtime");runtime["entry"]=old_m.at("runtime").at("entry");runtime["sha256"]=old_sha;
        Need(comparison==old_m&&runtime==old_m.at("runtime"),"Manifest changed original asset identity, license, provenance or runtime contract");
        auto before=Read(old_path,64U*1024U*1024U),after=Read(new_path,64U*1024U*1024U);
        Need(Hash(before)==old_sha&&Hash(after)==new_sha,"Approved old or new GLB SHA mismatch");
        if(!ValidateReviewedOriginalBaseColorDelta(before,after,png_sha,error))return std::nullopt;
        Need(ImageHash(*project_.character,Face(project_).face_field->image)==field_sha,"Approved existing Face field does not match loaded Project");
        doc["character"]["asset_manifest"]=Text(new_manifest.lexically_relative(root));
        return PublishVerifiedDescriptor(doc.dump(2)+'\n',error,[&](const NativeProject& candidate,std::string& diagnostic){
            if(candidate.character_runtime_sha256!=new_sha||!PreservedFace(project_,candidate,png_sha,field_sha)||
               Hash(Read(old_path,64U*1024U*1024U))!=old_sha||Hash(Read(new_path,64U*1024U*1024U))!=new_sha||
               Read(old_manifest,8U*1024U*1024U)!=old_mbytes||Read(new_manifest,8U*1024U*1024U)!=new_mbytes){
                diagnostic="Combined Base/Face revision changed protected actor or source files.";return false;
            }
            return !prepare||prepare(candidate,diagnostic);
        });
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
