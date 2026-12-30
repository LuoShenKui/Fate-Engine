# V06c independent pattern — source pending actual Blender test
This is a separate authored pattern, not another expansion of the
original skin-derived blouse. A/B actual contact and visual rejection
remain intact; C has not yet been executed in Blender and is NOT passed.
Source Python syntax check only.

40-column original torso panels with designed waist tuck, V opening,
shared 18-edge armhole seam, lower underarm gusset bridging concave
skin-fold region, three sleeve support rings, continuous folded-back
collar band with two front lapel peaks. Explicit panel topology and
winding/UV0 islands independent of source skin mesh. Only neckline edge
is fitted by radial sample against actual source at authored curve
height; independent panel coordinates elsewhere. Each authored garment
vertex has nearest real source triangle barycentric correspondence for
identity morph transfer and source UV trace, independently authored
bone skin weight envelope, own garment topology. No old native cloth
cage/physical mapping/Brick/asset identity reused or changed. Same
quarantined V04b body and unchanged shoulder ART shape from A/B only.

Source includes strict actual 33 fullrun +33 Grip2 + neutral +3 source
morph endpoints body/garment geometry/contact gates and actual read-only
38-bone rest inspection. Existing previous A/B failures, no-native and
no-visual flags retained. Actual Python invocation once CPU slot:
```sh
blender -b body-v04b-private-study.blend -t 1 -P author_open_blouse_c.py -- source-only-full-run-recipe.json grip-source-recipe.json body-v04b-explicit-topology-map.json NEW_OUTPUT_DIR
```
No private original model or reference pixels published.
