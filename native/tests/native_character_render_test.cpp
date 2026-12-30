#include "stereo_inspection_camera.h"
#include "native_project.h"
#include "native_character_spring_pose.h"
#include "character_pose_exposure.h"
#include "native_edit_session.h"
#include "scene_renderer.h"
#include <bx/math.h>

#include <algorithm>
#include <array>
#include <iostream>
#include <iterator>
#include <fstream>
#include <cmath>
#include <chrono>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
constexpr std::uint16_t width = 320, height = 256;
using Pixel = std::array<std::uint8_t, 4>;
using Image = std::vector<Pixel>;

Image Capture(SceneRenderer& scene, SceneViewportTarget& target,
    std::uint16_t capture_width=width,std::uint16_t capture_height=height)
{
    const auto color = scene.SubmitViewport(target, capture_width, capture_height);
    const auto read = bgfx::createTexture2D(capture_width,capture_height,false,1,bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    if (!bgfx::isValid(color) || !bgfx::isValid(read))
    {
        if (bgfx::isValid(read)) bgfx::destroy(read);
        return {};
    }
    bgfx::blit(SceneRenderer::viewport_view+1,{.handle=read},{.handle=color});
    bgfx::frame();
    Image pixels(static_cast<std::size_t>(capture_width)*capture_height);
    const auto ready = bgfx::read({.handle=read},pixels.data());
    if (ready != UINT32_MAX) while (bgfx::frame() < ready) {}
    bgfx::destroy(read);
    return ready == UINT32_MAX ? Image{} : std::move(pixels);
}

// Verify the submitted graphic fragment, not only CharacterGpu's color pass.
// A test-only fixed dark scene provides a positive control for bright pigment;
// any suppressed channel may darken the backdrop but must never brighten it.
// Retain the same held trail through independent actor grades and restore day.
template<class SetEffect>
bool VerifyActorEffectExposure(SceneRenderer& renderer,SceneViewportTarget& target,
    const NativeFidelityProfile& style,const Image& day_off,const Image& day_on,
    SetEffect set_effect,std::string_view label)
{
    auto probe=style;
    const std::string id="effect-exposure-probe";
    const auto key=style.IndependentActorKeyLight().value_or(style.key_light);
    probe.actor_moods={{id,id,key,style.actor_key_space,
        style.actor_shadow_tint_linear.value_or(std::array{1.F,1.F,1.F}),style.face_key}};
    probe.scene_moods={{id,style.SceneKeyLight(),{0.F,0.F,0.F},{0.F,0.F,0.F},NativeSceneShadowStyle{0.F}}};
    if(!set_effect(true))return false;
    for(const auto& grade : {std::array{1.F,1.F,1.F},std::array{0.F,0.F,0.F},std::array{1.F,0.F,0.F}})
    {
        probe.actor_moods.front().exposure_linear=grade;
        // First capture the still-live mark immediately after the mood edit.
        if(!renderer.ApplyPresentationMood(probe,id))return false;
        const auto on=Capture(renderer,target);
        if(on.empty() || !set_effect(false))return false;
        const auto off=Capture(renderer,target);
        if(on.size()!=off.size() || !set_effect(true) || Capture(renderer,target)!=on)return false;
        std::array<std::size_t,3> brightened{};
        std::size_t black_leaks=0;
        for(std::size_t i=0;i<off.size();++i)
        {
            for(unsigned c=0;c<3;++c)brightened[c]+=on[i][c]>off[i][c];
            if(grade==std::array{0.F,0.F,0.F} && !off[i][0] && !off[i][1] && !off[i][2])
                black_leaks+=on[i][0] || on[i][1] || on[i][2];
        }
        std::cout<<"ActorEffectExposure,"<<label<<','<<grade[0]<<','<<grade[1]<<','<<grade[2]
            <<",brightened,"<<brightened[0]<<','<<brightened[1]<<','<<brightened[2]
            <<",black-leaks,"<<black_leaks<<'\n';
        // The white positive control must brighten both red and blue: the
        // subsequent suppression cases detect an omitted exposure uniform.
        if(grade==std::array{1.F,1.F,1.F} && (!brightened[0] || !brightened[2]))return false;
        if(grade[0]==1.F && !brightened[0])return false;
        for(unsigned c=0;c<3;++c)if(grade[c]==0.F && brightened[c])return false;
        if(black_leaks)return false;
    }
    renderer.ApplyFidelity(style);
    return Capture(renderer,target)==day_on && set_effect(false) && Capture(renderer,target)==day_off;
}

bool VerifyMotionSmearImage(const NativeProject& project)
{
    if (!project.character || !project.SelectedFidelity()) return false;
    auto p=project.character_position;
    const float front=project.character->faces_negative_z ? -1.F : 1.F;
    SceneRenderer renderer;
    SceneViewportTarget target;
    if (!renderer.Initialize(project.geometry,false) || !renderer.SetCharacter(*project.character,p)) return false;
    renderer.ApplyFidelity(*project.SelectedFidelity());
    renderer.TrimDoorPoses(0);

    NativeSmearExposure motion;
    if (!motion.Bind(*project.character,"J_Bip_C_Head",{0,0,0})) return false;
    const auto head=std::ranges::find(project.character->node_names,"J_Bip_C_Head");
    if (head==project.character->node_names.end()) return false;
    const auto j=static_cast<std::size_t>(head-project.character->node_names.begin());
    const auto& pose=project.character->bind_world;
    // A diagnostic publication places the effect clear of the silhouette
    // while leaving the entire rendered character unchanged.
    const CharacterMatrix model{1,0,0,0,0,1,0,0,0,0,1,0,p[0]+.48F,p[1],p[2]+front*.34F,1};
    const auto y=pose[j][13]+p[1];
    const CameraPlacement fixed{{p[0],y,p[2]+front*1.8F},{p[0]+.42F,y,p[2]},true};
    const CameraPlacement oblique{{p[0]+.18F,y+.06F,p[2]+front*1.8F},fixed.target,true};
    renderer.SetCamera(fixed);
    const auto off=Capture(renderer,target);
    if (off.empty()) return false;
    motion.Publish(1.0,pose,model);
    if (!motion.BeginAction(1.01,{.19F,1.F,.06F,.3F,1.5F})) return false;
    renderer.SetCamera(oblique);
    const auto camera_only=Capture(renderer,target);
    motion.Publish(1.08,pose,model);
    if (!renderer.SetMotionSmear(motion.Visible(1.08)) || Capture(renderer,target)!=camera_only ||
        camera_only.empty() || camera_only==off) return false;

    auto moving=pose;
    moving[j][12]+=.42F;
    motion.Publish(1.14,moving,model);
    const auto mark=motion.Visible(1.14);
    if (!mark || !renderer.SetMotionSmear(mark,.065F,{1.F,.16F,.72F,1.F})) return false;
    renderer.SetCamera(fixed);
    const auto on=Capture(renderer,target);
    if (on.size()!=off.size() || Capture(renderer,target)!=on) return false;
    std::size_t changed=0;
    for (std::size_t i=0;i<on.size();++i) changed+=on[i]!=off[i];
    if (changed<35 || changed>2500 || !renderer.SetMotionSmear({}) || Capture(renderer,target)!=off)
    {
        std::cerr<<"Smear fixed A/B changed "<<changed<<" pixels.\n";
        return false;
    }
    if(!VerifyActorEffectExposure(renderer,target,*project.SelectedFidelity(),off,on,[&](bool enable){
        return renderer.SetMotionSmear(enable ? mark : std::nullopt,.065F,{1.F,.16F,.72F,1.F});
    },"motion-smear"))return false;
    const DoorPose occluder{{p[0]+.50F,y,p[2]+front*.90F},0.F};
    if (!renderer.SetDoorPose(occluder)) return false;
    const auto blocked=Capture(renderer,target);
    if (blocked.empty() || blocked==off || !renderer.SetMotionSmear(mark,.065F,{1.F,.16F,.72F,1.F}) ||
        Capture(renderer,target)!=blocked) return false;
    renderer.SetMotionSmearProbeDepthDisabled(true);
    const auto unoccluded=Capture(renderer,target);
    if (unoccluded.size()!=blocked.size() || unoccluded==blocked || Capture(renderer,target)!=unoccluded ||
        !renderer.SetMotionSmear({}) || Capture(renderer,target)!=blocked ||
        !renderer.SetMotionSmear(mark,.065F,{1.F,.16F,.72F,1.F})) return false;
    renderer.SetMotionSmearProbeDepthDisabled(false);
    if (Capture(renderer,target)!=blocked) return false;
    renderer.TrimDoorPoses(0);
    if (!renderer.SetMotionSmear(motion.Visible(1.201)) || Capture(renderer,target)!=off) return false;
    auto invalid=*mark;
    invalid.tail=invalid.origin;
    if (renderer.SetMotionSmear(invalid) || Capture(renderer,target)!=off) return false;
    renderer.SetCamera({});
    const auto top_off=Capture(renderer,target);
    if (!renderer.SetMotionSmear(mark,.10F,{1.F,.16F,.72F,1.F})) return false;
    const auto top_on=Capture(renderer,target);
    if (top_off.empty() || top_on.empty() || top_on==top_off || !renderer.SetMotionSmear({}) ||
        Capture(renderer,target)!=top_off) return false;
    std::cout<<"Smear native Vulkan: "<<changed
        <<" changed pixels, held frame exact, moving camera alone unchanged, positive depth-off control, occluder restoration and expiration exact.\n";
    return true;
}

bool VerifySprintRibbonImage(const NativeProject& project)
{
    if (!project.character || !project.SelectedFidelity()) return false;
    const auto p=project.character_position;
    const float front=project.character->faces_negative_z ? -1.F : 1.F;
    const float y=p[1]+1.25F;
    SceneRenderer renderer;
    SceneViewportTarget target;
    if (!renderer.Initialize(project.geometry,false) || !renderer.SetCharacter(*project.character,p)) return false;
    renderer.ApplyFidelity(*project.SelectedFidelity());
    if (!renderer.SetAnimeEnabled(true)) return false;
    renderer.SetCamera({{p[0],y,p[2]+front*1.8F},{p[0]+.42F,y,p[2]},true});
    const auto off=Capture(renderer,target);
    if (off.empty()) return false;
    NativeRibbonHistory trail;
    const auto edge=[&](float x) -> NativeRibbonHistory::Edge {
        return {{p[0]+x,y-.08F,p[2]+front*.34F},{p[0]+x,y+.08F,p[2]+front*.34F}};
    };
    if (!trail.Begin(1.0,.24F,1.F) || !trail.Publish(1.0,edge(.39F)) ||
        !renderer.SetSprintRibbon(trail.Build(1.02)) || Capture(renderer,target)!=off ||
        !trail.Publish(1.05,edge(.57F))) return false;
    const auto strip=trail.Build(1.05);
    if (!renderer.SetSprintRibbon(strip)) return false;
    const auto visible=Capture(renderer,target);
    if (visible.size()!=off.size() || Capture(renderer,target)!=visible) return false;
    std::size_t changed=0;
    for (std::size_t i=0;i<off.size();++i)
        changed+=!std::equal(off[i].begin(),off[i].begin()+3,visible[i].begin());
    if (changed<35 || !renderer.SetSprintRibbon({}) || Capture(renderer,target)!=off)
    {
        std::cerr<<"Sprint ribbon fixed A/B changed "<<changed<<" pixels.\n";
        return false;
    }
    if(!VerifyActorEffectExposure(renderer,target,*project.SelectedFidelity(),off,visible,[&](bool enable){
        return enable ? renderer.SetSprintRibbon(strip) : renderer.SetSprintRibbon({});
    },"sprint-ribbon"))return false;
    if (!renderer.SetDoorPose({{p[0]+.50F,y,p[2]+front*.90F},0.F})) return false;
    const auto occluded=Capture(renderer,target);
    if (occluded.empty() || occluded==off || !renderer.SetSprintRibbon(strip) ||
        Capture(renderer,target)!=occluded) return false;
    renderer.TrimDoorPoses(0);
    const auto faded=trail.Build(1.18);
    if (faded.size()!=strip.size() || !renderer.SetSprintRibbon(faded)) return false;
    const auto faded_image=Capture(renderer,target);
    if (faded_image.empty() || faded_image==off || faded_image==visible) return false;
    trail.Reset();
    if (!renderer.SetSprintRibbon(trail.Build(1.19)) || Capture(renderer,target)!=off) return false;
    std::cout<<"Sprint ribbon native Vulkan: "<<changed
        <<" changed pixels; repeat, front-wall occlusion and reset exact; held ribbon fades.\n";
    return true;
}

bool VerifyPoseExposureImage(const NativeProject& project,bool with_springs)
{
    if (!project.character || !project.character_motion || !project.SelectedFidelity())
    {
        std::cerr << "Pose image requires a signed animated character and fidelity preset.\n";
        return false;
    }
    SceneRenderer renderer;
    SceneViewportTarget target;
    const auto p=project.character_position;
    const auto front=project.character->faces_negative_z ? -1.F : 1.F;
    if (!renderer.Initialize(project.geometry,false) || !renderer.SetCharacter(*project.character,p))
    {
        std::cerr << "Pose image scene or actor could not initialize.\n";
        return false;
    }
    renderer.ApplyFidelity(*project.SelectedFidelity());
    renderer.TrimDoorPoses(0);
    NativeCharacterMotion motion;
    if (!motion.Initialize(*project.character,*project.character_motion))
    {
        std::cerr << "Pose image motion could not initialize.\n";
        return false;
    }
    NativeCharacterSpringPose springs;
    if (with_springs && !springs.Bind(*project.character,project.character_spring_roots))
    {
        std::cerr<<"Could not bind image-test spring rig.\n";
        return false;
    }
    CharacterPoseExposure exposure(12);
    const CameraPlacement fixed{{p[0]+.31F,p[1]+1.23F,p[2]+front*1.68F},{p[0],p[1]+1.00F,p[2]},true};
    Image prior_fixed,prior_moving;
    unsigned opened=0, held_exact=0, new_pose_pixels=0, moving_during_hold=0;
    unsigned pixels_due_only_to_spring=0, spring_difference_exposures=0;
    constexpr unsigned frames=30;
    for (unsigned frame=0; frame<frames; ++frame)
    {
        const bool upload=exposure.PublishThisFrame(1.0/60.0);
        const auto time=.13F+static_cast<float>(frame)/60.F;
        if (with_springs && (!motion.SampleLoop(time) || !springs.Advance60(motion.WorldPose()) ||
            springs.ResetLinksLastStep()))
        {
            std::cerr<<"Image-test spring tick failed at frame "<<frame<<".\n";
            return false;
        }
        if (upload)
        {
            ++opened;
            if ((!with_springs && !motion.SampleLoop(time)) ||
                !renderer.SetCharacterPose(with_springs ? springs.Pose() : motion.WorldPose()))
            {
                std::cerr << "Pose image could not publish frame " << frame << ".\n";
                return false;
            }
        }
        renderer.SetCamera(fixed);
        auto posed=Capture(renderer,target);
        auto camera=fixed;
        camera.eye[0]+=.006F*static_cast<float>(frame);
        renderer.SetCamera(camera);
        auto moving=Capture(renderer,target);
        if (posed.empty() || moving.size()!=posed.size())
        {
            std::cerr << "Pose image capture invalid at frame " << frame << ": fixed=" << posed.size()
                      << " moving=" << moving.size() << ".\n";
            return false;
        }
        if (frame && !upload)
        {
            held_exact+=posed==prior_fixed;
            moving_during_hold+=moving!=prior_moving;
        }
        if (frame && upload)
            for (std::size_t i=0;i<posed.size();++i) new_pose_pixels+=posed[i]!=prior_fixed[i];
        if (with_springs && upload)
        {
            renderer.SetCamera(fixed);
            if (!renderer.SetCharacterPose(motion.WorldPose())) return false;
            const auto baseline=Capture(renderer,target);
            if (baseline.size()!=posed.size() || !renderer.SetCharacterPose(springs.Pose())) return false;
            unsigned changed=0;
            for (std::size_t i=0;i<posed.size();++i) changed+=posed[i]!=baseline[i];
            pixels_due_only_to_spring+=changed;
            spring_difference_exposures+=changed>0;
        }
        prior_fixed=std::move(posed);
        prior_moving=std::move(moving);
    }
    std::cout << "Native Shino Ozz exposure: " << opened << " pose uploads/" << frames
              << " frames, " << held_exact << " exact held frames, " << moving_during_hold
              << " camera updates during held poses, " << new_pose_pixels << " changed pixels on new exposures.\n";
    if (with_springs)
        std::cout<<"Spring-only A/B: "<<pixels_due_only_to_spring<<" changed pixels across "
                 <<spring_difference_exposures<<" exposures (same base pose and camera).\n";
    return opened==6 && held_exact==24 && moving_during_hold==24 && new_pose_pixels>100 &&
        (!with_springs || (pixels_due_only_to_spring>100 && spring_difference_exposures>=4));
}

// Independent round-trip test on real authored role assets. The camera and
// key are swept in the character-relative frame, with scene key frozen.
// This is a directional coverage/containment gate, not a substitute for the
// separately annotated eye-protected area or human artistic review.
bool CaptureStereoInspection(const NativeProject& project,const char* directory)
{
    if(!project.character || (!project.character_locomotion&&!project.character_motion) || !project.SelectedFidelity())return false;
    const auto& role=*project.character;
    NativeCharacterMotion pose;
    const auto& clip=project.character_locomotion?project.character_locomotion->clips[0]:*project.character_motion;
    if(!pose.Initialize(role,clip) || !pose.SampleLoop(.35F))return false;
    const auto p=project.character_position;
    const float front=role.faces_negative_z?-1.F:1.F;
    SceneRenderer actor;SceneViewportTarget target;std::array<SceneViewportTarget,2> paired_targets;
    if(!actor.Initialize(project.geometry,false) || !actor.SetCharacter(role,p) || !actor.SetCharacterPose(pose.WorldPose()))return false;
    if(project.character_facial_presentation)
    {
        const auto expression=SampleMotionFacialPresentation(*project.character_facial_presentation,.35,{1.F,0.F,0.F,0.F});
        if(!actor.SetCharacterExpressionMix(expression))return false;
    }
    actor.ApplyFidelity(*project.SelectedFidelity());
    const auto out=std::filesystem::path(directory);
    if(!std::filesystem::create_directory(out))return false;
    constexpr std::uint16_t w=960,h=540;
    struct View{const char* tag;float yaw,radius,eye_height,focus_height;};
    // Human observer height, plus elevated and waist-level exterior checks.
    // Under-garment clearance is tested with contact geometry, not recording
    // a view up clothing. The low view remains horizontal and exterior.
    const std::array views{View{"front",0,2.2F,1.62F,.94F},View{"oblique-left",-45,2.2F,1.62F,.94F},
        View{"oblique-right",45,2.2F,1.62F,.94F},View{"left",-90,2.2F,1.62F,.94F},
        View{"right",90,2.2F,1.62F,.94F},View{"rear",180,2.2F,1.62F,.94F},
        View{"high",30,2.0F,2.1F,.94F},View{"low-exterior",-30,2.1F,.95F,.94F},
        View{"portrait",15,.81F,1.62F,1.48F}};
    for(const auto& v:views)
    {
        const float a=v.yaw*.01745329252F;
        const CameraPlacement center{{p[0]+std::sin(a)*v.radius,p[1]+v.eye_height,p[2]+front*std::cos(a)*v.radius},
            {p[0],p[1]+v.focus_height,p[2]},true};
        const auto eyes=BuildStereoInspectionEyes(center);
        if(!eyes)return false;
        std::array<Image,2> images;std::array<std::array<float,2>,2> fixation{},near{},far{};
        std::array<float,3> before{},beyond{};
        for(unsigned c=0;c<3;++c)
        {before[c]=std::lerp(center.eye[c],center.target[c],.65F);beyond[c]=std::lerp(center.eye[c],center.target[c],1.4F);}
        for(unsigned i=0;i<2;++i)
        {
            actor.SetCamera((*eyes)[i]);
            const auto focus=actor.ProjectViewport(w,h,center.target),n=actor.ProjectViewport(w,h,before),f=actor.ProjectViewport(w,h,beyond);
            if(!focus || !n || !f)return false;
            fixation[i]=*focus;near[i]=*n;far[i]=*f;
            images[i]=Capture(actor,target,w,h);
            if(images[i].empty())return false;
            std::ofstream file(out/(std::string(v.tag)+(i==0?"-left.rgba":"-right.rgba")),std::ios::binary);
            file.write(reinterpret_cast<const char*>(images[i].data()),images[i].size()*sizeof(Pixel));
            if(!file)return false;
        }
        // Submit both eyes before a single bgfx frame, then read both
        // independent attachments afterwards. Match the old sequential
        // per-eye control exactly; unchanged eye isolation is mandatory.
        const auto previous=actor.CurrentCamera();
        if(actor.SubmitStereoInspectionPair(paired_targets,center,0,h)||
            actor.SubmitStereoInspectionPair(paired_targets,center,w,h,.1F))return false;
        const auto pair=actor.SubmitStereoInspectionPair(paired_targets,center,w,h);
        const auto after=actor.CurrentCamera();
        if(!pair||after.eye!=previous.eye||after.target!=previous.target||after.follow!=previous.follow||
            after.stereo.has_value()!=previous.stereo.has_value())return false;
        if(after.stereo&&(after.stereo->observer_eye!=previous.stereo->observer_eye||
            after.stereo->horizontal_shift_tangent!=previous.stereo->horizontal_shift_tangent||
            after.stereo->vertical_fov_degrees!=previous.stereo->vertical_fov_degrees))return false;
        std::array<bgfx::TextureHandle,2> read{};
        std::array<Image,2> paired;
        bool good=true;
        for(unsigned i=0;i<2;++i)
        {
            read[i]=bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,
                BGFX_TEXTURE_BLIT_DST|BGFX_TEXTURE_READ_BACK);
            if(!bgfx::isValid(read[i]))good=false;
            else bgfx::blit(static_cast<bgfx::ViewId>(12+i),{.handle=read[i]},{.handle=(*pair)[i]});
            paired[i].resize(std::size_t(w)*h);
        }
        bgfx::frame();
        uint32_t ready=0;
        for(unsigned i=0;i<2;++i)if(bgfx::isValid(read[i]))
        {
            const auto tick=bgfx::read({.handle=read[i]},paired[i].data());
            if(tick==UINT32_MAX)good=false;else ready=std::max(ready,tick);
        }
        while(bgfx::frame()<ready){}
        for(auto item:read)if(bgfx::isValid(item))bgfx::destroy(item);
        if(!good||paired!=images)return false;
        std::cout<<"StereoPairExact,"<<v.tag<<",1\n";
        const float n=near[0][0]-near[1][0],f=far[0][0]-far[1][0];
        const float vertical=std::max(std::abs(near[0][1]-near[1][1]),std::abs(far[0][1]-far[1][1]));
        std::size_t changed=0;for(std::size_t i=0;i<images[0].size();++i)changed+=images[0][i]!=images[1][i];
        std::cout<<"StereoView,"<<v.tag<<','<<fixation[0][0]<<','<<fixation[1][0]<<','<<n<<','<<f<<','<<vertical<<','<<changed<<'\n';
        if(std::abs(fixation[0][0]-.5F)>1e-4F || std::abs(fixation[1][0]-.5F)>1e-4F || n<=0 || f>=0 || vertical>1e-4F || changed<100)return false;
    }
    return true;
}

