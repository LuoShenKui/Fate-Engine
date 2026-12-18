# Register the production embedded header, and optionally an isolated Metal
# source probe from the same inputs. No probe is linked or built by default.
function(fate_native_shader_header output_var shader input varying)
    cmake_parse_arguments(PARSE_ARGV 4 ARG "" "" "INCLUDE_DIRS;DEPENDS")
    if(shader MATCHES "^vs_")
        set(stage vertex)
    elseif(shader MATCHES "^fs_")
        set(stage fragment)
    else()
        message(FATAL_ERROR "Native shader needs an explicit vs_/fs_ stage: ${shader}")
    endif()
    set(include_flags -i "${FATE_BGFX_SOURCE_DIR}/src")
    foreach(dir IN LISTS ARG_INCLUDE_DIRS)
        list(APPEND include_flags -i "${dir}")
    endforeach()
    set(dependencies "${input}" "${varying}" "${FATE_BGFX_SOURCE_DIR}/src/bgfx_shader.sh" ${ARG_DEPENDS})
    set(output "${FATE_NATIVE_SHADER_OUTPUT_DIR}/${shader}.h")
    add_custom_command(
        OUTPUT "${output}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${FATE_NATIVE_SHADER_OUTPUT_DIR}"
        COMMAND $<TARGET_FILE:shaderc> -f "${input}" -o "${output}"
            --type "${stage}" --platform "${FATE_NATIVE_SHADER_PLATFORM}" --profile "${FATE_NATIVE_SHADER_PROFILE}"
            --bin2c "${shader}" --varyingdef "${varying}" ${include_flags}
        DEPENDS shaderc ${dependencies}
        VERBATIM)
    set(${output_var} "${output}" PARENT_SCOPE)
    set_property(GLOBAL APPEND PROPERTY FATE_NATIVE_EMBEDDED_SHADER_HEADERS "${output}")

    if(FATE_NATIVE_CHECK_METAL_SHADER_SOURCE)
        set(probe "${FATE_NATIVE_METAL_PROBE_DIR}/${shader}.h")
        set(checker "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/tools/metal_shader_probe.py")
        add_custom_command(
            OUTPUT "${probe}"
            COMMAND "${Python3_EXECUTABLE}" "${checker}" emit
                --shaderc "${FATE_NATIVE_HOST_SHADERC}" --sha256 "${fate_host_shaderc_expected_sha}"
                --header "${probe}" --input "${input}" --varying "${varying}" ${include_flags}
            DEPENDS "${FATE_NATIVE_HOST_SHADERC}" "${checker}" ${dependencies}
            VERBATIM)
        set_property(GLOBAL APPEND PROPERTY FATE_NATIVE_METAL_PROBE_HEADERS "${probe}")
    endif()
endfunction()
