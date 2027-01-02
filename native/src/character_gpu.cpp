#include "native_peer_garment_audit.h"
#include "character_gpu.h"
#include "native_generic_multisurface_textured_review.h"
#include "native_owned_physical_garment_contract.h"
#include "character_iris_palette_rgb.h"
#include "static_texture_mips.h"
#include "character_normal_palette.h"
#include "native_art_pose_topology.h"
#include "npr_stencil.h"
#include "native_eye_overlay_stack.h"
#include <bimg/decode.h>
#include <bx/allocator.h>
#include <bx/math.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <limits>
#include <utility>

#ifdef FATE_NATIVE_CHARACTER_SHADERS
#include "fs_character.h"
#include "vs_character.h"
#include "vs_actor_outline.h"
#include "fs_actor_outline.h"
#include "vs_actor_cast_shadow.h"
#include "fs_actor_cast_shadow.h"
#endif

namespace
{
using Vertex=CharacterRasterVertex;

bgfx::IndexBufferHandle UploadCharacterIndices(std::span<const std::uint32_t> indices)
{
    if(indices.empty()||indices.size()>std::numeric_limits<std::uint32_t>::max()/sizeof(std::uint32_t))
        return BGFX_INVALID_HANDLE;
    return bgfx::createIndexBuffer(bgfx::copy(indices.data(),static_cast<std::uint32_t>(indices.size()*sizeof(std::uint32_t))),BGFX_BUFFER_INDEX32);
}

// Build a linear-light downsampled sRGB chain, then preserve the level-zero
// alpha-test coverage approximately at each coarser level. Never touch mip 0.
// Only opted-in alpha-masked Hair slots use this path.
std::vector<std::uint8_t> HairCutoutMips(const void* rgba,int w,int h,std::uint8_t cutoff)
{
    struct Level { std::size_t offset; int width,height; };
    const auto* original = static_cast<const std::uint8_t*>(rgba);
    const auto pixels = static_cast<std::size_t>(w)*h;
    std::vector<std::uint8_t> bytes(original,original+pixels*4);
    std::vector<Level> levels{{0,w,h}};
    for (int sw=w,sh=h; sw>1 || sh>1;)
    {
        const auto dw=std::max(1,sw/2),dh=std::max(1,sh/2);
        const auto start=bytes.size(), previous=levels.back().offset;
        bytes.resize(start+static_cast<std::size_t>(dw)*dh*4);
        bimg::imageRgba8Downsample2x2(bytes.data()+start,sw,sh,1,sw*4,dw*4,bytes.data()+previous,true);
        levels.push_back({start,dw,dh});
        sw=dw;
        sh=dh;
    }

    std::size_t covered=0;
    for (std::size_t i=3;i<pixels*4;i+=4) covered += bytes[i]>=cutoff;
    const double coverage = double(covered)/pixels;
    for (std::size_t level=1;level<levels.size();++level)
    {
        const auto [offset,dw,dh] = levels[level];
        const auto count = static_cast<std::size_t>(dw)*dh;
        const auto wanted = static_cast<std::size_t>(std::lround(coverage*count));
        if (!wanted) continue;
        std::array<std::size_t,256> counts{};
        for (std::size_t i=0;i<count;++i) ++counts[bytes[offset+i*4+3]];
        std::size_t running=0;
        int threshold=255;
        for (;threshold>0;--threshold)
        {
            running += counts[threshold];
            if (running>=wanted) break;
        }
        if (!threshold) continue;
        const auto scale = std::clamp(float(cutoff)/threshold,0.5F,4.F);
        for (std::size_t i=0;i<count;++i)
        {
            auto& a=bytes[offset+i*4+3];
            a=static_cast<std::uint8_t>(std::min(255L,std::lround(a*scale)));
        }
    }
    return bytes;
}

bgfx::TextureHandle UploadImage(std::span<const std::uint8_t> encoded, std::size_t& budget, bool srgb = true,
    std::uint8_t cutout_mip_threshold = 0, bool static_mips = false, bool alpha_weighted = false, bool linear_mask_mips = false, const CharacterTexturePalette* texture_palette=nullptr,
    std::string* diagnostic=nullptr,std::array<std::uint8_t,64>* decode_evidence=nullptr,
    std::array<std::uint8_t,84>* mip_evidence=nullptr)
{
    const auto failed=[&](std::string_view reason){
        if(diagnostic)*diagnostic=reason;
        return bgfx::TextureHandle BGFX_INVALID_HANDLE;
    };
    bx::DefaultAllocator allocator;
    bimg::ImageContainer info{};
    const auto bytes = static_cast<std::uint32_t>(encoded.size());
    if (!bimg::imageParseInfo(&allocator, info, encoded.data(), bytes))
        return failed("bimg imageParseInfo rejected actual encoded image");
    if(!info.m_width || !info.m_height || info.m_width > 4096 || info.m_height > 4096)
        return failed("bimg reported invalid/out-of-budget dimensions");
    const auto size = static_cast<std::size_t>(info.m_width) * info.m_height * 4;
    if (size > budget) return failed("decoded RGBA texture budget exhausted");
    // The only observing caller is the private exact 4x4 base-level
    // fixture. Never collect pixels of ordinary assets or data textures.
    if(decode_evidence&&(!srgb||info.m_width!=4||info.m_height!=4||cutout_mip_threshold||
        static_mips||alpha_weighted||linear_mask_mips||texture_palette))
        return failed("exact 4x4 SRGB base-level decode evidence required");
    if(mip_evidence&&(!srgb||info.m_width!=4||info.m_height!=4||cutout_mip_threshold||
        !static_mips||alpha_weighted||linear_mask_mips||texture_palette||decode_evidence))
        return failed("exact 4x4 SRGB opaque full-chain evidence required");
    auto* rgba = bimg::imageParse(&allocator, encoded.data(), bytes, bimg::TextureFormat::RGBA8);
    if (!rgba) return failed("bimg imageParse RGBA8 rejected actual encoded image");
    bgfx::TextureHandle result = BGFX_INVALID_HANDLE;
    if (rgba->m_size == size && rgba->m_width == info.m_width && rgba->m_height == info.m_height)
    {
        if(texture_palette&&(!srgb||cutout_mip_threshold||static_mips||linear_mask_mips||
           !ApplyCharacterTexturePaletteRgb({static_cast<std::uint8_t*>(rgba->m_data),size},*texture_palette)))
        { bimg::imageFree(rgba);return BGFX_INVALID_HANDLE; }
        const auto flags = srgb ? BGFX_TEXTURE_SRGB : BGFX_TEXTURE_NONE;
        if (linear_mask_mips && (rgba->m_width>1 || rgba->m_height>1))
        {
            if (!srgb)
            {
                const auto chain=LinearMaskMips({static_cast<const std::uint8_t*>(rgba->m_data),size},
                    rgba->m_width,rgba->m_height,budget);
                if (chain)
                {
                    result=bgfx::createTexture2D(rgba->m_width,rgba->m_height,true,1,bgfx::TextureFormat::RGBA8,flags,
                        bgfx::copy(chain->data(),static_cast<std::uint32_t>(chain->size())));
                    if (bgfx::isValid(result)) budget-=chain->size();
                }
            }
        }
        else if (static_mips && (rgba->m_width>1 || rgba->m_height>1))
        {
            const auto chain=StaticSrgbMips({static_cast<const std::uint8_t*>(rgba->m_data),size},
                rgba->m_width,rgba->m_height,budget,alpha_weighted);
            if (chain&&(!mip_evidence||chain->size()==mip_evidence->size()))
            {
                result=bgfx::createTexture2D(rgba->m_width,rgba->m_height,true,1,bgfx::TextureFormat::RGBA8,flags,
                    bgfx::copy(chain->data(),static_cast<std::uint32_t>(chain->size())));
                if (bgfx::isValid(result)){
                    budget-=chain->size();
                    if(mip_evidence)std::ranges::copy(*chain,mip_evidence->begin());
                }
            }
        }
        else if (cutout_mip_threshold && (rgba->m_width>1 || rgba->m_height>1))
        {
            // Full mip chains use under twice the source footprint.
            if (size <= budget/2)
            {
                const auto chain = HairCutoutMips(rgba->m_data,rgba->m_width,rgba->m_height,cutout_mip_threshold);
                result = bgfx::createTexture2D(rgba->m_width,rgba->m_height,true,1,bgfx::TextureFormat::RGBA8,flags,
                    bgfx::copy(chain.data(),static_cast<std::uint32_t>(chain.size())));
                if (bgfx::isValid(result)) budget -= chain.size();
            }
        }
        else
        {
            result = bgfx::createTexture2D(rgba->m_width,rgba->m_height,false,1,bgfx::TextureFormat::RGBA8,flags,
                bgfx::copy(rgba->m_data,rgba->m_size));
            if (bgfx::isValid(result)) budget -= size;
        }
    }
    if(diagnostic&&!bgfx::isValid(result)){
        *diagnostic="actual RGBA8 decode/upload refused; info="+std::to_string(info.m_width)+"x"+std::to_string(info.m_height)+
            ",decoded="+std::to_string(rgba->m_width)+"x"+std::to_string(rgba->m_height)+
            ",bytes="+std::to_string(rgba->m_size)+",expected="+std::to_string(size)+
            (rgba->m_size==size&&rgba->m_width==info.m_width&&rgba->m_height==info.m_height?
                ",stage=bgfx texture creation":",stage=bimg decoded shape/size mismatch");
    }
    if(decode_evidence&&bgfx::isValid(result))
        std::copy_n(static_cast<const std::uint8_t*>(rgba->m_data),decode_evidence->size(),decode_evidence->begin());
    bimg::imageFree(rgba);
    return result;
}

// Morph keys use decoded delta identity and weight, not the material split.
// The same source stream can legitimately have different primitive deltas.
struct DeformedTerm
{
    std::optional<std::uint32_t> position,normal;
    float weight;
    bool operator==(const DeformedTerm&) const = default;
};
struct DeformedKey
{
    std::uint32_t base,skin;
    std::vector<DeformedTerm> terms;
    bool operator==(const DeformedKey&) const = default;
};
constexpr std::size_t max_expression_terms=12, max_deformed_vertices=65'536;
DeformedKey MakeDeformedKey(const SkinnedPrimitive& p,std::span<const float> weights)
{
    DeformedKey key{p.vertex_stream,p.skin,{}};
    for (std::size_t i=0;i<weights.size();++i)
        if (weights[i]!=0.F)
        {
            const auto& target=p.morph_targets[i];
            key.terms.push_back({target.position,target.normal,weights[i]});
        }
    return key;
}
std::optional<std::vector<Vertex>> DeformedVertices(const SkinnedCharacter& asset,
    const SkinnedPrimitive& p,std::span<const float> weights,std::span<const CharacterMatrix> world,
    std::span<const CharacterJointNormalBasis> normal_palette)
{
    std::vector<Vertex> buffer(asset.vertex_streams[p.vertex_stream].size());
    for (std::size_t i=0;i<buffer.size();++i)
    {
        const auto in=BlendCharacterVertex(asset,p,i,weights);
        if (!in) return std::nullopt;
        const auto posed=SkinPosition(*in,asset.skins[p.skin],world);
        if (!posed || !SkinCharacterNormal(*in,normal_palette,buffer[i].normal)) return std::nullopt;
        buffer[i].position=*posed;
        buffer[i].uv=in->uv0.value_or(std::array{0.F,0.F});
        buffer[i].outline_vertex_alpha=in->outline_vertex_alpha;
        buffer[i].shadow_bias=in->shadow_bias;
    }
    return buffer;
}

}

bgfx::TextureHandle UploadSceneSrgb(std::span<const std::uint8_t> encoded,std::size_t& budget,bool mipmaps,bool alpha_weighted)
{
    return UploadImage(encoded,budget,true,0,mipmaps,alpha_weighted);
}

CharacterGpu::~CharacterGpu()
{
    for (const auto& d : draws_) if (bgfx::isValid(d.index)) bgfx::destroy(d.index);
    for (auto h : streams_) if (bgfx::isValid(h)) bgfx::destroy(h);
    for (auto h : expression_streams_) if (bgfx::isValid(h)) bgfx::destroy(h);
    for (auto h : images_) if (bgfx::isValid(h)) bgfx::destroy(h);
    for (auto h : reviewed_opaque_mip_images_) if (bgfx::isValid(h)) bgfx::destroy(h);
    for (const auto& m : hair_cutout_textures_) if (bgfx::isValid(m.handle)) bgfx::destroy(m.handle);
    for (auto h : mask_images_) if (bgfx::isValid(h)) bgfx::destroy(h);
    for (auto h : mip_hair_mask_images_) if (bgfx::isValid(h)) bgfx::destroy(h);
    for (auto u : {hair_sampler_,hair_band_,hair_art_,view_,hard_depth_sampler_,face_reveal_,face_sampler_,face_field_,face_paint_,face_uv_rect_,face_right_,face_forward_,outline_viewport_,outline_light_,outline_ink_,camera_correction_,impact_,shadow_bias_,ink_sampler_,ink_params_,ink_tint_,ramp_normal_guide_,static_face_key_,static_face_tint_}) if (bgfx::isValid(u)) bgfx::destroy(u);
    if (bgfx::isValid(white_)) bgfx::destroy(white_);
    if (bgfx::isValid(program_)) bgfx::destroy(program_);
    if (bgfx::isValid(outline_program_)) bgfx::destroy(outline_program_);
    if (bgfx::isValid(cast_program_)) bgfx::destroy(cast_program_);
    if (bgfx::isValid(cast_options_)) bgfx::destroy(cast_options_);
    if (bgfx::isValid(sampler_)) bgfx::destroy(sampler_);
    if (bgfx::isValid(options_)) bgfx::destroy(options_);
}

