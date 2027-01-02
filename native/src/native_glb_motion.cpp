#include "native_glb_motion.h"

#include <cgltf.h>
#include <json.hpp>
#include <picosha2.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

namespace
{
constexpr std::size_t max_bytes = 64U * 1024U * 1024U;
constexpr std::size_t max_nodes = 65536;

std::string NodeName(const cgltf_node& node)
{
    std::string name = node.name ? node.name : "";
    if (!name.empty()) name.resize(cgltf_decode_string(name.data()));
    return name;
}

[[noreturn]] void Reject(const char* message) { throw std::runtime_error(message); }

bool PackedFloats(const cgltf_accessor* a, cgltf_type type, std::size_t width)
{
    if (!a || !a->buffer_view || a->is_sparse || a->normalized ||
        a->type != type || a->component_type != cgltf_component_type_r_32f ||
        a->count == 0 || a->count > 240) return false;
    const auto& view = *a->buffer_view;
    if (!view.buffer || !view.buffer->data || view.data || view.has_meshopt_compression ||
        view.offset > view.buffer->size || view.size > view.buffer->size-view.offset ||
        a->stride < width || a->stride % sizeof(float) ||
        a->offset % sizeof(float) || view.offset % sizeof(float) ||
        a->offset > view.size || width > view.size-a->offset) return false;
    return a->count-1 <= (view.size-a->offset-width)/a->stride;
}
}

std::optional<CharacterMotionClip> ReadSameRigGlbMotion(std::string_view bytes,
    std::size_t clip_index, const SkinnedCharacter& rig, std::string& error)
{
    try
    {
        if (bytes.empty() || bytes.size() > max_bytes)
            Reject("Motion GLB is empty or exceeds 64 MiB.");
        cgltf_options options{};
        options.type = cgltf_file_type_glb;
        cgltf_data* raw = nullptr;
        if (cgltf_parse(&options, bytes.data(), bytes.size(), &raw) != cgltf_result_success)
            Reject("Could not parse motion GLB.");
        const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(raw, cgltf_free);
        if (data->file_type != cgltf_file_type_glb || !data->bin || data->buffers_count != 1 ||
            data->buffers[0].uri || data->buffers[0].size > data->bin_size ||
            data->extensions_required_count || !data->nodes_count || data->nodes_count > max_nodes ||
            clip_index >= data->animations_count)
            Reject("Motion GLB must embed one uncompressed buffer and contain the selected clip.");
        if (cgltf_load_buffers(&options, data.get(), nullptr) != cgltf_result_success)
            Reject("Could not load the embedded motion buffer.");
        const auto count = rig.node_names.size();
        if (!count || count > max_nodes || rig.node_parents.size() != count || rig.bind_local.size() != count)
            Reject("Invalid target rig.");

        // Unused non-unique names are allowed (e.g. decorative meshes); any
        // name on an animated ancestry path must be nonempty and unique.
        using NameMap = std::unordered_map<std::string, std::size_t>;
        const auto add = [](NameMap& map, const std::string& name, std::size_t index)
        {
            if (auto [it, inserted] = map.emplace(name, index); !inserted) it->second = max_nodes;
        };
        NameMap source, target;
        std::vector<std::string> names;
        names.reserve(data->nodes_count);
        for (std::size_t i=0; i<data->nodes_count; ++i)
        {
            names.push_back(NodeName(data->nodes[i]));
            add(source, names.back(), i);
        }
        for (std::size_t i=0; i<count; ++i) add(target, rig.node_names[i], i);

        // Memoize verified ancestry so a deep rig with many animated bones
        // does not revalidate its common ancestors for every channel.
        std::vector<std::size_t> matched(data->nodes_count, max_nodes);
        const auto match = [&](const cgltf_node* node)
        {
            const auto selected = static_cast<std::size_t>(node-data->nodes);
            std::vector<std::pair<std::size_t, std::size_t>> checked;
            std::unordered_set<std::size_t> path;
            while (node)
            {
                const auto i = static_cast<std::size_t>(node-data->nodes);
                if (matched[i] != max_nodes) break;
                if (!path.insert(i).second) Reject("Motion GLB contains cyclic bone ancestry.");
                const auto& name = names[i];
                const auto t = target.find(name);
                if (name.empty() || name.find('\0') != std::string::npos ||
                    source.at(name) != i || t == target.end() || t->second == max_nodes)
                    Reject("Motion bone and ancestors must match unique names on both rigs.");
                const auto j = t->second;
                const auto parent = rig.node_parents[j];
                if (static_cast<bool>(node->parent) != parent.has_value() ||
                    (parent && (*parent >= count || rig.node_names[*parent] != names[node->parent-data->nodes])))
                    Reject("Motion bone hierarchy does not match the target rig.");
                CharacterMatrix local{};
                cgltf_node_transform_local(node, local.data());
                for (std::size_t k=0; k<local.size(); ++k)
                    if (!std::isfinite(local[k]) || !std::isfinite(rig.bind_local[j][k]) ||
                        std::abs(local[k]-rig.bind_local[j][k]) > 0.0001F)
                        Reject("Motion bone rest transform does not match the target rig.");
                checked.emplace_back(i, j);
                node = node->parent;
            }
            for (const auto& [i, j] : checked) matched[i] = j;
            return matched[selected];
        };

        const auto& clip = data->animations[clip_index];
        if (!clip.channels_count || clip.channels_count > count) Reject("Invalid motion channel count.");
        CharacterMotionClip result{};
        std::unordered_set<std::size_t> seen;
        for (std::size_t i=0; i<clip.channels_count; ++i)
        {
            const auto& channel = clip.channels[i];
            if (!channel.target_node || !channel.sampler ||
                channel.target_path != cgltf_animation_path_type_rotation ||
                channel.sampler->interpolation != cgltf_interpolation_type_linear)
                Reject("Only LINEAR rotation channels are supported (no translation, scale or weights).");
            const auto* times = channel.sampler->input;
            const auto* rotations = channel.sampler->output;
            if (!PackedFloats(times, cgltf_type_scalar, 4) ||
                !PackedFloats(rotations, cgltf_type_vec4, 16) || times->count != rotations->count)
                Reject("Motion keys must use bounded embedded float streams with matching counts.");
            const auto joint = match(channel.target_node);
            if (!seen.insert(joint).second) Reject("Motion clip has a duplicate bone track.");
            auto& track = result.tracks.emplace_back(CharacterRotationTrack{static_cast<std::uint32_t>(joint), {}});
            track.keys.reserve(times->count);
            float previous = -1.F;
            for (std::size_t k=0; k<times->count; ++k)
            {
                CharacterRotationKey key{};
                if (!cgltf_accessor_read_float(times, k, &key.time_seconds, 1) ||
                    !cgltf_accessor_read_float(rotations, k, key.local_rotation_xyzw.data(), 4) ||
                    !std::isfinite(key.time_seconds) || key.time_seconds < 0 ||
                    key.time_seconds <= previous || key.time_seconds > 120.F)
                    Reject("Motion key times must be finite, strictly increasing and within 120 seconds.");
                float length2 = 0.F;
                for (const auto v : key.local_rotation_xyzw) length2 += v*v;
                if (!std::isfinite(length2) || std::abs(length2-1.F) > .002F)
                    Reject("Motion rotation keys must be finite unit quaternions.");
                previous = key.time_seconds;
                result.duration_seconds = std::max(result.duration_seconds, previous);
                track.keys.push_back(key);
            }
        }
        if (result.duration_seconds <= 0.F) Reject("Motion clip has zero duration.");
        error.clear();
        return result;
    }
    catch (const std::exception& e)
    {
        error = e.what();
        return std::nullopt;
    }
}

