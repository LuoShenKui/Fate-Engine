# Actual V03 native wide visual review against original B25

**Art verdict: not accepted.** This review is of four actual already rendered
native Vulkan streams, not an additional rendered or generated demo. Compare
old original B25 baseline, old B25 V2 upper-body candidate, separately reviewed
Body-v03 baseline and the exact same reviewed V2 Move on Body-v03. V03 carries
the existing original hair roles and newly composed head/apparel diagnostic;
these are **not** the newer separate L04 or F02 haircut candidates. This is a
composed-art comparison, not a controlled visual isolation of body topology.

## Exact matching and limits

The companion [source-only digest receipt](body-v03-native-wide-visual-review.json)
records each actual raw 1280×720 RGBA8 mono image digest, all 48 checked frame
hashes matching the corresponding native log, complete raw stream digests,
log digests, and actual trace rows. No private screenshot, asset, or raw pixel
data is distributed. Private analysis used equal screen-space crops and the
same linear-to-sRGB display transfer for the four sets; full frames were checked
where crops cut the hands. All 12 real selected logical frames were inspected:
26, 40, 49, 60, 71, 82, 93, 105, 118, 140, 155, 167. Same-phase images remain
separately rendered by their original binaries; no new raster was launched.

Across all four actual runs the entire 168-row `StreetCamera`, `Gait`, `Sole`
and `Support` traces and the entire 336-row `SupportSolve` trace are **byte
identical**. Thus body/root motion, gait sample timing, support and camera
positions are matched exactly for this available evidence. It does *not*
mean all skin matrices are identical (V2 intentionally changes upper body).
`StreetExpression` is pairwise exact within each B25 or V03 same-body group
but differs across the old/new composed head. Old/new face changes cannot
be interpreted as isolated body-topology improvement.

For example, actual gait phase at logical frame 49 is .849999845,
60 is .224999711, 71 is .474999666, 105 is .34999916, while final frames
155 and 167 are in the returning idle state with the same phase value
.299998641 and progressively lower Move weight. The exact camera and sole
traces plus matching capture frame hashes make the selected comparisons
reproducible, not subjective numeric scores. There is no full-motion temporal
frame-rate or jitter measurement from a sparse wide still set.

## Specific observed visual differences / remaining problems

- **Upper-body pose:** V2 changes visible arm carriage versus the original
  near-straight swinging arms; front frames 26/40/118/140 and both side
  views 49/105 show a larger elbow bend and an asymmetric arm rhythm. The
  same authored V2 upper-body pose reads similarly on V03 and old B25 in
  these wide images. V03 corrects the actual native skin fold/inversion that
  was objectively rejected in old B25 V2, but wide clothed pixels do not
  expose the underlying triangle correspondence. Do not claim a visible
  silhouette rescue from non-visible topological proof alone.
- **Hand/wrist:** main residual arm defect is art direction now, not merely
  elbow bend. At frames 49/105 the forward forearm is nearly horizontal
  and the flattened leading hand resembles a paddle/tray, with weak wrist
  break and fingers extended. Frame 93 rear oblique repeats the horizontal
  hand carriage; front 26/40/118/140 shows a conspicuous splayed open hand
  opposite. At 155/167 both hands remain spread in the standing pose. Need
  anatomically relaxed neutral hands, intentional finger curl, thumb set,
  wrist roll and balanced opposing swing. Test near hands with actual
  presented skin/garment contact, not a shader or arbitrary per-angle fix.
- **Gait and torso:** both profile frames 49 and 105 show a short/shallow
  walk-like lower-body action and upright upper torso, rather than a
  convincing running silhouette. The underlying old and new gait/sole
  traces are *exactly unchanged*; this cannot count as run improvement.
  Frame 60 profile still has a modest tucked recovery, not clear high-knee
  flight and forward momentum. Final 155/167 settling poses return to wide
  suspended arms and stiff symmetric legs, near an A-pose rather than
  relaxed standing. The separate full-run key-pose candidate needs reviewed
  native admission, real actual support and root curves, coherent pelvis/
  chest opposition, and the unchanged strict sole/cloth/skin path.
- **Shoulders/outfit:** broad straight shoulder silhouette and abrupt upper
  sleeve/torso cut remain conspicuous front 40/118/155 and rear 71/82.
  Hard horizontal chest/back band/seam, blocky purple shadow separation,
  stiff high collar and simple bow/cuffs create a uniform-like rigid shell.
  Side 60/105 shows the front/back blouse volume reading as angular panels.
  The skirt hangs with meaningful outline variation and actual dynamics,
  but plaid/seams and hem read as a simple bell with few coherent authored
  pleat folds; skirt art is not confirmed by the physical contact result.
  Rework the silhouette and cloth pattern/line/shadow design through actual
  DCC garment art, preserving signed physical ownership and boundaries.
- **Hair and face:** compared with old B25, original V03 composed hair roles
  show a rounder crown and brown strand definition in profile/rear
  frames 60/71/82/93. It still reads as a short helmet-like bob with thin
  vertical nape strips/gaps rather than the reference's coherent shoulder-
  length side-part mass. The front faces at 26/40/118 remain wide-eyed,
  with a rounded staring iris treatment, hard cheek/nose shadow patches,
  angular chin/jaw and a very simple mouth at this scale. Wide shots cannot
  establish a detailed face/eye texture or hair-contact verdict. Newer
  L04/F02 candidates were not rendered in these exact files and are not
  evaluated here; they need an independent matched close and wide gate.

## Technical proof is separate

The independent new-body pure Ozz skin acceptance passed all 99 sampled
poses (original, exact V1, exact V2) under the unchanged full-body criterion,
and the prior V02 whole-body and old B25 V1/V2 rejection records remain.
See [Body-v03 native geometry](body-v03-native-skin-review.md). The actual
separate V03 baseline/V1/V2 offscreen Vulkan full-native orbit logs and raw
images passed the existing strict verifier. Independent replay on each
without new rendering produced byte-identical receipts:

- V03 baseline `b7f6ad7c035e6da682618ce2bf174e215edf86f11ab635a95d3c80e735ba27d2`
- V03 V1 `b57539617af3c0ab820437422948dd2d5d9fddaba4a5c392d2e0a9f35c926b85`
- V03 V2 `9318cd6c281b4e3bac6829300f77be52356e9f1a539e1ca49d60a41bc04770a4`

Each had actual 168 logical/336 physical frames, 385.0276° camera sweep,
77 camera updates on held poses, 12 mono/24 independent-eye captures,
zero pin residual and zero remaining contact pairs. Maximum core sole
error .002000127 m, edge .010000040 m. Baseline/V1 cage .143285096 and
mapped .157435358; V2 .143284023 and .157434642, stable and within the
existing unchanged physical gate. These measure technical integrity and
actual render/camera execution only. No art approval, hand-drawn quality,
production admission or real hardware FPS is claimed. The separate actual
presented final blended/IK skin snapshot gate still awaits integrated
execution; pure Move plus cloth/orbit does not replace it.