bool CharacterGpu::InitializePrograms()
{
#ifndef FATE_NATIVE_CHARACTER_SHADERS
    return false;
#else
    const auto outline_vs = bgfx::createShader(bgfx::makeRef(vs_actor_outline,sizeof(vs_actor_outline)));
    const auto outline_fs = bgfx::createShader(bgfx::makeRef(fs_actor_outline,sizeof(fs_actor_outline)));
    if (!bgfx::isValid(outline_vs) || !bgfx::isValid(outline_fs))
    {
        if (bgfx::isValid(outline_vs)) bgfx::destroy(outline_vs);
        if (bgfx::isValid(outline_fs)) bgfx::destroy(outline_fs);
        return false;
    }
    outline_program_ = bgfx::createProgram(outline_vs,outline_fs,true);
    outline_viewport_ = bgfx::createUniform("u_actorOutlineViewport",bgfx::UniformType::Vec4);
    outline_light_ = bgfx::createUniform("u_actorOutlineLight",bgfx::UniformType::Vec4);
    outline_ink_ = bgfx::createUniform("u_actorOutlineInk",bgfx::UniformType::Vec4);
    if (!bgfx::isValid(outline_program_)) return false;
    const auto vs = bgfx::createShader(bgfx::makeRef(vs_character, sizeof(vs_character)));
    const auto fs = bgfx::createShader(bgfx::makeRef(fs_character, sizeof(fs_character)));
    if (!bgfx::isValid(vs) || !bgfx::isValid(fs))
    {
        if (bgfx::isValid(vs)) bgfx::destroy(vs);
        if (bgfx::isValid(fs)) bgfx::destroy(fs);
        return false;
    }
    program_ = bgfx::createProgram(vs, fs, true);
    const auto cvs=bgfx::createShader(bgfx::makeRef(vs_actor_cast_shadow,sizeof(vs_actor_cast_shadow)));
    const auto cfs=bgfx::createShader(bgfx::makeRef(fs_actor_cast_shadow,sizeof(fs_actor_cast_shadow)));
    // An unsupported optional cast pass must not invalidate old character color.
    if (bgfx::isValid(cvs) && bgfx::isValid(cfs))
        cast_program_=bgfx::createProgram(cvs,cfs,true);
    else
    {
        if (bgfx::isValid(cvs)) bgfx::destroy(cvs);
        if (bgfx::isValid(cfs)) bgfx::destroy(cfs);
    }
    cast_options_=bgfx::createUniform("u_actorCastOptions",bgfx::UniformType::Vec4);
    sampler_ = bgfx::createUniform("s_characterBase",bgfx::UniformType::Sampler);
    impact_ = bgfx::createUniform("u_characterImpact",bgfx::UniformType::Vec4);
    shadow_bias_ = bgfx::createUniform("u_characterShadowBias",bgfx::UniformType::Vec4);
    ramp_normal_guide_=bgfx::createUniform("u_characterRampNormalGuide",bgfx::UniformType::Vec4);
    static_face_key_=bgfx::createUniform("u_staticFaceOwnershipKey",bgfx::UniformType::Vec4);
    static_face_tint_=bgfx::createUniform("u_staticFaceOwnershipTint",bgfx::UniformType::Vec4);
    options_ = bgfx::createUniform("u_characterOptions",bgfx::UniformType::Vec4);
    camera_correction_ = bgfx::createUniform("u_cameraCorrection",bgfx::UniformType::Vec4,4);
    hair_sampler_ = bgfx::createUniform("s_characterHair",bgfx::UniformType::Sampler);
    hair_band_ = bgfx::createUniform("u_characterHairBand",bgfx::UniformType::Vec4);
    hair_art_ = bgfx::createUniform("u_characterHairArt",bgfx::UniformType::Vec4);
    view_ = bgfx::createUniform("u_characterView",bgfx::UniformType::Vec4);
    hard_depth_sampler_ = bgfx::createUniform("s_characterHardDepth",bgfx::UniformType::Sampler);
    face_reveal_ = bgfx::createUniform("u_characterReveal",bgfx::UniformType::Vec4);
    face_sampler_ = bgfx::createUniform("s_characterFace",bgfx::UniformType::Sampler);
    face_field_ = bgfx::createUniform("u_characterFaceField",bgfx::UniformType::Vec4);
    face_paint_ = bgfx::createUniform("u_characterFacePaint",bgfx::UniformType::Vec4);
    face_uv_rect_ = bgfx::createUniform("u_characterFaceUvRect",bgfx::UniformType::Vec4);
    face_right_ = bgfx::createUniform("u_characterFaceRight",bgfx::UniformType::Vec4);
    face_forward_ = bgfx::createUniform("u_characterFaceForward",bgfx::UniformType::Vec4);
    ink_sampler_=bgfx::createUniform("s_characterInkDistance",bgfx::UniformType::Sampler);
    ink_params_=bgfx::createUniform("u_characterInkParams",bgfx::UniformType::Vec4);
    ink_tint_=bgfx::createUniform("u_characterInkTint",bgfx::UniformType::Vec4);
    constexpr std::uint32_t white = 0xffffffff;
    white_ = bgfx::createTexture2D(1,1,false,1,bgfx::TextureFormat::RGBA8,0,bgfx::copy(&white,4));
    if (!bgfx::isValid(program_) || !bgfx::isValid(sampler_) || !bgfx::isValid(options_) || !bgfx::isValid(white_)) return false;
    for (auto u : {hair_sampler_,hair_band_,hair_art_,view_,hard_depth_sampler_,face_reveal_,face_sampler_,face_field_,face_paint_,face_uv_rect_,face_right_,face_forward_,outline_viewport_,outline_light_,outline_ink_,camera_correction_,impact_,shadow_bias_,ink_sampler_,ink_params_,ink_tint_,ramp_normal_guide_,static_face_key_,static_face_tint_}) if (!bgfx::isValid(u)) return false;
    return true;
#endif
}

bool CharacterGpu::PrepareBaseTexture(const CharacterMaterial* m,const std::vector<CharacterImage>& images,
    const std::vector<CharacterTexture>& textures,std::size_t& budget,bgfx::TextureHandle& texture,std::uint32_t& sampler_flags,std::string* diagnostic)
{
        texture = white_;
        sampler_flags = 0;
        // Opt-in only through an actual immutable verified textured source.
        // No mip inference or cache mutation in any existing public route.
        if(reviewed_opaque_mip_source_){
            const auto& own=*reviewed_opaque_mip_source_;
            const auto& asset=own.Asset();
            if(&images!=&asset.images||&textures!=&asset.textures||asset_!=&asset||!m||!m->base_texture||
                !std::ranges::any_of(asset.materials,[&](const auto& material){return &material==m;})||
                m->alpha!=CharacterMaterial::Alpha::Opaque||m->base_color!=std::array{1.F,1.F,1.F,1.F}||
                m->base_texcoord!=0||m->hair_image||m->face_field||m->hair_cutout_mips||m->hair_mask_mips||
                m->texture_palette||m->authored_base_rgb||m->surface_ink||m->ramp_normal_guide||m->camera_correction||
                m->face_layer!=FaceLayerRole::None||m->eye_overlay_stack||m->eye_catchlight!=0.F||
                m->vertex_shadow_bias_strength!=0.F||*m->base_texture>=textures.size())return false;
            const auto& binding=textures[*m->base_texture];
            if(binding.image>=images.size()||binding.wrap_s!=10497||binding.wrap_t!=10497||binding.mag_filter!=9729||
                (binding.min_filter!=9729&&binding.min_filter!=9987))return false;
            const auto row=std::ranges::find_if(own.TextureOwners(),[&](const auto& x){
                return x.texture_index==*m->base_texture&&x.material==m->name&&x.image_index==binding.image&&
                    x.min_filter==binding.min_filter&&x.mag_filter==binding.mag_filter&&x.wrap_s==binding.wrap_s&&x.wrap_t==binding.wrap_t;
            });
            if(row==own.TextureOwners().end())return false;
            const auto image=binding.image;
            const bool full=binding.min_filter==9987;
            // Only two explicit stock sampler modes currently accepted:
            // 9729 level zero linear and 9987 linear/linear full chain.
            // Both repeat and linear MAG; no hair/palette/material fallback.
            auto& cache=(full?reviewed_opaque_mip_images_:images_).at(image);
            if(reviewed_opaque_mip_evidence_&&(!full||image>=reviewed_opaque_mip_evidence_->size()||
                    images.size()!=reviewed_opaque_mip_evidence_->size()))return false;
            if(!bgfx::isValid(cache))cache=UploadImage(images[image].encoded,budget,true,0,full,false,false,nullptr,diagnostic,nullptr,
                    reviewed_opaque_mip_evidence_?&(*reviewed_opaque_mip_evidence_)[image]:nullptr);
            if(!bgfx::isValid(cache))return false;
            texture=cache;return true;
        }
        if (m && m->base_texture)
        {
            const auto& binding = textures[*m->base_texture];
            // glTF sampler values. This slice allocates only mip level 0.
            if (binding.wrap_s == 33071) sampler_flags |= BGFX_SAMPLER_U_CLAMP;
            if (binding.wrap_s == 33648) sampler_flags |= BGFX_SAMPLER_U_MIRROR;
            if (binding.wrap_t == 33071) sampler_flags |= BGFX_SAMPLER_V_CLAMP;
            if (binding.wrap_t == 33648) sampler_flags |= BGFX_SAMPLER_V_MIRROR;
            if (binding.min_filter == 9728 || binding.min_filter == 9984 || binding.min_filter == 9986)
                sampler_flags |= BGFX_SAMPLER_MIN_POINT;
            if (binding.mag_filter == 9728) sampler_flags |= BGFX_SAMPLER_MAG_POINT;
            const auto image = binding.image;
            if (m->hair_cutout_mips)
            {
                const auto cutoff = static_cast<std::uint8_t>(std::clamp<int>(
                    static_cast<int>(std::ceil(255.F*m->alpha_cutoff/m->base_color[3])),1,254));
                const auto found = std::ranges::find_if(hair_cutout_textures_,[&](const auto& item) {
                    return item.image == image && item.cutoff == cutoff;
                });
                if (found != hair_cutout_textures_.end()) texture = found->handle;
                else
                {
                    texture = UploadImage(images[image].encoded,budget,true,cutoff);
                    if (!bgfx::isValid(texture)) return false;
                    hair_cutout_textures_.push_back({image,cutoff,texture});
                }
                sampler_flags &= ~BGFX_SAMPLER_MIN_POINT;
            }
            else
            {
                if(base_texture_decode_evidence_&&(image>=base_texture_decode_evidence_->size()||
                    images.size()!=base_texture_decode_evidence_->size()))return false;
                if (!bgfx::isValid(images_[image])) images_[image] = UploadImage(images[image].encoded,budget,true,0,false,false,false,m->texture_palette?&*m->texture_palette:nullptr,diagnostic,
                    base_texture_decode_evidence_?&(*base_texture_decode_evidence_)[image]:nullptr);
                if (!bgfx::isValid(images_[image])) return false;
                texture = images_[image];
            }
        }
    return true;
}

