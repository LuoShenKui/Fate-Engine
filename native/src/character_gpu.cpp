#include "character_gpu.h"
#include <bimg/decode.h>
#include <bx/allocator.h>
#include <bx/math.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

#ifdef FATE_NATIVE_CHARACTER_SHADERS
#include "fs_character.h"
#include "vs_character.h"
#include "vs_actor_outline.h"
#include "fs_actor_outline.h"
#endif

namespace
{
struct Vertex { std::array<float,3> position, normal; std::array<float,2> uv; };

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

bgfx::TextureHandle UploadImage(const CharacterImage& image, std::size_t& budget, bool srgb = true,
    std::uint8_t cutout_mip_threshold = 0)
{
    bx::DefaultAllocator allocator;
    bimg::ImageContainer info{};
    const auto bytes = static_cast<std::uint32_t>(image.encoded.size());
    if (!bimg::imageParseInfo(&allocator, info, image.encoded.data(), bytes) ||
        !info.m_width || !info.m_height || info.m_width > 4096 || info.m_height > 4096) return BGFX_INVALID_HANDLE;
    const auto size = static_cast<std::size_t>(info.m_width) * info.m_height * 4;
    if (size > budget) return BGFX_INVALID_HANDLE;
    auto* rgba = bimg::imageParse(&allocator, image.encoded.data(), bytes, bimg::TextureFormat::RGBA8);
    if (!rgba) return BGFX_INVALID_HANDLE;
    bgfx::TextureHandle result = BGFX_INVALID_HANDLE;
    if (rgba->m_size == size && rgba->m_width == info.m_width && rgba->m_height == info.m_height)
    {
        const auto flags = srgb ? BGFX_TEXTURE_SRGB : BGFX_TEXTURE_NONE;
        if (cutout_mip_threshold && (rgba->m_width>1 || rgba->m_height>1))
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
    bimg::imageFree(rgba);
    return result;
}

// Weighted joint normals use the cofactor of each combined linear transform.
bool Normal(const SkinVertex& v, std::span<const SkinJoint> skin,
    std::span<const CharacterMatrix> world, std::array<float, 3>& out)
{
    bx::Vec3 normal{0,0,0};
    if (!v.normal) return false;
    for (std::size_t i = 0; i < 4; ++i)
    {
        if (v.weights[i] == 0) continue;
        const auto& joint = skin[v.joints[i]];
        float matrix[16];
        bx::mtxMul(matrix, joint.inverse_bind.data(), world[joint.node].data());
        const bx::Vec3 x{matrix[0],matrix[1],matrix[2]}, y{matrix[4],matrix[5],matrix[6]}, z{matrix[8],matrix[9],matrix[10]};
        const auto cx = bx::cross(y,z), cy = bx::cross(z,x), cz = bx::cross(x,y);
        const auto determinant = bx::dot(x,cx);
        if (!std::isfinite(determinant) || std::abs(determinant) < 1.0e-10F) return false;
        const auto n = *v.normal;
        auto value = bx::add(bx::add(bx::mul(cx,n[0]),bx::mul(cy,n[1])),bx::mul(cz,n[2]));
        normal = bx::add(normal,bx::mul(value,v.weights[i]/determinant));
    }
    const auto length = bx::dot(normal,normal);
    if (!std::isfinite(length) || length < 1.0e-10F) return false;
    normal = bx::normalize(normal);
    out = {normal.x,normal.y,normal.z};
    return true;
}
}

CharacterGpu::~CharacterGpu()
{
    for (const auto& d : draws_) if (bgfx::isValid(d.index)) bgfx::destroy(d.index);
    for (auto h : streams_) if (bgfx::isValid(h)) bgfx::destroy(h);
    for (auto h : images_) if (bgfx::isValid(h)) bgfx::destroy(h);
    for (const auto& m : hair_cutout_textures_) if (bgfx::isValid(m.handle)) bgfx::destroy(m.handle);
    for (auto h : mask_images_) if (bgfx::isValid(h)) bgfx::destroy(h);
    for (auto u : {hair_sampler_,hair_band_,view_,face_sampler_,face_field_,face_right_,face_forward_,outline_viewport_,outline_light_,outline_ink_,camera_correction_}) if (bgfx::isValid(u)) bgfx::destroy(u);
    if (bgfx::isValid(white_)) bgfx::destroy(white_);
    if (bgfx::isValid(program_)) bgfx::destroy(program_);
    if (bgfx::isValid(outline_program_)) bgfx::destroy(outline_program_);
    if (bgfx::isValid(sampler_)) bgfx::destroy(sampler_);
    if (bgfx::isValid(options_)) bgfx::destroy(options_);
    if (bgfx::isValid(camera_correction_)) bgfx::destroy(camera_correction_);
}

bool CharacterGpu::Initialize(const SkinnedCharacter& asset)
{
#ifndef FATE_NATIVE_CHARACTER_SHADERS
    (void)asset;
    return false;
#else
    if (asset_) return false;
    asset_ = &asset;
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
    sampler_ = bgfx::createUniform("s_characterBase",bgfx::UniformType::Sampler);
    options_ = bgfx::createUniform("u_characterOptions",bgfx::UniformType::Vec4);
    camera_correction_ = bgfx::createUniform("u_cameraCorrection",bgfx::UniformType::Vec4,4);
    hair_sampler_ = bgfx::createUniform("s_characterHair",bgfx::UniformType::Sampler);
    hair_band_ = bgfx::createUniform("u_characterHairBand",bgfx::UniformType::Vec4);
    view_ = bgfx::createUniform("u_characterView",bgfx::UniformType::Vec4);
    face_sampler_ = bgfx::createUniform("s_characterFace",bgfx::UniformType::Sampler);
    face_field_ = bgfx::createUniform("u_characterFaceField",bgfx::UniformType::Vec4);
    face_right_ = bgfx::createUniform("u_characterFaceRight",bgfx::UniformType::Vec4);
    face_forward_ = bgfx::createUniform("u_characterFaceForward",bgfx::UniformType::Vec4);
    constexpr std::uint32_t white = 0xffffffff;
    white_ = bgfx::createTexture2D(1,1,false,1,bgfx::TextureFormat::RGBA8,0,bgfx::copy(&white,4));
    if (!bgfx::isValid(program_) || !bgfx::isValid(sampler_) || !bgfx::isValid(options_) || !bgfx::isValid(white_)) return false;
    for (auto u : {hair_sampler_,hair_band_,view_,face_sampler_,face_field_,face_right_,face_forward_,outline_viewport_,outline_light_,outline_ink_,camera_correction_}) if (!bgfx::isValid(u)) return false;
    images_.resize(asset.images.size(), BGFX_INVALID_HANDLE);
    mask_images_.resize(asset.images.size(), BGFX_INVALID_HANDLE);
    streams_.resize(asset.vertex_streams.size(), BGFX_INVALID_HANDLE);
    bgfx::VertexLayout layout;
    layout.begin().add(bgfx::Attrib::Position,3,bgfx::AttribType::Float)
        .add(bgfx::Attrib::Normal,3,bgfx::AttribType::Float).add(bgfx::Attrib::TexCoord0,2,bgfx::AttribType::Float).end();
    std::size_t budget = 256U*1024U*1024U;
    for (std::size_t primitive = 0; primitive < asset.primitives.size(); ++primitive)
    {
        const auto& p = asset.primitives[primitive];
        const auto* m = p.material ? &asset.materials[*p.material] : nullptr;
        auto texture = white_;
        std::uint32_t sampler_flags = 0;
        if (m && m->base_texture)
        {
            const auto& binding = asset.textures[*m->base_texture];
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
                    texture = UploadImage(asset.images[image],budget,true,cutoff);
                    if (!bgfx::isValid(texture)) return false;
                    hair_cutout_textures_.push_back({image,cutoff,texture});
                }
                sampler_flags &= ~BGFX_SAMPLER_MIN_POINT;
            }
            else
            {
                if (!bgfx::isValid(images_[image])) images_[image] = UploadImage(asset.images[image],budget);
                if (!bgfx::isValid(images_[image])) return false;
                texture = images_[image];
            }
        }
        auto hair_texture = white_;
        if (m && m->hair_image)
        {
            const auto index = *m->hair_image;
            if (!bgfx::isValid(mask_images_[index])) mask_images_[index] = UploadImage(asset.images[index],budget,false);
            if (!bgfx::isValid(mask_images_[index])) return false;
            hair_texture = mask_images_[index];
        }
        auto face_texture = white_;
        if (m && m->face_field)
        {
            const auto image = m->face_field->image;
            if (!bgfx::isValid(mask_images_[image])) mask_images_[image] = UploadImage(asset.images[image],budget,false);
            if (!bgfx::isValid(mask_images_[image])) return false;
            face_texture = mask_images_[image];
        }
        if (!bgfx::isValid(streams_[p.vertex_stream]))
            streams_[p.vertex_stream] = bgfx::createDynamicVertexBuffer(asset.vertex_streams[p.vertex_stream].size(),layout);
        if (!bgfx::isValid(streams_[p.vertex_stream])) return false;
        const auto index = bgfx::createIndexBuffer(bgfx::copy(p.indices.data(),
            static_cast<std::uint32_t>(p.indices.size()*sizeof(std::uint32_t))),BGFX_BUFFER_INDEX32);
        if (!bgfx::isValid(index)) return false;
        draws_.push_back({p.vertex_stream, static_cast<std::uint32_t>(p.indices.size()), index, texture,
            m ? m->base_color : std::array{1.F,1.F,1.F,1.F},
            m && m->alpha == CharacterMaterial::Alpha::Mask ? m->alpha_cutoff : -1.F, sampler_flags, m && m->alpha == CharacterMaterial::Alpha::Blend, primitive,{},
            m ? m->semantic : "Generic",m ? m->region : "",m ? m->eye_catchlight : 0.F,hair_texture,m ? m->hair_band : std::array<float,4>{},face_texture,m ? m->face_field : std::nullopt, m ? m->outline_width_scale : 1.F, m ? m->camera_correction : std::nullopt});
    }
    return !draws_.empty() && Update(asset.bind_world);
