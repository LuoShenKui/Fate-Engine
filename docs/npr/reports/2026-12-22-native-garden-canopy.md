# West garden canopy: presentation without physics changes

The west garden now has individually shaped, layered tree clusters and low
hedges above the wall instead of the original series of opaque green boxes.
Directional color bands and irregular lobes are authored into the scene GLB,
so they do not switch colors or turn toward the camera. The raised crowns and
lower hedge are separate: the first crown-only pass exposed bare poles in
the follow shot. No texture pack or runtime lighting change is needed.

The original road GLB preserves its entire binary chunk and primitive order.
Only the one west-only shrub material becomes transparent; the signed mesh
still contributes the same geometry to Jolt and Recast. The new hand-authored
GLB is a separate visual-only instance, not a new wall or collision boundary.
The original collision is intentionally conservative behind the garden wall,
where none of the replaced shrub volume is a playable surface.

Run the generator inside the same project pipeline:

```sh
python native/tools/author_garden_canopy.py <fit-garden-root> <fit-canopy-root>
```

For geometry/source isolation, place both roots side by side under a capture
root and use `verify_garden_canopy.py <capture-root> --asset-only`.
The full verification expects the native orbit and sole trace with explicit
camera binding and the renderer's raw sequence. Start at original center
and at the north/south crossing spawns `(-14.25,-.15,±3.48)` in separate
temporary copies, and replay identical input before/after. Keep the before
and after traces under `canopy-proof/{fit-garden,fit-canopy}-{course}.log`
and the matching raw sequence under
`{fit-garden,fit-canopy}-{course}-pixels` beside that directory. The verifier
rejects invalid frame bytes, camera/position divergence, loss of grounding or
an unexplained change dominating a main-street frame.

Scope: western garden near-field silhouettes only. Blank outer shop
returns, global lighting/color continuity, real-device quality, art
acceptance and the formal playable Demo remain open.
