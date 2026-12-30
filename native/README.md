> 当前集中建设 Native Runtime 和编辑器接入，独立 Demo 制作暂缓。
>
> 架构与接入状态见 [技术栈](../docs/architecture/native-tech-stack.md) 和 [验证记录](../docs/architecture/native-room-acceptance.md)。编辑器默认界面可填写本页构建所得的可执行文件及项目 JSON 的绝对路径，点击运行、停止或重启。源码构建和运行无需 Unity。
>
# Fate Native Room

This is the first standalone Native Runtime bootstrap. It is deliberately separate from the legacy root CMake target and does not start Unity or Unreal.

## Current milestone

- **N0 — Native Window & Build:** the SDL3 + bgfx Native Room target builds on Windows, macOS and Linux CI.
- **N1-A — Shader compiler smoke test:** macOS CI builds the pinned upstream bgfx `shaderc` tool and compiles a minimal three-band cel-shading vertex/fragment pair to Metal shader binaries.

The interactive Fate Room is still in development. macOS can open a static GLB in a native window through a neutral Metal geometry pass. Projects can select an Anime Ramp profile to render with the shared Fate ramp function.

## Build

Requirements: CMake 3.30+, a C/C++20 compiler, Rust/Cargo with Rust 2024 support, Git, and platform graphics SDK/development headers required by bgfx.

    # Configure the standalone Native Room project.
    cmake -S native -B build/native -DCMAKE_BUILD_TYPE=Release

    # Build the Native Room executable and, on macOS, compile the Metal shader smoke-test pair.
    cmake --build build/native --config Release --parallel

    # Run the executable (Windows may place it under a configuration subdirectory).
    ./build/native/fate_native_room

To verify graphics initialization and the frame loop on a desktop session, run:

    ./build/native/fate_native_room --smoke-test

The command checks the active renderer, runs 120 fixed physics steps and submits the corresponding clear frames through Flecs. It checks that a falling Jolt sphere settles on a static floor and that miniaudio produces a finite stereo PCM signal. The audio check uses an offline engine, so it runs without speakers. The same smoke test bakes a navigation mesh from triangles, finds a route around a gap, and rejects the center of that gap as an endpoint. It also samples two ozz-animation clips, blends them, and verifies the model-space transforms of a two-joint skeleton.

To inspect the original navigation fixture without opening a graphics window, or run the full smoke test using the file-backed geometry:

    ./build/native/fate_native_room --inspect-glb native/fixtures/navigation_ring.glb
    ./build/native/fate_native_room --view-glb native/fixtures/navigation_ring.glb
    ./build/native/fate_native_room --smoke-test native/fixtures/navigation_ring.glb

The fixture uses one indexed floor tile instanced under a translated parent. Eight tiles form the room outline and leave the center cell empty. The initial GLB reader handles static triangle geometry with embedded buffers in the selected scene and flattens instance transforms into world-space vertices. The macOS smoke test reads GPU pixels back and requires both floor color and visible background in the center gap. Material binding, skinning and Fate package validation are separate runtime steps.

The CMake target and this smoke test have been verified on macOS ARM64 with Metal. The same build generated both Metal shader binaries. A normal launch also opened the macOS default playback device.

## Start an empty native project

Run `fate_native_room --editor` on a platform with the native editor shader backend.
Use **New Project** to create a new folder beneath an existing directory. The
editor creates the standard Project, Recipe, and Brick lockfile with no actors,
world geometry, or Brick instances. Open the same project later with
`--edit-project path/to/fate.project.json`.

To bind the first environment, place an already cooked Fate Scene Asset
manifest (`.asset.json`) and its GLB inside the project folder. From the empty
editor, choose it in **Browse Scene Assets** and click **Bind First Environment**.
The editor validates it through the normal runtime loader, then atomically
writes the binding to the Project descriptor; it does not replace the Recipe.
An invalid binding does not write the descriptor. The editor can open a truly
empty project, but the runtime and bundle loaders still require an environment.
For raw environment GLB files, use **Import GLB** and fill in provenance and
license details. Use **Place Static Asset** to place more cooked Scene Assets
and edit them in **Static Instances**. A saved project with a player spawn can
also run without a door Brick. Use **Player Spawn** with any bound environment,
enter the world-space feet position in metres on walkable ground, and apply it.
Play uses the current edit, **Undo** and **Redo** include spawn edits, and
**Save** persists the spawn in the existing Recipe. A spawn does not by itself
assign a character model to the player.