bool CharacterGpu::Initialize(const SkinnedCharacter& asset)
{
#ifndef FATE_NATIVE_CHARACTER_SHADERS
    (void)asset;
    return false;
#else
    if (asset_||static_asset_) return false;
    if(reviewed_opaque_mip_source_&&(&reviewed_opaque_mip_source_->Asset()!=&asset||
        !reviewed_opaque_mip_source_->RequiresExternalReview()||reviewed_opaque_mip_source_->TextureOwners().empty()||
        reviewed_opaque_mip_source_->TextureOwners().size()!=asset.primitives.size()||
        base_texture_decode_evidence_||!asset.garment_contacts.empty()||!asset.expressions.empty()||
        !asset.morph_delta_streams.empty()))return false;
    if(reviewed_opaque_mip_evidence_&&!reviewed_opaque_mip_source_)return false;
    std::string stack_error;
    if(!fate::npr::ValidateEyeOverlayStackBindings(asset,stack_error))
    {
        std::fprintf(stderr,"%s\n",stack_error.c_str());
        return false;
    }
    eye_overlay_stacks_=std::ranges::any_of(asset.materials,[](const auto& m){return m.eye_overlay_stack.has_value();});
    asset_ = &asset;
    if(!InitializePrograms())return false;
    images_.resize(asset.images.size(), BGFX_INVALID_HANDLE);
    if(reviewed_opaque_mip_source_)reviewed_opaque_mip_images_.resize(asset.images.size(),BGFX_INVALID_HANDLE);
    mask_images_.resize(asset.images.size(), BGFX_INVALID_HANDLE);
    mip_hair_mask_images_.resize(asset.images.size(), BGFX_INVALID_HANDLE);
    streams_.resize(asset.vertex_streams.size(), BGFX_INVALID_HANDLE);
    bind_points_.resize(asset.vertex_streams.size());
    std::size_t bind_budget=32U*1024U*1024U;
    const auto layout=CharacterRasterVertexLayout();
    std::size_t budget = 256U*1024U*1024U;
    for (std::size_t primitive = 0; primitive < asset.primitives.size(); ++primitive)
    {
        const auto& p = asset.primitives[primitive];
        has_camera_morph_ |= !p.camera_morphs.empty();
        const auto* m = p.material ? &asset.materials[*p.material] : nullptr;
        bgfx::TextureHandle texture;
        std::uint32_t sampler_flags=0;
        if(!PrepareBaseTexture(m,asset.images,asset.textures,budget,texture,sampler_flags))return false;
        auto hair_texture = white_;
        if (m && m->hair_image)
        {
            const auto index = *m->hair_image;
            auto& cache=m->hair_mask_mips ? mip_hair_mask_images_[index] : mask_images_[index];
            if (!bgfx::isValid(cache)) cache=UploadImage(asset.images[index].encoded,budget,false,0,false,false,m->hair_mask_mips);
            if (!bgfx::isValid(cache)) return false;
            hair_texture=cache;
        }
        auto face_texture = white_;
        if (m && m->face_field)
        {
            const auto image = m->face_field->image;
            if (!bgfx::isValid(mask_images_[image])) mask_images_[image] = UploadImage(asset.images[image].encoded,budget,false);
            if (!bgfx::isValid(mask_images_[image])) return false;
            face_texture = mask_images_[image];
        }
        auto ink_texture=white_;
        if(m&&m->surface_ink)
        {
            const auto image=m->surface_ink->image;
            // A dedicated linear data texture, without color-space and mip transforms.
            if(!bgfx::isValid(mask_images_.at(image)))
                mask_images_[image]=UploadImage(asset.images.at(image).encoded,budget,false);
            if(!bgfx::isValid(mask_images_.at(image))) return false;
            ink_texture=mask_images_[image];
        }
        if (!bgfx::isValid(streams_[p.vertex_stream]))
        {
            const auto& stream=asset.vertex_streams[p.vertex_stream];
            streams_[p.vertex_stream] = bgfx::createDynamicVertexBuffer(stream.size(),layout);
            if(stream.size()<=bind_budget/sizeof(CharacterBindPoint))
            {
                auto& points=bind_points_[p.vertex_stream];
                points.reserve(stream.size());
                for(const auto& v:stream)
                {
                    const auto point=MakeCharacterBindPoint(v,asset.skins[p.skin]);
                    if(!point){std::vector<CharacterBindPoint>().swap(points);break;}
                    points.push_back(*point);
                }
                bind_budget-=points.size()*sizeof(CharacterBindPoint);
            }
        }
        if (!bgfx::isValid(streams_[p.vertex_stream])) return false;
        const auto index = UploadCharacterIndices(p.indices);
        if (!bgfx::isValid(index)) return false;
        draws_.push_back({p.vertex_stream, static_cast<std::uint32_t>(p.indices.size()), index, texture,
            m ? m->base_color : std::array{1.F,1.F,1.F,1.F},
            m && m->alpha == CharacterMaterial::Alpha::Mask ? m->alpha_cutoff : -1.F, sampler_flags, m && m->alpha == CharacterMaterial::Alpha::Blend, primitive,{},
            m ? m->semantic : "Generic",m ? m->region : "",m ? m->eye_catchlight : 0.F,hair_texture,m ? m->hair_band : std::array<float,4>{},face_texture,m ? m->face_field : std::nullopt, m ? m->outline_width_scale : 1.F, m && m->use_outline_vertex_alpha, m ? m->camera_correction : std::nullopt, m ? m->face_layer : FaceLayerRole::None,{},
            m ? std::array{m->hair_highlight_tint[0],m->hair_highlight_tint[1],
                m->hair_highlight_tint[2],m->hair_view_response} : std::array{.21F,.33F,.53F,1.F},m && m->hair_mask_mips,m ? m->vertex_shadow_bias_strength : 0.F,ink_texture,m ? m->surface_ink : std::nullopt,m ? m->ramp_normal_guide : std::nullopt,m ? m->eye_overlay_stack : std::nullopt});
    }
    auto has_role=[&](FaceLayerRole role) {
        return std::ranges::any_of(draws_,[&](const Draw& draw){return draw.face_layer==role;});
    };
    face_layers_=has_role(FaceLayerRole::BangsOccluder) && has_role(FaceLayerRole::RevealLine);
    expression_weights_.resize(asset.primitives.size());
    expression_streams_.resize(asset.primitives.size(),BGFX_INVALID_HANDLE);
    // Decode the same authored cutout image once. The collision query samples
    // its level-zero alpha, with the explicitly validated repeat UV convention.
    for (const auto& binding:asset.garment_contacts)
    {
        bx::DefaultAllocator allocator;
        const auto& image=asset.images.at(binding.mask_image);
        bimg::ImageContainer info{};
        if (!bimg::imageParseInfo(&allocator,info,image.encoded.data(),static_cast<std::uint32_t>(image.encoded.size())) ||
            !info.m_width||!info.m_height||info.m_width>4096||info.m_height>4096) return false;
        auto* rgba=bimg::imageParse(&allocator,image.encoded.data(),static_cast<std::uint32_t>(image.encoded.size()),bimg::TextureFormat::RGBA8);
        if (!rgba) return false;
        const std::size_t pixels=std::size_t(info.m_width)*info.m_height;
        const bool valid=rgba->m_size==pixels*4 && rgba->m_width==info.m_width && rgba->m_height==info.m_height;
        if (valid)
        {
            auto& cache=garment_masks_.emplace_back();
            cache.width=info.m_width;cache.height=info.m_height;
            cache.alpha.resize(pixels);
            const auto* bytes=static_cast<const std::uint8_t*>(rgba->m_data);
            for (std::size_t i=0;i<pixels;++i) cache.alpha[i]=bytes[i*4+3];
        }
        bimg::imageFree(rgba);
        if (!valid) return false;
        if(binding.under_layer)
        {
            const auto& outer=asset.images.at(binding.under_layer->mask_image);
            bimg::ImageContainer outer_info{};
            if(!bimg::imageParseInfo(&allocator,outer_info,outer.encoded.data(),static_cast<std::uint32_t>(outer.encoded.size()))||
                !outer_info.m_width||!outer_info.m_height||outer_info.m_width>4096||outer_info.m_height>4096)return false;
            auto* pixels=bimg::imageParse(&allocator,outer.encoded.data(),static_cast<std::uint32_t>(outer.encoded.size()),bimg::TextureFormat::RGBA8);
            if(!pixels)return false;
            auto& cache=garment_masks_.back();
            const std::size_t count=std::size_t(outer_info.m_width)*outer_info.m_height;
            const bool valid_outer=pixels->m_size==count*4&&pixels->m_width==outer_info.m_width&&pixels->m_height==outer_info.m_height;
            if(valid_outer)
            {
                cache.outer_width=outer_info.m_width;cache.outer_height=outer_info.m_height;cache.outer_alpha.resize(count);
                const auto* bytes=static_cast<const std::uint8_t*>(pixels->m_data);
                for(std::size_t i=0;i<count;++i)cache.outer_alpha[i]=bytes[4*i+3];
            }
            bimg::imageFree(pixels);
            if(!valid_outer)return false;
        }
    }
    garment_results_.resize(asset.garment_contacts.size());
    garment_layer_results_.resize(asset.garment_contacts.size());
    garment_hem_results_.resize(asset.garment_contacts.size());
    return !draws_.empty() && Update(asset.bind_world);
#endif
}

bool CharacterGpu::InitializeStaticInspection(const NativeStaticCharacterInspectionAsset& source,std::string& error)
{
    if(reviewed_opaque_mip_source_||reviewed_opaque_mip_evidence_){error="distinct local opaque mip source cannot enter static inspection";return false;}
    const auto fail=[&](std::string reason){error=std::move(reason);return false;};
    if(asset_||static_asset_||source.Surfaces().size()!=3||source.Materials().size()!=3)return fail("static typed surface/program ownership");
    static_asset_=&source;
    if(!InitializePrograms())return fail("actual character shader programs/uniforms/white texture allocation");
    images_.resize(source.Images().size(),BGFX_INVALID_HANDLE);
    streams_.resize(source.Surfaces().size(),BGFX_INVALID_HANDLE);
    const auto layout=CharacterRasterVertexLayout();
    std::size_t budget=256U*1024U*1024U;
    for(std::size_t i=0;i<source.Surfaces().size();++i){
        const auto& s=source.Surfaces()[i];const auto& m=source.Materials().at(s.material);
        bgfx::TextureHandle texture;std::uint32_t sampler_flags=0;
        const auto* caps=bgfx::getCaps();
        const auto prefix="static role="+std::to_string(i)+",vertices="+std::to_string(s.vertices.size())+
            ",indices="+std::to_string(s.indices.size())+",stride="+std::to_string(layout.getStride())+
            ",index32="+std::to_string(bool(caps&&(caps->supported&BGFX_CAPS_INDEX32)))+", ";
        std::string texture_detail;
        if(!PrepareBaseTexture(&m,source.Images(),source.Textures(),budget,texture,sampler_flags,&texture_detail))
            return fail(prefix+"base texture: "+texture_detail);
        if(s.vertices.empty()||s.vertices.size()>std::numeric_limits<std::uint32_t>::max()/sizeof(Vertex))
            return fail(prefix+"vertex size budget");
        std::vector<Vertex> vertices;vertices.reserve(s.vertices.size());
        for(const auto& v:s.vertices)vertices.push_back({v.position,v.normal,v.uv0,1.F,0.F,v.face_ownership});
        streams_[i]=bgfx::createDynamicVertexBuffer(static_cast<std::uint32_t>(vertices.size()),layout);
        if(!bgfx::isValid(streams_[i]))return fail(prefix+"bgfx dynamic vertex buffer allocation");
        bgfx::update(streams_[i],0,bgfx::copy(vertices.data(),static_cast<std::uint32_t>(vertices.size()*sizeof(Vertex))));
        const auto index=UploadCharacterIndices(s.indices);
        if(!bgfx::isValid(index))return fail(prefix+"bgfx uint32 index buffer allocation");
        Draw draw{};
        draw.stream=static_cast<std::uint32_t>(i);draw.count=static_cast<std::uint32_t>(s.indices.size());
        draw.index=index;draw.texture=texture;draw.color=m.base_color;draw.cutoff=-1.F;draw.sampler_flags=sampler_flags;
        draw.primitive=i;draw.semantic=m.semantic;draw.region=m.region;
        draw.hair_texture=draw.face_texture=draw.ink_texture=white_;
        // Opaque eyes retain their original pigment and normal ramp, no
        // invented catchlight/reveal or hull around each separate eyeball.
        draw.outline_width_scale=s.role==NativeStaticCharacterInspectionAsset::Role::Skin?1.F:0.F;
        draws_.push_back(std::move(draw));
    }
    // Deliberately no asset_, current_pose_, pose publication or cast bounds.
    if(draws_.size()!=3)return fail("static actual three draw count");
    error.clear();return true;
}

bool CharacterGpu::SetGarmentSimulation(std::size_t contact,std::span<const std::array<float,3>> positions)
{
    if(!asset_||contact>=asset_->garment_contacts.size()||contact>=garment_masks_.size())return false;
    const auto& binding=asset_->garment_contacts[contact];
    if(!positions.empty())
    {
        if(positions.size()!=asset_->vertex_streams[binding.stream].size())return false;
        for(auto id:binding.garment_indices)
            if(id>=positions.size()||!std::ranges::all_of(positions[id],[](float v){return std::isfinite(v)&&std::abs(v)<100.F;}))return false;
    }
    auto& cache=garment_masks_[contact];
    if(!std::ranges::equal(cache.simulated,positions))
    {
        cache.simulated.assign(positions.begin(),positions.end());++cache.simulation_revision;
    }
    return true;
}

bool CharacterGpu::SupportsOwnedPhysicalGarment(const SkinnedCharacter& asset)
{
    return SupportsOwnedPhysicalGarmentAsset(asset);
}

bool CharacterGpu::CanPublishOwnedPhysicalGarment(std::span<const std::array<float,3>> mapped,
    std::span<const CharacterExpressionAmount> expression) const
{
    if(!asset_||!SupportsOwnedPhysicalGarment(*asset_)||garment_masks_.size()!=1)return false;
    const auto stream=asset_->garment_contacts.front().stream;
    if(mapped.size()!=asset_->vertex_streams[stream].size()||
        !std::ranges::all_of(mapped,[](const auto& p){return std::ranges::all_of(p,[](float x){
            return std::isfinite(x)&&std::abs(x)<100.F;});}))return false;
    const auto mix=BuildExpressionMix(expression);
    if(!mix)return false;
    // An expression stream on a physical garment/body shared stream would
    // bypass the corrected persistent surface in BindGeometry. Reject it,
    // rather than dropping an artist-authored expression.
    for(std::size_t i=0;i<asset_->primitives.size();++i)
        if(asset_->primitives[i].vertex_stream==stream&&
            std::ranges::any_of((*mix)[i],[](float w){return w!=0.F;}))return false;
    return true;
}

