# D2 matched actual sewing seams — strict REJECT
One separate pattern/constraint correction based on D1 actual seam
localization, not solver force or gate changes. 93 declared source
seam edges use identical actual C edge physical lengths; bounded
2D constraint projection and interior harmonic displacement reduced
max mismatch 1.953478 -> .006893 mm, min flat triangle area ratio
.892908 and no orientation flips, max pattern displacement3.765mm.
55 structural seam source IDs assign their duplicate panel vertices
one actual C common target with existing strongest pin weight. Pin
count150 ->164; all nonstructural seam samples stay free. 30 N finite
sewing force, body/neck/skirt collision, self collision and 2mm seam gate
unchanged. No forced proximity weld or native cage.

Actual Blender 4.3.2 sequential 60 frames, ten measured samples.
D1->D2 final worst seam gap6.557 ->3.992mm, mean .815 ->.773mm,
15 ->14 of100 seam edges exceed2mm. D1 worst collar source330
6.557 ->3.588mm despite common0.65 anchor; new worst shoulder270
3.992mm (common0.45 pins), shoulder290 3.937mm; unpinned gusset170
3.326mm. Body contacts0 and nonseam self0 all measured samples;
transient other contacts skirt37/1/2 at frame2/4/18, thereafter0.
Final diagnostic source-ID mean weld body/self/other0, min area .546,
edge stretch max1.599 and p95 1.059. All-sample contact criterion
false, max seam closure >2mm, neutral review eligibility false;
no dynamic/skin/native/art acceptance. Mean gap does not permit
hiding failed seam pair.

Freeze further seam or procedural-fit parameter tweaks. Actual drape
visual diagnosis only; next production direction a real artist-owned
2D pattern with believable lapel/shoulder/waist design, or a reusable
Blender authoring interface for pattern/seam/collision review rather
than another generated garment. Existing signed asset unchanged.
