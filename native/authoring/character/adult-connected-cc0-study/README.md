# CC0 connected adult anatomy — actual technical reference, not Fate output

The user requested comparison against an actual human 3D model because the
old Fate face, hair and neck remain visually unacceptable. This separate
actual Blender source study uses the publicly available Blender Studio /
community Human Base Meshes v1.4.1 **CC0** anatomy benchmark, not VRoid,
Shino, the private user image, or an original Fate-authored character.
The upstream authorship and license are explicit; do not sell this result
as a new artist-created Fate sculpt.

Verified source: Blender official [asset page](https://www.blender.org/download/demo-files/),
[exact public v1.4.1 archive](https://download.blender.org/demo/asset-bundles/human-base-meshes/human-base-meshes-bundle-v1.4.1.zip).
Archive SHA256:
811f43accbb31a88266d932f8f5563b2d13586fca0ba2693aad1f5fe582b3515.
Actual extracted upstream .blend SHA256:
3c121505651140ceb4d69fd1d8923f7788ffadd81672f5be14845a5f2c75c137.

Actual selective append inspection found:
- GEO-body_female_realistic: 10,582 vertices / 10,590 faces, 10,570 quads,
  one closed connected body component from head through jaw/neck/torso and
  lower body; zero boundary/nonmanifold edges, separate bilateral 546v
  eye meshes. Original body height 1.6393m, eye width about24mm.
- GEO-body_female_stylized: 12,502 vertices / 12,500 all-quad faces, one
  closed connected body, separate very exaggerated eye width about76.7mm.
  This is not the target mature anime proportion.
- Separate realistic animation head has 3,242 vertices; only construction
  reference, not used for the connected derivative.

The actual clean derivative directly appends three exact public CC0
realistic female body/eye objects. It clears any object animation,
preserves unchanged local vertex/polygon topology and upstream multires
level3, removes the upstream display x-offset and grounds the feet in
metres. It is a separate editable anatomy source, no existing Fate rig/
skeleton, no generated hair or face, no automatic signed native asset,
no reference image in the workfile. The actual workfile is intentionally
not uploaded to this public source package (13MB and reproductible via
the exact public upstream). The source recipe and precise receipt suffice
for recovery after cloud reset.

Actual four matched orthographic Workbench neutral images cropped to
head, neck, shoulder, at diagnostic source Multires level2 (saved editable
source remains level3). The JPG is a compressed labeled composite of
these actual rendered source files, **not Fate engine output or artwork
acceptance**. Source unchanged. Body anatomy shows actual orbital sockets,
nasal/lip geometry, supported mandibular underjaw, integrated neck and
shoulder/clavicle transition; rear skull-to-neck continuous. Compared with
prior actual Fate neutral review, the old disconnected neck cylinder,
point/receding chin, large forehead and superficial eyelid planes are
visible structural defects, not a problem cured by NPR material tuning.
The CC0 human reference is still realistic and not the user's anime
heroine, and some actual clay shoulder surface shading artifacts remain.
Human art and future native binding gates remain separate.

Actual normalized geometry measurements (manual chin-region choice from
profile, not inferred semantic landmarks or user reference fit):
head height about.2159m; eye center height=.5048H and separation=.3045H;
eye diameter=.1112H, cranium width at .70H=.6987H, jaw width at .15H=.5390H,
neck width at -.08H=.5011H, shoulder width at -.30H=1.4673H. Actual
cross-section edges intersect horizontal planes, no arbitrary old
vertex correspondence. These establish a professional adult comparison,
not a numerical likeness approval.

Initial real derivative prep saved a file but **failed JSON receipt**
serialization, EXIT9 because Blender replaced the assigned object list
with objects; initial actual log digest
bcbb6768009e0533074549282d1c4f59b053eb2ee93f0553a5b791ffe8fd6a9b.
Corrected immutable object-name assignment and independently reran into
fresh output, actual derivative and four rendered frames EXIT0.
No source/visual acceptance inferred from failed first process.

## Reproduce using exact public upstream
Unzip the pinned public release and verify the above extracted SHA.
Run fresh cloud/local Blender 4.3.2 with scripts disabled:

    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 9 --python prepare_cc0_adult_derivative.py -- UPSTREAM.blend UPSTREAM.blend NEW_DERIVATIVE_DIR
    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 9 --python render_cc0_adult.py -- NEW_DERIVATIVE_DIR/Fate-adult-connected-CC0-neutral-art-source-DRAFT.blend NEW_PRIVATE_VIEWS_DIR

The optional inspect/profile source reproduces exact selective append and
actual local profile measurements. No private image or coordinates are
used in these scripts. No engine/model code replaced or source signed.
