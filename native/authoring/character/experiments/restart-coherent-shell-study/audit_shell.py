import bpy,sys,json
from mathutils.bvhtree import BVHTree
from pathlib import Path
p=Path(sys.argv[sys.argv.index('--')+1]);sc=bpy.context.scene;dep=bpy.context.evaluated_depsgraph_get()
trees={};stat={}
for o in sc.objects:
 if o.type!='MESH' or o.hide_render:continue
 if not (o.name.startswith('ArtR1') or o.name.startswith('Fate Art A01')):continue
 e=o.evaluated_get(dep);m=e.to_mesh();m.calc_loop_triangles()
 v=[o.matrix_world@x.co for x in m.vertices];t=[tuple(x.vertices) for x in m.loop_triangles]
 trees[o.name]=BVHTree.FromPolygons(v,t,all_triangles=True)
 stat[o.name]={'verts':len(v),'tris':len(t),'degenerate':sum((v[b]-v[a]).cross(v[c]-v[a]).length*.5<1e-12 for a,b,c in t)}
 e.to_mesh_clear()
hn=next(n for n in trees if n.startswith('Fate Art A01'));hair=[n for n in trees if n.startswith('ArtR1')]
for n in hair:stat[n]['head_intersect_triangle_pairs']=len(trees[n].overlap(trees[hn]))
result={'art_acceptance':False,'runtime_acceptance':False,'objects':stat,'packed_images':[i.name for i in bpy.data.images if i.packed_file],'visible_private_ref':False}
p.write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
