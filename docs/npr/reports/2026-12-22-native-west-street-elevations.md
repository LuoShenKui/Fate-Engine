# West street elevations: finish the visible turns, not just the front

The street's original north and south shops and rear corner blocks are
existing signed meshes. The corners were visibly blank from the two
walkable garden crossings, even though the front storefronts were painted.
This pass adds a shared opaque RGB illustrated atlas with six distinct
mapped elevations: both near-shop side walls, both rear side walls,
and both road-facing rear walls. The artwork includes inset window
panes, reflected sky strokes, shutters, banding, a stone plinth,
light plaster strokes, water pipes and closed service shutters.

A single added visual-only SceneAsset carries the two-triangle surfaces
12 mm outside the host wall; the exact wall planes and original material
are checked in the input binary meshes. No original storefront file,
collider, role binding, lighting or motion changes. The atlas contains
extruded edge texels and inset UVs to limit cross-panel mip contamination.
The first four-wall pass exposed blank rear fronts; the final six-plane
variant fills those visible faces as well.

```sh
python native/tools/author_street_returns.py <fit-canopy-root> <fit-returns-root>
python native/tools/verify_street_returns.py <capture-root> --asset-only
```

The complete verifier accepts the real software Vulkan frame sequences for
both variants, both crossing spawns and the original center spawn. Reuse
the existing fixed native input and camera capture settings described in
the preceding garden report and place the logs under
`returns-proof/{fit-canopy,fit-returns}-{north,south,center}.log`,
with raw sequences under the corresponding `*-pixels` directories.
It verifies the exact replay (pose cadence, camera, root motion, grounding),
576 raw proof images (288 pairs), and a visual difference on the actual crossings.
It does not claim photorealism, final illustration quality, a physically
traversable interior behind the painted shutters, or final hardware
acceptance. Remaining art priorities are broader background detail and
consistent color/light across long views of the complete street.
