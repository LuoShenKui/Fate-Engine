"""Actual Blender positive and negative synthetic source-only blink review."""
import importlib.util
import json
import sys
from pathlib import Path
import bpy,bmesh
from mathutils import Vector

import addon_utils,importlib
module="bl_ext.fate_local.fate_authoring";assert addon_utils.check(module)==(True,True)
ext=importlib.import_module(module);w=ext.retopo;lid=ext.eyelid
assert lid.audit is w.audit and lid.canonical is w.canonical and lid.edge is w.edge
assert all(hasattr(bpy.types.Scene,k) for k in ext._scene_props)
args=sys.argv[sys.argv.index("--")+1:]
out=Path(args[0]);assert out.is_dir()
# Independent artist-style explicit concentric rings in a planar topological
# fixture. No face artwork or inferred previous geometry. The first fixture
# moving a single removed-grid cell into a diamond failed the strict area
# gate at .5, so build actual support ring/triangulation before shape authoring.
bpy.ops.object.select_all(action="SELECT");bpy.ops.object.delete(use_global=False)
import math
W,H=32,26
idx=lambda x,y:y*(W+1)+x
verts=[(x*.01,0,y*.01) for y in range(H+1) for x in range(W+1)]
holes={"L":(5,18),"R":(24,18)}
removed={(x+i,y+j) for x,y in holes.values() for i in range(2) for j in range(2)}
faces=[(idx(x,y),idx(x+1,y),idx(x+1,y+1),idx(x,y+1))
       for y in range(H) for x in range(W) if (x,y) not in removed]
def rectangle(x0,y0,x1,y1):
    return [idx(x,y0) for x in range(x0,x1)]+[idx(x1,y) for y in range(y0,y1)]+[idx(x,y1) for x in range(x1,x0,-1)]+[idx(x0,y) for y in range(y1,y0,-1)]
cycles={"nose_support":rectangle(13,12,18,16),"mouth_support":rectangle(12,7,19,10),
        "jaw_support":rectangle(4,2,28,5),"neck_join":rectangle(0,0,W,H)}
marks={"nose_tip":idx(15,14),"mouth_corner_L":idx(12,8),"mouth_corner_R":idx(19,8),
       "chin":idx(16,2),"jaw_angle_L":idx(4,3),"jaw_angle_R":idx(28,3)}
centers={}
for side,(x,y) in holes.items():
    outer=rectangle(x,y,x+2,y+2)
    center=Vector(((x+1)*.01,0,(y+1)*.01));centers[side]=center
    inner=[]
    for row in outer:
        d=Vector(verts[row])-center;angle=math.atan2(d.z,d.x)
        inner.append(len(verts));verts.append(tuple(center+Vector((.006*math.cos(angle),0,.005*math.sin(angle)))))
    for k,(a,b) in enumerate(zip(outer,outer[1:]+outer[:1])):
        c,d=inner[(k+1)%8],inner[k]
        # No triangle anchored only on the horizontal canthus axis when
        # its adjacent aperture segment is deliberately collapsed.
        if k in (3,7):
            faces.extend([(a,b,d),(b,c,d)])
        elif k in (2,6):
            faces.extend([(a,b,c),(a,c,d)])
        else:
            faces.append((a,b,c,d))
    cycles["eye_aperture_"+side]=inner
    cycles["orbital_support_"+side]=outer
    for role,k in (("inner",7),("outer",3),("upper",5),("lower",1)):
        marks["eye_"+role+"_"+side]=inner[k]
used=sorted(set(i for f in faces for i in f));remap={v:i for i,v in enumerate(used)}
verts=[verts[i] for i in used];faces=[tuple(remap[i] for i in f) for f in faces]
cycles={k:[remap[i] for i in v] for k,v in cycles.items()}
marks={k:remap[v] for k,v in marks.items()}
mesh=bpy.data.meshes.new("Independent concentric orbital fixture")
mesh.from_pydata(verts,[],faces);mesh.update()
o=bpy.data.objects.new("Synthetic explicit paired eyelids",mesh);bpy.context.collection.objects.link(o)
bpy.context.view_layer.objects.active=o;o.select_set(True)
for role,path in cycles.items():
    e={w.edge(a,b) for a,b in zip(path,path[1:]+path[:1])}
    attr=mesh.attributes.new(w.PREFIX+role,"INT","EDGE")
    for row,value in zip(mesh.edges,attr.data):value.value=int(w.edge(*row.vertices) in e)
for role,row in marks.items():
    mesh.attributes.new(w.LM_PREFIX+role,"INT","POINT").data[row].value=1
