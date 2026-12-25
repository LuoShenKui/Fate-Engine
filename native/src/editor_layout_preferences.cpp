#include "editor_layout_preferences.h"

#include <chrono>
#include <fstream>
#include <json.hpp>

namespace
{
using Json=nlohmann::json;
constexpr std::size_t MaxLayoutBytes=128*1024, MaxPreferenceBytes=512*1024;

bool Valid(const EditorLayoutPreferences& p)
{
    return p.width>=640 && p.width<=7680 && p.height>=400 && p.height<=4320 &&
        p.dock.active_side_tab>=0 && p.dock.active_side_tab<=2 &&
        p.layout.size()<=MaxLayoutBytes && p.layout.find('\0')==std::string::npos &&
        p.layout.find("[Window][Fate Scene]")!=std::string::npos &&
        (!p.dock.dock_wide || (p.dock.dock_initialized && p.layout.find("[Docking][Data]")!=std::string::npos));
}

Json DockJson(const EditorDockState& d)
{
    return {{"initialized",d.dock_initialized},{"wide",d.dock_wide},
        {"hierarchy",d.hierarchy},{"inspector",d.inspector},{"presentation",d.presentation_open},
        {"motion",d.motion},{"outline",d.outline},{"actor_light",d.actor_light},
        {"scene_light",d.scene_light},{"scene_shadows",d.scene_shadows},
        {"active_side_tab",d.active_side_tab}};
}

EditorDockState ReadDock(const Json& json)
{
    return {json.at("initialized").get<bool>(),json.at("wide").get<bool>(),
        json.at("hierarchy").get<bool>(),json.at("inspector").get<bool>(),json.at("presentation").get<bool>(),
        json.at("motion").get<bool>(),json.at("outline").get<bool>(),json.at("actor_light").get<bool>(),
        json.at("scene_light").get<bool>(),json.at("scene_shadows").get<bool>(),
        json.value("active_side_tab",0)};
}
}

std::optional<EditorLayoutPreferences> ReadEditorLayoutPreferences(const std::filesystem::path& file)
{
    try
    {
        std::error_code ec;
        const auto size=std::filesystem::file_size(file,ec);
        if (ec || size==0 || size>MaxPreferenceBytes) return std::nullopt;
        std::ifstream input(file,std::ios::binary);
        if (!input) return std::nullopt;
        // Bounded even if the file changes between size query and read.
        std::string bytes(MaxPreferenceBytes+1,'\0');
        input.read(bytes.data(),static_cast<std::streamsize>(bytes.size()));
        const auto read=input.gcount();
        if (input.bad() || read<=0 || read>static_cast<std::streamsize>(MaxPreferenceBytes)) return std::nullopt;
        bytes.resize(static_cast<std::size_t>(read));
        const auto json=Json::parse(bytes);
        if (json.at("version")!=1) return std::nullopt;
        if (!json.at("width").is_number_integer() || !json.at("height").is_number_integer()) return std::nullopt;
        const auto width=json.at("width").get<std::int64_t>();
        const auto height=json.at("height").get<std::int64_t>();
        if (width<640 || width>7680 || height<400 || height>4320) return std::nullopt;
        EditorLayoutPreferences result;
        result.width=static_cast<int>(width);result.height=static_cast<int>(height);
        result.layout=json.at("layout").get<std::string>();
        result.dock=ReadDock(json.at("dock"));
        return Valid(result) ? std::optional{std::move(result)} : std::nullopt;
    }
    catch (const std::exception&) { return std::nullopt; }
}

bool WriteEditorLayoutPreferences(const std::filesystem::path& file,const EditorLayoutPreferences& settings)
{
    if (file.empty() || !Valid(settings)) return false;
    std::filesystem::path temporary;
    try
    {
        const auto bytes=Json{{"version",1},{"width",settings.width},{"height",settings.height},
            {"layout",settings.layout},{"dock",DockJson(settings.dock)}}.dump(2);
        if (bytes.size()>MaxPreferenceBytes) return false;
        // Same directory, unique name, rename only after complete close.
        temporary=file;
        temporary+= ".pending-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        std::ofstream output(temporary,std::ios::binary|std::ios::trunc);
        output.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));
        output.close();
        if (output)
        {
            std::error_code ec;
            std::filesystem::rename(temporary,file,ec);
            if (!ec) return true;
        }
    }
    catch (const std::exception&) {}
    if (!temporary.empty())
    {
        std::error_code ec;
        std::filesystem::remove(temporary,ec);
    }
    return false;
}
