"""Configure a tiny real CMake graph to exercise the production boundary guard."""
import pathlib
import subprocess
import sys
import tempfile

cmake, generator = sys.argv[1:3]
guard = pathlib.Path(__file__).resolve().parents[1] / "cmake/runtime_authoring_boundary.cmake"
source = """cmake_minimum_required(VERSION 3.30)
project(FateBoundary LANGUAGES NONE)
add_library(fate_native_project STATIC src/project.cpp)
add_library(fate_native_authoring STATIC src/native_edit_session.cpp src/native_recipe_save.cpp)
if(NOT CASE STREQUAL "missing")
    target_link_libraries(fate_native_authoring PUBLIC fate_native_project)
endif()
foreach(t fate_native_project_readonly_test fate_native_scene_renderer fate_native_jolt_garment
          fate_native_character_motion fate_native_navigation fate_native_garment_contacts fate_native_viewport)
    add_library("${t}" INTERFACE)
    target_link_libraries("${t}" INTERFACE fate_native_project)
endforeach()
if(CASE STREQUAL "direct")
    target_link_libraries(fate_native_scene_renderer INTERFACE fate_native_authoring)
elseif(CASE STREQUAL "transitive")
    add_library(other_adapter INTERFACE)
    target_link_libraries(other_adapter INTERFACE "$<IF:$<CONFIG:Debug>,fate_native_authoring,fate_native_project>")
    target_link_libraries(fate_native_jolt_garment INTERFACE other_adapter)
elseif(CASE STREQUAL "alias")
    add_library(Fate::editing ALIAS fate_native_authoring)
    target_link_libraries(fate_native_viewport INTERFACE "$<LINK_ONLY:Fate::editing>")
elseif(CASE STREQUAL "duplicate")
    target_sources(fate_native_project PRIVATE src/native_edit_session.cpp)
endif()
set_target_properties(fate_native_project fate_native_authoring PROPERTIES LINKER_LANGUAGE CXX)
include("@GUARD@")
fate_assert_runtime_authoring_boundary()
"""
# Configure-only; actual native build is a separate gate. Enable CXX because
# the generator needs a real linker-language rule even for stub source files.
source = source.replace("LANGUAGES NONE", "LANGUAGES CXX")
with tempfile.TemporaryDirectory(prefix="fate-boundary-") as temp:
    root = pathlib.Path(temp)
    (root / "src").mkdir()
    for name in ("native_edit_session.cpp", "native_recipe_save.cpp", "project.cpp"):
        (root / "src" / name).touch()
    (root / "CMakeLists.txt").write_text(source.replace("@GUARD@", guard.as_posix()))
    for case, expected in {
        "positive": "runtime/authoring target boundary verified",
        "direct": "fate_native_scene_renderer must not depend on",
        "transitive": "fate_native_jolt_garment must not depend on",
        "alias": "fate_native_viewport must not depend on",
        "duplicate": "project duplicates an authoring source",
        "missing": "authoring must reuse the validated runtime project loader",
    }.items():
        result = subprocess.run([cmake, "-S", str(root), "-B", str(root / case),
                                 "-G", generator, f"-DCASE={case}"],
                                capture_output=True, text=True, timeout=120)
        combined = result.stdout + result.stderr
        if (result.returncode == 0) != (case == "positive") or expected not in " ".join(combined.split()):
            raise RuntimeError(f"{case}: unexpected configure result: {combined}")
        print(f"{case}: exit={result.returncode}; {expected}")
