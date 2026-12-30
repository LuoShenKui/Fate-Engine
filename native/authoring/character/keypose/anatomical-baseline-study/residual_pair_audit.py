import bpy,json,sys,hashlib
from pathlib import Path
from collections import Counter
from mathutils import Vector
from mathutils.bvhtree import BVHTree
p=Path(sys.argv[sys.argv.index('--')+1]);sc=next(s for s in bpy.data.scenes if s.get('fate_offline_motion_study'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];body=next(o for o in sc.objects if o.name.startswith('Fate_BaseBody_v01_KeyposeDraft'));me=body.data;me.calc_loop_triangles();tris=[tuple(t.vertices)for t in me.loop_triangles];rest=[v.co.copy()for v in me.vertices];groups={g.index:g.name for g in body.vertex_groups};rows=[]
def owners(tri):
 agg=Counter();
 for i in tri:
  for g in me.vertices[i].groups:
   n=groups[g.group]
   if n in rig.data.bones:agg[n]+=g.weight
 center=sum((rest[i]for i in tri),Vector())/3
 # Semantic weight ownership only; rest center distances identify joint area.
 n=agg.most_common(1)[0][0];nearest=[]
 for b in rig.data.bones:
  if any(x in b.name for x in ('UpperArm','ForeArm','Hand')):nearest.append(((center-b.head_local).length,b.name))
 near=min(nearest)
 return {'triangle_vertex_ids':list(tri),'dominant_deform_groups':dict(agg),'nearest_arm_joint':near[1],'nearest_arm_joint_distance_m':near[0],'semantic_groups':sorted({groups[g.group]for i in tri for g in me.vertices[i].groups if groups[g.group].startswith('SEM_')})}
for i in range(17):
 sc.frame_set(i+1);bpy.context.view_layer.update();o=body.evaluated_get(bpy.context.evaluated_depsgraph_get());ev=o.to_mesh();v=[a.co.copy()for a in ev.vertices];o.to_mesh_clear();tree=BVHTree.FromPolygons(v,tris,all_triangles=True,epsilon=0);pairs=sorted({(a,b)for a,b in tree.overlap(tree) if a<b and not set(tris[a])&set(tris[b])})
 if pairs:rows.append({'native_row':i,'pairs':[{'triangle_ids':[a,b],'a':owners(tris[a]),'b':owners(tris[b])}for a,b in pairs]})
p.write_text(json.dumps({'scope':'actual evaluated residual self-overlap ownership after one widened elbow weight repair; no visual/native acceptance','source_proposal_sha256':hashlib.sha256(Path(bpy.data.filepath).read_bytes()).hexdigest(),'nonzero_native_rows':rows},indent=2)+'\n');print('Residual rows',len(rows),'pairs',sum(len(x['pairs'])for x in rows))