#endif
}

bool CharacterGpu::Update(std::span<const CharacterMatrix> world)
{
    if (!asset_ || world.size() != asset_->bind_world.size()) return false;
    current_pose_.assign(world.begin(),world.end());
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
            const auto position = SkinPosition(in, asset_->skins[p.skin], world);
            if (!position || !Normal(in, asset_->skins[p.skin], world, out.normal)) return false;
            out.position = *position;
            out.uv = in.uv0.value_or(std::array{0.0F,0.0F});
        }
        // Sort whole primitives in view depth using their current posed bounds.
        for (auto& draw : draws_)
        {
            if (!draw.transparent || draw.stream != stream) continue;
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
    return true;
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
            const auto amount=influence*(side<0 ? -c.negative_metres : c.positive_metres);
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

void CharacterGpu::Submit(bgfx::ViewId view, const std::array<float,3>& position, float yaw,
    const std::array<float,3>& eye, const std::array<float,3>& forward, bool transparent, bool eye_detail, bool hair_detail, bool face_detail, bool perspective,
    const std::function<void(const float*,const char*,const char*)>& bind_ramp) const
{
    float model[16];
    bx::mtxSRT(model,1,1,1,0,yaw,0,position[0],position[1],position[2]);
    std::vector<const Draw*> ordered;
    for (const auto& draw : draws_) if (draw.transparent == transparent) ordered.push_back(&draw);
    if (transparent)
    {
        const auto depth = [&](const Draw* draw) {
            const auto& p = draw->center;
            const auto placed = bx::mul(bx::Vec3{p[0],p[1],p[2]},model);
            return bx::dot(bx::sub(placed,{eye[0],eye[1],eye[2]}),{forward[0],forward[1],forward[2]});
        };
        std::stable_sort(ordered.begin(),ordered.end(),[&](auto a,auto b) { return depth(a) > depth(b); });
    }
    for (const auto* draw : ordered)
    {
        const auto& d = *draw;
        const float options[4]{d.cutoff,transparent ? 1.0F : 0.0F,eye_detail ? d.eye_catchlight : 0.F,face_detail && d.face_field ? 1.F : 0.F};
        bgfx::setTransform(model);
        bgfx::setVertexBuffer(0,streams_[d.stream]);
        bgfx::setIndexBuffer(d.index,0,d.count);
        bgfx::setUniform(options_,options);
        BindCameraCorrection(d,model,eye,perspective);
        const float lighting_view[4]{perspective ? eye[0] : -forward[0],
            perspective ? eye[1] : -forward[1],perspective ? eye[2] : -forward[2],perspective ? 1.F : 0.F};
        bgfx::setUniform(view_,lighting_view);
        const auto band = hair_detail ? d.hair_band : std::array<float,4>{};
        bgfx::setUniform(hair_band_,band.data());
        bgfx::setTexture(1,hair_sampler_,d.hair_texture,d.sampler_flags);
        if (d.face_field && face_detail)
        {
            const auto head = d.face_field->head;
            float inverse[16], delta[16], world_head[16];
            bx::mtxInverse(inverse,asset_->bind_world[head].data());
            bx::mtxMul(delta,inverse,current_pose_[head].data());
            bx::mtxMul(world_head,delta,model);
            const float facing = asset_->faces_negative_z ? -1.F : 1.F;
            const float front[4]{world_head[8]*facing,world_head[9]*facing,world_head[10]*facing,0};
            const float right[4]{-world_head[0]*facing,-world_head[1]*facing,-world_head[2]*facing,
                d.face_field->shadow_fill_luma};
            bgfx::setUniform(face_field_,d.face_field->parameters.data());
            bgfx::setUniform(face_forward_,front);
            bgfx::setUniform(face_right_,right);
            bgfx::setTexture(2,face_sampler_,d.face_texture,BGFX_SAMPLER_U_CLAMP|BGFX_SAMPLER_V_CLAMP);
        }
        bgfx::setTexture(0,sampler_,d.texture,d.sampler_flags);
        bind_ramp(d.color.data(), d.semantic.c_str(), d.region.c_str());
        const auto depth_state = transparent ? BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_SRC_ALPHA,
            BGFX_STATE_BLEND_INV_SRC_ALPHA,BGFX_STATE_BLEND_ONE,BGFX_STATE_BLEND_INV_SRC_ALPHA) : BGFX_STATE_WRITE_Z;
        bgfx::setState(BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A|BGFX_STATE_DEPTH_TEST_LESS|BGFX_STATE_MSAA|depth_state);
        bgfx::submit(view,program_);
    }
}


