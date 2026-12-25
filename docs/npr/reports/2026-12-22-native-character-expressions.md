# Native character expression / blink acceptance receipt

Code under test: `51f8128deb80b98b24fa5f4ac0af0dabbc9955a6`, source tree
`97c420cc2e119d09753262c60fee279b4f9f53f8`, on merged baseline `33d82da`.
Linux Release runtime SHA-256
`484990e57044b6e3e97e7a286e8b02fee5f1b910546315e6eb86c00b65629b68`.
The character is the existing CC0 Shino and original native street. The reviewed
material variant SHA-256 is
`7024176ea65503c8c6f23fe7af0917900476920d2c764ef839281fe6dd4e6c7b`;
its source mesh before material repaint is
`5bad6bac03df5cb4592504ac766487d9d93e2eb3417a08e230646ea1330094d1`.
No geometry, source rig, authored expression targets, UVs, or scene are replaced.

| Gate | Result | Evidence |
| --- | --- | --- |
| Source V03-N03 | pass (native VRM0 geometry-only scope) | 14 real authored groups parsed; joy and blink bind original mesh 0 across 10 material primitives; malformed/unknown data fails closed. Legacy projects preserve neutral. |
| Compile | pass | Clean exact Linux Release build followed by 85/85 CTest (32 graphics, 137.92s; 0 failures). Earlier mixed-header build rejected, not counted. |
| CPU functional | pass | 4 import/weight tests and 12Hz exposure 60/120Hz sampling; genuine joy changes 5,738 indexed references, blink 3,032. |
| GPU functional | pass (software Vulkan) | Synthetic geometry matches baked expression color and caster pixels; actor cast cache invalidates on expression, static cache held; invalid request preserves prior image; clearing exact. |
| Integrated technical visual | pass (bounded sample) | New explicit zero expression 96/96 exact vs preceding art candidate; same body pose, camera and physics. 96 frames each authored joy, blink and timed smile/blink orbit; front joy changes 3,954 pixels, blink 2,666; left/right 45° both visible. Actual timed blink closes at frames 80–89 and reopens, 34 updates over 168 frames. Wide sprint 96 raw frames; idle/sprint all 168 facial records identical. |
| Independent package | pass | 49 verified dependency hashes; source directory moved away; native runtime replay 168 frames, identical 506 camera/physics/facial/effect telemetry lines including sprint. |
| Dedicated editor window and physical device | blocked | The new profile was verified through descriptor/runtime and export; new X11 window attempt was blocked by isolated socket setup. Prior editor functionality is not direct evidence for this new profile on physical hardware. |
| Formal art/product acceptance | blocked | Actual output shows readable smile and blink from either angle. Initial additive smile+blink caused over-closed eyelid deformation: rejected and fixed with conservative crossfade to authored blink. Mouth softens during blink. Hair silhouette and mouth details, independent mouth/eyelid mask, dynamic character art, wall/eyeline regression for new expression profile, second rig, hardware performance and final artist signoff require separate gates. |

## Reproduction

Use the existing native runtime `--smoke-project-headless` with
`FATE_NATIVE_SMOKE_STREET_CAMERA=orbit-eye`, idle-orbit flag and
`FATE_NATIVE_SMOKE_STREET_CAMERA_MORPH=bound`. The same original project is
copied into variants with no expression, explicit zero joy, full joy, full
blink, and `facial_presentation` (0.35 joy, 1.5s period, 0.25s blink).
The wide sprint variant uses `orbit-wide` and sprint input. The 1.5s period
is a diagnostic setting, not natural art direction. Use the existing raw
RGBA capture sink and `native/tools/review_shino_expression_sequence.py`
to verify real pixels, camera, sole and publication logs.

The test checks actual image and timing rather than treating a bitwise changed
pixel as attractive art. Source, compiled, functional, visual and artistic
acceptance remain separate.
