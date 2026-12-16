# Use the original room and an explicitly supplied, pinned actor, in a disposable
# build directory. In particular, never modify the checked-in room or model.
file(REMOVE_RECURSE "${STAGING}")
file(COPY "${SOURCE}/native/fixtures" DESTINATION "${STAGING}/native")
file(COPY "${SOURCE}/systems/brick/packages/door" DESTINATION "${STAGING}/systems/brick/packages")
file(COPY "${SOURCE}/style/profiles/anime/programmable-cel-v1.json" DESTINATION "${STAGING}/style/profiles/anime")
file(SHA256 "${SHINO}" actual)
if(NOT actual STREQUAL "1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5")
    message(FATAL_ERROR "Expected the existing Fate Shino fixture revision.")
endif()
set(dir "${STAGING}/native/fixtures")
configure_file("${SHINO}" "${dir}/actor.vrm" COPYONLY)
file(WRITE "${dir}/actor.asset.json" "{\"asset\":{\"id\":\"fate.asset.shino-fixture\"},\"runtime\":{\"format\":\"glb\",\"entry\":\"actor.vrm\",\"sha256\":\"${actual}\"},\"license\":{\"id\":\"CC0-1.0\"},\"compatibility\":{\"engine\":\">=0.1.0\",\"fate_asset_protocol\":\">=0.1 <0.2\"},\"dependencies\":[]}")
file(READ "${dir}/navigation.project.json" project)
string(JSON project SET "${project}" character "{\"asset_manifest\":\"actor.asset.json\",\"position_meters\":[3.4,0,0]}")
set(motion_file "shino_arm_motion_receipt.json")
if(DEFINED WALK)
    set(motion_file "shino-mesh2motion-walk.json")
    configure_file("${WALK}" "${dir}/${motion_file}" COPYONLY)
endif()
file(SHA256 "${dir}/${motion_file}" motion_sha)
string(JSON project SET "${project}" character motion
    "{\"path\":\"${motion_file}\",\"sha256\":\"${motion_sha}\"}")
file(READ "${dir}/shino_material_profile.json" material_profile)
file(SHA256 "${dir}/shino_face_field_diagnostic.png" face_sha)
string(JSON material_profile SET "${material_profile}" materials F00_000_00_Face_00_SKIN face_field
    "{\"png\":\"shino_face_field_diagnostic.png\",\"sha256\":\"${face_sha}\",\"head\":\"J_Bip_C_Head\",\"softness\":0.05,\"seam\":0.035,\"shadow\":0.20,\"light\":0.83}")
file(WRITE "${dir}/shino_material_profile.json" "${material_profile}")
file(SHA256 "${dir}/shino_material_profile.json" style_sha)
string(JSON project SET "${project}" character material_profile
    "{\"path\":\"shino_material_profile.json\",\"sha256\":\"${style_sha}\"}")
if(DEFINED FIDELITY)
    set(source_style "${SOURCE}/style/profiles/anime")
    file(COPY "${source_style}/native-fidelity" DESTINATION "${STAGING}/style/profiles/anime")
    set(presets "[]")
    set(index 0)
    foreach(id IN ITEMS classic-cel bishoujo volumetric-anime)
        file(SHA256 "${source_style}/native-fidelity/${id}.json" preset_sha)
        string(JSON presets SET "${presets}" "${index}"
            "{\"path\":\"../../style/profiles/anime/native-fidelity/${id}.json\",\"sha256\":\"${preset_sha}\"}")
        math(EXPR index "${index}+1")
    endforeach()
    string(JSON project SET "${project}" fidelity "{\"default\":\"classic-cel\",\"presets\":${presets}}")
endif()
file(WRITE "${dir}/actor.project.json" "${project}")
if(DEFINED VERIFY_DIGESTS)
    execute_process(COMMAND "${VERIFY_DIGESTS}" -B "${SOURCE}/native/tests/character_digest_test.py"
        "${WORLD_CHECK}" "${dir}/actor.project.json" COMMAND_ERROR_IS_FATAL ANY)
    return()
endif()
if(DEFINED RUNTIME)
    # These three original diagnostic poses are deliberately not a production walk.
    file(WRITE "${dir}/fixture_idle.json"
        "{\"version\":1,\"duration_seconds\":1,\"tracks\":[{\"node\":\"J_Bip_R_UpperArm\",\"rotation_xyzw\":[[0,0,0,0,1]]}]}")
    file(WRITE "${dir}/fixture_air.json"
        "{\"version\":1,\"duration_seconds\":1,\"tracks\":[{\"node\":\"J_Bip_R_UpperArm\",\"rotation_xyzw\":[[0,0,0,-0.3826834324,0.9238795325]]}]}")
    file(SHA256 "${dir}/fixture_idle.json" idle_sha)
    file(SHA256 "${dir}/fixture_air.json" air_sha)
    string(JSON player REMOVE "${project}" character motion)
    string(JSON player SET "${player}" character binding "\"player\"")
    string(JSON player SET "${player}" character position_meters "[0,0,0]")
    string(JSON player SET "${player}" character locomotion
        "{\"move_speed_mps\":2.2,\"blend_seconds\":0.15,\"idle\":{\"path\":\"fixture_idle.json\",\"sha256\":\"${idle_sha}\"},\"move\":{\"path\":\"${motion_file}\",\"sha256\":\"${motion_sha}\"},\"air\":{\"path\":\"fixture_air.json\",\"sha256\":\"${air_sha}\"}}")
    file(WRITE "${dir}/player.project.json" "${player}")
    execute_process(COMMAND "${RUNTIME}" --smoke-project-headless "${dir}/player.project.json" COMMAND_ERROR_IS_FATAL ANY)
else()
    execute_process(COMMAND "${TEST}" "${dir}/actor.project.json" COMMAND_ERROR_IS_FATAL ANY)
    if(DEFINED WORLD_CHECK)
        execute_process(COMMAND "${WORLD_CHECK}" --check-world "${dir}/actor.project.json" COMMAND_ERROR_IS_FATAL ANY)
    endif()
endif()

if(DEFINED PACKAGE_PYTHON)
    execute_process(COMMAND "${PACKAGE_PYTHON}" -B "${SOURCE}/native/stage_native_project.py"
        --root "${STAGING}" --project "${dir}/actor.project.json" --runtime "${PACKAGE_RUNTIME}"
        --kernel "${PACKAGE_KERNEL}" --output "${STAGING}/bundle" --verify COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "./bin/fate_native_room" --smoke-project-headless "project/native/fixtures/actor.project.json"
        WORKING_DIRECTORY "${STAGING}/bundle" COMMAND_ERROR_IS_FATAL ANY)
endif()