bool CaptureNightExposureGallery(const NativeProject& project,const char* directory)
{
    if (!project.character || !project.character_locomotion || !project.SelectedFidelity())return false;
    const auto& role=*project.character;const auto& style=*project.SelectedFidelity();
    if(style.actor_moods.size()!=6)return false;
    const auto anchor=std::ranges::find_if(role.materials,[](const auto& m){return m.region=="Face" && m.semantic=="Skin" && m.face_field;});
    if(anchor==role.materials.end())return false;
    NativeCharacterMotion pose;
    const auto& idle=project.character_locomotion->clips[0];
    if(!pose.Initialize(role,idle) || !pose.SampleLoop(.35F))return false;
    const auto joints=pose.WorldPose();
    if(anchor->face_field->head>=joints.size())return false;
    const auto& head=joints[anchor->face_field->head];
    const auto p=project.character_position;
    const std::array pivot{p[0]+head[12],p[1]+head[13]+.015F,p[2]+head[14]};
    const float front=role.faces_negative_z?-1.F:1.F;
    SceneRenderer actor;SceneViewportTarget target;
    if(!actor.Initialize(project.geometry,false) || !actor.SetCharacter(role,p) || !actor.SetCharacterPose(joints))return false;
    if(project.character_facial_presentation){
        const auto expression=SampleMotionFacialPresentation(*project.character_facial_presentation,.35,{1.F,0.F,0.F,0.F});
        if(!actor.SetCharacterExpressionMix(expression))return false;
    }
    const auto out=std::filesystem::path(directory);
    if(!std::filesystem::create_directory(out))return false;
    constexpr std::uint16_t w=960,h=540;
    struct GalleryView { int yaw;float distance;bool wide;const char* tag; };
    const std::array views{GalleryView{-45,.85F,false,"yaw-45"},GalleryView{0,.85F,false,"yaw0"},GalleryView{45,.85F,false,"yaw45"},GalleryView{25,3.1F,true,"wide"}};
    for(const auto& view:views)
    {
        const float a=view.yaw*.01745329252F;
        const float r=view.distance;
        auto center=pivot;
        if(view.wide)center[1]=p[1]+.8F;
        const CameraPlacement cam{{center[0]+std::sin(a)*r,center[1]+(view.wide?.35F:0.F),center[2]+front*std::cos(a)*r},center,true};
        actor.SetCamera(cam);actor.ApplyFidelity(style);
        if(!actor.ApplyPresentationMood(style,{}))return false;
        const auto base=Capture(actor,target,w,h);
        if(base.empty())return false;
        const std::string tag=view.tag;
        auto write=[&](std::string_view id,const Image& pixels) {
            std::ofstream f(out/(tag+"-"+std::string(id)+".rgba"),std::ios::binary);
            f.write(reinterpret_cast<const char*>(pixels.data()),pixels.size()*sizeof(Pixel));
            return static_cast<bool>(f);
        };
        if(!write("base",base))return false;
        auto invalid=style;invalid.actor_moods.back().exposure_linear={-1.F,0.F,0.F};
        if(actor.ApplyPresentationMood(invalid,"total-dark") || Capture(actor,target,w,h)!=base)return false;
        for(const auto& mood:style.actor_moods)
        {
            if(mood.id!="midnight-moonlight" && mood.id!="total-dark")continue;
            if(!actor.ApplyPresentationMood(style,mood.id))return false;
            const auto img=Capture(actor,target,w,h);
            if(img.empty() || img==base || !write(mood.id,img))return false;
            if(mood.id=="total-dark")
            {
                std::size_t nonblack=0;unsigned maxrgb=0;
                for(const auto& px:img){nonblack+=px[0]!=0 || px[1]!=0 || px[2]!=0;maxrgb=std::max({maxrgb,unsigned(px[0]),unsigned(px[1]),unsigned(px[2])});}
                std::cout<<"NightZero,"<<tag<<','<<nonblack<<','<<maxrgb<<'\n';
                if(nonblack)return false;
            }
        }
        if(!actor.ApplyPresentationMood(style,{}) || Capture(actor,target,w,h)!=base)return false;
        std::cout<<"MoodGallery,"<<tag<<",fixed-idle-expression-and-camera,3-images,restore-exact\n";
    }
    return true;
}

