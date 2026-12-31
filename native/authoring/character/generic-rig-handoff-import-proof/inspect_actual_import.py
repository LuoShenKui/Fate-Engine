"""Diagnostic of exact synthetic glTF import, no save or geometry change."""
import bpy,sys,json,hashlib
from pathlib import Path
p=Path(sys.argv[sys.argv.index("--")+1])
h=hashlib.sha256(p.read_bytes()).hexdigest();assert h=="4e955c58f0e8e2e7b338be8c5b2216fe89f1286a3abe984005adc7d09335fd5a"
bpy.ops.wm.read_factory_settings(use_empty=True)
assert bpy.ops.import_scene.gltf(filepath=str(p),bone_heuristic="BLENDER")=={"FINISHED"}
def mrows(m):return [[float(x)for x in q]for q in m]
objects=[]
for o in bpy.context.scene.objects:
    info={"name":o.name,"type":o.type,"data":o.data.name if o.data else None,"parent":o.parent.name if o.parent else None,
          "matrix_world":mrows(o.matrix_world),"selected":o.select_get(),"collections":[{"name":c.name,"hide_viewport":c.hide_viewport,"hide_render":c.hide_render}for c in o.users_collection],
          "modifiers":[{"name":m.name,"type":m.type,"armature":m.object.name if m.type=="ARMATURE"and m.object else None}for m in o.modifiers],
          "groups":[g.name for g in o.vertex_groups]if o.type=="MESH"else []}
    if o.type=="ARMATURE":
        info["bones"]=[{"name":b.name,"parent":b.parent.name if b.parent else None,"use_deform":b.use_deform,"custom_shape":o.pose.bones[b.name].custom_shape.name if o.pose.bones[b.name].custom_shape else None,"basis":mrows(o.pose.bones[b.name].matrix_basis)}for b in o.data.bones]
    if o.type=="MESH":info["vertices"]=len(o.data.vertices);info["polygons"]=len(o.data.polygons)
    objects.append(info)
assert hashlib.sha256(p.read_bytes()).hexdigest()==h
print(json.dumps({"source_sha256":h,"actual_objects":objects,"source_unchanged":True,"no_file_saved":True,"imported_actions":[a.name for a in bpy.data.actions]},indent=2))
