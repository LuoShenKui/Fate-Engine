"""Measured actual wrap skin-clearance map for artist cage silhouette edits.
Diagnostic only, no source mutation or approval. Blender CPU-only.
"""
import bpy,sys,json,math
from mathutils.bvhtree import BVHTree
from pathlib import Path
src,out=sys.argv[sys.argv.index('--')+1:]
if Path(out).exists():raise ValueError('Choose new clearance receipt')
bpy.ops.wm.open_mainfile(filepath=src,use_scripts=False)
rig=bpy.data.objects['Fate_HeadRig_v01'];hair=bpy.data.objects['Fate_Hair_BackSideShell_Study'];head=bpy.data.objects['Fate_Head_Base_v01']
skin=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith(('Fate_Head_Base','Fate_Neck_Interface','Fate_Ear_','Fate_Eye_Surface','Fate_UpperLid','Fate_LowerLid','Fate_BaseBody','Fate_Original_Collar','Fate_Original_Tailored_Vest'))]
body=[o for o in skin if o.data.shape_keys and any(k.name.endswith(('Waist','Shoulder','LegBuild'))for k in o.data.shape_keys.key_blocks)]
def geo(o,tree=True):
 ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();v=[ev.matrix_world@x.co for x in m.vertices]
 if tree:
  m.calc_loop_triangles();q=BVHTree.FromPolygons(v,[tuple(x.vertices) for x in m.loop_triangles],all_triangles=True)
 else:q=None
 ev.to_mesh_clear();return v,q
cu=hair.data.attributes.get('ART_CageU');cv=hair.data.attributes.get('ART_CageV')
if cu and cv:
 uvs=[[(cu.data[i].value,cv.data[i].value)]for i in range(len(hair.data.vertices))]
else:
 # Backward compatible with the unpartitioned L01-L03 global UV;
 # split paint UV islands require explicit stable artist cage coordinates.
 if hair.vertex_groups.get('ART_HairClumpBoundary'):raise ValueError('Partitioned paint UV without artist cage coordinates')
 uvs=[[]for v in hair.data.vertices];lay=hair.data.uv_layers.active
 for l in hair.data.loops:uvs[l.vertex_index].append(tuple(lay.data[l.index].uv))
cids=[(min(7,max(0,round(7*sum(x[1]for x in a)/len(a)))),min(13,max(0,round(13*sum(x[0]for x in a)/len(a)))))for a in uvs]
mm=[[999. for j in range(14)]for i in range(8)];visits=[[0 for j in range(14)]for i in range(8)]
poses={'neutral':{},'head_yaw':{'Fate_Head':(0,0,20)},'head_pitch':{'Fate_Head':(15,0,0)},'head_other':{'Fate_Head':(-12,0,-18)},'neck_tilt':{'Fate_Neck':(8,0,10),'Fate_Head':(0,0,-10)},'chest_lean':{'Fate_Chest':(15,0,0)}}
for w in (0,1):
 for o in body:
  for k in o.data.shape_keys.key_blocks:
   if k.name.endswith(('Waist','Shoulder','LegBuild')):k.value=w
 for name,pose in poses.items():
  for b in rig.pose.bones:b.rotation_mode='XYZ';b.rotation_euler=tuple(math.radians(v)for v in pose.get(b.name,(0,0,0)))
  bpy.context.view_layer.update();vs,_=geo(hair,False);trees=[geo(o)[1]for o in skin]
  for p,(ri,ci)in zip(vs,cids):
   near=[t.find_nearest(p)[3]for t in trees];d=min(x for x in near if x is not None)*1000;mm[ri][ci]=min(mm[ri][ci],d);visits[ri][ci]+=1
with Path(out).open('x')as f:json.dump({'kind':'artist_wrap_cage_clearance_diagnostic','minimum_nearest_skin_gap_mm_by_cage_row_col':mm,'sample_visits':visits,
 'pose_case_count':12,'contact_or_visual_accepted':False},f,indent=2)
for i,row in enumerate(mm):print(i,' '.join(f'{x:.1f}'for x in row))