std::optional<CharacterGpu::OwnedPhysicalGarmentWitness> CharacterGpu::MeasureOwnedPhysicalGarment(
    std::span<const std::array<float,3>> expected_mapped) const
{
    if(!asset_||!ReadyForTrioMonoDiagnostic()||!SupportsOwnedPhysicalGarment(*asset_)||
        garment_masks_.size()!=1||garment_results_.size()!=1)return std::nullopt;
    const auto& g=asset_->garment_contacts.front();const auto& cache=garment_masks_.front();
    const auto& source=asset_->vertex_streams[g.stream];const auto& solved=garment_results_.front();
    if(expected_mapped.size()!=source.size()||cache.positions.size()!=source.size()||
        cache.normals.size()!=source.size()||!std::ranges::equal(cache.simulated,expected_mapped)||
        !cache.simulation_revision||cache.simulation_revision!=cache.applied_revision||
        cache.hem_requested||solved.remaining_pairs||!std::isfinite(solved.max_displacement)||
        solved.max_displacement<0.F||solved.max_displacement>g.settings.max_displacement)return std::nullopt;
    const auto finite=[](const auto& v){return std::ranges::all_of(v,[](float x){return std::isfinite(x)&&std::abs(x)<100.F;});};
    if(!std::ranges::all_of(cache.positions,finite)||!std::ranges::all_of(cache.normals,finite))return std::nullopt;
    for(const auto& d:draws_)if(d.stream==g.stream&&d.expression_stream)return std::nullopt;
    const auto first=std::ranges::find_if(asset_->primitives,[&](const auto& p){return p.vertex_stream==g.stream&&p.material==g.body_slot;});
    if(first==asset_->primitives.end())return std::nullopt;
    std::vector<std::uint32_t> body;
    for(const auto& p:asset_->primitives)if(p.vertex_stream==g.stream&&p.material==g.body_slot&&p.skin==first->skin)
        body.insert(body.end(),p.indices.begin(),p.indices.end());
    if(body.empty())return std::nullopt;
    // Allocate stream-indexed storage, but every measured corner gets
    // its actual authored UV. Unreferenced slots are never sampled.
    std::vector<fate::npr::ContactUv> uv(source.size());
    const auto copy_uv=[&](auto id){
        if(id>=source.size()||!source[id].uv0||
            !std::ranges::all_of(*source[id].uv0,[](float q){return std::isfinite(q);}))return false;
        uv[id]=*source[id].uv0;return true;
    };
    if(!std::ranges::all_of(body,copy_uv)||!std::ranges::all_of(g.garment_indices,copy_uv))return std::nullopt;
    const fate::npr::GarmentContactMask mask{cache.alpha,cache.width,cache.height,g.mask_cutoff};
    // Independent remeasurement, not trusting the resolver's remaining count.
    // Also widen the audit to all triangles of the exact signed masked body
    // slot. This is a surface intersection test, not containment/collision physics.
    const auto signed_pairs=fate::npr::MeasureGarmentSurfaceContacts(cache.positions,uv,g.body_indices,g.garment_indices,mask);
    const auto full_pairs=fate::npr::MeasureGarmentSurfaceContacts(cache.positions,uv,body,g.garment_indices,mask);
    if(!signed_pairs||!full_pairs||*signed_pairs||*full_pairs)return std::nullopt;
    return OwnedPhysicalGarmentWitness{g.stream,source.size(),g.garment_indices.size()/3,g.body_indices.size()/3,
        body.size()/3,solved,*signed_pairs,*full_pairs,cache.simulation_revision,
        std::make_shared<const std::vector<std::array<float,3>>>(cache.positions)};
}

std::optional<std::vector<CharacterGpu::HemPoint>> CharacterGpu::MeasureGarmentHem(std::size_t contact) const
{
    if(!asset_||contact>=asset_->garment_contacts.size()||contact>=garment_masks_.size())return {};
    const auto& g=asset_->garment_contacts[contact];
    const auto& points=garment_masks_[contact].positions;
    const auto& rest=asset_->vertex_streams[g.stream];
    if(points.size()!=rest.size()||g.garment_indices.empty())return {};
    auto ids=g.garment_indices;
    std::ranges::sort(ids);ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
    float lo=std::numeric_limits<float>::max(),hi=-lo;
    for(auto id:ids)
    {
        if(id>=rest.size()||!std::isfinite(rest[id].position[1]))return {};
        lo=std::min(lo,rest[id].position[1]);hi=std::max(hi,rest[id].position[1]);
    }
    if(hi-lo<1e-4F)return {};
    std::array<double,3> waist{};
    std::size_t count=0;
    // Immutable rest-band IDs, never selected by current motion.
    for(auto id:ids)if(rest[id].position[1]>=hi-.2F*(hi-lo))
    {
        for(unsigned a=0;a<3;++a)waist[a]+=points[id][a];
        ++count;
    }
    if(!count)return {};
    for(auto& x:waist)x/=double(count);
    std::vector<HemPoint> out;
    for(auto id:ids)if(rest[id].position[1]<=lo+.2F*(hi-lo))
    {
        HemPoint point{id,{}};
        for(unsigned a=0;a<3;++a)
        {
            point.waist_relative[a]=float(double(points[id][a])-waist[a]);
            if(!std::isfinite(point.waist_relative[a]))return {};
        }
        out.push_back(point);
    }
    if(out.empty())return {};
    return out;
}

std::optional<std::vector<CharacterGpu::GarmentLimbContactMeasurement>> CharacterGpu::MeasureGarmentLimbContacts(
    std::span<const std::uint32_t> roots) const
{
    if(!asset_||roots.empty()||roots.size()>8||asset_->garment_contacts.empty()||
        !std::ranges::all_of(roots,[&](auto n){return n<asset_->node_parents.size();}))return {};
    for(const auto n:roots)if(std::ranges::count(roots,n)!=1)return {};
    const auto belongs=[&](std::uint32_t node){
        for(std::size_t hop=0;hop<asset_->node_parents.size();++hop){
            if(std::ranges::find(roots,node)!=roots.end())return true;
            if(node>=asset_->node_parents.size()||!asset_->node_parents[node])return false;
            node=*asset_->node_parents[node];
        }
        return false;
    };
    std::vector<GarmentLimbContactMeasurement> measured;
    for(std::size_t contact=0;contact<asset_->garment_contacts.size();++contact){
        const auto& g=asset_->garment_contacts[contact];const auto& cache=garment_masks_[contact];
        const auto& source=asset_->vertex_streams[g.stream];
        if(cache.positions.size()!=source.size())return {};
        const auto p=std::ranges::find_if(asset_->primitives,[&](const auto& q){return q.vertex_stream==g.stream&&q.material==g.body_slot;});
        if(p==asset_->primitives.end())return {};
        const auto& palette=asset_->skins[p->skin];std::vector<bool> limb(source.size());
        std::vector<fate::npr::ContactUv> uv(source.size());
        for(std::size_t i=0;i<source.size();++i){
            const auto& v=source[i];uv[i]=v.uv0.value_or(fate::npr::ContactUv{});float weight=0.F;
            for(std::size_t j=0;j<4;++j)if(v.weights[j]>0.F&&v.joints[j]<palette.size()&&belongs(palette[v.joints[j]].node))weight+=v.weights[j];
            limb[i]=weight>=.5F;
        }
        std::vector<std::uint32_t> triangles;
        for(const auto& body:asset_->primitives){
            if(body.vertex_stream!=g.stream||body.skin!=p->skin||body.material!=g.body_slot)continue;
            for(std::size_t k=0;k<body.indices.size();k+=3){
                const auto a=body.indices[k],b=body.indices[k+1],c=body.indices[k+2];
                if(limb[a]||limb[b]||limb[c])triangles.insert(triangles.end(),{a,b,c});
            }
        }
        if(triangles.empty())return {};
        const auto result=fate::npr::MeasureGarmentSurfaceContacts(cache.positions,uv,triangles,g.garment_indices,
            {cache.alpha,cache.width,cache.height,g.mask_cutoff});
        if(!result)return {};
        measured.push_back({contact,triangles.size()/3,*result});
    }
    return measured;
}

bool CharacterGpu::AcceptArtPoseScale(std::span<const CharacterMatrix> original,std::span<const CharacterMatrix> candidate,
    std::span<const std::uint32_t> roots,std::string_view* reason,std::span<const std::array<float,3>> canonical_cloth_exposure) const
{
    const auto reject=[&](std::string_view code){if(reason)*reason=code;return false;};
    if(reason)*reason="accepted";
    if(!asset_||roots.empty()||roots.size()>4||asset_->garment_contacts.empty()||
        original.size()!=asset_->node_parents.size()||candidate.size()!=original.size())return reject("invalid-input");
    if(!canonical_cloth_exposure.empty()&&(asset_->garment_contacts.size()!=1||
        !asset_->garment_contacts.front().jolt_follow_presented_pose))return reject("cloth-exposure");
    const auto topology=MeasureArtPoseSkinTopology(*asset_,original,candidate);
    if(!topology)return reject("topology-invalid");
    if(topology->flipped)return reject("topology-flipped");
    if(topology->area_outside)return reject("topology-area");
    if(topology->degenerate_changed)return reject("topology-degenerate");
    if(!topology->Accepted())return reject("topology-no-change");
    const auto belongs=[&](std::uint32_t node){
        for(std::size_t hop=0;hop<asset_->node_parents.size();++hop){
            if(std::ranges::find(roots,node)!=roots.end())return true;
            if(node>=asset_->node_parents.size()||!asset_->node_parents[node])return false;
            node=*asset_->node_parents[node];
        }
        return false;
    };
    for(std::size_t i=0;i<asset_->garment_contacts.size();++i)
    {
        const auto& g=asset_->garment_contacts[i];const auto& cache=garment_masks_[i];
        const auto& source=asset_->vertex_streams[g.stream];
        const auto physical_exposure=canonical_cloth_exposure.empty()?std::span<const std::array<float,3>>(cache.simulated):canonical_cloth_exposure;
        if(!g.jolt_cloth||physical_exposure.size()!=source.size())return reject("cloth-exposure");
        const auto p=std::ranges::find_if(asset_->primitives,[&](const auto& q){return q.vertex_stream==g.stream&&q.material==g.body_slot;});
        if(p==asset_->primitives.end())return reject("cloth-body-stream");
        const auto& palette=asset_->skins[p->skin];const auto& bind=bind_points_[g.stream];
        using V=fate::npr::ContactVec3;
        std::vector<V> before(source.size()),after(source.size());
        std::vector<fate::npr::ContactUv> uv(source.size());std::vector<bool> limb(source.size());
        for(std::size_t k=0;k<source.size();++k)
        {
            const auto& v=source[k];uv[k]=v.uv0.value_or(fate::npr::ContactUv{});float weight=0.F;
            for(std::size_t j=0;j<4;++j)if(v.weights[j]>0.F&&v.joints[j]<palette.size()&&belongs(palette[v.joints[j]].node))weight+=v.weights[j];
            limb[k]=weight>0.F; // any influence; contact gate stricter than debug .5 threshold
            const auto a=bind.size()==source.size()?SkinCharacterBindPoint(bind[k],v.weights,original):SkinPosition(v,palette,original);
            const auto b=bind.size()==source.size()?SkinCharacterBindPoint(bind[k],v.weights,candidate):SkinPosition(v,palette,candidate);
            if(!a||!b)return reject("skin-invalid");
            before[k]=*a;after[k]=*b;
        }
        // Never change any physical garment source or collision-body vertex
        // used by the resolver. Never substitute a new physical exposure.
        for(auto id:g.body_indices)if(before[id]!=after[id])return reject("protected-body-vertex");
        for(auto id:g.garment_indices)
        {
            if(before[id]!=after[id])return reject("protected-garment-vertex");
            if(!std::ranges::all_of(physical_exposure[id],[](float v){return std::isfinite(v)&&std::abs(v)<100.F;}))
                return reject("cloth-exposure");
            before[id]=after[id]=physical_exposure[id];
        }
        std::vector<std::uint32_t> triangles;
        for(const auto& body:asset_->primitives)
        {
            if(body.vertex_stream!=g.stream||body.skin!=p->skin||body.material!=g.body_slot)continue;
            for(std::size_t k=0;k<body.indices.size();k+=3)
            {
                const auto a=body.indices[k],b=body.indices[k+1],c=body.indices[k+2];
                if(limb[a]||limb[b]||limb[c])triangles.insert(triangles.end(),{a,b,c});
            }
        }
        if(triangles.empty())return reject("limb-no-triangles");
        const auto a=fate::npr::MeasureGarmentSurfaceContacts(before,uv,triangles,g.garment_indices,{cache.alpha,cache.width,cache.height,g.mask_cutoff});
        const auto b=fate::npr::MeasureGarmentSurfaceContacts(after,uv,triangles,g.garment_indices,{cache.alpha,cache.width,cache.height,g.mask_cutoff});
        if(!a||!b)return reject("limb-contact-invalid");
        if(*a)return reject("original-limb-contact");
        if(*b)return reject("candidate-limb-contact");
    }
    return true;
}

std::optional<std::vector<CharacterGpu::PeerGarmentContact>> CharacterGpu::MeasurePeerGarmentContacts(
    const CharacterGpu& peer,const std::array<float,3>& position,float yaw,
    const std::array<float,3>& peer_position,float peer_yaw) const
{
    using U=fate::npr::ContactUv;
    if(!asset_||!peer.asset_||asset_->garment_contacts.empty()||peer.asset_->garment_contacts.empty()||
       !std::isfinite(yaw)||!std::isfinite(peer_yaw)||
       !std::ranges::all_of(position,[](float v){return std::isfinite(v);})||
       !std::ranges::all_of(peer_position,[](float v){return std::isfinite(v);}))return {};
    std::vector<PeerGarmentContact> result;
    for(std::size_t i=0;i<asset_->garment_contacts.size();++i)
    {
        const auto& garment=asset_->garment_contacts[i];const auto& own=garment_masks_[i];
        const auto& own_source=asset_->vertex_streams[garment.stream];
        if(own.positions.size()!=own_source.size())return {};
        for(std::size_t j=0;j<peer.asset_->garment_contacts.size();++j)
        {
            const auto& pg=peer.asset_->garment_contacts[j];const auto& pc=peer.garment_masks_[j];
            const auto& ps=peer.asset_->vertex_streams[pg.stream];
            if(pc.positions.size()!=ps.size()||own.positions.size()+ps.size()>65536)return {};
            const auto first=std::ranges::find_if(peer.asset_->primitives,[&](const auto& p){return p.vertex_stream==pg.stream&&p.material==pg.body_slot;});
            if(first==peer.asset_->primitives.end())return {};
            std::vector<std::uint32_t> body;
            for(const auto& p:peer.asset_->primitives)
                if(p.vertex_stream==pg.stream&&p.skin==first->skin&&p.material==pg.body_slot)
                    for(auto id:p.indices) {if(id>=ps.size())return {};body.push_back(id);}
            std::vector<U> uv;uv.reserve(ps.size());
            for(const auto& v:ps)uv.push_back(v.uv0.value_or(U{}));
            const auto pairs=fate::npr::MeasurePeerGarmentSurfaceContacts(own.positions,garment.garment_indices,
                {position,yaw},pc.positions,uv,body,{peer_position,peer_yaw},
                {pc.alpha,pc.width,pc.height,pg.mask_cutoff});
            if(!pairs)return {};
            result.push_back({i,j,body.size()/3,*pairs});
        }
    }
    return result;
}

