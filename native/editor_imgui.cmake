# bgfx pins this copy of Dear ImGui (1.93.1 WIP, MIT). The modified vendor
# imconfig.h unconditionally enables bgfx example-only hooks. Copy only the
# core sources and use Fate's config in the build tree without patching bgfx.
set(fate_imgui_vendor "${FATE_BGFX_SOURCE_DIR}/3rdparty/dear-imgui")
set(fate_imgui_build "${CMAKE_CURRENT_BINARY_DIR}/editor-imgui")
set(fate_imgui_sources)
foreach(file IN ITEMS imgui.cpp imgui_draw.cpp imgui_tables.cpp imgui_widgets.cpp
    imgui.h imgui_internal.h imstb_rectpack.h imstb_textedit.h imstb_truetype.h LICENSE.txt)
    configure_file("${fate_imgui_vendor}/${file}" "${fate_imgui_build}/${file}" COPYONLY)
    if(file MATCHES "\\.cpp$")
        list(APPEND fate_imgui_sources "${fate_imgui_build}/${file}")
    endif()
endforeach()
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/src/editor_imgui_config.h"
    "${fate_imgui_build}/imconfig.h" COPYONLY)
add_library(fate_native_imgui_core STATIC ${fate_imgui_sources})
target_include_directories(fate_native_imgui_core SYSTEM PUBLIC "${fate_imgui_build}"
    PRIVATE "${FATE_BGFX_SOURCE_DIR}/3rdparty")

add_library(fate_native_editor_input STATIC src/editor_sdl_input.cpp)
target_include_directories(fate_native_editor_input PUBLIC src)
target_link_libraries(fate_native_editor_input PUBLIC fate_native_imgui_core SDL3::SDL3)
add_executable(fate_native_editor_input_test tests/editor_sdl_input_test.cpp)
target_link_libraries(fate_native_editor_input_test PRIVATE fate_native_editor_input)
add_test(NAME fate_native_editor_input COMMAND fate_native_editor_input_test)

set(editor_shaders "${FATE_NATIVE_SHADER_SOURCE_DIR}/editor")
set(editor_shader_headers)
foreach(shader IN ITEMS vs_editor_image fs_editor_image)
    if(shader MATCHES "^vs_")
        set(stage vertex)
    else()
        set(stage fragment)
    endif()
    set(input "${editor_shaders}/${shader}.sc")
    set(output "${FATE_NATIVE_SHADER_OUTPUT_DIR}/${shader}.h")
    add_custom_command(
        OUTPUT "${output}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${FATE_NATIVE_SHADER_OUTPUT_DIR}"
        COMMAND $<TARGET_FILE:shaderc> -f "${input}" -o "${output}"
            --type "${stage}" --platform "${FATE_NATIVE_SHADER_PLATFORM}"
            --profile "${FATE_NATIVE_SHADER_PROFILE}" --bin2c "${shader}"
            --varyingdef "${editor_shaders}/varying.def.sc" -i "${FATE_BGFX_SOURCE_DIR}/src"
        DEPENDS shaderc "${input}" "${editor_shaders}/varying.def.sc" "${FATE_BGFX_SOURCE_DIR}/src/bgfx_shader.sh"
        VERBATIM
    )
    list(APPEND editor_shader_headers "${output}")
endforeach()
add_library(fate_native_editor_renderer STATIC src/editor_imgui_renderer.cpp ${editor_shader_headers})
target_include_directories(fate_native_editor_renderer PUBLIC src PRIVATE "${FATE_NATIVE_SHADER_OUTPUT_DIR}")
target_link_libraries(fate_native_editor_renderer PUBLIC fate_native_imgui_core bgfx bx)
add_library(fate_native_editor_workspace STATIC src/editor_workspace.cpp)
target_link_libraries(fate_native_editor_workspace PUBLIC fate_native_editor_renderer
    fate_native_project fate_native_scene_renderer fate_native_navigation fate_native_character_motion)
if(FATE_NATIVE_TEST_VULKAN_OFFSCREEN)
    add_executable(fate_native_editor_image_test tests/editor_image_test.cpp)
    target_include_directories(fate_native_editor_image_test PRIVATE "${FATE_NATIVE_SHADER_OUTPUT_DIR}")
    target_link_libraries(fate_native_editor_image_test PRIVATE fate_native_editor_renderer
        fate_native_project fate_native_scene_renderer fate_native_navigation fate_native_character_motion)
    add_test(NAME fate_native_vulkan_editor_image
        COMMAND fate_native_editor_image_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
    add_executable(fate_native_editor_workspace_test tests/editor_workspace_test.cpp)
    target_link_libraries(fate_native_editor_workspace_test PRIVATE fate_native_editor_workspace fate_native_editor_input)
    add_test(NAME fate_native_vulkan_editor_workspace
        COMMAND fate_native_editor_workspace_test "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/navigation.project.json")
    add_test(NAME fate_native_vulkan_editor_workspace_save
        COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${PROJECT_SOURCE_DIR}/.."
        "-DSTAGING=${CMAKE_CURRENT_BINARY_DIR}/editor-gui-save-fixture"
        "-DTEST=$<TARGET_FILE:fate_native_editor_workspace_test>" "-DRUNTIME=$<TARGET_FILE:fate_native_room>"
        "-DTEST_ARGUMENT=--save-staged-recipe" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/stage_edit_save.cmake")
    set_tests_properties(fate_native_vulkan_editor_image fate_native_vulkan_editor_workspace fate_native_vulkan_editor_workspace_save
        PROPERTIES TIMEOUT 60 LABELS graphics)
endif()
