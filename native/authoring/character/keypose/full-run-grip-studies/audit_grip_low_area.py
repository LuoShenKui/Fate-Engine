import bpy,sys,json,hashlib
from pathlib import Path
from mathutils.bvhtree import BVHTree
out=Path(sys.argv[sys.argv.index('--')+1]);sc=next(s for s in bpy.data.scenes if s.get('fate_offline_grip_study'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];body=sc.objects['Fate_OriginalBody_Authoring_v03_UNAPPROVED'];m=body.data;m.calc_loop_triangles();tri=[tuple(t.vertices)for t in m.loop_triangles];g={a.index:a.name for a in body.vertex_groups};sc.frame_set(1);bpy.context.view_layer.update();e=body.evaluated_get(bpy.context.evaluated_depsgraph_get());em=e.to_mesh();p=[v.co.copy()for v in em.vertices];e.to_mesh_clear();q=[v.co.copy()for v in m.vertices]
def area(p,t):a,b,c=(p[i]for i in t);return (b-a).cross(c-a).length*.5
rows=[]
for j,t in enumerate(tri):
 old,new=area(q,t),area(p,t)
 if old>1e-10 and new/old<.1:
  verts=[]
  for i in t:
   v=m.vertices[i];verts.append({'id':i,'deform_weights':{g[x.group]:float(x.weight)for x in v.groups if g[x.group]in rig.data.bones},'semantic_groups':{g[x.group]:float(x.weight)for x in v.groups if g[x.group]not in rig.data.bones}})
  rows.append({'triangle':j,'source_face':m.loop_triangles[j].polygon_index,'original_rest_area_m2':old,'evaluated_area_m2':new,'ratio':new/old,'vertex_ids':list(t),'vertices':verts})
out.write_text(json.dumps({'scope':'actual source Body-v03 final rejected grip2 key1 low-area ownership (repeats all33), not production','source_private_grip_sha256':hashlib.sha256(Path(bpy.data.filepath).read_bytes()).hexdigest(),'low_area_triangles':rows},indent=2)+'\n');print(json.dumps(rows,indent=2))