namespace
{
namespace fs = std::filesystem;
constexpr std::size_t max_motion_json = 4U * 1024U * 1024U; // Locomotion slot limit.

std::string ReadBoundedRegularFile(const fs::path& path, std::size_t limit)
{
    if (!fs::is_regular_file(fs::symlink_status(path))) Reject("Motion input must be a regular file.");
    const auto size = fs::file_size(path);
    if (size == 0 || size > limit) Reject("Motion input size is out of bounds.");
    std::string bytes(static_cast<std::size_t>(size), '\0');
    std::ifstream input(path, std::ios::binary);
    if (!input.read(bytes.data(), static_cast<std::streamsize>(bytes.size())) ||
        input.peek() != std::char_traits<char>::eof() || input.bad())
        Reject("Motion input changed or could not be read.");
    return bytes;
}

class MotionPublishSlot
{
public:
    explicit MotionPublishSlot(const fs::path& destination)
        : directory_(WriteDirectory(destination)), file_(directory_/"pending.json")
    {
        if (!fs::create_directory(directory_)) Reject("Motion asset write slot is occupied.");
    }
    ~MotionPublishSlot()
    {
        std::error_code ignored;
        fs::remove(file_, ignored);
        fs::remove(directory_, ignored);
    }
    const fs::path& File() const { return file_; }
private:
    static fs::path WriteDirectory(fs::path path) { path += ".fate-write"; return path; }
    fs::path directory_, file_;
};
}