witness=w.audit(o)
# Actual Edit Mode vertex marking operators for every paired interior row.
bpy.ops.object.mode_set(mode="EDIT")
bpy.context.tool_settings.mesh_select_mode=(True,False,False)
for side in ("L","R"):
    paths=witness["eyelid_arcs"][side]
    for ordinal,(a,b) in enumerate(zip(paths["upper"][1:-1],paths["lower"][1:-1]),1):
        bm=bmesh.from_edit_mesh(o.data);bm.verts.ensure_lookup_table()
        bpy.ops.mesh.select_all(action="DESELECT")
        bm.verts[a].select_set(True);bm.verts[b].select_set(True)
        bmesh.update_edit_mesh(o.data,loop_triangles=False,destructive=False)
        bpy.context.scene.fate_eyelid_side=side;bpy.context.scene.fate_eyelid_ordinal=ordinal
        assert bpy.ops.fate_eyelid.mark_pair()=={"FINISHED"}
bpy.ops.object.mode_set(mode="OBJECT")
basis=o.shape_key_add(name="Basis",from_mix=False)
blink=o.shape_key_add(name="Artist_Blink",from_mix=False)
for side in ("L","R"):
    paths=witness["eyelid_arcs"][side]
    for row in paths["upper"][1:-1]+paths["lower"][1:-1]:
        co=basis.data[row].co.copy();co.z=centers[side].z+(co.z-centers[side].z)*.04
        blink.data[row].co=co
# Actual explicit independent closed, outward-oriented eye surfaces.
eyes={}
for side in ("L","R"):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16,ring_count=8,radius=.0055,
                                          location=centers[side]+Vector((0,.008,0)))
    eye=bpy.context.object;eye.name="Synthetic_EyeProxy_"+side;eyes[side]=eye
bpy.context.view_layer.update()
witness=w.audit(o)
positive=lid.review(o,witness,"Artist_Blink",eyes["L"],eyes["R"])
assert positive["source_sampled_geometry_pass"] and positive["sample_count"]==9
assert not positive["projected_iris_lid_coverage_verified"] and not positive["artist_acceptance"]
neg={}
def reject(name,fn,match):
    try:fn()
    except ValueError as e:
        assert match in str(e),(name,str(e))
        neg[name]=str(e)
    else:raise AssertionError(name+" accepted")
def run():
    return lid.review(o,w.audit(o),"Artist_Blink",eyes["L"],eyes["R"])
# Deliberate missing pair, unauthorized unrelated shape edit and poor closure.
a=o.data.attributes[lid.PAIR+"L"];i=witness["eyelid_arcs"]["L"]["upper"][1]
a.data[i].value=0
reject("missing_pair",run,"explicitly cover")
a.data[i].value=1
a.data[0].value=1
reject("unrelated_pair",run,"non-aperture")
a.data[0].value=0
orig=blink.data[0].co.copy();blink.data[0].co.x+=.001
reject("unrelated_shape",run,"outside-orbital")
blink.data[0].co=orig
orig=blink.data[i].co.copy();blink.data[i].co=basis.data[i].co
reject("incomplete_closure",run,"fail to close")
blink.data[i].co=orig
# Move an actual chosen eye proxy forward to create genuine intersection.
loc=eyes["L"].location.copy()
eyes["L"].location.y=.0000;bpy.context.view_layer.update()
reject("intersecting_proxy",run,"crossing")
eyes["L"].location=loc;bpy.context.view_layer.update()
reject("swapped_proxies",lambda:lid.review(o,w.audit(o),"Artist_Blink",eyes["R"],eyes["L"]),"proxy is swapped")
reject("wrong_shape_key",lambda:lid.review(o,w.audit(o),"Basis",eyes["L"],eyes["R"]),"unmasked Blink")
assert run()==positive
bpy.ops.wm.save_as_mainfile(filepath=str(out/"blink-source.blend"),compress=True)
source_digest=lid.file_sha(out/"blink-source.blend")
with (out/"retopo-witness.json").open("x") as f:
    json.dump(dict(w.audit(o),source_blend_sha256=source_digest),f,indent=2)
with (out/"test-receipt.json").open("x") as f:
    json.dump({"positive":positive,"negative":neg,"synthetic_not_art":True,"actual_installed_extension":"0.6.0","exact_packaged_retopo_callables":True},f,indent=2)
print("FATE_ARTIST_EYELID_ACTUAL_POSITIVE_AND_NEGATIVES_PASS")
