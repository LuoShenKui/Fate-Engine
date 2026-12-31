"""Read-only actual skin socket geometry/ray clearance; no source modification."""
import bpy,sys,json,hashlib
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np
src,witness,out=map(Path,sys.argv[sys.argv.index('--')+1:])
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(src)=='19412a00e16089b66693aabe66a16edcccc43464d617102c262014600b9bf206' and sha(witness)=='37f0d8b2d09c94c0600cab156b8ad17bbe92ba102a446a27706b7696f00e6725'
w=json.loads(witness.read_text());bpy.ops.wm.open_mainfile(filepath=str(src.resolve()),use_scripts=False);s=bpy.context.scene
skin=s.objects['Fate_Artist_CC0_MaturePrimary02Retopo_SkinDraft'];assert len([o for o in s.objects if o.type=='MESH'])==1
def tree(obj,m):
 m.calc_loop_triangles();v=[obj.matrix_world@r.co for r in m.vertices];t=[tuple(q.vertices)for q in m.loop_triangles];return BVHTree.FromPolygons(v,t,all_triangles=True),len(v),len(t)
raw,rn,rt=tree(skin,skin.data)
for mod in skin.modifiers:
 if mod.type=='SUBSURF':mod.levels=1;mod.render_levels=1
bpy.context.view_layer.update();ob=skin.evaluated_get(bpy.context.evaluated_depsgraph_get());me=ob.to_mesh();ev,en,et=tree(ob,me)
def hits(t,x,z):
 p=Vector((x,-.25,z));d=Vector((0,1,0));res=[]
 for _ in range(8):
  q,n,i,dist=t.ray_cast(p,d,.35)
  if q is None:break
  res.append([float(q.y),[float(c)for c in n],int(i)]);p=q+d*.000005
 return res
rows={}
for side,a in w.items():
 ids=a['new_source_rim_vertex_ids'];pos=np.array([list(skin.matrix_world@skin.data.vertices[i].co)for i in ids]);assert np.max(abs(pos-np.array(a['actual_world_positions'])))<1e-8
 center=np.mean(pos,axis=0);fit=np.linalg.lstsq(np.column_stack((pos[:,0]-center[0],pos[:,2]-center[2],np.ones(len(pos)))),pos[:,1],rcond=None)[0]
 r=[]
 for f in (0.,.25,.5,.7,.85,.93,.97,.99,1.,1.005,1.015):
  vals=[]
  for i,v in enumerate(pos):
   # Actual rim projection scaled only for read-only clearance probes.
   xz=center[[0,2]]+f*(v[[0,2]]-center[[0,2]]);plane=fit[0]*(xz[0]-center[0])+fit[1]*(xz[1]-center[2])+fit[2]
   vals.append({'source_rim_row':i,'xyz_probe':[float(xz[0]),float(plane),float(xz[1])],'raw_hits':hits(raw,*xz),'eval_hits':hits(ev,*xz)})
  r.append({'fraction':f,'samples':vals})
 rows[side]={'center':list(center),'actual_rim_plane_y_coeff_xz_offset':list(fit),'rim_plane_dy_minmax':[float(np.min(pos[:,1]-(np.column_stack((pos[:,0]-center[0],pos[:,2]-center[2],np.ones(len(pos))))@fit))),float(np.max(pos[:,1]-(np.column_stack((pos[:,0]-center[0],pos[:,2]-center[2],np.ones(len(pos))))@fit)))], 'rows':r}
print('Actual raw/eval geometry',rn,rt,en,et)
ob.to_mesh_clear()
assert sha(src)=='19412a00e16089b66693aabe66a16edcccc43464d617102c262014600b9bf206'
out.write_text(json.dumps({'source_sha256':sha(src),'witness_sha256':sha(witness),'raw':[rn,rt],'eval':[en,et],'eyes':rows},indent=2,sort_keys=True)+'\n')
