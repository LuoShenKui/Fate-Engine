#include "native_project.h"
#include "scene_renderer.h"

#include <algorithm>
#include <array>
#include <iostream>
#include <fstream>
#include <cmath>
#include <limits>
#include <string_view>
#include <vector>

namespace
{
constexpr std::uint16_t width = 320, height = 256;
using Pixel = std::array<std::uint8_t, 4>;
using Image = std::vector<Pixel>;

Image Capture(SceneRenderer& scene, SceneViewportTarget& target)
{
    const auto color = scene.SubmitViewport(target, width, height);
    const auto read = bgfx::createTexture2D(width,height,false,1,bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    if (!bgfx::isValid(color) || !bgfx::isValid(read))
    {
        if (bgfx::isValid(read)) bgfx::destroy(read);
        return {};
    }
    bgfx::blit(SceneRenderer::viewport_view+1,{.handle=read},{.handle=color});
    bgfx::frame();
    Image pixels(static_cast<std::size_t>(width)*height);
    const auto ready = bgfx::read({.handle=read},pixels.data());
    if (ready != UINT32_MAX) while (bgfx::frame() < ready) {}
    bgfx::destroy(read);
    return ready == UINT32_MAX ? Image{} : std::move(pixels);
}

bool VerifyFaceFill(const NativeProject& project)
{
    if (!project.character || !project.anime_ramp) return false;
    auto plain = *project.character;
    auto face_mask = *project.character;
    const auto at = std::ranges::find_if(plain.materials,[](const auto& material) {
        return material.region == "Face" && material.semantic == "Skin" && material.face_field;
    });
    if (at == plain.materials.end() || at->face_field->shadow_fill_luma <= 0.F) return false;
    const auto slot = static_cast<std::size_t>(at - plain.materials.begin());
    at->face_field->shadow_fill_luma = 0.F;
    auto& mask_material = face_mask.materials[slot];
    mask_material.face_field->shadow_fill_luma = 0.F;
    for (std::size_t channel=0; channel<3; ++channel) mask_material.base_color[channel] *= 0.13F;
    const auto p = project.character_position;
    const float front = project.character->faces_negative_z ? -1.F : 1.F;
    const CameraPlacement head{{p[0],p[1]+1.48F,p[2]+front*0.67F},{p[0],p[1]+1.39F,p[2]},true};
    const auto draw = [&](const SkinnedCharacter& actor,unsigned side) {
        SceneRenderer renderer;
        SceneViewportTarget target;
        if (!renderer.Initialize(project.geometry,false) || !renderer.SetCharacter(actor,p)) return Image{};
        renderer.SetCamera(head);
        renderer.SetAnimeProfile(&*project.anime_ramp);
        renderer.SetAnimeEnabled(true);
        const std::array lights{
            std::array{-0.97F,0.12F,-front*0.13F},std::array{0.97F,0.12F,-front*0.13F},
            std::array{0.12F,0.15F,-front},std::array{0.08F,0.14F,front}
        };
        if (!renderer.SetRampLightDirection(lights[side])) return Image{};
        return Capture(renderer,target);
    };
    std::array<Image,2> side_images;
    std::array<std::vector<bool>,2> side_face;
    std::array<std::size_t,3> lit_pixels{};
    std::size_t leaked=0, direction=0, reduced=0;
    for (unsigned side=0; side<lit_pixels.size(); ++side)
    {
        const auto baseline = draw(plain,side);
        const auto mask = draw(face_mask,side);
        const auto filled = draw(*project.character,side);
        if (baseline.empty() || mask.size()!=baseline.size() ||
            filled.size()!=baseline.size() || draw(plain,side)!=baseline) return false;
        if (side<2) side_face[side].resize(baseline.size());
        for (std::size_t i=0; i<baseline.size(); ++i)
        {
            if (side<2) side_face[side][i] = baseline[i]!=mask[i];
            if (baseline[i]==filled[i]) continue;
            if (baseline[i]==mask[i]) ++leaked;
            for (unsigned c=0; c<3; ++c)
                if (filled[i][c] < baseline[i][c]) ++reduced;
            if (filled[i][3] != baseline[i][3]) return false;
            ++lit_pixels[side];
        }
        if (side<2) side_images[side]=std::move(filled);
    }
    for (std::size_t i=0; i<side_images[0].size(); ++i)
        direction += side_face[0][i] && side_face[1][i] && side_images[0][i]!=side_images[1][i];
    const auto front_plain = draw(plain,3);
    const auto front_filled = draw(*project.character,3);
    const bool front_unchanged = !front_plain.empty() && front_plain == front_filled;
    std::cout << "Face fill left/right/back " << lit_pixels[0] << '/' << lit_pixels[1] << '/' << lit_pixels[2]
        << "; leaked outside skin slot=" << leaked << "; darker channels=" << reduced
        << "; Face pixels still change left/right=" << direction << "; frontal light unchanged="
        << front_unchanged << "; legacy restoration exact.\n";
    return lit_pixels[0]>25 && lit_pixels[1]>25 && lit_pixels[2]>25 && leaked==0 && reduced==0 && direction>50 && front_unchanged;
}

bool VerifyHairMips(const NativeProject& project)
{
    if (!project.character || !project.anime_ramp) return false;
    auto unmipped = *project.character;
    auto marker = unmipped;
    auto marker_mipped = *project.character;
    unsigned marked=0;
    for (std::size_t m=0; m<unmipped.materials.size(); ++m)
    {
        if (!unmipped.materials[m].hair_cutout_mips) continue;
        unmipped.materials[m].hair_cutout_mips = false;
        if (unmipped.materials[m].semantic != "Hair" ||
            unmipped.materials[m].alpha != CharacterMaterial::Alpha::Mask) return false;
        marker.materials[m].hair_cutout_mips = false;
        marker.materials[m].base_color[0] += 0.58F;
        marker_mipped.materials[m].base_color[0] += 0.58F;
        ++marked;
    }
    if (marked != 2) return false;
    using Frames = std::array<Image,8>;
    const auto p = project.character_position;
    const auto front = project.character->faces_negative_z ? -1.F : 1.F;
    const auto render = [&](const SkinnedCharacter& actor) {
        SceneRenderer renderer;
        SceneViewportTarget target;
        Frames frames;
        if (!renderer.Initialize(project.geometry,false) || !renderer.SetCharacter(actor,p)) return frames;
        renderer.SetAnimeProfile(&*project.anime_ramp);
        renderer.SetAnimeEnabled(true);
        if (!renderer.SetRampLightDirection({0.32F,0.44F,front*0.82F})) return frames;
        for (std::size_t i=0; i<frames.size(); ++i)
        {
            const auto x = static_cast<float>(i)*0.003F;
            // A small sideways motion at a minified, front-quarter view makes
            // sparse cutout detail cross subpixels without panning the whole scene.
            renderer.SetCamera({{p[0]+0.58F+x,p[1]+1.56F,p[2]+front*2.95F},
                {p[0]+x,p[1]+1.24F,p[2]},true});
            frames[i] = Capture(renderer,target);
        }
        return frames;
    };
    const auto old = render(unmipped), filtered = render(*project.character);
    const auto old_zone = render(marker), new_zone = render(marker_mipped);
    std::size_t changed=0, leaked=0, stable_old=0, stable_new=0;
    for (std::size_t frame=0; frame<old.size(); ++frame)
    {
        const auto& a=old[frame]; const auto& b=filtered[frame];
        if (a.empty() || b.size()!=a.size() || old_zone[frame].size()!=a.size() || new_zone[frame].size()!=a.size()) return false;
        for (std::size_t px=0; px<a.size(); ++px)
        {
            const bool area = old_zone[frame][px]!=a[px] || new_zone[frame][px]!=b[px];
            if (a[px] != b[px])
            {
                ++changed;
                leaked += !area;
            }
            if (frame==0 || !area ||
                (old_zone[frame-1][px] == old[frame-1][px] && new_zone[frame-1][px] == filtered[frame-1][px])) continue;
            for (unsigned c=0;c<3;++c)
            {
                stable_old += std::abs(int(a[px][c])-int(old[frame-1][px][c]));
                stable_new += std::abs(int(b[px][c])-int(filtered[frame-1][px][c]));
            }
        }
    }
    const bool exact_repeat = render(*project.character)==filtered;
    std::cout << "Masked hair mip comparison: changed=" << changed << ", outside tagged hair=" << leaked
        << ", subpixel-motion RGB variation before/after=" << stable_old << '/' << stable_new
        << ", exact repeat=" << exact_repeat << '\n';
    return changed>40 && leaked==0 && stable_new<stable_old && exact_repeat;
}

bool VerifyCorrectiveSweep(const NativeProject& old,const NativeProject& tuned,const char* receipt_path)
{
    if (!old.character || !tuned.character || !old.character_motion || !old.SelectedFidelity() ||
        !tuned.SelectedFidelity() || old.bricks.empty()) return false;
    if (old.scene_runtime_sha256!=tuned.scene_runtime_sha256 ||
        old.character_runtime_sha256!=tuned.character_runtime_sha256 ||
        old.recipe_sha256!=tuned.recipe_sha256 || old.character_motion_sha256!=tuned.character_motion_sha256 ||
        old.character_material_sha256.empty() ||
        old.character_material_sha256==tuned.character_material_sha256)
        return false;
    const auto& look=*old.SelectedFidelity();
    auto face=*old.character,eye=*old.character;
    unsigned authored=0,eyes=0;
    for (std::size_t index=0;index<face.materials.size();++index)
    {
        if (tuned.character->materials[index].camera_correction)
        {
            face.materials[index].base_color[0]*=0.18F;
            ++authored;
        }
        if (eye.materials[index].semantic=="Eye")
        {
            eye.materials[index].base_color[0]+=0.6F;
            ++eyes;
        }
    }
    if (authored!=1 || eyes==0) return false;
    SceneViewportTarget viewport;
    SceneRenderer old_scene,new_scene,skin_mask,eye_mask;
    const auto position=old.character_position;
    NativeCharacterMotion motion;
    const auto seconds=old.character_motion->duration_seconds*0.12F;
    if (!motion.Initialize(*old.character,*old.character_motion) || !motion.SampleLoop(seconds)) return false;
    const std::array<SceneRenderer*,4> renderers{&old_scene,&new_scene,&skin_mask,&eye_mask};
    const std::array<const SkinnedCharacter*,4> assets{old.character.get(),tuned.character.get(),&face,&eye};
    const auto door=PoseFromDoorHinge(old.bricks[0].position,false);
    for (std::size_t i=0;i<renderers.size();++i)
    {
        auto& r=*renderers[i];
        if (!r.Initialize(old.geometry,false) || !r.SetCharacter(*assets[i],position) ||
            !r.SetDoorPose(door) || !r.SetCharacterPose(motion.WorldPose())) return false;
        r.ApplyFidelity(look);
    }
    struct Sample
    {
        int degrees{};
        std::size_t count{}, rgb_l1{}, outside{}, eyes{};
    };
    constexpr int limit=105,increment=3;
    constexpr float rad=0.01745329252F;
    const auto front=old.character->faces_negative_z?-1.F:1.F;
    std::vector<Sample> sweep;
    Image start,neutral;
    for (int degrees=-limit;degrees<=limit;degrees+=increment)
    {
        const float angle=degrees*rad;
        constexpr float radius=0.76F;
        const CameraPlacement camera{{position[0]+std::sin(angle)*radius,position[1]+1.45F,
            position[2]+front*std::cos(angle)*radius},{position[0],position[1]+1.42F,position[2]},true};
        for (auto* r:renderers) r->SetCamera(camera);
        const auto base=Capture(old_scene,viewport);
        const auto corrected=Capture(new_scene,viewport);
        const auto skin=Capture(skin_mask,viewport);
        const auto eye_image=Capture(eye_mask,viewport);
        if (base.empty() || corrected.size()!=base.size() || skin.size()!=base.size() || eye_image.size()!=base.size())
            return false;
        Sample sample{degrees};
        for (int y=0;y<height;++y)
        for (int x=0;x<width;++x)
        {
            const auto px=std::size_t(y)*width+x;
            if (corrected[px]==base[px]) continue;
            ++sample.count;
            sample.eyes+=eye_image[px]!=base[px];
            for (std::size_t c=0;c<3;++c)
                sample.rgb_l1+=std::abs(int(corrected[px][c])-int(base[px][c]));
            bool near_skin=false;
            for (int dy=-4;dy<=4 && !near_skin;++dy)
            for (int dx=-4;dx<=4;++dx)
            {
                if (x+dx<0 || x+dx>=width || y+dy<0 || y+dy>=height) continue;
                const auto at=std::size_t(y+dy)*width+x+dx;
                if (skin[at]!=base[at]) { near_skin=true; break; }
            }
            sample.outside+=!near_skin;
        }
        if (degrees==-limit) start=corrected;
        if (degrees==0) neutral=corrected;
        sweep.push_back(sample);
    }
    const auto magnitude=[](std::size_t a,std::size_t b) { return a>b ? a-b : b-a; };
    std::size_t peak_delta=0,peak_jump=0,peak_pixel_count=0,peak_pixel_jump=0;
    std::size_t leaked=0,eye_touched=0,forbidden=0,changed_frames=0;
    for (std::size_t n=0;n<sweep.size();++n)
    {
        const auto& s=sweep[n];
        peak_delta=std::max(peak_delta,s.rgb_l1);
        peak_pixel_count=std::max(peak_pixel_count,s.count);
        if (n)
        {
            peak_jump=std::max(peak_jump,magnitude(s.rgb_l1,sweep[n-1].rgb_l1));
            peak_pixel_jump=std::max(peak_pixel_jump,magnitude(s.count,sweep[n-1].count));
        }
        leaked+=s.outside;
        eye_touched+=s.eyes;
        changed_frames+=s.count>0;
        // The head pose is actual Ozz animation; the exact activation angles
        // follow its basis, so test broad regions safely away from transitions.
        if (std::abs(s.degrees)<=9 || std::abs(s.degrees)>=102) forbidden+=s.count;
    }
    const auto at_angle=[&](int degrees,const Image& expected) {
        const float a=degrees*rad;
        const CameraPlacement camera{{position[0]+std::sin(a)*0.76F,position[1]+1.45F,
            position[2]+front*std::cos(a)*0.76F},{position[0],position[1]+1.42F,position[2]},true};
        new_scene.SetCamera(camera);
        return Capture(new_scene,viewport)==expected;
    };
    const bool exact_roundtrip=at_angle(0,neutral) && at_angle(-limit,start);
    std::cout << "Continuous corrective: " << sweep.size() << " retained samples, " << changed_frames
        << " changed; RGB L1 peak/adjacent jump " << peak_delta << '/' << peak_jump
        << ", changed pixel peak/adjacent jump " << peak_pixel_count << '/' << peak_pixel_jump
        << ", isolated skin leak/eye/front-rear pixels " << leaked << '/' << eye_touched << '/' << forbidden
        << "; return images exact " << exact_roundtrip << ".\n";
    const bool pass=peak_delta>500 && changed_frames>=24 && peak_jump*3<peak_delta &&
        peak_pixel_jump*3<peak_pixel_count && leaked==0 && eye_touched==0 && forbidden==0 && exact_roundtrip;
    std::ofstream out(receipt_path,std::ios::binary|std::ios::trunc);
    out<<std::boolalpha<<"{\n\"schema\":\"fate.native.camera-corrective-sweep.v1\","
       <<"\n\"renderer\":\"Vulkan offscreen\",\"held_ozz_seconds\":"<<seconds
       <<",\n\"scene_sha256\":\""<<old.scene_runtime_sha256<<"\",\"character_sha256\":\""<<old.character_runtime_sha256<<"\""
       <<",\n\"motion_sha256\":\""<<old.character_motion_sha256<<"\",\"material_legacy_sha256\":\""
       <<old.character_material_sha256<<"\",\"material_corrective_sha256\":\""<<tuned.character_material_sha256<<"\""
       <<",\n\"width\":"<<width<<",\"height\":"<<height
       <<",\n\"passed\":"<<pass<<",\"exact_roundtrip\":"<<exact_roundtrip
       <<",\n\"peak_delta\":"<<peak_delta<<",\"peak_adjacent_delta\":"<<peak_jump
       <<",\n\"samples\":[\n";
    for (std::size_t i=0;i<sweep.size();++i)
    {
        const auto& s=sweep[i];
        if (i) out<<",\n";
        out<<"{\"azimuth_degrees\":"<<s.degrees<<",\"changed_pixels\":"<<s.count<<",\"rgb_l1\":"<<s.rgb_l1
           <<",\"outside_skin\":"<<s.outside<<",\"eye_pixels\":"<<s.eyes<<'}';
    }
    out<<"\n]}\n";
    out.close();
    return pass && static_cast<bool>(out);
}

bool VerifyCameraCorrection(const NativeProject& old,const NativeProject& tuned)
{
    if (!old.character || !tuned.character || !old.character_motion || !old.SelectedFidelity() ||
        !tuned.SelectedFidelity() || old.bricks.empty()) return false;
    const auto& look=*old.SelectedFidelity();
    auto positive=*tuned.character,negative=*tuned.character,marker=*old.character;
    auto eye_marker=*old.character;
    unsigned authored=0, eye_count=0;
    for (std::size_t m=0;m<positive.materials.size();++m)
    {
        const auto& original=old.character->materials[m];
        if (original.semantic=="Eye")
        {
            eye_marker.materials[m].base_color[0]+=0.6F;
            ++eye_count;
        }
        if (!positive.materials[m].camera_correction) continue;
        if (original.camera_correction || original.semantic!="Skin" || original.region!="Face") return false;
        ++authored;
        positive.materials[m].camera_correction->negative_metres=0.F;
        negative.materials[m].camera_correction->positive_metres=0.F;
        marker.materials[m].base_color[0]*=0.18F;
    }
    if (authored!=1 || eye_count==0) return false;
    NativeCharacterMotion pose;
    if (!pose.Initialize(*old.character,*old.character_motion)) return false;
    const auto p=old.character_position;
    const auto front=old.character->faces_negative_z?-1.F:1.F;
    using Angles=std::array<Image,8>;
    const auto render=[&](const SkinnedCharacter& figure,bool ink,bool occluded=false) {
        SceneRenderer renderer;
        SceneViewportTarget target;
        Angles out;
        if (!renderer.Initialize(old.geometry,false) || !renderer.SetCharacter(figure,p) ||
            !renderer.SetDoorPose(PoseFromDoorHinge(old.bricks[0].position,false))) return out;
        renderer.ApplyFidelity(look);
        renderer.SetOutlineEnabled(ink);
        constexpr std::array<float,8> angle{0,0.11F,-0.11F,0.91F,-0.91F,2.5F,0.91F,-0.91F};
        for (std::size_t n=0;n<out.size();++n)
        {
            const auto radius=n<6?0.76F:2.4F;
            // One common held pose for the angular isolation gate; the room
            // cameras use a second authentic pose rather than bind geometry.
            if (!pose.SampleLoop(old.character_motion->duration_seconds*(n<6?0.12F:0.56F)) ||
                !renderer.SetCharacterPose(pose.WorldPose())) return out;
            if (occluded)
            {
                // Move the actual door collider-shaped render proxy between
                // this camera and the cheeks. There is no synthetic mesh.
                const float reach=radius*0.48F;
                const DoorPose occluder{{p[0]+std::sin(angle[n])*reach,p[1]+1.44F,
                    p[2]+front*std::cos(angle[n])*reach},0.F};
                if (!renderer.SetDoorPose(occluder)) return out;
            }
            renderer.SetCamera({{p[0]+std::sin(angle[n])*radius,p[1]+1.45F,p[2]+front*std::cos(angle[n])*radius},
                {p[0],p[1]+1.42F,p[2]},true});
            out[n]=Capture(renderer,target);
        }
        return out;
    };
    const auto baseline=render(*old.character,true), both=render(*tuned.character,true),
        pos=render(positive,true),neg=render(negative,true),skin=render(marker,true),eyes=render(eye_marker,true);
    const auto flat_base=render(*old.character,false),flat_both=render(*tuned.character,false);
    std::array<std::size_t,8> delta{};
    std::size_t leaked=0, eye_delta=0, ink_delta=0;
    for (std::size_t n=0;n<baseline.size();++n)
    {
        const auto& a=baseline[n];
        if (a.empty()) return false;
        for (const auto* image : {&both[n],&pos[n],&neg[n],&skin[n],&eyes[n],&flat_base[n],&flat_both[n]})
            if (image->size()!=a.size()) return false;
        if (n==3 || n==6) { if (neg[n]!=a || pos[n]!=both[n]) return false; }
        if (n==4 || n==7) { if (pos[n]!=a || neg[n]!=both[n]) return false; }
        for (int y=0;y<height;++y)
        for (int x=0;x<width;++x)
        {
            const auto at=std::size_t(y)*width+x;
            if (a[at]==both[n][at]) continue;
            ++delta[n];
            eye_delta+=a[at]!=eyes[n][at];
            ink_delta+=flat_both[n][at]==flat_base[n][at];
            bool in_scope=false;
            for (int dy=-4;dy<=4 && !in_scope;++dy)
            for (int dx=-4;dx<=4;++dx)
            {
                if (x+dx<0 || x+dx>=width || y+dy<0 || y+dy>=height) continue;
                const auto i=std::size_t(y+dy)*width+x+dx;
                if (a[i]!=skin[n][i]) { in_scope=true; break; }
            }
            leaked+=!in_scope;
        }
    }
    const auto covered_base=render(*old.character,true,true),covered_tuned=render(*tuned.character,true,true);
    const bool hidden=!covered_base[3].empty() && covered_base==covered_tuned &&
        covered_base[3]!=baseline[3] && covered_base[4]!=baseline[4];
    std::cout << "Signed original cheek corrective: near left/right " << delta[4] << '/' << delta[3]
        << ", far left/right " << delta[7] << '/' << delta[6] << ", frontal/rear "
        << delta[0]+delta[1]+delta[2]+delta[5] << ", off-skin neighborhood " << leaked << ", eye pixels "
        << eye_delta << ", ink-only " << ink_delta << ", real door fully hides correction=" << hidden
        << "; signed side weights are independent.\n";
    return !delta[0] && !delta[1] && !delta[2] && !delta[5] &&
        delta[3]>25 && delta[4]>25 && delta[6]>3 && delta[7]>3 &&
        leaked==0 && eye_delta==0 && hidden && render(*old.character,true)==baseline;
}

bool VerifyActorLight(const NativeProject& project,const NativeProject& alternate)
{
    if (!project.character || !project.character_motion || project.bricks.empty() ||
        !project.active_fidelity || !alternate.active_fidelity) return false;
    const auto& room=*project.SelectedFidelity();
    const auto& separated=*alternate.SelectedFidelity();
    if (room.actor_key_light || !separated.actor_key_light || !room.face || !room.hair || !room.outlines ||
        room.key_light!=separated.key_light || room.signed_ramp_sha256!=separated.signed_ramp_sha256)
        return false;
    auto face=*project.character;
    auto hair=*project.character;
    unsigned skin_slots=0,hair_slots=0;
    for (std::size_t i=0;i<face.materials.size();++i)
    {
        auto& skin_slot=face.materials[i];
        if (skin_slot.region=="Face" && skin_slot.semantic=="Skin")
        {
            skin_slot.base_color[0]*=0.2F;
            ++skin_slots;
        }
        auto& hair_slot=hair.materials[i];
        if (hair_slot.semantic=="Hair")
        {
            hair_slot.base_color[0]+=0.42F;
            ++hair_slots;
        }
    }
    if (!skin_slots || !hair_slots) return false;
    SceneViewportTarget target;
    SceneRenderer actor,background,face_marker,hair_marker;
    const auto p=project.character_position;
    NativeCharacterMotion pose;
    if (!pose.Initialize(*project.character,*project.character_motion)) return false;
    for (auto* scene : {&actor,&background,&face_marker,&hair_marker})
        if (!scene->Initialize(project.geometry,false)) return false;
    if (!actor.SetCharacter(*project.character,p) || !face_marker.SetCharacter(face,p) || !hair_marker.SetCharacter(hair,p))
        return false;
    const float front=project.character->faces_negative_z?-1.F:1.F;
    std::size_t skin_changed=0,hair_changed=0,outline_changed=0,environment_changed=0,actor_changed=0;
    for (unsigned n=0;n<3;++n)
    {
        const float f=n/2.F;
        const CameraPlacement camera{{p[0]+0.24F*f,p[1]+1.48F,p[2]+front*(0.74F+1.95F*f)},
            {p[0],p[1]+1.38F-0.45F*f,p[2]},true};
        const auto door=PoseFromDoorHinge(project.bricks[0].position,false);
        for (auto* scene : {&actor,&background,&face_marker,&hair_marker})
        {
            scene->SetCamera(camera);
            if (!scene->SetDoorPose(door)) return false;
        }
        if (!pose.SampleLoop((n+1)*project.character_motion->duration_seconds/4.F)) return false;
        for (auto* scene : {&actor,&face_marker,&hair_marker})
            if (!scene->SetCharacterPose(pose.WorldPose())) return false;

        for (auto* scene : {&actor,&background,&face_marker,&hair_marker}) scene->ApplyFidelity(room);
        const auto a=Capture(actor,target),empty=Capture(background,target);
        background.SetOutlineEnabled(false);
        const auto empty_uninked=Capture(background,target);
        actor.SetOutlineEnabled(false);face_marker.SetOutlineEnabled(false);hair_marker.SetOutlineEnabled(false);
        const auto a_uninked=Capture(actor,target),base_skin=Capture(face_marker,target),base_hair=Capture(hair_marker,target);
        for (auto* scene : {&actor,&background,&face_marker,&hair_marker}) scene->ApplyFidelity(separated);
        const auto b=Capture(actor,target),empty_other=Capture(background,target);
        actor.SetOutlineEnabled(false);face_marker.SetOutlineEnabled(false);hair_marker.SetOutlineEnabled(false);
        const auto b_uninked=Capture(actor,target),new_skin=Capture(face_marker,target),new_hair=Capture(hair_marker,target);
        actor.ApplyFidelity(room);
        if (a.empty() || empty_other!=empty || Capture(actor,target)!=a) return false;
        for (const auto* image : {&b,&empty,&empty_uninked,&a_uninked,&b_uninked,&base_skin,&base_hair,&new_skin,&new_hair})
            if (image->size()!=a.size()) return false;
        for (std::size_t i=0;i<a.size();++i)
        {
            if (a[i]==b[i]) continue;
            ++actor_changed;
            const auto x=static_cast<int>(i%width),y=static_cast<int>(i/width);
            bool support=false;
            // Compare against a separately drawn room with outline disabled.
            // Allow only the wrapped actor coverage and its maximum ink reach.
            for (int dy=-6;dy<=6 && !support;++dy)
            for (int dx=-6;dx<=6;++dx)
            {
                if (x+dx<0 || x+dx>=width || y+dy<0 || y+dy>=height) continue;
                const auto j=std::size_t(y+dy)*width+x+dx;
                if (a_uninked[j]!=empty_uninked[j] || b_uninked[j]!=empty_uninked[j]) {support=true; break;}
            }
            environment_changed+=!support;
            const bool body_diff=a_uninked[i]!=b_uninked[i];
            skin_changed+=body_diff && (base_skin[i]!=a_uninked[i] || new_skin[i]!=b_uninked[i]);
            hair_changed+=body_diff && (base_hair[i]!=a_uninked[i] || new_hair[i]!=b_uninked[i]);
            const bool old_ink=a[i]!=a_uninked[i],new_ink=b[i]!=b_uninked[i];
            outline_changed+=old_ink!=new_ink && a_uninked[i]==b_uninked[i];
        }
    }
    std::cout << "Signed independent actor key: scene unchanged without actor; " << actor_changed << " actor changes, Face "
        << skin_changed << ", Hair " << hair_changed << ", silhouette ink " << outline_changed
        << ", unintended environment pixels " << environment_changed << "; legacy restored byte for byte.\n";
    return actor_changed>500 && skin_changed>40 && hair_changed>20 && outline_changed>8 && environment_changed==0;
}

bool VerifyWalkCoverage(const NativeProject& single, const NativeProject& four)
{
    if (!single.character || !single.character_motion || !single.active_fidelity || !four.active_fidelity)
        return false;
    const auto& legacy=single.fidelity_profiles[*single.active_fidelity];
    const auto& opted=four.fidelity_profiles[*four.active_fidelity];
    if (legacy.viewport_samples!=1 || opted.viewport_samples!=4 || !legacy.outlines ||
        legacy.id!=opted.id || legacy.signed_ramp_sha256!=opted.signed_ramp_sha256) return false;
    SceneViewportTarget target;
    SceneRenderer actor, empty;
    const auto p=single.character_position;
    if (!actor.Initialize(single.geometry,false) || !empty.Initialize(single.geometry,false) ||
        !actor.SetCharacter(*single.character,p)) return false;
    NativeCharacterMotion motion;
    if (!motion.Initialize(*single.character,*single.character_motion)) return false;
    std::array<std::size_t,2> mixed{};
    std::size_t hidden_actor=0, hidden_outline=0, deep_leaks=0, still_exposed=0;
    for (unsigned frame=0; frame<4; ++frame)
    {
        const bool near=frame<2;
        const float offset=(frame%2)*0.045F;
        const auto front=single.character->faces_negative_z?-1.F:1.F;
        const CameraPlacement camera=near
            ? CameraPlacement{{p[0]+0.12F+offset,p[1]+1.48F,p[2]+front*0.85F},{p[0],p[1]+1.39F,p[2]},true}
            : CameraPlacement{{p[0]+offset,p[1]+1.35F,p[2]+3.2F},{p[0],p[1]+0.83F,p[2]},true};
        actor.SetCamera(camera);
        empty.SetCamera(camera);
        if (!motion.SampleLoop((frame+1)*single.character_motion->duration_seconds/5.F) ||
            !actor.SetCharacterPose(motion.WorldPose())) return false;
        actor.ApplyFidelity(legacy);
        empty.ApplyFidelity(legacy);
        const auto baseline=Capture(actor,target);
        const auto background1=Capture(empty,target);
        actor.ApplyFidelity(opted);
        empty.ApplyFidelity(opted);
        const auto smoothed=Capture(actor,target);
        const bool stencil=target.HasStencil();
        const auto background4=Capture(empty,target);
        if (baseline.empty() || smoothed.size()!=baseline.size() || background1.size()!=baseline.size() ||
            background4.size()!=baseline.size() || !stencil || Capture(actor,target)!=smoothed)
        {
            std::cerr << "Walk coverage invalid capture or stencil at frame " << frame << '\n';
            return false;
        }

        // Look for intermediate coverage at the actor boundary, not a change
        // caused by the background or by a different camera/pose/preset.
        for (int y=1; y<height-1; ++y)
        for (int x=1; x<width-1; ++x)
        {
            const auto at=[&](int dx,int dy) { return std::size_t(y+dy)*width+x+dx; };
            const auto i=at(0,0);
            if (background1[i]!=background4[i] || smoothed[i]==baseline[i] || smoothed[i]==background4[i]) continue;
            bool inside=false, outside=false, bounded=false;
            for (int dy=-1;dy<=1;++dy)
            for (int dx=-1;dx<=1;++dx)
            {
                const auto j=at(dx,dy);
                if (baseline[j]==background1[j]) { outside=true; continue; }
                inside=true;
                bool same_segment=true;
                for (unsigned c=0;c<3;++c)
                    same_segment &= int(smoothed[i][c])+2 >= std::min(background4[i][c],baseline[j][c]) &&
                        int(smoothed[i][c])-2 <= std::max(background4[i][c],baseline[j][c]);
                bounded |= same_segment;
            }
            mixed[near?0:1] += inside && outside && bounded;
        }
        if (!near)
        {
            actor.SetOutlineEnabled(false);
            const auto uninked=Capture(actor,target);
            actor.SetOutlineEnabled(true);
            const DoorPose door{{p[0]+0.70F,p[1]+0.97F,p[2]+0.31F},0.F};
            if (uninked.size()!=baseline.size() || !actor.SetDoorPose(door) || !empty.SetDoorPose(door)) return false;
            const auto occluded=Capture(actor,target);
            const auto only_door=Capture(empty,target);
            if (occluded.size()!=baseline.size() || only_door.size()!=baseline.size()) return false;
            for (int y=2;y<height-2;++y)
            for (int x=2;x<width-2;++x)
            {
                const auto i=std::size_t(y)*width+x;
                still_exposed += occluded[i]!=only_door[i];
                bool solid_door=true;
                for (int dy=-2;dy<=2 && solid_door;++dy)
                for (int dx=-2;dx<=2;++dx)
                {
                    const auto j=std::size_t(y+dy)*width+x+dx;
                    if (only_door[j]==background4[j]) { solid_door=false; break; }
                }
                if (!solid_door) continue;
                const bool actor_here=uninked[i]!=background4[i];
                const bool ink_here=smoothed[i]!=uninked[i];
                hidden_actor += actor_here && occluded[i]==only_door[i];
                hidden_outline += ink_here && occluded[i]==only_door[i];
                deep_leaks += (actor_here || ink_here) && occluded[i]!=only_door[i];
            }
            actor.TrimDoorPoses(0);
            empty.TrimDoorPoses(0);
        }
        actor.ApplyFidelity(legacy);
        if (Capture(actor,target)!=baseline) return false;
    }
    std::cout << "Signed 1x/4x Shino Ozz walk: intermediate actor-edge pixels near/far=" << mixed[0] << '/' << mixed[1]
        << ", covered by original solid door actor/ink=" << hidden_actor << '/' << hidden_outline
        << ", deep leaks=" << deep_leaks << ", exposed=" << still_exposed
        << "; 4x repeats and 1x restoration exact.\n";
    return mixed[0]>20 && mixed[1]>20 && hidden_actor>100 && hidden_outline>10 &&
        deep_leaks==0 && still_exposed>100;
}

bool Verify(const NativeProject& project)
{
    if (!project.character) return false;
    SceneViewportTarget target;
    SceneRenderer renderer;
    if (!renderer.Initialize(project.geometry,false)) return false;
    if (project.anime_ramp)
    {
        renderer.SetAnimeProfile(&*project.anime_ramp);
        renderer.SetAnimeEnabled(true);
    }
    const auto p = project.character_position;
    renderer.SetCamera({{p[0],p[1]+1.35F,p[2]+3.2F},{p[0],p[1]+0.83F,p[2]},true});
    const auto before = Capture(renderer,target);
    if (before.empty() || !renderer.SetCharacter(*project.character,p)) return false;
    const auto rest = Capture(renderer,target);
    if (rest.size() != before.size()) return false;
    renderer.SetOutlineEnabled(true);
    const auto inked_rest = Capture(renderer,target);
    if (inked_rest.size() != rest.size() || Capture(renderer,target) != inked_rest) return false;
    renderer.SetOutlineEnabled(false);
    if (Capture(renderer,target) != rest) return false;
    std::size_t outline_pixels = 0, new_outside = 0;
    for (std::size_t i = 0; i < rest.size(); ++i)
    {
        if (inked_rest[i] == rest[i]) continue;
        ++outline_pixels;
        new_outside += before[i] == rest[i];
    }
    const CameraPlacement back{{p[0],p[1]+1.35F,p[2]+3.2F},{p[0],p[1]+0.83F,p[2]},true};
    const auto front_sign = project.character->faces_negative_z ? -1.F : 1.F;
    renderer.SetCamera({{p[0],p[1]+1.48F,p[2]+front_sign*0.65F},{p[0],p[1]+1.39F,p[2]},true});
    const auto front_full = Capture(renderer,target);
    renderer.SetCharacterEyeDetailEnabled(false);
    const auto front_base = Capture(renderer,target);
    renderer.SetCharacterEyeDetailEnabled(true);
    if (front_base.size() != front_full.size()) return false;
    renderer.SetCharacterHairDetailEnabled(false);
    const auto front_no_hair_detail = Capture(renderer,target);
    renderer.SetCharacterHairDetailEnabled(true);
    if (front_no_hair_detail.size() != front_full.size()) return false;
    renderer.SetCharacterTransparencyEnabled(false);
    const auto front_solid = Capture(renderer,target);
    renderer.SetCharacterTransparencyEnabled(true);
    std::array<unsigned,2> face_pixels{};
    std::vector<bool> left_face(front_full.size()), right_face(front_full.size());
    for (std::size_t side = 0; side < 2; ++side)
    {
        if (!renderer.SetRampLightDirection({side ? 0.62F : -0.62F,0.18F,front_sign*0.70F})) return false;
        renderer.SetCharacterFaceDetailEnabled(false);
        const auto neutral = Capture(renderer,target);
        renderer.SetCharacterFaceDetailEnabled(true);
        const auto face = Capture(renderer,target);
        if (face.size() != rest.size() || neutral.size() != rest.size()) return false;
        auto& mask = side ? right_face : left_face;
        for (std::size_t i = 0; i < face.size(); ++i)
        {
            mask[i] = face[i] != neutral[i];
            if (mask[i]) ++face_pixels[side];
            if (face[i][3] != neutral[i][3]) return false;
        }
    }
    std::size_t face_mirror = 0;
    for (std::size_t i = 0; i < left_face.size(); ++i) face_mirror += left_face[i] != right_face[i];

    renderer.SetCamera({{p[0]+0.48F,p[1]+1.95F,p[2]+front_sign*1.18F},{p[0],p[1]+1.52F,p[2]},true});
    renderer.SetRampLightY(0.77F);
    const auto hair_lit = Capture(renderer,target);
    renderer.SetCharacterHairDetailEnabled(false);
    const auto hair_plain = Capture(renderer,target);
    renderer.SetCharacterHairDetailEnabled(true);
    renderer.SetRampLightY(0.5F);
    renderer.SetCamera(back);
    if (hair_lit.size() != rest.size() || hair_plain.size() != rest.size()) return false;
    if (front_full.size() != rest.size() || front_solid.size() != rest.size()) return false;
    NativeCharacterMotion motion;
    if (!project.character_motion || !motion.Initialize(*project.character,*project.character_motion) ||
        !motion.SampleLoop(0.0F) || !renderer.SetCharacterPose(motion.WorldPose())) return false;
    const auto start = Capture(renderer,target);
    if (!motion.SampleLoop(project.character_motion->duration_seconds / 2) || !renderer.SetCharacterPose(motion.WorldPose())) return false;
    const auto altered = Capture(renderer,target);
    renderer.SetOutlineEnabled(true);
    const auto inked_motion = Capture(renderer,target);
    renderer.SetOutlineEnabled(false);
    if (inked_motion.size() != altered.size()) return false;
    std::size_t animated_outline = 0;
    for (std::size_t i = 0; i < altered.size(); ++i) animated_outline += altered[i] != inked_motion[i];
    if (!motion.SampleLoop(project.character_motion->duration_seconds) || !renderer.SetCharacterPose(motion.WorldPose()) ||
        altered.size() != rest.size() || start.size() != rest.size()) return false;
    const auto restored = Capture(renderer,target);
    SceneRenderer door_only;
    const CameraPlacement camera{{p[0],p[1]+1.35F,p[2]+3.2F},{p[0],p[1]+0.83F,p[2]},true};
    const DoorPose occluder{{p[0]+0.70F, p[1]+0.97F, p[2]+0.31F}, 0.0F};
    if (!door_only.Initialize(project.geometry,false)) return false;
    if (project.anime_ramp)
    {
        door_only.SetAnimeProfile(&*project.anime_ramp);
        door_only.SetAnimeEnabled(true);
    }
    door_only.SetCamera(camera);
    if (!renderer.SetDoorPose(occluder) || !door_only.SetDoorPose(occluder)) return false;
    const auto with_door_actor = Capture(renderer,target);
    const auto with_door_only = Capture(door_only,target);
    renderer.SetOutlineEnabled(true);
    door_only.SetOutlineEnabled(true);
    const auto inked_with_door_actor = Capture(renderer,target);
    const auto inked_with_door_only = Capture(door_only,target);
    if (inked_with_door_actor.size() != rest.size() || inked_with_door_only.size() != rest.size()) return false;
    std::size_t outline_covered = 0;
    for (std::size_t i = 0; i < rest.size(); ++i)
    {
        if (inked_rest[i] != rest[i] && inked_with_door_only[i] != before[i] &&
            inked_with_door_actor[i] == inked_with_door_only[i]) ++outline_covered;
    }
    if (with_door_actor.size() != rest.size() || with_door_only.size() != rest.size()) return false;
    std::size_t actor_pixels = 0, pose_pixels = 0, exposed = 0, covered = 0, blend_pixels = 0, eye_pixels = 0, hair_pixels = 0, hair_grazing_pixels = 0, overlap = 0;
    int eye_peak_delta = 0;
    for (std::size_t i = 0; i < rest.size(); ++i)
    {
        actor_pixels += before[i] != rest[i];
        blend_pixels += front_solid[i] != front_full[i];
        eye_pixels += front_base[i] != front_full[i];
        hair_pixels += front_no_hair_detail[i] != front_full[i];
        hair_grazing_pixels += hair_lit[i] != hair_plain[i];
        if (hair_lit[i][3] != hair_plain[i][3]) return false;
        overlap += front_base[i] != front_full[i] && front_no_hair_detail[i] != front_full[i];
        if (front_no_hair_detail[i][3] != front_full[i][3]) return false;
        for (std::size_t channel = 0; channel < 3; ++channel)
            eye_peak_delta = std::max(eye_peak_delta, std::abs(int(front_base[i][channel]) - int(front_full[i][channel])));
        if (front_base[i] != front_full[i] && front_solid[i] == front_full[i]) return false;
        pose_pixels += altered[i] != start[i];
        exposed += with_door_actor[i] != with_door_only[i];
        covered += before[i] != rest[i] && with_door_actor[i] == with_door_only[i];
    }
    std::cout << "Actor changed " << actor_pixels << " pixels, single-joint change " << pose_pixels
        << " pixels, partially occluded=" << covered << ", blend-only=" << blend_pixels << ", eye-only=" << eye_pixels << " peak RGB delta=" << eye_peak_delta << ", hair-only=" << hair_pixels << " (grazing=" << hair_grazing_pixels << "), overlap=" << overlap << ", face-L/R=" << face_pixels[0] << "/" << face_pixels[1] << ", face mirror=" << face_mirror << ", still exposed=" << exposed << "; bind return identical=" << (start == restored) << '\n';
    // Watch the actual animated rig at several real camera angles. Compare
    // against that frame's no-actor room, not a static previous-frame mask.
    SceneRenderer animated_background;
    if (!animated_background.Initialize(project.geometry,false)) return false;
    if (project.anime_ramp)
    {
        animated_background.SetAnimeProfile(&*project.anime_ramp);
        animated_background.SetAnimeEnabled(true);
    }
    renderer.TrimDoorPoses(0);
    if (!renderer.SetRampLightDirection({0.42F,0.51F,0.75F}) ||
        !animated_background.SetRampLightDirection({0.42F,0.51F,0.75F})) return false;
    constexpr unsigned frames = 8;
    double minimum_exterior = 1.0;
    std::size_t minimum_animated_pixels = std::numeric_limits<std::size_t>::max();
    for (unsigned frame = 0; frame < frames; ++frame)
    {
        const float t = float(frame)/float(frames-1);
        const float angle = (t-0.5F)*1.05F;
        const CameraPlacement view{{p[0]+std::sin(angle)*2.8F,p[1]+1.25F,
            p[2]+front_sign*std::cos(angle)*(2.8F+t*0.7F)},{p[0],p[1]+0.88F,p[2]},true};
        renderer.SetCamera(view);
        animated_background.SetCamera(view);
        if (!motion.SampleLoop(t*project.character_motion->duration_seconds) ||
            !renderer.SetCharacterPose(motion.WorldPose())) return false;
        const auto empty = Capture(animated_background,target);
        renderer.SetOutlineEnabled(false);
        const auto plain = Capture(renderer,target);
        renderer.SetOutlineEnabled(true);
        const auto inked = Capture(renderer,target);
        if (empty.size() != rest.size() || plain.size() != rest.size() || inked.size() != rest.size()) return false;
        std::size_t total = 0, exterior = 0, deep_interior = 0;
        for (std::size_t i = 0; i < plain.size(); ++i)
        {
            if (plain[i] == inked[i]) continue;
            ++total;
            if (plain[i] == empty[i])
            {
                ++exterior;
                continue;
            }
            const int x = i%width, y=i/width;
            if (x < 3 || y < 3 || x >= width-3 || y >= height-3) continue;
            bool interior = true;
            for (int dy = -3; dy <= 3 && interior; ++dy)
                for (int dx = -3; dx <= 3; ++dx)
                {
                    const auto k = static_cast<std::size_t>(y+dy)*width + x+dx;
                    if (plain[k] == empty[k]) { interior = false; break; }
                }
            deep_interior += interior;
        }
        minimum_exterior = std::min(minimum_exterior,total ? double(exterior)/total : 0.0);
        minimum_animated_pixels = std::min(minimum_animated_pixels,total);
        if (total < 50 || exterior*5 < total*3 || deep_interior*10 > total)
        {
            std::cerr << "Outline leaked or dropped at camera-motion frame " << frame
                << ": total=" << total << ", exterior=" << exterior << ", deep interior=" << deep_interior << '\n';
            return false;
        }
    }
    std::cout << "Camera plus rig motion: " << frames << " frame silhouette gate, least exterior="
        << minimum_exterior << ", minimum ink pixels=" << minimum_animated_pixels << '\n';
    std::cout << "Posed outline adds " << outline_pixels << " pixels; "
        << new_outside << " outside base silhouette, moving pose " << animated_outline
        << ", hidden by original door " << outline_covered << ", fixed-frame repeat/restoration exact.\n";
    return outline_pixels > 25 && new_outside*5 > outline_pixels*3 && animated_outline > 25 && outline_covered > 5 &&
        actor_pixels > 300 && pose_pixels > 30 && covered > 100 && blend_pixels > 5 && eye_pixels > 4 && eye_peak_delta >= 4 && hair_grazing_pixels > 12 && overlap == 0 && face_pixels[0] > 30 && face_pixels[1] > 30 && face_mirror > 15 && exposed > 100 && exposed < actor_pixels && start == restored;
}
}

int main(int argc,char** argv)
{
    const bool face_fill = argc == 3 && std::string_view(argv[2]) == "--face-fill";
    const bool hair_mips = argc == 3 && std::string_view(argv[2]) == "--hair-mips";
    const bool coverage = argc == 4 && std::string_view(argv[2]) == "--walk-coverage";
    const bool light = argc == 4 && std::string_view(argv[2]) == "--actor-light";
    const bool correction=argc==4 && std::string_view(argv[2])=="--camera-corrective";
    const bool sweep=argc==5 && std::string_view(argv[2])=="--camera-corrective-sweep";
    if (argc != 2 && !face_fill && !hair_mips && !coverage && !light && !correction && !sweep) return 1;
    std::string error;
    auto project = LoadNativeProject(argv[1],error);
    if (!project) { std::cerr << error << '\n'; return 2; }
    auto opted = (coverage || light || correction || sweep) ? LoadNativeProject(argv[3],error) : std::nullopt;
    if ((coverage || light || correction || sweep) && !opted) { std::cerr << error << '\n'; return 2; }
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = init.swapChain.height = 0;
    if (!bgfx::init(init)) return 3;
    const auto ok = bgfx::getRendererType() == init.type && (sweep ? VerifyCorrectiveSweep(*project,*opted,argv[4]) : correction ? VerifyCameraCorrection(*project,*opted) : light ? VerifyActorLight(*project,*opted) : coverage ? VerifyWalkCoverage(*project,*opted) :
        face_fill ? VerifyFaceFill(*project) : hair_mips ? VerifyHairMips(*project) : Verify(*project));
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::shutdown();
    return ok ? 0 : 4;
}