// Read-only editor diagnostic kernel. This is deliberately compiled in the
// same renderer TU as Update (which can have different FP/ISA flags from
// the editor/Jolt executable). No diagnostic work is added to Update.
std::optional<std::vector<std::array<float,3>>> CharacterGpu::ReadPublishedBaseSkinPositions(
    std::size_t primitive,std::span<const std::uint32_t> indices) const
{
    if(!asset_||primitive>=asset_->primitives.size()||current_pose_.size()!=asset_->bind_world.size())return {};
    const auto& p=asset_->primitives[primitive];
    const auto& source=asset_->vertex_streams[p.vertex_stream];
    const auto& cached=bind_points_[p.vertex_stream];
    const auto world=std::span<const CharacterMatrix>(current_pose_);
    std::vector<std::array<float,3>> result;
    result.reserve(indices.size());
    for(const auto i:indices)
    {
        if(i>=source.size())return {};
        const auto& in=source[i];
        const auto position=cached.size()==source.size()?
            SkinCharacterBindPoint(cached[i],in.weights,world):SkinPosition(in,asset_->skins[p.skin],world);
        if(!position)return {};
        result.push_back(*position);
    }
    return result;
}

bool CharacterGpu::Update(std::span<const CharacterMatrix> world,bool preserve_garment_exposure,bool ordinary_garment_hem,bool plain_geometry)
{
    if (!asset_ || world.size() != asset_->bind_world.size()) return false;
    pose_publication_valid_=false;
    const bool pose_changed=!std::ranges::equal(current_pose_,world);
    bool cloth_changed=false;
    current_ordinary_hem_=ordinary_garment_hem;
    current_plain_geometry_=plain_geometry;
    current_pose_.assign(world.begin(),world.end());
    std::optional<std::array<float,6>> bounds;
    const auto active=[&](const Draw& d) {return !expression_weights_[d.primitive].empty();};
    for (auto& d:draws_) d.expression_stream.reset();
    const auto expand_bounds=[&](const std::array<float,3>& v) {
        if (!bounds) bounds={v[0],v[1],v[2],v[0],v[1],v[2]};
        for (std::size_t a=0;a<3;++a)
        {
            (*bounds)[a]=std::min((*bounds)[a],v[a]);
            (*bounds)[a+3]=std::max((*bounds)[a+3],v[a]);
        }
    };
    std::vector<std::vector<CharacterJointNormalBasis>> normal_palettes(asset_->skins.size());
    for(std::size_t i=0;i<asset_->skins.size();++i)normal_palettes[i]=BuildCharacterNormalPalette(asset_->skins[i],world);
    std::vector<bool> updated(streams_.size());
    for (const auto& p : asset_->primitives)
    {
        const auto stream = p.vertex_stream;
        if (updated[stream] || !bgfx::isValid(streams_[stream])) continue;
        updated[stream] = true;
        const auto& source = asset_->vertex_streams[stream];
        std::vector<Vertex> buffer(source.size());
        for (std::size_t i = 0; i < source.size(); ++i)
        {
            const auto& in = source[i];
            auto& out = buffer[i];
            const auto& cached=bind_points_[stream];
            const auto position = cached.size()==source.size() ?
                SkinCharacterBindPoint(cached[i],in.weights,world) : SkinPosition(in,asset_->skins[p.skin],world);
            if (!position || !SkinCharacterNormal(in,normal_palettes[p.skin],out.normal)) return false;
            out.position = *position;
            out.outline_vertex_alpha = in.outline_vertex_alpha;
            out.shadow_bias = in.shadow_bias;
            out.uv = in.uv0.value_or(std::array{0.0F,0.0F});
        }
        // The garment owns exclusive vertices in this shared stream. Resolve
        // before any color, stencil, outline or shadow submission, and reuse the
        // cached result for held animation exposures. Do not alter the skeleton.
        for (std::size_t contact=0;contact<asset_->garment_contacts.size();++contact)
        {
            const auto& g=asset_->garment_contacts[contact];
            if (g.stream!=stream) continue;
            auto& cache=garment_masks_[contact];
            const bool simulated=!cache.simulated.empty();
            const bool hem_requested=!simulated && ordinary_garment_hem && g.hem_max_drop_metres>0.F;
            const bool simulation_changed=cache.simulation_revision!=cache.applied_revision;
            const bool layer_requested=!g.under_layer || fate::npr::ResolveSignedUnderLayerForExposure(
                g.jolt_follow_presented_pose,simulated,plain_geometry);
            const bool layer_changed=layer_requested!=cache.layer_requested;
            cloth_changed|=simulation_changed||layer_changed;
            if (pose_changed || simulation_changed || layer_changed || cache.positions.empty() || hem_requested!=cache.hem_requested)
            {
                using V=fate::npr::ContactVec3;
                std::vector<V> posed(source.size()), rest(source.size());
                std::vector<fate::npr::ContactUv> uv(source.size());
                for (std::size_t i=0;i<source.size();++i)
                {posed[i]=buffer[i].position;rest[i]=source[i].position;uv[i]=buffer[i].uv;}
                const auto origin=[](const CharacterMatrix& m)->V{return {m[12],m[13],m[14]};};
                const auto& pelvis=world[g.pelvis];
                const std::array<V,3> axes{{{pelvis[0],pelvis[1],pelvis[2]},
                    {pelvis[4],pelvis[5],pelvis[6]},{pelvis[8],pelvis[9],pelvis[10]}}};
                std::array<fate::npr::GarmentContactAxis,2> segments{};
                for (std::size_t i=0;i<2;++i)
                    segments[i]={origin(world[g.thighs[i][0]]),origin(world[g.thighs[i][1]])};
                if(simulated)for(auto id:g.garment_indices)posed[id]=cache.simulated[id];
                // Optional layer-aware geometric correction preserves the
                // unmodified physical garment exposure for body-seam smoothing.
                const auto raw_layer_pose=g.under_layer&&layer_requested ? posed : std::vector<V>{};
                const auto result=fate::npr::ResolveGarmentContacts(posed,rest,uv,g.body_indices,g.garment_indices,
                    {cache.alpha,cache.width,cache.height,g.mask_cutoff},origin(asset_->bind_world[g.pelvis]),axes,segments,g.settings,
                    preserve_garment_exposure && !simulated ? std::span<const V>(cache.displacements) : std::span<const V>{});
                if (!result) return false;
                garment_results_[contact]=*result;
                cache.displacements.assign(source.size(),V{});
                for (auto id:g.garment_indices)
                    for (std::size_t axis=0;axis<3;++axis)
                        cache.displacements[id][axis]=posed[id][axis]-buffer[id].position[axis];
                auto& hem_result=garment_hem_results_[contact];
                hem_result={};
                if (hem_requested && !result->remaining_pairs)
                {
                    std::vector<V> raw_pose(source.size());
                    for (std::size_t i=0;i<source.size();++i) raw_pose[i]=buffer[i].position;
                    const auto art=fate::npr::ResolveGarmentHemArt(posed,raw_pose,rest,uv,g.body_indices,g.garment_indices,
                        {cache.alpha,cache.width,cache.height,g.mask_cutoff},origin(asset_->bind_world[g.pelvis]),
                        origin(pelvis),axes,segments,g.settings,g.hem_max_drop_metres,
                        preserve_garment_exposure && cache.hem_requested,cache.hem_displacements);
                    if (!art) return false;
                    hem_result=*art;
                }
                else cache.hem_displacements.clear();
                // Physical Jolt body solve is complete; apply signed directional
                // layer geometry (not stencil or color). Never mutate simulation.
                auto& layer_result=garment_layer_results_[contact];
                layer_result.reset();
                if(g.under_layer&&layer_requested)
                {
                    const auto& layer=*g.under_layer;
                    const auto smoothed=fate::npr::SmoothUnderLayerBodyCorrection(posed,raw_layer_pose,rest,uv,g.body_indices,g.garment_indices,
                        {cache.alpha,cache.width,cache.height,g.mask_cutoff},g.settings,layer.settings.max_gradient);
                    if(!smoothed)return false;
                    if(smoothed->edge_before>=.45F && !smoothed->accepted)
                        std::fprintf(stderr,"GarmentBodySmoothRejected,%.7g,%.7g,%zu\n",smoothed->edge_before,smoothed->edge_after,smoothed->body_pairs);
                    const fate::npr::UnderLayerBodyRepair repair{origin(asset_->bind_world[g.pelvis]),segments,g.settings};
                    std::string_view reason;
                    layer_result=fate::npr::ResolveUnderGarmentLayer(posed,rest,uv,layer.outer_indices,g.body_indices,g.garment_indices,
                        {cache.outer_alpha,cache.outer_width,cache.outer_height,layer.mask_cutoff},
                        {cache.alpha,cache.width,cache.height,g.mask_cutoff},origin(pelvis),axes,layer.settings,&reason,&repair);
                    if(!layer_result){std::fprintf(stderr,"GarmentLayerInvalid,%.*s\n",int(reason.size()),reason.data());return false;}
                }
                cache.hem_requested=hem_requested;
                cache.layer_requested=layer_requested;
                cache.applied_revision=cache.simulation_revision;
                cache.positions=std::move(posed);
                cache.normals.resize(source.size());
                for (std::size_t i=0;i<source.size();++i) cache.normals[i]=buffer[i].normal;
                if (simulated || result->moved_vertices || hem_result.moved_vertices || (layer_result && layer_result->accepted && (layer_result->moved || layer_result->outer_moved)))
                {
                    // Preserve the authored rest normals while correcting the
                    // local change of geometric normal after surface clearance.
                    std::vector<V> old_sum(source.size()),new_sum(source.size());
                    const auto vec=[](V v){return bx::Vec3{v[0],v[1],v[2]};};
                    const auto sum=[](V& a,bx::Vec3 b){a[0]+=b.x;a[1]+=b.y;a[2]+=b.z;};
                    std::vector<std::uint32_t> adjusted_indices=g.garment_indices;
                    if(g.under_layer&&layer_result&&layer_result->accepted&&layer_result->outer_moved)
                        adjusted_indices.insert(adjusted_indices.end(),g.under_layer->outer_indices.begin(),g.under_layer->outer_indices.end());
                    for (std::size_t k=0;k<adjusted_indices.size();k+=3)
                    {
                        const auto a=adjusted_indices[k],b=adjusted_indices[k+1],c=adjusted_indices[k+2];
                        const auto old=bx::cross(bx::sub(vec(buffer[b].position),vec(buffer[a].position)),bx::sub(vec(buffer[c].position),vec(buffer[a].position)));
                        const auto now=bx::cross(bx::sub(vec(cache.positions[b]),vec(cache.positions[a])),bx::sub(vec(cache.positions[c]),vec(cache.positions[a])));
                        for (auto id:{a,b,c}) {sum(old_sum[id],old);sum(new_sum[id],now);}
                    }
                    std::vector<bool> adjusted(source.size());
                    for (auto id:adjusted_indices)
                    {
                        if (adjusted[id]) continue;
                        adjusted[id]=true;
                        if (old_sum[id]==new_sum[id]) continue;
                        const auto a=vec(old_sum[id]),b=vec(new_sum[id]);
                        if (bx::dot(a,a)<=1e-12F||bx::dot(b,b)<=1e-12F) continue;
                        const auto delta=bx::sub(bx::normalize(b),bx::normalize(a));
                        const auto n=bx::add(vec(buffer[id].normal),delta);
                        if (bx::dot(n,n)>1e-10F)
                        {const auto v=bx::normalize(n);cache.normals[id]={v.x,v.y,v.z};}
                    }
                }
            }
            for (auto id:g.garment_indices)
            {buffer[id].position=cache.positions[id];buffer[id].normal=cache.normals[id];}
            if(g.under_layer&&g.under_layer->settings.max_outward>0.F)
                for(auto id:g.under_layer->outer_indices)
                {buffer[id].position=cache.positions[id];buffer[id].normal=cache.normals[id];}
        }
        // Caster uses exactly the referenced posed mesh (expression draws below). No
        // unreferenced vertices from a shared stream can enlarge the light volume.
        for (const auto& draw:draws_)
        {
            if (draw.transparent || draw.face_layer==FaceLayerRole::RevealLine || draw.stream!=stream || active(draw)) continue;
            for (auto index:asset_->primitives[draw.primitive].indices)
            {
                expand_bounds(buffer[index].position);
            }
        }
        // Sort whole primitives in view depth using their current posed bounds.
        for (auto& draw : draws_)
        {
            if (!draw.transparent || draw.stream != stream || active(draw)) continue;
            auto min = buffer[asset_->primitives[draw.primitive].indices.front()].position;
            auto max = min;
            for (auto index : asset_->primitives[draw.primitive].indices)
                for (std::size_t axis = 0; axis < 3; ++axis)
                {
                    min[axis] = std::min(min[axis],buffer[index].position[axis]);
                    max[axis] = std::max(max[axis],buffer[index].position[axis]);
                }
            for (std::size_t axis = 0; axis < 3; ++axis)
                draw.center[axis] = (min[axis]+max[axis])*0.5F;
        }
        bgfx::update(streams_[stream], 0, bgfx::copy(buffer.data(),static_cast<std::uint32_t>(buffer.size()*sizeof(Vertex))));
    }
    // The camera-independent expression skin is shared by all draw passes.
    // Use the first matching primitive's fixed-capacity buffer; material
    // splits sharing identical streams and deltas never duplicate skin work.
    struct ExpressionWork { DeformedKey key; std::size_t slot; std::vector<Vertex> vertices; };
    std::vector<ExpressionWork> work;
    std::size_t vertices=0;
    const auto layout=CharacterRasterVertexLayout();
    for (auto& draw:draws_)
    {
        if (!active(draw)) continue;
        const auto& p=asset_->primitives[draw.primitive];
        const auto& weights=expression_weights_[draw.primitive];
        auto key=MakeDeformedKey(p,weights);
        auto found=std::ranges::find(work,key,&ExpressionWork::key);
        if (found==work.end())
        {
            const auto count=asset_->vertex_streams[p.vertex_stream].size();
            if (count>max_deformed_vertices-vertices) return false;
            vertices+=count;
            auto buffer=DeformedVertices(*asset_,p,weights,world,normal_palettes[p.skin]);
            if (!buffer) return false;
            const auto slot=draw.primitive;
            if (!bgfx::isValid(expression_streams_[slot]))
            {
                auto capacity=[&](std::size_t i) {return asset_->vertex_streams[asset_->primitives[i].vertex_stream].size();};
                std::size_t allocated=0;
                for (std::size_t i=0;i<expression_streams_.size();++i)
                    if (bgfx::isValid(expression_streams_[i])) allocated+=capacity(i);
                for (std::size_t i=0;i<expression_streams_.size() && count>max_deformed_vertices-allocated;++i)
                    if (bgfx::isValid(expression_streams_[i]) &&
                        std::ranges::none_of(work,[&](const auto& w){return w.slot==i;}))
                    {
                        bgfx::destroy(expression_streams_[i]);
                        expression_streams_[i]=BGFX_INVALID_HANDLE;
                        allocated-=capacity(i);
                    }
                if (count>max_deformed_vertices-allocated) return false;
                expression_streams_[slot]=bgfx::createDynamicVertexBuffer(static_cast<std::uint32_t>(count),layout);
            }
            if (!bgfx::isValid(expression_streams_[slot])) return false;
            bgfx::update(expression_streams_[slot],0,bgfx::copy(buffer->data(),
                static_cast<std::uint32_t>(count*sizeof(Vertex))));
            work.push_back({std::move(key),slot,std::move(*buffer)});
            found=work.end()-1;
        }
        draw.expression_stream=found->slot;
        const auto& buffer=found->vertices;
        auto low=buffer[p.indices.front()].position, high=low;
        for (auto index:p.indices)
        {
            if (!draw.transparent && draw.face_layer!=FaceLayerRole::RevealLine)
                expand_bounds(buffer[index].position);
            for (std::size_t a=0;a<3;++a)
            {
                low[a]=std::min(low[a],buffer[index].position[a]);
                high[a]=std::max(high[a],buffer[index].position[a]);
            }
        }
        for (std::size_t a=0;a<3;++a) draw.center[a]=std::lerp(low[a],high[a],.5F);
    }
    cast_bounds_=bounds;
    if (pose_changed || cloth_changed) ++pose_revision_;
    pose_publication_valid_=true;
    return true;
}