bool VerifyFaceKeyIsolation(const NativeProject& project)
{
    if (!project.character || !project.SelectedFidelity() || !project.SelectedFidelity()->face) return false;
    const auto& role=*project.character;
    const auto& style=*project.SelectedFidelity();
    auto mask=role;
    std::size_t face_count=0;
    for(auto& m:mask.materials)if(m.region=="Face" && m.semantic=="Skin"){
        for(unsigned c=0;c<3;++c)m.base_color[c]*=.15F;
        ++face_count;
    }
    const auto anchor=std::ranges::find_if(role.materials,[](const auto& m){return m.region=="Face" && m.semantic=="Skin" && m.face_field;});
    if (!face_count || anchor==role.materials.end() || anchor->face_field->head>=role.bind_world.size())return false;
    const auto p=project.character_position;const auto& head=role.bind_world[anchor->face_field->head];
    const float front=role.faces_negative_z?-1.F:1.F;
    const CameraPlacement cam{{p[0]+head[12]+.12F,p[1]+head[13]+.03F,p[2]+head[14]+front*.79F},
        {p[0]+head[12],p[1]+head[13]+.03F,p[2]+head[14]},true};
    SceneRenderer actor,marker;SceneViewportTarget target,mt;
    if (!actor.Initialize(project.geometry,false) || !marker.Initialize(project.geometry,false) ||
        !actor.SetCharacter(role,p) || !marker.SetCharacter(mask,p))return false;
    for(auto* r:{&actor,&marker}){r->SetCamera(cam);r->PlaceCharacter(p,.32F);}
    auto base=style;base.face_key.reset();
    auto alternate=base;
    const auto draw=[&](const NativeFidelityProfile& f) {
        actor.ApplyFidelity(f);marker.ApplyFidelity(f);
        return std::pair{Capture(actor,target),Capture(marker,mt)};
    };
    const auto b=draw(base);
    if(b.first.empty() || b.second.size()!=b.first.size())return false;
    std::size_t total=0;
    for(auto space:{ActorKeySpace::World,ActorKeySpace::Actor,ActorKeySpace::Camera})
    {
        alternate.face_key=NativeFaceKey{{.94F,.12F,.18F},space};
        const auto a=draw(alternate);
        if(a.first.size()!=b.first.size() || a.second.size()!=b.first.size() || draw(base)!=b)return false;
        std::size_t changed=0,leaked=0;
        for(std::size_t i=0;i<b.first.size();++i)
        {
            if(a.first[i]==b.first[i])continue;
            ++changed;leaked+=(a.first[i]==a.second[i] && b.first[i]==b.second[i]);
        }
        std::cout<<"FaceKey,"<<ActorKeySpaceName(space)<<','<<changed<<','<<leaked<<'\n';
        if(leaked)return false;total+=changed;
    }
    if(total<30)return false;
    alternate.face_key=NativeFaceKey{{.94F,.12F,.18F},ActorKeySpace::Camera};
    const auto untinted=draw(alternate);
    alternate.face_key->tint_linear=std::array{.85F,1.F,.72F};
    const auto tinted=draw(alternate);
    if(untinted.first.empty() || tinted.first.size()!=untinted.first.size())return false;
    std::size_t grade_changed=0,grade_leaked=0;
    for(std::size_t i=0;i<untinted.first.size();++i)if(untinted.first[i]!=tinted.first[i]){
        ++grade_changed;grade_leaked+=(untinted.first[i]==untinted.second[i] && tinted.first[i]==tinted.second[i]);
    }
    std::cout<<"FaceKeyTint,"<<grade_changed<<','<<grade_leaked<<'\n';
    if(grade_changed<20 || grade_leaked || draw(base)!=b)return false;
    // A mood may opt into a face key; old/other moods and base inherit
    // exactly. Neither a malformed face key nor plain-debug may mutate art.
    auto moods=base;
    const auto actor_key=base.IndependentActorKeyLight().value_or(base.key_light);
    const auto tint=base.actor_shadow_tint_linear.value_or(std::array{1.F,1.F,1.F});
    moods.actor_moods={{"face-key-test","Face key",actor_key,base.actor_key_space,tint,NativeFaceKey{{.94F,.12F,.18F},ActorKeySpace::Camera}}};
    actor.ApplyFidelity(moods);const auto initial=Capture(actor,target);
    if(!actor.ApplyActorMood(moods,"face-key-test"))return false;
    const auto changed=Capture(actor,target);
    if(changed==initial)return false;
    auto invalid=moods;invalid.actor_moods[0].face_key->direction={0.F,0.F,0.F};
    if(actor.ApplyPresentationMood(invalid,"face-key-test") || Capture(actor,target)!=changed)return false;
    actor.SetPlainCharacterPresentation(true);const auto plain_a=Capture(actor,target);
    if(!actor.ApplyActorMood(moods,{}))return false;
    const auto plain_b=Capture(actor,target);
    actor.SetPlainCharacterPresentation(false);
    if(plain_a!=plain_b || Capture(actor,target)!=initial)return false;
    std::cout<<"FaceKeySummary,"<<total<<",face-only,base-restored,invalid-atomic,plain-exact\n";
    return true;
}

// Compare the same signed model across the existing three style profiles.
// The marker copies only dim the bound slot to detect any non-slot leakage.
// Zero strength and plain-debug must restore the ordinary geometric shading.
bool VerifyRampNormalGuide(const NativeProject& base,const NativeProject& tuned,const NativeProject& zero)
{
    if(!base.character || !tuned.character || !zero.character || base.fidelity_profiles.size()!=3)return false;
    const auto& original=*base.character;const auto& guided=*tuned.character;const auto& neutral=*zero.character;
    if(original.materials.size()!=guided.materials.size() || original.materials.size()!=neutral.materials.size())return false;
    std::optional<std::size_t> slot;
    for(std::size_t i=0;i<guided.materials.size();++i)
    {
        if(guided.materials[i].ramp_normal_guide)
        {
            if(slot || original.materials[i].ramp_normal_guide || !neutral.materials[i].ramp_normal_guide ||
                neutral.materials[i].ramp_normal_guide->strength!=0.F)return false;
            slot=i;
        }
        else if(neutral.materials[i].ramp_normal_guide || original.materials[i].ramp_normal_guide)return false;
    }
    if(!slot)return false;
    const auto p=base.character_position;
    const float front=original.faces_negative_z?-1.F:1.F;
    float model[16];bx::mtxSRT(model,1,1,1,0,.25F,0,p[0],p[1],p[2]);
    const auto direction=ResolveRampNormalGuide(*guided.materials[*slot].ramp_normal_guide,model,guided.bind_world);
    if(direction[3]<=0.F)return false;
    const CameraPlacement cam{{p[0]+.22F,p[1]+1.21F,p[2]+front*1.70F},
        {p[0],p[1]+1.13F,p[2]},true};
    auto marker_a=original,marker_b=guided;
    for(unsigned c=0;c<3;++c){marker_a.materials[*slot].base_color[c]*=.08F;marker_b.materials[*slot].base_color[c]*=.08F;}
    // Isolate a signed zero-strength reload in a separate scope to limit GPU memory.
    {
        SceneRenderer a,b;SceneViewportTarget ta,tb;
        if(!a.Initialize(base.geometry,false)||!b.Initialize(base.geometry,false)||
            !a.SetCharacter(original,p)||!b.SetCharacter(neutral,p))return false;
        for(auto* r:{&a,&b}){r->SetCamera(cam);r->PlaceCharacter(p,.25F);r->TrimDoorPoses(0);}
        for(const auto& style:base.fidelity_profiles)
        {
            a.ApplyFidelity(style);b.ApplyFidelity(style);
            const auto img=Capture(a,ta);
            if(img.empty()||Capture(b,tb)!=img)return false;
        }
    }
    SceneRenderer a,b,ma,mb;SceneViewportTarget ta,tb,tma,tmb;
    if(!a.Initialize(base.geometry,false)||!b.Initialize(base.geometry,false)||
        !ma.Initialize(base.geometry,false)||!mb.Initialize(base.geometry,false)||
        !a.SetCharacter(original,p)||!b.SetCharacter(guided,p)||!ma.SetCharacter(marker_a,p)||!mb.SetCharacter(marker_b,p))return false;
    for(auto* r:{&a,&b,&ma,&mb}){r->SetCamera(cam);r->PlaceCharacter(p,.25F);r->TrimDoorPoses(0);}
    for(const auto& style:base.fidelity_profiles)
    {
        for(auto* r:{&a,&b,&ma,&mb})r->ApplyFidelity(style);
        std::size_t changed_total=0;
        for(float sign:{-1.F,1.F})
        {
            for(auto* r:{&a,&b,&ma,&mb})
                if(!r->SetActorKeyLight(std::array{direction[0]*sign,direction[1]*sign,direction[2]*sign},ActorKeySpace::World))return false;
            const auto x=Capture(a,ta),y=Capture(b,tb),mx=Capture(ma,tma),my=Capture(mb,tmb);
            if(x.empty()||x.size()!=y.size()||x.size()!=mx.size()||x.size()!=my.size())return false;
            std::size_t changed=0,leaked=0;
            for(std::size_t i=0;i<x.size();++i)
            {
                if(x[i][3]!=y[i][3])return false;
                if(x[i]==y[i])continue;
                ++changed;leaked+=(x[i]==mx[i]&&y[i]==my[i]);
            }
            std::cout<<"RampNormalGuide,"<<style.id<<','<<sign<<','<<changed<<','<<leaked<<'\n';
            if(leaked)return false;
            changed_total+=changed;
        }
        if(changed_total<35)return false;
        a.SetPlainCharacterPresentation(true);b.SetPlainCharacterPresentation(true);
        const auto plain=Capture(a,ta);
        if(plain.empty()||Capture(b,tb)!=plain)return false;
        a.SetPlainCharacterPresentation(false);b.SetPlainCharacterPresentation(false);
    }
    return true;
}

