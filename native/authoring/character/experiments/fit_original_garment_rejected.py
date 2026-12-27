"""Create two original correspondence-fitted garments from Fate's topology.
This is an initial rigidly skinned fit harness, not production cloth simulation.
"""
import bpy, mathutils,sys,json,hashlib
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
src,out=sys.argv[sys.argv.index('--')+1:];out=Path(out);out.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=src);body=bpy.data.objects['Fate_BaseBody_v01'];rig=bpy.data.objects['Fate_HeadRig_v01'];mesh=body.data
def material(name,rgba):
 m=bpy.data.materials.new(name);m.diffuse_color=rgba;m.use_nodes=True;m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=rgba;return m
def make(name,select,rgba,clearance):
 faces=[tuple(p.vertices) for p in mesh.polygons if select(p.center)]
 used=sorted({i for f in faces for i in f});remap={i:j for j,i in enumerate(used)}
 coords=[mesh.vertices[i].co+mesh.vertices[i].normal*clearance for i in used]
 m=bpy.data.meshes.new(name);m.from_pydata(coords,[],[tuple(remap[i] for i in f) for f in faces]);m.update()
 o=bpy.data.objects.new(name,m);bpy.context.collection.objects.link(o);m.materials.append(material(name,rgba));o.parent=rig
 vg={}
 for j,i in enumerate(used):
  for g in mesh.vertices[i].groups:
   gn=body.vertex_groups[g.group].name
   if gn not in rig.data.bones:continue
   if gn not in vg:vg[gn]=o.vertex_groups.new(name=gn)
   vg[gn].add([j],g.weight,'REPLACE')
 for p in m.polygons:p.use_smooth=True
 mod=o.modifiers.new('Fate garment skin','ARMATURE');mod.object=rig
 o['FateBodyVertexMap']=used;o['fit_clearance_m']=clearance
 o.shape_key_add(name='Basis')
 for key in mesh.shape_keys.key_blocks:
  if not key.name.startswith('FATE_BODY_DRAFT_'):continue
  k=o.shape_key_add(name=key.name)
  for j,i in enumerate(used):k.data[j].co=coords[j]+key.data[i].co-mesh.vertices[i].co
 return o,used
top,topmap=make('Fate_Original_Top',lambda p:1.015<=p.z<=1.395 and (abs(p.x)<.17 or p.z>=1.19),(.85,.78,.68,1),.010)
shorts,shortmap=make('Fate_Original_Shorts',lambda p:.685<=p.z<=1.005 and abs(p.x)<.19,(.16,.24,.38,1),.010)
def evaluated(o):
 ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles()
 v=[a.co.copy() for a in m.vertices];t=[tuple(a.vertices) for a in m.loop_triangles];ev.to_mesh_clear();return v,t
def check(label):
 bpy.context.view_layer.update();bv,bt=evaluated(body);b=BVHTree.FromPolygons(bv,bt,all_triangles=True,epsilon=0)
 r={'label':label}
 for o,ids in ((top,topmap),(shorts,shortmap)):
  gv,gt=evaluated(o);g=BVHTree.FromPolygons(gv,gt,all_triangles=True,epsilon=0);ds=[(gv[j]-bv[i]).length for j,i in enumerate(ids)]
  pairs=b.overlap(g);centers=[tuple(sum((gv[i] for i in gt[j]),Vector())/3) for _,j in pairs];r[o.name]={'overlap_sample':centers[:8],'vertices':len(gv),'triangles':len(gt),'body_overlap_candidate_pairs':len(b.overlap(g)),'min_correspondence_distance_m':min(ds),'max_correspondence_distance_m':max(ds)}
 return r
proof=[]
for label,weights in [('neutral',{}),('waist',{'FATE_BODY_DRAFT_Waist':1}),('shoulder',{'FATE_BODY_DRAFT_Shoulder':1}),('leg',{'FATE_BODY_DRAFT_LegBuild':1}),('combined',{'FATE_BODY_DRAFT_Waist':1,'FATE_BODY_DRAFT_Shoulder':1,'FATE_BODY_DRAFT_LegBuild':1})]:
 for o in (body,top,shorts):
  for k in o.data.shape_keys.key_blocks:
   if k.name.startswith('FATE_BODY_DRAFT_'):k.value=weights.get(k.name,0)
 proof.append(check(label))
 for b in rig.pose.bones:b.rotation_mode='XYZ'
 import math
 for name,deg in [('Fate_UpperArm.L',15),('Fate_UpperArm.R',-15),('Fate_Thigh.L',15),('Fate_Thigh.R',-15),('Fate_ForeArm.L',40),('Fate_ForeArm.R',-40),('Fate_Shin.L',35),('Fate_Shin.R',35)]:
  rig.pose.bones[name].rotation_euler=(math.radians(deg),0,0)
 proof.append(check(label+'-pose'))
 for b in rig.pose.bones:b.rotation_euler=(0,0,0)
for o in (body,top,shorts):
 for k in o.data.shape_keys.key_blocks:
  if k.name.startswith('FATE_BODY_DRAFT_'):k.value=0
bpy.ops.wm.save_as_mainfile(filepath=str(out/'fate-original-body-v01.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'fate-original-body-v01.glb'),export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=False)
(out/'fit-audit.json').write_text(json.dumps({'scope':'correspondence-fitted prototype, not cloth simulation','cases':proof,'sha256':hashlib.sha256((out/'fate-original-body-v01.glb').read_bytes()).hexdigest()},indent=2))
for r in proof:print(r)
