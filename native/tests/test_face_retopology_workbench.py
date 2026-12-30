"""Blender fixture: explicit synthetic topology is not character art."""
import importlib.util
import json
import sys
from collections import Counter
from pathlib import Path
import bpy
import bmesh

src = Path(__file__).resolve().parents[1]/"authoring/character/fate_face_retopology_workbench.py"
spec = importlib.util.spec_from_file_location("fate_face_retopology_workbench", src)
w = importlib.util.module_from_spec(spec)
spec.loader.exec_module(w)
args = sys.argv[sys.argv.index("--")+1:]
assert len(args) in (1,3), "Use -- OUTPUT [ORIGINAL_BLEND CC0_BENCHMARK_BLEND]"
out = Path(args[0])
assert out.is_dir()
bpy.ops.wm.read_factory_settings(use_empty=True)
w.register()
W,H=32,26
idx=lambda x,y:y*(W+1)+x
verts=[(x*.01,0,y*.01) for y in range(H+1) for x in range(W+1)]
faces=[(idx(x,y),idx(x+1,y),idx(x+1,y+1),idx(x,y+1))
       for y in range(H) for x in range(W) if (x,y) not in {(5,18),(24,18)}]
mesh=bpy.data.meshes.new("Explicit synthetic grid");mesh.from_pydata(verts,[],faces);mesh.update()
o=bpy.data.objects.new("Synthetic structural fixture",mesh);bpy.context.collection.objects.link(o)
bpy.context.view_layer.objects.active=o;o.select_set(True)

def rectangle(x0,y0,x1,y1):
    return [idx(x,y0) for x in range(x0,x1)]+[idx(x1,y) for y in range(y0,y1)]+[idx(x,y1) for x in range(x1,x0,-1)]+[idx(x0,y) for y in range(y1,y0,-1)]

cycles={"eye_aperture_L":rectangle(5,18,6,19),"eye_aperture_R":rectangle(24,18,25,19),
        "orbital_support_L":rectangle(3,16,8,21),"orbital_support_R":rectangle(22,16,27,21),
        "nose_support":rectangle(13,12,18,16),"mouth_support":rectangle(12,7,19,10),
        "jaw_support":rectangle(4,2,28,5),"neck_join":rectangle(0,0,W,H)}
landmarks={"eye_inner_L":idx(5,18),"eye_outer_L":idx(6,19),"eye_upper_L":idx(5,19),"eye_lower_L":idx(6,18),
           "eye_inner_R":idx(24,18),"eye_outer_R":idx(25,19),"eye_upper_R":idx(24,19),"eye_lower_R":idx(25,18),
           "nose_tip":idx(15,14),"mouth_corner_L":idx(12,8),"mouth_corner_R":idx(19,8),
           "chin":idx(16,2),"jaw_angle_L":idx(4,3),"jaw_angle_R":idx(28,3)}
bpy.ops.object.mode_set(mode="EDIT")
bpy.context.tool_settings.mesh_select_mode=(False,True,False)
bm=bmesh.from_edit_mesh(mesh);bm.verts.ensure_lookup_table();bm.verts.index_update()
for role,path in cycles.items():
    desired={w.edge(a,b) for a,b in zip(path,path[1:]+path[:1])}
    bpy.ops.mesh.select_all(action="DESELECT")
    for e in bm.edges:
        if w.edge(*(v.index for v in e.verts)) in desired: e.select_set(True)
    bmesh.update_edit_mesh(mesh,loop_triangles=False,destructive=False)
    bpy.context.scene.fate_retopo_role=role
    assert bpy.ops.fate_retopo.mark_cycle()=={"FINISHED"}
    bpy.ops.mesh.select_all(action="DESELECT")
    assert bpy.ops.fate_retopo.select_cycle()=={"FINISHED"}
    bm=bmesh.from_edit_mesh(mesh);bm.verts.ensure_lookup_table();bm.verts.index_update()
    observed={w.edge(*(v.index for v in e.verts)) for e in bm.edges if e.select}
    assert observed==desired,(role,observed,desired)
bpy.context.tool_settings.mesh_select_mode=(True,False,False)
for role,row in landmarks.items():
    bpy.ops.mesh.select_all(action="DESELECT")
    bm.verts[row].select_set(True)
    bmesh.update_edit_mesh(mesh,loop_triangles=False,destructive=False)
    bpy.context.scene.fate_retopo_landmark=role
    assert bpy.ops.fate_retopo.mark_landmark()=={"FINISHED"}
bpy.ops.object.mode_set(mode="OBJECT")
positive=w.audit(o)
assert positive["quad_count"]==W*H-2 and positive["semantic_boundary_complete"]
assert positive["artist_acceptance"] is False and positive["signed_project_created"] is False
assert bpy.ops.fate_retopo.audit()=={"FINISHED"}
# Cold source retained for actual CLI verification.
bpy.ops.wm.save_as_mainfile(filepath=str(out/"synthetic-source.blend"))
negatives={}
def reject(name,fn,match):
    try: fn()
    except ValueError as e:
        assert match in str(e),(name,str(e))
        negatives[name]=str(e)
    else: raise AssertionError(name+" accepted")
# Explicit role deletion, an open eye cycle, duplicate landmark, invalid label.
def change_attr(name, mutate, expected):
    a=mesh.attributes[name]
    old=[x.value for x in a.data]
    try:
        mutate(a)
        reject(name,lambda:w.audit(o),expected)
    finally:
        for d,x in zip(a.data,old):d.value=x
change_attr(w.PREFIX+"eye_aperture_L",lambda a:setattr(next(x for x in a.data if x.value),"value",0),"simple closed")
change_attr(w.PREFIX+"nose_support",lambda a:setattr(a.data[0],"value",2),"Invalid semantic")
change_attr(w.LM_PREFIX+"chin",lambda a:setattr(a.data[landmarks["jaw_angle_L"]],"value",1),"one vertex")
assert w.audit(o)==positive
# Independently inspect exact actual original rejected A05 continuous source and
# official CC0 reference topology; no role labels inferred and no asset adoption.
def inspect_library(path,name):
    with bpy.data.libraries.load(str(path),link=False) as (src,dst):
        assert name in src.objects,(name,src.objects[:10])
        dst.objects=[name]
    obj=dst.objects[0]
    m=obj.data
    hist=Counter(len(f.vertices) for f in m.polygons)
    result={"object":name,"vertices":len(m.vertices),"face_histogram":dict(hist),
            "existing_modifier_count":len(obj.modifiers),
            "status":"diagnostic-only: no explicit original artist labels"}
    reject(name,lambda:w.audit(obj),"modifier" if obj.modifiers else "Missing explicit")
    if obj.modifiers:
        # Only on the isolated appended in-memory inspection object; never
        # modify the private original source file or approve this raw rest.
        obj.modifiers.clear()
        reject(name+" (raw draft)",lambda:w.audit(obj),"Missing explicit")
        result["raw_draft_check"]="Raw topology reaches missing explicit artist labels; rig not verified"
    return result
original=benchmark=None
if len(args)==3:
    original=inspect_library(Path(args[1]),"Fate_ArtistContinuous_HeadNeckBody_Study")
    benchmark=inspect_library(Path(args[2]),"GEO-head_stylized")
    assert original["vertices"]==4968 and benchmark["vertices"]==4118
with (out/"test-receipt.json").open("x") as fh:
    json.dump({"synthetic":positive,"negative":negatives,"actual_original":original,
               "private_CC0_benchmark":benchmark},fh,indent=2)
print("FATE_RETOPO_ACTUAL_POSITIVE_AND_NEGATIVES_PASS")
w.unregister()