bool VerifyFaceFieldSweep(const NativeProject& project)
{
    if (!project.character || !project.SelectedFidelity()) return false;
    const auto& actor=*project.character;
    const auto& style=*project.SelectedFidelity();
    const auto face=std::ranges::find_if(actor.materials,[](const auto& m) {
        return m.region=="Face" && m.semantic=="Skin" && m.face_field;
    });
    if (!style.face || face==actor.materials.end() || face->face_field->head>=actor.bind_world.size()) return false;
    const auto p=project.character_position;
    const auto& head=actor.bind_world[face->face_field->head];
    const std::array pivot{p[0]+head[12],p[1]+head[13]+.02F,p[2]+head[14]};
    const float front=actor.faces_negative_z ? -1.F : 1.F;
    SceneRenderer renderer,marker;
    SceneViewportTarget target,marker_target;
    auto actor_mask=actor;
    auto& mask=actor_mask.materials[static_cast<std::size_t>(face-actor.materials.begin())];
    for (unsigned c=0;c<3;++c) mask.base_color[c]*=.1F;
    if (!renderer.Initialize(project.geometry,false) || !marker.Initialize(project.geometry,false) ||
        !renderer.SetCharacter(actor,p) || !marker.SetCharacter(actor_mask,p)) return false;
    for (auto* r:{&renderer,&marker}) {
        r->ApplyFidelity(style);
        // Marker should not change geometry or any independent scene light.
        r->SetViewportSamples(1);
    }
    unsigned cases=0,positive=0,off_exact=0;
    std::size_t leaked=0,changed_total=0;
    for (int yaw=-90;yaw<=90;yaw+=15)
    {
        const auto a=yaw*.01745329252F;
        const CameraPlacement camera{{pivot[0]+std::sin(a)*.72F,pivot[1],pivot[2]+front*std::cos(a)*.72F},pivot,true};
        renderer.SetCamera(camera);marker.SetCamera(camera);
        for (int light=0;light<360;light+=30)
        {
            const auto angle=light*.01745329252F;
            const std::array direction{std::sin(angle),.12F,front*std::cos(angle)};
            if (!renderer.SetActorKeyLight(direction,ActorKeySpace::World) || !marker.SetActorKeyLight(direction,ActorKeySpace::World)) return false;
            renderer.SetCharacterFaceDetailEnabled(false);marker.SetCharacterFaceDetailEnabled(false);
            const auto off=Capture(renderer,target),skin=Capture(marker,marker_target);
            renderer.SetCharacterFaceDetailEnabled(true);
            const auto on=Capture(renderer,target);
            renderer.SetCharacterFaceDetailEnabled(false);
            const auto restore=Capture(renderer,target);
            if (off.empty() || on.size()!=off.size() || skin.size()!=off.size() || restore.size()!=off.size()) return false;
            ++cases;off_exact+=off==restore;
            std::size_t changed=0,escape=0,marked=0;
            for (std::size_t i=0;i<off.size();++i)
            {
                const bool skin_pixel=off[i]!=skin[i];marked+=skin_pixel;
                if (off[i]==on[i]) continue;
                ++changed;
                if (!skin_pixel) ++escape;
            }
            leaked+=escape;changed_total+=changed;positive+=changed>0;
            std::cout<<"FaceFieldSweep,"<<yaw<<','<<light<<','<<marked<<','<<changed<<','<<escape<<','<<(off==restore)<<'\n';
        }
    }
    std::cout<<"FaceFieldSweepSummary,"<<cases<<','<<positive<<','<<off_exact<<','<<changed_total<<','<<leaked<<'\n';
    return cases==156 && positive>=120 && off_exact==cases && leaked==0;
}

// Project the explicitly proposed UV eye zone into the actual visible face.
// A fixed back key and marker/all-lit/all-shadow references select only
// visible core pixels, never background, hair or anti-aliased zone edges.
bool VerifyFaceEyeZone(const NativeProject& subject,const NativeProject& zone,
    const NativeProject& full,const NativeProject& zero)
{
    if (!subject.character || !zone.character || !full.character || !zero.character ||
        !subject.SelectedFidelity()) return false;
    const auto& role=*subject.character;
    const auto& style=*subject.SelectedFidelity();
    const auto face=std::ranges::find_if(role.materials,[](const auto& m) {
        return m.region=="Face" && m.semantic=="Skin" && m.face_field;
    });
    if (!style.face || face==role.materials.end() || face->face_field->head>=role.bind_world.size()) return false;
    const auto p=subject.character_position;const auto& head=role.bind_world[face->face_field->head];
    const std::array pivot{p[0]+head[12],p[1]+head[13]+.02F,p[2]+head[14]};
    const float front=role.faces_negative_z ? -1.F : 1.F;
    SceneRenderer tested,marker,lit,dark;
    SceneViewportTarget target,marker_target,lit_target,dark_target;
    for (const auto& item:{std::pair{&tested,&subject},std::pair{&marker,&zone},
        std::pair{&lit,&full},std::pair{&dark,&zero}})
    {
        if (item.second->character_runtime_sha256!=subject.character_runtime_sha256 ||
            item.second->scene_runtime_sha256!=subject.scene_runtime_sha256 ||
            !item.first->Initialize(subject.geometry,false) ||
            !item.first->SetCharacter(*item.second->character,p)) return false;
        item.first->ApplyFidelity(style);item.first->SetViewportSamples(1);
    }
    const auto delta=[](const Pixel& a,const Pixel& b) {
        int d=0;for (unsigned i=0;i<3;++i)d=std::max(d,std::abs(int(a[i])-int(b[i])));return d;
    };
    constexpr std::uint16_t zone_width=960,zone_height=540;
    unsigned cases=0,positive_zone=0;std::size_t sampled=0,invaded=0;
    double worst=0.0;
    for (int yaw=-90;yaw<=90;yaw+=15)
    {
        const auto a=yaw*.01745329252F;
        const CameraPlacement camera{{pivot[0]+std::sin(a)*.72F,pivot[1],pivot[2]+front*std::cos(a)*.72F},pivot,true};
        for (auto* rr:{&tested,&marker,&lit,&dark})rr->SetCamera(camera);
        for (auto* rr:{&marker,&lit,&dark})if(!rr->SetActorKeyLight(std::array{0.F,.12F,-front},ActorKeySpace::World)) return false;
        const auto m=Capture(marker,marker_target,zone_width,zone_height),l=Capture(lit,lit_target,zone_width,zone_height),z=Capture(dark,dark_target,zone_width,zone_height);
        if (m.empty() || l.size()!=m.size() || z.size()!=m.size()) return false;
        std::vector<std::size_t> core;
        for (std::size_t i=0;i<m.size();++i)
            if (m[i]==l[i] && delta(m[i],z[i])>=8)core.push_back(i);
        positive_zone+=!core.empty();
        for (int light=0;light<360;light+=30)
        {
            const auto angle=light*.01745329252F;
            const std::array direction{std::sin(angle),.12F,front*std::cos(angle)};
            if(!tested.SetActorKeyLight(direction,ActorKeySpace::World) ||
                !lit.SetActorKeyLight(direction,ActorKeySpace::World)) return false;
            const auto actual=Capture(tested,target,zone_width,zone_height),reference=Capture(lit,lit_target,zone_width,zone_height);
            if(actual.size()!=m.size() || reference.size()!=m.size())return false;
            std::size_t fail=0;for(auto i:core)fail+=delta(actual[i],reference[i])>1;
            ++cases;sampled+=core.size();invaded+=fail;
            const auto rate=core.empty()?0.0:100.0*double(fail)/double(core.size());
            worst=std::max(worst,rate);
            std::cout<<"EyeZoneSweep,"<<yaw<<','<<light<<','<<core.size()<<','<<fail<<','<<rate<<'\n';
        }
    }
    std::cout<<"EyeZoneSweepSummary,"<<cases<<','<<positive_zone<<','<<sampled<<','<<invaded<<','<<worst<<'\n';
    // The mask is proposed, not artist-approved. Keep the inherited 1% gate
    // per visible case, with a minimum number of actual projected views.
    return cases==156 && positive_zone>=5 && sampled>=500 && worst<=1.0;
}

bool VerifyPaintedFaceShadow(const NativeProject& baseline,const NativeProject& candidate)
{
    if(!baseline.character||!candidate.character||!baseline.anime_ramp)return false;
    auto off=*candidate.character,mask=*candidate.character,zero=*baseline.character;
    const auto it=std::ranges::find_if(off.materials,[](const auto& m){return m.face_field&&m.face_field->painted_shadow;});
    if(it==off.materials.end())return false;
    const auto slot=static_cast<std::size_t>(it-off.materials.begin());
    const auto paint=*it->face_field->painted_shadow;
    if(paint.strength<=0.F||!zero.materials.at(slot).face_field)return false;
    zero.materials[slot].face_field->painted_shadow=paint; // enabled zero-blue mask
    it->face_field->painted_shadow.reset(); // nonzero-blue, default disabled
    mask.materials[slot].face_field->painted_shadow.reset();
    for(unsigned c=0;c<3;++c)mask.materials[slot].base_color[c]*=.13F; // isolate actual projected skin pixels
    const auto p=baseline.character_position;
    const float front=baseline.character->faces_negative_z?-1.F:1.F;
    const auto draw=[&](const SkinnedCharacter& actor,float side,bool face_enabled) {
        SceneRenderer renderer;SceneViewportTarget target;
        if(!renderer.Initialize(baseline.geometry,false)||!renderer.SetCharacter(actor,p))return Image{};
        renderer.SetCamera(CameraPlacement{{p[0]+side,p[1]+1.48F,p[2]+front*.72F},{p[0],p[1]+1.39F,p[2]},true});
        renderer.SetAnimeProfile(&*baseline.anime_ramp);renderer.SetAnimeEnabled(true);
        renderer.SetCharacterFaceDetailEnabled(face_enabled);
        if(!renderer.SetRampLightDirection(std::array{.12F,.25F,-front}))return Image{};
        return Capture(renderer,target);
    };
    std::size_t painted=0,leaked=0,brightened=0;
    for(float side:{-.36F,0.F,.36F})
    {
        const auto base=draw(*baseline.character,side,true),disabled=draw(off,side,true);
        const auto active=draw(*candidate.character,side,true),mask_img=draw(mask,side,true);
        if(base.empty()||base!=disabled||base!=draw(zero,side,true)||
            active.size()!=base.size()||mask_img.size()!=base.size()||
            draw(*candidate.character,side,false)!=draw(off,side,false))return false;
        for(std::size_t i=0;i<base.size();++i)
        {
            if(base[i][3]!=active[i][3])return false;
            if(base[i]==active[i])continue;
            ++painted;if(base[i]==mask_img[i])++leaked;
            for(unsigned c=0;c<3;++c)if(active[i][c]>base[i][c])++brightened;
        }
    }
    std::cout<<"Painted face shadow pixels="<<painted<<"; outside face slot="<<leaked
        <<"; brighter channels="<<brightened<<"; zero-B, default and face-detail disabled exact.\n";
    return painted>100&&leaked==0&&brightened==0;
}

