import bpy,sys,json,hashlib,math
from pathlib import Path
from mathutils.bvhtree import BVHTree
root=Path('/tmp/fate-restart-art')
names=['A13 front flow | 01 | dominant side-part sweep','A13 front flow | 02 | interior swept wedge','A13 front flow | 03 | narrow central swept fringe','A17 | far bang curved underside']
head='Fate Art A01 | independent face control cage'
def read(p):
 bpy.ops.wm.open_mainfile(filepath=str(p))
 dep=bpy.context.evaluated_depsgraph_get();trees={};signatures={}
 for o in bpy.context.scene.objects:
  if o.type!='MESH' or o.hide_render:continue
  ev=o.evaluated_get(dep);m=ev.to_mesh();m.calc_loop_triangles()
  v=[o.matrix_world@x.co for x in m.vertices];t=[tuple(x.vertices) for x in m.loop_triangles]
  trees[o.name]=BVHTree.FromPolygons(v,t,all_triangles=True)
  sig=hashlib.sha256()
  for x in o.data.vertices:sig.update(str(tuple(x.co)).encode())
  if o.data.shape_keys:
   for k in o.data.shape_keys.key_blocks:
    sig.update(k.name.encode())
    for x in k.data:sig.update(str(tuple(x.co)).encode())
  signatures[o.name]=sig.hexdigest()
  ev.to_mesh_clear()
 pair={n:len(trees[n].overlap(trees[head])) for n in names}
 own={}
 for i,n in enumerate(names):
  for q in names[i+1:]:own[n+' <> '+q]=len(trees[n].overlap(trees[q]))
 return {'head_triangle_pairs':pair,'fringe_triangle_pairs':own,'signatures':signatures}
base=read(root/'baseline.blend');candidate=read(root/'v2/fringe-volume-study.blend')
out={'changed_visible_meshes':[n for n,s in base['signatures'].items() if candidate['signatures'].get(n)!=s],'baseline':{k:v for k,v in base.items() if k!='signatures'},'candidate':{k:v for k,v in candidate.items() if k!='signatures'}}
(root/'v2/bvh-audit.json').write_text(json.dumps(out,indent=2))
print(json.dumps(out,indent=2))
