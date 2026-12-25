"""Exercise real static-prop authoring through Jolt and Recast without a GPU."""
import json
import struct
import subprocess
import sys
import tempfile
from pathlib import Path


def write(root, name, points, indices, materials=()):
    vertices=struct.pack('<'+'f'*(len(points)*3),*(x for p in points for x in p))
    faces=struct.pack('<'+'H'*len(indices),*indices)
    body=vertices+faces
    body+=b'\0'*(-len(body)%4)
    doc=dict(asset={"version":"2.0"},scene=0,scenes=[{"nodes":[0]}],nodes=[{"mesh":0}],meshes=[{"primitives":[{"attributes":{"POSITION":0},"indices":1}]}],buffers=[{"byteLength":len(body)}],
    bufferViews=[{"buffer":0,"byteLength":len(vertices)},{"buffer":0,"byteOffset":len(vertices),"byteLength":len(faces)}],
    accessors=[{"bufferView":0,"count":len(points),"type":"VEC3","componentType":5126,"min":list(map(min,zip(*points))),"max":list(map(max,zip(*points)))},{"bufferView":1,"count":len(indices),"type":"SCALAR","componentType":5123}])
    if materials:
        per_primitive = len(indices)//len(materials)
        assert per_primitive % 3 == 0
        doc["materials"] = [{"pbrMetallicRoughness": {"baseColorFactor": [*rgb, 1]}}
                            for rgb in materials]
        doc["accessors"][1]["count"] = per_primitive
        previous = doc["accessors"][1]
        for i in range(1, len(materials)):
            doc["accessors"].append({**previous, "byteOffset": i*2*per_primitive})
        doc["meshes"][0]["primitives"] = [{"attributes": {"POSITION": 0},
            "indices": 1+i, "material": i} for i in range(len(materials))]
    js=json.dumps(doc,separators=(',',':')).encode()
    js+=b' '*(-len(js)%4)
    (root/name).write_bytes(struct.pack('<4sII',b'glTF',2,len(js)+len(body)+28)+struct.pack('<I4s',len(js),b'JSON')+js+struct.pack('<I4s',len(body),b'BIN\0')+body)

with tempfile.TemporaryDirectory(prefix="fate-prop-collision-") as temporary:
    root = Path(temporary)
    write(root, "floor.glb", [(0,0,0),(0,0,4),(9,0,4),(9,0,0)], [0,1,2,0,2,3], [(0.25,0.5,0.75)])
    # Deliberately double-sided, with an overhang beyond the floor edges.
    write(root, "wall.glb", [(4,-.2,-.5),(4,2.8,-.5),(4,2.8,4.5),(4,-.2,4.5)],
          [0,1,2,0,2,3,2,1,0,3,2,0], [(0.75,0.25,0.125),(0.125,0.5,0.75)])
    subprocess.run([str(Path(sys.argv[1]).resolve()), str(root / "Project"),
                    str(root / "floor.glb"), str(root / "wall.glb")],
                   timeout=18, check=True)
