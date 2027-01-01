"""Configure-only real CMake graph proof of the actual Project v2 opt-in.
Tests the production option module, not a copy. No native compilation."""
import json
import pathlib
import subprocess
import sys
import tempfile

cmake, ctest, generator = sys.argv[1:4]
module = pathlib.Path(__file__).resolve().parents[1]/"cmake/project_v2_audit.cmake"
source = '''cmake_minimum_required(VERSION 3.30)
project(FateV2Scope LANGUAGES CXX)
enable_testing()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(FATE_NATIVE_TEST_SHINO_VRM "fixture-placeholder")
set(FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT "private-fixture-placeholder")
set(Python3_Interpreter_FOUND TRUE)
set(Python3_EXECUTABLE "python3")
add_library(fate_native_project STATIC src/native_project.cpp src/other_project.cpp)
add_library(fate_native_generic_rig_semantics INTERFACE)
add_library(fate_native_runtime_client STATIC src/runtime_client.cpp)
target_link_libraries(fate_native_runtime_client PRIVATE fate_native_project)
include("@MODULE@")
get_target_property(runtime_links fate_native_runtime_client LINK_LIBRARIES)
get_target_property(project_links fate_native_project LINK_LIBRARIES)
get_target_property(project_interface_definitions fate_native_project INTERFACE_COMPILE_DEFINITIONS)
if(NOT runtime_links STREQUAL "fate_native_project" OR
   project_links MATCHES "fate_native_project_v2_audit_test" OR
   project_interface_definitions MATCHES "FATE_NATIVE_PROJECT_V2_AUDIT")
    message(FATAL_ERROR "Audit switch/target leaked into client or public link interface")
endif()
if(FATE_NATIVE_BUILD_PROJECT_V2_AUDIT)
    if(NOT project_links STREQUAL "fate_native_generic_rig_semantics")
        message(FATAL_ERROR "Opt-in decoder is missing generic semantics implementation")
    endif()
    get_target_property(audit_links fate_native_project_v2_audit_test LINK_LIBRARIES)
    if(NOT audit_links STREQUAL "fate_native_project")
        message(FATAL_ERROR "V2 audit must link only the existing project decoder")
    endif()
elseif(TARGET fate_native_project_v2_audit_test OR project_links MATCHES "fate_native_generic_rig_semantics")
    message(FATAL_ERROR "Default-off audit target must not exist")
endif()
'''
prefix="FATE_NATIVE_PROJECT_V2_AUDIT"
def invoke(args):
    r=subprocess.run(args,capture_output=True,text=True,timeout=40)
    if r.returncode:raise RuntimeError(f"Unexpected CMake error: {r.stdout}\n{r.stderr}")
    return r.stdout
with tempfile.TemporaryDirectory(prefix="fate-v2-scope-") as d:
    root=pathlib.Path(d)
    (root/"src").mkdir();(root/"tests").mkdir()
    for name in ("native_project.cpp","other_project.cpp","runtime_client.cpp"):(root/"src"/name).touch()
    (root/"tests/native_project_v2_audit_test.cpp").touch()
    (root/"CMakeLists.txt").write_text(source.replace("@MODULE@",module.as_posix()))
    build=root/"build"
    for switch,tag in ((None,"default-off"),("ON","on"),("OFF","off-after-on")):
        args=[cmake,"-S",str(root),"-B",str(build),"-G",generator]
        if switch:args.append("-DFATE_NATIVE_BUILD_PROJECT_V2_AUDIT="+switch)
        invoke(args)
        entries=json.loads((build/"compile_commands.json").read_text())
        by_name={pathlib.Path(e["file"]).name:e for e in entries}
        assert len(entries)==len(by_name), "unexpected duplicate translation units"
        expected={"native_project.cpp","other_project.cpp","runtime_client.cpp"}
        on=switch=="ON"
        if on:expected.add("native_project_v2_audit_test.cpp")
        assert set(by_name)==expected,(tag,set(by_name))
        flagged={name for name,e in by_name.items() if prefix in e.get("command"," ".join(e.get("arguments",[])))}
        assert flagged==({"native_project.cpp"} if on else set()),(tag,flagged)
        if on:
            e=by_name["native_project.cpp"]
            assert prefix+"=1" in e.get("command"," ".join(e.get("arguments",[])))
        tests=json.loads(invoke([ctest,"--test-dir",str(build),"--show-only=json-v1"]))["tests"]
        names={t["name"] for t in tests}
        assert names==({"fate_native_project_v2_audit","fate_native_project_v2_precision_clip_audit","fate_native_project_v2_dcc_precision_audit","fate_native_project_v2_control_bake_precision_audit","fate_native_project_v2_physical_closure_audit","fate_native_project_v2_generic_creator_audit","fate_native_project_v2_generic_creator_owner"} if on else set()),(tag,names)
        print(f"{tag}: private compile switch only loader={on}; audit TU and test only opt-in={on}")
