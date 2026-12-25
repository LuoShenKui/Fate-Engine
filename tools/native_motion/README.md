# Native Walk retarget acceptance input

- Motion source: [Mesh2Motion CC0 assets](https://mesh2motion.org/) and the project's [CC0 license](https://github.com/Mesh2Motion/mesh2motion-app/blob/main/LICENSE-CC0.MD). The [published Walk GLB](https://app.mesh2motion.org/assets/human/animations/walk.glb) is pinned by its bytes in the tool; fork licenses are not used as authority.
- Model source: [Pixiv Sendagaya Shino, CC0](https://vroid.pixiv.help/hc/en-us/articles/360013482714-Sendagaya-Shino). Use the same pinned source as the existing character acceptance tests.
- The script converts 22 rotation tracks, preserves the clip timing, maps rest-space bases and adjusts the relative humanoid heading. Translation is intentionally not transferred: original Jolt movement owns root displacement. The output is a testable retargeted Walk, not sign-off for planted feet, style, or authored idle/jump animations. Assets and derived data are kept out of this repository.

The converter accepts the official GLB inputs, a local shared meshoptimizer decoder library and a new output path. For Linux, build the decoder from the existing pinned bgfx checkout:

    c++ -std=c++17 -O2 -fPIC -shared /path/to/bgfx/3rdparty/meshoptimizer/src/{vertexcodec,vertexfilter}.cpp -o /tmp/libfate-meshopt.so
    python3 tools/native_motion/retarget_mesh2motion_walk.py /asset/walk.glb /asset/Shino.vrm /tmp/libfate-meshopt.so /asset/shino-walk.json

In the opt-in Vulkan character suite set FATE_NATIVE_TEST_SHINO_VRM and FATE_NATIVE_TEST_SHINO_WALK to the local files. The default test suite continues to use the small original diagnostics without downloading anything.

## Second-rig acceptance

The same pinned source Walk can target the independent
[Pixiv Sakurada Fumiriya CC0 VRM](https://vroid.pixiv.help/hc/en-us/articles/360014788554-Sakurada-Fumiriya).
The source bytes, not the host name, are verified. For the known mirror see
[the pinned archive](https://github.com/madjin/vrm-samples/blob/e16eb187100149a315ad92c3c9968f1d5baa6c7d/vroid/beta/Sakurada_Fumiriya.vrm).

    python3 tools/native_motion/retarget_mesh2motion_walk.py /asset/walk.glb /asset/Sakurada_Fumiriya.vrm /tmp/libfate-meshopt.so /asset/fumiriya-walk.json --target fumiriya

The two rig outputs are separately cooked from the same clip. Required VRM roles
resolve to the target's unique runtime node names, with missing, duplicate and
aliased bindings rejected. Neither cross-rig foot planting nor deformation-template
reuse is implied. The original Shino path must still produce byte-identical output.

With the Shino options above, also set `FATE_NATIVE_TEST_FUMIRIYA_VRM`,
`FATE_NATIVE_TEST_RETARGET_WALK` (source GLB) and `FATE_NATIVE_TEST_MESHOPT_DECODER`.
Then run `ctest -R fate_native_vulkan_editor_motion_reuse --output-on-failure`.
The opt-in test uses the native editor authoring service and the native package
tool, not manual edits to the character/motion descriptor or an external demo.

## Authoring a custom target

Keep the motion source pinned. To use your own unscaled VRM 0.x character,
compute its SHA-256 after authoring and select it explicitly:

    python3 tools/native_motion/retarget_mesh2motion_walk.py /asset/walk.glb /asset/my-rig.vrm /tmp/libfate-meshopt.so /asset/my-walk.motion.json --target-sha256 <digest>

The converter requires all 22 mapped roles, unique node names, correctly parented
limbs, and unit-scale TRS along the mapped bones. It refuses a changed input,
missing/aliased roles, cycles and unsupported transforms instead of writing a
partial clip. Import the character in the native editor, then bind the generated
Walk alongside your own Idle and Air. This is one source clip, not a general
animation importer, VRM 1.0 support, root-motion transfer or automatic foot lock.
Inspect the gait and author contact phases for the new rig before shipping it.

### Authored Sprint

Use the [Mesh2Motion Sprint GLB](https://github.com/Mesh2Motion/mesh2motion-app/blob/main/static/assets/human/animations/sprint.glb) ([CC0](https://github.com/Mesh2Motion/mesh2motion-app/blob/main/LICENSE-CC0.MD)),
Git blob `73466a3332c7da0bbd2b9795394e071c7bd4224e`. The converter pins its SHA-256 separately from Walk.

```sh
python3 tools/native_motion/retarget_mesh2motion_walk.py sprint.glb Shino.vrm libfate-meshopt.so shino-sprint.motion.json --source-clip sprint
```

Sprint's two wrist tracks use constant STEP keys. Their orientation stays
constant after conversion; changing STEP keys are still rejected rather than
silently reinterpreted as linear. Bind the resulting project-local clip to
the editor's Sprint slot. As with Walk, Jolt owns root movement and speed;
the source supplies only the authored rotations.

### Authored street Idle and Air

The [Mesh2Motion source tree at 342da149](https://github.com/Mesh2Motion/mesh2motion-app/tree/342da14956893dab0d2a4687588c2ce09f423e01/static/assets/human/animations)
provides `idle-subtle.glb` and `jump-air.glb` under its CC0 asset license.
Both clips are separately pinned and decoded through the same verified
rotation-only converter. Shino's original model, Move, and Sprint remain
unchanged. Run from a prior dressed street project:

```sh
python3 native/tools/author_street_idle_air.py source-project new-project idle-subtle.glb jump-air.glb libmeshopt.so
python3 native/tools/verify_street_idle_air.py fate_native_room source-project/fate.project.json new-project/fate.project.json evidence
```

The diagnostic exercises actual Idle, Move, Air and landing, checks unchanged
Jolt trajectory and camera, and compares the same skinned shoe vertices.
This removes the duplicate static walk pose; it is not a claim of complete
foot contact correction or visual animation sign-off.

## Support-preserving swing time authoring

`retime_swing_phase.py` derives a native signed Move motion from an existing
calibrated player project. It remaps one authored upper-leg/lower-leg/foot
chain together while preserving every rotation value, original motion duration,
other tracks and descriptor fields. Both columns of the phase map must
increase, the end anchors must be fixed, and the affected key intervals
(including adjacent interpolation intervals) must lie outside the leg's
authored support and fade. Unsupported channels, missing tracks and a source
fingerprint mismatch are rejected. Output is a content-addressed motion plus
a separate project descriptor in the same project directory; inputs are
unchanged, concurrent publication never overwrites an existing different file.

Example from the Shino running diagnostic (the precise ranges are not a
generic recommendation for other clips or rigs):

    python3 tools/native_motion/retime_swing_phase.py /project/original.project.json /project/retimed.project.json --side left --anchors '[[0.047619047619047616,0.047619047619047616],[0.09523809523809523,0.081],[0.14285714285714285,0.16],[0.19047619047619047,0.19047619047619047]]'

The result is a candidate, not automatically selected by the engine. Validate
the full original project using the native runtime; verify both feet and
release intervals, cloth strain and residual intersections, root motion,
camera, and combined walk/run, air and sprint replay. Preserving time in the
authored support interval alone does not prove physical or artistic success.
The tool uses only the Python standard library.

    cd tools/native_motion
    python3 -B -m unittest -v test_retime_swing_phase test_retarget_rotation_contract

## Support-protected running rhythm authoring

The native Project visual-root curve supports bounded flight arcs without
changing Jolt translation or the authored Move clip. To derive a sibling
candidate from an already calibrated Project:

```sh
python3 tools/native_motion/author_flight_arc.py original.project.json flight.project.json \
  --interval .28 .47 2 --interval .73 1 3 --amplitude .015
```

Specify only original flat zero intervals outside both support phases and
fade margins; these example values are for the calibrated Shino project.
The tool preserves existing keys and all other fields, validates the signed
Move and refuses unsupported inputs or exceeding the native 32-key limit.
The standard-library unit test is registered in CTest.

For the supported normalized, signed CC0 rig with explicit Spine, Chest and
Head rotation-only tracks, optional offline counterpose authoring uses
NumPy/SciPy (not a native runtime dependency):

```sh
python3 tools/native_motion/author_torso_counterpose.py flight.project.json \
  combined.project.json --amplitude 2
```

It requires the authored right/left support intervals, preserves lower-body
tracks and original pose cadence, creates a signed sibling motion, and
counterrotates head orientation at authored keys. The candidate must still be
verified using actual runtime poses, contact/cloth constraints, all relevant
camera angles, lighting modes and editor/package paths. A successful
authoring receipt is not runtime or art acceptance. The example amplitudes
are opt-in; do not apply them indiscriminately to other rigs.
