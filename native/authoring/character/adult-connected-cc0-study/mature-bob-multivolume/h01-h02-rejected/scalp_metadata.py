import bpy,sys
from mathutils import Vector
from mathutils.bvhtree import BVHTree
bpy.ops.wm.open_mainfile(filepath=sys.argv[sys.argv.index('--')+1],use_scripts=False)
for o in bpy.context.scene.objects: print('OBJECT',o.name,o.type,tuple(o.dimensions),o.hide_render)
body=max((o for o in bpy.context.scene.objects if o.type=='MESH'),key=lambda o:len(o.data.vertices));d=bpy.context.evaluated_depsgraph_get();e=body.evaluated_get(d);m=e.to_mesh();m.calc_loop_triangles();v=[e.matrix_world@x.co for x in m.vertices];t=[tuple(p.vertices)for p in m.loop_triangles if min(v[i].z for i in p.vertices)>1.48];tree=BVHTree.FromPolygons(v,t,all_triangles=True)
for p in [(.027,-.105,1.630),(.027,-.080,1.643),(.020,-.05,1.650),(-.01,-.11,1.627),(-.035,-.12,1.61),(-.06,-.105,1.59),(-.08,-.07,1.56),(-.080,-.035,1.51),(-.07,-.015,1.47),(-.07,-.06,1.445),(-.07,-.04,1.43)]:
 h=tree.find_nearest(Vector(p));print('NEAR',p,list(h[0]),list(h[1]),h[3])
e.to_mesh_clear()
