"""Original slim shoulder/soft torso silhouette candidate, same authored rig."""
import bpy,sys,math,json,hashlib
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from itertools import product
src,out=sys.argv[sys.argv.index('--')+1:];out=Path(out);out.mkdir(exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=src)
def smooth(a,b,x):
 q=max(0.,min(1.,(x-a)/(b-a)));return q*q*(3-2*q)
def transform(co):
 x,y,z=co
 shoulder=smooth(1.13,1.22,z)*(1-smooth(1.34,1.414,z))*smooth(.045,.145,abs(x))*(1-smooth(.24,.31,abs(x)))
 # Round the outer shoulder slope and reduce broad boxy chest silhouette,
 # preserving actual arm bones, neck seam, waist and lower body.
 dx=-.115*x*shoulder
 dz=-.009*shoulder*smooth(.10,.18,abs(x))
 # soften the panel over waist and bust rather than moving isolated garment
 # vertices. Both skin and clothing use the exact spatial map.
 torso=(1-smooth(.12,.23,abs(x)))*smooth(1.09,1.17,z)*(1-smooth(1.29,1.35,z))
 front=1-smooth(-.065,-.025,y)
 dy=-.0075*torso*front*math.exp(-((abs(x)-.075)/.066)**2-((z-1.225)/.075)**2)
 return (x+dx,y+dy,z+dz)
names=['Fate_BaseBody_v01','Fate_Original_Tailored_Vest']
names += [o.name for o in bpy.data.objects if o.type=='MESH' and o.name.startswith(('Fate_Original_Collar','Fate_Original_Bow'))]
changed=[]
for name in names:
 o=bpy.data.objects[name];m=o.data;before=[v.co.copy() for v in m.vertices]
 if m.shape_keys:
  for key in m.shape_keys.key_blocks:
   for v in key.data:v.co=transform(v.co)
  for i,v in enumerate(m.vertices):v.co=m.shape_keys.key_blocks[0].data[i].co
 else:
  for v in m.vertices:v.co=transform(v.co)
 m.update();delta=[(v.co-old).length for v,old in zip(m.vertices,before)]
 changed.append({'name':name,'vertices':sum(d>0 for d in delta),'max_displacement':max(delta)})
bpy.context.view_layer.update()
body=bpy.data.objects['Fate_BaseBody_v01'];vest=bpy.data.objects['Fate_Original_Tailored_Vest'];skirt=bpy.data.objects['Fate_Original_Pleated_Skirt']
def geo(o):
 ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles();v=[x.co.copy() for x in m.vertices];t=[tuple(x.vertices) for x in m.loop_triangles];ev.to_mesh_clear()
 b=BVHTree.FromPolygons(v,t,all_triangles=True);selfpairs={(i,j) for i,j in b.overlap(b) if i<j and not set(t[i])&set(t[j])}
 return len(selfpairs),b
cases=[]
for vals in product((0,1),repeat=3):
 for obj in (body,vest,skirt):
  keys=obj.data.shape_keys.key_blocks
  for k,w in zip(('Waist','Shoulder','LegBuild'),vals):
   target=next(t for t in keys if t.name.endswith(k));target.value=w
 bpy.context.view_layer.update();bs,b=geo(body);vs,v=geo(vest);ss,s=geo(skirt)
 cases.append({'shape':vals,'body_self':bs,'vest_self':vs,'skirt_self':ss,'body_vest_pairs':len(b.overlap(v)),'body_skirt_pairs':len(b.overlap(s))})
for obj in (body,vest,skirt):
 for k in obj.data.shape_keys.key_blocks:k.value=0
bpy.context.view_layer.update()
bpy.ops.wm.save_as_mainfile(filepath=str(out/'fate-original-body-v01.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'fate-original-body-v01.glb'),export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=False)
report={'changed':changed,'cases':cases,'sha256':hashlib.sha256((out/'fate-original-body-v01.glb').read_bytes()).hexdigest()}
(out/'silhouette-audit.json').write_text(json.dumps(report,indent=2));print(report)