// Actual approved material candidate A/B on the same original rig/geometry.
// Modern signed Fidelity profiles are authoritative (Classic Cel may disable
// face details by design), unlike the earlier legacy diagnostic ramp fixture.
bool VerifyReviewedFaceField(const NativeProject& baseline,const NativeProject& candidate,const char* directory)
{
    if(!baseline.character||!candidate.character||baseline.character_runtime_sha256!=candidate.character_runtime_sha256||
        baseline.scene_runtime_sha256!=candidate.scene_runtime_sha256||baseline.recipe_sha256!=candidate.recipe_sha256||
        baseline.character_position!=candidate.character_position||baseline.character_material_sha256==candidate.character_material_sha256||
        baseline.fidelity_profiles.empty()||baseline.fidelity_profiles.size()!=candidate.fidelity_profiles.size())return false;
    auto zero=*baseline.character,off=*candidate.character,marker=zero;
    const auto& active=*candidate.character;
    const auto it=std::ranges::find_if(active.materials,[](const auto& m){return m.name=="Fate_Head_Skin"&&m.face_field&&m.face_field->painted_shadow;});
    if(it==active.materials.end()||!it->face_field->painted_shadow||active.materials.size()!=zero.materials.size())return false;
    const auto slot=static_cast<std::size_t>(it-active.materials.begin());
    const auto& orig=zero.materials.at(slot);
    const auto paint=*it->face_field->painted_shadow;
    if(orig.name!=it->name||!orig.face_field||orig.face_field->painted_shadow!=it->face_field->painted_shadow||
        orig.face_field->head!=it->face_field->head||orig.face_field->parameters!=it->face_field->parameters||
        orig.face_field->uv_rect||it->face_field->uv_rect||paint.strength<=0.F||
        it->face_field->head>=active.bind_world.size())return false;
    auto unpainted=paint;unpainted.strength=0.F;
    off.materials[slot].face_field->painted_shadow=unpainted;
    for(unsigned c=0;c<3;++c)marker.materials[slot].base_color[c]*=.13F;
    const auto p=baseline.character_position;
    const auto& h=active.bind_world[it->face_field->head];
    const std::array pivot{p[0]+h[12],p[1]+h[13]+.025F,p[2]+h[14]};
    const float front=active.faces_negative_z?-1.F:1.F;
    constexpr std::uint16_t w=640,hpx=360;
    const auto output=std::filesystem::path(directory);
    if(!std::filesystem::create_directory(output))return false;
    const auto draw=[&](const SkinnedCharacter& actor,const NativeFidelityProfile& style,const CameraPlacement& cam,bool face_enabled){
        SceneRenderer renderer;SceneViewportTarget target;
        if(!renderer.Initialize(baseline.geometry,false)||!renderer.SetCharacter(actor,p))return Image{};
        renderer.ApplyFidelity(style);renderer.SetViewportSamples(1);
        renderer.SetCamera(cam);renderer.SetCharacterFaceDetailEnabled(face_enabled);
        // Keep one independent, world-space key for exact same-camera A/B.
        if(!renderer.SetActorKeyLight(std::array{.12F,.25F,-front},ActorKeySpace::World))return Image{};
        return Capture(renderer,target,w,hpx);
    };
    const auto write=[&](const std::string& name,const Image& pixels){
        std::ofstream f(output/(name+".rgba"),std::ios::binary);
        f.write(reinterpret_cast<const char*>(pixels.data()),pixels.size()*sizeof(Pixel));return static_cast<bool>(f);
    };
    std::size_t total=0,protected_pixels=0,brighter=0;unsigned positive_styles=0,disabled_styles=0;
    for(std::size_t k=0;k<baseline.fidelity_profiles.size();++k)
    {
        const auto& style=baseline.fidelity_profiles[k];const auto& other=candidate.fidelity_profiles[k];
        if(style.id!=other.id||style.signed_preset_sha256!=other.signed_preset_sha256||style.signed_ramp_sha256!=other.signed_ramp_sha256)return false;
        std::size_t changed_style=0;
        for(int yaw:{-45,0,45})
        {
            const float a=yaw*.01745329252F;
            const CameraPlacement cam{{pivot[0]+std::sin(a)*.72F,pivot[1],pivot[2]+front*std::cos(a)*.72F},pivot,true};
            const auto base=draw(zero,style,cam,style.face),image=draw(active,style,cam,style.face);
            const auto disabled=draw(off,style,cam,style.face),mask=draw(marker,style,cam,style.face);
            if(base.empty()||base.size()!=image.size()||base!=disabled||base.size()!=mask.size())
            {std::cerr<<"Reviewed Face zero strength mismatch "<<style.id<<','<<yaw<<'\n';return false;}
            if(draw(zero,style,cam,false)!=draw(active,style,cam,false))
            {std::cerr<<"Reviewed Face detail-off mismatch "<<style.id<<','<<yaw<<'\n';return false;}
            std::size_t changed=0,leaks=0,bright=0;
            for(std::size_t i=0;i<base.size();++i)
            {
                if(base[i][3]!=image[i][3])return false;
                if(base[i]==image[i])continue;
                ++changed;leaks+=base[i]==mask[i];
                for(unsigned c=0;c<3;++c)bright+=image[i][c]>base[i][c];
            }
            std::cout<<"ReviewedFaceField,"<<style.id<<','<<yaw<<",face-enabled,"<<style.face<<",changed,"<<changed
                <<",outside-face,"<<leaks<<",brighter,"<<bright<<",zero-strength-and-detail-off-exact,1\n";
            if(leaks||bright||(!style.face&&changed))return false;
            const auto tag=style.id+"-"+std::to_string(yaw);
            if(!write(tag+"-source",base)||!write(tag+"-candidate",image)||!write(tag+"-region-marker",mask))return false;
            total+=changed;protected_pixels+=leaks;brighter+=bright;changed_style+=changed;
        }
        if(style.face){if(changed_style<100)return false;++positive_styles;}
        else ++disabled_styles;
    }
    std::cout<<"ReviewedFaceFieldSummary,changed,"<<total<<",outside-face,"<<protected_pixels<<",brighter,"<<brighter
        <<",positive-styles,"<<positive_styles<<",disabled-styles,"<<disabled_styles<<'\n';
    return positive_styles>0&&total>100&&!protected_pixels&&!brighter;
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

bool VerifyFaceAtlas(const NativeProject& original,const NativeProject& atlased)
{
    if (!original.character || !atlased.character || !original.anime_ramp) return false;
    auto plain = *original.character;
    auto mapped = *atlased.character;
    const auto at = std::ranges::find_if(mapped.materials,[](const auto& material) {
        return material.region=="Face" && material.semantic=="Skin" && material.face_field;
    });
    constexpr std::array rect{0.125F,0.25F,0.375F,0.75F};
    if (at==mapped.materials.end() || at->face_field->uv_rect!=rect) return false;
    const auto slot=static_cast<std::uint32_t>(at-mapped.materials.begin());
    // Remap just the Face triangles to a subregion. Dedicated copies prevent
    // altering shared streams used by eyes, hair, or other material slots.
    plain.materials[slot].base_texture.reset();
    mapped.materials[slot].base_texture.reset();
    unsigned streams=0;
    for (auto& primitive : mapped.primitives)
    {
        if (primitive.material!=slot) continue;
        auto remapped=mapped.vertex_streams.at(primitive.vertex_stream);
        for (auto& vertex : remapped)
            if (auto& uv=vertex.uv0; uv)
                *uv={rect[0]+(*uv)[0]*(rect[2]-rect[0]),rect[1]+(*uv)[1]*(rect[3]-rect[1])};
        primitive.vertex_stream=static_cast<std::uint32_t>(mapped.vertex_streams.size());
        mapped.vertex_streams.push_back(std::move(remapped));
        ++streams;
    }
    if (!streams) return false;
    auto outside=mapped, none=mapped, marker=plain;
    outside.materials[slot].face_field->uv_rect=std::array{0.625F,0.125F,0.875F,0.875F};
    none.materials[slot].face_field.reset();
    for (unsigned c=0;c<3;++c) marker.materials[slot].base_color[c]*=0.1F;
    const auto p=original.character_position;
    const float front=plain.faces_negative_z ? -1.F : 1.F;
    const auto draw=[&](const SkinnedCharacter& actor,float side) {
        SceneRenderer renderer;
        SceneViewportTarget target;
        if (!renderer.Initialize(original.geometry,false) || !renderer.SetCharacter(actor,p)) return Image{};
        renderer.SetCamera({{p[0],p[1]+1.48F,p[2]+front*0.67F},{p[0],p[1]+1.39F,p[2]},true});
        renderer.SetAnimeProfile(&*original.anime_ramp);
        renderer.SetAnimeEnabled(true);
        if (!renderer.SetRampLightDirection({side,0.12F,-front*0.13F})) return Image{};
        return Capture(renderer,target);
    };
    for (float side : {-0.97F,0.97F})
    {
        const auto a=draw(plain,side), b=draw(mapped,side), c=draw(outside,side),
            d=draw(none,side), m=draw(marker,side);
        if (a.empty() || a.size()!=b.size() || a.size()!=c.size() || a.size()!=d.size() || a.size()!=m.size()) return false;
        unsigned face=0, remap_large=0,outside_leaks=0, fallback_effect=0;
        for (std::size_t i=0;i<a.size();++i)
        {
            face+=a[i]!=m[i];
            outside_leaks+=(a[i]==m[i] && a[i]!=b[i]);
            fallback_effect+=b[i]!=d[i];
            for (unsigned channel=0;channel<3;++channel)
                remap_large+=std::abs(int(a[i][channel])-int(b[i][channel]))>2;
            if (a[i][3]!=b[i][3]) return false;
        }
        std::cout << "Face atlas side " << side << ": marked face pixels=" << face
            << ", remap channels above two code points=" << remap_large
            << ", non-face changed=" << outside_leaks
            << ", field affected=" << fallback_effect
            << ", unrelated atlas island matches ordinary light=" << (c==d) << '\n';
        if (face<300 || remap_large>face/100 || outside_leaks || fallback_effect<50 || c!=d) return false;
    }
    return true;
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

bool VerifyPitchAuthoring(const char* source)
{
    namespace fs=std::filesystem;
    const fs::path source_path(source);
    const auto draft_path=source_path.parent_path()/"pitch-authoring.project.json";
    if (!fs::copy_file(source_path,draft_path)) return false;
    const auto raw_path=draft_path.u8string();
    const std::string draft_utf8(raw_path.begin(),raw_path.end());
    const auto read=[](const fs::path& file) {
        std::ifstream in(file,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in),{});
    };
    const auto before=read(draft_path);
    constexpr std::string_view slot="F00_000_00_Face_00_SKIN";
    const auto official_profile=source_path.parent_path()/"camera-corrective.profile.json";
    const auto original=read(official_profile);
    const auto number_of_revisions=[&]() {
        std::size_t n=0;
        for (const auto& e : fs::directory_iterator(draft_path.parent_path()))
            if (e.path().filename().string().starts_with("corrective-pitch-")) ++n;
        return n;
    };
    const auto current=[&](const NativeEditSession& edit) -> const CharacterCameraCorrection* {
        const auto& p=edit.Project();
        if (!p.character) return nullptr;
        for (const auto& m : p.character->materials)
            if (m.name==slot && m.camera_correction) return &*m.camera_correction;
        return nullptr;
    };
    std::string error;
    const auto edit=NativeEditSession::Open(draft_utf8.c_str(),error);
    if (!edit || !current(*edit) || current(*edit)->pitch || before.empty() || original.empty()) return false;
    if (edit->ConfigureCharacterCorrectivePitch("unknown",CharacterCorrectionPitch{1.F,1.F},error) ||
        edit->ConfigureCharacterCorrectivePitch(slot,CharacterCorrectionPitch{1.5F,0.F},error) ||
        edit->ConfigureCharacterCorrectivePitch(slot,CharacterCorrectionPitch{1.F,1.F},error,
            [](const NativeProject&,std::string& diagnostic){ diagnostic="renderer rejected"; return false; }) ||
        read(draft_path)!=before || number_of_revisions()!=0) return false;
    const auto strength=CharacterCorrectionPitch{0.F,1.25F};
    const auto written=edit->ConfigureCharacterCorrectivePitch(slot,strength,error);
    if (!written) { std::cerr << error << '\n'; return false; }
    const auto reopened=NativeEditSession::Open(draft_utf8.c_str(),error);
    if (!reopened || !current(*reopened) || current(*reopened)->pitch!=std::optional{strength} ||
        current(*reopened)->center!=current(*edit)->center || current(*reopened)->radii!=current(*edit)->radii ||
        current(*reopened)->negative_metres!=current(*edit)->negative_metres ||
        current(*reopened)->positive_metres!=current(*edit)->positive_metres ||
        !reopened->SavedExportRevision() || number_of_revisions()!=1 ||
        read(draft_path)==before || read(official_profile)!=original || read(source_path)!=before) return false;
    const auto reset=reopened->ConfigureCharacterCorrectivePitch(slot,std::nullopt,error);
    const auto reopened_reset=NativeEditSession::Open(draft_utf8.c_str(),error);
    if (!reset || !reopened_reset || !current(*reopened_reset) || current(*reopened_reset)->pitch ||
        number_of_revisions()!=2 || read(official_profile)!=original || read(source_path)!=before) return false;
    std::cout << "Camera pitch authoring: invalid slot, over-limit strength and renderer refusal leave no revision; "
        "save/reopen preserves separate strengths and original geometry; reset restores original settings.\n";
    return true;
}

bool VerifyCameraPitch(const NativeProject& legacy,const NativeProject& pitch)
{
    if (!legacy.character || !pitch.character || !legacy.SelectedFidelity() || !legacy.character_motion) return false;
    auto neutral=*legacy.character;
    std::size_t authored=0, head=0;
    for (std::size_t i=0;i<neutral.materials.size();++i)
    {
        if (neutral.materials[i].camera_correction.has_value()!=pitch.character->materials[i].camera_correction.has_value())
            return false;
        if (!neutral.materials[i].camera_correction) continue;
        const auto& adjusted=*pitch.character->materials[i].camera_correction;
        if (!adjusted.pitch || adjusted.pitch->above_scale!=0.0F || adjusted.pitch->below_scale!=1.25F ||
            neutral.materials[i].camera_correction->pitch) return false;
        head=adjusted.head;
        neutral.materials[i].camera_correction.reset();
        ++authored;
    }
    if (authored!=1) return false;
    NativeCharacterMotion motion;
    if (!motion.Initialize(*legacy.character,*legacy.character_motion) ||
        !motion.SampleLoop(legacy.character_motion->duration_seconds*0.12F)) return false;
    const auto p=legacy.character_position;
    const auto facing=legacy.character->faces_negative_z?-1.F:1.F;
    // Measure the test's angles in the actual posed head frame. The imported
    // Walk tilts the head, so a world-level camera is not a head-level camera.
    const auto& bind=legacy.character->bind_world.at(head);
    float inverse[16], delta[16];
    bx::mtxInverse(inverse,bind.data());
    bx::mtxMul(delta,inverse,motion.WorldPose()[head].data());
    const auto pivot=bx::add(bx::mul(bx::Vec3{bind[12],bind[13],bind[14]},delta),bx::Vec3{p[0],p[1],p[2]});
    const auto right=bx::normalize(bx::Vec3{delta[0],delta[1],delta[2]});
    const auto up=bx::normalize(bx::Vec3{delta[4],delta[5],delta[6]});
    const auto forward=bx::mul(bx::normalize(bx::Vec3{delta[8],delta[9],delta[10]}),facing);
    const auto aim=bx::add(pivot,bx::mul(up,-0.016F));
    constexpr std::array<float,7> yaw{0.93F,0.93F,0.93F,0.93F,0.F,2.6F,0.93F};
    constexpr std::array<float,7> elevation{0.F,0.42F,-0.39F,1.49F,0.42F,-0.39F,0.F};
    using Images=std::array<Image,yaw.size()>;
    const auto render=[&](const SkinnedCharacter& figure) {
        SceneRenderer renderer;
        SceneViewportTarget target;
        Images result;
        if (!renderer.Initialize(legacy.geometry,false) || !renderer.SetCharacter(figure,p) ||
            !renderer.SetCharacterPose(motion.WorldPose())) return result;
        renderer.ApplyFidelity(*legacy.SelectedFidelity());
        renderer.SetOutlineEnabled(true);
        for (std::size_t i=0;i<result.size();++i)
        {
            const float r=0.78F*std::cos(elevation[i]), rise=0.78F*std::sin(elevation[i]);
            const auto eye=bx::add(pivot,bx::add(bx::mul(up,rise),
                bx::add(bx::mul(right,r*std::sin(yaw[i])),bx::mul(forward,r*std::cos(yaw[i])))));
            renderer.SetCamera({{eye.x,eye.y,eye.z},{aim.x,aim.y,aim.z},true});
            result[i]=Capture(renderer,target);
        }
        return result;
    };
    const auto base=render(*legacy.character), edited=render(*pitch.character), off=render(neutral);
    std::array<std::size_t,yaw.size()> changed{};
    for (std::size_t n=0;n<edited.size();++n)
    {
        if (edited[n].empty() || base[n].size()!=edited[n].size() || off[n].size()!=edited[n].size()) return false;
        for (std::size_t i=0;i<edited[n].size();++i) changed[n]+=base[n][i]!=edited[n][i];
    }
    std::cout << "Signed corrective pitch: level/above/below " << changed[0] << '/' << changed[1] << '/'
        << changed[2] << "; pole equals uncorrected " << (edited[3]==off[3])
        << "; front/back unchanged " << (edited[4]==off[4] && edited[5]==off[5])
        << "; return to level exact " << (edited[6]==edited[0]) << '\n';
    return changed[0]==0 && base[0]!=off[0] && changed[1]>10 && changed[2]>10 &&
        edited[3]==off[3] && edited[4]==off[4] && edited[5]==off[5] && edited[6]==edited[0];
}

bool VerifyCameraMorphAuthoring(const char* path)
{
    namespace fs=std::filesystem;
    const fs::path input(path), draft=input.parent_path()/"camera-morph-editor-draft.project.json";
    if (!fs::copy_file(input,draft)) return false;
    const auto bytes=draft.u8string();
    const std::string utf8(bytes.begin(),bytes.end());
    const auto read=[](const fs::path& file) {
        std::ifstream in(file,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in),{});
    };
    const auto original=read(input), authored=read(input.parent_path()/"camera-morph.material.json"),
        mesh=read(input.parent_path()/"camera-morph.vrm");
    if (original.empty() || authored.empty() || mesh.empty()) return false;
    const auto generated=[&]() {
        std::size_t count=0;
        for (const auto& e : fs::directory_iterator(input.parent_path()))
            count+=e.path().filename().string().starts_with("camera-morph-") && e.path().extension()==".json" &&
                e.path()!=draft;
        return count;
    };
    const auto prior=generated();
    constexpr std::string_view slot="F00_000_00_Face_00_SKIN";
    std::string error;
    const auto editor=NativeEditSession::Open(utf8.c_str(),error);
    if (!editor) { std::cerr << error << '\n'; return false; }
    const auto before=editor->CurrentCharacterCameraMorph(slot);
    const auto choices=editor->CharacterCameraMorphTargets(slot);
    if (!before || before->target!="Camera render diagnostic" || before->peak_weight!=1.F ||
        std::ranges::find(choices,before->target)==choices.end()) return false;
    auto invalid=*before;
    invalid.target="Nonexistent corrective";
    if (editor->ConfigureCharacterCameraMorph(slot,invalid,error)) return false;
    invalid=*before;
    invalid.head="Nonexistent joint";
    if (editor->ConfigureCharacterCameraMorph(slot,invalid,error)) return false;
    invalid=*before;
    invalid.peak_weight=std::numeric_limits<float>::infinity();
    if (editor->ConfigureCharacterCameraMorph(slot,invalid,error)) return false;
    invalid=*before;
    invalid.yaw_core_degrees=invalid.yaw_radius_degrees;
    if (editor->ConfigureCharacterCameraMorph(slot,invalid,error)) return false;
    invalid=*before;
    invalid.pitch_core_degrees=-1.F;
    if (editor->ConfigureCharacterCameraMorph(slot,invalid,error)) return false;
    auto edited=*before;
    edited.peak_weight=.625F;
    edited.yaw_degrees=-35.F;
    edited.yaw_radius_degrees=24.F;edited.pitch_radius_degrees=35.F;
    edited.yaw_core_degrees=7.F;edited.pitch_core_degrees=9.F;
    if (editor->ConfigureCharacterCameraMorph(slot,edited,error,
        [](const NativeProject&,std::string& reason){reason="test viewport refusal";return false;}) ||
        read(draft)!=original || generated()!=prior) return false;
    if (!editor->ConfigureCharacterCameraMorph(slot,edited,error))
    {
        std::cerr << error << '\n';
        return false;
    }
    const auto reopened=NativeEditSession::Open(utf8.c_str(),error);
    if (!reopened || reopened->CurrentCharacterCameraMorph(slot)!=std::optional{edited} ||
        !reopened->SavedExportRevision() || generated()!=prior+1) return false;
    if (!reopened->ConfigureCharacterCameraMorph(slot,std::nullopt,error)) return false;
    const auto cleared=NativeEditSession::Open(utf8.c_str(),error);
    if (!cleared || cleared->CurrentCharacterCameraMorph(slot) || generated()!=prior+2 ||
        read(input)!=original || read(input.parent_path()/"camera-morph.material.json")!=authored ||
        read(input.parent_path()/"camera-morph.vrm")!=mesh) return false;
    const auto other=std::ranges::find_if(choices,[](const auto& name){return name=="Camera editor second diagnostic";});
    if (other==choices.end()) return false;
    auto second=edited;
    second.target=*other;
    second.yaw_degrees=35.F;
    second.yaw_core_degrees=0.F;second.pitch_core_degrees=0.F;
    const auto before_multi=read(draft);
    if (cleared->ConfigureCharacterCameraMorphs(slot,{edited,edited},error) || read(draft)!=before_multi)
        return false;
    const auto dual=cleared->ConfigureCharacterCameraMorphs(slot,{edited,second},error);
    const auto cold=NativeEditSession::Open(utf8.c_str(),error);
    if (!dual || !cold || generated()!=prior+3 || !cold->SavedExportRevision()) return false;
    const auto restored=cold->CurrentCharacterCameraMorphs(slot);
    if (restored.size()!=2 || std::ranges::find(restored,edited)==restored.end() ||
        std::ranges::find(restored,second)==restored.end()) return false;
    const auto dual_saved=read(draft);
    if (cold->ConfigureCharacterCameraMorph(slot,std::nullopt,error) || read(draft)!=dual_saved ||
        !cold->ConfigureCharacterCameraMorphs(slot,{second},error)) return false;
    const auto single_again=NativeEditSession::Open(utf8.c_str(),error);
    if (!single_again || single_again->CurrentCharacterCameraMorph(slot)!=std::optional{second} ||
        generated()!=prior+4 || read(input)!=original ||
        read(input.parent_path()/"camera-morph.material.json")!=authored ||
        read(input.parent_path()/"camera-morph.vrm")!=mesh) return false;
    std::cout << "Camera morph authoring: distinct target validation, rollback, dual save/reopen and single removal passed.\n";
    return true;
}

