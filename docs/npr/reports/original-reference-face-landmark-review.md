# Independent original face art review against owner-supplied three views

**Art verdict: not accepted.** The reference is the owner's exact original
uploaded three-view drawing (1448×1086, SHA-256
`f28f73219b6a887c505e9cf4f4090b6996ad31fa001ab2880c38356c977bb324`).
It is a drawing, not a calibrated 3D scan, and the three depicted angles
need not be exact orthographic projections of the same measured model.
No private reference or existing native/Blender image is published here.
The [source-only manual landmark and actual image hash receipt](original-reference-face-landmark-review.json)
contains approximate visible pixel coordinates, reproducible ratios, actual
input image hashes, and their distinct capture provenance. The region
review and ratios are guides for the technical artist, not a numerical
beauty score or final target constraints.

## Actual inputs and critical provenance boundary

1. F02 real native Classic Cel close views, 640×480 (front, ±45°, ±90°),
   fixed bind-pose camera at .55 m radius, 55° vertical field of view and
   camera-relative character key light. Actual native capture receipt
   `d820ca0d5eec76b3bbb5a8712be597dafe1ed5a010a18b914aa69fbb684001dd`,
   character `140b6999c64c21911f1f9c1273d5910a364641171941ef17fd131b7f130de38d`,
   material `0a455d9e5bfd75f4ac03b2d649850d79f5651a879e6b20b2a5a4a69f6f56cbe9`.
   These use the full original **legacy B05** head (2502 vertices in its
   authoring source), L04 hair mass and separate F02 fringe. They are not
   close native renders of the later full-v3 head and not a synthetic mock.
   All 24 native images share pose digest
   `7499919e24029b69f207a5b7aaa472b9eb50bfca80e1a0f30c7eabd25a88484d`.
   Selected image bytes were independently compared to actual native receipt
   entries. No animation/physics was advanced in this close capture.
2. Full original head v3 actual Blender neutral 512×512 front, 45°, 90°
   and existing blink/smile renders, source GLB
   `b245adb770f17047e72b66af1ad2c122a69da2e6cfd36c6b6d37007b954ad8f4`,
   actual Blender receipt
   `ff2952b0daec27bcb28c118e4f0665c2ab0d16b0524ef384f787079a9a50b424`.
   These are actual imported v3 geometry, not a generated concept. Its
   Blender shading/default eye color and historical hair/garment are not
   equivalent to the native F02 close lighting, material or hairstyle.
   Existing actual full-v3 native wide runtime images prove body scene
   composition but do not have enough close head detail for precise contour
   landmarks. Do not claim a close native v3 capture from these Blender
   images or compare their color as an isolated face geometry change.

An owner-private discrepancy sheet was constructed strictly from these
actual existing images, with separate provenance labels and approximate
same-facing views; no rerender, synthetic concept, face manipulation,
projection matching or private pixels are included in this report.

## Bounded visible 2D landmark evidence

The landmarks are manually identified on displayed original image pixels,
not automatically extracted geometry or calibrated feature correspondence.
Use horizontal visible pupil-centre spacing (IOD) as a local front-view
scale, and eye-centre to visible chin-bottom vertical distance for the
left-facing profile. The eye measured is the more unobscured eye in each
front image. Eye widths use approximate visible lid corners, not extensions
of drawn lashes. Iris width is the visible colored iris, not the pupil.
Measurements are approximate ±2–4 source pixels at each picked landmark;
ratios below intentionally use only two decimals and are not exact matches,
statistical inference, perceptual scores or production acceptance gates.

| Approximate projected ratio | Owner reference | Actual F02 native legacy B05 | Actual Blender full-v3 neutral |
|---|---:|---:|---:|
| Visible eye width / IOD | .55 | .66 | .68 |
| Max aperture height / IOD | .27 | .34 | .33 |
| Visible iris width / eye width | .43 | .56 | .51 |
| Eye line to chin / IOD | 1.34 | 1.23 | 1.33 |
| Mouth width / IOD | .47 | .44 | .41 |
| Mouth line to chin / IOD | .53 | .46 | .60 |
| Lower jaw width at mouth level / IOD | 1.37 | 1.54 | 1.56 |
| Longest hair tip below chin / crown-to-chin height | .28 | .35 | .13 (historical old hair) |

The front ratio differences are large enough to guide an **initial regional
artist study**, not a command to scale the whole head. The true v3 overall
eye-to-chin proportion is already close to the target; its lower-face
shape and eye aperture remain the issue. Do not narrow cheeks at eye level
uniformly or lengthen its face globally. F02's apparent hair length already
exceeds the reference when normalized to crown-to-chin height; length alone
is not the hair-design solution.

Actual left profile landmarks are only measurable on the reference and the
actual Blender full-v3 neutral side image. F02 native ±90° hair curtains
hide much of the lip/chin/ear contour, so a native F02 profile measurement
is intentionally **unavailable** rather than guessed. The approximate
horizontal nose-tip-to-upper-lip recession normalized by vertical
profile eye-to-chin span is .18 reference vs .10 v3. Approximate horizontal
upper-lip-to-lower-front-chin recession over the same denominator is .08
reference vs .20 v3. These are image-plane contours, not direct bone/
vertex positions: they indicate deficient nose/lip/chin side definition,
not a required geometric extrusion size.

## Independent region-by-region diagnosis and suggested art priority

