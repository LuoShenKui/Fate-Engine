#include "native_character_identity.h"
#include "character_iris_palette_rgb.h"
#include "native_stop_swing_clearance.h"
#include "native_surface_ink_png.h"
#include "native_heading_turn.h"
#include "native_impact_frame.h"
#include "actor_hitstop.h"
#include "character_pose_exposure.h"
#include "native_smear_attachment.h"
#include "native_sprint_ribbon_json.h"
#include "native_project.h"
#include "artist_material_region.h"
#include "native_authored_garment_proxy.h"
#include "native_garment_proxy.h"
#include "native_character_spring_pose.h"
#include "native_project_files.h"
#include "native_asset_inspection.h"
#include "locomotion_surface_probe.h"
#include "native_support_pivot_geometry.h"
#include "native_motion_json.h"
#include "native_eye_overlay_profile.h"
#include "native_generic_feature_tracks.h"
#include "native_scene_feature_motion.h"
#include <map>
#ifdef __linux__
#include <sys/stat.h>
#include <fcntl.h>
#include <cerrno>
#include <unistd.h>
#endif
#ifdef FATE_NATIVE_PROJECT_V2_AUDIT
#include "native_project_v2_audit.h"
#include "native_bounded_actor_draft.h"
#include "native_generic_rig_semantics.h"
#include "native_verified_generic_creator.h"
#include "native_verified_physical_scene.h"
#include "native_owned_physical_garment_contract.h"
#include "navigation_mesh.h"
#endif

#include <json.hpp>
#include <picosha2.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <numeric>
#include <ranges>
#include <set>
#include <stdexcept>
#include <limits>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