std::optional<std::vector<std::vector<float>>> CharacterGpu::BuildExpressionMix(std::span<const CharacterExpressionAmount> mix) const
{
    if (!asset_) return std::nullopt;
    std::vector<std::vector<float>> next(asset_->primitives.size());
    std::vector<DeformedKey> keys;
    std::size_t total_vertices=0;
    if (!mix.empty())
        for (std::size_t i=0;i<asset_->primitives.size();++i)
        {
            const auto& p=asset_->primitives[i];
            auto weights=CharacterExpressionWeights(*asset_,p,mix);
            if (!weights) return std::nullopt;
            auto key=MakeDeformedKey(p,*weights);
            if (key.terms.empty()) continue;
            if (key.terms.size()>max_expression_terms) return std::nullopt;
            if (std::ranges::find(keys,key)==keys.end())
            {
                const auto count=asset_->vertex_streams[p.vertex_stream].size();
                if (count>max_deformed_vertices-total_vertices) return std::nullopt;
                total_vertices+=count;
                keys.push_back(std::move(key));
            }
            next[i]=std::move(*weights);
        }
    return next;
}

bool CharacterGpu::UpdatePreparedExpression(std::span<const CharacterMatrix> world,std::vector<std::vector<float>> next,
    bool preserve_garment_exposure,bool ordinary_garment_hem,bool plain_geometry)
{
    if (next==expression_weights_) return Update(world,preserve_garment_exposure,ordinary_garment_hem,plain_geometry);
    const auto old_pose=current_pose_;
    const bool old_hem=current_ordinary_hem_,old_plain=current_plain_geometry_;
    auto previous=std::exchange(expression_weights_,std::move(next));
    if (!Update(world,preserve_garment_exposure,ordinary_garment_hem,plain_geometry))
    {
        expression_weights_=std::move(previous);
        (void)Update(old_pose,true,old_hem,old_plain);
        return false;
    }
    ++pose_revision_; // every changed expression invalidates the shadow cache
    return true;
}

bool CharacterGpu::SetExpressionMix(std::span<const CharacterExpressionAmount> mix)
{
    auto next=BuildExpressionMix(mix);
    if (!next) return false;
    if (*next==expression_weights_) return true; // retain original no-op
    const auto world=current_pose_; // Update owns and replaces current_pose_
    return UpdatePreparedExpression(world,std::move(*next),true,current_ordinary_hem_,current_plain_geometry_);
}

bool CharacterGpu::UpdatePoseExpression(std::span<const CharacterMatrix> world,
    std::span<const CharacterExpressionAmount> mix,bool preserve_garment_exposure,bool ordinary_garment_hem,bool plain_geometry)
{
    if (!asset_ || world.size()!=asset_->bind_world.size()) return false;
    auto next=BuildExpressionMix(mix);
    return next && UpdatePreparedExpression(world,std::move(*next),preserve_garment_exposure,ordinary_garment_hem,plain_geometry);
}

bool CharacterGpu::SubmitCastShadow(bgfx::ViewId view,const std::array<float,3>& position,float yaw) const
{
    if(static_asset_)return false;
    if (!SupportsCastShadow() || !cast_bounds_) return false;
    float model[16];
    bx::mtxSRT(model,1,1,1,0,yaw,0,position[0],position[1],position[2]);
    for (const auto& d:draws_)
    {
        if (d.transparent || d.face_layer==FaceLayerRole::RevealLine) continue;
        bgfx::setTransform(model);
        BindGeometry(d,nullptr);
        bgfx::setIndexBuffer(d.index,0,d.count);
        bgfx::setTexture(0,sampler_,d.texture,d.sampler_flags);
        const float options[]{d.cutoff,d.color[3],0.F,0.F};
        bgfx::setUniform(cast_options_,options);
        bgfx::setState(BGFX_STATE_WRITE_Z|BGFX_STATE_DEPTH_TEST_LESS);
        bgfx::submit(view,cast_program_);
    }
    return true;
}

CharacterGpu::CameraGeometryPlan CharacterGpu::PrepareCameraGeometry(const std::array<float,3>& position,
    float yaw,const std::array<float,3>& eye,bool perspective,bool strict,
    std::vector<CameraMorphEvaluation>* evaluations) const
{
    CameraGeometryPlan plan;
    plan.owner_=this;plan.pose_revision_=pose_revision_;
    if(static_asset_){if(!strict)plan.status_=CameraPlanStatus::NoActive;return plan;}
    if (strict && !ReadyForTrioMonoDiagnostic()) return {};
    if (!asset_ || current_pose_.size()!=asset_->bind_world.size()) return {};
    if (!perspective || !has_camera_morph_)
    {
        if(strict && !perspective && has_camera_morph_)return {};
        plan.status_=CameraPlanStatus::NoActive;return plan;
    }
    float model[16];
    bx::mtxSRT(model,1,1,1,0,yaw,0,position[0],position[1],position[2]);
    const auto normalized=[](const float* axis)->std::optional<bx::Vec3> {
        const auto length=std::hypot(axis[0],axis[1],axis[2]);
        if (!std::isfinite(length) || length<1e-6F) return std::nullopt;
        return bx::Vec3{axis[0]/length,axis[1]/length,axis[2]/length};
    };
    // GLB material splits often reference one mesh-wide vertex/delta stream.
    // Bound vertex work counts unique deformations, not material draws.
    struct Pending { DeformedKey key; std::vector<Vertex> vertices;  };
    struct Binding { std::size_t primitive, stream; std::array<float,3> center; };
    std::vector<std::vector<CharacterJointNormalBasis>> normal_palettes(asset_->skins.size());
    std::vector<bool> palette_ready(asset_->skins.size());
    std::vector<Pending> pending;
    std::vector<Binding> bindings;
    std::uint32_t count=0;
    constexpr std::uint32_t vertex_budget=static_cast<std::uint32_t>(max_deformed_vertices);
    for (const auto& d : draws_)
    {
        const auto& p=asset_->primitives[d.primitive];
        if (p.camera_morphs.empty()) continue;
        if(strict && (p.vertex_stream>=asset_->vertex_streams.size()||p.skin>=asset_->skins.size()||
            std::ranges::any_of(asset_->garment_contacts,[&](const auto& g){return g.stream==p.vertex_stream;})))return {};
        if (p.camera_morphs.size()>MaxCameraMorphsPerMaterial) return {};
        auto weights=expression_weights_[d.primitive];
        if (weights.empty()) weights.resize(p.morph_targets.size());
        if(strict && (weights.size()!=p.morph_targets.size() ||
            !std::ranges::all_of(weights,[](float w){return std::isfinite(w)&&w>=0.F&&w<=1.F;})))return {};
        bool corrected=false;
        // The loader sorts by target; BlendCharacterVertex accumulates in exactly this order.
        for (const auto& morph : p.camera_morphs)
        {
            if (morph.head>=current_pose_.size() || morph.target>=p.morph_targets.size()) return {};
            if(strict && (!std::isfinite(morph.yaw_degrees)||!std::isfinite(morph.pitch_degrees)||
                std::abs(morph.yaw_degrees)>180.F||std::abs(morph.pitch_degrees)>90.F||
                !(morph.yaw_radius_degrees>=1.F&&morph.yaw_radius_degrees<=90.F)||
                !(morph.pitch_radius_degrees>=1.F&&morph.pitch_radius_degrees<=90.F)||
                !(morph.peak_weight>0.F&&morph.peak_weight<=1.F)||
                !(morph.yaw_core_degrees>=0.F&&morph.yaw_core_degrees<=morph.yaw_radius_degrees-1.F)||
                !(morph.pitch_core_degrees>=0.F&&morph.pitch_core_degrees<=morph.pitch_radius_degrees-1.F)))return {};
            float head[16];
            bx::mtxMul(head,current_pose_[morph.head].data(),model);
            const auto right=normalized(head), up=normalized(head+4), forward=normalized(head+8);
            if (!right || !up || !forward) return {};
            if(strict && std::abs(bx::dot(bx::cross(*right,*up),*forward))<1e-6F)return {};
            const auto ray=bx::sub(bx::Vec3{eye[0],eye[1],eye[2]},{head[12],head[13],head[14]});
            const float sign=asset_->faces_negative_z ? -1.F : 1.F;
            const std::array<float,3> direction{bx::dot(*right,ray),bx::dot(*up,ray),sign*bx::dot(*forward,ray)};
            if(strict && (!std::ranges::all_of(direction,[](float v){return std::isfinite(v);})||
                std::hypot(direction[0],direction[1],direction[2])<1e-6F))return {};
            const auto weight=CameraMorphWeight(morph,direction);
            if (evaluations) evaluations->push_back({d.primitive,direction,weight,morph.target});
            if (weight==0.F) continue;
            weights[morph.target]=std::min(1.F,weights[morph.target]+weight);
            corrected=true;
        }
        // No camera correction: the persistent expression skin (if any)
        // is already bound by BindGeometry, including for orthogonal views.
        if (!corrected) continue;
        auto key=MakeDeformedKey(p,weights);
        auto found=std::ranges::find(pending,key,&Pending::key);
        if (found==pending.end())
        {
            const auto& source=asset_->vertex_streams[p.vertex_stream];
            if (source.size()>vertex_budget-count) return {};
            count+=static_cast<std::uint32_t>(source.size());
            if(!palette_ready[p.skin])
            {
                normal_palettes[p.skin]=BuildCharacterNormalPalette(asset_->skins[p.skin],current_pose_);
                palette_ready[p.skin]=true;
            }
            auto buffer=DeformedVertices(*asset_,p,weights,current_pose_,normal_palettes[p.skin]);
            if (!buffer) return {};
            if(strict && !std::ranges::all_of(*buffer,[](const Vertex& v){
                const auto valid=[](float q){return std::isfinite(q)&&std::abs(q)<=128.F;};
                return std::ranges::all_of(v.position,valid)&&std::ranges::all_of(v.normal,valid)&&
                    std::ranges::all_of(v.uv,valid)&&valid(v.outline_vertex_alpha)&&valid(v.shadow_bias);
            }))return {};
            pending.push_back({std::move(key),std::move(*buffer)});
            found=pending.end()-1;
        }
        const auto& buffer=found->vertices;
        if(strict&&(p.indices.empty()||std::ranges::any_of(p.indices,[&](auto i){return i>=buffer.size();})))return {};
        auto low=buffer[p.indices.front()].position, high=low;
        for (auto i : p.indices)
            for (std::size_t axis=0;axis<3;++axis)
            {
                low[axis]=std::min(low[axis],buffer[i].position[axis]);
                high[axis]=std::max(high[axis],buffer[i].position[axis]);
            }
        auto& binding=bindings.emplace_back(Binding{d.primitive,static_cast<std::size_t>(found-pending.begin()),{}});
        for (std::size_t axis=0;axis<3;++axis) binding.center[axis]=std::lerp(low[axis],high[axis],.5F);
    }
    plan.count_=count;
    plan.status_=pending.empty()?CameraPlanStatus::NoActive:CameraPlanStatus::Ready;
    for(auto& work:pending)plan.streams_.push_back(std::move(work.vertices));
    for(const auto& binding:bindings)plan.bindings_.push_back({binding.primitive,binding.stream,binding.center});
    return plan;
}

