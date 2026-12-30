#include "native_original_character_cook.h"
#include <picosha2.h>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>

namespace {
std::string Read(const char* path) {
    std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>{f},{}};
}
bool SameImage(const CharacterImage& a,const CharacterImage& b) {
    return a.name==b.name&&a.media_type==b.media_type&&a.encoded==b.encoded;
}
bool SameTexture(const CharacterTexture& a,const CharacterTexture& b) {
    return a.image==b.image&&a.wrap_s==b.wrap_s&&a.wrap_t==b.wrap_t&&a.min_filter==b.min_filter&&a.mag_filter==b.mag_filter;
}
bool HasBaseRevision(const SkinnedCharacter& a,const SkinnedCharacter& b,const std::string& png,bool cooked=false) {
    if(b.images.size()!=a.images.size()+1||b.textures.size()!=a.textures.size()+1||a.materials.size()!=b.materials.size()||
       !std::equal(a.images.begin(),a.images.end(),b.images.begin(),SameImage)||
       !std::equal(a.textures.begin(),a.textures.end(),b.textures.begin(),SameTexture))return false;
    const auto& image=b.images.back();
    if(image.media_type!="image/png"||image.encoded.size()!=png.size()||
       !std::equal(image.encoded.begin(),image.encoded.end(),png.begin(),[](auto a,auto b){return a==static_cast<std::uint8_t>(b);})||
       b.textures.back().image!=a.images.size())return false;
    unsigned targets=0;
    for(std::size_t i=0;i<a.materials.size();++i) {
        const auto& m=a.materials[i];const auto& n=b.materials[i];
        if(m.name!=n.name||m.base_color!=n.base_color||m.base_texcoord!=n.base_texcoord)return false;
        // The existing original GLB Cook explicitly converts only physical
        // body alpha to MASK .5; this is not a pigment mutation.
        if(cooked&&m.name=="Fate_BaseBody_Neutral") {
            if(n.alpha!=CharacterMaterial::Alpha::Mask||n.alpha_cutoff!=.5F)return false;
        } else if(m.alpha!=n.alpha||m.alpha_cutoff!=n.alpha_cutoff)return false;
        if(m.name=="Fate_Head_Skin") {
            if(n.base_texture!=a.textures.size()||n.alpha!=CharacterMaterial::Alpha::Opaque)return false;
            ++targets;
        } else if(m.base_texture!=n.base_texture)return false;
    }
    return targets==1;
}
bool SameGeometry(const SkinnedCharacter& a,const SkinnedCharacter& b) {
    if(a.node_names!=b.node_names||a.node_parents!=b.node_parents||a.bind_local!=b.bind_local||
       a.bind_world!=b.bind_world||a.skins.size()!=b.skins.size()||a.vertex_streams.size()!=b.vertex_streams.size()||
       a.morph_delta_streams!=b.morph_delta_streams||a.primitives.size()!=b.primitives.size()||
       a.expressions.size()!=b.expressions.size())return false;
    for(std::size_t i=0;i<a.skins.size();++i) {
        const auto& s=a.skins[i];const auto& t=b.skins[i];
        if(s.size()!=t.size())return false;
        for(std::size_t j=0;j<s.size();++j)if(s[j].node!=t[j].node||s[j].inverse_bind!=t[j].inverse_bind)return false;
    }
    for(std::size_t i=0;i<a.vertex_streams.size();++i) {
        const auto& s=a.vertex_streams[i];const auto& t=b.vertex_streams[i];
        if(s.size()!=t.size())return false;
        for(std::size_t j=0;j<s.size();++j) {
            const auto& u=s[j];const auto& v=t[j];
            if(u.position!=v.position||u.normal!=v.normal||u.uv0!=v.uv0||u.joints!=v.joints||u.weights!=v.weights||
               u.outline_vertex_alpha!=v.outline_vertex_alpha||u.shadow_bias!=v.shadow_bias)return false;
        }
    }
    for(std::size_t i=0;i<a.primitives.size();++i) {
        const auto& p=a.primitives[i];const auto& q=b.primitives[i];
        if(p.indices!=q.indices||p.node!=q.node||p.skin!=q.skin||p.mesh!=q.mesh||p.material!=q.material||
           p.vertex_stream!=q.vertex_stream||p.morph_targets.size()!=q.morph_targets.size())return false;
        for(std::size_t j=0;j<p.morph_targets.size();++j) {
            const auto& s=p.morph_targets[j];const auto& t=q.morph_targets[j];
            if(s.name!=t.name||s.position!=t.position||s.normal!=t.normal||s.tangent!=t.tangent||
               s.default_weight!=t.default_weight)return false;
        }
    }
    for(std::size_t i=0;i<a.expressions.size();++i) {
        const auto& s=a.expressions[i];const auto& t=b.expressions[i];
        if(s.id!=t.id||s.binary!=t.binary||s.binds.size()!=t.binds.size())return false;
        for(std::size_t j=0;j<s.binds.size();++j)
            if(s.binds[j].mesh!=t.binds[j].mesh||s.binds[j].target!=t.binds[j].target||s.binds[j].weight!=t.binds[j].weight)return false;
    }
    return true;
}
}
int main(int argc,char** argv) {
    if(argc!=4)return 1;
    const auto old_raw=Read(argv[1]),new_raw=Read(argv[2]),png=Read(argv[3]);std::string error;
    auto old=LoadSkinnedCharacterBytes(old_raw,error),candidate=LoadSkinnedCharacterBytes(new_raw,error);
    if(!old||!candidate){std::cerr<<error<<'\n';return 2;}
    if(!HasBaseRevision(*old,*candidate,png)||!SameGeometry(*old,*candidate))return 3;
    NativeProject project;project.character=std::make_shared<const SkinnedCharacter>(*candidate);
    project.character_runtime_sha256=picosha2::hash256_hex_string(new_raw.begin(),new_raw.end());
    auto cooked=CookOriginalCharacterGlb(project,new_raw,error);
    if(!cooked){std::cerr<<error<<'\n';return 4;}
    auto reload=LoadSkinnedCharacterBytes(cooked->glb,error);
    if(!reload||!HasBaseRevision(*old,*reload,png,true)||reload->expressions.size()!=candidate->expressions.size()){
        std::cerr<<error<<'\n';return 5;
    }
    std::cout<<"Native original GLB load preserved the rig, UV0, geometry, expressions and all prior image/material streams; new exact approved PNG bound to HeadSkin and retained through original GLB Cook/reload. No Project signing or GPU visual claim.\n";
    return 0;
}
