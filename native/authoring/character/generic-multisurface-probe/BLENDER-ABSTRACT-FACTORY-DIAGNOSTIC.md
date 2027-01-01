# Actual Blender factory metadata-only diagnosis

Read-only separate Blender 4.3.2 cloud Linux factory/background one-thread
process with autoexec disabled; no existing file opened, no save, remove,
rig/witness/GLB create, or export. **Actual exit 0**.

Diagnostic script SHA-256
`2ac72894a2cad7479aad6b5cb81623a5ecd076c9d603df176ed4d7c5b98cd572`;
raw stdout/stderr SHA-256
`9bc222813e975b2b2ecf59084d56d606925c86e456aee42ab33d41476df461a5`.
The first exact6c377721 create EXIT2 is retained separately.

Observed: background true, empty loaded file path, autoexec false,
autopack false. Exactly three actual objects, each local, users1,
own named data, sole Collection parent collection:
Cube/mesh Cube; Camera/camera Camera; Light/light Light.
One Scene users1, World and Camera references.

Known non-UI factory datablock names and users:
- Mesh Cube 1; Camera 1; Light 1; Collection 1; World 1.
- Materials Material 1 and **Dots Stroke 0**.
- Images Render Result 1 and Viewer Node 0.
- LineStyle 1 and Palette 3.
- All observed non-UI IDs local, no custom keys, no animation.
- Passive factory UI shells only: eleven screens, same eleven workspaces,
  one window manager; local, no custom keys/animation.

The actual initial guard failure is the material condition
(`{Material,Dots Stroke}` vs prior subset `{Material}`); all other names
in that predicate match. The subsequent strict inventory would also
reject the actual passive default Viewer Node, LineStyle and Palette.
No actual image payload attributes were measured by this diagnosis;
the proposed source fix requires Viewer Node to be empty/unpacked,
no path, built-in VIEWER/COMPOSITING type before any removal.
Actual fixture creation not retried and stock exporter untested.

Only exact observed pristine startup roles are candidates for separately
reviewed removal before generating the fixture. Do not allow these
unused datablocks in subsequent saved/captured source. No broad guard
relaxation, no native, art or production admission.
