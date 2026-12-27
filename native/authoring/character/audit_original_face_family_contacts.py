import bpy,sys,json
from pathlib import Path
from itertools import product
from mathutils.bvhtree import BVHTree
src,out=sys.argv[sys.argv.index('--')+1:];bpy.ops.wm.open_mainfile(filepath=src);head=bpy.data.objects['Fate_Head_Base_v01'];keys=head.data.shape_keys.key_blocks
eyeobjs=[o for o in bpy.data.objects if o.type=='MESH' and o.data.shape_keys and 'FATE_EYE_DRAFT_Round' in o.data.shape_keys.key_blocks]
hair=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith('Fate_Module_')]
def geom(o):
 ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles();v=[x.co.copy() for x in m.vertices];f=[tuple(t.vertices) for t in m.loop_triangles];ev.to_mesh_clear()
 return v,f,BVHTree.FromPolygons(v,f,all_triangles=True)
hair_t=[(o.name,geom(o)[2]) for o in hair];neck=geom(bpy.data.objects['Fate_Neck_Interface_v01'])
cases=[]
for vals in product((0,1),repeat=3):
 for name,w in zip(('FATE_ID_JawTaper','FATE_ID_ChinLength','FATE_ID_CheekFull'),vals):keys[name].value=w
 for eye in ((0,0),(.5,0),(1,0),(0,.5),(0,1)):
  keys['FATE_ID_OriginalEyeOpen'].value=eye[0];keys['FATE_ID_OriginalEyeSharp'].value=eye[1]
  for o in eyeobjs:
   o.data.shape_keys.key_blocks['FATE_EYE_DRAFT_Round'].value=eye[0];o.data.shape_keys.key_blocks['FATE_EYE_DRAFT_Sharp'].value=eye[1]
  bpy.context.view_layer.update();v,f,tree=geom(head)
  contact={name:len(tree.overlap(t)) for name,t in hair_t if tree.overlap(t)}
  # Neck is an intentionally overlapping original interface, not a forbidden
  # collision. Measure overlap range and actual surface intersection.
  overlap_height=max(x.z for x in neck[0])-min(x.z for x in v)
  neck_pairs=len(tree.overlap(neck[2]))
  # Attached painted line vertices must stay adjacent to head; do not
  # introduce floating mouth/nose lines. Measure actual nearest distance.
  lines={}
  for name in ('Fate_MouthLine','Fate_NoseInterior'):
   vv,ff,_=geom(bpy.data.objects[name]);ds=[tree.find_nearest(x)[3] for x in vv]
   lines[name]={'min_m':min(ds),'max_m':max(ds)}
  cases.append({'shape':vals,'eye':eye,'hair_head_pairs':contact,'neck_overlap_height_m':overlap_height,'neck_surface_pairs':neck_pairs,'line_nearest':lines})
Path(out).write_text(json.dumps(cases,indent=2));print('cases',len(cases),'hair overlap',sum(bool(c['hair_head_pairs']) for c in cases),'min neck overlap',min(c['neck_overlap_height_m'] for c in cases),'neck pairs min',min(c['neck_surface_pairs'] for c in cases),'max line',max(v['max_m'] for c in cases for v in c['line_nearest'].values()))
