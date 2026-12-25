#include "editor_layout_preferences.h"

#include <filesystem>
#include <fstream>
#include <iostream>

int main(int argc,char** argv)
{
    if (argc!=2) return 1;
    const auto folder=std::filesystem::u8path(argv[1]);
    std::filesystem::create_directories(folder);
    const auto file=folder/"workspace-layout-test.json";
    std::filesystem::remove(file);
    if (ReadEditorLayoutPreferences(file)) return 2;
    EditorLayoutPreferences desired;
    desired.width=1500;desired.height=900;
    desired.dock={true,true,true,false,true,true,true,false,false,true,2};
    desired.layout="[Window][Fate Scene]\nPos=0,0\nSize=850,900\n\n[Docking][Data]\nDockSpace ID=0x12345678\n";
    if (!WriteEditorLayoutPreferences(file,desired) || ReadEditorLayoutPreferences(file)!=desired) return 3;
    desired.width=1000;desired.height=600;desired.dock.inspector=true;
    if (!WriteEditorLayoutPreferences(file,desired) || ReadEditorLayoutPreferences(file)!=desired) return 4;
    auto invalid=desired;invalid.width=100000;
    if (WriteEditorLayoutPreferences(file,invalid) || ReadEditorLayoutPreferences(file)!=desired) return 5;
    invalid=desired;invalid.layout="not an ImGui layout";
    if (WriteEditorLayoutPreferences(file,invalid) || ReadEditorLayoutPreferences(file)!=desired) return 6;
    const auto put=[&](std::string_view content) {
        std::ofstream output(file,std::ios::binary|std::ios::trunc);
        output<<content;
    };
    put("{invalid");
    if (ReadEditorLayoutPreferences(file)) return 7;
    put(R"({"version":2,"layout":"[Window][Fate Scene]","width":1280,"height":720})");
    if (ReadEditorLayoutPreferences(file)) return 8;
    put(std::string(600000,'x'));
    if (ReadEditorLayoutPreferences(file)) return 9;
    if (!WriteEditorLayoutPreferences(file,desired) || ReadEditorLayoutPreferences(file)!=desired) return 10;
    std::ifstream input(file,std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(input)),{});
    if (bytes.find("recipe")!=std::string::npos || bytes.find("selected_static")!=std::string::npos ||
        bytes.find("project")!=std::string::npos || bytes.find("camera")!=std::string::npos) return 11;
    input.close();
    std::filesystem::remove(file);
    std::cout<<"Editor user preferences round trip/replacement, invalid/truncated/oversized rejection, no project state.\n";
    return 0;
}
