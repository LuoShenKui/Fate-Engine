# Station junction: walkable support and navigation
The entrance now has a separate three-box native GLB support layer for the
north branch, south branch and the station sidewalk. It uses a zero-coverage
blend material and an explicit `collision_partition: true` on the mesh instance.
The first prototype inserted the extra triangles into the existing Jolt
mesh and changed the center trajectory at micrometre scale. This revision
preserves the base collision body's exact triangles and adds independent
static bodies at partition boundaries. Recast still bakes the union, so an
agent can navigate across bodies. The original
junction art and collision stream are preserved. The support stops short
of the station interior and does not turn the entire visual street into a
collider. The garden end is explicitly outside this physical pass.

Generate from the signed native crossings project:

```
python native/tools/author_station_support.py <crossing-root> <new-root>
```

The optional CMake test values `FATE_NATIVE_STATION_CONTROL` and
`FATE_NATIVE_STATION_TRAVERSABLE` point to the real before/after descriptor
files. Build `fate_native_station_crossing_test` and run
`ctest -R '^fate_native_station_crossing$' --output-on-failure`.
The harness includes an exact comparison on the original route as well as
the original scene as a negative control: rendering a crossing does not
imply one can walk there. Both lateral approaches ascend to the front
sidewalk, stop and return without jumping; the production Jolt navigator
must follow a Recast path from the street and back. A path beyond the
authored station surface must be rejected. The existing renderer is tested
in actual street walk and sprint via `--station-support` on the signed
project pair; world coordinates and images must remain exact. The inspector shows independent
mesh collision and does not allow a silent change to box or visual-only mode.
