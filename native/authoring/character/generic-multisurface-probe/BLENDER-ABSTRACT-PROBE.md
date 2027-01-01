# Real Blender abstract multi-surface prerequisite (source only)

This is a deliberately small original engineering fixture, not anatomy or
character art. No source coordinates, weights or images from the user's
human Base or any private model. No custom GLB exporter or postprocessing.
No Blender invocation or native execution has occurred for this source
patch. Separate prior actual abstract GLB importer probe remains independent.

In isolated Blender 4.3 factory background, one thread, no autoexec:

    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python blender_generic_multisurface_probe.py -- create FRESH_SOURCE_DIR
    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python blender_generic_multisurface_probe.py -- stage SOURCE_BLEND SOURCE_SHA FRESH_STAGE_DIR
    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python blender_generic_multisurface_probe.py -- cold SOURCE_BLEND SOURCE_SHA STAGE_DIR STAGE_RECEIPT_SHA FRESH_COLD_DIR

Use canonical trusted absolute local paths. Source is explicitly a newly
created nonstageable abstract fixture; source SHA is from its create
receipt and separately verified. Creation refuses any startup object/data inventory other than pristine expected factory objects before deleting them; actual source validation requires exact designed abstract positions/UV/materials and named bone rest/weight geometry (1e-6 rest-landmark/axis roundoff bound), no unknown custom ID properties, linked assets or extra content datablocks. Factory UI shell data is not export content. All output directories are fresh private
0700, JSON exclusive 0600, no existing file overwritten. The synthetic
source has one editable armature, a nondeform structural root, four
deform joints, and three separate identity-transform mesh owners, actual
ordinary LBS modifiers, UV0 and opaque neutral materials. Body-like
surface has actual mixed half-weight on one indexed vertex; independent
left/right eye-like surfaces each explicitly unit-weight one respective
joint. All are ordinary abstract triangles.

Stage opens exact saved source, measures actual Blender matrices, hierarchy,
deform flags, loop triangle winding, actual corner normals and UV, source
mesh local coordinates converted to target float32, actual vertex weights
and material. The witness records the standard already-established bone
rest conversion `C @ rig_world @ bone_local` and mesh target-space
`(x,z,-y)` / UV V flip. It calls the existing strict raw source-witness
validator before exporting, then writes the witness before invoking the
standard Blender glTF operator. The declared expected palette policy is
shared full *deform* inventory measured from Blender source (all four
deform joints), with per-surface positive weight domains measured from
actual groups; the structural root is not a palette joint. No witness
derived from GLB bytes. Actual source witness and Blender source SHA must
remain unchanged across export.

Important first actual question: stock Blender exporter may include the
nondeform structural ancestor in its skin joint list, reparent skinned mesh
owners, pack attribute data with stride/alias or emit unsupported metadata.
This is not assumed correct. Existing strict raw verifier is unchanged.
If stock export fails or raw verification rejects, retain exact original
GLB, source witness and failure receipt when produced, and stop. Do not
delete root, relabel mesh ownership, omit attributes, rewrite exporter
bytes or weaken strict profile to manufacture success. Inspect actual
source/GLB difference before a separately reviewed normalized export-stage
copy or versioned raw profile is designed. No changes to old one-surface
handoff, runtime, native project or signed/ordinary admission.

If stage does pass, independently cold-open exact original Blender source,
recapture exact witness, require exact stage directory inventory and explicit false native/admission/art flags, and reverify exact stored GLB and proof receipt before
issuing cold result. This does not run native importer or pose; later
actual native load/SkinPosition witness needs separate source-side evaluated
rest/one small authored abstract pose and numeric comparison. Source only
until a coordinated actual Blender slot is approved.
