"""Installed 0.5 adaptation of canonical actual synthetic Retopo fixture.
Final canonical test SHA 4f820aea1857be31275f07729a44ac899c73ec66340269353dabff548ebda4fe.
Private original/CC0 inspections omitted from public installed fixture; same 8/14 UI operations.
"""
import importlib.util
import json
import sys
from collections import Counter
from pathlib import Path
import bpy
import bmesh

import addon_utils,importlib,hashlib
module='bl_ext.fate_local.fate_authoring'
assert addon_utils.check(module)==(True,True)
ext=importlib.import_module(module);w=ext.retopo
args=sys.argv[sys.argv.index("--")+1:];out=Path(args[0]);out.mkdir(parents=True,exist_ok=False)
props=('fate_art_studio','fate_pigment','fate_handoff','fate_keypose','fate_garment','fate_retopo_role','fate_retopo_landmark')
assert all(hasattr(bpy.types.Scene,n)for n in props)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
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
# Actual add-on lifecycle and conflict guard (all previous modules kept).
assert bpy.ops.preferences.addon_disable(module=module)=={'FINISHED'}
assert all(not hasattr(bpy.types.Scene,n)for n in props)
w.register()
try:
    r=bpy.ops.preferences.addon_enable(module=module)
    assert r=={'CANCELLED'}
except RuntimeError as e:assert 'standalone' in str(e).lower()
assert hasattr(bpy.types.Scene,'fate_retopo_role') and not hasattr(bpy.types.Scene,'fate_garment')
w.unregister()
assert bpy.ops.preferences.addon_enable(module=module)=={'FINISHED'}
assert all(hasattr(bpy.types.Scene,n)for n in props)
assert w.audit(o)==positive
bpy.context.scene['fate_retopo_synthetic_fixture_only']=True
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Fate-retopo-structural-fixture.blend'),compress=True)
p=out/'Fate-retopo-structural-fixture.blend';sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest()
with (out/'test-receipt.json').open('x') as fh:
    json.dump({'actual_installed_version':'0.5.0','canonical_module_sha256':sha(Path(w.__file__)),'synthetic':positive,'negative':negatives,'all_previous_panels_registered':True,'actual_disable_enable_and_standalone_conflict_rejected':True,'synthetic_fixture_sha256':sha(p),'fate_retopo_semantic_cycle_count':len(cycles),'fate_retopo_landmark_count':len(landmarks),'private_original_or_CC0_assets_bundled':False,'native_or_artist_accepted':False},fh,indent=2)
print('FATE_0.5_ACTUAL_INSTALLED_RETOPO_PASS')