CharacterGpu::CameraGeometryPlan CharacterGpu::PlanCameraGeometry(const std::array<float,3>& position,
    float yaw,const std::array<float,3>& eye,bool perspective) const
{
    const auto valid=[](float v){return std::isfinite(v)&&std::abs(v)<=128.F;};
    if(!std::ranges::all_of(position,valid)||!std::ranges::all_of(eye,valid)||
        !std::isfinite(yaw)||std::abs(yaw)>32.F)return {};
    return PrepareCameraGeometry(position,yaw,eye,perspective,true,nullptr);
}

bool CharacterGpu::MaterializeCameraGeometry(std::span<const CameraGeometryPlan> plans,
    std::span<CameraGeometry> result)
{
    if(plans.empty()||plans.size()>3||plans.size()!=result.size())return false;
    std::uint32_t total=0;
    for(std::size_t i=0;i<plans.size();++i)
    {
        const auto& p=plans[i];
        if(p.status_==CameraPlanStatus::Error||!p.owner_||!p.owner_->pose_publication_valid_||
            p.owner_->pose_revision_!=p.pose_revision_||p.count_>max_deformed_vertices||
            (p.status_==CameraPlanStatus::Ready)!=bool(p.count_))return false;
        for(std::size_t j=0;j<i;++j)if(plans[j].owner_==p.owner_)return false;
        total+=p.count_;
    }
    const auto layout=CharacterRasterVertexLayout();
    if(layout.getStride()!=sizeof(Vertex))return false;
    // Prepare result storage before acquiring the GPU reservation. A single
    // allocation prevents a partial per-actor reservation if bgfx must grow
    // its transient chunk using the last available handle.
    std::vector<CameraGeometry> ready(plans.size());
    for(std::size_t i=0;i<plans.size();++i)
        if(plans[i].status_==CameraPlanStatus::Ready)ready[i].resize(plans[i].owner_->asset_->primitives.size());
    bgfx::TransientVertexBuffer aggregate{};
    if(total)
    {
        if(bgfx::getAvailTransientVertexBuffer(total,layout)!=total)return false;
        bgfx::allocTransientVertexBuffer(&aggregate,total,layout);
        if(!aggregate.data||!bgfx::isValid(aggregate.handle)||aggregate.size!=total*sizeof(Vertex))return false;
    }
    std::uint32_t offset=0;
    for(std::size_t i=0;i<plans.size();++i)
    {
        const auto& plan=plans[i];
        for(std::size_t j=0;j<plan.streams_.size();++j)
        {
            const auto& stream=plan.streams_[j];
            auto gpu=aggregate;
            gpu.data+=offset*sizeof(Vertex);gpu.startVertex+=offset;gpu.size=static_cast<std::uint32_t>(stream.size()*sizeof(Vertex));
            std::memcpy(gpu.data,stream.data(),gpu.size);
            for(const auto& binding:plan.bindings_)if(binding.stream==j)
                ready[i][binding.primitive].emplace(gpu,binding.center);
            offset+=static_cast<std::uint32_t>(stream.size());
        }
    }
    for(std::size_t i=0;i<ready.size();++i)result[i]=std::move(ready[i]);
    return true;
}

// Preserve legacy one/two actor fallback, including independent calls
// and per-stream transient allocations. Strict trio never uses this API.
CharacterGpu::CameraGeometry CharacterGpu::BuildCameraGeometry(const std::array<float,3>& position,
    float yaw,const std::array<float,3>& eye,bool perspective,
    std::vector<CameraMorphEvaluation>* evaluations) const
{
    auto plan=PrepareCameraGeometry(position,yaw,eye,perspective,false,evaluations);
    if(plan.Status()!=CameraPlanStatus::Ready)return {};
    const auto layout=CharacterRasterVertexLayout();
    if(bgfx::getAvailTransientVertexBuffer(plan.count_,layout)!=plan.count_)return {};
    CameraGeometry geometry(asset_->primitives.size());
    for(std::size_t j=0;j<plan.streams_.size();++j)
    {
        const auto& stream=plan.streams_[j];bgfx::TransientVertexBuffer gpu{};
        bgfx::allocTransientVertexBuffer(&gpu,static_cast<std::uint32_t>(stream.size()),layout);
        std::memcpy(gpu.data,stream.data(),stream.size()*sizeof(Vertex));
        for(const auto& binding:plan.bindings_)if(binding.stream==j)
            geometry[binding.primitive].emplace(gpu,binding.center);
    }
    return geometry;
}

void CharacterGpu::BindGeometry(const Draw& draw,const CameraGeometry* geometry) const
{
    if (geometry && draw.primitive<geometry->size())
        if (const auto& stream=(*geometry)[draw.primitive])
        {
            bgfx::setVertexBuffer(0,&stream->vertices);
            return;
        }
    if (draw.expression_stream)
    {
        bgfx::setVertexBuffer(0,expression_streams_[*draw.expression_stream]);
        return;
    }
    bgfx::setVertexBuffer(0,streams_[draw.stream]);
}

void CharacterGpu::BindCameraCorrection(const Draw& draw,const float* model,const std::array<float,3>& eye,bool perspective) const
{
    float uniforms[16]{};
    if (perspective && draw.camera_correction)
    {
        const auto& c=*draw.camera_correction;
        const auto head=c.head;
        if (head<current_pose_.size() && head<asset_->bind_world.size())
        {
            float inverse[16], delta[16], world_head[16];
            bx::mtxInverse(inverse,asset_->bind_world[head].data());
            bx::mtxMul(delta,inverse,current_pose_[head].data());
            bx::mtxMul(world_head,delta,model);
            const auto center_bind=asset_->bind_world[head];
            const auto pivot=bx::mul(bx::Vec3{center_bind[12],center_bind[13],center_bind[14]},world_head);
            const auto to_view=bx::sub(bx::Vec3{eye[0],eye[1],eye[2]},pivot);
            const auto axis_x=bx::normalize(bx::Vec3{world_head[0],world_head[1],world_head[2]});
            const auto axis_z=bx::normalize(bx::Vec3{world_head[8],world_head[9],world_head[10]});
            const auto side=bx::dot(axis_x,to_view);
            const auto forward=bx::dot(axis_z,to_view)*(asset_->faces_negative_z ? -1.F : 1.F);
            const auto angle=std::atan2(std::abs(side),forward);
            const auto eased=[](float t) {
                t=std::clamp(t,0.F,1.F);
                return t*t*(3.F-2.F*t);
            };
            const float influence=eased((angle-0.34906585F)/0.52359878F)*(1.F-eased((angle-1.30899694F)/0.29670597F));
            auto amount=influence*(side<0 ? -c.negative_metres : c.positive_metres);
            if (c.pitch)
            {
                const auto axis_y=bx::normalize(bx::Vec3{world_head[4],world_head[5],world_head[6]});
                const float up=bx::dot(axis_y,to_view);
                const float pitch=std::atan2(std::abs(up),std::hypot(side,forward));
                const float direction=up<0.F ? c.pitch->below_scale : c.pitch->above_scale;
                // Keep the level view exact and fade out before azimuth is
                // undefined overhead. Smoothstep has zero slope at each join.
                if (pitch>0.08726646F)
                {
                    const auto blend=eased((pitch-0.08726646F)/0.52359878F);
                    const auto pole=1.F-eased((pitch-1.04719755F)/0.34906585F);
                    amount*=((1.F-blend)+direction*blend)*pole;
                }
            }
            if (std::isfinite(amount) && amount!=0.F)
            {
                const auto center=bx::mul(bx::Vec3{side<0 ? -c.center[0] : c.center[0],c.center[1],c.center[2]},delta);
                uniforms[0]=center.x;
                uniforms[1]=center.y;
                uniforms[2]=center.z;
                uniforms[3]=amount;
                for (unsigned axis=0;axis<3;++axis)
                {
                    const auto begin=axis*4;
                    const auto basis=bx::normalize(bx::Vec3{delta[begin],delta[begin+1],delta[begin+2]});
                    uniforms[begin+4]=basis.x;
                    uniforms[begin+5]=basis.y;
                    uniforms[begin+6]=basis.z;
                    uniforms[begin+7]=1.F/c.radii[axis];
                }
            }
        }
    }
    bgfx::setUniform(camera_correction_,uniforms,4);
}

namespace
{
float FaceRevealViewWeight(const SkinnedCharacter& asset,std::span<const CharacterMatrix> pose,
    const float* model,const std::array<float,3>& eye,const std::array<float,3>& forward,bool perspective)
{
    // This is the signed face field's posed front, not the movement direction
    // or the direction the camera is pointing. Fall back to model front for
    // legacy profiles without a face field. Ambiguous anchors fail closed.
    std::optional<std::uint32_t> head;
    for (const auto& material : asset.materials)
    {
        if (!material.face_field) continue;
        if (head && *head!=material.face_field->head) return 0.F;
        head=material.face_field->head;
    }
    const float facing=asset.faces_negative_z ? -1.F : 1.F;
    bx::Vec3 normal{model[8]*facing,model[9]*facing,model[10]*facing};
    bx::Vec3 pivot{model[12],model[13],model[14]};
    if (head)
    {
        if (*head>=pose.size() || *head>=asset.bind_world.size()) return 0.F;
        float inverse[16],delta[16],posed_model[16];
        bx::mtxInverse(inverse,asset.bind_world[*head].data());
        bx::mtxMul(delta,inverse,pose[*head].data());
        bx::mtxMul(posed_model,delta,model);
        normal={posed_model[8]*facing,posed_model[9]*facing,posed_model[10]*facing};
        const auto& h=pose[*head];
        pivot=bx::mul(bx::Vec3{h[12],h[13],h[14]},model);
    }
    const auto toward_camera=perspective ? bx::sub(bx::Vec3{eye[0],eye[1],eye[2]},pivot) :
        bx::Vec3{-forward[0],-forward[1],-forward[2]};
    const auto denominator=std::sqrt(bx::dot(normal,normal)*bx::dot(toward_camera,toward_camera));
    if (!(denominator>1e-6F) || !std::isfinite(denominator)) return 0.F;
    const auto cosine=bx::dot(normal,toward_camera)/denominator;
    if (!std::isfinite(cosine)) return 0.F;
    // Smoothly restore opacity over the first ~12 degrees into the front.
    // Color, authored hair, the depth prepass and all outlines stay intact.
    const float t=std::clamp(cosine/0.20F,0.F,1.F);
    return t*t*(3.F-2.F*t);
}
}

std::optional<std::vector<std::uint32_t>> CharacterGpu::BuildColorBlendOrder(const float* model,
    const std::array<float,3>& eye,const std::array<float,3>& forward,const CameraGeometry* geometry) const
{
    const auto finite=[](float v){return std::isfinite(v);};
    if(!pose_publication_valid_||!std::ranges::all_of(eye,finite)||!std::ranges::all_of(forward,finite)||
       !std::all_of(model,model+16,finite)||
       std::ranges::none_of(forward,[](float v){return v!=0.F;}))
        return {};
    std::vector<fate::npr::OverlayDrawOrder> records;
    records.reserve(draws_.size());
    for(const auto& d:draws_)
    {
        if(!d.transparent)continue;
        const auto& p=geometry&&d.primitive<geometry->size()&&(*geometry)[d.primitive]?
            (*geometry)[d.primitive]->center:d.center;
        const auto placed=bx::mul(bx::Vec3{p[0],p[1],p[2]},model);
        const float depth=bx::dot(bx::sub(placed,{eye[0],eye[1],eye[2]}),{forward[0],forward[1],forward[2]});
        fate::npr::OverlayDrawOrder record{static_cast<std::uint32_t>(d.primitive),depth,{},{}};
        if(d.eye_overlay_stack)
        {
            record.group=d.eye_overlay_stack->group;
            record.rank=d.eye_overlay_stack->rank;
        }
        records.push_back(record);
    }
    return fate::npr::OrderActorOverlayDraws(records);
}

bool CharacterGpu::ReadyForTrioMonoDiagnostic() const
{
    if(!asset_||!pose_publication_valid_||current_pose_.size()!=asset_->bind_world.size()||
        draws_.empty()||!bgfx::isValid(program_)||!bgfx::isValid(outline_program_))
        return false;
    // The isolated technical fixture is deliberately bounded in metres and
    // transform magnitudes, even for actors without ranked eye materials.
    // No huge-but-finite matrices or published draw centers enter bx math.
    const auto bounded=[](const auto& values){return std::ranges::all_of(values,[](float v){
        return std::isfinite(v)&&std::abs(v)<=128.F;});};
    for(const auto& m:current_pose_)if(!bounded(m))return false;
    for(const auto& m:asset_->bind_world)if(!bounded(m))return false;
    for(const auto& skin:asset_->skins)for(const auto& joint:skin)if(!bounded(joint.inverse_bind))return false;
    for(const auto& stream:asset_->vertex_streams)for(const auto& v:stream)
        if(!bounded(v.position)||(v.normal&&!bounded(*v.normal)))return false;
    for(const auto& stream:asset_->morph_delta_streams)for(const auto& delta:stream)
        if(!bounded(delta))return false;
    if(cast_bounds_&&!bounded(*cast_bounds_))return false;
    for(const auto& d:draws_)
    {
        // Authored shader-space camera correction is also outside this first
        // strict slice; never turn it off to get a successful raster.
        if(d.camera_correction||!bounded(d.center)||d.stream>=streams_.size()||!bgfx::isValid(streams_[d.stream])||
            !bgfx::isValid(d.index)||!bgfx::isValid(d.texture)||!d.count||
            (d.expression_stream&&(*d.expression_stream>=expression_streams_.size()||
                !bgfx::isValid(expression_streams_[*d.expression_stream]))))return false;
    }
    return true;
}