With a saved environment and no character, copy a cooked **CharacterAsset**
manifest and its embedded skinned GLB into the project. Open **Add Character**,
click **Browse Character Assets**, choose the manifest, set **Position XYZ
(metres)** and click **Bind Character**. The runtime verifies the rig and payload
before the editor saves the scene binding to the Project descriptor. The Recipe
is not rewritten. To start with raw files instead, choose **Import Character**
and select a self-contained skinned GLB or VRM with authored normals. Fill in
the provenance, license and position. The editor copies the exact bytes under
the project and writes the normal CharacterAsset manifest before binding;
the original file is no longer needed. It does not convert external textures,
retarget animations or replace an actor. To control the placed actor, set and
save a Player Spawn, then use **Assign Player Avatar** and confirm
**Assign and Save Project**. This moves the actor to that spawn in the viewport
and in Play, retaining the same model and its project-local assets. An actor
with an authored route is intentionally not converted. Runtime movement does
not create idle, walk or jump animations automatically. To bind existing cooked
native motion files, copy them into the Project folder, name them
`*.motion.json` for browsing, and use **Player Motions**. Select the Idle, Move
and Air clips and **Validate and Save Motions**. The editor verifies each file
against the assigned skeleton and saves all three slots together; an invalid
slot leaves the entire saved setup intact. Under **Character motion preview**,
choose a role to scrub or play a clip without editing any source file. Use
only assets that permit the intended distribution: cooked motion filenames
and digests do not grant those rights.

Use **Export Project** after saving to build a relocatable native package.
The licensed project dependency closure is checked by the bundled Python 3.11+
export tool. The exported runtime itself does not require Python.

## Fate Project

    ./build/native/fate_native_room --check-project native/fixtures/navigation.project.json
    ./build/native/fate_native_room --check-world native/fixtures/navigation.project.json
    ./build/native/fate_native_room --check-save native/fixtures/navigation.project.json /tmp/fate-test.snapshot.json
    ./build/native/fate_native_room --view-project native/fixtures/navigation.project.json
    ./build/native/fate_native_room --smoke-project native/fixtures/navigation.project.json

A version-1 project links a Recipe, a Brick lockfile and a JSON Fate Asset Manifest. Project paths are relative to the project file. The local-development lockfile uses `file://` directory sources relative to the lockfile; its `checksum` pins the Brick manifest bytes. The Asset Manifest resolves the GLB relative to itself and pins its bytes through `runtime.sha256`.

The loader checks Brick identity, version, license and compatibility, and resolves the door's initial locked parameter from the Recipe or manifest default. The fixture pins the canonical door Brick in `systems/brick/packages/door/`. The loader currently supports local directory sources and direct Brick dependencies, with contract 0.1 and the fixture's engine compatibility declaration. Packed distributions and transitive dependency resolution are later runtime steps.

CMake builds the Rust `fate_world_kernel` process beside the executable. It owns the door state and executes the existing `DoorBrick` rules. The Recipe's `position_meters` places the first door hinge. The viewer uses the resulting state for both the visible door panel and its Jolt collider.

In the project window, **WASD** moves and **Space** jumps. **E** interacts with the first door within reach, **L** toggles its lock for development, **F5** saves, and **F9** reloads the snapshot. The viewer stores a separate save for each project path under the OS preference directory. The headless save check opens the door, persists its state, starts a new Rust process, and verifies restoration. The Metal project smoke check also verifies the closed and open panel orientations through GPU pixels and queries the same passage in Jolt before and after opening. The Recipe can define a player spawn in meters. The smoke project uses a Jolt capsule against the GLB triangle mesh and the door collider, and checks rejection from outside the trigger, a jump, and passage after opening. The viewer tracks the character marker with a third-person camera. Hold the right mouse button and drag to orbit, scroll to move between a full-body and upper-body shot, use **C** to switch to an overhead view, and move relative to the camera with **WASD**. A Jolt ray adjusts the camera boom when scenery blocks it. Zoom follows the existing Jolt collision checks and does not alter the character movement controls. Falling below the level returns the character to the Recipe spawn. The project smoke test uses Metal readback to check the tracked character in perspective.

