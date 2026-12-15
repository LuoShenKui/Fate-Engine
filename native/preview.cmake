set(preview_root "Fate Native Room.app/Contents")
set(preview_resources "${preview_root}/Resources")
set(preview_repo "${CMAKE_CURRENT_SOURCE_DIR}/..")

install(TARGETS fate_native_room RUNTIME DESTINATION "${preview_root}/MacOS" COMPONENT native_preview)
install(PROGRAMS "${FATE_RUST_KERNEL}" DESTINATION "${preview_root}/MacOS" COMPONENT native_preview)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/preview-info.plist"
    DESTINATION "${preview_root}" RENAME Info.plist COMPONENT native_preview)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/preview-readme.md"
    DESTINATION "${preview_resources}" RENAME README.md COMPONENT native_preview)

# Keep the project and lockfile paths identical between the checkout and distribution.
foreach(path IN ITEMS
    native/fixtures/navigation.project.json
    native/fixtures/navigation.recipe.json
    native/fixtures/navigation.brick.lock.json
    native/fixtures/navigation.asset.json
    native/fixtures/navigation_ring.glb
    systems/brick/packages/door/manifest.json
    style/profiles/anime/programmable-cel-v1.json
)
    get_filename_component(directory "${path}" DIRECTORY)
    install(FILES "${preview_repo}/${path}"
        DESTINATION "${preview_resources}/${directory}" COMPONENT native_preview)
    install(FILES "${preview_repo}/${path}"
        DESTINATION "${preview_resources}/Source/${directory}" COMPONENT native_preview)
endforeach()

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_SOURCE_DIR}/shaders"
    DESTINATION "${preview_resources}/Source/native" COMPONENT native_preview)
install(DIRECTORY "${preview_repo}/runtime/door_core/src"
    DESTINATION "${preview_resources}/Source/runtime/door_core" COMPONENT native_preview)
install(FILES "${preview_repo}/runtime/door_core/Cargo.toml" "${preview_repo}/runtime/door_core/Cargo.lock"
    DESTINATION "${preview_resources}/Source/runtime/door_core" COMPONENT native_preview)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/CMakeLists.txt" "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/dependencies.lock.json" "${CMAKE_CURRENT_SOURCE_DIR}/preview.cmake"
    "${CMAKE_CURRENT_SOURCE_DIR}/preview-info.plist" "${CMAKE_CURRENT_SOURCE_DIR}/preview-readme.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/package_preview.py"
    DESTINATION "${preview_resources}/Source/native" COMPONENT native_preview)
install(DIRECTORY "${FATE_SHARED_RAMP_DIR}/"
    DESTINATION "${preview_resources}/Source/style/rendering/anime"
    COMPONENT native_preview)
install(FILES "${preview_repo}/LICENSE" DESTINATION "${preview_resources}/Source" COMPONENT native_preview)

get_directory_property(preview_bx DIRECTORY "${bgfx_cmake_SOURCE_DIR}" DEFINITION BX_DIR)
get_directory_property(preview_bimg DIRECTORY "${bgfx_cmake_SOURCE_DIR}" DEFINITION BIMG_DIR)
function(fate_preview_notice name file)
    install(FILES "${file}" DESTINATION "${preview_resources}/Licenses"
        RENAME "${name}" COMPONENT native_preview)
endfunction()
fate_preview_notice(Fate-MPL-2.0.txt "${preview_repo}/LICENSE")
fate_preview_notice(SDL3.txt "${SDL3_SOURCE_DIR}/LICENSE.txt")
fate_preview_notice(bgfx.txt "${FATE_BGFX_SOURCE_DIR}/LICENSE")
fate_preview_notice(bx.txt "${preview_bx}/LICENSE")
fate_preview_notice(bimg.txt "${preview_bimg}/LICENSE")
fate_preview_notice(Flecs.txt "${flecs_SOURCE_DIR}/LICENSE")
fate_preview_notice(Jolt.txt "${jolt_SOURCE_DIR}/LICENSE")
fate_preview_notice(miniaudio.txt "${miniaudio_SOURCE_DIR}/LICENSE")
fate_preview_notice(Recast.txt "${recast_SOURCE_DIR}/License.txt")
fate_preview_notice(ozz-animation.txt "${ozz_SOURCE_DIR}/LICENSE.md")
fate_preview_notice(nlohmann-json.hpp "${ozz_SOURCE_DIR}/src/animation/offline/gltf/extern/json.hpp")
fate_preview_notice(cgltf.txt "${cgltf_SOURCE_DIR}/LICENSE")
fate_preview_notice(PicoSHA2.txt "${picosha2_SOURCE_DIR}/LICENSE")