std::optional<NativeGlbMotionSource> NativeGlbMotionSource::Open(const fs::path& file, std::string& error)
{
    try
    {
        NativeGlbMotionSource source;
        source.bytes_ = ReadBoundedRegularFile(file, max_bytes);
        source.sha256_=picosha2::hash256_hex_string(source.bytes_);
        cgltf_options options{};
        options.type = cgltf_file_type_glb;
        cgltf_data* raw = nullptr;
        if (cgltf_parse(&options, source.bytes_.data(), source.bytes_.size(), &raw) != cgltf_result_success)
            Reject("Could not parse motion GLB.");
        const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(raw, cgltf_free);
        if (data->file_type != cgltf_file_type_glb || !data->bin || data->buffers_count != 1 ||
            data->buffers[0].uri || data->buffers[0].size > data->bin_size ||
            data->extensions_required_count || !data->nodes_count || data->nodes_count > max_nodes ||
            !data->animations_count || data->animations_count > 256)
            Reject("Choose an embedded GLB with 1–256 clips and one uncompressed buffer.");
        source.clips_.reserve(data->animations_count);
        for (std::size_t i=0; i<data->animations_count; ++i)
        {
            std::string label = data->animations[i].name ? data->animations[i].name : "";
            if (!label.empty()) label.resize(cgltf_decode_string(label.data()));
            if (label.size()>160)
            {
                std::size_t end=160;
                while (end && (static_cast<unsigned char>(label[end])&0xc0)==0x80) --end;
                label.resize(end);
                label += "...";
            }
            for (char& c : label)
                if (static_cast<unsigned char>(c)<32 || c==127) c=' ';
            source.clips_.push_back(label.empty() ? "Unnamed clip" : std::move(label));
        }
        error.clear();
        return source;
    }
    catch (const std::exception& ex)
    {
        error = ex.what();
        return std::nullopt;
    }
}

std::optional<std::filesystem::path> StageSameRigMotionAsset(
    const std::filesystem::path& project_root, const std::filesystem::path& glb,
    std::size_t clip_index, const SkinnedCharacter& rig, std::string& error)
{
    const auto source=NativeGlbMotionSource::Open(glb,error);
    return source ? source->Stage(project_root,clip_index,rig,error) : std::nullopt;
}

std::optional<CharacterMotionClip> NativeGlbMotionSource::ReadClip(std::size_t clip_index,const SkinnedCharacter& rig,std::string& error) const
{
    if(clip_index>=clips_.size()){error="Select a listed motion clip.";return std::nullopt;}
    return ReadSameRigGlbMotion(bytes_,clip_index,rig,error);
}

std::optional<std::filesystem::path> NativeGlbMotionSource::Stage(
    const std::filesystem::path& project_root,
    std::size_t clip_index, const SkinnedCharacter& rig, std::string& error) const
{
    try
    {
        auto clip = ReadClip(clip_index,rig,error);
        if (!clip) return std::nullopt;
        NativeCharacterMotion sampler;
        if (!sampler.Initialize(rig, *clip)) Reject("This clip could not initialize on the player rig.");

        auto tracks = nlohmann::ordered_json::array();
        std::ranges::sort(clip->tracks, [&rig](const auto& a, const auto& b) {
            return rig.node_names.at(a.node) < rig.node_names.at(b.node);
        });
        for (const auto& track : clip->tracks)
        {
            auto keys = nlohmann::ordered_json::array();
            for (const auto& key : track.keys)
            {
                const auto& q = key.local_rotation_xyzw;
                keys.push_back({key.time_seconds, q[0], q[1], q[2], q[3]});
            }
            tracks.push_back({{"node", rig.node_names.at(track.node)}, {"rotation_xyzw", std::move(keys)}});
        }
        const auto bytes = nlohmann::ordered_json{
            {"version", 1}, {"duration_seconds", clip->duration_seconds}, {"tracks", std::move(tracks)}}.dump()+'\n';
        if (bytes.size() > max_motion_json) Reject("Converted motion exceeds the 4 MiB player slot limit.");
        const auto digest = picosha2::hash256_hex_string(bytes.begin(), bytes.end());
        const fs::path relative = "motion-"+digest+".motion.json";
        const auto destination = fs::canonical(project_root)/relative;
        const auto check_existing = [&] {
            if (ReadBoundedRegularFile(destination, max_motion_json) != bytes)
                Reject("A different file occupies the derived motion asset path.");
        };
        if (fs::symlink_status(destination).type() != fs::file_type::not_found)
        {
            check_existing();
        }
        else
        {
            const MotionPublishSlot slot(destination);
            std::ofstream file(slot.File(), std::ios::binary | std::ios::trunc);
            file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            file.close();
            if (!file || ReadBoundedRegularFile(slot.File(), max_motion_json) != bytes)
                Reject("Could not write the complete motion asset.");
            // Publish complete bytes without overwriting a concurrently created file.
            std::error_code result;
            fs::create_hard_link(slot.File(), destination, result);
            if (result)
            {
                if (result != std::errc::file_exists)
                    throw fs::filesystem_error("Could not publish the motion asset", destination, result);
                check_existing();
            }
        }
        error.clear();
        return relative;
    }
    catch (const std::exception& ex)
    {
        error = ex.what();
        return std::nullopt;
    }
}