bool VerifyCameraMorphRendering(const NativeProject& project,const NativeProject* signed_actor)
{
    if (!project.character || !project.character_motion || !project.SelectedFidelity() || project.bricks.empty()) return false;
    auto authored=*project.character, baked=*project.character;
    const auto find_head=std::ranges::find(authored.node_names,std::string_view("J_Bip_C_Head"));
    if (find_head==authored.node_names.end()) return false;
    const auto head=static_cast<std::uint32_t>(find_head-authored.node_names.begin());
    std::size_t affected=0;
    for (std::size_t i=0;i<authored.primitives.size();++i)
    {
        auto& p=authored.primitives[i];
        if (!p.material || authored.materials[*p.material].name!="F00_000_00_Face_00_SKIN") continue;
        const auto& base=authored.vertex_streams[p.vertex_stream];
        const auto stream=static_cast<std::uint32_t>(authored.morph_delta_streams.size());
        const auto target=static_cast<std::uint32_t>(p.morph_targets.size());
        constexpr std::array<float,3> shift{.024F,0.F,0.F};
        authored.morph_delta_streams.emplace_back(base.size(),shift);
        p.morph_targets.push_back({"Camera render diagnostic",0.F,stream,{},{}});
        p.camera_morphs={{head,target,50.F,15.F,20.F,15.F,1.F}};
        auto& baked_primitive=baked.primitives[i];
        baked_primitive.vertex_stream=static_cast<std::uint32_t>(baked.vertex_streams.size());
        auto& shifted=baked.vertex_streams.emplace_back(base);
        for (auto& vertex : shifted) vertex.position[0]+=shift[0];
        ++affected;
    }
    if (!affected) return false;
    NativeCharacterMotion motion;
    if (!motion.Initialize(*project.character,*project.character_motion) ||
        !motion.SampleLoop(project.character_motion->duration_seconds*.12F)) return false;
    if (signed_actor && (!signed_actor->character || signed_actor->character_position!=project.character_position ||
        std::ranges::count_if(signed_actor->character->primitives,
            [](const auto& p){return !p.camera_morphs.empty();})!=static_cast<std::ptrdiff_t>(affected)))
    {
        std::cerr << "Signed GLB and reference must opt in on the same face primitives.\n";
        return false;
    }
    const auto position=project.character_position;
    const auto& posed=motion.WorldPose()[head];
    const auto pivot=bx::add(bx::Vec3{position[0],position[1],position[2]},{posed[12],posed[13],posed[14]});
    const auto right=bx::normalize(bx::Vec3{posed[0],posed[1],posed[2]});
    const auto up=bx::normalize(bx::Vec3{posed[4],posed[5],posed[6]});
    const auto front=bx::mul(bx::normalize(bx::Vec3{posed[8],posed[9],posed[10]}),authored.faces_negative_z?-1.F:1.F);
    const auto aim=bx::sub(pivot,bx::mul(up,.016F));
    constexpr std::array angles{50.F,0.F,50.F};
    using Views=std::array<Image,angles.size()>;
    const auto draw=[&](const SkinnedCharacter& actor,bool outline,bool occluded) {
        Views result;
        SceneRenderer renderer;
        SceneViewportTarget target;
        if (!renderer.Initialize(project.geometry,false) || !renderer.SetCharacter(actor,position) ||
            !renderer.SetCharacterPose(motion.WorldPose())) return result;
        renderer.ApplyFidelity(*project.SelectedFidelity());
        renderer.SetOutlineEnabled(outline);
        for (std::size_t i=0;i<angles.size();++i)
        {
            constexpr auto radians=0.0174532925199433F;
            constexpr float range=.78F;
            const auto ray=bx::add(bx::mul(up,range*std::sin(15.F*radians)),
                bx::add(bx::mul(right,range*std::cos(15.F*radians)*std::sin(angles[i]*radians)),
                        bx::mul(front,range*std::cos(15.F*radians)*std::cos(angles[i]*radians))));
            const auto eye=bx::add(pivot,ray);
            if (occluded)
            {
                const auto middle=bx::add(pivot,bx::mul(ray,.48F));
                if (!renderer.SetDoorPose({{middle.x,middle.y,middle.z},0.F})) return Views{};
            }
            renderer.SetCamera({{eye.x,eye.y,eye.z},{aim.x,aim.y,aim.z},true});
            result[i]=Capture(renderer,target);
        }
        return result;
    };
    auto dual=authored, baked_dual=baked;
    for (std::size_t i=0;i<dual.primitives.size();++i)
    {
        auto& p=dual.primitives[i];
        if (p.camera_morphs.empty()) continue;
        constexpr std::array<float,3> second_shift{0.F,.018F,0.F};
        const auto stream=static_cast<std::uint32_t>(dual.morph_delta_streams.size());
        dual.morph_delta_streams.emplace_back(dual.vertex_streams[p.vertex_stream].size(),second_shift);
        auto second=p.camera_morphs.front();
        second.target=static_cast<std::uint32_t>(p.morph_targets.size());
        p.morph_targets.push_back({"Overlapping diagnostic",0.F,stream,{},{}});
        p.camera_morphs.push_back(second);
        for (auto& vertex:baked_dual.vertex_streams[baked_dual.primitives[i].vertex_stream])
            vertex.position[1]+=second_shift[1];
    }
    for (bool outline : {false,true})
    {
        const auto base=draw(*project.character,outline,false), candidate=draw(authored,outline,false),
            reference=draw(baked,outline,false), covered_base=draw(*project.character,outline,true),
            covered_candidate=draw(authored,outline,true);
        if (base[0].empty() || candidate[0].empty() || reference[0].empty() ||
            covered_base[0].empty() || covered_candidate[0].empty()) return false;
        std::size_t changed=0;
        for (std::size_t i=0;i<base[0].size();++i) changed+=base[0][i]!=candidate[0][i];
        const bool match=candidate[0]==reference[0], hidden=covered_base==covered_candidate;
        const bool imported_match=!signed_actor || draw(*signed_actor->character,outline,false)==candidate;
        std::cout << "Camera morph at authored angle (" << (outline?"outline on":"outline off") << "): "
            << changed << " changed pixels, baked equivalent=" << match << ", door blocks=" << hidden;
        if (signed_actor) std::cout << ", verified GLB+look equivalent=" << imported_match;
        std::cout << '\n';
        if (changed<15 || !match || !imported_match || candidate[1]!=base[1] || candidate[2]!=candidate[0] ||
            !hidden || covered_base[0]==base[0]) return false;
        const auto pair=draw(dual,outline,false), pair_reference=draw(baked_dual,outline,false);
        const auto pair_covered=draw(dual,outline,true);
        if (pair[0].empty() || pair[0]!=pair_reference[0] || pair[0]==candidate[0] ||
            pair[0]!=pair[2] || pair[1]!=base[1] || pair_covered!=covered_base) return false;
        std::cout << "Two coactive terms: baked pixel equivalence, neutral replay, and occlusion passed.\n";
    }
    return true;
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
        if (n==1)
        {
            // Fixed view and fixed mesh pose: changing only the light basis
            // must change the avatar, while room and ink support stay local.
            const auto independent = separated.actor_key_light.value();
            actor.PlaceCharacter(p,0.76F);
            auto capture_space=[&](ActorKeySpace space,std::optional<std::array<float,3>> shadow_tint=std::nullopt) {
                auto styled=separated;
                styled.actor_key_light=independent;
                styled.actor_key_space=space;
                styled.actor_shadow_tint_linear=shadow_tint;
                actor.ApplyFidelity(styled);
                auto inked=Capture(actor,target);
                actor.SetOutlineEnabled(false);
                return std::pair{std::move(inked),Capture(actor,target)};
            };
            background.SetOutlineEnabled(false);
            const auto room_uninked=Capture(background,target);
            background.ApplyFidelity(room);
            const auto key_world=capture_space(ActorKeySpace::World);
            const auto verify_actor_support=[&](const auto& key,std::string_view label) {
                if (key_world.first.empty() || room_uninked.size()!=key_world.first.size() ||
                    key_world.second.size()!=room_uninked.size() || key.first.size()!=room_uninked.size() ||
                    key.second.size()!=room_uninked.size()) return false;
                std::size_t changed=0,outside=0;
                for (std::size_t i=0;i<room_uninked.size();++i)
                {
                    if (key.first[i]==key_world.first[i]) continue;
                    ++changed;
                    const auto x=int(i%width),y=int(i/width);
                    bool support=false;
                    for (int dy=-6;dy<=6 && !support;++dy)
                    for (int dx=-6;dx<=6;++dx)
                    {
                        if (x+dx<0 || x+dx>=width || y+dy<0 || y+dy>=height) continue;
                        const auto j=std::size_t(y+dy)*width+x+dx;
                        if (key_world.second[j]!=room_uninked[j] || key.second[j]!=room_uninked[j])
                        { support=true; break; }
                    }
                    outside+=!support;
                }
                std::cout << label << ": " << changed
                    << " changed actor/ink pixels, " << outside << " outside actor support.\n";
                return changed>=50 && outside==0;
            };
            for (auto space : {ActorKeySpace::Camera,ActorKeySpace::Actor})
                if (!verify_actor_support(capture_space(space),ActorKeySpaceName(space))) return false;
            if (!verify_actor_support(capture_space(ActorKeySpace::World,std::array{.48F,1.0F,1.72F}),
                    "character-only shadow tint")) return false;
            if (separated.actor_moods.size()!=4) return false;
            std::vector<Image> mood_frames;
            for (const auto& mood : separated.actor_moods)
            {
                actor.ApplyFidelity(separated);
                if (!actor.ApplyActorMood(separated,mood.id)) return false;
                auto inked=Capture(actor,target);
                actor.SetOutlineEnabled(false);
                if (!verify_actor_support(std::pair{inked,Capture(actor,target)},mood.id) ||
                    std::ranges::find(mood_frames,inked)!=mood_frames.end()) return false;
                mood_frames.push_back(std::move(inked));
            }
            actor.SetOutlineEnabled(separated.outlines);
            if (actor.ApplyActorMood(separated,"missing-mood") || Capture(actor,target)!=mood_frames.back() ||
                !actor.ApplyActorMood(separated,{}) || Capture(actor,target)!=key_world.first) return false;
            actor.PlaceCharacter(p,0.F);
            actor.ApplyFidelity(room);
            if (Capture(actor,target)!=a) return false;

            SceneRenderer isolated;
            if (!isolated.Initialize(SceneGeometry{},false,true) || !isolated.SetCharacter(*project.character,p) ||
                !isolated.SetCharacterPose(pose.WorldPose())) return false;
            isolated.SetCamera(camera);
            isolated.ApplyFidelity(room);
            const auto actor_before=Capture(isolated,target);
            auto scene_adjusted=room;
            scene_adjusted.scene_key_light_override=std::array{-room.key_light[0],-room.key_light[1],-room.key_light[2]};
            isolated.ApplyFidelity(scene_adjusted);
            background.ApplyFidelity(scene_adjusted);
            const auto environment_adjusted=Capture(background,target);
            const auto actor_after=Capture(isolated,target);
            if (environment_adjusted.size()!=empty.size() || environment_adjusted.empty() ||
                actor_before.empty() || actor_after!=actor_before) return false;
            std::size_t affected=0;
            for (std::size_t i=0; i<empty.size(); ++i) affected+=empty[i]!=environment_adjusted[i];
            if (affected<200 || std::ranges::all_of(actor_before,[p=actor_before.front()](const auto& px) {return px==p;}))
                return false;
            std::cout << "Recipe scene override affected " << affected
                << " environment pixels, while legacy actor silhouette and surface remained pixel-identical.\n";
            background.ApplyFidelity(room);
            if (Capture(background,target)!=empty) return false;
        }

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

bool VerifyOutlineOrbit(const NativeProject& project)
{
    if (!project.character || !project.character_motion || !project.anime_ramp) return false;
    SceneRenderer actor,background;
    SceneViewportTarget target;
    NativeCharacterMotion sampler;
    const auto p=project.character_position;
    if (!actor.Initialize(project.geometry,false) || !background.Initialize(project.geometry,false) ||
        !actor.SetCharacter(*project.character,p) ||
        !sampler.Initialize(*project.character,*project.character_motion)) return false;
    for (auto* scene : {&actor,&background})
    {
        scene->SetAnimeProfile(&*project.anime_ramp);
        scene->SetAnimeEnabled(true);
        scene->TrimDoorPoses(0);
        if (!scene->SetRampLightDirection({0.42F,0.51F,0.75F})) return false;
    }
    constexpr unsigned steps=144; // 2.5 degrees between submitted poses.
    constexpr float full_turn=6.283185307179586F;
    std::size_t minimum=std::numeric_limits<std::size_t>::max(),maximum=0,previous=0;
    unsigned thin=0,interior_fail=0,exterior_fail=0,peak_at=0;
    double peak_jump=0.0;
    Image first_on,first_off;
    bool closure=false;
    for (unsigned i=0;i<=steps;++i)
    {
        const unsigned phase=i%steps;
        const float t=float(phase)/float(steps),angle=t*full_turn, s=std::sin(angle), c=std::cos(angle);
        const CameraPlacement view{{p[0]+2.8F*s,p[1]+1.25F+.12F*s,p[2]+2.8F*c},
            {p[0],p[1]+.88F,p[2]},true};
        actor.SetCamera(view);background.SetCamera(view);
        if (!sampler.SampleLoop(t*project.character_motion->duration_seconds) ||
            !actor.SetCharacterPose(sampler.WorldPose())) return false;
        const auto empty=Capture(background,target);
        actor.SetOutlineEnabled(false);
        const auto plain=Capture(actor,target);
        actor.SetOutlineEnabled(true);
        const auto ink=Capture(actor,target);
        if (ink.size()!=std::size_t(width)*height || ink.size()!=plain.size() || ink.size()!=empty.size())
            return false;
        if (i==0) {first_on=ink;first_off=plain;}
        if (i==steps) closure=first_on==ink && first_off==plain;
        std::size_t total=0,exterior=0,deep_interior=0;
        for (std::size_t n=0;n<ink.size();++n)
        {
            if (ink[n]==plain[n]) continue;
            ++total;
            if (plain[n]==empty[n]) {++exterior;continue;}
            const int x=int(n%width),y=int(n/width);
            if (x<3 || y<3 || x>=width-3 || y>=height-3) continue;
            bool interior=true;
            for (int dy=-3;dy<=3 && interior;++dy)
                for (int dx=-3;dx<=3;++dx)
                {
                    const auto k=std::size_t(y+dy)*width+x+dx;
                    if (plain[k]==empty[k]) {interior=false;break;}
                }
            deep_interior+=interior;
        }
        thin+=total<50;
        exterior_fail+=exterior*5<total*3;
        interior_fail+=deep_interior*10>total;
        minimum=std::min(minimum,total); maximum=std::max(maximum,total);
        if (i && std::max(total,previous)>0)
        {
            const double jump=double(std::max(total,previous)-std::min(total,previous))/std::max(total,previous);
            if (jump>peak_jump) {peak_jump=jump;peak_at=i;}
        }
        previous=total;
    }
    std::cout << "Outline orbit " << steps+1 << " samples: min/max=" << minimum << "/" << maximum
        << ", dropout=" << thin << ", low exterior=" << exterior_fail << ", interior excess=" << interior_fail
        << ", peak adjacent area change=" << peak_jump << " at " << peak_at << ", exact closure=" << closure << '\n';
    // This fixed Shino/Walk camera never deliberately hides the actor. A
    // single step that removes over a fifth of the visible ink is a large
    // discontinuity at this sampling rate; retain the earlier spatial gates.
    return closure && !thin && !exterior_fail && !interior_fail && peak_jump<=0.20;

}

bool MeasureOutlineSubpixel(const NativeProject& project,bool wider_sweep)
{
    if (!project.character || !project.character_motion || !project.anime_ramp) return false;
    const auto p=project.character_position;
    NativeCharacterMotion motion;
    if (!motion.Initialize(*project.character,*project.character_motion) ||
        !motion.SampleLoop(project.character_motion->duration_seconds*.25F)) return false;
    constexpr unsigned frames=61;
    struct Sweep { const char* name; float yaw, distance, pitch; };
    const std::array extra{Sweep{"three-quarter",.72F,.90F,.06F},Sweep{"profile",1.50F,1.10F,-.035F}};
    const std::array base{Sweep{"near-front",.165F,.73F,0.F}};
    const auto sweep_list=wider_sweep ? std::span<const Sweep>(extra) : std::span<const Sweep>(base);
    for (const auto& sweep : sweep_list)
    for (const auto [samples,scale] : {std::pair{1U,1U},std::pair{4U,1U},std::pair{1U,2U}})
    {
        SceneRenderer actor;
        SceneViewportTarget viewport;
        if (!actor.Initialize(project.geometry,false) || !actor.SetCharacter(*project.character,p) ||
            !actor.SetCharacterPose(motion.WorldPose())) return false;
        actor.SetAnimeProfile(&*project.anime_ramp);
        actor.SetAnimeEnabled(true);
        actor.SetViewportSamples(samples);
        ActorOutlineStyle ink;
        ink.shadow_pixels*=scale;
        ink.lit_pixels*=scale;
        actor.SetActorOutlinePreview(ink);
        const auto draw_width=static_cast<std::uint16_t>(width*scale);
        const auto draw_height=static_cast<std::uint16_t>(height*scale);
        if (!viewport.Resize(draw_width,draw_height,true,samples) || !viewport.HasStencil()) return false;
        actor.TrimDoorPoses(0);
        using Signal=std::vector<std::array<int,3>>;
        Signal older,previous;
        std::uint64_t jerk=0,energy=0,worst=0,impulses=0,impulse_energy=0,large_impulses=0;
        unsigned varied=0;
        const auto started=std::chrono::steady_clock::now();
        for (unsigned i=0;i<frames;++i)
        {
            // Continuous horizontal micro-pan at one measured animated pose,
            // not a moving silhouette jumping between unrelated viewpoints.
            const float a=sweep.yaw+(float(i)-30.F)*.0001F;
            const float z=project.character->faces_negative_z ? -1.F : 1.F;
            actor.SetCamera({{p[0]+std::sin(a)*sweep.distance,p[1]+1.48F+sweep.pitch,p[2]+std::cos(a)*sweep.distance*z},
                {p[0],p[1]+1.39F,p[2]},true});
            actor.SetOutlineEnabled(false);
            const auto off=Capture(actor,viewport,draw_width,draw_height);
            actor.SetOutlineEnabled(true);
            const auto on=Capture(actor,viewport,draw_width,draw_height);
            if (!viewport.HasStencil() || off.size()!=std::size_t(draw_width)*draw_height || on.size()!=off.size())
                return false;
            Signal signal(std::size_t(width)*height);
            std::uint64_t frame_jerk=0,frame_energy=0;
            for (std::size_t k=0;k<signal.size();++k)
            {
                for (unsigned c=0;c<3;++c)
                {
                    // Resolve the signed outline contribution to display resolution.
                    // Preserve quarter-pixel increments in the comparison.
                    int sum=0;
                    for (unsigned y=0;y<scale;++y)
                        for (unsigned x=0;x<scale;++x)
                        {
                            const auto raw=(k/width*scale+y)*draw_width+k%width*scale+x;
                            sum+=int(on[raw][c])-int(off[raw][c]);
                        }
                    signal[k][c]=sum*int(4/(scale*scale));
                    frame_energy+=std::abs(signal[k][c]);
                    if (i>1) frame_jerk+=std::abs(signal[k][c]-2*previous[k][c]+older[k][c]);
                }
                if (i>1 && signal[k]==older[k] && signal[k]!=previous[k])
                {
                    ++impulses;
                    unsigned amplitude=0;
                    for (unsigned c=0;c<3;++c) amplitude+=std::abs(signal[k][c]-previous[k][c]);
                    impulse_energy+=amplitude;
                    large_impulses+=amplitude>=4*16; // 16 aggregate display RGB code units.
                }
            }
            if (i && signal!=previous) ++varied;
            jerk+=frame_jerk;
            energy+=frame_energy;
            worst=std::max(worst,frame_jerk);
            older=std::move(previous);previous=std::move(signal);
        }
        if (!energy || !varied) return false;
        const auto seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count();
        std::cout << "Outline micro-pan " << sweep.name << ' ' << samples << "x MSAA, " << scale << "x raster: changed frames=" << varied
            << ", second-difference/RGB ink=" << double(jerk)/energy
            << ", peak frame RGB second difference=" << double(worst)/4
            << ", isolated pixel impulses=" << impulses << ", isolated impulse RGB sum=" << double(impulse_energy)/4
            << ", impulses >=16 RGB=" << large_impulses << ", mean RGB ink=" << double(energy)/(4*frames) << ", capture plus analysis elapsed seconds=" << seconds << '\n';
    }
    return true;
}
}