void CharacterGpu::SubmitOutline(bgfx::ViewId view,const std::array<float,3>& position,float yaw,
    int width,int height,const std::array<float,3>& light,const ActorOutlineStyle& style,
    const std::array<float,3>& eye,bool perspective) const
{
    float model[16];
    bx::mtxSRT(model,1,1,1,0,yaw,0,position[0],position[1],position[2]);
    const float direction[]{light[0],light[1],light[2],0.F};
    const float ink[]{style.linear_ink[0],style.linear_ink[1],style.linear_ink[2],1.F};
    constexpr auto preserve_on_fail = BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP;
    constexpr auto mark = BGFX_STENCIL_TEST_ALWAYS | BGFX_STENCIL_FUNC_REF(1) |
        BGFX_STENCIL_FUNC_RMASK(0xff) | preserve_on_fail | BGFX_STENCIL_OP_PASS_Z_REPLACE;
    constexpr auto outside = BGFX_STENCIL_TEST_EQUAL | BGFX_STENCIL_FUNC_REF(0) |
        BGFX_STENCIL_FUNC_RMASK(0xff) | preserve_on_fail | BGFX_STENCIL_OP_PASS_Z_KEEP;
    const float exact[]{static_cast<float>(width),static_cast<float>(height),0.F,0.F};
    const auto bind = [&](const Draw& d,const float* pixels,float cutoff)
    {
        const float options[]{cutoff,d.color[3],0.F,0.F};
        bgfx::setTransform(model);
        bgfx::setVertexBuffer(0,streams_[d.stream]);
        bgfx::setIndexBuffer(d.index,0,d.count);
        bgfx::setTexture(0,sampler_,d.texture,d.sampler_flags);
        bgfx::setUniform(options_,options);
        bgfx::setUniform(outline_viewport_,pixels);
        bgfx::setUniform(outline_light_,direction);
        bgfx::setUniform(outline_ink_,ink);
        BindCameraCorrection(d,model,eye,perspective);
    };
    // Stencil the visible character coverage, including meaningful alpha
    // coverage from transparent materials, using the same posed streams.
    for (const auto& d : draws_)
    {
        bind(d,exact,d.transparent ? 0.12F : d.cutoff);
        bgfx::setState(BGFX_STATE_DEPTH_TEST_LEQUAL|BGFX_STATE_MSAA);
        bgfx::setStencil(mark);
        bgfx::submit(view,outline_program_);
    }
    // The hull cannot paint through real foreground props or inside the actor.
    // Blended cards help mask the interior but do not generate their own hull.
    for (const auto& d : draws_)
    {
        if (d.transparent || d.outline_width_scale <= 0.F) continue;
        const float viewport[]{static_cast<float>(width),static_cast<float>(height),
            std::min(6.F,style.shadow_pixels*d.outline_width_scale),
            std::min(6.F,style.lit_pixels*d.outline_width_scale)};
        bind(d,viewport,d.cutoff);
        bgfx::setState(BGFX_STATE_WRITE_RGB|BGFX_STATE_WRITE_A|BGFX_STATE_DEPTH_TEST_LESS|BGFX_STATE_CULL_CW|BGFX_STATE_MSAA);
        bgfx::setStencil(outside);
        bgfx::submit(view,outline_program_);
    }
}
