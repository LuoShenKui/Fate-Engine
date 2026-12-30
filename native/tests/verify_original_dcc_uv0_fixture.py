"""Blender-side independent regression on the real source and bound streams."""
import copy
import hashlib
import json
from pathlib import Path
import struct
import sys

import bpy
from mathutils import Matrix

ROOT=Path(__file__).resolve().parents[1]/"authoring/character"
sys.path.insert(0,str(ROOT))
sys.path.insert(0,str(ROOT/"pigment"))
from prove_original_dcc_uv0 import source_uv_snapshot,baked_triangles,prove
from preflight_original_dcc_glb import GLB
from fate_artist_pigment import uv_fingerprint,neutral_geometry_sha

source, bound=[Path(p) for p in sys.argv[sys.argv.index("--")+1:]]
receipt=json.loads((bound/"receipt.json").read_text())
records=receipt["meshes"]
actual=(bound/"character.glb").read_bytes()
proof=receipt["uv0_correspondence"]
row=proof["meshes"][0]
bpy.ops.wm.open_mainfile(filepath=str(source))
obj=bpy.data.objects.get(row["source_object"])
assert obj
uv_source=source_uv_snapshot(obj)
digest,stats=uv_fingerprint(obj,row["uv_layer"])
assert digest==row["uv_topology_sha256"] and stats==row["uv_stats"]
assert neutral_geometry_sha(obj)==row["neutral_geometry_sha256"]
obj.data.transform(Matrix(records[0]["source_to_rig"]),shape_keys=True)
obj.data.update()
snapshot=(uv_source,baked_triangles(obj,uv_source))
assert prove(actual,records,[snapshot])==proof
assert row["status"]=="verified" and row["source_triangle_count"]==3 and row["export_triangle_count"]==3
assert row["uv_stats"]["vertices"]==7 and row["export_vertex_count"]==9 and row["split_source_vertex_count"]==2
assert proof["glb_sha256"]==hashlib.sha256(actual).hexdigest()

def alter_stream(accessor,fmt,values):
    asset=GLB(actual)
    a=asset.doc["accessors"][accessor]
    _,start,_=asset.view(a["bufferView"])
    jsize=struct.unpack_from("<I",actual,12)[0]
    offset=28+jsize+start+a.get("byteOffset",0)
    out=bytearray(actual)
    struct.pack_into(fmt,out,offset,*values)
    return bytes(out)

p=GLB(actual).doc["meshes"][row["glb_mesh_index"]]["primitives"][0]
assert prove(alter_stream(p["attributes"]["TEXCOORD_0"],"<f",(.333,)),records,[snapshot])["meshes"][0]["status"]=="unverified"
assert prove(alter_stream(p["attributes"]["POSITION"],"<f",(.333,)),records,[snapshot])["meshes"][0]["status"]=="unverified"
g=GLB(actual)
a=g.doc["accessors"][p["indices"]]
_,typ,indices=g.accessor(p["indices"],"SCALAR",[5121,5123,5125])
i,j,k=(x[0] for x in list(indices)[:3])
assert prove(alter_stream(p["indices"],"<"+{5121:"B",5123:"H",5125:"I"}[typ]*3,(i,k,j)),records,[snapshot])["meshes"][0]["status"]=="unverified"
wrong_role=copy.deepcopy(records);wrong_role[0]["canonical_material"]="Fate_Hair_Base"
try:prove(actual,wrong_role,[snapshot])
except ValueError as e:assert "Canonical GLB material role mismatch" in str(e)
else:raise AssertionError("Wrong role verified")
wrong_layer=copy.deepcopy(uv_source);wrong_layer["layers"][0]["coords"][0]=(.345,.345)
assert prove(actual,records,[(wrong_layer,snapshot[1])])["meshes"][0]["status"]=="unverified"
ambiguous=copy.deepcopy(uv_source);ambiguous["layers"].append(copy.deepcopy(ambiguous["layers"][0]))
ambiguous["layers"][-1]["uv_layer"]="same-value-other-chart"
assert prove(actual,records,[(ambiguous,snapshot[1])])["meshes"][0]["status"]=="unverified"
print("Real artist digest, exact UV0 triangle correspondence, seam split, and 6 adversarial probes passed.")