std::string ReadNativeSourceFile(const std::filesystem::path& file)
{
    std::ifstream stream(file, std::ios::binary);
    if (!stream)
    {
        throw std::runtime_error("cannot open " + file.string());
    }
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

namespace
{
using nlohmann::json;
using std::filesystem::path;

#ifdef FATE_NATIVE_PROJECT_V2_AUDIT
#include "native_project_v2_audit_detail.inc"
#endif

json ParseSource(const std::string& bytes, const path& file)
{
    try
    {
        return json::parse(bytes);
    }
    catch (const json::exception& ex)
    {
        throw std::runtime_error(file.string() + ": " + ex.what());
    }
}

// The new diagnostic's real byte reads are bounded, descriptor-pinned
// and O_NOFOLLOW. This is trusted quiescent local custody, not a sandbox
// against adversarial concurrent parent-directory renames.
bool IsSceneFeatureGate(NativeProjectFileAccess*);
std::string ReadOwnerLocalSceneFeatureBytes(const path& file,std::size_t cap)
{
#ifdef __linux__
    const auto fail=[](){throw std::runtime_error("Scene feature bounded owner-local file read failed or source changed");};
    const auto valid=[&](const struct stat& st){
        return S_ISREG(st.st_mode)&&st.st_uid==::geteuid()&&st.st_nlink==1&&
            !(st.st_mode&(S_IWGRP|S_IWOTH))&&st.st_size>0&&static_cast<std::uintmax_t>(st.st_size)<=cap;
    };
    const auto same=[](const struct stat& a,const struct stat& b){
        return a.st_dev==b.st_dev&&a.st_ino==b.st_ino&&a.st_mode==b.st_mode&&a.st_uid==b.st_uid&&a.st_nlink==b.st_nlink&&
            a.st_size==b.st_size&&a.st_mtim.tv_sec==b.st_mtim.tv_sec&&a.st_mtim.tv_nsec==b.st_mtim.tv_nsec&&
            a.st_ctim.tv_sec==b.st_ctim.tv_sec&&a.st_ctim.tv_nsec==b.st_ctim.tv_nsec;
    };
    struct stat before{},opened{},after{},path_after{};
    if(::lstat(file.c_str(),&before)!=0||!valid(before))fail();
    struct Fd{int n;~Fd(){if(n>=0)::close(n);}}fd{::open(file.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK)};
    if(fd.n<0||::fstat(fd.n,&opened)!=0||!valid(opened)||!same(before,opened))fail();
    std::string bytes;bytes.reserve(static_cast<std::size_t>(opened.st_size));
    std::array<char,8192> block{};
    for(;;){
        const auto got=::read(fd.n,block.data(),std::min(block.size(),cap-bytes.size()+1));
        if(got<0){if(errno==EINTR)continue;fail();}
        if(got==0)break;
        if(static_cast<std::size_t>(got)>cap-bytes.size())fail();
        bytes.append(block.data(),static_cast<std::size_t>(got));
    }
    if(::fstat(fd.n,&after)!=0||::lstat(file.c_str(),&path_after)!=0||!same(opened,after)||!same(opened,path_after)||
        bytes.size()!=static_cast<std::size_t>(opened.st_size))fail();
    return bytes;
#else
    (void)file;(void)cap;
    throw std::runtime_error("Scene feature source audit requires Linux owner-local custody");
#endif
}

std::string ReadSource(const path& file,NativeProjectFileAccess* gate)
{
    if (gate) gate->BeforeRead(file);
    std::string bytes;
    if(IsSceneFeatureGate(gate))bytes=ReadOwnerLocalSceneFeatureBytes(file,128U*1024U*1024U);
#ifdef FATE_NATIVE_PROJECT_V2_AUDIT
    else if(dynamic_cast<V2Closure*>(gate))bytes=V2ReadBounded(file,V2FileLimit);
#endif
    else bytes=ReadNativeSourceFile(file);
    if (gate) gate->AfterRead(file,bytes);
    return bytes;
}

json ReadJson(const path& file,NativeProjectFileAccess* gate)
{
    return ParseSource(ReadSource(file,gate),file);
}

path Resolve(const path& document, const std::string& reference)
{
    const auto relative = std::filesystem::u8path(reference);
    if (relative.empty() || relative.has_root_path())
    {
        throw std::runtime_error(document.string() + ": expected a relative path");
    }
    return (document.parent_path() / relative).lexically_normal();
}

std::array<float, 3> ParsePosition(const json& position)
{
    if (!position.is_array() || position.size() != 3)
    {
        throw std::runtime_error("expected three position coordinates in meters");
    }
    const auto result = position.get<std::array<float, 3>>();
    if (!std::ranges::all_of(result, [](float coordinate) { return std::isfinite(coordinate); }))
    {
        throw std::runtime_error("position coordinates must be finite");
    }
    return result;
}

NativeFaceKey ParseNativeFaceKey(const json& value)
{
    if (!value.is_object() || value.size()!=(value.contains("tint_linear")?3U:2U) || !value.contains("direction") || !value.contains("space"))
        throw std::runtime_error("Fidelity face_key must contain direction and space, with optional tint_linear.");
    const auto& vector=value.at("direction");
    if (!vector.is_array() || vector.size()!=3 || !std::ranges::all_of(vector,[](const auto& x){return x.is_number();}))
        throw std::runtime_error("Fidelity face_key direction requires three numeric components.");
    const auto direction=ParsePosition(vector);
    const auto length=std::hypot(direction[0],direction[1],direction[2]);
    if (!std::isfinite(length) || length<.001F)
        throw std::runtime_error("Fidelity face_key requires a finite nonzero direction.");
    NativeFaceKey key{direction,ParseActorKeySpace(value.at("space").get<std::string>())};
    if (value.contains("tint_linear"))
    {
        const auto& tint=value.at("tint_linear");
        if (!tint.is_array() || tint.size()!=3 || !std::ranges::all_of(tint,[](const auto& x){return x.is_number();}))
            throw std::runtime_error("Fidelity face_key tint_linear requires three numeric components.");
        const auto grade=ParsePosition(tint);
        if (!std::ranges::all_of(grade,[](float v){return v>=0.F && v<=2.F;}))
            throw std::runtime_error("Fidelity face_key tint_linear must be in [0,2].");
        key.tint_linear=grade;
    }
    return key;
}

NativeSceneShadowStyle ParseSceneShadowStyle(const json& spec)
{
    if (!spec.is_object() || (spec.size()!=3 && spec.size()!=4) || !spec.contains("strength") || !spec.contains("softness_texels") || !spec.contains("tint_linear") || !spec.at("strength").is_number() ||
        !spec.at("softness_texels").is_number() || !spec.at("tint_linear").is_array() ||
        spec.at("tint_linear").size()!=3 || !std::ranges::all_of(spec.at("tint_linear"),[](const auto& v){ return v.is_number(); }) ||
        (spec.size()==4 && (!spec.contains("actor_cast") || !spec.at("actor_cast").is_boolean())))
        throw std::runtime_error("Native scene_shadows requires strength, softness_texels and tint_linear.");
    const NativeSceneShadowStyle style{spec.at("strength").get<float>(),spec.at("softness_texels").get<float>(),
        ParsePosition(spec.at("tint_linear")),spec.value("actor_cast",false)};
    if (!style.Valid()) throw std::runtime_error("Invalid scene shadow strength, softness or linear tint.");
    return style;
}


std::string ReadVerified(const path& file, const json& claimed, std::size_t budget, const char* role, NativeProjectFileAccess* gate)
{
    const auto fail = [&](const char* reason) {
        return std::runtime_error(std::string(role) + " " + reason + ": " + file.string());
    };
    if (gate) gate->BeforeRead(file);
    if(IsSceneFeatureGate(gate)){
        auto bytes=ReadOwnerLocalSceneFeatureBytes(file,budget);
        if(claimed!=picosha2::hash256_hex_string(bytes.begin(),bytes.end()))throw fail("checksum mismatch");
        gate->AfterRead(file,bytes);
        return bytes;
    }
    std::ifstream stream(file,std::ios::binary);
    if (!stream) throw fail("could not be opened");
    std::array<char,8192> block{};
    std::string bytes;
    do
    {
        stream.read(block.data(),static_cast<std::streamsize>(block.size()));
        const auto got = static_cast<std::size_t>(stream.gcount());
        if (got > budget-bytes.size()) throw fail("over import budget");
        bytes.append(block.data(),got);
    } while (stream);
    if (stream.bad() || !stream.eof()) throw fail("read failed");
    if (claimed != picosha2::hash256_hex_string(bytes.begin(),bytes.end()))
        throw fail("checksum mismatch");
    if (gate) gate->AfterRead(file,bytes);
    return bytes;
}

#include "native_scene_feature_binding.inc"
bool IsSceneFeatureGate(NativeProjectFileAccess* gate){return dynamic_cast<SceneFeatureClosure*>(gate)!=nullptr;}

path ResolveStaticInstanceFile(const path& root,const path& document,const std::string& reference,NativeProjectFileAccess* gate=nullptr)
{
    const auto logical=Resolve(document,reference);
    if(auto* scoped=dynamic_cast<SceneFeatureClosure*>(gate))scoped->BeforeRead(logical);
    const auto resolved=std::filesystem::canonical(logical);
    const auto relative=resolved.lexically_relative(root);
    if (relative.empty() || *relative.begin()==".." || !std::filesystem::is_regular_file(resolved))
        throw std::runtime_error("Static instance asset must be a regular file inside the project.");
    return resolved;
}

void LoadStaticInstances(const json& entries,const path& project_path,NativeProject& result,
    NativeProjectFileAccess* gate)
{
    constexpr std::size_t max_instances=64;
    constexpr std::size_t vertex_components=3'000'000;
    constexpr std::size_t indices=3'000'000;
    std::size_t remaining_encoded=128U*1024U*1024U;
    // glTF toolchains commonly embed the same atlas in several distinct GLBs.
    // Intern identical encoded images per project so both the input accounting
    // and the renderer's identity-based upload cache see one shared resource.
    using Image = std::shared_ptr<const SceneGeometry::EmbeddedImage>;
    std::unordered_map<std::string,std::vector<Image>> scene_images;
    const auto intern_materials=[&](SceneGeometry& geometry) {
        std::unordered_map<Image,Image> local;
        for (auto& range : geometry.texture_ranges)
        {
            if (!range.image) throw std::runtime_error("Static scene texture is missing its embedded image.");
            if (const auto known=local.find(range.image); known!=local.end())
            {
                range.image=known->second;
                continue;
            }
            const auto& bytes=range.image->bytes;
            const auto digest=picosha2::hash256_hex_string(bytes.begin(),bytes.end());
            auto& bucket=scene_images[digest];
            const auto existing=std::ranges::find_if(bucket,[&](const Image& image) {
                return image->bytes==bytes;
            });
            if (existing==bucket.end())
            {
                if (bytes.size()>remaining_encoded)
                    throw std::runtime_error("Scene exceeds the embedded static texture input budget.");
                remaining_encoded-=bytes.size();
                bucket.push_back(range.image);
                local.emplace(range.image,range.image);
            }
            else
            {
                local.emplace(range.image,*existing);
                range.image=*existing;
            }
        }
    };
    if (!entries.is_array() || entries.size()>max_instances)
        throw std::runtime_error("Expected at most 64 Recipe static instances.");
    if (entries.empty()) return;
    if (result.empty_scene)
        throw std::runtime_error("Static instances require a bound base environment.");
    const auto root=std::filesystem::canonical(project_path.parent_path());
    const auto descriptor=root/project_path.filename();
    intern_materials(result.geometry);
    struct CachedStatic
    {
        std::string digest;
        SceneGeometry geometry;
        std::optional<StaticCollisionBox> local_bounds;
    };
    const auto bounds=[](const SceneGeometry& geometry) -> std::optional<StaticCollisionBox> {
        const auto vertex=static_cast<std::size_t>(geometry.triangles.front())*3;
        std::array<float,3> low{geometry.positions[vertex],geometry.positions[vertex+1],geometry.positions[vertex+2]};
        auto high=low;
        for (const int index : geometry.triangles)
            for (std::size_t axis=0;axis<3;++axis)
            {
                const auto component=geometry.positions[static_cast<std::size_t>(index)*3+axis];
                low[axis]=std::min(low[axis],component);
                high[axis]=std::max(high[axis],component);
            }
        StaticCollisionBox box;
        for (std::size_t axis=0;axis<3;++axis)
        {
            const double lo=low[axis],hi=high[axis];
            if (std::abs(lo)>12'048 || std::abs(hi)>12'048) return std::nullopt;
            box.center[axis]=static_cast<float>((lo+hi)*.5);
            // Enclose referenced corners even when the float center rounds.
            const auto half=std::max(static_cast<double>(box.center[axis])-lo,
                hi-static_cast<double>(box.center[axis]));
            box.half_extents[axis]=static_cast<float>(half);
            if (box.half_extents[axis]<half)
                box.half_extents[axis]=std::nextafter(box.half_extents[axis],std::numeric_limits<float>::infinity());
        }
        return box;
    };
    std::map<path,CachedStatic> assets;
    SceneGeometry collision;
    std::vector<std::size_t> collision_partitions;
    bool split_collision=false;
    for (const auto& entry : entries)
    {
        NativeStaticInstance instance{
            entry.at("id").get<std::string>(),entry.at("asset_manifest").get<std::string>(),
            entry.at("runtime_sha256").get<std::string>(),ParsePosition(entry.at("position_meters")),
            entry.value("yaw_degrees",0.F),entry.value("uniform_scale",1.F)};
        const auto collision_mode=entry.value("collision_mode",std::string{"mesh"});
        if (collision_mode!="mesh" && collision_mode!="visual_only" && collision_mode!="box")
            throw std::runtime_error("Static collision mode must be mesh, box or visual_only.");
        instance.mesh_collision=collision_mode!="visual_only";
        instance.presentation_background=entry.value("presentation_background",false);
        instance.collision_partition=entry.value("collision_partition",false);
        if (entry.contains("casts_scene_shadow") && !entry.at("casts_scene_shadow").is_boolean())
            throw std::runtime_error("Static casts_scene_shadow must be boolean.");
        instance.casts_scene_shadow=entry.value("casts_scene_shadow",true);
        if (instance.collision_partition && collision_mode!="mesh")
            throw std::runtime_error("An independent collision partition requires mesh collision.");
        if (instance.presentation_background && (instance.mesh_collision || result.geometry.background))
            throw std::runtime_error("A scene may have one visual-only presentation background.");
        if (collision_mode=="box")
        {
            const auto& box=entry.at("collision_box");
            instance.collision_box=StaticCollisionBox{ParsePosition(box.at("center_meters")),
                ParsePosition(box.at("half_extents_meters"))};
        }
        else if (entry.contains("collision_box"))
            throw std::runtime_error("A static collision box requires collision mode box.");
        if (!IsStaticTransformValid(instance.position,instance.yaw_degrees,instance.uniform_scale))
            throw std::runtime_error("Static transform must use finite coordinates, yaw -180..180 and uniform scale 0.01..100.");
        if (entry.contains("base_color_linear"))
        {
            auto linear=ParsePosition(entry.at("base_color_linear"));
            if (!IsStaticLinearColorValid(linear))
                throw std::runtime_error("Static base color requires finite RGB channels in 0..1.");
            instance.base_color_linear=linear;
        }
        if (instance.id.empty() || instance.id.size()>96 || std::ranges::any_of(instance.id,[](unsigned char c) {
            return c<=32 || c==127;
        }) || std::ranges::any_of(result.static_instances,[&](const auto& old) {return old.id==instance.id;}))
            throw std::runtime_error("Expected a unique, nonempty static instance ID.");
        const auto manifest_path=ResolveStaticInstanceFile(root,descriptor,instance.manifest,gate);
        auto asset=assets.find(manifest_path);
        if (asset==assets.end())
        {
            const auto manifest=ReadJson(manifest_path,gate);
            const auto& runtime=manifest.at("runtime");
            const auto& compatibility=manifest.at("compatibility");
            if (manifest.at("asset").at("type")!="SceneAsset" || runtime.at("format")!="glb" ||
                manifest.at("license").at("id").get<std::string>().empty() ||
                compatibility.at("engine")!=">=0.1.0" || compatibility.at("fate_asset_protocol")!=">=0.1 <0.2" ||
                !manifest.at("dependencies").is_array() || !manifest.at("dependencies").empty())
                throw std::runtime_error("Unsupported static instance Scene Asset metadata.");
            if (runtime.at("sha256")!=instance.runtime_sha256)
                throw std::runtime_error("Static instance manifest does not match the Recipe's asset revision.");
            const auto glb_path=ResolveStaticInstanceFile(root,manifest_path,runtime.at("entry").get<std::string>(),gate);
            const auto bytes=ReadVerified(glb_path,runtime.at("sha256"),64U*1024U*1024U,"Static instance GLB",gate);
            std::string error;
            auto geometry=LoadGlbGeometryBytes(bytes,error);
            if (!geometry) throw std::runtime_error("Invalid static instance GLB: " + error);
            intern_materials(*geometry);
            const auto local_bounds=bounds(*geometry);
            asset=assets.emplace(manifest_path,CachedStatic{instance.runtime_sha256,std::move(*geometry),local_bounds}).first;
        }
        if (asset->second.digest!=instance.runtime_sha256)
            throw std::runtime_error("Static instance manifest does not match the Recipe's asset revision.");
        const auto& geometry=asset->second.geometry;
        if ((!instance.mesh_collision || instance.collision_box || instance.collision_partition) && !split_collision)
        {
            split_collision=true;
            collision.positions=result.geometry.positions;
            collision.triangles=result.geometry.triangles;
        }
        if (instance.presentation_background && (
            std::ranges::any_of(geometry.color_ranges,[](const auto& r) {return r.blended;}) ||
            std::ranges::any_of(geometry.texture_ranges,[](const auto& r) {return r.paint.blended;})))
            throw std::runtime_error("Presentation background must use opaque materials.");
        const auto first_index=result.geometry.triangles.size();
        const auto first_component=result.geometry.positions.size();
        if (result.geometry.positions.size()>vertex_components || result.geometry.triangles.size()>indices ||
            geometry.positions.size()>vertex_components-result.geometry.positions.size() ||
            geometry.triangles.size()>indices-result.geometry.triangles.size() ||
            !AppendTransformedStaticGeometry(result.geometry,geometry,instance.position,
                instance.yaw_degrees,instance.uniform_scale))
            throw std::runtime_error("Static instances exceed the geometry budget or produce invalid coordinates.");
        if (instance.presentation_background)
            result.geometry.background=SceneGeometry::Background{first_index,result.geometry.triangles.size(),
                first_component,result.geometry.positions.size()};
        if (!instance.casts_scene_shadow)
            result.geometry.no_scene_shadow.push_back({first_index,result.geometry.triangles.size()});
        // A color override replaces opaque paint, not authored transparency.
        // Fill opaque gaps explicitly so the override never makes glass opaque.
        if (instance.base_color_linear)
        {
            std::vector<SceneGeometry::ColorRange> blend;
            for (const auto& paint : geometry.color_ranges) if (paint.blended) blend.push_back(paint);
            for (const auto& texture : geometry.texture_ranges) if (texture.paint.blended) blend.push_back(texture.paint);
            std::ranges::sort(blend,{},&SceneGeometry::ColorRange::first_index);
            auto last=first_index;
            for (const auto& range : blend)
            {
                if (last<first_index+range.first_index)
                    result.geometry.color_ranges.push_back({last,first_index+range.first_index,*instance.base_color_linear});
                last=first_index+range.end_index;
            }
            if (last<result.geometry.triangles.size())
                result.geometry.color_ranges.push_back({last,result.geometry.triangles.size(),*instance.base_color_linear});
        }
        const auto offset=[&](SceneGeometry::ColorRange& paint) {
            paint.first_index+=first_index;
            paint.end_index+=first_index;
        };
        for (auto paint : geometry.color_ranges)
            if (!instance.base_color_linear || paint.blended)
            {
                offset(paint);
                result.geometry.color_ranges.push_back(paint);
            }
        for (auto texture : geometry.texture_ranges)
            if (!instance.base_color_linear || texture.paint.blended)
            {
                offset(texture.paint);
                result.geometry.texture_ranges.push_back(std::move(texture));
            }
        if (instance.base_color_linear)
            std::ranges::sort(result.geometry.color_ranges,{},&SceneGeometry::ColorRange::first_index);
        const auto collision_start=collision.triangles.size();
        if (instance.collision_box)
        {
            const auto box=BuildStaticCollisionBoxGeometry(*instance.collision_box,instance.position,
                instance.yaw_degrees,instance.uniform_scale);
            if (!box || collision.positions.size()>vertex_components-box->positions.size() ||
                collision.triangles.size()>indices-box->triangles.size() ||
                !AppendTranslatedStaticGeometry(collision,*box,{0.F,0.F,0.F}))
                throw std::runtime_error("Invalid or out-of-budget static collision box.");
        }
        else if (split_collision && instance.mesh_collision &&
            (collision.positions.size()>vertex_components-geometry.positions.size() ||
             collision.triangles.size()>indices-geometry.triangles.size() ||
             !AppendTransformedStaticGeometry(collision,geometry,instance.position,
                instance.yaw_degrees,instance.uniform_scale)))
            throw std::runtime_error("Static instance could not be added to collision geometry.");
        if (instance.collision_partition)
        {
            // Adjacent independent assets may share a boundary.
            if (collision_partitions.empty() || collision_partitions.back()!=collision_start)
                collision_partitions.push_back(collision_start);
            collision_partitions.push_back(collision.triangles.size());
        }
        auto fit=asset->second.local_bounds;
        // Give planar render meshes a usable minimum collider thickness. Do
        // not shrink large assets to make a proxy pass the supported limits.
        if (fit)
        {
            for (auto& half : fit->half_extents)
                half=std::max(half,std::max(.025F,.011F/instance.uniform_scale));
            if (!BuildStaticCollisionBoxGeometry(*fit,instance.position,instance.yaw_degrees,instance.uniform_scale))
                fit.reset();
        }
        result.static_box_fits.push_back(fit);
        result.static_triangle_starts.push_back(first_index);
        result.static_instances.push_back(std::move(instance));
    }
    if (split_collision)
        result.geometry.collision=SceneGeometry::CollisionGeometry{
            std::move(collision.positions),std::move(collision.triangles),std::move(collision_partitions)};
}

void RequireVersionOne(const json& document, const char* label)
{
    if (document.at("version") != 1)
    {
        throw std::runtime_error(std::string(label) + ": unsupported version");
    }
}

// Strict newly opted-in audio Recipe binding only. Legacy unrelated
// duplicate fields retain the existing ParseSource semantics. Track raw
// object/array scopes so overwritten audio/slot/steps keys cannot disappear.
json ParseRecipeWithDoorAudioGuard(const std::string& bytes,const path& file)
{
    enum class Scope { Other,Root,Steps,Step,Slots,Audio };
    struct Frame { Scope scope=Scope::Other;std::set<std::string> keys;std::string key;bool duplicate=false,audio=false; };
    std::vector<Frame> stack;
    try
    {
        return json::parse(bytes,[&](int,json::parse_event_t event,json& value){
            using E=json::parse_event_t;
            if(event==E::object_start||event==E::array_start)
            {
                Scope scope=Scope::Other;
                if(stack.empty()&&event==E::object_start)scope=Scope::Root;
                else if(!stack.empty())
                {
                    const auto& parent=stack.back();
                    if(parent.scope==Scope::Root&&parent.key=="steps"&&event==E::array_start)scope=Scope::Steps;
                    else if(parent.scope==Scope::Steps&&event==E::object_start)scope=Scope::Step;
                    else if(parent.scope==Scope::Step&&parent.key=="slot_bindings"&&event==E::object_start)scope=Scope::Slots;
                    else if(parent.scope==Scope::Slots&&parent.key=="audio.open_close"&&event==E::object_start)scope=Scope::Audio;
                }
                stack.push_back(Frame{scope});if(scope==Scope::Audio)stack.back().audio=true;
            }
            else if(event==E::key&&!stack.empty())
            {
                auto& frame=stack.back();frame.key=value.get<std::string>();
                const bool relevant=frame.scope==Scope::Audio||
                    (frame.scope==Scope::Root&&frame.key=="steps")||
                    (frame.scope==Scope::Step&&(frame.key=="brick"||frame.key=="instance_id"||frame.key=="slot_bindings"))||
                    (frame.scope==Scope::Slots&&frame.key=="audio.open_close");
                if(relevant&&!frame.keys.insert(frame.key).second)frame.duplicate=true;
                if(frame.scope==Scope::Slots&&frame.key=="audio.open_close")frame.audio=true;
            }
            else if((event==E::object_end||event==E::array_end)&&!stack.empty())
            {
                const auto frame=std::move(stack.back());stack.pop_back();
                if(frame.audio&&frame.duplicate)throw std::runtime_error("Duplicate Door audio Recipe binding key.");
                if(!stack.empty()&&frame.audio)stack.back().audio=true;
            }
            return true;
        });
    }
    catch(const json::exception& ex){throw std::runtime_error(file.string()+": "+ex.what());}
}
json ParseDoorAudioManifest(const std::string& bytes,const path& file)
{
    std::vector<std::set<std::string>> keys;
    try
    {
        return json::parse(bytes,[&](int,json::parse_event_t event,json& value){
            using E=json::parse_event_t;
            if(event==E::object_start)keys.emplace_back();
            else if(event==E::object_end)keys.pop_back();
            else if(event==E::key&&!keys.back().insert(value.get<std::string>()).second)
                throw std::runtime_error("Duplicate Door AudioAsset manifest key.");
            return true;
        });
    }
    catch(const json::exception& ex){throw std::runtime_error(file.string()+": "+ex.what());}
}
// Strict new audio slot only. Do not broaden legacy local Brick/asset rules.
path ResolveDoorAudioFile(const path& project_path,const path& document,const std::string& reference,NativeProjectFileAccess* gate)
{
    const auto rel=std::filesystem::u8path(reference);
    if(rel.empty()||rel.is_absolute()||rel.has_root_path()||reference.find('\\')!=std::string::npos||
        reference.find(':')!=std::string::npos||reference.find("//")!=std::string::npos||!std::ranges::all_of(rel,[](const auto& component){
            return component!="."&&component!=".."&&!component.empty();}))
        throw std::runtime_error("Door audio requires a portable Project-local relative path.");
    const auto root=std::filesystem::canonical(project_path.parent_path());
    const auto candidate=std::filesystem::absolute(document.parent_path()/rel).lexically_normal();
    const auto local=candidate.lexically_relative(root);
    if(local.empty()||*local.begin()=="..")
        throw std::runtime_error("Door audio dependency must be a regular Project-local file without symlinks.");
    if(auto* scoped=dynamic_cast<SceneFeatureClosure*>(gate))scoped->BeforeRead(candidate);
    if(!std::filesystem::is_regular_file(std::filesystem::symlink_status(candidate))||
        std::filesystem::canonical(candidate)!=candidate)
        throw std::runtime_error("Door audio dependency must be a regular Project-local file without symlinks.");
    return candidate;
}
NativeDoorAudioCue LoadDoorAudioSlot(const json& slot,const path& project_path,NativeProjectFileAccess* gate)
{
    if(!slot.is_object()||slot.size()!=3||!slot.at("version").is_number_integer()||slot.at("version")!=1||!slot.at("asset_manifest").is_string()||
        !slot.at("sha256").is_string())
        throw std::runtime_error("Door audio slot v1 requires asset_manifest and manifest sha256.");
    const auto manifest_path=ResolveDoorAudioFile(project_path,project_path,slot.at("asset_manifest").get<std::string>(),gate);
    const auto asset=ParseDoorAudioManifest(ReadVerified(manifest_path,slot.at("sha256"),1024U*1024U,"Door AudioAsset manifest",gate),manifest_path);
    const auto& id=asset.at("asset");const auto& run=asset.at("runtime");const auto& compat=asset.at("compatibility");
    if(id.at("type")!="AudioAsset"||!id.at("id").is_string()||id.at("id").get<std::string>().empty()||
        !asset.at("license").at("id").is_string()||asset.at("license").at("id").get<std::string>().empty()||
        asset.at("license").at("redistribution")!=true||
        run.at("format")!="wav"||!run.at("entry").is_string()||!run.at("sha256").is_string()||
        compat.at("engine")!=">=0.1.0"||compat.at("fate_asset_protocol")!=">=0.1 <0.2"||
        !asset.at("dependencies").is_array()||!asset.at("dependencies").empty())
        throw std::runtime_error("Unsupported Door AudioAsset manifest.");
    const auto wav=ResolveDoorAudioFile(project_path,manifest_path,run.at("entry").get<std::string>(),gate);
    auto cue=DecodeNativeDoorAudioWav(ReadVerified(wav,run.at("sha256"),NativeDoorAudioCue::max_bytes,"Door AudioAsset WAV",gate));
    if(!cue)throw std::runtime_error("Door audio v1 requires canonical mono PCM16 48 kHz WAV at most 2 seconds.");
    return std::move(*cue);
}

ProjectBrick LoadBrick(const json& step, const json& locked_packages, const path& lockfile_path,
    const path& project_path,NativeProjectFileAccess* gate)
{
    const auto selector = step.at("brick").get<std::string>();
    const json* selected = nullptr;
    path directory;
    for (const auto& entry : locked_packages)
    {
        const auto& source = entry.at("source");
        const auto uri = source.at("uri").get<std::string>();
        constexpr std::string_view file_scheme = "file://";
        if (source.at("type") != "dir" || !uri.starts_with(file_scheme))
        {
            if (entry.at("package") == selector)
            {
                throw std::runtime_error(selector + ": expected a local locked directory source");
            }
            continue;
        }
        const auto candidate = Resolve(lockfile_path, uri.substr(file_scheme.size()));
        if (entry.at("package") == selector || candidate.filename() == selector)
        {
            if (selected != nullptr)
            {
                throw std::runtime_error(selector + ": ambiguous locked Brick");
            }
            selected = &entry;
            directory = candidate;
        }
    }
    if (selected == nullptr)
    {
        throw std::runtime_error(selector + ": missing local directory entry in Brick lockfile");
    }
    const auto manifest_path = directory / "manifest.json";
    const auto brick_digest = selected->at("checksum").get<std::string>();
    if (!brick_digest.starts_with("sha256:"))
        throw std::runtime_error(manifest_path.string() + ": expected an SHA-256 Brick manifest checksum");
    const auto manifest = ParseSource(ReadVerified(manifest_path,brick_digest.substr(7),
        1024U*1024U,"Brick manifest",gate),manifest_path);
    const auto& compatibility = selected->at("compat");
    if (manifest.at("id") != selected->at("package") ||
        manifest.at("version") != selected->at("version") ||
        manifest.at("license") != selected->at("license") ||
        manifest.at("engine_compat") != compatibility.at("engine") ||
        manifest.at("contract_version") != compatibility.at("contract") ||
        compatibility.at("contract") != "0.1" || compatibility.at("engine") != ">=0.1.0")
    {
        throw std::runtime_error(manifest_path.string() + ": Brick identity or compatibility mismatch");
    }
    if (!manifest.at("dependencies").empty() ||
        (manifest.contains("asset_dependencies") && !manifest.at("asset_dependencies").empty()))
    {
        throw std::runtime_error(manifest_path.string() + ": transitive Brick dependencies are not supported by this loader");
    }

    ProjectBrick brick{manifest.at("id").get<std::string>(), manifest.at("version").get<std::string>(), std::nullopt};
    const auto& params = step.at("params");
    if(brick.id!="fate.door.basic"&&step.contains("slot_bindings")&&step.at("slot_bindings").is_object()&&
        step.at("slot_bindings").contains("audio.open_close"))
        throw std::runtime_error("Door audio slot requires the locked Door Brick.");
    if (!params.is_object())
    {
        throw std::runtime_error(selector + ": Recipe params must be an object");
    }
    if (brick.id == "fate.door.basic")
    {
        if(step.contains("instance_id"))
        {
            const auto id=step.at("instance_id").get<std::string>();
            if(id.empty()||id.size()>64||!std::ranges::all_of(id,[](unsigned char ch){
                return (ch>='a'&&ch<='z')||(ch>='0'&&ch<='9')||ch=='_'||ch=='-';
            }))throw std::runtime_error(selector+": invalid Door instance_id");
            brick.door_instance_id=id;
        }
        if (!std::ranges::all_of(params.items(), [](const auto& item) { return item.key() == "locked"; }))
        {
            throw std::runtime_error(selector + ": only the locked parameter is supported");
        }
        const auto& fallback = manifest.at("params").at("locked").at("default");
        brick.locked = params.value("locked", fallback.get<bool>());
        if(step.contains("slot_bindings")&&step.at("slot_bindings").is_object()&&step.at("slot_bindings").contains("audio.open_close"))
        {
            const auto& bindings=step.at("slot_bindings");
            if(brick.door_instance_id.empty()||!bindings.is_object()||bindings.size()!=1||!bindings.contains("audio.open_close"))
                throw std::runtime_error("Door audio requires stable instance_id and only the audio.open_close slot.");
            const auto& slots=manifest.at("slots");
            if(!slots.is_array()||std::ranges::count_if(slots,[](const auto& x){
                return x.value("slot_id",std::string{})=="audio.open_close"&&x.value("slot_type",std::string{})=="audio"&&
                    x.value("fallback",std::string{})=="builtin:door.sfx.default";})!=1)
                throw std::runtime_error("Locked Brick does not declare the supported Door audio slot.");
            brick.door_audio=LoadDoorAudioSlot(bindings.at("audio.open_close"),project_path,gate);
        }
        if (step.contains("position_meters"))
        {
            brick.position = ParsePosition(step.at("position_meters"));
        }
    }
    else if (brick.id=="fate.trigger_zone.basic")
    {
        // Signed manifest already declares enabled/occupied/has_bounds and
        // volume.bounds. Native Recipe supplies a concrete AABB and identity.
        if(!step.is_object()||step.size()!=5||!step.contains("instance_id")||
            !step.contains("position_meters")||!step.contains("half_extents_meters")||
            !step.at("instance_id").is_string()||
            !std::ranges::all_of(params.items(),[](const auto& item){return item.key()=="enabled"&&item.value().is_boolean();}))
            throw std::runtime_error(selector+": trigger requires instance_id, position_meters, half_extents_meters and optional enabled");
        const auto id=step.at("instance_id").get<std::string>();
        if(id.empty()||id.size()>64||!std::ranges::all_of(id,[](unsigned char ch){
            return (ch>='a'&&ch<='z')||(ch>='0'&&ch<='9')||ch=='_'||ch=='-';
        }))throw std::runtime_error(selector+": invalid trigger instance_id");
        brick.position=ParsePosition(step.at("position_meters"));
        const auto half=ParsePosition(step.at("half_extents_meters"));
        if(!std::ranges::all_of(brick.position,[](float x){return std::abs(x)<=100000.F;})||
            !std::ranges::all_of(half,[](float x){return x>=.05F&&x<=1000.F;}))
            throw std::runtime_error(selector+": trigger bounds outside supported meters");
        const auto& declared=manifest.at("params");
        const auto& enabled=declared.at("enabled").at("default");
        if(!enabled.is_boolean()||declared.at("occupied").at("default")!=false||
            declared.at("has_bounds").at("default")!=true)
            throw std::runtime_error(selector+": unsupported signed trigger defaults");
        brick.trigger_zone=NativeTriggerZone{id,half,params.value("enabled",enabled.get<bool>())};
    }
    else if (!params.empty())
    {
        throw std::runtime_error(selector + ": runtime parameters are not supported for this Brick");
    }
    return brick;
}
CharacterMotionClip ReadNativeMotion(const std::filesystem::path& project_path, const nlohmann::json& binding,
    const SkinnedCharacter& character,NativeProjectFileAccess* gate,bool precision_audit=false)
{
    const auto motion_path = Resolve(project_path, binding.at("path").get<std::string>());
    const auto motion = ParseSource(ReadVerified(motion_path,binding.at("sha256"),64U*1024U*1024U,
        "Character motion",gate),motion_path);
#ifdef FATE_NATIVE_PROJECT_V2_AUDIT
    if(precision_audit)V2PrecisionClip(motion);
#endif
    return DecodeNativeMotionV1(motion,character);
}

}

const NativeFidelityProfile* NativeProject::SelectedFidelity() const
{
    return active_fidelity && *active_fidelity < fidelity_profiles.size() ?
        &fidelity_profiles[*active_fidelity] : nullptr;
}

// Parse exactly one signed authored actor binding. Scene/environment and
// Brick state remain owned by the calling project. This extraction does not
// admit a second actor, change the schema, or adjust any validation rules.
static bool LoadCharacterBinding(const json& placement,const path& project_path,
    NativeActorBinding& result,bool has_player_spawn,std::string& error,NativeProjectFileAccess* gate, bool routed_surface_support=false,const json* reviewed_manifest_sha=nullptr,bool precision_audit=false)
{
            const auto manifest_path = Resolve(project_path, placement.at("asset_manifest").get<std::string>());
            const auto manifest = reviewed_manifest_sha ? ParseSource(
                ReadVerified(manifest_path,*reviewed_manifest_sha,1024U*1024U,"V2 Character manifest",gate),manifest_path)
                : ReadJson(manifest_path,gate);
            const auto& compatibility = manifest.at("compatibility");
            const auto& runtime = manifest.at("runtime");
            if (runtime.at("format") != "glb" || manifest.at("license").at("id").get<std::string>().empty() ||
                compatibility.at("engine") != ">=0.1.0" || compatibility.at("fate_asset_protocol") != ">=0.1 <0.2" ||
                !manifest.at("dependencies").empty())
                throw std::runtime_error("Unsupported native character metadata or compatibility.");
            const auto source_path = Resolve(manifest_path, runtime.at("entry").get<std::string>());
            const auto source = ReadVerified(source_path,runtime.at("sha256"),128U*1024U*1024U,"Character GLB",gate);
            auto character = LoadSkinnedCharacterBytes(source,error);
            if (!character) return false;
            result.character_runtime_sha256 = runtime.at("sha256").get<std::string>();
            // Optional authoring contract for a topology-guarded camera morph
            // asset. Legacy manifests remain compatible. This is a binding
            // limit, not a claim that unreviewed expressions/animations pass.
            const json* camera_guard_limits=nullptr;
            if (manifest.contains("camera_morph_guard"))
            {
                const auto& guard=manifest.at("camera_morph_guard");
                if (!guard.is_object() || guard.size()!=3 ||
                    !guard.contains("version") || !guard.at("version").is_number_integer() ||
                    guard.at("version")!=1 || !guard.contains("asset_sha256") ||
                    guard.at("asset_sha256")!=result.character_runtime_sha256 || !guard.contains("slots"))
                    throw std::runtime_error("Invalid camera morph guard asset identity or version.");
                const auto& limits=guard.at("slots");
                if (!limits.is_object() || limits.empty() || limits.size()>character->materials.size())
                    throw std::runtime_error("Invalid camera morph guard material slots.");
                for (auto slot=limits.begin();slot!=limits.end();++slot)
                {
                    if (std::ranges::find(character->materials,slot.key(),&CharacterMaterial::name)==character->materials.end() ||
                        !slot.value().is_object() || slot.value().empty() || slot.value().size()>MaxCameraMorphsPerMaterial)
                        throw std::runtime_error("Unknown or invalid camera morph guard material slot: "+slot.key());
                    for (auto limit=slot.value().begin();limit!=slot.value().end();++limit)
                    {
                        if (limit.key().empty() || limit.key().size()>1024 || !limit.value().is_number())
                            throw std::runtime_error("Invalid camera morph guard target or peak.");
                        const float peak=limit.value().get<float>();
                        if (!std::isfinite(peak) || !(peak>0.F && peak<=1.F))
                            throw std::runtime_error("Camera morph guard peak must be in (0,1].");
                    }
                }
                camera_guard_limits=&limits;
            }
            if (placement.contains("material_profile"))
            {
                const auto& link = placement.at("material_profile");
                const auto profile_path = Resolve(project_path,link.at("path").get<std::string>());
                const auto profile_bytes=ReadVerified(profile_path,link.at("sha256"),8U*1024U*1024U,"Character material profile",gate);
#ifdef FATE_NATIVE_PROJECT_V2_AUDIT
                if(precision_audit)V2PrecisionMaterial(ParseSource(profile_bytes,profile_path));
#endif
                const auto profile = fate::npr::ParseCharacterMaterialProfile(profile_bytes,result.character_runtime_sha256);
                result.character_material_sha256 = link.at("sha256").get<std::string>();
                const auto& slots = profile.at("materials");
                if (!slots.is_object() || slots.size() != character->materials.size())
                    throw std::runtime_error("Character material profile must explicitly cover the imported slots.");
                bool has_bangs_layer=false, has_reveal_layer=false;
                std::vector<std::string> seen;
                for (auto& material : character->materials)
                {
                    if (material.name.empty() || std::ranges::find(seen,material.name) != seen.end())
                        throw std::runtime_error("Character material slot names are missing or ambiguous.");
                    seen.push_back(material.name);
                    const auto& authored = slots.at(material.name);
                    material.semantic = authored.at("semantic").get<std::string>();
                    material.region = authored.value("region",std::string{});
                    if(material.region.starts_with("Artist.")&&!ValidArtistMaterialRegion(material.region))
                        throw std::runtime_error("Invalid explicit artist material region on slot "+material.name);
                    if (authored.contains("base_color_rgb"))
                    {
                        const auto& value=authored.at("base_color_rgb");
                        if (!value.is_array() || value.size()!=3 ||
                            !std::ranges::all_of(value,[](const json& v){return v.is_number();}))
                            throw std::runtime_error("Character base color requires three numeric linear RGB channels: "+material.name);
                        const auto rgb=value.get<std::array<float,3>>();
                        if (!std::ranges::all_of(rgb,[](float v){return std::isfinite(v) && v>=0.F && v<=1.F;}))
                            throw std::runtime_error("Character base color channels must be finite and in [0,1]: "+material.name);
                        material.authored_base_rgb=rgb;
                        std::ranges::copy(rgb,material.base_color.begin());
                    }
                    material.eye_catchlight = authored.value("eye_catchlight",0.0F);
                    material.outline_width_scale = authored.value("outline_width_scale",1.0F);
                    material.use_outline_vertex_alpha = authored.value("use_outline_vertex_alpha",false);
                    if (authored.contains("vertex_shadow_bias_strength"))
                    {
                        const auto& v=authored.at("vertex_shadow_bias_strength");
                        if (!v.is_number()) throw std::runtime_error("Vertex shadow bias strength must be numeric.");
                        material.vertex_shadow_bias_strength=v.get<float>();
                        if (!(material.vertex_shadow_bias_strength>=0.F && material.vertex_shadow_bias_strength<=.5F))
                            throw std::runtime_error("Vertex shadow bias strength outside [0,.5].");
                        if (material.vertex_shadow_bias_strength>0.F)
                        {
                            const auto slot=static_cast<std::uint32_t>(&material-character->materials.data());
                            bool assigned=false;
                            for (const auto& primitive:character->primitives)
                            {
                                if (primitive.material!=slot) continue;
                                assigned=true;
                                if (!primitive.has_shadow_bias)
                                    throw std::runtime_error("Enabled vertex shadow bias requires explicit stream on every primitive: "+material.name);
                            }
                            // Protect special facial/eye lines and independent SDF arbitration.
                            if (!assigned || material.semantic=="Eye" || material.region=="Face" ||
                                authored.contains("face_field") || authored.contains("face_layer") ||
                                material.alpha==CharacterMaterial::Alpha::Blend)
                                throw std::runtime_error("Vertex shadow bias requires an ordinary opaque/masked surface: "+material.name);
                        }
                    }
                    if (authored.contains("ramp_normal_guide"))
                    {
                        const auto& input=authored.at("ramp_normal_guide");
                        if (!input.is_object() || input.size()!=(input.contains("node")?3U:2U) ||
                            !input.contains("direction") || !input.contains("strength") ||
                            !input.at("direction").is_array() || input.at("direction").size()!=3 ||
                            !std::ranges::all_of(input.at("direction"),[](const json& v){return v.is_number();}) ||
                            !input.at("strength").is_number())
                            throw std::runtime_error("Invalid ramp normal guide schema: "+material.name);
                        CharacterRampNormalGuide guide;
                        guide.direction=input.at("direction").get<std::array<float,3>>();
                        guide.strength=input.at("strength").get<float>();
                        if (!ValidRampNormalGuide(guide))
                            throw std::runtime_error("Ramp normal guide needs bounded nonzero direction and strength [0,1]: "+material.name);
                        if (input.contains("node"))
                        {
                            if (!input.at("node").is_string())
                                throw std::runtime_error("Ramp normal guide node must be a unique rig name: "+material.name);
                            const auto node=input.at("node").get<std::string>();
                            if (node.empty() || node.size()>1024 || std::ranges::count(character->node_names,node)!=1)
                                throw std::runtime_error("Ramp normal guide node must be a unique rig name: "+material.name);
                            guide.node=static_cast<std::uint32_t>(std::ranges::find(character->node_names,node)-character->node_names.begin());
                            constexpr std::array<float,16> identity{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
                            auto active=guide;active.strength=1.F;
                            if (ResolveRampNormalGuide(active,identity.data(),character->bind_world)[3]==0.F)
                                throw std::runtime_error("Ramp normal guide has degenerate bind direction: "+material.name);
                        }
                        const auto slot=static_cast<std::uint32_t>(&material-character->materials.data());
                        if (!std::ranges::any_of(character->primitives,[&](const auto& p){return p.material==slot;}) ||
                            !CanUseCharacterRampNormalGuide(material) || authored.contains("face_field") || authored.contains("face_layer"))
                            throw std::runtime_error("Ramp normal guide requires an ordinary opaque or masked material: "+material.name);
                        material.ramp_normal_guide=guide;
                    }
                    material.hair_cutout_mips = authored.value("hair_cutout_mips",false);
                    if (material.hair_cutout_mips && (material.semantic != "Hair" ||
                            material.alpha != CharacterMaterial::Alpha::Mask || !material.base_texture ||
                            !(material.alpha_cutoff > 0 && material.alpha_cutoff < material.base_color[3])))
                        throw std::runtime_error("Hair cutout mips require a textured masked Hair slot with a valid cutoff: " + material.name);
                    if (!std::isfinite(material.outline_width_scale) || material.outline_width_scale < 0.F ||
                        material.outline_width_scale > 2.F)
                        throw std::runtime_error("Invalid outline scale on character material slot " + material.name);
                    constexpr std::array<std::string_view, 5> allowed{"Generic","Eye","Skin","Hair","Cloth"};
                    if (std::ranges::find(allowed,material.semantic) == allowed.end() ||
                        material.region.size() > 32 || !std::isfinite(material.eye_catchlight) ||
                        material.eye_catchlight < 0 || material.eye_catchlight > 1 ||
                        (material.eye_catchlight > 0 && (material.semantic != "Eye" ||
                            material.alpha != CharacterMaterial::Alpha::Blend || !material.base_texture)))
                        throw std::runtime_error("Unsupported authored character detail on slot " + material.name);
                    if (authored.contains("face_layer"))
                    {
                        const auto& role=authored.at("face_layer");
                        const auto parsed=role=="bangs_occluder" ? FaceLayerRole::BangsOccluder :
                            role=="reveal_line" ? FaceLayerRole::RevealLine : FaceLayerRole::None;
                        if (parsed==FaceLayerRole::None || !CanUseCharacterFaceLayerRole(material,parsed))
                            throw std::runtime_error("Invalid face layering role on character material slot " + material.name);
                        material.face_layer=parsed;
                        has_bangs_layer|=parsed==FaceLayerRole::BangsOccluder;
                        has_reveal_layer|=parsed==FaceLayerRole::RevealLine;
                    }
                    if (authored.contains("eye_overlay_stack"))
                        material.eye_overlay_stack=fate::npr::ParseEyeOverlayStack(authored.at("eye_overlay_stack"));
                    if (authored.contains("internal_ink_distance"))
                    {
                        const auto& input=authored.at("internal_ink_distance");
                        constexpr std::array<std::string_view,7> fields{"png","sha256","resolution",
                            "max_distance_texels","half_width_texels","strength","tint_linear_rgb"};
                        if(!input.is_object()||input.size()!=fields.size()||
                            !std::ranges::all_of(fields,[&](auto k){return input.contains(k);}))
                            throw std::runtime_error("Invalid surface ink schema: "+material.name);
                        if((material.semantic!="Cloth"&&material.semantic!="Hair"&&material.semantic!="Skin")||
                            material.region=="Face"||material.alpha==CharacterMaterial::Alpha::Blend||
                            !material.base_texture||material.base_texcoord!=0U||
                            authored.contains("face_field")||authored.contains("face_layer"))
                            throw std::runtime_error("Surface ink requires ordinary textured opaque/masked UV0 surface: "+material.name);
                        const auto slot=static_cast<std::uint32_t>(&material-character->materials.data());
                        bool assigned=false;
                        for(const auto& primitive:character->primitives)
                        {
                            if(primitive.material!=slot) continue;
                            assigned=true;
                            const auto& vertices=character->vertex_streams.at(primitive.vertex_stream);
                            for(auto index:primitive.indices)
                            {
                                const auto& uv=vertices.at(index).uv0;
                                if(!uv||!std::ranges::all_of(*uv,[](float v){return std::isfinite(v)&&v>=0.F&&v<=1.F;}))
                                    throw std::runtime_error("Surface ink requires bounded signed UV0: "+material.name);
                            }
                        }
                        if(!assigned) throw std::runtime_error("Unassigned surface ink material: "+material.name);
                        CharacterSurfaceInk field{};
                        const auto number=[&](const char* key){
                            const auto& v=input.at(key);
                            if(!v.is_number()) throw std::runtime_error("Surface ink numerical parameters required.");
                            const float n=v.get<float>();
                            if(!std::isfinite(n)) throw std::runtime_error("Nonfinite surface ink parameter.");
                            return n;
                        };
                        if(!input.at("resolution").is_number_unsigned()&&!input.at("resolution").is_number_integer())
                            throw std::runtime_error("Surface ink resolution must be an integer.");
                        const auto resolution=number("resolution");
                        if(resolution<64.F||resolution>4096.F||std::floor(resolution)!=resolution)
                            throw std::runtime_error("Surface ink resolution outside [64,4096].");
                        field.resolution=static_cast<std::uint32_t>(resolution);
                        field.max_distance_texels=number("max_distance_texels");
                        field.half_width_texels=number("half_width_texels");
                        field.strength=number("strength");
                        const auto& tint=input.at("tint_linear_rgb");
                        if(!tint.is_array()||tint.size()!=3||
                            !std::ranges::all_of(tint,[](const auto& v){return v.is_number();}))
                            throw std::runtime_error("Surface ink tint requires three numeric linear RGB channels.");
                        field.tint_linear_rgb=tint.get<std::array<float,3>>();
                        if(field.max_distance_texels<8.F||field.max_distance_texels>64.F||
                            field.half_width_texels<.5F||field.half_width_texels>field.max_distance_texels*.25F||
                            field.strength<0.F||field.strength>1.F||
                            !std::ranges::all_of(field.tint_linear_rgb,[](float v){return std::isfinite(v)&&v>=0.F&&v<=1.F;}))
                            throw std::runtime_error("Surface ink parameters out of bounds.");
                        const auto png_path=Resolve(profile_path,input.at("png").get<std::string>());
                        const auto bytes=ReadVerified(png_path,input.at("sha256"),4U*1024U*1024U,"Surface ink image",gate);
                        if(!ValidSurfaceInkPng(bytes,field.resolution))
                            throw std::runtime_error("Surface ink must be a square linear 8-bit grayscale distance PNG at the declared resolution with valid chunks and no extra metadata.");
                        field.image=static_cast<std::uint32_t>(character->images.size());
                        character->images.push_back({png_path.filename().string(),"image/png",{bytes.begin(),bytes.end()}});
                        material.surface_ink=field;
                    }
                    if (authored.contains("hair_band"))
                    {
                        const auto& hair = authored.at("hair_band");
                        const auto name = hair.at("image").get<std::string>();
                        const auto& images = character->images;
                        const auto image = std::ranges::find(images, name, &CharacterImage::name);
                        auto& band = material.hair_band;
                        constexpr std::array<std::string_view,4> keys{"center","width","softness","strength"};
                        for (std::size_t channel=0;channel<keys.size();++channel)
                        {
                            const auto& value=hair.at(std::string(keys[channel]));
                            if (!value.is_number())
                                throw std::runtime_error("Hair band channels must be numeric: "+material.name);
                            band[channel]=value.get<float>();
                        }
                        if (material.semantic != "Hair" || name.empty() || image == images.end() ||
                            std::find_if(image+1,images.end(),[&](const auto& v) { return v.name == name; }) != images.end() ||
                            !std::ranges::all_of(band,[](float v){ return std::isfinite(v) && v >= 0 && v <= 1; }) ||
                            band[1] <= 0 || band[2] > band[1])
                            throw std::runtime_error("Invalid authored hair band on slot " + material.name);
                        material.hair_image = static_cast<std::uint32_t>(image - images.begin());
                        if (hair.contains("mask_mips"))
                        {
                            if (!hair.at("mask_mips").is_boolean())
                                throw std::runtime_error("Hair mask mips must be boolean.");
                            material.hair_mask_mips=hair.at("mask_mips").get<bool>();
                        }
                        if (hair.contains("view_response"))
                        {
                            const auto& response=hair.at("view_response");
                            if (!response.is_number()) throw std::runtime_error("Hair view response must be numeric.");
                            material.hair_view_response=response.get<float>();
                            if (!std::isfinite(material.hair_view_response) || material.hair_view_response<0.F ||
                                material.hair_view_response>1.F)
                                throw std::runtime_error("Hair view response must be in [0,1].");
                        }
                        if (hair.contains("highlight_tint"))
                        {
                            const auto& tint=hair.at("highlight_tint");
                            if (!tint.is_array() || tint.size()!=3)
                                throw std::runtime_error("Hair highlight tint requires three linear RGB components.");
                            for (std::size_t channel=0;channel<3;++channel)
                            {
                                if (!tint[channel].is_number()) throw std::runtime_error("Hair highlight tint must be numeric.");
                                const float value=tint[channel].get<float>();
                                if (!std::isfinite(value) || value<0.F || value>1.F)
                                    throw std::runtime_error("Hair highlight tint must be in [0,1].");
                                material.hair_highlight_tint[channel]=value;
                            }
                        }
                    }
                    if (authored.contains("face_field"))
                    {
                        const auto& input = authored.at("face_field");
                        const auto& names = character->node_names;
                        const auto head_name = input.at("head").get<std::string>();
                        const auto head = std::ranges::find(names,head_name);
                        CharacterFaceField field{};
                        field.shadow_fill_luma = input.value("shadow_fill_luma",0.F);
                        if (!std::isfinite(field.shadow_fill_luma) || field.shadow_fill_luma < 0.F ||
                            field.shadow_fill_luma > 0.85F)
                            throw std::runtime_error("Invalid face shadow fill luminance.");
                        if (input.contains("painted_shadow"))
                        {
                            const auto& paint=input.at("painted_shadow");
                            if(!paint.is_object()||paint.size()!=2||!paint.contains("strength")||
                                !paint.at("strength").is_number()||!paint.contains("tint_linear"))
                                throw std::runtime_error("Invalid painted face shadow schema.");
                            const auto& tint=paint.at("tint_linear");
                            if(!tint.is_array()||tint.size()!=3||
                                !std::ranges::all_of(tint,[](const auto& v){return v.is_number();}))
                                throw std::runtime_error("Painted face shadow tint requires three numeric linear channels.");
                            CharacterFacePaintedShadow value{paint.at("strength").get<float>(),tint.get<std::array<float,3>>()};
                            if(!std::isfinite(value.strength)||value.strength<0.F||value.strength>1.F||
                                !std::ranges::all_of(value.tint_linear,[](float v){return std::isfinite(v)&&v>=0.F&&v<=1.F;}))
                                throw std::runtime_error("Painted face shadow parameters must be finite and in [0,1].");
                            field.painted_shadow=value;
                        }
                        field.parameters = {input.at("softness").get<float>(),input.at("seam").get<float>(),
                            input.at("shadow").get<float>(),input.at("light").get<float>()};
                        if (material.semantic != "Skin" || material.region != "Face" || head_name.empty() ||
                            head == names.end() || std::find(head+1,names.end(),head_name) != names.end() ||
                            !std::ranges::all_of(field.parameters,[](float v){return std::isfinite(v)&&v>=0&&v<=1;}) ||
                            field.parameters[1] <= 0 || field.parameters[2] >= field.parameters[3])
                            throw std::runtime_error("Invalid authored character face field.");
                        if (input.contains("uv_rect"))
                        {
                            const auto& rect = input.at("uv_rect");
                            if (!rect.is_array() || rect.size()!=4 ||
                                !std::ranges::all_of(rect,[](const auto& entry){return entry.is_number();}))
                                throw std::runtime_error("Invalid face field UV rectangle.");
                            const auto bounds = rect.get<std::array<float,4>>();
                            constexpr float min_extent = 1.F/4096.F;
                            if (!std::ranges::all_of(bounds,[](float v){return std::isfinite(v) && v>=0.F && v<=1.F;}) ||
                                bounds[2]-bounds[0]<min_extent || bounds[3]-bounds[1]<min_extent)
                                throw std::runtime_error("Invalid face field UV rectangle.");
                            field.uv_rect = bounds;
                        }
                        field.head = static_cast<std::uint32_t>(head - names.begin());
                        const auto png_path = Resolve(profile_path,input.at("png").get<std::string>());
                        const auto bytes = ReadVerified(png_path,input.at("sha256"),1024U*1024U,"Face field image",gate);
                        constexpr std::array<unsigned char,8> signature{137,80,78,71,13,10,26,10};
                        if (bytes.size() < signature.size() || !std::equal(signature.begin(),signature.end(),bytes.begin(),
                            [](unsigned char a, char b){return a==static_cast<unsigned char>(b);}))
                            throw std::runtime_error("Face field must be a linear PNG.");
                        field.image = static_cast<std::uint32_t>(character->images.size());
                        character->images.push_back({png_path.filename().string(),"image/png",{bytes.begin(),bytes.end()}});
                        material.face_field = field;
                    }
                    const bool legacy_morph = authored.contains("camera_morph");
                    const bool multiple_morphs = authored.contains("camera_morphs");
                    if (legacy_morph && multiple_morphs)
                        throw std::runtime_error("Use one camera morph schema, not both, on slot " + material.name);
                    const auto morphs = legacy_morph ? nlohmann::json::array({authored.at("camera_morph")}) :
                        multiple_morphs ? authored.at("camera_morphs") : nlohmann::json::array();
                    if (multiple_morphs && (!morphs.is_array() || morphs.empty() || morphs.size()>MaxCameraMorphsPerMaterial))
                        throw std::runtime_error("Expected one to four camera morph bindings on slot " + material.name);
                    for (const auto& morph : morphs)
                    {
                        if (!morph.is_object() || morph.size()<7 || morph.size()>9)
                            throw std::runtime_error("Expected seven camera morph fields and optional angular core on slot " + material.name);
                        constexpr std::array<std::string_view,9> allowed_morph_fields{
                            "target","head","yaw_degrees","pitch_degrees","yaw_radius_degrees",
                            "pitch_radius_degrees","peak_weight","yaw_core_degrees","pitch_core_degrees"};
                        for (auto it=morph.begin();it!=morph.end();++it)
                            if (std::ranges::find(allowed_morph_fields,it.key())==allowed_morph_fields.end())
                                throw std::runtime_error("Unknown camera morph field on slot " + material.name);
                        const auto name = morph.at("target").get<std::string>();
                        // Reserved Fate-authored expression targets have an
                        // explicit expression owner. Do not also drive their
                        // weights from a camera-dependent corrective.
                        if (name.starts_with("FATE_EXP_"))
                            throw std::runtime_error("Camera morph cannot target a reserved Fate expression on slot " + material.name);
                        const auto head_name = morph.at("head").get<std::string>();
                        const auto& names = character->node_names;
                        const auto head = std::ranges::find(names,head_name);
                        CharacterCameraMorph binding{};
                        const auto number = [&](const char* field) {
                            const auto& entry = morph.at(field);
                            if (!entry.is_number()) throw std::runtime_error("Camera morph parameters must be numeric.");
                            return entry.get<float>();
                        };
                        binding.yaw_degrees = number("yaw_degrees");
                        binding.pitch_degrees = number("pitch_degrees");
                        binding.yaw_radius_degrees = number("yaw_radius_degrees");
                        binding.pitch_radius_degrees = number("pitch_radius_degrees");
                        binding.peak_weight = number("peak_weight");
                        if (camera_guard_limits)
                        {
                            if (!camera_guard_limits->contains(material.name) ||
                                !camera_guard_limits->at(material.name).contains(name) ||
                                !std::isfinite(binding.peak_weight) ||
                                binding.peak_weight>camera_guard_limits->at(material.name).at(name).get<float>())
                                throw std::runtime_error("Camera morph target or peak exceeds topology guard limits on slot "+material.name+
                                    ". Re-run the authored topology guard before increasing the permitted weight.");
                        }
                        if (morph.contains("yaw_core_degrees")) binding.yaw_core_degrees=number("yaw_core_degrees");
                        if (morph.contains("pitch_core_degrees")) binding.pitch_core_degrees=number("pitch_core_degrees");
                        if (name.empty() || name.size()>1024 || head_name.empty() || head == names.end() ||
                            std::ranges::find(std::ranges::subrange(head+1,names.end()),head_name)!=names.end() ||
                            !std::isfinite(binding.yaw_degrees) ||
                            std::abs(binding.yaw_degrees)>180.F ||
                            !std::isfinite(binding.pitch_degrees) ||
                            std::abs(binding.pitch_degrees)>90.F ||
                            !(binding.yaw_radius_degrees>=1.F && binding.yaw_radius_degrees<=90.F) ||
                            !(binding.pitch_radius_degrees>=1.F && binding.pitch_radius_degrees<=90.F) ||
                            !(binding.peak_weight>0.F && binding.peak_weight<=1.F) ||
                            !(binding.yaw_core_degrees>=0.F && binding.yaw_core_degrees<=binding.yaw_radius_degrees-1.F) ||
                            !(binding.pitch_core_degrees>=0.F && binding.pitch_core_degrees<=binding.pitch_radius_degrees-1.F))
                            throw std::runtime_error("Invalid camera morph center, extent, core, weight or head on slot " + material.name);
                        binding.head = static_cast<std::uint32_t>(head-names.begin());
                        const auto slot = static_cast<std::uint32_t>(&material-character->materials.data());
                        bool assigned = false;
                        for (auto& primitive : character->primitives)
                        {
                            if (primitive.material != slot) continue;
                            const auto& targets = primitive.morph_targets;
                            const auto target = std::ranges::find(targets,name,&CharacterMorphTarget::name);
                            if (target == targets.end() ||
                                std::ranges::find(std::ranges::subrange(target+1,targets.end()),name,
                                    &CharacterMorphTarget::name)!=targets.end() ||
                                !target->position)
                                throw std::runtime_error("Camera morph requires a unique named position target on each primitive of slot " + material.name);
                            if (target->normal)
                            {
                                const auto& vertices = character->vertex_streams.at(primitive.vertex_stream);
                                if (!std::ranges::all_of(vertices,[](const auto& vertex){return vertex.normal.has_value();}))
                                    throw std::runtime_error("Camera morph normal deltas require mesh normals on slot " + material.name);
                            }
                            binding.target = static_cast<std::uint32_t>(target-targets.begin());
                            auto& bindings=primitive.camera_morphs;
                            if (std::ranges::find(bindings,binding.target,&CharacterCameraMorph::target)!=bindings.end())
                                throw std::runtime_error("Duplicate camera morph target on slot " + material.name);
                            bindings.push_back(binding);
                            std::ranges::sort(bindings,{},&CharacterCameraMorph::target);
                            assigned = true;
                        }
                        if (!assigned)
                            throw std::runtime_error("Camera morph slot has no geometry: " + material.name);
                    }
                    if (authored.contains("camera_correction"))
                    {
                        const auto& source=authored.at("camera_correction");
                        auto center=ParsePosition(source.at("center"));
                        auto radii=ParsePosition(source.at("radii"));
                        const float negative=source.at("negative_metres").get<float>();
                        const float positive=source.at("positive_metres").get<float>();
                        const auto displacement=[](float x){ return std::isfinite(x) && std::abs(x)<=0.008F; };
                        if (!material.face_field || material.alpha!=CharacterMaterial::Alpha::Opaque ||
                            !(center[0]>=0.03F && center[0]<=0.20F) || !displacement(negative) || !displacement(positive) ||
                            !std::ranges::all_of(radii,[](float v){return v>=0.025F && v<=0.10F;}))
                            throw std::runtime_error("Camera correction requires an opaque Face slot with a verified face field, bounded radii and at most 8 mm displacement.");
                        std::optional<CharacterCorrectionPitch> pitch;
                        if (source.contains("pitch"))
                        {
                            const auto& input=source.at("pitch");
                            const auto above=input.at("above_scale").get<float>(), below=input.at("below_scale").get<float>();
                            const auto valid=[](float x){ return std::isfinite(x) && x>=0.F && x<=1.5F; };
                            if (!input.is_object() || input.size()!=2 || !valid(above) || !valid(below) ||
                                !displacement(std::max({above,below,1.F})*std::max(std::abs(negative),std::abs(positive))))
                                throw std::runtime_error("Camera correction pitch scales must be 0–1.5 without exceeding 8 mm.");
                            pitch=CharacterCorrectionPitch{above,below};
                        }
                        material.camera_correction=CharacterCameraCorrection{material.face_field->head,
                            center,radii,negative,positive,pitch};
                    }
                }
                // Opt-in, signed garment surface clearance. Resolve only after
                // all material semantics are known. This initial contract supports
                // a shared, static four-weight body/garment vertex stream; reject
                // morph-bearing or shared garment indices rather than moving skin.
                for (std::size_t slot=0;slot<character->materials.size();++slot)
                {
                    const auto& material=character->materials[slot];
                    const auto& authored=slots.at(material.name);
                    if (!authored.contains("garment_contact")) continue;
                    const auto& config=authored.at("garment_contact");
                    if (!config.is_object() || config.size()!=9U+unsigned(config.contains("hem_max_drop_metres"))+unsigned(config.contains("jolt_cloth"))+unsigned(config.contains("jolt_max_skin_distance_metres"))+unsigned(config.contains("jolt_vertex_radius_metres"))+unsigned(config.contains("jolt_follow_presented_pose"))+unsigned(config.contains("jolt_waist_follow_nodes"))+unsigned(config.contains("jolt_authored_cage"))+unsigned(config.contains("jolt_fabric_material"))+unsigned(config.contains("under_layer")) || material.semantic!="Cloth" ||
                        material.alpha==CharacterMaterial::Alpha::Blend || character->garment_contacts.size()>=2)
                        throw std::runtime_error("Garment contact needs a bounded Cloth slot and known explicit fields.");
                    const auto number=[&](const char* name,float low,float high) {
                        const auto& v=config.at(name);
                        if (!v.is_number()) throw std::runtime_error("Garment contact fields must be numeric.");
                        const auto x=v.get<float>();
                        if (!(x>=low&&x<=high)) throw std::runtime_error("Garment contact field outside bounds.");
                        return x;
                    };
                    const auto node=[&](const json& name) {
                        const auto text=name.get<std::string>();
                        const auto& names=character->node_names;
                        const auto it=std::ranges::find(names,text);
                        if (text.empty() || it==names.end() ||
                            std::ranges::find(std::ranges::subrange(it+1,names.end()),text)!=names.end())
                            throw std::runtime_error("Garment contact needs unique rig nodes.");
                        return static_cast<std::uint32_t>(it-names.begin());
                    };
                    const auto body_name=config.at("body_slot").get<std::string>();
                    const auto body=std::ranges::find(character->materials,body_name,&CharacterMaterial::name);
                    if (body==character->materials.end() || body->semantic!="Skin" ||
                        body->alpha!=CharacterMaterial::Alpha::Mask || !body->base_texture ||
                        body->base_texcoord!=0 || !(body->alpha_cutoff>0.F&&body->alpha_cutoff<=body->base_color[3]))
                        throw std::runtime_error("Garment contact needs a textured masked Skin collision source.");
                    const auto& texture=character->textures.at(*body->base_texture);
                    if (texture.wrap_s!=10497 || texture.wrap_t!=10497)
                        throw std::runtime_error("Garment contact initial alpha contract requires repeat UV wrapping.");
                    CharacterGarmentContact binding{};
                    binding.jolt_cloth=config.value("jolt_cloth",false);
                    if(config.contains("jolt_follow_presented_pose"))
                    {
                        const auto& value=config.at("jolt_follow_presented_pose");
                        if(!value.is_boolean()||!binding.jolt_cloth)
                            throw std::runtime_error("Presented collision pose requires a bool and opt-in physical cloth.");
                        binding.jolt_follow_presented_pose=value.get<bool>();
                    }
                    if(config.contains("jolt_fabric_material"))
                    {
                        const auto& authored=config.at("jolt_fabric_material");
                        if(!authored.is_object()||authored.size()!=5)
                            throw std::runtime_error("Jolt fabric material requires five named physical values.");
                        const auto get=[&](const char* name){
                            const auto& v=authored.at(name);
                            if(!v.is_number())throw std::runtime_error("Jolt fabric values must be numeric.");
                            return v.get<float>();
                        };
                        binding.jolt_fabric_material={get("stretch_compliance"),get("shear_compliance"),
                            get("bend_compliance"),get("friction"),get("damping")};
                        if(!ValidJoltFabricMaterial(binding.jolt_fabric_material))
                            throw std::runtime_error("Jolt fabric material outside validated solver bounds.");
                    }
                    if(config.contains("jolt_vertex_radius_metres"))
                    {
                        if(!binding.jolt_cloth)throw std::runtime_error("Jolt collision radius requires opt-in physical cloth.");
                        binding.jolt_vertex_radius_metres=number("jolt_vertex_radius_metres",.001F,.04F);
                    }
                    if(config.contains("jolt_max_skin_distance_metres"))
                        binding.jolt_max_skin_distance_metres=number("jolt_max_skin_distance_metres",.04F,.25F);
                    binding.material_slot=static_cast<std::uint32_t>(slot);
                    binding.mask_image=texture.image;
                    binding.mask_cutoff=static_cast<std::uint8_t>(std::clamp(std::ceil(255.F*body->alpha_cutoff/body->base_color[3]),1.F,255.F));
                    binding.pelvis=node(config.at("pelvis"));
                    if (config.contains("jolt_waist_follow_nodes"))
                    {
                        const auto& guide=config.at("jolt_waist_follow_nodes");
                        if (!guide.is_array()||guide.empty()||guide.size()>8)
                            throw std::runtime_error("Jolt waist guide requires one to eight explicit body bone names.");
                        std::set<std::uint32_t> seen_guide;
                        const auto descends=[&](std::uint32_t child,std::uint32_t root){
                            for(std::size_t hop=0;hop<character->node_parents.size();++hop){
                                if(child==root)return true;
                                if(!character->node_parents[child])return false;
                                child=*character->node_parents[child];
                            }
                            return false;
                        };
                        for (const auto& name:guide)
                        {
                            const auto n=node(name);
                            if (!seen_guide.insert(n).second||!descends(n,binding.pelvis))
                                throw std::runtime_error("Jolt waist guide requires unique bones at or below the authored pelvis.");
                            if(character->authored_vrm0_springs)
                                for(const auto& group:character->authored_vrm0_springs->bone_groups)
                                    for(auto root:group.roots)if(descends(n,root))
                                        throw std::runtime_error("Jolt waist guide cannot use secondary spring chains.");
                            binding.jolt_waist_follow_nodes.push_back(n);
                        }
                        if (!seen_guide.contains(binding.pelvis))
                            throw std::runtime_error("Jolt waist guide must include the authored pelvis.");
                    }
                    const auto& thighs=config.at("thighs");
                    if (!thighs.is_array()||thighs.size()!=2)
                        throw std::runtime_error("Garment contact needs exactly two thigh segments.");
                    std::set<std::uint32_t> used_nodes{binding.pelvis};
                    for (std::size_t side=0;side<2;++side)
                    {
                        const auto& segment=thighs.at(side);
                        if (!segment.is_array()||segment.size()!=2)
                            throw std::runtime_error("Garment contact thigh requires upper/lower nodes.");
                        auto upper=node(segment.at(0)),lower=node(segment.at(1));
                        if (!used_nodes.insert(upper).second||!used_nodes.insert(lower).second||
                            character->node_parents.at(lower)!=upper)
                            throw std::runtime_error("Garment contact thigh needs distinct direct rig segments.");
                        binding.thighs[side]={upper,lower};
                    }
                    if(config.contains("hem_max_drop_metres")) binding.hem_max_drop_metres=number("hem_max_drop_metres",.001F,.06F);
                    binding.settings.waist_height=number("waist_height",-.5F,3.F);
                    binding.settings.waist_taper=number("waist_taper",.01F,.5F);
                    binding.settings.step_metres=number("step_metres",.0005F,.01F);
                    binding.settings.max_displacement=number("max_displacement",binding.settings.step_metres,.12F);
                    const auto& iterations=config.at("iterations");
                    if (!iterations.is_number_unsigned() || iterations<1 || iterations>40)
                        throw std::runtime_error("Garment contact iteration bound must be 1–40.");
                    binding.settings.max_iterations=iterations.get<unsigned>();
                    const auto& bounds=config.at("body_bounds");
                    if (!bounds.is_array()||bounds.size()!=3||
                        !std::ranges::all_of(bounds,[](const json& v){return v.is_number();}))
                        throw std::runtime_error("Garment body bounds require min/max bind Y and absolute bind X.");
                    const auto range=bounds.get<std::array<float,3>>();
                    if (!(range[0]>=-.5F && range[0]<range[1] && range[1]<=3.F && range[2]>=.03F && range[2]<=1.F))
                        throw std::runtime_error("Garment body bounds are invalid.");
                    std::optional<std::uint32_t> stream,skin;
                    for (const auto& p:character->primitives)
                        if (p.material==slot)
                        {
                            if (stream && (*stream!=p.vertex_stream||*skin!=p.skin))
                                throw std::runtime_error("Garment contact needs one shared vertex stream and skin.");
                            if (!p.morph_targets.empty() || !p.camera_morphs.empty())
                                throw std::runtime_error("Garment contact cannot share a morph-bearing primitive.");
                            stream=p.vertex_stream;skin=p.skin;
                            binding.garment_indices.insert(binding.garment_indices.end(),p.indices.begin(),p.indices.end());
                        }
                    if (!stream||binding.garment_indices.empty()) throw std::runtime_error("Garment contact needs triangles.");
                    binding.stream=*stream;
                    if (std::ranges::any_of(character->garment_contacts,[&](const auto& other){return other.stream==*stream;}))
                        throw std::runtime_error("Only one garment collision binding per stream.");
                    const auto& vertices=character->vertex_streams.at(*stream);
                    std::set<std::uint32_t> garment_vertices(binding.garment_indices.begin(),binding.garment_indices.end());
                    if(config.contains("jolt_authored_cage"))
                    {
                        // Existing automatic waist guide remains serialized so
                        // clearing an imported cage can restore the old profile.
                        // Runtime uses explicit pins exclusively while imported.
                        const auto& authored_cage=config.at("jolt_authored_cage");
                        if(!authored_cage.is_object()||authored_cage.size()!=4U+unsigned(authored_cage.contains("excursion_fraction"))+unsigned(authored_cage.contains("periodic_grid"))+unsigned(authored_cage.contains("authored_mapping")))
                            throw std::runtime_error("Jolt authored cage requires vertices, triangles, pins, and max_binding_distance_metres.");
                        const auto& points=authored_cage.at("vertices");const auto& faces=authored_cage.at("triangles");
                        const auto& pins=authored_cage.at("pins");const auto& limit=authored_cage.at("max_binding_distance_metres");
                        if(!points.is_array()||points.size()<4||points.size()>1024||!faces.is_array()||
                           faces.size()<6||faces.size()>6144||faces.size()%3||!pins.is_array()||
                           pins.empty()||pins.size()>=points.size()||!limit.is_number())
                            throw std::runtime_error("Jolt authored cage topology or pin budget is invalid.");
                        CharacterClothCage cage;
                        cage.max_binding_distance_metres=limit.get<float>();
                        if(!(cage.max_binding_distance_metres>=.005F&&cage.max_binding_distance_metres<=.3F))
                            throw std::runtime_error("Jolt authored cage binding distance must be 0.005 to 0.3 metres.");
                        for(const auto& v:points)
                        {
                            if(!v.is_array()||v.size()!=3||!std::ranges::all_of(v,[](const json& x){return x.is_number();}))
                                throw std::runtime_error("Jolt authored cage vertex must be model-space numeric XYZ.");
                            cage.vertices.push_back(ParsePosition(v));
                        }
                        for(const auto& v:faces)
                        {
                            if(!v.is_number_unsigned()||v>=points.size())
                                throw std::runtime_error("Jolt authored cage triangle index outside cage.");
                            cage.triangles.push_back(v.get<std::uint32_t>());
                        }
                        std::set<std::uint32_t> seen_pins;
                        const auto descends=[&](std::uint32_t child,std::uint32_t root){
                            for(std::size_t hop=0;hop<character->node_parents.size();++hop){
                                if(child==root)return true;
                                if(child>=character->node_parents.size()||!character->node_parents[child])return false;
                                child=*character->node_parents[child];
                            }
                            return false;
                        };
                        const auto& palette=character->skins.at(*skin);
                        std::vector<fate::npr::ContactVec3> rest;
                        rest.reserve(vertices.size());
                        for(const auto& v:vertices)
                        {
                            const auto point=SkinPosition(v,palette,character->bind_world);
                            if(!point)throw std::runtime_error("Jolt authored cage cannot evaluate bind skin.");
                            rest.push_back(*point);
                        }
                        if(authored_cage.contains("excursion_fraction"))
                        {
                            const auto& values=authored_cage.at("excursion_fraction");
                            if(!values.is_array()||values.size()!=points.size())
                                throw std::runtime_error("Authored cage excursion requires one paint value per cage vertex.");
                            for(const auto& value:values)
                            {
                                if(!value.is_number())throw std::runtime_error("Authored cage excursion paint must be numeric.");
                                const auto v=value.get<float>();
                                if(!(v>=0.F&&v<=1.F))throw std::runtime_error("Authored cage excursion paint must be in [0,1].");
                                cage.excursion_fraction.push_back(v);
                            }
                        }
                        for(const auto& pair:pins)
                        {
                            if(!pair.is_array()||pair.size()!=2||!pair[0].is_number_unsigned()||pair[0]>=points.size())
                                throw std::runtime_error("Jolt authored cage pin requires [cage vertex, source or weighted sources].");
                            const auto cv=pair[0].get<std::uint32_t>();
                            if(!seen_pins.insert(cv).second)
                                throw std::runtime_error("Jolt authored cage pin is duplicate.");
                            CharacterClothCage::Pin pin{cv,{}};
                            std::set<std::uint32_t> seen_sources;double total=0.,squared_distance=0.;
                            auto add=[&](const json& source,double weight)
                            {
                                if(!source.is_number_unsigned()||source>=vertices.size()||!(weight>0.&&weight<=1.)||!std::isfinite(weight))
                                    throw std::runtime_error("Jolt authored cage pin source or weight is invalid.");
                                const auto sv=source.get<std::uint32_t>();
                                if(!seen_sources.insert(sv).second||!garment_vertices.contains(sv))
                                    throw std::runtime_error("Jolt authored cage pin source is duplicate or not garment-owned.");
                                const auto& a=cage.vertices[cv];const auto& b=rest[sv];
                                const double dx=a[0]-b[0],dy=a[1]-b[1],dz=a[2]-b[2];
                                squared_distance+=weight*(dx*dx+dy*dy+dz*dz);total+=weight;
                                const auto& v=vertices[sv];
                                for(unsigned j=0;j<4;++j)if(v.weights[j]>0.F)
                                {
                                    const auto bone=palette.at(v.joints[j]).node;
                                    if(!descends(bone,binding.pelvis))throw std::runtime_error("Jolt authored cage pin uses a bone outside the anchor tree.");
                                    if(character->authored_vrm0_springs)
                                        for(const auto& group:character->authored_vrm0_springs->bone_groups)
                                            for(auto root:group.roots)if(descends(bone,root))
                                                throw std::runtime_error("Jolt authored cage pin cannot use secondary spring chains.");
                                }
                                pin.sources.emplace_back(sv,weight);
                            };
                            if(pair[1].is_number_unsigned())add(pair[1],1.);
                            else
                            {
                                if(!pair[1].is_array()||pair[1].empty()||pair[1].size()>128)
                                    throw std::runtime_error("Weighted cage pin requires 1 to 128 source weights.");
                                for(const auto& v:pair[1])
                                {
                                    if(!v.is_array()||v.size()!=2||!v[1].is_number())
                                        throw std::runtime_error("Weighted cage pin entry is [source, weight].");
                                    add(v[0],v[1].get<double>());
                                }
                            }
                            if(!(total>1.e-8)||std::sqrt(squared_distance/total)>cage.max_binding_distance_metres)
                                throw std::runtime_error("Jolt authored cage weighted pin is too far from its sources.");
                            cage.pins.push_back(std::move(pin));
                        }
                        if(authored_cage.contains("periodic_grid"))
                        {
                            const auto& grid=authored_cage.at("periodic_grid");
                            if(!grid.is_array()||grid.size()!=2||!grid[0].is_number_unsigned()||!grid[1].is_number_unsigned()||
                               grid[0]<3||grid[0]>16||grid[1]<12||grid[1]>64)
                                throw std::runtime_error("Authored periodic grid requires [rings 3–16, sectors 12–64].");
                            cage.periodic_grid=grid.get<std::array<std::uint32_t,2>>();
                            const auto& o=character->bind_world[binding.pelvis];
                            if(!fate::npr::GarmentProxy::BuildAuthoredGrid(rest,binding.garment_indices,{o[12],o[13],o[14]},
                               cage.vertices,cage.triangles,(*cage.periodic_grid)[0],(*cage.periodic_grid)[1],cage.max_binding_distance_metres))
                                throw std::runtime_error("Authored periodic grid topology/order or binding-distance gate failed.");
                        }
                        if(authored_cage.contains("authored_mapping"))
                        {
                            if(cage.periodic_grid)throw std::runtime_error("Choose periodic grid or explicit DCC correspondence, not both.");
                            const auto& mapping=authored_cage.at("authored_mapping");
                            if(!mapping.is_object()||mapping.size()!=2)
                                throw std::runtime_error("Authored correspondence needs patches and coordinates.");
                            const auto& patches=mapping.at("patches");const auto& coords=mapping.at("coordinates");
                            if(!patches.is_array()||patches.empty()||patches.size()>2048||!coords.is_array()||
                               coords.empty()||coords.size()>16000)
                                throw std::runtime_error("Authored correspondence budget exceeded.");
                            CharacterClothCage::Mapping data;
                            const auto cage_index=[&](const json& j){
                                if(!j.is_number_unsigned()||j>=cage.vertices.size())
                                    throw std::runtime_error("Authored patch index outside cage.");
                                return j.get<std::uint32_t>();
                            };
                            for(const auto& p:patches)
                            {
                                if(!p.is_array()||p.size()!=4||!p[0].is_number_unsigned()||(p[0]!=3&&p[0]!=4))
                                    throw std::runtime_error("Authored patch is [3/4, corners, tangent pairs, vertical pairs].");
                                const auto n=p[0].get<unsigned>();
                                if(!p[1].is_array()||!p[2].is_array()||!p[3].is_array()||
                                   p[1].size()!=n||p[2].size()!=n||p[3].size()!=n)
                                    throw std::runtime_error("Authored patch derivative count does not match its corners.");
                                fate::npr::AuthoredClothPatch patch;patch.quad=n==4;
                                for(unsigned i=0;i<n;++i)
                                {
                                    patch.corners[i]=cage_index(p[1][i]);
                                    if(!p[2][i].is_array()||p[2][i].size()!=2||!p[3][i].is_array()||p[3][i].size()!=2)
                                        throw std::runtime_error("Authored patch derivative needs an explicit cage vertex pair.");
                                    patch.tangent[i]={cage_index(p[2][i][0]),cage_index(p[2][i][1])};
                                    patch.vertical[i]={cage_index(p[3][i][0]),cage_index(p[3][i][1])};
                                }
                                data.patches.push_back(patch);
                            }
                            for(const auto& c:coords)
                            {
                                if(!c.is_array()||c.size()!=4||!c[0].is_number_unsigned()||c[0]>=vertices.size()||
                                   !c[1].is_number_unsigned()||c[1]>=patches.size()||!c[2].is_number()||!c[3].is_number())
                                    throw std::runtime_error("Authored coordinate requires [source vertex, patch, u, v].");
                                data.coordinates.push_back({c[0].get<std::uint32_t>(),c[1].get<std::uint32_t>(),c[2].get<float>(),c[3].get<float>()});
                            }
                            if(!fate::npr::AuthoredPatchProxy::Build(rest,binding.garment_indices,cage.vertices,cage.triangles,
                                data.patches,data.coordinates,cage.max_binding_distance_metres))
                                throw std::runtime_error("Authored patch topology, seam continuity, source ownership or rest-distance validation failed.");
                            cage.authored_mapping=std::move(data);
                        }
                        if(!fate::npr::AuthoredGarmentProxy::Build(rest,binding.garment_indices,cage.vertices,cage.triangles,cage.max_binding_distance_metres))
                            throw std::runtime_error("Jolt authored cage is not a valid welded surface or cannot bind all garment vertices.");
                        binding.jolt_authored_cage=std::move(cage);
                    }
                    const auto body_slot=static_cast<std::uint32_t>(body-character->materials.begin());
                    binding.body_slot=body_slot;
                    for (const auto& p:character->primitives)
                    {
                        if (p.material==slot) continue;
                        if (p.vertex_stream==*stream && std::ranges::any_of(p.indices,[&](auto i){return garment_vertices.contains(i);}))
                            throw std::runtime_error("Garment contact would move indices shared with another primitive.");
                        if (p.material!=body_slot) continue;
                        if (p.vertex_stream!=*stream||p.skin!=*skin||!p.morph_targets.empty()||p.indices.size()%3)
                            throw std::runtime_error("Garment body needs the same un-morphed skin stream.");
                        for (std::size_t k=0;k<p.indices.size();k+=3)
                        {
                            const auto a=vertices.at(p.indices[k]).position,b=vertices.at(p.indices[k+1]).position,c=vertices.at(p.indices[k+2]).position;
                            if (std::max({a[1],b[1],c[1]})>range[0] && std::min({a[1],b[1],c[1]})<range[1] &&
                                std::min({std::abs(a[0]),std::abs(b[0]),std::abs(c[0])})<range[2])
                                binding.body_indices.insert(binding.body_indices.end(),p.indices.begin()+k,p.indices.begin()+k+3);
                        }
                    }
                    const auto has_uv=[&](auto i){return vertices.at(i).uv0.has_value();};
                    if (vertices.size()>65536||binding.body_indices.empty()||binding.body_indices.size()>24000||
                        binding.garment_indices.size()>12000||!std::ranges::all_of(binding.body_indices,has_uv)||
                        !std::ranges::all_of(binding.garment_indices,has_uv))
                        throw std::runtime_error("Garment contact requires bounded collision triangles with UV0.");
                    if(config.contains("under_layer"))
                    {
                        const auto& authored=config.at("under_layer");
                        if(!binding.jolt_cloth||!authored.is_object()||authored.size()!=4U+unsigned(authored.contains("transition_metres"))+unsigned(authored.contains("max_gradient"))+unsigned(authored.contains("max_outward_metres"))||
                            !authored.contains("outer_slot")||!authored.contains("rest_min_height")||
                            !authored.contains("clearance_metres")||!authored.contains("max_inward_metres"))
                            throw std::runtime_error("Under garment layer needs physical cloth and four explicit fields.");
                        const auto name=authored.at("outer_slot").get<std::string>();
                        const auto outer=std::ranges::find(character->materials,name,&CharacterMaterial::name);
                        if(outer==character->materials.end()||outer==character->materials.begin()+slot||outer->semantic!="Cloth"||
                            outer->alpha!=CharacterMaterial::Alpha::Mask||!outer->base_texture||
                            !(outer->alpha_cutoff>0.F&&outer->alpha_cutoff<outer->base_color[3])||
                            slots.at(name).contains("garment_contact"))
                            throw std::runtime_error("Under garment layer needs a distinct static masked outer Cloth slot.");
                        const auto& texture=character->textures.at(*outer->base_texture);
                        if(texture.wrap_s!=10497||texture.wrap_t!=10497)
                            throw std::runtime_error("Under garment layer requires signed repeat UV mask.");
                        CharacterGarmentContact::UnderLayer layer{};
                        layer.outer_slot=static_cast<std::uint32_t>(outer-character->materials.begin());
                        layer.mask_image=texture.image;
                        layer.mask_cutoff=static_cast<std::uint8_t>(std::clamp(std::ceil(255.F*outer->alpha_cutoff/outer->base_color[3]),1.F,255.F));
                        for(const char* k:{"rest_min_height","clearance_metres","max_inward_metres"})
                            if(!authored.at(k).is_number())throw std::runtime_error("Under garment layer bounds must be numeric.");
                        layer.settings={authored.at("rest_min_height").get<float>(),authored.at("clearance_metres").get<float>(),authored.at("max_inward_metres").get<float>()};
                        if(authored.contains("transition_metres"))
                        {
                            if(!authored.at("transition_metres").is_number())throw std::runtime_error("Under garment layer transition must be numeric.");
                            layer.settings.transition_metres=authored.at("transition_metres").get<float>();
                        }
                        if(authored.contains("max_gradient"))
                        {
                            if(!authored.at("max_gradient").is_number())throw std::runtime_error("Under garment layer gradient must be numeric.");
                            layer.settings.max_gradient=authored.at("max_gradient").get<float>();
                        }
                        if(authored.contains("max_outward_metres"))
                        {
                            if(!authored.at("max_outward_metres").is_number())throw std::runtime_error("Under garment layer outward compliance must be numeric.");
                            layer.settings.max_outward=authored.at("max_outward_metres").get<float>();
                        }
                        if(!fate::npr::ValidUnderGarmentLayerSettings(layer.settings))
                            throw std::runtime_error("Under garment layer bounds outside validated range.");
                        for(const auto& p:character->primitives)
                        {
                            if(p.material!=layer.outer_slot)continue;
                            if(p.vertex_stream!=*stream||p.skin!=*skin||!p.morph_targets.empty()||!p.camera_morphs.empty()||
                                !std::ranges::all_of(p.indices,has_uv))
                                throw std::runtime_error("Under garment layer needs matching static skin stream and UV0.");
                            layer.outer_indices.insert(layer.outer_indices.end(),p.indices.begin(),p.indices.end());
                        }
                        if(layer.outer_indices.empty()||layer.outer_indices.size()>12000||
                            !std::ranges::any_of(binding.garment_indices,[&](auto id){return vertices[id].position[1]>=layer.settings.rest_min_height;}))
                            throw std::runtime_error("Under garment layer needs bounded outer triangles and explicit inner waist geometry.");
                        if(layer.settings.max_outward>0.F)
                        {
                            std::set<std::uint32_t> owned(layer.outer_indices.begin(),layer.outer_indices.end());
                            for(const auto& p:character->primitives)
                                if(p.vertex_stream==*stream&&p.material!=layer.outer_slot&&
                                    std::ranges::any_of(p.indices,[&](auto i){return owned.contains(i);}))
                                    throw std::runtime_error("Compliant outer layer must own exclusive vertices.");
                        }
                        binding.under_layer=std::move(layer);
                    }
                    character->garment_contacts.push_back(std::move(binding));
                }
                if (has_bangs_layer!=has_reveal_layer)
                    throw std::runtime_error("Face layering requires both an authored bangs occluder and a reveal line.");
                if (has_bangs_layer)
                {
                    bool bangs_geometry=false, line_geometry=false;
                    for (const auto& primitive : character->primitives)
                    {
                        if (!primitive.material) continue;
                        const auto role=character->materials.at(*primitive.material).face_layer;
                        if (role==FaceLayerRole::None) continue;
                        const auto& vertices=character->vertex_streams.at(primitive.vertex_stream);
                        if (!std::ranges::all_of(primitive.indices,[&](const auto index) {
                            const auto& uv=vertices.at(index).uv0;
                            return uv && std::isfinite((*uv)[0]) && std::isfinite((*uv)[1]);
                        }))
                            throw std::runtime_error("Face layering requires valid UV0 for every tagged triangle.");
                        bangs_geometry |= role==FaceLayerRole::BangsOccluder && !primitive.indices.empty();
                        line_geometry |= role==FaceLayerRole::RevealLine && !primitive.indices.empty();
                    }
                    if (!bangs_geometry || !line_geometry)
                        throw std::runtime_error("Face layering requires triangles for both material roles.");
                }
            }
            // Original skin tone coordinates head/neck linear base colors
            // with the warm skin-only lane of our authored opaque body atlas.
            // Physical collision keeps the original encoded PNG & alpha.
            if(placement.contains("original_skin_palette"))
            {
                const auto& palette=placement.at("original_skin_palette");
                if(manifest.at("license").at("id")!="Fate-Internal-Original"||
                    !palette.is_object()||palette.size()!=2||!palette.at("hue").is_string()||!palette.at("weight").is_number())
                    throw std::runtime_error("Original skin pigment requires a Fate-authored original asset.");
                using Hue=CharacterTexturePalette::Hue;
                const auto name=palette.at("hue").get<std::string>();const auto weight=palette.at("weight").get<float>();
                const auto hue=name=="warm"?Hue::OriginalSkinWarm:name=="bronze"?Hue::OriginalSkinBronze:Hue::Teal;
                const CharacterTexturePalette skin_palette{hue,weight};
                const auto multiplier=OriginalSkinMultiplier(skin_palette);
                if(!multiplier)throw std::runtime_error("Invalid original skin pigment hue or weight.");
                for(const auto* slot:{"Fate_Head_Skin","Fate_Neck_Skin"})
                {
                    auto m=std::ranges::find(character->materials,std::string(slot),&CharacterMaterial::name);
                    if(m==character->materials.end()||m->semantic!="Skin"||m->alpha!=CharacterMaterial::Alpha::Opaque||
                        m->base_texture||m->texture_palette)
                        throw std::runtime_error("Original skin pigment requires original opaque untextured facial and neck slots.");
                    for(unsigned c=0;c<3;++c)m->base_color[c]*=(*multiplier)[c];
                }
                auto body=std::ranges::find(character->materials,std::string("Fate_BaseBody_Neutral"),&CharacterMaterial::name);
                if(body==character->materials.end()||(body->semantic!="Skin"&&body->semantic!="Generic")||!body->base_texture||
                    body->alpha==CharacterMaterial::Alpha::Blend||body->hair_cutout_mips||body->texture_palette)
                    throw std::runtime_error("Original skin pigment requires the signed original opaque body atlas.");
                const auto body_slot=static_cast<std::uint32_t>(body-character->materials.begin());
                const auto image=character->textures.at(*body->base_texture).image;
                if(character->images.at(image).media_type!="image/png"||character->images.at(image).name!="Fate_Original_Opaque_Body_Paint")
                    throw std::runtime_error("Original skin pigment must use the authored four-region body atlas.");
                for(const auto& other:character->materials)
                    if((&*body!=&other&&other.base_texture&&character->textures.at(*other.base_texture).image==image)||
                        other.hair_image==image||(other.face_field&&other.face_field->image==image)||
                        (other.surface_ink&&other.surface_ink->image==image))
                        throw std::runtime_error("Original body atlas is shared with another render or mask role.");
                for(const auto& g:character->garment_contacts)
                    if((g.mask_image==image&&g.body_slot!=body_slot)||(g.under_layer&&g.under_layer->mask_image==image))
                        throw std::runtime_error("Original skin pigment cannot touch another garment mask.");
                body->texture_palette=skin_palette;
            }
            // Original hair pigment is actor-local and limited to the two
            // independently authored diffuse hair atlases. There is no
            // geometry/material/alpha or mask substitution.
            if(placement.contains("original_hair_palette"))
            {
                const auto& palette=placement.at("original_hair_palette");
                if(manifest.at("license").at("id")!="Fate-Internal-Original"||manifest.contains("appearance_palette_identity")||
                    !palette.is_object()||palette.size()!=2||!palette.at("hue").is_string()||!palette.at("weight").is_number())
                    throw std::runtime_error("Original hair pigment requires a Fate-authored original asset.");
                using Hue=CharacterTexturePalette::Hue;
                const auto name=palette.at("hue").get<std::string>();const auto weight=palette.at("weight").get<float>();
                const auto hue=name=="black"?Hue::OriginalHairBlack:name=="honey"?Hue::OriginalHairHoney:name=="silver"?Hue::OriginalHairSilver:Hue::Teal;
                if(hue==Hue::Teal||!std::isfinite(weight)||weight<0.F||weight>1.F)
                    throw std::runtime_error("Invalid original hair pigment hue or weight.");
                for(const auto* slot:{"Fate_Hair_Base","Fate_Hair_Cap_Painted"})
                {
                    auto material=std::ranges::find(character->materials,std::string(slot),&CharacterMaterial::name);
                    if(material==character->materials.end()||material->semantic!="Hair"||!material->base_texture||
                        material->alpha!=CharacterMaterial::Alpha::Opaque||material->hair_cutout_mips||material->hair_image||
                        material->texture_palette||material->face_layer!=FaceLayerRole::None||
                        material->face_field||material->surface_ink)
                        throw std::runtime_error("Original hair pigment requires a unique opaque unmasked authored Hair slot.");
                    const auto image=character->textures.at(*material->base_texture).image;
                    if(character->images.at(image).media_type!="image/png")throw std::runtime_error("Original hair pigment requires embedded PNG.");
                    for(const auto& other:character->materials)
                        if((&*material!=&other&&other.base_texture&&character->textures.at(*other.base_texture).image==image)||
                            other.hair_image==image||(other.face_field&&other.face_field->image==image)||
                            (other.surface_ink&&other.surface_ink->image==image))
                            throw std::runtime_error("Original hair image is shared with a material or mask role.");
                    for(const auto& garment:character->garment_contacts)
                        if(garment.mask_image==image||(garment.under_layer&&garment.under_layer->mask_image==image))
                            throw std::runtime_error("Original hair pigment cannot touch garment masks.");
                    material->texture_palette=CharacterTexturePalette{hue,weight};
                }
            }
            // Appearance is actor-local, independent of geometry identity
            // and the signed hair-module material catalog. Cooking copies this
            // descriptor field unchanged; different actors stay independent.
            if(placement.contains("original_iris_palette"))
            {
                const auto& palette=placement.at("original_iris_palette");
                const auto material=std::ranges::find(character->materials,std::string("Fate_Eye_Surface"),&CharacterMaterial::name);
                if(manifest.at("license").at("id")!="Fate-Internal-Original"||manifest.contains("appearance_palette_identity")||
                    material==character->materials.end()||material->semantic!="Eye"||!material->base_texture||
                    material->alpha!=CharacterMaterial::Alpha::Opaque||material->face_layer!=FaceLayerRole::None||
                    material->hair_cutout_mips||!palette.is_object()||palette.size()!=2||
                    !palette.at("hue").is_string()||!palette.at("weight").is_number())
                    throw std::runtime_error("Original iris palette requires the opaque Fate-authored eye slot.");
                const auto weight=palette.at("weight").get<float>();
                if(!std::isfinite(weight)||weight<0.F||weight>1.F)throw std::runtime_error("Original iris palette weight outside [0,1].");
                using Hue=CharacterIrisPalette::Hue;
                const auto name=palette.at("hue").get<std::string>();
                const auto hue=name=="teal"?Hue::OriginalTeal:name=="violet"?Hue::OriginalViolet:name=="amber"?Hue::OriginalAmber:Hue::Teal;
                if(hue==Hue::Teal)throw std::runtime_error("Unknown original iris palette.");
                const auto image=character->textures.at(*material->base_texture).image;
                if(character->images.at(image).media_type!="image/png")throw std::runtime_error("Original iris requires an embedded PNG.");
                for(const auto& other:character->materials)
                    if((&*material!=&other&&other.base_texture&&character->textures.at(*other.base_texture).image==image)||
                        other.hair_image==image||(other.face_field&&other.face_field->image==image)||
                        (other.surface_ink&&other.surface_ink->image==image))
                        throw std::runtime_error("Original iris image is shared with another material or mask.");
                for(const auto& g:character->garment_contacts)
                    if(g.mask_image==image||(g.under_layer&&g.under_layer->mask_image==image))
                        throw std::runtime_error("Original iris cannot target a physical garment mask.");
                material->texture_palette=CharacterIrisPalette{hue,weight};
            }
            // The versioned face-width recipe is part of the exact GLB-bound
            // asset manifest, not an arbitrary user-selected runtime morph.
            for(const auto& primitive:character->primitives)
                if(std::ranges::any_of(primitive.morph_targets,[](const auto& t){return IsReservedIdentityTarget(t.name);}))
                    throw std::runtime_error("Procedural face identity name is reserved.");
            if(manifest.contains("eye_shape_identity")&&!manifest.contains("face_width_identity"))
                throw std::runtime_error("Eye shape identity requires the signed normalized face rig.");
            if(manifest.contains("face_width_identity"))
            {
                const auto& recipe=manifest.at("face_width_identity");
                if(!recipe.is_object()||recipe.size()!=6||recipe.at("version")!=1||
                    !recipe.at("version").is_number_integer()||recipe.at("asset_sha256")!=result.character_runtime_sha256||
                    !recipe.at("mesh").is_number_integer()||recipe.at("mesh")!=0)
                    throw std::runtime_error("Invalid signed face width recipe version or asset.");
                const auto node=[&](const json& name){
                    if(!name.is_string())throw std::runtime_error("Face width recipe node must be an authored name.");
                    const auto s=name.get<std::string>();
                    const auto i=std::ranges::find(character->node_names,s);
                    if(s.empty()||i==character->node_names.end()||std::ranges::count(character->node_names,s)!=1)
                        throw std::runtime_error("Face width node not found or ambiguous.");
                    return static_cast<std::uint32_t>(i-character->node_names.begin());
                };
                const auto& sets=recipe.at("eye_sets");const auto& eyes=recipe.at("eyes");
                if(!sets.is_array()||sets.size()!=2||!eyes.is_array()||eyes.size()!=2)
                    throw std::runtime_error("Face width requires explicit left/right eye sets and eyes.");
                CharacterFaceWidthRecipe spec{0,node(recipe.at("head")),{node(sets[0]),node(sets[1])},{node(eyes[0]),node(eyes[1])}};
                if(manifest.contains("eye_shape_identity"))
                {
                    const auto& eye=manifest.at("eye_shape_identity");
                    if(!eye.is_object()||eye.size()!=3||!eye.at("version").is_number_integer()||
                        eye.at("version")!=1||eye.at("asset_sha256")!=result.character_runtime_sha256||
                        !eye.at("almond").is_boolean()||!eye.at("almond").get<bool>())
                        throw std::runtime_error("Invalid signed eye-shape recipe version or asset.");
                    spec.eye_almond=true;
                }
                if(!ValidateCharacterFaceWidthRecipe(*character,spec,error))return false;
                character->face_width_identity=spec;
            }
            if(manifest.contains("appearance_palette_identity"))
            {
                const auto& palette=manifest.at("appearance_palette_identity");
                if(!palette.is_object()||palette.size()!=5||!palette.at("version").is_number_integer()||
                    palette.at("version")!=1||palette.at("asset_sha256")!=result.character_runtime_sha256||
                    !palette.at("mesh").is_number_integer()||palette.at("mesh")!=0||
                    !palette.at("hair_and_brow").is_array()||palette.at("hair_and_brow").empty()||palette.at("hair_and_brow").size()>128)
                    throw std::runtime_error("Invalid signed appearance palette recipe.");
                const auto slot=[&](const json& n){
                    if(!n.is_string())throw std::runtime_error("Appearance palette material must be named.");
                    auto name=n.get<std::string>(); auto i=std::ranges::find(character->materials,name,&CharacterMaterial::name);
                    if(name.empty()||i==character->materials.end()||std::ranges::count(character->materials,name,&CharacterMaterial::name)!=1)
                        throw std::runtime_error("Appearance palette material missing or ambiguous.");
                    return static_cast<std::uint32_t>(i-character->materials.begin());
                };
                const auto rgb=[&](const json& x){
                    if(!x.is_array()||x.size()!=3||!std::ranges::all_of(x,[](const auto& v){return v.is_number();}))
                        throw std::runtime_error("Appearance palette endpoint must be RGB.");
                    auto color=x.get<std::array<float,3>>();
                    if(!std::ranges::all_of(color,[](float v){return std::isfinite(v)&&v>=0.F&&v<=1.F;}))
                        throw std::runtime_error("Appearance palette endpoint out of [0,1].");
                    return color;
                };
                CharacterAppearanceRecipe recipe{};
                const auto& iris=palette.at("iris");
                if(!iris.is_object()||iris.size()!=2||!iris.at("image").is_string())throw std::runtime_error("Invalid iris palette binding.");
                recipe.iris_material=slot(iris.at("material"));
                const auto name=iris.at("image").get<std::string>();
                const auto i=std::ranges::find(character->images,name,&CharacterImage::name);
                if(name.empty()||i==character->images.end()||std::ranges::count(character->images,name,&CharacterImage::name)!=1)
                    throw std::runtime_error("Iris palette source image missing or ambiguous.");
                recipe.iris_image=static_cast<std::uint32_t>(i-character->images.begin());
                for(const auto& entry:palette.at("hair_and_brow"))
                {
                    if(!entry.is_object()||!entry.at("brow").is_boolean()||
                        entry.contains("chestnut_highlight")!=entry.contains("silver_highlight")||
                        entry.size()!=(entry.contains("chestnut_highlight")?6u:4u))
                        throw std::runtime_error("Invalid appearance palette slot endpoints.");
                    CharacterAppearanceSlot binding{};
                    binding.material=slot(entry.at("material"));binding.brow=entry.at("brow").get<bool>();
                    binding.chestnut=rgb(entry.at("chestnut"));binding.silver=rgb(entry.at("silver"));
                    if(entry.contains("chestnut_highlight")){binding.chestnut_highlight=rgb(entry.at("chestnut_highlight"));binding.silver_highlight=rgb(entry.at("silver_highlight"));}
                    recipe.hair_and_brow.push_back(binding);
                }
                if(!ValidateCharacterAppearanceRecipe(*character,recipe,error))return false;
                character->appearance_identity=std::move(recipe);
            }
            if(!ValidateBodyGirthIdentityLayout(*character,error)||!ValidateOriginalEyeIdentityLayout(*character,error))return false;
            if (placement.contains("identity_profile"))
            {
                const auto& link=placement.at("identity_profile");
                if(!link.is_object()||link.size()!=2)throw std::runtime_error("Invalid signed character identity link.");
                const auto profile_path=Resolve(project_path,link.at("path").get<std::string>());
                const auto profile=ParseSource(ReadVerified(profile_path,link.at("sha256"),64U*1024U,
                    "Character identity profile",gate),profile_path);
                RequireVersionOne(profile,"Character identity profile");
                if(!profile.is_object()||profile.size()!=3||profile.at("asset_sha256")!=result.character_runtime_sha256||
                    !profile.at("shapes").is_array()||profile.at("shapes").size()>16)
                    throw std::runtime_error("Identity profile must bind the exact GLB and up to 16 authored shapes.");
                std::vector<CharacterIdentityShape> shapes;
                for(const auto& shape:profile.at("shapes"))
                {
                    if(!shape.is_object()||shape.size()!=3||!shape.at("mesh").is_number_integer()||
                        shape.at("mesh")<0||shape.at("mesh")>std::numeric_limits<std::uint32_t>::max()||
                        !shape.at("weight").is_number())
                        throw std::runtime_error("Invalid character identity shape fields.");
                    const auto weight=shape.at("weight").get<double>();
                    if(!std::isfinite(weight)||weight<0.0||weight>1.0)
                        throw std::runtime_error("Identity weight outside [0,1].");
                    shapes.push_back({shape.at("mesh").get<std::uint32_t>(),shape.at("target").get<std::string>(),
                        static_cast<float>(weight)});
                }
                if(!ApplyCharacterIdentityShapes(*character,shapes,error))return false;
                result.character_identity_sha256=link.at("sha256").get<std::string>();
            }
            std::string stack_error;
            if(!fate::npr::ValidateEyeOverlayStackBindings(*character,stack_error))
                throw std::runtime_error(stack_error);
            result.character = std::make_shared<SkinnedCharacter>(std::move(*character));
            result.character_position = ParsePosition(placement.at("position_meters"));
            if (placement.contains("presentation_pose_hz"))
            {
                const auto& exposure=placement.at("presentation_pose_hz");
                // Compare before narrowing so oversized or fractional JSON numbers cannot wrap.
                if (!exposure.is_number_integer() ||
                    !std::ranges::any_of(CharacterPoseExposure::Rates,[&](int rate){return exposure==rate;}))
                    throw std::runtime_error("Character presentation_pose_hz must be 0, 8, 12, 24, or 30.");
                result.character_pose_hz=exposure.get<int>();
            }
            if (placement.contains("presentation_pose_hz_by_state"))
            {
                const auto& authored=placement.at("presentation_pose_hz_by_state");
                if(!result.character_pose_hz||!authored.is_object()||authored.size()!=4)
                    throw std::runtime_error("Per-state pose cadence requires a nonzero base and four named states.");
                std::array<int,4> rates{};
                const std::array labels{"idle","move","air","sprint"};
                for(unsigned i=0;i<rates.size();++i)
                {
                    if(!authored.contains(labels[i]))throw std::runtime_error("Per-state pose cadence missing a state.");
                    const auto& value=authored.at(labels[i]);
                    if(!value.is_number_integer()||!std::ranges::any_of(CharacterPoseExposure::Rates,[&](int rate){return value==rate;}))
                        throw std::runtime_error("Per-state pose cadence accepts only 0,8,12,24,30.");
                    rates[i]=value.get<int>();
                }
                result.character_pose_hz_by_state=rates;
            }
            if (placement.contains("facial_presentation"))
            {
                const auto& facial=placement.at("facial_presentation");
                const bool base=facial.contains("expression"), blink=facial.contains("blink"), moving=facial.contains("motion_expressions");
                if (!facial.is_object() || (!base && !blink) ||
                    facial.size()!=std::size_t(base)+std::size_t(blink)+std::size_t(moving))
                    throw std::runtime_error("Facial presentation requires expression and/or blink, with optional motion_expressions.");
                const auto id=[&](const auto& entry) {
                    const auto value=entry.at("id").template get<std::string>();
                    if (std::ranges::find(result.character->expressions,value,&CharacterExpression::id)==
                        result.character->expressions.end())
                        throw std::runtime_error("Facial presentation refers to an unavailable authored expression: "+value);
                    return value;
                };
                const auto number=[](const auto& source,const char* field,double lo,double hi) {
                    const auto& value=source.at(field);
                    if (!value.is_number()) throw std::runtime_error("Facial presentation requires numeric values.");
                    const auto n=value.template get<double>();
                    if (!std::isfinite(n) || n<lo || n>hi)
                        throw std::runtime_error("Facial presentation value out of range.");
                    return n;
                };
                CharacterFacialPresentation profile;
                if (base)
                {
                    const auto& entry=facial.at("expression");
                    if (!entry.is_object() || entry.size()!=2)
                        throw std::runtime_error("Expression requires explicit id and weight.");
                    profile.expression=CharacterExpressionSetting{id(entry),
                        static_cast<float>(number(entry,"weight",0.,1.))};
                }
                if (blink)
                {
                    const auto& entry=facial.at("blink");
                    const bool preserve=entry.contains("preserve_expression");
                    const bool transfer=entry.contains("preserve_transfer_end");
                    if (!entry.is_object() || entry.size()!=3U+std::size_t(preserve)+std::size_t(transfer))
                        throw std::runtime_error("Blink requires id, period, duration and optional preserve_expression and preserve_transfer_end.");
                    if (transfer && !preserve)
                        throw std::runtime_error("Blink early preservation transfer requires an exact independent preserve_expression.");
                    const auto period=number(entry,"period_seconds",.7,30.);
                    const auto duration=number(entry,"duration_seconds",.1,.45);
                    const auto blink_id=id(entry);
                    const auto authored=std::ranges::find(result.character->expressions,blink_id,&CharacterExpression::id);
                    profile.blink=CharacterBlinkSetting{blink_id,period,duration,authored->binary,{}};
                    if (duration>period*.5 || (profile.expression && profile.expression->id==profile.blink->id))
                        throw std::runtime_error("Blink must be a distinct expression and shorter than half its period.");
                    if (preserve)
                    {
                        const auto& keep=entry.at("preserve_expression");
                        if (!profile.expression || !keep.is_string())
                            throw std::runtime_error("Blink preserve_expression needs a continuous base and an authored subset id.");
                        const auto keep_id=keep.get<std::string>();
                        if (!ValidateCharacterExpressionPreservation(*result.character,profile.expression->id,blink_id,keep_id))
                            throw std::runtime_error("Blink preserve_expression is not an exact, independent authored base subset.");
                        profile.blink->preserve_expression=keep_id;
                    }
                    if (transfer)
                    {
                        const auto end=number(entry,"preserve_transfer_end",.25,1.);
                        if (end<1. && profile.blink->binary)
                            throw std::runtime_error("Early blink preservation transfer requires continuous blink.");
                        profile.blink->preserve_transfer_end=static_cast<float>(end);
                    }
                }
                if (moving)
                {
                    const auto& states=facial.at("motion_expressions");
                    if (!profile.expression || !states.is_object() || states.empty() || states.size()>3)
                        throw std::runtime_error("Motion expressions require a base expression and explicit moving, airborne or sprinting fields.");
                    const auto base_authored=std::ranges::find(result.character->expressions,profile.expression->id,&CharacterExpression::id);
                    if (base_authored->binary)
                        throw std::runtime_error("Motion expression blending needs a continuous base.");
                    std::set<std::string> all_ids{profile.expression->id};
                    if (profile.blink)
                    {
                        all_ids.insert(profile.blink->id);
                        if (profile.blink->preserve_expression) all_ids.insert(*profile.blink->preserve_expression);
                    }
                    for (const auto& [key,entry]:states.items())
                    {
                        const unsigned index=key=="moving" ? 0U : key=="airborne" ? 1U : key=="sprinting" ? 2U : 3U;
                        const bool preserve=entry.contains("preserve_expression");
                        if (index==3 || !entry.is_object() || entry.size()!=2U+std::size_t(preserve))
                            throw std::runtime_error("Motion expression needs a supported state, id, weight and optional preserve_expression.");
                        const auto expr_id=id(entry);
                        const auto authored=std::ranges::find(result.character->expressions,expr_id,&CharacterExpression::id);
                        if (authored->binary || (profile.blink && profile.blink->id==expr_id))
                            throw std::runtime_error("Motion expressions must be continuous and distinct from blink.");
                        CharacterMotionFacialExpression setting{{expr_id,static_cast<float>(number(entry,"weight",0.,1.))},{}};
                        all_ids.insert(expr_id);
                        if (preserve)
                        {
                            const auto& keep=entry.at("preserve_expression");
                            if (!profile.blink || !keep.is_string() ||
                                !ValidateCharacterExpressionPreservation(*result.character,expr_id,profile.blink->id,keep.get<std::string>()))
                                throw std::runtime_error("Motion expression blink preservation must be an exact, independent authored subset.");
                            setting.preserve_expression=keep.get<std::string>();
                            all_ids.insert(*setting.preserve_expression);
                        }
                        profile.motion_expressions[index]=std::move(setting);
                    }
                    // Bound the worst possible set of active morph targets.
                    // GPU blending is evaluated on the actual publish clock.
                    if (all_ids.size()>8U) throw std::runtime_error("Too many distinct motion expression groups.");
                    std::vector<CharacterExpressionAmount> worst;
                    for (const auto& group:all_ids) worst.push_back({group,1.F});
                    std::size_t vertex_budget=0;
                    for (const auto& primitive:result.character->primitives)
                    {
                        const auto weights=CharacterExpressionWeights(*result.character,primitive,worst);
                        if (!weights)
                            throw std::runtime_error("Motion expression has invalid authored morph weights.");
                        const auto terms=std::ranges::count_if(*weights,[](float v){return v>0.F;});
                        if (terms>12)
                            throw std::runtime_error("Motion expression exceeds bounded primitive morph budget.");
                        if (terms)
                        {
                            // Conservative sum: the GPU may additionally share
                            // identical deformed streams, but never needs more.
                            const auto count=result.character->vertex_streams.at(primitive.vertex_stream).size();
                            if (count>65'536U-vertex_budget)
                                throw std::runtime_error("Motion expression exceeds bounded vertex budget.");
                            vertex_budget+=count;
                        }
                    }
                }
                result.character_facial_presentation=std::move(profile);
            }
            if (placement.contains("secondary_spring_root_motion_scale"))
            {
                const auto& v=placement.at("secondary_spring_root_motion_scale");
                if (!v.is_number() || !placement.contains("secondary_spring_roots"))
                    throw std::runtime_error("Secondary spring root motion scale requires explicit authored roots and a number.");
                const float amount=v.get<float>();
                if (!(amount>=0.F && amount<=1.F))
                    throw std::runtime_error("Secondary spring root motion scale must be between 0 and 1.");
                result.character_spring_root_motion_scale=amount;
            }
            if (placement.contains("secondary_spring_bend_preference_degrees"))
            {
                const auto& v=placement.at("secondary_spring_bend_preference_degrees");
                if (!v.is_number() || !placement.contains("secondary_spring_roots"))
                    throw std::runtime_error("Secondary spring bend preference requires explicit authored roots and a number.");
                const float amount=v.get<float>();
                if (!(amount>=1.F && amount<=180.F))
                    throw std::runtime_error("Secondary spring bend preference must be between 1 and 180 degrees.");
                result.character_spring_bend_preference_degrees=amount;
            }
            if (placement.contains("secondary_spring_roots"))
            {
                const auto& names=placement.at("secondary_spring_roots");
                if (!names.is_array() || names.empty() || names.size()>128)
                    throw std::runtime_error("Character secondary_spring_roots needs 1–128 explicit VRM0 root names.");
                for (const auto& value : names)
                {
                    const auto& name=value.get_ref<const std::string&>();
                    if (name.empty() || name.size()>256)
                        throw std::runtime_error("Character secondary spring root name is invalid.");
                    const auto& nodes=result.character->node_names;
                    const auto found=std::ranges::find(nodes,name);
                    if (found==nodes.end() || std::find(std::next(found),nodes.end(),name)!=nodes.end())
                        throw std::runtime_error("Character secondary spring root is missing or ambiguous: " + name);
                    result.character_spring_roots.push_back(static_cast<std::uint32_t>(found-nodes.begin()));
                }
                NativeCharacterSpringPose validated;
                if (!validated.Bind(*result.character,result.character_spring_roots,result.character_spring_root_motion_scale,result.character_spring_bend_preference_degrees))
                    throw std::runtime_error("Character spring roots must be distinct authored linear VRM0 chains with supported colliders.");
            }
            const auto role = placement.value("binding", std::string("scene"));
            if (role != "scene" && role != "player")
                throw std::runtime_error("Character binding must be scene or player.");
            result.character_binds_player = role == "player";
            if (placement.contains("route_goal_meters"))
            {
                if (result.character_binds_player)
                    throw std::runtime_error("Authored navigation expects a scene-bound character, not player control.");
                result.character_route_goal = ParsePosition(placement.at("route_goal_meters"));
            }
            if (result.character_binds_player && !has_player_spawn)
                throw std::runtime_error("Player-bound character needs a Recipe player spawn.");
            if (placement.contains("motion"))
            {
                result.character_motion = std::make_shared<CharacterMotionClip>(
                    ReadNativeMotion(project_path, placement.at("motion"), *result.character,gate,precision_audit));
                result.character_motion_sha256 = placement.at("motion").at("sha256").get<std::string>();
            }
            if (placement.contains("clip_hitstop"))
            {
                if (!result.character_motion || result.character_binds_player || result.character_route_goal)
                    throw std::runtime_error("Character clip_hitstop requires a scene-bound standalone motion.");
                const auto& cue=placement.at("clip_hitstop");
                if (!cue.is_object() || cue.size()!=2 || !cue.contains("at_seconds") ||
                    !cue.contains("duration_ticks") || !cue.at("at_seconds").is_number() ||
                    !cue.at("duration_ticks").is_number_integer())
                    throw std::runtime_error("Character clip_hitstop expects at_seconds and integer duration_ticks.");
                const auto phase=cue.at("at_seconds").get<double>();
                const auto ticks=cue.at("duration_ticks").get<double>();
                if (!std::isfinite(phase) || phase<=0 || phase>=result.character_motion->duration_seconds ||
                    ticks<1 || ticks>ActorHitstop::max_ticks)
                    throw std::runtime_error("Character clip_hitstop time or duration is out of bounds.");
                result.character_clip_hitstop=NativeClipHitstop{phase,static_cast<unsigned>(ticks)};
            }
            if (placement.contains("clip_smear"))
            {
                if (!result.character_motion || result.character_binds_player || result.character_route_goal)
                    throw std::runtime_error("Character clip_smear requires a scene-bound standalone motion.");
                const auto& cue=placement.at("clip_smear");
                NativeClipSmear value;
                value.attachment_node=cue.at("node").get<std::string>();
                value.offset=ParsePosition(cue.at("offset_meters"));
                value.phase_seconds=cue.at("at_seconds").get<double>();
                value.action={cue.at("duration_seconds").get<float>(),cue.at("min_speed_mps").get<float>(),
                    cue.at("shutter_seconds").get<float>(),cue.at("max_stretch_meters").get<float>(),
                    cue.at("teleport_meters").get<float>()};
                NativeSmearAttachment attachment;
                NativeMotionSmear gate;
                if (value.attachment_node.size()>256 ||
                    !std::ranges::all_of(value.offset,[](float x){ return std::isfinite(x) && std::abs(x)<=2.F; }) ||
                    !std::isfinite(value.phase_seconds) || value.phase_seconds<=0 ||
                    value.phase_seconds>=result.character_motion->duration_seconds ||
                    value.action.duration_seconds>=result.character_motion->duration_seconds ||
                    !attachment.Bind(*result.character,value.attachment_node,value.offset) ||
                    !gate.BeginAction(value.phase_seconds,value.action))
                    throw std::runtime_error("Character clip_smear has an invalid attachment, time or action profile.");
                result.character_clip_smear=std::move(value);
            }
            if (placement.contains("locomotion"))
            {
                if ((!result.character_binds_player && !result.character_route_goal) || result.character_motion)
                    throw std::runtime_error("Locomotion needs a player or routed scene character, without a standalone motion.");
                const auto& modes = placement.at("locomotion");
                if (modes.contains("player_speed_mps"))
                {
                    const auto& value=modes.at("player_speed_mps");
                    if (!result.character_binds_player || !value.is_number())
                        throw std::runtime_error("Authored player speed requires player-bound locomotion and a number.");
                    const auto speed=value.get<float>();
                    if (!(speed>=.1F && speed<=20.F))
                        throw std::runtime_error("Authored player speed must be between 0.1 and 20 m/s.");
                    result.player_move_speed_mps=speed;
                }
                auto locomotion = std::make_shared<CharacterLocomotion>();
                locomotion->move_speed_mps = modes.at("move_speed_mps").get<float>();
                locomotion->blend_seconds = modes.at("blend_seconds").get<float>();
                if (!std::isfinite(locomotion->move_speed_mps) || locomotion->move_speed_mps < 0.1F ||
                    locomotion->move_speed_mps > 20.F || !std::isfinite(locomotion->blend_seconds) ||
                    locomotion->blend_seconds < 0.025F || locomotion->blend_seconds > 2.F)
                    throw std::runtime_error("Locomotion speed or blend duration is out of bounds.");
                const auto optional_blend=[&](const char* name)->std::optional<float> {
                    if (!modes.contains(name)) return std::nullopt;
                    if (!modes.at(name).is_number())
                        throw std::runtime_error(std::string("Locomotion ")+name+" must be numeric.");
                    return modes.at(name).get<float>();
                };
                locomotion->transition_blend={optional_blend("idle_to_move_blend_seconds"),
                    optional_blend("move_to_idle_blend_seconds"),optional_blend("idle_to_move_phase")};
                if (!ValidLocomotionTransitionBlend(locomotion->transition_blend))
                    throw std::runtime_error("Locomotion transition blend seconds must be 0.025–2; entry phase must be [0,1).");
                const std::array labels{"idle","move","air"};
                for (std::size_t i = 0; i < labels.size(); ++i)
                    locomotion->clips[i] = ReadNativeMotion(project_path,modes.at(labels[i]),*result.character,gate);
                if(modes.contains("turn_positive")||modes.contains("turn_negative"))
                {
                    if(!result.character_binds_player || !modes.contains("turn_positive") || !modes.contains("turn_negative") ||
                        !placement.contains("locomotion_turn_drive"))
                        throw std::runtime_error("Turn step requires player turn drive and both signed directional clips.");
                    std::array turns{ReadNativeMotion(project_path,modes.at("turn_positive"),*result.character,gate),
                        ReadNativeMotion(project_path,modes.at("turn_negative"),*result.character,gate)};
                    if(turns[0].duration_seconds<.15F||turns[0].duration_seconds>.8F||
                        std::abs(turns[0].duration_seconds-turns[1].duration_seconds)>1e-6F)
                        throw std::runtime_error("Turn step clips require the same bounded one-shot duration (.15–.8s).");
                    locomotion->turn_steps=std::move(turns);
                }
                if (modes.contains("air_playback"))
                {
                    const auto& mode=modes.at("air_playback");
                    if (!mode.is_string() || (mode!="loop" && mode!="one_shot"))
                        throw std::runtime_error("Locomotion air_playback must be loop or one_shot.");
                    locomotion->air_one_shot=mode=="one_shot";
                }
                if (modes.contains("walk_cycle_meters"))
                {
                    const auto distance=modes.at("walk_cycle_meters").get<float>();
                    if (!(distance>=CharacterLocomotion::min_walk_cycle_meters &&
                        distance<=CharacterLocomotion::max_walk_cycle_meters))
                        throw std::runtime_error("Locomotion walk_cycle_meters must be between 0.25 and 8.");
                    locomotion->walk_cycle_meters=distance;
                }
                if (modes.contains("move_visual_root_y_curve"))
                {
                    const auto& keys=modes.at("move_visual_root_y_curve");
                    if (!keys.is_array() || keys.size()<2 || keys.size()>32)
                        throw std::runtime_error("Move visual root height curve expects 2–32 authored phase/height keys.");
                    for (const auto& key:keys)
                    {
                        if (!key.is_array() || key.size()!=2 || !key[0].is_number() || !key[1].is_number())
                            throw std::runtime_error("Move visual root height keys must be numeric [phase,meters].");
                        locomotion->move_visual_root_y_curve.push_back({key[0].get<float>(),key[1].get<float>()});
                    }
                    if (!ValidMoveVisualRootYCurve(locomotion->move_visual_root_y_curve))
                        throw std::runtime_error("Move visual root height curve requires increasing phase 0..1, periodic endpoints and bounded height.");
                }
                if (modes.contains("walk_support"))
                {
                    const auto& settings=modes.at("walk_support");
                    if ((!result.character_binds_player && !routed_surface_support) || !settings.is_object() || settings.size()!=2)
                        throw std::runtime_error("Walk support expects two authored chains on player locomotion or explicitly routed surface support.");
                    std::array<SupportSkinChain,2> chains;
                    std::array<NativeSupportSkin,2> validation;
                    for (std::size_t side=0;side<chains.size();++side)
                    {
                        const auto& source=settings.at(side==0 ? "left" : "right");
                        const auto& names=source.at("nodes");
                        const auto& phase=source.at("phase");
                        if (!source.is_object() || source.size()!=3U+static_cast<unsigned>(source.contains("contact_offset_m"))+static_cast<unsigned>(source.contains("max_knee_swivel_degrees"))+static_cast<unsigned>(source.contains("reproject_springs_on_publication"))+static_cast<unsigned>(source.contains("max_planted_slip_mps"))+static_cast<unsigned>(source.contains("max_support_edge_slip_mps"))+static_cast<unsigned>(source.contains("contact_pivot")) || !names.is_array() || names.size()!=3 ||
                            !phase.is_array() || phase.size()!=3)
                            throw std::runtime_error("Walk support needs three direct nodes, three phase values and max_correction_m.");
                        auto& chain=chains[side];
                        const auto& nodes=result.character->node_names;
                        for (std::size_t i=0;i<chain.nodes.size();++i)
                        {
                            const auto& name=names.at(i).get_ref<const std::string&>();
                            const auto found=std::ranges::find(nodes,name);
                            if (name.empty() || name.size()>256 || found==nodes.end() ||
                                std::find(std::next(found),nodes.end(),name)!=nodes.end())
                                throw std::runtime_error("Walk support node is missing or ambiguous.");
                            chain.nodes[i]=static_cast<std::uint32_t>(found-nodes.begin());
                        }
                        chain.window={phase.at(0).get<float>(),phase.at(1).get<float>(),phase.at(2).get<float>()};
                        chain.max_correction_m=source.at("max_correction_m").get<float>();
                        if (source.contains("contact_offset_m"))
                        {
                            const auto& offset=source.at("contact_offset_m");
                            if (!offset.is_array() || offset.size()!=3 || !std::ranges::all_of(offset,[](const auto& v) { return v.is_number(); }))
                                throw std::runtime_error("Walk support contact_offset_m expects numeric ankle-local XYZ.");
                            chain.contact_offset_m=ParsePosition(offset);
                        }
                        if(source.contains("contact_pivot"))
                        {
                            if(!result.character_binds_player||source.contains("contact_offset_m"))
                                throw std::runtime_error("Reviewed contact pivot is player-only and exclusive of the constant-offset contract.");
                            chain.contact_pivot=ParseReviewedSupportPivot(source.at("contact_pivot"),*result.character,chain.nodes[2],
                                modes.at("move").at("sha256").get<std::string>());
                        }
                        if (source.contains("max_knee_swivel_degrees"))
                        {
                            const auto& limit=source.at("max_knee_swivel_degrees");
                            if (!limit.is_number()) throw std::runtime_error("Knee swivel limit must be numeric.");
                            chain.max_knee_swivel_degrees=limit.get<float>();
                        }
                        if (source.contains("reproject_springs_on_publication"))
                        {
                            const auto& flag=source.at("reproject_springs_on_publication");
                            if (!flag.is_boolean()) throw std::runtime_error("Spring publication reprojection must be boolean.");
                            chain.reproject_springs_on_publication=flag.get<bool>();
                        }
                        if (source.contains("max_planted_slip_mps"))
                        {
                            const auto& slip=source.at("max_planted_slip_mps");
                            if (!slip.is_number()) throw std::runtime_error("Planted slip limit must be numeric.");
                            chain.max_planted_slip_mps=slip.get<float>();
                        }
                        if (source.contains("max_support_edge_slip_mps"))
                        {
                            const auto& slip=source.at("max_support_edge_slip_mps");
                            if (!slip.is_number()) throw std::runtime_error("Support edge slip limit must be numeric.");
                            chain.max_support_edge_slip_mps=slip.get<float>();
                        }
                        if (!validation[side].Bind(result.character->node_parents,chain,result.character_spring_roots))
                            throw std::runtime_error("Walk support has an invalid chain, phase window or correction limit.");
                    }
                    if(bool(chains[0].contact_pivot)!=bool(chains[1].contact_pivot))
                        throw std::runtime_error("Reviewed rolling contact requires both player foot contracts.");
                    if (!NativeSupportSkin::Disjoint(validation[0],validation[1]))
                        throw std::runtime_error("Walk support chains must not overlap.");
                    result.character_walk_support=chains;
                }
                if (modes.contains("reviewed_move_visual_root_x_curve"))
                {
                    const auto& profile=modes.at("reviewed_move_visual_root_x_curve");
                    // Reviewed model-space displacement, not an alternative
                    // player/root-motion controller. Both signed sole profiles
                    // must refer to the same Move; older or routed clips cannot opt in.
                    if (!result.character_binds_player || !result.character_walk_support ||
                        !(*result.character_walk_support)[0].contact_pivot ||
                        !(*result.character_walk_support)[1].contact_pivot ||
                        !locomotion->walk_cycle_meters || result.character_pose_hz!=12 ||
                        result.character_pose_hz_by_state ||
                        !profile.is_object() || profile.size()!=3U ||
                        !profile.at("version").is_number_integer() || profile.at("version")!=1 ||
                        !profile.at("move_sha256").is_string() ||
                        profile.at("move_sha256")!=modes.at("move").at("sha256") ||
                        !profile.at("keys").is_array() || profile.at("keys").size()!=17U)
                        throw std::runtime_error("Reviewed visual lateral root requires the exact Move, both rolling sole contracts, calibrated fixed 12Hz player and 17 keys.");
                    for (const auto& key:profile.at("keys"))
                    {
                        if (!key.is_array() || key.size()!=2U || !key[0].is_number() || !key[1].is_number())
                            throw std::runtime_error("Reviewed visual lateral root expects numeric [phase,meters].");
                        locomotion->reviewed_move_visual_root_x_curve.push_back({key[0].get<float>(),key[1].get<float>()});
                    }
                    if (!ValidReviewedMoveVisualRootXCurve(locomotion->reviewed_move_visual_root_x_curve,
                        locomotion->move_visual_root_y_curve))
                        throw std::runtime_error("Reviewed visual lateral root needs matching 17 phase height keys, periodic endpoints and at most 20mm model-X displacement.");
                }
                if (modes.contains("move_visual_swing_arc"))
                {
                    const auto& style=modes.at("move_visual_swing_arc");
                    if (!result.character_walk_support || !result.character_pose_hz ||
                        !style.is_object() || style.size()!=2U+unsigned(style.contains("backward_onset_degrees"))+unsigned(style.contains("backward_cap_degrees")) || !style.at("onset_degrees").is_number() ||
                        !style.at("cap_degrees").is_number())
                        throw std::runtime_error("Visual swing arc requires authored pose cadence and support chains with numeric onset/cap.");
                    VisualSwingArcStyle setting{style.at("onset_degrees").get<float>(),style.at("cap_degrees").get<float>()};
                    if(style.contains("backward_onset_degrees")||style.contains("backward_cap_degrees"))
                    {
                        if(!style.contains("backward_onset_degrees")||!style.contains("backward_cap_degrees")||
                           !style.at("backward_onset_degrees").is_number()||!style.at("backward_cap_degrees").is_number())
                            throw std::runtime_error("Backward visual swing arc requires numeric onset and cap together.");
                        setting.backward_onset_degrees=style.at("backward_onset_degrees").get<float>();
                        setting.backward_cap_degrees=style.at("backward_cap_degrees").get<float>();
                        if(setting.backward_onset_degrees<=0.F||setting.backward_cap_degrees<=0.F)
                            throw std::runtime_error("Backward visual swing arc enabled values must be positive.");
                    }
                    std::array<NativeVisualSwingArc,2> validation;
                    for (std::size_t side=0;side<2;++side)
                    {
                        const auto& chain=(*result.character_walk_support)[side];
                        if (!validation[side].Bind(result.character->node_parents,chain.nodes[0],chain.nodes[1],
                            result.character->faces_negative_z,setting))
                            throw std::runtime_error("Visual swing arc rig or angles invalid.");
                    }
                    if (!NativeVisualSwingArc::Disjoint(validation[0],validation[1]))
                        throw std::runtime_error("Visual swing arc thighs must share a pelvis and be disjoint.");
                    result.character_visual_swing_arc=setting;
                }
                result.character_locomotion = std::move(locomotion);
            }
            if(placement.contains("presentation_turn_rate_degrees_per_second"))
            {
                const auto& value=placement.at("presentation_turn_rate_degrees_per_second");
                if(!result.character_binds_player||!result.character_locomotion||!value.is_number()||
                   value<NativeHeadingTurn::min_rate_degrees||value>NativeHeadingTurn::max_rate_degrees)
                    throw std::runtime_error("Presentation turn rate needs player locomotion and a finite rate between 180 and 1800 degrees per second.");
                const auto rate=value.get<float>();
                if(!NativeHeadingTurn::ValidRate(rate))
                    throw std::runtime_error("Presentation turn rate is invalid.");
                result.character_turn_rate_degrees_per_second=rate;
            }
            if(placement.contains("locomotion_turn_drive"))
            {
                const auto& drive=placement.at("locomotion_turn_drive");
                if(!result.character_turn_rate_degrees_per_second || !result.character_binds_player ||
                    !result.character_locomotion || !drive.is_object() || drive.size()!=2 ||
                    !drive.contains("hold_angle_degrees") || !drive.contains("release_angle_degrees") ||
                    !drive.at("hold_angle_degrees").is_number() || !drive.at("release_angle_degrees").is_number())
                    throw std::runtime_error("Locomotion turn drive needs player locomotion, explicit turn rate and two numeric angle gates.");
                const NativePlayerTurnDriveProfile profile{*result.character_turn_rate_degrees_per_second,
                    drive.at("hold_angle_degrees").get<float>(),drive.at("release_angle_degrees").get<float>()};
                if(!profile.Valid())throw std::runtime_error("Locomotion turn drive hold/release angles are out of range.");
                result.character_turn_drive=profile;
            }
            if(result.character_pose_hz_by_state&&!result.character_locomotion)
                throw std::runtime_error("Per-state pose cadence requires native locomotion, not a standalone clip.");
            if(placement.contains("presentation_move_swing_refinement"))
            {
                const auto& value=placement.at("presentation_move_swing_refinement");
                if(!value.is_boolean())throw std::runtime_error("Move swing refinement requires a boolean.");
                result.character_move_swing_refinement=value.get<bool>();
                if(result.character_move_swing_refinement&&(!result.character_binds_player||
                    !result.character_pose_hz_by_state||(*result.character_pose_hz_by_state)[1]!=30||
                    !result.character_locomotion||!result.character_walk_support||
                    !result.character_locomotion->walk_cycle_meters))
                    throw std::runtime_error("Move swing refinement needs player locomotion, Move 30Hz, calibrated stride and both authored foot windows.");
            }
            if(placement.contains("presentation_stop_transition_refinement"))
            {
                const auto& value=placement.at("presentation_stop_transition_refinement");
                if(!value.is_boolean())throw std::runtime_error("Stop transition refinement requires a boolean.");
                result.character_stop_transition_refinement=value.get<bool>();
                if(result.character_stop_transition_refinement&&(!result.character_binds_player||
                    result.character_pose_hz_by_state!=std::optional{std::array<int,4>{12,30,24,30}}||
                    !result.character_locomotion||!result.character_walk_support||
                    !result.character_locomotion->walk_cycle_meters))
                    throw std::runtime_error("Stop transition refinement needs player locomotion, 12/30/24/30 state cadence, calibrated stride and both authored foot windows.");
            }
            if(placement.contains("presentation_stop_swing_clearance_m"))
            {
                const auto& value=placement.at("presentation_stop_swing_clearance_m");
                if(!value.is_number()||!NativeStopSwingClearance::ValidAmplitude(value.get<float>())||
                    !result.character_stop_transition_refinement||!result.character_binds_player||
                    !result.character_locomotion||!result.character_walk_support)
                    throw std::runtime_error("Stop swing clearance requires calibrated player stop refinement and 0.01–0.06 meters.");
                result.character_stop_swing_clearance_m=value.get<float>();
            }
            if(placement.contains("presentation_move_exposure_refinement"))
            {
                const auto& value=placement.at("presentation_move_exposure_refinement");
                if(!value.is_object()||value.size()!=1U+unsigned(value.contains("settled_windows"))||
                    !value.contains("startup")||!value.at("startup").is_boolean())
                    throw std::runtime_error("Move exposure refinement requires a startup boolean and optional two settled windows.");
                auto& profile=result.character_move_exposure_refinement;
                profile.startup=value.at("startup").get<bool>();
                if(value.contains("settled_windows"))
                {
                    const auto& windows=value.at("settled_windows");
                    if(!windows.is_array()||windows.size()!=2U)
                        throw std::runtime_error("Move settled refinement requires two authored phase windows.");
                    std::array<std::array<float,2>,2> parsed{};
                    for(unsigned i=0;i<2;++i)
                    {
                        const auto& range=windows.at(i);
                        if(!range.is_array()||range.size()!=2U||!range.at(0).is_number()||!range.at(1).is_number())
                            throw std::runtime_error("Move settled windows require two numeric bounds each.");
                        parsed[i]=range.get<std::array<float,2>>();
                    }
                    profile.settled_windows=parsed;
                }
                if(!ValidMoveExposureRefinement(profile)||
                    (profile.Enabled()&&(!result.character_binds_player||
                    result.character_pose_hz_by_state!=std::optional{std::array<int,4>{12,30,24,30}}||
                    !result.character_locomotion||!result.character_walk_support||
                    !result.character_locomotion->walk_cycle_meters)))
                    throw std::runtime_error("Move exposure refinement requires valid ordered phase windows, calibrated player and 12/30/24/30 cadence.");
            }
            if (placement.contains("presentation_art_pose_scale"))
            {
                const auto& profile=placement.at("presentation_art_pose_scale");
                if(!result.character_binds_player||!result.character_locomotion||!result.character_walk_support||
                    !result.character_locomotion->walk_cycle_meters||!profile.is_array()||profile.empty()||profile.size()>4||
                    result.character->garment_contacts.empty()||
                    !std::ranges::all_of(result.character->garment_contacts,[](const auto& g){return g.jolt_cloth;}))
                    throw std::runtime_error("Art pose scale needs authored player Move support and a physical garment.");
                auto node=[&](std::string_view name) -> std::uint32_t {
                    const auto& names=result.character->node_names;
                    const auto found=std::ranges::find(names,name);
                    if(found==names.end()||std::ranges::count(names,name)!=1)
                        throw std::runtime_error("Art pose needs unique named rig nodes.");
                    return static_cast<std::uint32_t>(found-names.begin());
                };
                std::set<std::uint32_t> protect(result.character_spring_roots.begin(),result.character_spring_roots.end());
                for(const auto& g:result.character->garment_contacts)
                {
                    protect.insert(g.pelvis);
                    for(const auto& thigh:g.thighs)protect.insert(thigh.begin(),thigh.end());
                    protect.insert(g.jolt_waist_follow_nodes.begin(),g.jolt_waist_follow_nodes.end());
                }
                for(const auto& foot:*result.character_walk_support)protect.insert(foot.nodes.begin(),foot.nodes.end());
                result.character_art_pose_protected_nodes.assign(protect.begin(),protect.end());
                for(const auto& value:profile)
                {
                    if(!value.is_object()||value.size()!=3||!value.contains("node")||!value.contains("interpolation")||!value.contains("keys"))
                        throw std::runtime_error("Art pose track requires node, interpolation and normalized keys.");
                    const auto name=value.at("node").get<std::string>();
                    // First accepted integration scope: named canonical forearm/hand
                    // branches; do not assume arbitrary rig nodes are safe.
                    if(name!="J_Bip_L_LowerArm"&&name!="J_Bip_R_LowerArm"&&name!="J_Bip_L_Hand"&&name!="J_Bip_R_Hand")
                        throw std::runtime_error("Art pose scale first scope is a canonical forearm or hand branch.");
                    ArtPoseScaleTrack track{};
                    track.node=node(name);
                    const auto interpolation=value.at("interpolation").get<std::string>();
                    if(interpolation=="hold")track.interpolation=ArtPoseScaleInterpolation::Hold;
                    else if(interpolation=="linear")track.interpolation=ArtPoseScaleInterpolation::Linear;
                    else throw std::runtime_error("Art pose interpolation must be hold or linear.");
                    const auto& keys=value.at("keys");
                    if(!keys.is_array()||keys.size()<2||keys.size()>256)
                        throw std::runtime_error("Art pose scale needs two to 256 bounded keys.");
                    for(const auto& key:keys)
                    {
                        if(!key.is_array()||key.size()!=4||!std::ranges::all_of(key,[](const auto& x){return x.is_number();}))
                            throw std::runtime_error("Art pose scale key is [phase,x,y,z].");
                        track.keys.push_back({key.at(0).get<float>(),{key.at(1).get<float>(),key.at(2).get<float>(),key.at(3).get<float>()}});
                    }
                    result.character_art_pose_scale.push_back(std::move(track));
                }
                NativeArtPoseScale preflight;
                if(!preflight.Bind(result.character->node_parents,result.character_art_pose_scale,result.character_art_pose_protected_nodes))
                    throw std::runtime_error("Art pose scale invalid key bounds, ordering, branch overlap or protected contact.");
            }
            if(placement.contains("presentation_art_pose_scale_guarded_retreat"))
            {
                const auto& value=placement.at("presentation_art_pose_scale_guarded_retreat");
                if(!value.is_boolean()||result.character_art_pose_scale.empty()||!result.character_binds_player)
                    throw std::runtime_error("Guarded artistic scale retreat needs an authored player art-pose scale profile.");
                result.character_art_pose_scale_guarded_retreat=value.get<bool>();
            }
            if (placement.contains("practice_hitstop"))
            {
                if (!result.character_binds_player || !result.character_locomotion)
                    throw std::runtime_error("Character practice_hitstop requires player-bound locomotion.");
                const auto& cue=placement.at("practice_hitstop");
                if (!cue.is_object() || cue.size()!=(cue.contains("impact_strength") ? 3U : 2U) ||
                    !cue.contains("target_center_meters") ||
                    !cue.contains("duration_ticks") || !cue.at("duration_ticks").is_number_integer())
                    throw std::runtime_error("Character practice_hitstop expects a target point and integer duration_ticks.");
                const auto ticks=cue.at("duration_ticks").get<double>();
                if (ticks<0 || ticks>ActorHitstop::max_ticks)
                    throw std::runtime_error("Character practice_hitstop duration is out of bounds.");
                const auto strength=cue.value("impact_strength",0.F);
                if (!std::isfinite(strength) || strength<0.F || strength>NativeImpactFrame::max_strength)
                    throw std::runtime_error("Character practice_hitstop impact_strength is out of bounds.");
                result.character_practice_hitstop=NativePracticeHitstop{
                    ParsePosition(cue.at("target_center_meters")),static_cast<unsigned>(ticks),strength};
            }
            if (placement.contains("sprint"))
            {
                if (!result.character_binds_player || !result.character_locomotion)
                    throw std::runtime_error("Character sprint requires player-bound locomotion.");
                const auto& sprint=placement.at("sprint");
                const auto duration=sprint.at("active_ticks"), recovery=sprint.at("recovery_ticks");
                if (!duration.is_number_integer() || duration.get<double>()<2 || duration.get<double>()>24 ||
                    !recovery.is_number_integer() || recovery.get<double>()<6 || recovery.get<double>()>180)
                    throw std::runtime_error("Character sprint timings must be bounded integer simulation ticks.");
                const NativeSprintProfile profile{duration.get<unsigned>(),recovery.get<unsigned>(),
                    sprint.at("speed_mps").get<float>()};
                NativeSprintBurst validator;
                if (!validator.Configure(profile)) throw std::runtime_error("Character sprint speed is outside supported bounds.");
                result.character_sprint=profile;
                if (sprint.contains("motion"))
                {
                    auto locomotion = std::make_shared<CharacterLocomotion>(*result.character_locomotion);
                    locomotion->sprint_clip = ReadNativeMotion(project_path,sprint.at("motion"),*result.character,gate);
                    result.character_locomotion = std::move(locomotion);
                }
                if (sprint.contains("ribbon"))
                {
                    try { result.character_sprint_ribbon=ReadSprintRibbon(sprint.at("ribbon"),*result.character); }
                    catch (const std::exception& ex)
                    {
                        throw std::runtime_error(std::string("Character sprint.ribbon: ")+ex.what());
                    }
                }
                if (sprint.contains("smear"))
                {
                    const auto& cue=sprint.at("smear");
                    NativeActionSmear effect;
                    effect.attachment_node=cue.at("node").get<std::string>();
                    effect.offset=ParsePosition(cue.at("offset_meters"));
                    effect.action={cue.at("duration_seconds").get<float>(),cue.at("min_speed_mps").get<float>(),
                        cue.at("shutter_seconds").get<float>(),cue.at("max_stretch_meters").get<float>(),
                        cue.at("teleport_meters").get<float>()};
                    NativeSmearAttachment attachment;
                    NativeMotionSmear gate;
                    if (effect.attachment_node.size()>256 ||
                        !std::ranges::all_of(effect.offset,[](float x){ return std::isfinite(x) && std::abs(x)<=2.F; }) ||
                        !attachment.Bind(*result.character,effect.attachment_node,effect.offset) ||
                        !gate.BeginAction(0.0,effect.action))
                        throw std::runtime_error("Character sprint.smear has an invalid attachment or action profile.");
                    result.character_sprint_smear=std::move(effect);
                }
            }
            const auto physical_garments=std::ranges::count(result.character->garment_contacts,true,&CharacterGarmentContact::jolt_cloth);
            if (physical_garments>1 || (physical_garments && ((!result.character_binds_player && !result.character_route_goal) || !result.character_locomotion)))
                throw std::runtime_error("Jolt garment requires one player or routed scene locomotion cloth.");
            if(std::ranges::any_of(result.character->garment_contacts,[](const auto& g){return g.jolt_follow_presented_pose;})&&
                (!result.character_binds_player||!result.character_locomotion||!result.character_walk_support))
                throw std::runtime_error("Presented cloth collision pose currently requires the supported player locomotion composition.");
            if (result.character_facial_presentation && result.character_facial_presentation->UsesMotionExpressions())
            {
                if (!result.character_binds_player || !result.character_locomotion)
                    throw std::runtime_error("Motion expressions require player-bound locomotion.");
                if (result.character_facial_presentation->motion_expressions[2] && !result.character_locomotion->sprint_clip)
                    throw std::runtime_error("Sprinting expression requires an authored Sprint clip.");
            }
    return true;
}

// Shared exact routed-peer post-binding ownership gate for saved scene actors.
// The inspector uses this too; no support-role validation is duplicated.
static void VerifyNativeRoutedActorSupport(const NativeActorBinding& b,bool routed,const std::string& support_sole_material,bool reviewed_physical=false)
{
    if(b.character_walk_support)
    {
        if(support_sole_material.empty()||!routed||!b.character_locomotion||!b.character_locomotion->walk_cycle_meters||
            !b.character_pose_hz||b.character_pose_hz_by_state||b.character_visual_swing_arc||
            !b.character_spring_roots.empty()||
            (!reviewed_physical&&std::ranges::any_of(b.character->garment_contacts,[](const auto& g){return g.jolt_cloth;}))||
            std::ranges::any_of(*b.character_walk_support,[](const auto& s){return s.reproject_springs_on_publication;}))
            throw std::runtime_error("Routed support requires a signed shoe, fixed exposure rate and stride; secondary physics and swing composition are not yet supported.");
        LocomotionSurfaceProbe probe;
        const auto& chains=*b.character_walk_support;
        const std::array<std::string_view,2> feet{b.character->node_names[chains[0].nodes[2]],b.character->node_names[chains[1].nodes[2]]};
        if(std::count_if(b.character->materials.begin(),b.character->materials.end(),
            [&](const auto& m){return m.name==support_sole_material;})!=1||
            !probe.Bind(*b.character,feet,support_sole_material))
            throw std::runtime_error("Routed support cannot identify distinct signed heel/toe surface markers.");
    }
    else if(!support_sole_material.empty())
    {
        throw std::runtime_error("Routed support sole material requires authored walk support.");
    }
}

struct NativeSceneFeatureBindingFactory
{
    static std::shared_ptr<const NativeSceneFeatureBinding> Make(std::shared_ptr<const SkinnedCharacter> asset,
        NativeGenericRigSemantics semantics,std::vector<NativeSceneFeatureBinding::Track> tracks,
        std::map<std::string,std::string> pins,std::string identity)
    {return std::shared_ptr<const NativeSceneFeatureBinding>(new NativeSceneFeatureBinding(std::move(asset),std::move(semantics),std::move(tracks),std::move(pins),std::move(identity)));}
};
namespace {
std::shared_ptr<const NativeSceneFeatureBinding> ValidateSceneFeatureBinding(const json& placement,
    const path& project,NativeActorBinding& actor,NativeProjectFileAccess* gate,std::string& error)
{
    FeatureKeys(placement,{"asset_manifest","asset_manifest_sha256","binding","position_meters","material_profile","scene_feature_motion"});
    FeatureRequire(placement.at("binding")=="scene","Scene feature requires explicit stationary scene binding");
    const auto& spec=placement.at("scene_feature_motion");
    FeatureKeys(spec,{"version","rig_semantics","features"});
    FeatureRequire(spec.at("version").is_number_integer()&&spec.at("version")==1,"Unsupported scene feature version");
    const auto& features=spec.at("features");
    FeatureRequire(features.is_array()&&!features.empty()&&features.size()<=3,"Scene feature requires one to three authored feature clips");
    SceneFeatureFiles files{project.parent_path(),gate,{}};
    const auto [manifest_path,manifest_raw]=files.Read(project,{{"path",placement.at("asset_manifest")},{"sha256",placement.at("asset_manifest_sha256")}},1024U*1024U);
    const auto manifest=FeatureStrict(manifest_raw);
    const auto& runtime=manifest.at("runtime");
    const auto [glb_path,glb_raw]=files.Read(manifest_path,{{"path",runtime.at("entry")},{"sha256",runtime.at("sha256")}},128U*1024U*1024U);
    FeatureRequire(!manifest.contains("camera_morph_guard"),"Scene feature camera morph guard is unsupported");
    const auto [material_path,material_raw]=files.Read(project,placement.at("material_profile"),8U*1024U*1024U);
    const auto material=FeatureStrict(material_raw);FeatureKeys(material,{"version","materials"});
    FeatureRequire(material.at("version").is_number_integer()&&material.at("version")==1&&material.at("materials").is_object(),"Scene feature exact generic material required");
    for(const auto& slot:material.at("materials")){
        FeatureKeys(slot,{"semantic"});FeatureRequire(slot.at("semantic")=="Generic","Scene feature requires generic opaque materials");
    }
    // Reuse real existing ordinary binding importer with exact manifest pin.
    // The asset/material bytes consumed there must match the above checked pins.
    auto normalized=placement;normalized.erase("scene_feature_motion");normalized.erase("asset_manifest_sha256");
    if(!LoadCharacterBinding(normalized,project,actor,false,error,gate,false,&placement.at("asset_manifest_sha256")))throw std::runtime_error(error);
    FeatureRequire(actor.character&&!actor.character_binds_player&&!actor.character_motion&&!actor.character_locomotion&&
        !actor.character_route_goal&&!actor.character_walk_support&&actor.character_spring_roots.empty()&&
        !actor.character_facial_presentation&&actor.character_identity_sha256.empty()&&
        actor.character_runtime_sha256==runtime.at("sha256").get_ref<const std::string&>()&&
        actor.character_material_sha256==placement.at("material_profile").at("sha256").get_ref<const std::string&>(),
        "Scene feature actual display-only asset binding mismatch");
    const auto [wrapper_path,wrapper_raw]=files.Read(project,spec.at("rig_semantics"),64U*1024U);
    auto wrapper=FeatureStrict(wrapper_raw);FeatureKeys(wrapper,{"version","asset_sha256","plan"});
    FeatureRequire(wrapper.at("version").is_number_integer()&&wrapper.at("version")==1&&wrapper.at("asset_sha256")==actor.character_runtime_sha256,
        "Scene feature semantic wrapper asset identity mismatch");
    const auto [plan_path,plan_raw]=files.Read(wrapper_path,wrapper.at("plan"),1024U*1024U);
    auto semantic=InspectNativeGenericRigSemantics(*actor.character,plan_raw,error);
    FeatureRequire(semantic.has_value(),error);
    // Existing semantic validator permits only zero-default neutral position targets; no active morph binding is accepted here.
    FeatureRequire(std::ranges::all_of(actor.character->materials,[](const auto& m){return !m.camera_correction;}),"Scene feature active camera corrections unsupported");
    std::vector<NativeSceneFeatureBinding::Track> tracks;
    std::set<std::uint32_t> occupied;std::set<std::string> groups,motions;
    for(const auto& row:features){
        FeatureKeys(row,{"group","motion","rate","initial_seconds"});
        const auto id=row.at("group").get<std::string>();
        FeatureRequire(groups.insert(id).second&&row.at("rate").is_number()&&row.at("initial_seconds").is_number(),"Scene feature distinct groups and numeric clocks required");
        const auto [file,raw]=files.Read(project,row.at("motion"),64U*1024U*1024U);
        const auto hash=FeatureHash(raw);
        FeatureRequire(motions.insert(hash).second,"Scene feature duplicate motion digest");
        const auto motion=FeatureStrict(raw);FeatureKeys(motion,{"version","duration_seconds","tracks"});
        FeatureRequire(motion.at("version").is_number_integer()&&motion.at("version")==1&&motion.at("duration_seconds").is_number()&&motion.at("tracks").is_array(),"Scene feature exact authored precision clip required");
        for(const auto& t:motion.at("tracks"))FeatureKeys(t,{"node","rotation_xyzw"});
        auto clip=DecodeNativeMotionV1(motion,*actor.character);
        ValidateNativeGenericFeatureTracks(*actor.character,*semantic,id,clip,occupied);
        const double rate=row.at("rate").get<double>(),initial=row.at("initial_seconds").get<double>();
        FeatureRequire(std::isfinite(rate)&&rate>=0&&rate<=4&&std::isfinite(initial)&&initial>=0&&initial<=clip.duration_seconds,"Scene feature clock outside bounded duration/rate");
        tracks.push_back({id,hash,static_cast<float>(rate),static_cast<float>(initial),std::move(clip)});
    }
    std::ranges::sort(tracks,{},&NativeSceneFeatureBinding::Track::group);
    auto source=placement;source.erase("position_meters");
    const auto fingerprint=FeatureHash(json{{"binding",source},{"dependencies",files.pins}}.dump());
    return NativeSceneFeatureBindingFactory::Make(actor.character,std::move(*semantic),std::move(tracks),std::move(files.pins),fingerprint);
}
std::size_t SceneFeatureMemberCount(const json& j)
{
    std::size_t n=0;
    if(j.is_object()){n=j.contains("scene_feature_motion");for(const auto& x:j)n+=SceneFeatureMemberCount(x);}
    else if(j.is_array())for(const auto& x:j)n+=SceneFeatureMemberCount(x);
    return n;
}
}
// Selected asset dependency inspection uses this same decoder on a saved
// actor placement. It does not perform descriptor publication or scene edits.
bool fate::asset_inspection_detail::VerifySavedActorBinding(const std::filesystem::path& project,std::string_view placement_json,
    bool has_player_spawn,bool additional,std::string_view support_sole_material,NativeProjectFileAccess& gate,std::string& error,
    std::shared_ptr<const SkinnedCharacter>* inspected_character)
{
    if(inspected_character)inspected_character->reset();
    try
    {
        std::size_t observed_features=0;
        const auto placement=nlohmann::json::parse(placement_json,[&](int,json::parse_event_t event,json& value){
            if(event==json::parse_event_t::key&&value=="scene_feature_motion")++observed_features;
            return true;
        });
        if(observed_features){
            (void)FeatureStrict(placement_json);
            FeatureRequire(additional&&support_sole_material.empty()&&observed_features==1&&SceneFeatureMemberCount(placement)==1&&placement.contains("scene_feature_motion"),
                "Scene feature only supports stationary additional scene actor");
            SceneFeatureClosure scope(project,&gate);NativeActorBinding binding;
            auto owner=ValidateSceneFeatureBinding(placement,project,binding,&scope,error);
            FeatureRequire(owner&&owner->MatchesAsset(binding.character),"Scene feature asset inspection owner mismatch");
            scope.Complete();
            if(inspected_character)*inspected_character=binding.character;
            return true;
        }
        const bool routed=placement.contains("route_goal_meters");
        if(additional&&placement.value("binding",std::string("scene"))!="scene")
            throw std::runtime_error("Additional actor must be scene-bound, not a second player.");
        NativeActorBinding binding;
        if(!LoadCharacterBinding(placement,project,binding,has_player_spawn,error,&gate,additional&&routed&&!support_sole_material.empty())||!binding.character)return false;
        if(additional)VerifyNativeRoutedActorSupport(binding,routed,std::string(support_sole_material));
        if(inspected_character)*inspected_character=binding.character;
        return true;
    }
    catch(const std::exception& e){error=e.what();return false;}
}

static std::optional<NativeProject> LoadNativeProjectImpl(const char* input,std::string& error,NativeProjectSource* source,
    NativeProjectFileAccess* gate,bool allow_empty = false,const std::string* proposed_project = nullptr,
    const std::string* proposed_recipe = nullptr,bool audit_v2=false,
    std::optional<NativeSceneFeatureAudit>* feature_audit=nullptr)
{
    try
    {
        const auto project_path = std::filesystem::absolute(std::filesystem::u8path(input));
        // The feature profile must originate in an actual bounded owner-local
        // Project bootstrap. Preserve legacy explicit descriptor loading for
        // non-feature V1 files which cannot use this Linux custody profile;
        // a feature key in that fallback is refused before any dependencies.
        bool bounded_feature_bootstrap=false;
        std::string project_bytes;
        if(proposed_project)project_bytes=*proposed_project;
        else{
            bool eligible=false;
            try{FeatureLocalDirectory(project_path.parent_path());(void)FeatureLocalFile(project_path,1024U*1024U);eligible=true;}
            catch(const std::exception&){}
            if(eligible){
                if(gate)gate->BeforeRead(project_path);
                project_bytes=ReadOwnerLocalSceneFeatureBytes(project_path,1024U*1024U);
                if(gate)gate->AfterRead(project_path,project_bytes);
                bounded_feature_bootstrap=true;
            }else project_bytes=ReadSource(project_path,gate);
        }
        // Preserve legacy parsing/error behavior without a second full DOM.
        // The callback also sees keys shadowed by duplicate JSON members.
        std::size_t seen_features=0;
        const auto project = [&]{
            try{return json::parse(project_bytes,[&](int,json::parse_event_t event,json& value){
                if(event==json::parse_event_t::key&&value=="scene_feature_motion")++seen_features;
                return true;
            });}catch(const json::exception& ex){throw std::runtime_error(project_path.string()+": "+ex.what());}
        }();
        std::unique_ptr<SceneFeatureClosure> product_feature_scope;
        if(seen_features||feature_audit){
            FeatureRequire(project_bytes.size()<=1024U*1024U,"Scene feature Project byte budget");
            (void)FeatureStrict(project_bytes);
            FeatureRequire(seen_features==1&&SceneFeatureMemberCount(project)==1&&!audit_v2&&project.at("version").is_number_integer()&&project.at("version")==1,"Scene feature requires exactly one ordinary V1 additional actor");
            FeatureRequire(project.contains("additional_actors")&&project.at("additional_actors").is_array()&&project.at("additional_actors").size()==1&&
                project.at("additional_actors").at(0).at("character").contains("scene_feature_motion"),"Scene feature is only supported on one additional scene actor");
            if(!feature_audit){
                FeatureRequire(proposed_project||bounded_feature_bootstrap,"Scene feature requires bounded owner-local Project bootstrap");
                FeatureLocalDirectory(project_path.parent_path());
                (void)FeatureLocalFile(project_path,1024U*1024U);
                if(!proposed_project)FeatureRequire(ReadOwnerLocalSceneFeatureBytes(project_path,1024U*1024U)==project_bytes,"Scene feature Project changed during loading");
                product_feature_scope=std::make_unique<SceneFeatureClosure>(project_path,gate);
                gate=product_feature_scope.get();
            }
        }
        std::shared_ptr<const NativeSceneFeatureBinding> validated_feature;
        std::string feature_actor;
        bool precision_v2=false,physical_v2=false,bounded_physical_v2=false;
#ifdef FATE_NATIVE_PROJECT_V2_AUDIT
        if(audit_v2){
            const auto profile=V2Schema(project);
            precision_v2=profile==V2AuditProfile::AuthoredPrecisionSceneClip||profile==V2AuditProfile::GenericRigCreatorPreview;
            bounded_physical_v2=profile==V2AuditProfile::HumanoidRoutedPhysicalCpuBounded;
            physical_v2=profile==V2AuditProfile::HumanoidRoutedPhysical||bounded_physical_v2;
        }else
#endif
        RequireVersionOne(project, "Fate Project");
        const auto recipe_path = Resolve(project_path, project.at("recipe").get<std::string>());
        const auto recipe_bytes = proposed_recipe ? *proposed_recipe : ReadSource(recipe_path,gate);
        const auto recipe = ParseRecipeWithDoorAudioGuard(recipe_bytes, recipe_path);
        RequireVersionOne(recipe, "Recipe");
#ifdef FATE_NATIVE_PROJECT_V2_AUDIT
        if(physical_v2){V2PhysicalRecipe(recipe,project);
            if(bounded_physical_v2)V2Need(recipe.at("steps").empty(),"V2 bounded physical CPU profile requires doorless Recipe");}
        else if(precision_v2){
            V2Keys(recipe,{"version","id","steps"},{"name"});
            V2Need(recipe.at("steps").is_array()&&recipe.at("steps").empty(),"V2 precision requires an empty standalone scene Recipe");
        }else if(audit_v2){
            // Initial profile only permits the established basic scene/Brick
            // composition, not newer camera/identity editor/trigger features.
            V2Keys(recipe,{"version","id","steps","player_spawn_meters"},{"name","player_spawn_facing_degrees"});
            V2Need(V2Vector(recipe.at("player_spawn_meters"))==V2Vector(project.at("character").at("position_meters")),
                "V2 player placement must equal Recipe spawn");
            V2Need(recipe.at("steps").is_array(),"V2 Recipe requires steps array");
            for(const auto& step:recipe.at("steps")){
                V2Keys(step,{"brick","position_meters","params"});
                V2Need(step.at("brick")=="door","V2 initial profile supports basic Door Brick only");
                (void)V2Vector(step.at("position_meters"));
                V2Keys(step.at("params"),{},{"locked"});
            }
        }
#endif
        const auto lockfile_path = Resolve(project_path, project.at("brick_lockfile").get<std::string>());
        const auto lockfile = ReadJson(lockfile_path,gate);
        RequireVersionOne(lockfile, "Brick lockfile");
#ifdef FATE_NATIVE_PROJECT_V2_AUDIT
        if(physical_v2)V2Keys(lockfile,{"version","packages"});
        if(precision_v2){
            V2Keys(lockfile,{"version","packages"});
            V2Need(lockfile.at("packages").is_array()&&lockfile.at("packages").empty(),"V2 precision requires an empty Brick lock");
        }
#endif
        if (!recipe.at("steps").is_array() || !lockfile.at("packages").is_array())
        {
            throw std::runtime_error("expected Recipe steps and locked packages arrays");
        }

        NativeProject result;
        result.recipe_id = recipe.at("id").get<std::string>();
        result.recipe_sha256 = picosha2::hash256_hex_string(recipe_bytes.begin(),recipe_bytes.end());
        if (project.contains("anime_ramp_profile"))
        {
            const auto ramp=Resolve(project_path,project.at("anime_ramp_profile").get<std::string>());
            result.anime_ramp=gate ? ParseAnimeRampProfile(ReadSource(ramp,gate),ramp) : ReadAnimeRampProfile(ramp);
        }
        if (project.contains("fidelity"))
        {
            const auto& group = project.at("fidelity");
            const auto& presets = group.at("presets");
            const auto default_id = group.at("default").get<std::string>();
            if (!presets.is_array() || presets.empty() || presets.size() > 16)
                throw std::runtime_error("Expected one to sixteen fidelity presets.");
            for (const auto& ref : presets)
            {
                const auto file = Resolve(project_path,ref.at("path").get<std::string>());
                const auto preset = ParseSource(ReadVerified(file,ref.at("sha256"),1024U*1024U,
                    "Fidelity preset",gate),file);
                RequireVersionOne(preset,"Fidelity preset");
#ifdef FATE_NATIVE_PROJECT_V2_AUDIT
                if(physical_v2)V2PhysicalFidelity(preset);
#endif
                const auto& flags = preset.at("features");
                const auto ramp_file = Resolve(file,preset.at("ramp").get<std::string>());
                auto ramp = ParseAnimeRampProfile(ReadVerified(ramp_file,preset.at("ramp_sha256"),
                    1024U*1024U,"Fidelity ramp",gate),ramp_file);
                NativeFidelityProfile profile{preset.at("id").get<std::string>(),
                    preset.at("label").get<std::string>(),std::move(ramp),ParsePosition(preset.at("key_light")),
                    flags.at("outline").get<bool>(),flags.at("eye").get<bool>(),
                    flags.at("hair").get<bool>(),flags.at("face").get<bool>(),{},
                    ref.at("sha256").get<std::string>(),preset.at("ramp_sha256").get<std::string>()};
                if (preset.contains("face_key")) profile.face_key=ParseNativeFaceKey(preset.at("face_key"));
                if (preset.contains("actor_key_light"))
                {
                    const auto direction=ParsePosition(preset.at("actor_key_light"));
                    const auto length=std::hypot(direction[0],direction[1],direction[2]);
                    if (!std::isfinite(length) || length<0.001F)
                        throw std::runtime_error("Native Fidelity actor key light must have a finite nonzero direction.");
                    profile.actor_key_light=direction;
                }
                if (preset.contains("actor_key_space"))
                {
                    if (!profile.actor_key_light)
                        throw std::runtime_error("Fidelity actor_key_space requires an independent actor_key_light.");
                    profile.actor_key_space=ParseActorKeySpace(preset.at("actor_key_space").get<std::string>());
                }
                if (preset.contains("actor_shadow_tint_linear"))
                {
                    const auto tint=ParsePosition(preset.at("actor_shadow_tint_linear"));
                    if (!std::ranges::all_of(tint,[](float v) { return std::isfinite(v) && v>=0.F && v<=2.F; }))
                        throw std::runtime_error("Fidelity actor shadow tint must have finite linear RGB multipliers in [0,2].");
                    profile.actor_shadow_tint_linear=tint;
                }
                if(preset.contains("actor_exposure_linear"))
                {
                    const auto exposure=ParsePosition(preset.at("actor_exposure_linear"));
                    if(!std::ranges::all_of(exposure,[](float v){return std::isfinite(v)&&v>=0.F&&v<=2.F;}))
                        throw std::runtime_error("Invalid Fidelity character exposure.");
                    profile.actor_exposure_linear=exposure;
                }
                if (preset.contains("actor_moods"))
                {
                    const auto& moods=preset.at("actor_moods");
                    if (!moods.is_array() || moods.empty() || moods.size()>12)
                        throw std::runtime_error("Fidelity actor_moods must have one to twelve entries.");
                    for (const auto& mood : moods)
                    {
                        NativeActorMood entry{mood.at("id").get<std::string>(),mood.at("label").get<std::string>(),
                            ParsePosition(mood.at("key")),ParseActorKeySpace(mood.at("key_space").get<std::string>()),
                            ParsePosition(mood.at("shadow_tint_linear"))};
                        const auto length=std::hypot(entry.key[0],entry.key[1],entry.key[2]);
                        const auto id_char=[](char c) { return (c>='a' && c<='z') || (c>='0' && c<='9') || c=='-'; };
                        if (mood.contains("face_key")) entry.face_key=ParseNativeFaceKey(mood.at("face_key"));
                        entry.exposure_linear=profile.actor_exposure_linear;
                        if(mood.contains("exposure_linear"))entry.exposure_linear=ParsePosition(mood.at("exposure_linear"));
                        if(!std::ranges::all_of(entry.exposure_linear,[](float v){return std::isfinite(v)&&v>=0.F&&v<=2.F;}))
                            throw std::runtime_error("Invalid Fidelity character mood exposure.");
                        if (mood.size()!=5U+unsigned(entry.face_key.has_value())+unsigned(mood.contains("exposure_linear")) || entry.id.empty() || entry.id=="base" || entry.id.size()>32 || entry.label.empty() ||
                            entry.label.size()>100 || !std::ranges::all_of(entry.id,id_char) ||
                            !std::isfinite(length) || length<0.001F ||
                            !std::ranges::all_of(entry.shadow_tint_linear,[](float v) { return std::isfinite(v) && v>=0.F && v<=2.F; }) ||
                            std::ranges::find(profile.actor_moods,entry.id,&NativeActorMood::id)!=profile.actor_moods.end())
                            throw std::runtime_error("Invalid or duplicate Fidelity character mood.");
                        profile.actor_moods.push_back(std::move(entry));
                    }
                }
                if (preset.contains("scene_moods"))
                {
                    const auto& moods=preset.at("scene_moods");
                    if (!moods.is_object() || moods.empty() || moods.size()>profile.actor_moods.size())
                        throw std::runtime_error("Fidelity scene_moods must be a nonempty object keyed by declared actor moods.");
                    const auto vector=[](const json& v) {
                        if (!v.is_array() || v.size()!=3 || !std::ranges::all_of(v,[](const auto& x){return x.is_number();}))
                            throw std::runtime_error("Fidelity scene mood requires numeric vector components.");
                        return ParsePosition(v);
                    };
                    for (const auto& [id,spec] : moods.items())
                    {
                        if (std::ranges::find(profile.actor_moods,id,&NativeActorMood::id)==profile.actor_moods.end() ||
                            !spec.is_object() || spec.size()!=4 || !spec.contains("key") || !spec.contains("environment_tint_linear") ||
                            !spec.contains("sky_tint_linear") || !spec.contains("shadows"))
                            throw std::runtime_error("Unknown or malformed Fidelity scene mood.");
                        NativeSceneMood entry{id,vector(spec.at("key")),vector(spec.at("environment_tint_linear")),
                            vector(spec.at("sky_tint_linear")),ParseSceneShadowStyle(spec.at("shadows"))};
                        if (!entry.Valid()) throw std::runtime_error("Invalid Fidelity scene mood parameters.");
                        profile.scene_moods.push_back(std::move(entry));
                    }
                }
                if (preset.contains("viewport_samples"))
                {
                    const auto& samples = preset.at("viewport_samples");
                    if (!samples.is_number_integer() || (samples!=1 && samples!=4))
                        throw std::runtime_error("Native viewport samples must be 1 or 4.");
                    profile.viewport_samples = samples.get<unsigned>();
                }
                if (preset.contains("runtime_supersample"))
                {
                    const auto& enabled=preset.at("runtime_supersample");
                    if (!enabled.is_boolean() || (enabled.get<bool>() && profile.viewport_samples!=1))
                        throw std::runtime_error("Runtime supersampling requires a boolean and single-sample depth.");
                    profile.runtime_supersample=enabled.get<bool>();
                }
                if (preset.contains("scene_shadows"))
                {
                    const auto& spec=preset.at("scene_shadows");
                    profile.scene_shadows=ParseSceneShadowStyle(spec);
                }
                if (preset.contains("actor_outline"))
                {
                    const auto& outline = preset.at("actor_outline");
                    const auto width = [&](const char* role) {
                        const auto value = outline.at(role).get<float>();
                        if (!std::isfinite(value) || value < 0.F || value > 6.F)
                            throw std::runtime_error("Actor outline width must be 0 to 6 target pixels.");
                        return value;
                    };
                    profile.actor_outline = {width("shadow_pixels"),width("lit_pixels"),
                        ParsePosition(outline.at("linear_ink"))};
                    if (!std::ranges::all_of(profile.actor_outline.linear_ink,
                            [](float value){ return value >= 0.F && value <= 1.F; }))
                        throw std::runtime_error("Actor outline linear RGB must be in the unit range.");
                }
                const auto length = std::hypot(profile.key_light[0],profile.key_light[1],profile.key_light[2]);
                if (profile.id.empty() || profile.label.empty() || !std::isfinite(length) || length < 0.001F ||
                    std::ranges::find(result.fidelity_profiles,profile.id,&NativeFidelityProfile::id) != result.fidelity_profiles.end())
                    throw std::runtime_error("Ambiguous or invalid native fidelity preset.");
                if (profile.id == default_id) result.active_fidelity = result.fidelity_profiles.size();
                result.fidelity_profiles.push_back(std::move(profile));
            }
            if (!result.active_fidelity) throw std::runtime_error("Default fidelity preset is not declared.");
        }
        if (recipe.contains("scene_key_light_overrides"))
        {
            const auto& overrides=recipe.at("scene_key_light_overrides");
            if (!overrides.is_object() || overrides.size()>result.fidelity_profiles.size())
                throw std::runtime_error("Invalid Recipe scene key light overrides.");
            for (const auto& [id,value] : overrides.items())
            {
                const auto profile=std::ranges::find(result.fidelity_profiles,id,&NativeFidelityProfile::id);
                const auto direction=ParsePosition(value);
                const auto length=std::hypot(direction[0],direction[1],direction[2]);
                if (profile==result.fidelity_profiles.end() || !std::isfinite(length) || length<0.001F)
                    throw std::runtime_error("Unknown Fidelity preset or invalid Recipe scene key light.");
                profile->scene_key_light_override=direction;
                result.scene_key_light_overrides.emplace(id,direction);
            }
        }
        if (recipe.contains("scene_shadow_overrides"))
        {
            const auto& overrides=recipe.at("scene_shadow_overrides");
            if (!overrides.is_object() || overrides.size()>result.fidelity_profiles.size())
                throw std::runtime_error("Invalid Recipe scene shadow overrides.");
            for (const auto& [id,value] : overrides.items())
            {
                const auto profile=std::ranges::find(result.fidelity_profiles,id,&NativeFidelityProfile::id);
                if (profile==result.fidelity_profiles.end())
                    throw std::runtime_error("Unknown Fidelity preset for Recipe scene shadow override.");
                const auto style=ParseSceneShadowStyle(value);
                profile->scene_shadow_override=style;
                result.scene_shadow_overrides.emplace(id,style);
            }
        }
        for (const auto& profile:result.fidelity_profiles)
        {
            if(profile.face_key)result.signed_face_keys[profile.id]["base"]=*profile.face_key;
            for(const auto& mood:profile.actor_moods)if(mood.face_key)result.signed_face_keys[profile.id][mood.id]=*mood.face_key;
        }
        if (recipe.contains("face_key_overrides"))
        {
            const auto& overrides=recipe.at("face_key_overrides");
            if(!overrides.is_object() || overrides.empty() || overrides.size()>result.fidelity_profiles.size())
                throw std::runtime_error("Invalid Recipe face key overrides.");
            for(const auto& [id,settings]:overrides.items())
            {
                const auto profile=std::ranges::find(result.fidelity_profiles,id,&NativeFidelityProfile::id);
                if(profile==result.fidelity_profiles.end() || !profile->face || !settings.is_object() ||
                    settings.empty() || settings.size()>profile->actor_moods.size()+1)
                    throw std::runtime_error("Unknown face-enabled Fidelity or invalid Recipe face key settings.");
                for(const auto& [mood_id,value]:settings.items())
                {
                    const auto key=ParseNativeFaceKey(value);
                    if(mood_id=="base")profile->face_key=key;
                    else
                    {
                        const auto mood=std::ranges::find(profile->actor_moods,mood_id,&NativeActorMood::id);
                        if(mood==profile->actor_moods.end())throw std::runtime_error("Unknown Recipe face-key mood.");
                        mood->face_key=key;
                    }
                    result.face_key_overrides[id][mood_id]=key;
                }
            }
        }
        if (recipe.contains("actor_key_light_overrides"))
        {
            const auto& overrides = recipe.at("actor_key_light_overrides");
            if (!overrides.is_object() || overrides.size() > result.fidelity_profiles.size())
                throw std::runtime_error("Invalid Recipe actor key light overrides.");
            for (const auto& [id, value] : overrides.items())
            {
                const auto profile = std::ranges::find(result.fidelity_profiles,id,&NativeFidelityProfile::id);
                std::optional<ActorKeySpace> space;
                if (value.is_object())
                {
                    if (value.size()!=2 || !value.contains("direction") || !value.contains("space"))
                        throw std::runtime_error("Recipe character key object must contain only direction and space.");
                    space=ParseActorKeySpace(value.at("space").get<std::string>());
                }
                const auto direction = ParsePosition(space ? value.at("direction") : value);
                const auto length = std::hypot(direction[0],direction[1],direction[2]);
                if (profile == result.fidelity_profiles.end() || !std::isfinite(length) || length < 0.001F)
                    throw std::runtime_error("Unknown Fidelity preset or invalid Recipe actor key light.");
                profile->actor_key_light = direction;
                if (space) profile->actor_key_space=*space;
                result.actor_key_light_overrides.emplace(id,NativeActorKeyOverride{direction,space});
            }
        }
        if (recipe.contains("scene_wind_acceleration_mps2"))
        {
            const auto& value=recipe.at("scene_wind_acceleration_mps2");
            if(!value.is_array()||value.size()!=3||!std::ranges::all_of(value,[](const auto& x){return x.is_number();}))
                throw std::runtime_error("Recipe scene wind must contain three finite numeric world acceleration components.");
            const auto wind=ParsePosition(value);
            if(!fate::npr::ValidSceneWind(wind))throw std::runtime_error("Recipe scene wind acceleration exceeds 4 m/s2.");
            result.scene_wind_acceleration=wind;
        }
        if (recipe.contains("player_spawn_meters"))
        {
            result.player_spawn = ParsePosition(recipe.at("player_spawn_meters"));
        }
        if (recipe.contains("player_spawn_facing_degrees"))
        {
            const auto& facing=recipe.at("player_spawn_facing_degrees");
            if (!result.player_spawn || !facing.is_number())
                throw std::runtime_error("Recipe player_spawn_facing_degrees requires a player spawn and numeric heading.");
            const auto degrees=facing.get<double>();
            if (!std::isfinite(degrees) || degrees < -180. || degrees > 180.)
                throw std::runtime_error("Recipe player_spawn_facing_degrees must be in -180..180.");
            result.player_spawn_facing_degrees=static_cast<float>(degrees);
        }
        if (recipe.contains("follow_camera"))
        {
            const auto& lens=recipe.at("follow_camera");
            if (!result.player_spawn || !lens.is_object() ||
                lens.size()!=3U+static_cast<unsigned>(lens.contains("face_focus_height_meters"))+
                    static_cast<unsigned>(lens.contains("body_framing"))+
                    static_cast<unsigned>(lens.contains("avoid_peer_obstruction")) ||
                !lens.contains("yaw_degrees") || !lens.contains("pitch_degrees") || !lens.contains("boom_meters") ||
                !lens.at("yaw_degrees").is_number() || !lens.at("pitch_degrees").is_number() ||
                !lens.at("boom_meters").is_number() ||
                (lens.contains("face_focus_height_meters") && !lens.at("face_focus_height_meters").is_number()) ||
                (lens.contains("avoid_peer_obstruction") && !lens.at("avoid_peer_obstruction").is_boolean()))
                throw std::runtime_error("Recipe follow_camera needs a player spawn and three numeric lens settings, plus optional face focus height and body framing.");
            FollowCameraSettings settings{lens.at("yaw_degrees").get<float>(),
                lens.at("pitch_degrees").get<float>(),lens.at("boom_meters").get<float>(),
                lens.value("face_focus_height_meters",FollowCameraSettings::default_face_focus_height)};
            if (lens.contains("body_framing"))
            {
                const auto& body=lens.at("body_framing");
                if (!body.is_object() || body.size()!=2U || !body.contains("focus_height_meters") ||
                    !body.contains("lead_meters") || !body.at("focus_height_meters").is_number() ||
                    !body.at("lead_meters").is_number())
                    throw std::runtime_error("Recipe body_framing needs numeric focus height and lead.");
                settings.body_framing=FollowCameraSettings::BodyFraming{
                    body.at("focus_height_meters").get<float>(),body.at("lead_meters").get<float>()};
            }
            settings.avoid_peer_obstruction=lens.value("avoid_peer_obstruction",false);
            if (!settings.Valid()) throw std::runtime_error("Recipe follow_camera settings outside supported bounds.");
            result.follow_camera=settings;
        }
        std::set<std::string> trigger_ids, instance_ids;
        for (const auto& step : recipe.at("steps"))
        {
            auto brick=LoadBrick(step,lockfile.at("packages"),lockfile_path,project_path,gate);
            if(brick.door_audio&&std::ranges::count_if(result.bricks,[](const auto& b){return b.door_audio.has_value();})>=NativeDoorAudioCue::max_bound_doors)
                throw std::runtime_error("Door audio exceeds the bounded number of custom cues.");
            if(brick.trigger_zone&&(!result.player_spawn||result.empty_scene||
                !trigger_ids.insert(brick.trigger_zone->instance_id).second||trigger_ids.size()>64))
                throw std::runtime_error("Trigger zones require a player spawn, at most 64 unique IDs, and a scene.");
            const auto id=brick.trigger_zone?brick.trigger_zone->instance_id:brick.door_instance_id;
            if(!id.empty()&&!instance_ids.insert(id).second)
                throw std::runtime_error("Duplicate explicit Recipe Brick instance_id: "+id);
            result.bricks.push_back(std::move(brick));
        }
        // Same event_links container and from/to endpoint vocabulary as the
        // existing Recipe graph validator. Native supports only this acyclic,
        // explicit TriggerZone edge -> Door Interact subset.
        if(recipe.contains("params")&&recipe.at("params").is_object()&&recipe.at("params").contains("event_links"))
        {
            const auto& links=recipe.at("params").at("event_links");
            if(!links.is_array()||links.size()>128)
                throw std::runtime_error("Recipe params.event_links must be a bounded array");
            for(const auto& link:links)
            {
                if(!link.is_object()||link.size()!=4||!link.contains("from")||!link.contains("to")||
                    !link.contains("event")||!link.contains("action")||link.at("action")!="Interact")
                    throw std::runtime_error("Unsupported native Recipe event link");
                const auto from=link.at("from").get<std::string>(),to=link.at("to").get<std::string>();
                auto source=std::ranges::find_if(result.bricks,[&](const auto& b){
                    return b.trigger_zone&&b.trigger_zone->instance_id==from;});
                const auto target=std::ranges::find_if(result.bricks,[&](const auto& b){
                    return b.locked&&!b.door_instance_id.empty()&&b.door_instance_id==to;});
                if(source==result.bricks.end()||target==result.bricks.end()||
                    (link.at("event")!="OnEnter"&&link.at("event")!="OnLeave")||
                    !std::ranges::all_of(target->position,[](float v){return std::abs(v)<=100000.F;}))
                    throw std::runtime_error("Invalid native event link source, target, or edge");
                auto& binding=link.at("event")=="OnEnter"?source->trigger_zone->enter_door:source->trigger_zone->leave_door;
                if(!binding.empty())throw std::runtime_error("Duplicate native TriggerZone edge action");
                binding=to;
            }
        }

#ifdef FATE_NATIVE_PROJECT_V2_AUDIT
        if(physical_v2){
            const auto& signed_actor=project.at("character");
            const auto normalized=V2PhysicalLegacyPlacement(signed_actor,true);
            if(!LoadCharacterBinding(normalized,project_path,result,bool(result.player_spawn),error,gate,false,
                &signed_actor.at("asset_manifest_sha256")))return std::nullopt;
        }else
#endif
        if (project.contains("character") &&
            !LoadCharacterBinding(project.at("character"),project_path,result,bool(result.player_spawn),error,gate,false,
                audit_v2?&project.at("character").at("asset_manifest_sha256"):nullptr,precision_v2))
            return std::nullopt;
        if (project.contains("additional_actors"))
        {
            const auto& actors=project.at("additional_actors");
            if(!result.character||!actors.is_array()||(bounded_physical_v2?actors.size()>3:(actors.empty()||(audit_v2?actors.size()!=2:actors.size()>1))))
                throw std::runtime_error(audit_v2?"V2 additional actors require two scene instances.":"Additional actors require a primary character and one supported scene instance.");
            for(const auto& entry:actors)
            {
#ifdef FATE_NATIVE_PROJECT_V2_AUDIT
                if(physical_v2){
                    NativeActorInstance actor;actor.id=entry.at("id").get<std::string>();
                    actor.support_sole_material=entry.at("support_sole_material").get<std::string>();
                    const auto& signed_actor=entry.at("character");
                    const auto normalized=V2PhysicalLegacyPlacement(signed_actor,false);
                    if(!LoadCharacterBinding(normalized,project_path,actor.binding,false,error,gate,true,
                        &signed_actor.at("asset_manifest_sha256")))return std::nullopt;
                    VerifyNativeRoutedActorSupport(actor.binding,true,actor.support_sole_material,true);
                    result.additional_actors.push_back(std::move(actor));
                    continue;
                }
#endif
                if(!entry.is_object()||entry.size()!=2U+std::size_t(entry.contains("yaw_degrees"))+std::size_t(entry.contains("support_sole_material"))||!entry.contains("id")||!entry.at("id").is_string()||
                    !entry.contains("character")||!entry.at("character").is_object())
                    throw std::runtime_error("Additional actor requires id and character binding.");
                NativeActorInstance actor;
                actor.id=entry.at("id").get<std::string>();
                if(actor.id.empty()||actor.id.size()>64||actor.id=="primary"||
                    !std::ranges::all_of(actor.id,[](unsigned char c){
                        return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';}))
                    throw std::runtime_error("Invalid additional actor identity.");
                if(entry.contains("yaw_degrees"))
                {
                    const auto& yaw=entry.at("yaw_degrees");
                    if(!yaw.is_number())throw std::runtime_error("Additional actor yaw requires finite degrees.");
                    actor.yaw_degrees=yaw.get<float>();
                    if(!std::isfinite(actor.yaw_degrees)||actor.yaw_degrees<-180.F||actor.yaw_degrees>180.F)
                        throw std::runtime_error("Additional actor yaw outside [-180,180].");
                }
                const auto& placement=entry.at("character");
                if(placement.contains("scene_feature_motion")){
                    FeatureRequire((feature_audit||product_feature_scope)&&!entry.contains("support_sole_material"),"Scene feature physical support conflict");
                    validated_feature=ValidateSceneFeatureBinding(placement,project_path,actor.binding,gate,error);
                    feature_actor=actor.id;
                    if(product_feature_scope){
                        NativeSceneFeatureMotionPlayer prepared;
                        FeatureRequire(prepared.Initialize(validated_feature,actor.binding.character,validated_feature->Fingerprint())&&
                            prepared.Publish(0.F,[](auto){return true;}),"Scene feature initial authored pose refused");
                        actor.binding.character_scene_features=validated_feature;
                        actor.binding.character_scene_feature_sha256=validated_feature->Fingerprint();
                    }
                    result.additional_actors.push_back(std::move(actor));
                    continue;
                }
                for(auto member=placement.begin();member!=placement.end();++member)
                {
                    if(member.key()!="asset_manifest"&&member.key()!="position_meters"&&member.key()!="binding"&&
                        member.key()!="material_profile"&&member.key()!="identity_profile"&&member.key()!="motion"&&
                        member.key()!="route_goal_meters"&&member.key()!="locomotion"&&
                        member.key()!="presentation_pose_hz"&&member.key()!="secondary_spring_roots"&&
                        member.key()!="secondary_spring_root_motion_scale"&&member.key()!="secondary_spring_bend_preference_degrees"&&
                        member.key()!="facial_presentation"&&member.key()!="original_iris_palette"&&member.key()!="original_hair_palette"&&member.key()!="original_skin_palette"&&!(audit_v2&&member.key()=="asset_manifest_sha256"))
                        throw std::runtime_error("Additional actor field not yet supported: "+member.key());
                }
                if(placement.value("binding",std::string("scene"))!="scene")
                    throw std::runtime_error("Additional actor must be scene-bound, not a second player.");
                const bool routed=placement.contains("route_goal_meters");
                if(!routed&&(placement.contains("presentation_pose_hz")||placement.contains("secondary_spring_roots")||
                    placement.contains("facial_presentation")))
                    throw std::runtime_error("Independent additional cadence, springs and facial publication require routed locomotion.");
                if(routed&&(result.character_route_goal||!placement.contains("locomotion")||placement.contains("motion")))
                    throw std::runtime_error("Additional routed actor requires the one free navigator and locomotion, not standalone motion.");
                if(entry.contains("support_sole_material"))
                {
                    if(!entry.at("support_sole_material").is_string())
                        throw std::runtime_error("Routed support sole material must identify one signed shoe material.");
                    actor.support_sole_material=entry.at("support_sole_material").get<std::string>();
                    if(actor.support_sole_material.empty()||actor.support_sole_material.size()>256)
                        throw std::runtime_error("Invalid routed support sole material.");
                }
                if(!LoadCharacterBinding(placement,project_path,actor.binding,false,error,gate,routed&&!actor.support_sole_material.empty(),
                    audit_v2?&placement.at("asset_manifest_sha256"):nullptr))
                    return std::nullopt;
                VerifyNativeRoutedActorSupport(actor.binding,routed,actor.support_sole_material);
                result.additional_actors.push_back(std::move(actor));
            }
        }
        if (!project.contains("asset_manifest"))
        {
            if (!allow_empty || !project.value("allow_empty_scene",false))
                throw std::runtime_error("Project has no environment asset manifest.");
            result.empty_scene = true;
        }
        else
        {
            const auto asset_path = Resolve(project_path, project.at("asset_manifest").get<std::string>());
            const auto asset = ReadJson(asset_path,gate);
            result.asset_id = asset.at("asset").at("id").get<std::string>();
            const auto& runtime = asset.at("runtime");
            const auto& compatibility = asset.at("compatibility");
            if (runtime.at("format") != "glb" || asset.at("license").at("id").get<std::string>().empty() ||
                compatibility.at("engine") != ">=0.1.0" ||
                compatibility.at("fate_asset_protocol") != ">=0.1 <0.2" || !asset.at("dependencies").empty())
            {
                throw std::runtime_error(asset_path.string() + ": unsupported GLB asset metadata or compatibility");
            }
            const auto glb_path = Resolve(asset_path, runtime.at("entry").get<std::string>());
            // Keep a single immutable runtime snapshot: the bytes that pass the
            // asset digest gate must be the bytes cgltf decodes into room geometry.
            const auto glb_bytes = ReadSource(glb_path,gate);
            result.scene_runtime_sha256 = picosha2::hash256_hex_string(glb_bytes.begin(),glb_bytes.end());
            if (runtime.at("sha256") != result.scene_runtime_sha256)
            {
                throw std::runtime_error(glb_path.string() + ": GLB checksum mismatch; import a new verified asset revision");
            }
            auto geometry = LoadGlbGeometryBytes(glb_bytes,error);
            if (!geometry)
            {
                throw std::runtime_error(glb_path.string() + ": " + error);
            }
            result.geometry = std::move(*geometry);
        }
        if (recipe.contains("static_instances"))
            LoadStaticInstances(recipe.at("static_instances"),project_path,result,gate);
        if (project.contains("door_use_feedback"))
        {
            const auto& style=project.at("door_use_feedback");
            RequireVersionOne(style,"Door use feedback");
            const auto open_color=ParsePosition(style.at("open_color"));
            const auto close_color=ParsePosition(style.at("close_color"));
            const auto unit=[](float channel) {return std::isfinite(channel) && channel>=0.F && channel<=1.F;};
            const auto seconds=style.at("seconds").get<float>();
            if (!std::ranges::all_of(open_color,unit) || !std::ranges::all_of(close_color,unit) ||
                !std::isfinite(seconds) || seconds<0.05F || seconds>2.F ||
                !std::ranges::any_of(result.bricks,[](const auto& brick){return brick.locked.has_value();}))
                throw std::runtime_error("Door use feedback requires an authored door, linear RGB in [0,1], and 0.05 to 2 seconds.");
            result.door_use_feedback=DoorUseFeedbackStyle{open_color,close_color,seconds};
        }
        if(feature_audit){
            FeatureRequire(validated_feature!=nullptr,"Missing scene feature validated binding");
            NativeSceneFeatureAudit audit;
            audit.actor_id=feature_actor;
            audit.project_sha256=FeatureHash(project_bytes);
            audit.binding_sha256=validated_feature->Fingerprint();
            audit.dependency_sha256=validated_feature->Dependencies();
            for(const auto& t:validated_feature->Sources())
                audit.features.push_back({t.group,t.motion_sha256,t.rate,t.initial_seconds,t.duration_seconds});
            *feature_audit=std::move(audit);
            error.clear();
            return std::nullopt; // Never return a partially playable NativeProject.
        }
        if(product_feature_scope){
            FeatureRequire(validated_feature!=nullptr,"Missing complete scene feature binding");
            product_feature_scope->Complete();
            if(!proposed_project)FeatureRequire(ReadOwnerLocalSceneFeatureBytes(project_path,1024U*1024U)==project_bytes,"Scene feature Project changed during loading");
        }
        if (source != nullptr)
        {
            *source = {project_path, project_bytes, recipe_path, recipe_bytes};
        }
        error.clear();
        return result;
    }
    catch (const std::exception& ex)
    {
        error = ex.what();
        return std::nullopt;
    }
}

#ifdef FATE_NATIVE_PROJECT_V2_AUDIT
namespace
{
struct ReviewedGenericRig
{
    NativeGenericRigSemantics semantic;
    std::string wrapper_sha,plan_sha;
};
struct ReviewedV2Decode
{
    NativeProject project;
    json doc;
    V2AuditProfile profile;
    V2Map seen;
    std::optional<ReviewedGenericRig> generic;
};
// A single exact decoder boundary for receipt-only audits and the new
// read-only owner. The outer reviewed descriptor and every consumed byte
// follow the same strict checks; no second parsing or mutable input escape.
std::optional<ReviewedV2Decode> DecodeReviewedV2(const char* input,std::string_view reviewed_sha,
    std::string& error,std::optional<V2AuditProfile> required={})
{
    V2Need(V2Digest(reviewed_sha),"V2 requires exact reviewed Project SHA256");
    const auto file=std::filesystem::absolute(std::filesystem::u8path(input)).lexically_normal();
    V2Need(std::filesystem::is_regular_file(std::filesystem::symlink_status(file))&&
        std::filesystem::canonical(file)==file,"V2 Project must be regular and non-symlink");
    const auto project_bytes=V2ReadBounded(file,1024U*1024U);
    V2Need(V2Hash(project_bytes)==reviewed_sha,"V2 reviewed Project digest mismatch");
    auto doc=V2Strict(project_bytes);const auto profile=V2Schema(doc);
    if(required)V2Need(profile==*required,*required==V2AuditProfile::HumanoidRoutedPhysical?
        "Verified physical scene owner requires humanoid-routed-physical profile":
        *required==V2AuditProfile::HumanoidRoutedPhysicalCpuBounded?"Verified bounded CPU owner requires humanoid-routed-physical-cpu-bounded profile":
        "Verified generic creator owner requires generic-rig-creator-preview profile");
    V2Closure gate(file.parent_path(),file,doc.at("dependency_sha256"));
    auto project=LoadNativeProjectImpl(input,error,nullptr,&gate,false,&project_bytes,nullptr,true);
    if(!project)return std::nullopt;
    std::optional<ReviewedGenericRig> generic;
    if(profile==V2AuditProfile::GenericRigCreatorPreview){
        V2Need(project->character&&project->character_motion,"V2 generic rig missing decoded character or clip");
        const auto& link=doc.at("character").at("rig_semantics");
        const auto wrapper_path=Resolve(file,link.at("path").get<std::string>());
        V2Need(!gate.seen.contains(gate.Name(wrapper_path)),"V2 generic rig wrapper aliases another consumed dependency");
        const auto wrapper_bytes=ReadVerified(wrapper_path,link.at("sha256"),64U*1024U,"V2 generic rig wrapper",&gate);
        const auto wrapper=V2Strict(wrapper_bytes);
        V2Keys(wrapper,{"version","asset_sha256","plan"});
        V2Need(wrapper.at("version").is_number_integer()&&wrapper.at("version")==1,
            "V2 generic rig wrapper version unsupported");
        V2Need(wrapper.at("asset_sha256").is_string()&&
            wrapper.at("asset_sha256").get_ref<const std::string&>()==project->character_runtime_sha256,
            "V2 generic rig wrapper asset digest mismatch");
        const auto& plan=wrapper.at("plan");V2Link(plan);
        const auto plan_path=Resolve(wrapper_path,plan.at("path").get<std::string>());
        V2Need(!gate.seen.contains(gate.Name(plan_path)),"V2 generic rig plan aliases another consumed dependency");
        const auto plan_bytes=ReadVerified(plan_path,plan.at("sha256"),1024U*1024U,"V2 generic rig plan",&gate);
        std::string semantic_error;
        auto semantic=InspectNativeGenericRigSemantics(*project->character,plan_bytes,semantic_error);
        V2Need(semantic.has_value(),"V2 generic rig semantic refusal: "+semantic_error);
        for(const auto& track:project->character_motion->tracks)
            V2Need(std::ranges::any_of(semantic->bones,[&](const auto& b){return b.node==track.node;}),
                "V2 generic rig clip targets non-deform node");
        generic=ReviewedGenericRig{std::move(*semantic),V2Hash(wrapper_bytes),V2Hash(plan_bytes)};
    }
    gate.Complete();
    return ReviewedV2Decode{std::move(*project),std::move(doc),profile,std::move(gate.seen),std::move(generic)};
}
json ReviewedGenericReceipt(const ReviewedV2Decode& decoded,std::string_view reviewed_sha)
{
    auto out=V2PrecisionReceipt(decoded.project,decoded.doc,reviewed_sha);
    const auto& reviewed=decoded.generic.value();const auto& semantic=reviewed.semantic;
    const auto& names=decoded.project.character->node_names;
    std::map<std::uint32_t,std::string> ids;
    for(const auto& b:semantic.bones)ids.emplace(b.node,b.id);
    const auto node=[&](std::uint32_t n){
        const auto i=ids.find(n);
        return json{{"node",n},{"name",names.at(n)},{"bone_id",i==ids.end()?json(nullptr):json(i->second)}};
    };
    json bones=json::array(),groups=json::array(),tracks=json::array();
    for(const auto& b:semantic.bones){
        auto row=node(b.node);row["parent_bone_id"]=b.parent_id?json(*b.parent_id):json(nullptr);
        bones.push_back(std::move(row));
    }
    for(const auto& g:semantic.groups){
        json members=json::array(),protected_nodes=json::array();
        for(auto n:g.nodes)members.push_back(node(n));
        for(auto n:g.protected_nodes)protected_nodes.push_back(node(n));
        groups.push_back({{"id",g.id},{"kind",g.kind},{"root",node(g.root)},
            {"members",std::move(members)},{"protected_nodes",std::move(protected_nodes)}});
    }
    for(const auto& t:decoded.project.character_motion->tracks)tracks.push_back(ids.at(t.node));
    out["profile"]="generic-rig-creator-preview";
    out["rig_semantics"]={{"wrapper_sha256",reviewed.wrapper_sha},{"plan_sha256",reviewed.plan_sha},
        {"rig_node",node(semantic.rig_node)},{"mesh_node",node(semantic.mesh_node)},
        {"bones",std::move(bones)},{"groups",std::move(groups)},{"neutral_shape_targets",semantic.shape_targets},
        {"motion_track_bone_ids",std::move(tracks)}};
    out["creator_admitted"]=false;out["branch_scale_editing"]=false;out["render_executed"]=false;
    return out;
}
json ReviewedPhysicalReceipt(const ReviewedV2Decode& decoded,std::string_view reviewed_sha)
{
    auto receipt=V2PhysicalReceipt(decoded.project,decoded.doc,reviewed_sha);
    receipt["dependency_sha256"]=decoded.seen;
    return receipt;
}
}
std::optional<std::string> fate::bounded_actor_draft_detail::Descriptor(
    std::string_view v1,std::string_view recipe,const std::map<std::string,std::string>& dependencies,
    const std::vector<NativeBoundedActorDraftPeer>& peers,std::string& error)
{
    try{
        auto doc=V2Strict(v1);const auto r=V2Strict(recipe);
        V2Keys(doc,{"version","recipe","brick_lockfile","asset_manifest","fidelity","character"},{"additional_actors"});
        V2Need(doc.at("version").is_number_integer()&&doc.at("version")==1&&
            (!doc.contains("additional_actors")||(doc.at("additional_actors").is_array()&&doc.at("additional_actors").empty())),
            "Draft requires a V1 source with zero additional actors");
        V2Need(peers.size()<=3,"Draft permits at most three routed peers");
        auto primary=doc.at("character");
        V2Need(primary.is_object()&&primary.at("binding")=="player"&&
            !primary.contains("placement")&&!primary.contains("asset_manifest_sha256"),
            "Draft requires an ordinary V1 player binding, not preselected V2 identity/placement");
        auto offset=primary.at("position_meters");
        primary.erase("binding");primary.erase("position_meters");
        primary["asset_manifest_sha256"]=dependencies.at(primary.at("asset_manifest").get<std::string>());
        primary["placement"]={{"kind","player"},{"world_spawn_meters",r.at("player_spawn_meters")},
            {"model_offset_meters",offset},{"heading","recipe-spawn-facing"}};
        doc["version"]=2;doc["profile"]="humanoid-routed-physical-cpu-bounded";
        doc["character"]=primary;doc["additional_actors"]=json::array();
        doc["dependency_sha256"]=dependencies;
        for(const auto& peer:peers){
            auto actor=primary;
            actor["locomotion"].erase("player_speed_mps"); // only the actual player owns its speed override
            actor["placement"]={{"kind","routed"},{"start_meters",peer.start},{"goal_meters",peer.goal},{"heading","route-derived"}};
            doc["additional_actors"].push_back({{"id",peer.id},{"character",std::move(actor)},
                {"support_sole_material",peer.support_sole_material}});
        }
        // Same exact schema as the real reviewed decoder; unknown source
        // fields remain present and consequently refuse, never silently drop.
        V2PhysicalSchema(doc,true);V2PhysicalRecipe(r,doc);
        V2Need(r.at("steps").empty(),"Draft requires a doorless saved Recipe");
        auto bytes=doc.dump(2)+"\n";
        V2Need(bytes.size()<=1024U*1024U,"Draft descriptor exceeds V2 budget");
        error.clear();return bytes;
    }catch(const std::exception& e){error=e.what();return {};}
}
bool fate::bounded_actor_draft_detail::Validate(const char* input,std::string_view candidate_sha,std::string& error)
{
    try{
        // Computed digest is only a consistency check for this staged draft.
        // Do not construct a verified owner or emit a reviewed audit receipt.
        auto decoded=DecodeReviewedV2(input,candidate_sha,error,V2AuditProfile::HumanoidRoutedPhysicalCpuBounded);
        if(!decoded)return false;
        (void)ReviewedPhysicalReceipt(*decoded,candidate_sha);
        error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
std::optional<fate::bounded_actor_draft_detail::OpenedDraft>
fate::bounded_actor_draft_detail::InspectDraft(const char* input,std::string& error)
{
    try{
        const auto file=std::filesystem::absolute(std::filesystem::u8path(input)).lexically_normal();
        V2Need(std::filesystem::is_regular_file(std::filesystem::symlink_status(file))&&
               std::filesystem::canonical(file)==file,"Draft must be a regular canonical local descriptor");
        auto bytes=V2ReadBounded(file,1024U*1024U);const auto sha=V2Hash(bytes);
        auto decoded=DecodeReviewedV2(input,sha,error,V2AuditProfile::HumanoidRoutedPhysicalCpuBounded);
        if(!decoded)return {};
        (void)ReviewedPhysicalReceipt(*decoded,sha);
        OpenedDraft out;out.bytes=std::move(bytes);out.sha=sha;out.dependencies=decoded->seen;
        const auto add=[&](const std::string& id,const json& actor,const NativeActorBinding& binding){
            NativeBoundedActorDraftTemplate t;
            t.id=id;t.manifest=actor.at("asset_manifest").get<std::string>();t.manifest_sha256=actor.at("asset_manifest_sha256").get<std::string>();
            t.runtime_sha256=binding.character_runtime_sha256;t.material_sha256=binding.character_material_sha256;
            const std::array<const char*,3> roles{"idle","move","air"};
            for(unsigned i=0;i<roles.size();++i)t.motion_sha256[i]=actor.at("locomotion").at(roles[i]).at("sha256").get<std::string>();
            const auto& c=*binding.character;const auto& chains=*binding.character_walk_support;
            const std::array<std::string_view,2> feet{c.node_names.at(chains[0].nodes[2]),c.node_names.at(chains[1].nodes[2])};
            std::map<std::string,unsigned> names;std::set<std::string> choices;
            for(const auto& m:c.materials)++names[m.name];
            for(const auto& p:c.primitives){
                if(!p.material||*p.material>=c.materials.size())continue;
                const auto& m=c.materials[*p.material];
                if(!m.name.empty()&&m.name.size()<=256&&names.at(m.name)==1&&m.alpha!=CharacterMaterial::Alpha::Blend)choices.insert(m.name);
            }
            V2Need(choices.size()<=128,"Draft template sole inventory exceeds inspection budget");
            for(const auto& name:choices){LocomotionSurfaceProbe probe;if(probe.Bind(c,feet,name))t.sole_choices.push_back(name);}
            out.templates.push_back(std::move(t));
        };
        add("primary",decoded->doc.at("character"),decoded->project);
        for(std::size_t i=0;i<decoded->project.additional_actors.size();++i){
            const auto& a=decoded->project.additional_actors[i];const auto& j=decoded->doc.at("additional_actors").at(i).at("character");
            add(a.id,j,a.binding);
            out.rows.push_back({a.id,a.id,a.binding.character_position,*a.binding.character_route_goal,a.support_sole_material});
        }
        error.clear();return out;
    }catch(const std::exception& e){error=e.what();return {};}
}
std::optional<fate::bounded_actor_draft_detail::EditedDescriptor>
fate::bounded_actor_draft_detail::EditDescriptor(const char* input,std::string_view captured,
    const std::vector<NativeBoundedActorDraftEditPeer>& rows,std::string& error)
{
    try{
        V2Need(rows.size()<=3,"Draft permits at most three routed peers");
        auto doc=V2Strict(captured);
        V2Need(V2Schema(doc)==V2AuditProfile::HumanoidRoutedPhysicalCpuBounded,"Draft edit requires bounded physical profile");
        const auto dep=doc.at("dependency_sha256");
        std::map<std::string,json> templates;
        templates.emplace("primary",doc.at("character"));
        for(const auto& row:doc.at("additional_actors"))
            templates.emplace(row.at("id").get<std::string>(),row.at("character"));
        doc["additional_actors"]=json::array();
        for(const auto& row:rows){
            const auto it=templates.find(row.template_id);
            V2Need(it!=templates.end(),"Draft source template ID not found");
            auto actor=it->second;
            if(row.template_id=="primary")actor["locomotion"].erase("player_speed_mps");
            actor["placement"]={{"kind","routed"},{"start_meters",row.start},{"goal_meters",row.goal},{"heading","route-derived"}};
            doc["additional_actors"].push_back({{"id",row.id},{"character",std::move(actor)},{"support_sole_material",row.support_sole_material}});
        }
        V2PhysicalSchema(doc,true);
        // Discovery ONLY: validated source closure is an upper bound on what
        // this candidate may consume. No Complete bypass in reviewed decode;
        // this private call can emit only a new descriptor and actual subset.
        const auto file=std::filesystem::absolute(std::filesystem::u8path(input)).lexically_normal();
        V2Closure gate(file.parent_path(),file,dep);
        auto candidate=doc.dump(2)+"\n";
        V2Need(candidate.size()<=1024U*1024U,"Draft descriptor exceeds V2 budget");
        auto actual=LoadNativeProjectImpl(input,error,nullptr,&gate,false,&candidate,nullptr,true);
        if(!actual)return {};
        (void)V2PhysicalReceipt(*actual,doc,V2Hash(candidate));
        V2Need(!gate.seen.empty(),"Draft candidate consumed no dependencies");
        doc["dependency_sha256"]=gate.seen;candidate=doc.dump(2)+"\n";
        V2Need(candidate.size()<=1024U*1024U,"Draft descriptor exceeds V2 budget");
        error.clear();return EditedDescriptor{std::move(candidate),std::move(gate.seen)};
    }catch(const std::exception& e){error=e.what();return {};}
}
NativeLocalDraftPreviewSource::NativeLocalDraftPreviewSource(NativeProject&& p,std::filesystem::path file,
    std::string sha,Seal seal,std::size_t actors)
    :project_(std::make_unique<const NativeProject>(std::move(p))),file_(std::move(file)),sha_(std::move(sha)),seal_(std::move(seal)),actors_(actors){}
NativeLocalDraftPreviewSource::~NativeLocalDraftPreviewSource()=default;
namespace {
void CheckLocalDraftPreviewSeal(const path& file,const std::map<std::string,std::pair<std::string,std::uintmax_t>>& seal)
{
    V2Need(file.is_absolute()&&file==file.lexically_normal()&&file.filename()=="bounded.draft.project.json"&&
         seal.size()>1&&seal.size()<=513&&std::filesystem::canonical(file.parent_path())==file.parent_path(),
         "Local draft preview requires canonical candidate and bounded exact seal");
    const auto root=file.parent_path();const auto name=V2Text(file.filename());
    V2Need(seal.contains(name),"Local draft descriptor seal absent");
    std::uintmax_t total=0;
    for(const auto& [rel,stamp]:seal){
        V2Need(V2Portable(rel)&&V2Digest(stamp.first)&&stamp.second>0&&
            stamp.second<=(rel==name?1024U*1024U:V2FileLimit),"Local draft preview seal is invalid");
        if(rel!=name){V2Need(stamp.second<=V2TotalLimit-total,"Local draft preview seal exceeds closure budget");total+=stamp.second;}
        const auto p=root/std::filesystem::u8path(rel);
        V2Need(std::filesystem::is_regular_file(std::filesystem::symlink_status(p))&&std::filesystem::canonical(p)==p&&
            std::filesystem::file_size(p)==stamp.second,"Opened local draft dependency changed; reopen before preview");
        const auto bytes=V2ReadBounded(p,static_cast<std::size_t>(stamp.second));
        V2Need(bytes.size()==stamp.second&&V2Hash(bytes)==stamp.first,"Opened local draft dependency changed; reopen before preview");
    }
}
}
NativeLocalDraftPreviewSource::Ptr NativeLocalDraftPreviewSource::Decode(const path& file,std::string_view sha,
    const Seal& seal,std::string& error)
{
    try{
        CheckLocalDraftPreviewSeal(file,seal);
        const auto name=V2Text(file.filename());
        V2Need(seal.at(name).first==sha,"Local draft fingerprint differs from captured descriptor");
        const auto u=file.u8string();const auto input=reinterpret_cast<const char*>(u.c_str());
        auto decoded=DecodeReviewedV2(input,sha,error,V2AuditProfile::HumanoidRoutedPhysicalCpuBounded);
        if(!decoded)return {};
        (void)ReviewedPhysicalReceipt(*decoded,sha);
        V2Need(decoded->seen.size()+1==seal.size(),"Local draft decoded closure differs from opened seal");
        for(const auto& [rel,digest]:decoded->seen)
            V2Need(rel!=name&&seal.contains(rel)&&seal.at(rel).first==digest,"Local draft decoded dependency differs from opened seal");
        CheckLocalDraftPreviewSeal(file,seal);
        const auto count=decoded->project.additional_actors.size()+1;
        auto owner=Ptr(new NativeLocalDraftPreviewSource(std::move(decoded->project),file,std::string(sha),seal,count));
        error.clear();return owner;
    }catch(const std::exception& e){error=e.what();return {};}
}
bool NativeLocalDraftPreviewSource::Current(std::string& error)const
{
    try{CheckLocalDraftPreviewSeal(file_,seal_);error.clear();return true;}
    catch(const std::exception& e){error=e.what();return false;}
}
NativeVerifiedPhysicalScene::NativeVerifiedPhysicalScene(NativeProject&& project,std::string reviewed_sha,
    std::string receipt,OwnerProfile profile)
    :project_(std::make_unique<const NativeProject>(std::move(project))),
     reviewed_sha_(std::move(reviewed_sha)),audit_receipt_(std::move(receipt)),owner_profile_(profile){}
NativeVerifiedPhysicalScene::~NativeVerifiedPhysicalScene()=default;
const SceneGeometry& NativeVerifiedPhysicalScene::Geometry() const noexcept{return project_->geometry;}
std::optional<NativeVerifiedPhysicalScene::StaticCasterRangeWitness>
NativeVerifiedPhysicalScene::StaticCasterRange(std::string_view id)const noexcept
{
    const auto& p=*project_;
    if(id.empty()||p.static_instances.size()!=p.static_triangle_starts.size())return {};
    std::optional<std::size_t> match;
    for(std::size_t i=0;i<p.static_instances.size();++i){
        if(p.static_instances[i].id!=id)continue;
        if(match||!p.static_instances[i].casts_scene_shadow)return {};
        match=i;
    }
    if(!match)return {};
    const auto first=p.static_triangle_starts[*match];
    const auto end=*match+1<p.static_triangle_starts.size()?p.static_triangle_starts[*match+1]:p.geometry.triangles.size();
    if(first>=end||end>p.geometry.triangles.size()||first%3||end%3)return {};
    return StaticCasterRangeWitness{first,end};
}
const NativeFidelityProfile& NativeVerifiedPhysicalScene::SelectedFidelity() const noexcept{return *project_->SelectedFidelity();}
std::vector<NativeVerifiedPhysicalScene::ActorRosterRow> NativeVerifiedPhysicalScene::ActorRoster() const
{
    const auto& p=*project_;
    std::vector<ActorRosterRow> rows;
    rows.push_back({"primary",p.character_runtime_sha256,p.character_material_sha256,true,
        *p.player_spawn,p.character_position,std::nullopt});
    for(const auto& a:p.additional_actors)
        rows.push_back({a.id,a.binding.character_runtime_sha256,a.binding.character_material_sha256,false,
            a.binding.character_position,{},a.binding.character_route_goal});
    std::sort(rows.begin()+1,rows.end(),[](const auto& a,const auto& b){return a.id<b.id;});
    return rows;
}
bool NativeVerifiedPhysicalScene::SelectedFidelityRequestsShadows() const
{return SelectedFidelity().EffectiveSceneShadows().has_value();}
std::shared_ptr<const NativeVerifiedPhysicalScene> OpenReviewedPhysicalSceneV2(const char* input,
    std::string_view reviewed_sha,std::string& error)
{
    try{
        auto decoded=DecodeReviewedV2(input,reviewed_sha,error,V2AuditProfile::HumanoidRoutedPhysical);
        if(!decoded)return {};
        auto receipt=ReviewedPhysicalReceipt(*decoded,reviewed_sha).dump();
        auto owner=std::shared_ptr<const NativeVerifiedPhysicalScene>(new NativeVerifiedPhysicalScene(
            std::move(decoded->project),std::string(reviewed_sha),std::move(receipt),NativeVerifiedPhysicalScene::OwnerProfile::ReviewedTrio));
        error.clear();return owner;
    }catch(const std::exception& e){error=e.what();return {};}
}
std::shared_ptr<const NativeVerifiedPhysicalScene> OpenReviewedBoundedPhysicalSceneV2(const char* input,
    std::string_view reviewed_sha,std::string& error)
{
    try{
        auto decoded=DecodeReviewedV2(input,reviewed_sha,error,V2AuditProfile::HumanoidRoutedPhysicalCpuBounded);
        if(!decoded)return {};
        auto receipt=ReviewedPhysicalReceipt(*decoded,reviewed_sha).dump();
        auto owner=std::shared_ptr<const NativeVerifiedPhysicalScene>(new NativeVerifiedPhysicalScene(
            std::move(decoded->project),std::string(reviewed_sha),std::move(receipt),NativeVerifiedPhysicalScene::OwnerProfile::BoundedCpu));
        error.clear();return owner;
    }catch(const std::exception& e){error=e.what();return {};}
}
std::optional<double> NativeGenericInspectionBounds::FitDistance(double aspect)const noexcept
{
    if(!std::isfinite(aspect)||aspect<=0||!std::isfinite(radius)||radius<=0||
       !std::ranges::all_of(center,[](double x){return std::isfinite(x);}))return {};
    constexpr double half=55.0*3.14159265358979323846/360.0;
    const double angle=std::min(half,std::atan(std::tan(half)*aspect));
    const double distance=std::max(1.10*radius/std::sin(angle),radius+.06);
    if(!std::isfinite(distance)||distance-radius<=.05||distance+radius>=120.)return {};
    return distance;
}
NativeVerifiedGenericCreator::NativeVerifiedGenericCreator(std::shared_ptr<const SkinnedCharacter> asset,
    NativeGenericRigSemantics semantic,Provenance source,NativeReviewedGenericFrame bind,
    std::vector<NativeReviewedGenericFrame> keys,NativeGenericInspectionBounds bounds,
    std::shared_ptr<const CharacterMotionClip> motion)
    :asset_(std::move(asset)),semantics_(std::move(semantic)),source_(std::move(source)),
     bind_(std::move(bind)),keys_(std::move(keys)),bounds_(bounds),motion_(std::move(motion)){}
std::shared_ptr<const NativeVerifiedGenericCreator> OpenReviewedGenericCreatorV2(const char* input,
    std::string_view reviewed_sha,std::string& error)
{
    try{
        auto decoded=DecodeReviewedV2(input,reviewed_sha,error,V2AuditProfile::GenericRigCreatorPreview);
        if(!decoded)return {};
        auto& p=decoded->project;auto& g=decoded->generic.value();
        std::vector<NativeReviewedGenericFrame> keys;keys.reserve(5);
        // Same actual source/pose/skin gates as the existing precision audit.
        // The typed records are filled at capture time, never from JSON.
        (void)V2PrecisionReceipt(p,decoded->doc,reviewed_sha,&keys);
        V2Need(keys.size()==5,"V2 generic creator exact key inventory");
        auto asset=p.character;
        V2PrecisionStreams streams;
        for(const auto& row:keys.front().skin)streams.emplace(row.stream,row.skin);
        auto bind=V2CapturePrecisionFrame(*asset,asset->bind_world,streams,0.F);
        NativeGenericInspectionBounds bounds;
        std::array<double,3> low,high;low.fill(std::numeric_limits<double>::infinity());high.fill(-std::numeric_limits<double>::infinity());
        const auto each=[&](auto&& action){
            const auto run=[&](const auto& frame){for(const auto& row:frame.skin)for(const auto& point:row.positions)action(point);};
            run(bind);for(const auto& frame:keys)run(frame);
        };
        each([&](const auto& x){for(unsigned i=0;i<3;++i){low[i]=std::min(low[i],double(x[i]));high[i]=std::max(high[i],double(x[i]));}});
        for(unsigned i=0;i<3;++i)bounds.center[i]=std::midpoint(low[i],high[i]);
        each([&](const auto& x){bounds.radius=std::max(bounds.radius,std::hypot(
            x[0]-bounds.center[0],x[1]-bounds.center[1],x[2]-bounds.center[2]));});
        V2Need(bounds.FitDistance(1.).has_value(),"V2 generic creator bounds cannot fit inspection projection");
        // Camera uses float world coordinates; avoid catastrophic precision
        // loss on model-space centers far away from their actual size.
        for(double x:bounds.center)V2Need(std::abs(x)<=10000.&&
            std::abs(double(float(x))-x)<=bounds.radius*1e-4,"V2 generic creator unrepresentable camera center");
        NativeVerifiedGenericCreator::Provenance source;
        const auto& j=decoded->doc.at("character");
        source.project_sha256=std::string(reviewed_sha);source.manifest_sha256=j.at("asset_manifest_sha256").get<std::string>();
        source.glb_sha256=p.character_runtime_sha256;source.material_sha256=p.character_material_sha256;source.motion_sha256=p.character_motion_sha256;
        source.wrapper_sha256=g.wrapper_sha;source.plan_sha256=g.plan_sha;source.scene_sha256=p.scene_runtime_sha256;source.recipe_sha256=p.recipe_sha256;
        source.dependency_sha256=std::move(decoded->seen);
        for(const auto& t:p.character_motion->tracks){
            const auto it=std::ranges::find_if(g.semantic.bones,[&](const auto& b){return b.node==t.node;});
            V2Need(it!=g.semantic.bones.end(),"V2 generic creator nondeform clip target");
            source.motion_track_bone_ids.push_back(it->id);
        }
        auto owner=std::shared_ptr<const NativeVerifiedGenericCreator>(new NativeVerifiedGenericCreator(
            std::move(asset),std::move(g.semantic),std::move(source),std::move(bind),std::move(keys),bounds,p.character_motion));
        error.clear();return owner;
    }catch(const std::exception& e){error=e.what();return {};}
}
std::optional<std::string> AuditNativeProjectV2(const char* input,std::string_view reviewed_sha,std::string& error)
{
    try {
        auto decoded=DecodeReviewedV2(input,reviewed_sha,error);
        if(!decoded)return std::nullopt;
        const auto* result=&decoded->project;
        const auto& doc=decoded->doc;const auto profile=decoded->profile;
        if(profile==V2AuditProfile::HumanoidRoutedPhysical||profile==V2AuditProfile::HumanoidRoutedPhysicalCpuBounded){
            auto receipt=ReviewedPhysicalReceipt(*decoded,reviewed_sha);
            error.clear();return receipt.dump();
        }
        if(profile==V2AuditProfile::GenericRigCreatorPreview){
            auto receipt=ReviewedGenericReceipt(*decoded,reviewed_sha);
            receipt["dependency_sha256"]=decoded->seen;error.clear();return receipt.dump();
        }
        if(profile==V2AuditProfile::AuthoredPrecisionSceneClip){
            auto receipt=V2PrecisionReceipt(*result,doc,reviewed_sha);
            receipt["dependency_sha256"]=decoded->seen;error.clear();return receipt.dump();
        }
        V2Need(result->character&&result->character_binds_player&&result->player_spawn&&
            result->additional_actors.size()==2,"V2 decoded actor inventory mismatch");
        json rows=json::object();
        const auto record=[&](const std::string& id,const json& j,const NativeActorBinding& binding){
            V2Need(binding.character&&binding.character_locomotion&&binding.character_walk_support&&
                binding.character_pose_hz>0&&!binding.character_pose_hz_by_state&&
                binding.character_spring_roots.empty()&&binding.character->garment_contacts.empty(),
                "V2 unsupported decoded profile: garment contacts, secondary physics or missing humanoid locomotion");
            V2Need(binding.character_runtime_sha256.size()==64&&binding.character_material_sha256==j.at("material_profile").at("sha256").get_ref<const std::string&>()&&
                (j.contains("identity_profile")?binding.character_identity_sha256==j.at("identity_profile").at("sha256").get_ref<const std::string&>():binding.character_identity_sha256.empty()),
                "V2 decoded binding digest mismatch");
            json motion=json::object();
            for(auto k:{"idle","move","air"})motion[k]=j.at("locomotion").at(k).at("sha256");
            rows[id]={{"manifest_sha256",j.at("asset_manifest_sha256")},{"glb_sha256",binding.character_runtime_sha256},
                {"material_sha256",binding.character_material_sha256},{"identity_sha256",j.contains("identity_profile")?j.at("identity_profile").at("sha256"):json(nullptr)},
                {"motion_sha256_by_role",motion}};
        };
        record("primary",doc.at("character"),*result);
        for(std::size_t i=0;i<2;++i){
            const auto& actor=result->additional_actors[i];
            const auto& entry=doc.at("additional_actors").at(i);
            V2Need(actor.id==entry.at("id").get<std::string>()&&!actor.binding.character_binds_player&&actor.binding.character_route_goal.has_value(),
                "V2 decoded peer ownership mismatch");
            record(actor.id,entry.at("character"),actor.binding);
        }
        error.clear();
        return json{{"kind","fate.project.v2.read_only_audit"},{"profile","humanoid-routed"},{"project_sha256",std::string(reviewed_sha)},
                    {"actors",rows},{"dependency_sha256",decoded->seen},{"production_admitted",false}}.dump();
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
#endif

std::optional<NativeSceneFeatureAudit> AuditNativeSceneFeatureMotionV1(const char* input,std::string_view expected_sha,
    const std::map<std::string,std::string>& expected_dependencies,std::string& error)
{
    try{
        FeatureRequire(FeatureDigest(expected_sha),"Scene feature requires explicit Project digest");
        const auto file=std::filesystem::u8path(input);
        FeatureRequire(file.is_absolute()&&file.lexically_normal()==file,"Scene feature requires canonical Project file");
        FeatureLocalDirectory(file.parent_path());
        (void)FeatureLocalFile(file,1024U*1024U);
        const auto raw=ReadOwnerLocalSceneFeatureBytes(file,1024U*1024U);
        FeatureRequire(FeatureHash(raw)==expected_sha,"Scene feature Project checksum mismatch");
        SceneFeatureClosure gate(file,expected_dependencies);
        std::optional<NativeSceneFeatureAudit> audit;
        (void)LoadNativeProjectImpl(input,error,nullptr,&gate,false,&raw,nullptr,false,&audit);
        if(audit){
            gate.Complete();
            (void)FeatureLocalFile(file,1024U*1024U);
            FeatureRequire(ReadOwnerLocalSceneFeatureBytes(file,1024U*1024U)==raw,"Scene feature Project changed during audit");
            audit->project_dependency_sha256=gate.seen;
        }
        return audit;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}

std::optional<NativeProject> LoadNativeProject(const char* path,std::string& error,NativeProjectSource* source)
{
    return LoadNativeProjectImpl(path,error,source,nullptr);
}

std::optional<NativeProject> LoadNativeProjectForEdit(const char* path,std::string& error,NativeProjectSource& source)
{
    return LoadNativeProjectForEdit(path,error,source,nullptr);
}
std::optional<NativeProject> LoadNativeProjectForEdit(const char* path,std::string& error,NativeProjectSource& source,NativeProjectFileAccess* gate)
{
    return LoadNativeProjectImpl(path,error,&source,gate,true);
}

std::optional<NativeProject> ValidateNativeProjectDescriptor(const char* path,const std::string& proposed,
    std::string& error,NativeProjectSource& source)
{
    return ValidateNativeProjectDescriptor(path,proposed,error,source,nullptr);
}
std::optional<NativeProject> ValidateNativeProjectDescriptor(const char* path,const std::string& proposed,
    std::string& error,NativeProjectSource& source,NativeProjectFileAccess* gate)
{
    return LoadNativeProjectImpl(path,error,&source,gate,false,&proposed);
}

std::optional<NativeProject> LoadNativeProjectWithFileAccess(const char* path,std::string& error,
    NativeProjectFileAccess& gate)
{
    return LoadNativeProjectImpl(path,error,nullptr,&gate);
}


std::optional<NativeProject> ValidateNativeProjectRecipe(const NativeProjectSource& source,
    const std::string& recipe,std::string& error)
{
    return ValidateNativeProjectRecipe(source,recipe,error,nullptr);
}
std::optional<NativeProject> ValidateNativeProjectRecipe(const NativeProjectSource& source,
    const std::string& recipe,std::string& error,NativeProjectFileAccess* gate)
{
    const auto path=source.project_path.u8string();
    return LoadNativeProjectImpl(reinterpret_cast<const char*>(path.c_str()),error,nullptr,gate,
        false,&source.project_bytes,&recipe);
}

std::string ReadNativeStaticManifestRevision(const std::filesystem::path& project,
    const std::string& relative_manifest)
{
    const auto root=std::filesystem::canonical(project.parent_path());
    const auto file=ResolveStaticInstanceFile(root,root/project.filename(),relative_manifest);
    return ReadJson(file,nullptr).at("runtime").at("sha256").get<std::string>();
}
