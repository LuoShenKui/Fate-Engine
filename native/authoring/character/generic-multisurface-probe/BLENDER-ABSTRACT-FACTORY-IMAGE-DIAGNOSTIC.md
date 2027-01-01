# Actual read-only factory image metadata diagnosis (trial 2)

Separate actual Blender 4.3.2 factory-startup/background, one thread,
autoexec disabled, no prior file loaded; no image pixels read, no
deletion, create, save, render, witness or GLB operation. **Exit 0.**

Diagnostic script SHA-256
`6619f3d1bc4d0cee17be1189cc5c5bc4a804abe79f5c914a317d496ffd30661a`;
raw log SHA-256
`2ae6b29cf85cf82296284884cb0bc5b4e39e8261bd6a5343b2e6ec60b5947468`.

Exact observed built-in image metadata:

| name | type | source | users | has_data | reported size |
| --- | --- | --- | ---: | --- | --- |
| Render Result | RENDER_RESULT | VIEWER | 1 | false | 0 x 0 |
| Viewer Node | COMPOSITING | VIEWER | 0 | false | 256 x 256 |

Both local, nonanimated, no custom properties, both filepath and
filepath_raw empty, packed_file false, packed_files 0. Background true,
loaded file path empty, autoexec/autopack false.

Actual trial2 mismatch is exact factory Viewer Node's **nominal 256x256**
size despite has_data=false and no packed/external path. This is not
evidence of a pixel payload or image data. Accept this exact nominal
size only in the pristine verified Viewer Node slot, keep every
no-data/no-file/no-packed guard, and remove it from fresh generated
source as already designed. Render Result remains exactly 0x0. Captured
source remains strict, no Viewer Node. No create retry or stock export
occurred in this read-only diagnosis. Prior exact CREATE failures remain
separate.
