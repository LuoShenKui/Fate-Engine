# Configure-time architecture test for the native project/authoring split.
# Check every possible target mentioned by a link generator expression, rather
# than only the active configuration. This conservative rule prevents an
# editor-only dependency from silently entering runtime via a config branch.
function(fate_link_target_closure root result)
    if(NOT TARGET "${root}")
        message(FATAL_ERROR "Fate architecture: required target '${root}' is missing")
    endif()
    set(queue "${root}")
    set(seen "")
    while(queue)
        list(POP_FRONT queue here)
        get_target_property(alias "${here}" ALIASED_TARGET)
        if(alias)
            set(here "${alias}")
        endif()
        if(here IN_LIST seen)
            continue()
        endif()
        list(APPEND seen "${here}")
        foreach(prop LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
            get_target_property(items "${here}" "${prop}")
            if(NOT items)
                continue()
            endif()
            # Also recognize opaque expressions such as $<LINK_ONLY:target>
            # and $<IF:...,targetA,targetB>. Imported aliases are normalized
            # on visit; raw system paths/flags are ignored as non-targets.
            string(REGEX MATCHALL "[A-Za-z0-9_.+-]+(::[A-Za-z0-9_.+-]+)*" tokens "${items}")
            foreach(token IN LISTS tokens)
                # A namespace :: is kept; a generator-expression : is not.
                if(TARGET "${token}")
                    list(APPEND queue "${token}")
                endif()
            endforeach()
        endforeach()
    endwhile()
    set("${result}" "${seen}" PARENT_SCOPE)
endfunction()

function(fate_assert_runtime_authoring_boundary)
    fate_link_target_closure(fate_native_authoring editor_dependencies)
    if(NOT fate_native_project IN_LIST editor_dependencies)
        message(FATAL_ERROR "Fate architecture: authoring must reuse the validated runtime project loader")
    endif()

    foreach(root fate_native_project fate_native_project_readonly_test
                 fate_native_scene_renderer fate_native_jolt_garment
                 fate_native_character_motion fate_native_navigation
                 fate_native_garment_contacts fate_native_viewport)
        fate_link_target_closure("${root}" runtime_dependencies)
        if(fate_native_authoring IN_LIST runtime_dependencies)
            message(FATAL_ERROR "Fate architecture: ${root} must not depend on fate_native_authoring (directly or transitively)")
        endif()
        if(fate_native_motion_audition IN_LIST runtime_dependencies OR fate_native_transition_preview IN_LIST runtime_dependencies)
            message(FATAL_ERROR "Fate architecture: ${root} must not depend on editor-only Motion audition/transition preview")
        endif()
    endforeach()

    # A copied authoring translation unit can evade a target-edge test.
    # Resolve actual source paths in their owning target directory; require
    # the two mutation/save implementations to belong only to authoring.
    get_target_property(authoring_sources fate_native_authoring SOURCES)
    get_target_property(authoring_dir fate_native_authoring SOURCE_DIR)
    get_target_property(project_sources fate_native_project SOURCES)
    get_target_property(project_dir fate_native_project SOURCE_DIR)
    set(authoring_paths "")
    foreach(src IN LISTS authoring_sources)
        file(REAL_PATH "${src}" path BASE_DIRECTORY "${authoring_dir}")
        list(APPEND authoring_paths "${path}")
    endforeach()
    foreach(src IN LISTS project_sources)
        file(REAL_PATH "${src}" path BASE_DIRECTORY "${project_dir}")
        if(path IN_LIST authoring_paths)
            message(FATAL_ERROR "Fate architecture: project duplicates an authoring source '${src}'")
        endif()
    endforeach()
    foreach(src native_edit_session.cpp native_recipe_save.cpp)
        file(REAL_PATH "src/${src}" path BASE_DIRECTORY "${authoring_dir}")
        if(NOT path IN_LIST authoring_paths)
            message(FATAL_ERROR "Fate architecture: missing authoring implementation '${src}'")
        endif()
    endforeach()
    message(STATUS "Fate architecture: runtime/authoring target boundary verified")
endfunction()
