"""Trace actual rejected Grip2 low-area original V03 face3039 through
new V04b IP support source face mapping at all33 exact key/midpoint samples.
"""
import bpy,sys,json,hashlib
from pathlib import Path
p,out=map(Path,sys.argv[sys.argv.index('--')+1:]);m=json.loads(p.read_text());sha=lambda f:hashlib.sha256(Path(f).read_bytes()).hexdigest();sc=next(s for s in bpy.data.scenes if s.get('fate_offline_body_v04b'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];old=sc.objects['Fate_OriginalBody_Authoring_v03_UNAPPROVED'];new=sc.objects['Fate_OriginalBody_Authoring_v04b_UNAPPROVED'];old.hide_viewport=False;new.hide_viewport=False;old.hide_set(False);new.hide_set(False)
source_face=3039;faces_new=[i for i,x in enumerate(m['new_face_source_indices'])if x==source_face];assert len(faces_new)==2
rows=[]
for j in range(17):
 sc.frame_set(j+1);bpy.context.view_layer.update();rows.append({b.name:(b.rotation_quaternion.copy(),b.location.copy(),b.scale.copy())for b in rig.pose.bones})
rig.animation_data.action=None

def pose(j):
 i=j//2;f=(j%2)*.5;a,b=rows[i],rows[min(i+1,16)]
 for pb in rig.pose.bones:
  q,l,s=a[pb.name];q2,l2,s2=b[pb.name];pb.rotation_mode='QUATERNION';pb.rotation_quaternion=q if not f else q.slerp(q2,f);pb.location=l if not f else l.lerp(l2,f);pb.scale=s if not f else s.lerp(s2,f)
 bpy.context.view_layer.update()
def prepared(obj,faces):
 z=obj.data;z.calc_loop_triangles();rest=[v.co.copy()for v in z.vertices];g={a.index:a.name for a in obj.vertex_groups};data=[]
 for j,t in enumerate(z.loop_triangles):
  if t.polygon_index not in faces:continue
  ids=list(t.vertices);a,b,c=ids;area=(rest[b]-rest[a]).cross(rest[c]-rest[a]).length*.5
  data.append({'triangle_id':j,'source_polygon':t.polygon_index,'vertex_ids':ids,'rest_area_m2':area,'vertices':[{'id':i,'deform_weights':{g[w.group]:float(w.weight)for w in z.vertices[i].groups if g[w.group]in rig.data.bones},'new_v03_barycentric':m['new_vertex_interpolation'].get(str(i))if obj==new else None}for i in ids]})
 return data
spec={'v03':prepared(old,[source_face]),'v04b':prepared(new,faces_new)};results={n:[]for n in spec}
for j in range(33):
 pose(j);dg=bpy.context.evaluated_depsgraph_get()
 for n,obj in [('v03',old),('v04b',new)]:
  e=obj.evaluated_get(dg);em=e.to_mesh();p0=[v.co.copy()for v in em.vertices];e.to_mesh_clear();row={}
  for t in spec[n]:
   a,b,c=t['vertex_ids'];A=(p0[b]-p0[a]).cross(p0[c]-p0[a]).length*.5;row[str(t['triangle_id'])]=A/t['rest_area_m2']
  results[n].append(row)
mn={n:min(x for row in rows for x in row.values())for n,rows in results.items()};assert mn['v03']<.1 and mn['v04b']>=.1
r={'scope':'actual old failing source V03 face3039 and new V04b mapped IP split faces, real all33 Grip2 key/midpoint area ratios, no native or art approval','source_map_sha256':sha(p),'source_face_v03':source_face,'candidate_face_ids':faces_new,'source_and_candidate_triangle_lineage':spec,'area_ratio_each_sample':results,'min_area_ratio':mn};out.write_text(json.dumps(r,indent=2)+'\n');print('PASS traced IP face lineage min ratios',mn,'mapped new faces',faces_new)
