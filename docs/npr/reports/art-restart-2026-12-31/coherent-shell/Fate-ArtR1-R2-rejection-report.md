# Fate character technical-art study — ArtR1 and ArtR2 (rejected)
Pinned original Fate repository handoff ed61d1ed732c80cf94f0f3c4a102136235870c18. Exact source asset SHA256 c95c7dd2eb1c1bfcbee87b19dc64ac04544be0cbc9a3ab080f16ca85e743c1cd.
Blender 4.3.2 CPU. Same orthographic camera and art lighting; 640×640, six views each. No private reference pixels or third-party mesh, no native runtime binding.

## Findings
V1 hair depth clamp visibly intersected layers. V2 coherent displacement reduced visor-like protrusions but inherited/worsened underside contact. Neither was accepted.
ArtR1 is a new approach: retired all old visible hair (retained hidden for editable provenance), created a continuous sculpted shell with asymmetrical manually authored cap/hem silhouette and six broad locks, new original packed pigments; transformed face/iris/ink/lids/smile consistently using a smooth whole-face proportional change. ArtR2 receded frontal cap, revised root rails and sculpt longitudinal flow; both versions deliberately separate from runtime code.

Neither new construction delivers the visual requirement. R1 forehead shell reads as a helmet and conceals swept roots; R2 reveals part but its upper fringe leaves a visible gap in profile, mass still blocky. Face remains unconvincing: orbital surfaces/iris appear pasted in 3/4 and side, cheek-to-mouth is mounded, chin squared. Eyelids are still legacy topology and articulation is not validated under changes. Actual R2 BVH shows continuous shell and 5 broad locks zero head intersections, fine right temple curl 234 triangle pairs. 0 degenerate triangles on inspected evaluated meshes does not imply art or runtime acceptance. **Reject both R1/R2 for production. No signed/cooked game asset.**

## Recommendation: change the representation, not the slider count
1. Design original neutral face first, with artist-approved front / 45° / side orthographic guides, orbit, zygomatic cheek, lips/philtrum, nasal bridge and jaw distinct anatomical planes. Sculpt untextured and approve silhouette/key landmarks independently before fixing topology or adding NPR. Build a topology-first retopo with closed concentric eye and mouth loops, rather than boolean apertures in generic cross sections.
2. Independent full 3D eyeballs/iris and deformable skin lids with shared stable orbital landmarks; real gaze alignment and contact in front / 45° / 90°, blink plus smile documented. Do not bake a view-specific face onto an incorrect volume.
3. Hair authored after face approval: sculpt continuous scalp volume, art-directed broad locks with geometric sweep and layered tips, section/paint flow that remains legible during 360° turn. Verify all roots and ear corridor geometrically. No numerical reference-fitting in lieu of human art judgment.
4. Native Creator parameters derive from approved master topology; Blender bridge, signed identity and runtime cook gated separately. Reject any visual result that does not meet supplied reference at neutral light; independent reviewer approval before rig/cook work. Do not spend more cycles on old hair rail tuning.

Reproduce R1/R2:
blender -b baseline.blend -t 2 --python-exit-code 2 --python sculpt_anime_shell.py -- OUTPUT_DIR
blender -b baseline.blend -t 2 --python-exit-code 2 --python sculpt_anime_shell_r2.py -- OUTPUT_DIR
Blender saves compressed editable study. All visible images generated from original source pigment; previous hidden art preserved. See exact R2 audit JSON. Reproducing is expected to yield equivalent art, not promised byte-identical Blender serialization.
