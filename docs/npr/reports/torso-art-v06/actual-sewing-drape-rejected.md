# Actual Blender panel sewing / static drape diagnostic — NOT ACCEPTED
After actual analytic A/B/C garment rejection, this uses Blender's
actual cloth-simulation authoring rather than new surface-offset or
parametric art fitting. No external model/pattern provider, no paid
plugin, no private reference pictures. Splits independent C authored
pattern by explicit panel/UV seams into front/back torso, two sleeves,
and collar facing, duplicates only exact original source vertex IDs
with loose sewing edges. Blender angle-based UV unwrap per panel scaled
to physical metric 2D rest shape by actual edge length fitting.
Artist-editable flat rest shape plus arranged collision-free C neutral
starting panels. Finite 30 N sewing, actual Blender 4.3.2 cloth solver,
actual original unchanged V04b shoulder candidate body, exact original
neck and skirt collision surfaces, self collision, old hair strict
diagnostic. No native cage or old signed garment/identity changes.

Actual 60 sequential frames, ten physical samples. Body contacts zero
every captured sample, nonseam self contacts zero (raw same-source
declared seam contact pairs separately recorded, not hidden). Skirt
pair39 at frame2, none afterward. Final diagnostic explicit source-ID
weld gives original 488/864 vertices/triangles, body/self/other source
contacts zero. BUT strict seam closure rejected: max gap6.557mm vs2mm
required, mean .815mm, final max edge stretch1.592 vs flat-rest metric,
p95 1.060, min area ratio .600. Not eligible even for neutral review.
Cannot weld away >2mm seam as an approved garment. No accepted art,
no signed rig/cloth/asset, no dynamic pose/skin simulation pass. Keep
editable split panel and actual diagnostic privately; source and actual
negative receipt reproducible. Need actual seam localization/metric
fit diagnosis and professionally authored panel refinement or seam
closure mechanism explicit, no reduced physical criteria.

Official Blender 4.3 references:
- https://docs.blender.org/manual/en/4.3/physics/cloth/settings/shape.html
- https://docs.blender.org/manual/en/4.3/physics/cloth/settings/collisions.html
- https://docs.blender.org/api/4.3/bpy.types.ClothSettings.html

Reproduce from exact prior C private editable source and source recipe:
```sh
blender -b private-editable-torso-blouse.blend -t 1 -P author_sewn_cloth_drape.py -- c-source-recipe.json NEW_OUTPUT_DIR
```
Private .blend artifacts and rendered user reference images excluded.
