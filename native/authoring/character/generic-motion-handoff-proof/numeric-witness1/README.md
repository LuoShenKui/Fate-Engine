# Actual Blender numeric motion witness (technical fixture, not production art)

Blender 4.3.2, headless one thread, factory startup and auto-execution disabled,
actual EXIT 0. No source saves or geometry edits. The three previously verified
editable synthetic Action source files and neutral asset/plan/GLB/stage receipt,
three Action plans/unsigned motions/receipts/cold receipts, the aggregate prior
create/cold receipts and both canonical authoring modules were checked against
23 exact pre-pinned SHA256 digests before and after this new read-only run.

For each Action, the existing canonical source review independently reran and
emitted exactly the prior canonical motion and receipt bytes (verified in
memory). The original Action was then freshly opened, not regenerated from
JSON, and the evaluated dependency graph yielded real bone model-space matrix
rows. All 27 raw bone-name dictionary digests matched the prior actual proof.
Each clip has nine samples, seconds 0,.125,.25,.375,.5,.625,.75,.875,1.
Five are authored keys, four are midpoints. Endpoint1 is sampled at the actual
terminal Blender key; its complete 20-node rows exactly equal endpoint0.

The 18 bone model matrices are C @ evaluated_armature_world @ evaluated_bone
with C mapping a Blender vector (x,y,z) to native (x,z,-y). The mesh and armature
object matrices are C @ evaluated_object_world @ inverse(C); both are actual
identity, not filled from the motion JSON. The exact GLB node indices and
parents are specified in node_mapping: indices0..17 deform bones, index18 mesh,
index19 armature. The nested row-major 4x4 values multiply column vectors;
transpose when flattening in column-major storage. No native runtime or skin
sampling was performed in this witness, and no signing, art approval or
production character acceptance is implied.

Reproduce with the exact prior locally retained synthetic fixture files and
the pinned authoring modules; capture.py verifies every hash and requires a
fresh NEW_JSON path. Example (arguments are local directories supplied by the
operator, not included user/asset paths):

    PYTHONDONTWRITEBYTECODE=1 blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 1 --python capture.py -- MODULE_DIR NEUTRAL_DIR ACTION_DIR NEW_JSON

Output SHA256:
a716e7ce9711e5db19476a8dfaf7b913e1e6ac42316b334bc35a2ce46b16f8ab
Actual raw log SHA256 (retained separately, local paths only sanitized in the
included copy):
3fb0a50478286d8aba59c8ac4f720e8a7388621ebd7c61bb3301432c54c3b76e