## Fate Anime Ramp

The fixture's `anime_ramp_profile` field points to the shared `style/profiles/anime/programmable-cel-v1.json`. The project viewer starts in `NPR_ARTISTIC / ANIME` when a profile is present. **N** toggles between this Ramp and the neutral geometry view. **O** toggles the Anime outline on the door and character proxies. Rendered floor, door, and character placeholder use the `Stone`, `Wood`, and `Cloth` material semantics.

The Metal fragment shader compiles the MPL-2.0 `FateRamp.hlsl` from the Fate shared shader source tree and binds the project's colors, thresholds, softness, and antialias flag. The native outline pass compiles the shared MPL-2.0 `FateOutline.hlsl` and applies pixel-space hull extrusion to the closed door and character proxies. Opaque geometry writes depth first. The outline uses the depth buffer with depth writes disabled. The fixture reads a neutral frame, two Ramp bands, and outline-off/on frames at the same light setting back from Metal. Face/hair shading, skinned assets and outline validation on those assets remain separate presentation steps.

## Current platform scope

- macOS: SDL3 Cocoa window + bgfx Metal backend; CI also compiles the smoke-test shaders with the Metal profile.
- Windows: SDL3 HWND + bgfx Direct3D 12 backend; shaderc/DXIL toolchain is not enabled yet.
- Linux: SDL3 X11 window + bgfx Vulkan backend; shaderc/SPIR-V toolchain is not enabled yet.
- Linux Wayland is explicitly rejected in this first build until the bgfx Wayland build and runtime path are separately validated.

The executable logs the actual bgfx renderer. If the requested backend fails to initialize, it exits with an error; it does not silently switch renderers.

## Standalone macOS preview

With Python 3.11+ and the native build configured on macOS:

    python3 native/package_preview.py --build-dir build/native --output-dir build/native-preview

The script builds and stages a standalone app, includes the project files, Rust kernel, source and dependency notices, then produces an ad-hoc signed ZIP and SHA-256 file. The output directory must be empty. The bundle records the architecture and minimum macOS version of the built executables. Launch the app to open the bundled project, or pass `--smoke-bundle` to its executable for automated verification.

## Dependency pins

- SDL3: `4efb4a0d95e8187a77f2574d197e6843e483c5bf` (release-3.4.22)
- bgfx.cmake: `9784f157d075413b13612c14c26d4c0893ab9f26`
- Flecs v4.1.6: `fb55f3c25660425cfe1bc4cf5e6bff8b3f18a9b8` (static ECS and frame scheduler)
- Jolt Physics v5.7.0: `cf16769bb0ede9c45d57d06068ff0689e9702f5c` (static rigid body simulation at 60 Hz)
- miniaudio 0.11.26: `877ea4a7c2601c7b0f2a44e83dfac42e6470fea6` (device and mixer, Unlicense option)
- Recast Navigation v1.6.0: `6dc1667f580357e8a2154c28b7867bea7e8ad3a7` (Recast baking and Detour queries)
- ozz-animation 0.17.0: `744eb9d99f606eda849acb0b1204f7a3dc20bca1` (skeleton pose sampling and blending)
- cgltf v1.15: `360db1a95480fe102ae9c69b27c5d101167ff5ba` (GLB parsing and accessor decoding)
- PicoSHA2 v1.0.1 provides file SHA-256 verification. The locked ozz-animation tree also supplies the vendored nlohmann JSON 3.11.3 header.
- bgfx.cmake internally pins bx, bimg and bgfx source commits in its CMake FetchContent declarations.

All Native dependencies and the shader compiler's vendored source dependencies are recorded in `dependencies.lock.json` and checked against the central dependency policy. The shader compiler is a build-time tool; its transitive dependencies are not automatically part of the shipped runtime.