bool CharacterGpu::CanOrderEyeOverlays(const std::array<float,3>& position,float yaw,
    const std::array<float,3>& eye,const std::array<float,3>& forward,const CameraGeometry* geometry) const
{
    if(!eye_overlay_stacks_)return true;
    if(!std::isfinite(yaw)||!std::ranges::all_of(position,[](float v){return std::isfinite(v);}))return false;
    float model[16];bx::mtxSRT(model,1,1,1,0,yaw,0,position[0],position[1],position[2]);
    return BuildColorBlendOrder(model,eye,forward,geometry).has_value();
}

bool CharacterGpu::Submit(bgfx::ViewId view, const std::array<float,3>& position, float yaw,
    const std::array<float,3>& eye, const std::array<float,3>& forward, bool transparent, bool eye_detail, bool hair_detail, bool face_detail, bool perspective,
    const std::function<void(const float*,const char*,const char*)>& bind_ramp,Pass pass,
    bgfx::TextureHandle hard_depth,const std::array<float,4>& depth_uv,const CameraGeometry* geometry,
    bool camera_correction,unsigned bangs_owner,bool styled_material_art,const StaticFaceOwnershipLight* static_face_ownership) const
{
    // Explicit static-only typed source; no legacy pose, SDF, alpha or
    // material guide may reinterpret this additional scalar.
    if(static_face_ownership){
        const auto& key=static_face_ownership->direction;
        if(!static_asset_||!static_asset_->AuthoredFaceOwnership()||asset_||
           !std::ranges::all_of(key,[](float v){return std::isfinite(v);})||
           std::abs(std::hypot(key[0],key[1],key[2])-1.F)>.002F||
           !std::ranges::all_of(static_face_ownership->tint,[](float v){return std::isfinite(v)&&v>=0.F&&v<=2.F;}))
            return false;
    }
    const bool hard=pass==Pass::HardDepth || pass==Pass::HardDepthAll, mark=pass==Pass::BangsStencil, reveal=pass==Pass::Reveal;
    const auto owner=NprStencil::BangsOwner(bangs_owner);
    if ((mark || reveal) && !owner) return true; // Invalid or unassigned owner must not reveal.
    if ((hard || mark) && transparent) return true;
    if ((mark || reveal) && (!face_layers_ || (reveal && (!transparent || !bgfx::isValid(hard_depth))))) return true;
    float model[16];
    bx::mtxSRT(model,1,1,1,0,yaw,0,position[0],position[1],position[2]);
    const float reveal_weight=reveal && asset_ ? FaceRevealViewWeight(*asset_,current_pose_,model,eye,forward,perspective) : 0.F;
    if (reveal && reveal_weight<=0.F) return true;
    std::vector<const Draw*> ordered;
    for (const auto& draw : draws_)
        if (draw.transparent == transparent && (pass!=Pass::HardDepth || draw.face_layer!=FaceLayerRole::BangsOccluder) &&
            (!mark || draw.face_layer==FaceLayerRole::BangsOccluder) &&
            (!reveal || draw.face_layer==FaceLayerRole::RevealLine))
            ordered.push_back(&draw);
    if (transparent&&pass==Pass::Color&&eye_overlay_stacks_)
    {
        const auto rank_order=BuildColorBlendOrder(model,eye,forward,geometry);
        if(!rank_order||rank_order->size()!=ordered.size())return false;
        std::vector<const Draw*> lookup(draws_.size(),nullptr);
        for(const auto* draw:ordered)
        {
            if(draw->primitive>=lookup.size()||lookup[draw->primitive])return false;
            lookup[draw->primitive]=draw;
        }
        ordered.clear();
        for(const auto id:*rank_order)
        {
            if(id>=lookup.size()||!lookup[id])return false;
            ordered.push_back(lookup[id]);lookup[id]=nullptr;
        }
    }
    else if (transparent)
    {
        const auto depth = [&](const Draw* draw) {
            const auto& p = geometry && draw->primitive<geometry->size() && (*geometry)[draw->primitive] ?
                (*geometry)[draw->primitive]->center : draw->center;
            const auto placed = bx::mul(bx::Vec3{p[0],p[1],p[2]},model);
            return bx::dot(bx::sub(placed,{eye[0],eye[1],eye[2]}),{forward[0],forward[1],forward[2]});
        };
        std::stable_sort(ordered.begin(),ordered.end(),[&](auto a,auto b) { return depth(a) > depth(b); });
    }
    for (const auto* draw : ordered)
    {
        const auto& d = *draw;
        const float options[4]{reveal ? 0.001F : d.cutoff,transparent ? 1.0F : 0.0F,eye_detail ? d.eye_catchlight : 0.F,face_detail && d.face_field ? 1.F : 0.F};
        bgfx::setTransform(model);
        BindGeometry(d,geometry);
        bgfx::setIndexBuffer(d.index,0,d.count);
        bgfx::setUniform(options_,options);
        const bool use_material_art=styled_material_art&&pass==Pass::Color&&!transparent;
        const float bias[]{use_material_art ? d.shadow_bias_strength : 0.F,0.F,0.F,0.F};
        bgfx::setUniform(shadow_bias_,bias);
        const auto guide=use_material_art&&d.ramp_normal_guide ?
            ResolveRampNormalGuide(*d.ramp_normal_guide,model,current_pose_) : std::array<float,4>{};
        bgfx::setUniform(ramp_normal_guide_,guide.data());
        const bool requested_face=static_face_ownership&&use_material_art&&d.semantic=="Skin"&&d.region=="Face";
        const bool owned_face=requested_face&&!d.face_field&&!d.camera_correction&&!d.ramp_normal_guide&&
            d.shadow_bias_strength==0.F&&d.face_layer==FaceLayerRole::None&&!d.eye_overlay_stack;
        if(requested_face&&!owned_face)return false;
        const auto key=owned_face?static_face_ownership->direction:std::array<float,3>{};
        const auto tint=owned_face?static_face_ownership->tint:std::array<float,3>{1.F,1.F,1.F};
        const float ownership_key[]{key[0],key[1],key[2],owned_face?1.F:0.F};
        const float ownership_tint[]{tint[0],tint[1],tint[2],1.F};
        // Reset every character-shader draw, including legacy/depth/alpha.
        // Outline and cast shader programs have no ownership inputs.
        bgfx::setUniform(static_face_key_,ownership_key);bgfx::setUniform(static_face_tint_,ownership_tint);
        const float impact[]{impact_amount_,exposure_linear_[0],exposure_linear_[1],exposure_linear_[2]};
        bgfx::setUniform(impact_,impact);
        BindCameraCorrection(d,model,eye,perspective && camera_correction);
        const float lighting_view[4]{perspective ? eye[0] : -forward[0],
            perspective ? eye[1] : -forward[1],perspective ? eye[2] : -forward[2],perspective ? 1.F : 0.F};
        bgfx::setUniform(view_,lighting_view);
        const auto band = hair_detail ? d.hair_band : std::array<float,4>{};
        bgfx::setUniform(hair_band_,band.data());
        bgfx::setUniform(hair_art_,d.hair_art.data());
        const auto hair_flags=d.hair_mask_mips ? d.sampler_flags & ~(BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MIP_POINT) : d.sampler_flags;
        bgfx::setTexture(1,hair_sampler_,d.hair_texture,hair_flags);
        const auto paint=(face_detail&&d.face_field&&d.face_field->painted_shadow)
            ? *d.face_field->painted_shadow : CharacterFacePaintedShadow{};
        const float paint_uniform[]{paint.tint_linear[0],paint.tint_linear[1],paint.tint_linear[2],paint.strength};
        bgfx::setUniform(face_paint_,paint_uniform);
        if (d.face_field && face_detail)
        {
            const auto head = d.face_field->head;
            float inverse[16], delta[16], world_head[16];
            bx::mtxInverse(inverse,asset_->bind_world[head].data());
            bx::mtxMul(delta,inverse,current_pose_[head].data());
            bx::mtxMul(world_head,delta,model);
            const float facing = asset_->faces_negative_z ? -1.F : 1.F;
            const float front[4]{world_head[8]*facing,world_head[9]*facing,world_head[10]*facing,
                d.face_field->uv_rect ? 1.F : 0.F};
            const auto rect = d.face_field->uv_rect.value_or(std::array{0.F,0.F,1.F,1.F});
            bgfx::setUniform(face_uv_rect_,rect.data());
            const float right[4]{-world_head[0]*facing,-world_head[1]*facing,-world_head[2]*facing,
                d.face_field->shadow_fill_luma};
            bgfx::setUniform(face_field_,d.face_field->parameters.data());
            bgfx::setUniform(face_forward_,front);
            bgfx::setUniform(face_right_,right);
            bgfx::setTexture(2,face_sampler_,d.face_texture,BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP);
        }
        // Always explicitly reset both uniforms and sampler, including uninked actors/slots,
        // plain 3D comparison, depth/stencil/reveal. No alpha/depth changes.
        const bool ink=use_material_art&&d.surface_ink.has_value();
        const auto field=ink ? *d.surface_ink : CharacterSurfaceInk{};
        const float ink_params[]{field.half_width_texels,field.max_distance_texels,field.strength,static_cast<float>(field.resolution)};
        const float ink_tint[]{field.tint_linear_rgb[0],field.tint_linear_rgb[1],field.tint_linear_rgb[2],1.F};
        bgfx::setUniform(ink_params_,ink_params);
        bgfx::setUniform(ink_tint_,ink_tint);
        bgfx::setTexture(4,ink_sampler_,ink ? d.ink_texture : white_,BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP);
        bgfx::setTexture(0,sampler_,d.texture,d.sampler_flags);
        bind_ramp(d.color.data(), d.semantic.c_str(), d.region.c_str());
        const auto depth_state = transparent ? BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_SRC_ALPHA,
            BGFX_STATE_BLEND_INV_SRC_ALPHA,BGFX_STATE_BLEND_ONE,BGFX_STATE_BLEND_INV_SRC_ALPHA) : BGFX_STATE_WRITE_Z;
        const auto color_writes=hard || mark ? 0 : BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A;
        const auto depth_test=mark ? BGFX_STATE_DEPTH_TEST_EQUAL :
            reveal ? BGFX_STATE_DEPTH_TEST_GREATER : BGFX_STATE_DEPTH_TEST_LESS;
        if (mark) NprStencil::MarkValue(NprStencil::bangs_owner_mask,*owner);
        if (reveal) NprStencil::Compare(NprStencil::bangs_owner_mask,*owner);
        auto uniforms=reveal ? depth_uv : std::array<float,4>{};
        uniforms[3]=reveal_weight;
        bgfx::setUniform(face_reveal_,uniforms.data());
        bgfx::setTexture(3,hard_depth_sampler_,reveal ? hard_depth : white_,
            BGFX_SAMPLER_POINT|BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP);
        bgfx::setState(color_writes|depth_test|BGFX_STATE_MSAA|(mark ? 0 : depth_state));
        bgfx::submit(view,program_);
    }
    return true;
}


void CharacterGpu::SubmitOutline(bgfx::ViewId view,const std::array<float,3>& position,float yaw,
    int width,int height,const std::array<float,3>& light,const ActorOutlineStyle& style,
    const std::array<float,3>& eye,bool perspective,float raster_scale,const CameraGeometry* geometry,OutlinePass pass) const
{
    float model[16];
    bx::mtxSRT(model,1,1,1,0,yaw,0,position[0],position[1],position[2]);
    const float ink[]{style.linear_ink[0],style.linear_ink[1],style.linear_ink[2],1.F};
    const float exact[]{static_cast<float>(width),static_cast<float>(height),0.F,0.F};
    const auto bind = [&](const Draw& d,const float* pixels,float cutoff)
    {
        const float options[]{cutoff,d.color[3],0.F,0.F};
        bgfx::setTransform(model);
        BindGeometry(d,geometry);
        bgfx::setIndexBuffer(d.index,0,d.count);
        bgfx::setTexture(0,sampler_,d.texture,d.sampler_flags);
        bgfx::setUniform(options_,options);
        const float impact[]{impact_amount_,exposure_linear_[0],exposure_linear_[1],exposure_linear_[2]};
        bgfx::setUniform(impact_,impact);
        bgfx::setUniform(outline_viewport_,pixels);
        const float direction[]{light[0],light[1],light[2],d.use_outline_vertex_alpha ? 1.F : 0.F};
        bgfx::setUniform(outline_light_,direction);
        bgfx::setUniform(outline_ink_,ink);
        BindCameraCorrection(d,model,eye,perspective);
    };
    // Stencil the visible character coverage, including meaningful alpha
    // coverage from transparent materials, using the same posed streams.
    // Multiple actor submissions must complete every Coverage pass before any Hull.
    if (pass!=OutlinePass::Hull) for (const auto& d : draws_)
    {
        bind(d,exact,d.transparent ? 0.12F : d.cutoff);
        bgfx::setState(BGFX_STATE_DEPTH_TEST_LEQUAL|BGFX_STATE_MSAA);
        NprStencil::Mark(NprStencil::outline);
        bgfx::submit(view,outline_program_);
    }
    // The hull cannot paint through real foreground props or inside the actor.
    // Blended cards help mask the interior but do not generate their own hull.
    if (pass!=OutlinePass::Coverage) for (const auto& d : draws_)
    {
        if (d.transparent || d.outline_width_scale <= 0.F) continue;
        const float viewport[]{static_cast<float>(width),static_cast<float>(height),
            std::min(6.F,style.shadow_pixels*d.outline_width_scale)*raster_scale,
            std::min(6.F,style.lit_pixels*d.outline_width_scale)*raster_scale};
        bind(d,viewport,d.cutoff);
        bgfx::setState(BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A|BGFX_STATE_DEPTH_TEST_LESS|BGFX_STATE_CULL_CW|BGFX_STATE_MSAA);
        NprStencil::Compare(NprStencil::outline,0);
        bgfx::submit(view,outline_program_);
    }
}