int main(int argc,char** argv)
{
    const bool sprint_ribbon=argc==3 && std::string_view(argv[2])=="--sprint-ribbon";
    const bool motion_smear=argc==3 && std::string_view(argv[2])=="--motion-smear";
    const bool spring_image=argc==3 && std::string_view(argv[2])=="--spring-exposure-image";
    const bool pose_exposure=spring_image || (argc==3 && std::string_view(argv[2])=="--pose-exposure-image");
    const bool outline_orbit=argc==3 && std::string_view(argv[2])=="--outline-orbit";
    const bool subpixel_wide=argc==3 && std::string_view(argv[2])=="--outline-subpixel-wide";
    const bool outline_subpixel=subpixel_wide || (argc==3 && std::string_view(argv[2])=="--outline-subpixel");
    const bool reviewed_face_field=argc==5 && std::string_view(argv[2])=="--reviewed-face-field";
    const bool face_atlas = argc == 4 && std::string_view(argv[2]) == "--face-atlas";
    const bool face_fill = argc == 3 && std::string_view(argv[2]) == "--face-fill";
    const bool face_painted = argc == 4 && std::string_view(argv[2]) == "--face-painted-shadow";
    const bool face_field_sweep = argc == 3 && std::string_view(argv[2]) == "--face-field-sweep";
    const bool face_key_isolation = argc == 3 && std::string_view(argv[2]) == "--face-key-isolation";
    const bool ramp_normal_guide=argc==5 && std::string_view(argv[2])=="--ramp-normal-guide";
    const bool eye_zone_sweep = argc == 6 && std::string_view(argv[2]) == "--face-eye-zone";
    const bool stereo_gallery=argc==4 && std::string_view(argv[2])=="--stereo-inspection-gallery";
    const bool night_gallery=argc==4 && std::string_view(argv[2])=="--night-exposure-gallery";
    const bool hair_mips = argc == 3 && std::string_view(argv[2]) == "--hair-mips";
    const bool coverage = argc == 4 && std::string_view(argv[2]) == "--walk-coverage";
    const bool morph=(argc==3 || argc==4) && std::string_view(argv[2])=="--camera-morph-render";
    const bool light = argc == 4 && std::string_view(argv[2]) == "--actor-light";
    const bool pitch=argc==4 && std::string_view(argv[2])=="--camera-corrective-pitch";
    const bool correction=argc==4 && std::string_view(argv[2])=="--camera-corrective";
    const bool sweep=argc==5 && std::string_view(argv[2])=="--camera-corrective-sweep";
    if (argc != 2 && !sprint_ribbon && !motion_smear && !pose_exposure && !morph && !reviewed_face_field && !face_atlas && !face_fill && !face_painted && !face_field_sweep && !face_key_isolation && !ramp_normal_guide && !eye_zone_sweep && !night_gallery && !stereo_gallery && !hair_mips && !coverage && !light && !correction && !pitch && !sweep && !outline_orbit && !outline_subpixel) return 1;
    std::string error;
    auto project = LoadNativeProject(argv[1],error);
    if (!project) { std::cerr << error << '\n'; return 2; }
    const bool requires_variant=reviewed_face_field || ramp_normal_guide || face_atlas || face_painted || coverage || light || correction || pitch || sweep || (morph && argc==4);
    auto opted = requires_variant ? LoadNativeProject(argv[3],error) : std::nullopt;
    if (requires_variant && !opted) { std::cerr << error << '\n'; return 2; }
    const auto zone=eye_zone_sweep?LoadNativeProject(argv[3],error):std::nullopt;
    const auto full=eye_zone_sweep?LoadNativeProject(argv[4],error):std::nullopt;
    const auto zero=eye_zone_sweep?LoadNativeProject(argv[5],error):std::nullopt;
    if(eye_zone_sweep && (!zone || !full || !zero)) { std::cerr<<error<<'\n';return 2; }
    const auto guide_zero=ramp_normal_guide ? LoadNativeProject(argv[4],error) : std::nullopt;
    if(ramp_normal_guide&&!guide_zero){std::cerr<<error<<'\n';return 2;}
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = init.swapChain.height = 0;
    if (!bgfx::init(init)) return 3;
    const auto ok = bgfx::getRendererType() == init.type && (sprint_ribbon ? VerifySprintRibbonImage(*project) : motion_smear ? VerifyMotionSmearImage(*project) : pose_exposure ? VerifyPoseExposureImage(*project,spring_image) : morph ? (VerifyCameraMorphRendering(*project,opted ? &*opted : nullptr) &&
        (!opted || VerifyCameraMorphAuthoring(argv[3]))) : outline_subpixel ? MeasureOutlineSubpixel(*project,subpixel_wide) : outline_orbit ? VerifyOutlineOrbit(*project) : sweep ? VerifyCorrectiveSweep(*project,*opted,argv[4]) : pitch ? (VerifyCameraPitch(*project,*opted) && VerifyPitchAuthoring(argv[1])) : correction ? VerifyCameraCorrection(*project,*opted) : light ? VerifyActorLight(*project,*opted) : coverage ? VerifyWalkCoverage(*project,*opted) :
        reviewed_face_field ? VerifyReviewedFaceField(*project,*opted,argv[4]) : face_atlas ? VerifyFaceAtlas(*project,*opted) : face_painted ? VerifyPaintedFaceShadow(*project,*opted) : face_fill ? VerifyFaceFill(*project) : face_field_sweep ? VerifyFaceFieldSweep(*project) : face_key_isolation ? VerifyFaceKeyIsolation(*project) : ramp_normal_guide ? VerifyRampNormalGuide(*project,*opted,*guide_zero) : eye_zone_sweep ? VerifyFaceEyeZone(*project,*zone,*full,*zero) : night_gallery ? CaptureNightExposureGallery(*project,argv[3]) : stereo_gallery ? CaptureStereoInspection(*project,argv[3]) : hair_mips ? VerifyHairMips(*project) : Verify(*project));
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::shutdown();
    return ok ? 0 : 4;
}