### Linux Vulkan offscreen acceptance

Linux builds the same native geometry and outline shaders as Metal, targeting
Vulkan SPIR-V with the pinned bgfx shader compiler. This is not the Windows
shader path. To run the existing project smoke without a desktop window, build
the Linux native target with a working Vulkan ICD selected and run:

```sh
build/native/fate_native_room --smoke-project-headless native/fixtures/navigation.project.json
```

For CI on a known Vulkan host, configure with
`-DFATE_NATIVE_TEST_VULKAN_OFFSCREEN=ON` to register the real pixel check.
The check requires Vulkan and compares offscreen pixels; it never substitutes
the Noop renderer. It does not check the desktop swap chain, editor input, or
art direction. A software Vulkan ICD can provide the functional evidence
without proving hardware performance.


### Moving street camera acceptance

The native camera CTest covers wheel framing, collision shortening, a measured
close orbit of more than one turn, and equal Jolt motion with and without orbit.
It does not validate how the pose or outline looks. With the authored street and
the real Shino Walk configured at 12 Hz, exercise the same placed cameras and
grounded movement through the native Vulkan runtime:

```sh
python3 native/tools/verify_street_camera.py BUILD/fate_native_room   STREET/fate.project.json OUT/street-camera
```

Add `--sprint` only for a street configured with sprint and smear. The script
compares fixed close, orbiting close and orbiting wide views on identical world
input. It measures actual eye and target positions, not commanded mouse delta,
and checks for camera motion during held poses, exact movement and cadence
equality, and unchanged project bytes. Sprint also checks a fixed full-body
view as a visible positive control. This fixture's closest fixed camera crops
the sprint hand. It must produce zero effect pixels with all three vertices
projected below the viewport on every drawable frame. Both moving views and
the fixed full-body view must show a repeatable effect. This coverage does not
require drawing the streak over the actor or overriding scene depth. Use a separate SDL window review for
near-face framing, deformation, eye/eyebrow visibility and outline stability;
software Vulkan timing is not a frame-rate or presentation sign-off.

### Bind a character material profile in the editor

For an imported character, use **Bind character material profile** in the
inspector. Put the authored JSON and any referenced face-field PNG inside the
project; the file browser lists `.material.json` candidates and the path box
also accepts other project-relative JSON names. The profile must cover the
imported slots, and a validated viewport must be ready before the descriptor
changes. The profile and its images are never rewritten by binding. Eye-line,
outline and camera-corrective tools then work on new revisions of the bound
profile. Binding is not an automatic material classifier or a quality sign-off.

### Compare signed face layers on an authored street

With signed bangs and eye-line roles, a unique face anchor, a selected 1x
Fidelity preset, and authored walk and sprint clips, run the Linux Vulkan
runtime with:

```sh
build/native/fate_native_room --capture-face-layers STREET/fate.project.json OUT/new-review
```

This diagnostic captures two phases of each clip, near and wide framing, and
seven actor-relative angles per phase. Every camera and pose is rendered
off / on / off without changing the project. The receipt records the raw
linear pixel hashes and per-case changed RGB counts. It fails if no front
samples change, the straight rear view changes, or an off replay differs.
A passing receipt is not a live 360° gameplay test, an authored corrective
shape, a scene-occlusion stress test, or an artistic sign-off.

For the authored Shino street used by NPR-07, a separate moving occlusion
regression uses the original 12 Hz walk and sprint with an opaque, visual-only
test wall. It compares the clear path, a foreground wall, and the same wall
moved aside. Face samples, camera and pose cadence are checked together.

```sh
python3 -B native/tools/verify_street_face_wall.py build/native/fate_native_room STREET OUT/new-wall-check
```

The fixture is intentionally placed for this street's recorded orbit, not for
arbitrary projects. It is written only to inspection copies. The test rejects a
negative control unless the unobstructed face actually showed eye-layer pixels
at the corresponding frame. This is a shader/scene integration regression,
not a hardware or artistic acceptance check.

