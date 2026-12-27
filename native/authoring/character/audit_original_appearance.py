import bpy,sys,json,math
from pathlib import Path
from mathutils.bvhtree import BVHTree
from itertools import product
src,out=sys.argv[sys.argv.index('--')+1:];bpy.ops.wm.open_mainfile(filepath=src)
rig=bpy.data.objects['Fate_HeadRig_v01'];names=['Fate_BaseBody_v01','Fate_Original_Tailored_Vest','Fate_Original_Pleated_Skirt','Fate_Neck_Interface_v01','Fate_Head_Base_v01']
ob=[bpy.data.objects[n] for n in names];dec=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith(('Fate_Original_Collar_','Fate_Original_Bow'))]
def tree(o):
 ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles();verts=[v.co.copy() for v in m.vertices];faces=[tuple(t.vertices) for t in m.loop_triangles];ev.to_mesh_clear();return BVHTree.FromPolygons(verts,faces,all_triangles=True)
cases=[]
poses={'neutral':{},'modest':{'Fate_UpperArm.L':15,'Fate_UpperArm.R':-15,'Fate_Thigh.L':15,'Fate_Thigh.R':-15,'Fate_ForeArm.L':40,'Fate_ForeArm.R':-40,'Fate_Shin.L':35,'Fate_Shin.R':35},'stride':{'Fate_Thigh.L':30,'Fate_Thigh.R':-25,'Fate_Shin.L':35,'Fate_Shin.R':15},'reverse_stride':{'Fate_Thigh.L':-25,'Fate_Thigh.R':30,'Fate_Shin.L':15,'Fate_Shin.R':35},'arm_twist':{'Fate_UpperArm.L':20,'Fate_UpperArm.R':-20,'Fate_ForeArm.L':40,'Fate_ForeArm.R':-40}}
for values in list(product((0,1),repeat=3))+[(.5,.5,.5),(.25,.75,.5),(.75,.25,.5)]:
 for o in ob[:3]:
  for k in o.data.shape_keys.key_blocks:
   for suffix,w in zip(('Waist','Shoulder','LegBuild'),values):
    if k.name.endswith(suffix):k.value=w
 for pn,pose in poses.items():
  for b in rig.pose.bones:b.rotation_mode='XYZ';b.rotation_euler=(math.radians(pose.get(b.name,0)),0,0)
  bpy.context.view_layer.update();trees=[tree(o) for o in ob];overlaps={}
  for o in dec:
   t=tree(o)
   for name,u in zip(names,trees):
    pairs=len(t.overlap(u))
    if pairs:overlaps[o.name+' / '+name]=pairs
  cases.append({'params':values,'pose':pn,'accessory_body_overlap':overlaps})
Path(out).write_text(json.dumps(cases,indent=2));print('cases',len(cases),'failed',sum(bool(c['accessory_body_overlap']) for c in cases));print([c for c in cases if c['accessory_body_overlap']][:3])