**1. Eyes, orbital shape, lashes, brows (highest priority).** Target eyes
are comparatively almond-shaped, with a relaxed upper lid, significant
upper outer lash weight, fine lower lid, a controlled white-to-iris ratio,
and restrained muted purple iris coloration. F02 native eyes occupy too
much horizontal and vertical facial space: very round/vigilant, large dark
pupils/irises, uniformly heavy oval line and small bright blocky catchlights.
The v3 actual neutral render retains a wide open oval and large iris;
shape rather than dye alone is the issue. Start from a shared orbital/lid
volume setup with a modestly narrower and flatter visible aperture relative
to pupil spacing, independently control visible iris coverage, tapered
upper outer lashes and soft lower-line treatment. Keep the eyebrows gently
shaped and expressive, not just a short angular stroke. The reference
includes slight tilt and deliberate asymmetrical brow visibility; preserve
underlying anatomical coherence under both ±45° views. At F02 -45° one
far eye looks narrow/tall and the large near eye reads too staring. A broad
forehead hair lobe obscures the nearby upper lid while the other direction
has the opposite problem; solve 3D lid/eye/globe volume and hair clearance,
not flattening a decal at one camera angle. Use a separate reviewed
expression/eye compression policy if required; genuine blink/smile must
retain their semantics and contact/coverage gates.

**2. Lower face, cheeks, jaw and chin.** The target has soft cheek fullness
above the mouth, then a progressive lower jaw taper and gently defined
chin (not razor point or broad round lower jaw). In F02 the jaw is a
large broad-to-sharp triangular face under strong hard shadow, with a short
lower face relative to the large eyes. Actual v3 lower jaw is fuller and
rounder, but remains wide at lip level and recedes strongly into the neck
in side view. Adjust jaw arc locally from cheek to mouth to chin with
supported chin projection; maintain cheek volume and natural soft transition
rather than one uniform `jaw width` slider or global head scaling.

**3. Nose, philtrum, lips, ear and side silhouette.** The reference nose is
readable from actual small bridge/tip and a controlled shadow, leading
through a short philtrum into distinct upper/lower lip volumes; profile
clearly shows nose, upper/lower lip steps, softly defined chin and visible
ear. F02 front nose is little more than a short dark dash; the oblique
has a large planar cheek shadow, not a finely modeled nose. Its side hair
blocks substantial anatomy, so that cannot prove good profile geometry.
The actual v3 side has a rounded nose wedge but the upper/lower lip and
philtrum barely register; the jaw/chin sweeps backward too far relative
to the mouth. Use coupled anatomical nose bridge/tip, nasolabial and lip/
philtrum control with supported chin and properly shaped ears. Keep the
mouth line gently curved and add warm lip volume/pigment, a small controlled
lower lip highlight/shadow; a width adjustment alone misses the target.
The target mouth width is already close to F02, slightly larger than true
v3; avoid exaggerated grin. Preserve actual v3 blink and smile shape keys
while moving the underlying geometry/lids/eyes and mouth surfaces together.

**4. Hair/face framing and actual inner/outer NPR linework.** Reference
has asymmetric side part, broad directional overlapping clumps, smaller
separated tapered locks, ear reveal, curled shoulder tips, controlled
painted highlights and lineweight. F02 has a continuous hair back mass,
but two heavy curtains and dark shiny streaks, blunt geometric hair ends,
a large round fringe lobe and a weak clear part. Front hair length is not
insufficient quantitatively; the flow, face framing, ear exposure and
shape rhythm are wrong. F02 profile 90 still hides most anatomy; a
coherent long bob can reveal the ear and allow readable nose/lip/chin
silhouette without implausibly forcing every lock to look like a flat
drawing. V3 Blender still has older hard cap/tubular hanging strands with
visible gaps, distinct from the F02/L04 native candidate. Do not treat
either set of hair as a successful reference reconstruction. Use broad
artist-directed 3D plates and selectively layered free clumps, directed
flattened highlight shapes, controlled tip curvature, and authored face
lineweight, with independent all-angle contacts and actual dynamic pose
verification. No new F04 candidate or later study is evaluated here.

**5. Face light, cheek color and material.** Native Classic F02 shows
large hard purple-pink planar cheek/neck chunks, harsh line weight, saturated
electric violet irises and an almost featureless pale face. The reference
has flat but intentionally shaped warmer skin planes, a small descriptive
nose shadow, understated blush and purposeful outer lashes. Articulate
regional shading/custom facial normals and facial shadow shape rather than
making the whole skin uniformly brighter or increasing specular. Separate
geometry from light: the actual full-v3 Blender light/color is a different
source, not a direct native shading comparison. High stiff collar in the
native character also exaggerates a mannequin-like chin/neck transition;
reference has an open soft collar/neck outline. This is a separate costume
art issue, not a head-mesh ratio gate.

## Next gate (no automatic promotion)

Use the original full-v3 source and actual coherent artist-editable regional
controls rather than another procedural independent head. An initial
regional orbital/lower-face study may explore roughly .8–.9 scale on the
visible aperture relative to spacing and a careful lower-jaw contour/chin
correction, but those are **study starting points**, not fixed normative
targets. Author the actual eyebrow, lashes, eye/iris, cheeks, nose/lips,
philtrum/chin and nearby expression-dependent surfaces with intentional
shape ownership. Preserve actual body/rig and face expression semantics;
run native topology, eyelid/eye/contact and mixed-expression guards without
weakening. Then capture the actual **new full-v3 source** in the same native
Classic Cel view at 0, ±45, ±90, rear and near obliques, with controlled
neutral/blink/smile and hair visibility / skin normal review. A perspective
and optional orthographic review can separate silhouette drift from camera
effects. Compare the actual images qualitatively region by region against
the owner's drawing; an attractive coherent woman across views is the
criterion, not hitting every approximate ratio. Require actual native and
artist review before production admission. Existing F02 art remains
rejected and technical test passes do not establish beauty.