### Scene shadow authoring
In the Fate Scene inspector, open **Scene shadows** under the selected Fidelity.
Strength (zero disables shadows), softness in shadow-map texels, linear RGB tint
and character casting preview the environment only. Apply authors one undoable
Recipe change; Discard returns to the applied value. Restore preset removes the
override and restores the signed Fidelity default, rather than writing zero.
Save persists `scene_shadow_overrides` by Fidelity ID, without editing signed
Fidelity profiles. Play copies the live draft; exported bundles use the saved
Recipe. An unsupported renderer reports that the requested shadow cannot be
displayed; a saved override remains portable and is not silently rewritten.

### Independent emotion lighting
Fidelity profiles may pair a declared `actor_moods` ID with a `scene_moods`
entry containing a scene world-space `key`, independent linear
`environment_tint_linear`, `sky_tint_linear`, and a complete `shadows` style.
Missing scene moods preserve legacy actor-only behavior; Base restores the
signed/Recipe base key and shadow configuration. In Play, F7 cycles Base and
the authored moods; F6 clears the previous style's mood. F10 compares plain
character presentation under the same scene lighting (not a full PBR renderer).

The inspector's Emotion preview is session-only and is copied to Play, not
Save or Export. Return to Base before editing its underlying light/shadow
parameters. An authored mood overrides the base scene values only while active.
The licensed street's signed four-mood variants can be produced via
`tools/author_street_moods.py`; set CMake's `FATE_NATIVE_MOOD_PROJECT` to that
descriptor to include the real street pixel/isolation and orbit regression.

### Author a separate painted Face shadow

The existing signed Face SDF atlas keeps its R/G directional field. An optional
blue-channel grayscale mask drives a separate painted shadow multiplier after
the Face ramp and fill, before final exposure. No mask is implicitly enabled.

Use a grayscale (mode L) PNG matching the existing Face atlas dimensions, and
a local project on which the signed Face/Skin slot already has a Face field.
The authoring tool requires Python and Pillow:

    python3 native/tools/author_face_painted_shadow.py /project/original.project.json /art/bangs-shadow.png /project/painted.project.json --slot F00_000_00_Face_00_SKIN --strength .18 --tint .55 .08 0

It packs B while preserving the source atlas R/G/A values, signs the new atlas
and material profile, and creates a separate local project descriptor without
overwriting the inputs. The original directional controls are unchanged.
Open the derived project in Fate's native Editor; **Edit painted face shadow**
edits or clears the optional strength and linear RGB multiplier through the
existing signed material revision transaction. Zero strength or no authored
style disables it. The art and all combined motion/camera/occlusion/mood
routes still require actual review.

    cd native/tools
    python3 -B -m unittest -v test_author_face_painted_shadow

### Inspect an original head through a fixed 360° pose

For a signed original character Project with one consistent verified Face rig
anchor and authored Fidelity presets, run:

```sh
build/native/fate_native_room --capture-head-360 PROJECT.json OUT/new-head-review
```

This is the existing offscreen Vulkan look-capture renderer, not a new
modeling or camera system. It explicitly freezes the original neutral bind
pose (even if the source declares a motion clip), resets expression mix,
and covers front, ±45°, ±90°, ±135° and rear. Every authored Fidelity preset
uses the same head-relative metric target, 0.55 m horizontal radius, 55°
vertical FOV and un-cropped 640×480 raster. View-dependent artist correction
and authored style-specific lighting remain visible; the receipt distinguishes
the shared bind pose from per-view rendering. The command does not step
physics/animation or modify the saved Project. The completed review records
the exact pose matrix hash, signed material/project asset and Fidelity
identities, camera coordinates, projection/crop contract, PNG and linear
framebuffer digests. A directory without the completion receipt is incomplete.

For the original's separately reviewed material candidate, use the opt-in
`native/tests/native_head_inspection_test.py RUNTIME SOURCE_PROJECT
CANDIDATE_PROJECT NEW_OUTPUT` to verify both sets of real image hashes,
matching camera/pose/Fidelity metadata, distinct exact azimuths, and original
input files unchanged. Technical angle/framing checks are not an artistic
sign-off. The existing original B05 figure still has visible aesthetic and
geometry defects (including detached collar bow at side views); this access
does not approve or fix those defects.
