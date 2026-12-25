# Street depth pass: station, garden and knitted skyline
No engine fork, collider, shader, or new project format. Add one editable
`visual_only` static GLB to the same painted street Recipe. The near station
gets window trim, entrance glass, plinth and awning; far houses use lower
contrast and overlapping roof silhouettes. The opposite garden end uses
layered faceted tree crowns. Shapes/colors are original CC0. Road phase,
shop windows, camera, animation and lights are not authored again.

```
python native/tools/author_street_depth.py <painted-street> <new-outside-directory>
python native/tools/verify_street_shop_rows.py <runtime> <before-project-json> <after-project-json> <proof-dir> --street-depth
```

Repeat with `--sprint`. The comparison rejects unscoped Recipe changes,
changed prior project files, a collidable placement or invalid manifest
signature, unequal camera/motion traces and a missing directional difference.
Verify original native editor Play, F10 behavior and relocated standalone
packaging separately. This pass is not a sky shader, global lighting
composition, final art sign-off or real-device performance measurement.
