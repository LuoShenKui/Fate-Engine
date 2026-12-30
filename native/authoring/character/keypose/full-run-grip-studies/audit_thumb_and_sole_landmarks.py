import bpy,sys,json,hashlib
from collections import Counter
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
out=Path(sys.argv[sys.argv.index('--')+1]);out.mkdir(parents=True,exist_ok=False);sc=next(s for s in bpy.data.scenes if s.get('fate_offline_grip_study'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];body=sc.objects['Fate_OriginalBody_Authoring_v03_UNAPPROVED'];mesh=body.data;mesh.calc_loop_triangles();tri=[tuple(t.vertices)for t in mesh.loop_triangles];groups={g.index:g.name for g in body.vertex_groups}
weights=[{groups[x.group]:float(x.weight)for x in v.groups if groups[x.group]in rig.data.bones}for v in mesh.vertices];sem=[{groups[x.group]:float(x.weight)for x in v.groups if groups[x.group]not in rig.data.bones}for v in mesh.vertices]
landmarks={}
for side,ids in [('L',{'heel':1026,'flat':1038,'toe':1010}),('R',{'heel':1427,'flat':1455,'toe':1443})]:
 name=f'Fate_Foot.{side}';b=rig.data.bones[name];landmarks[side]={}
 for n,i in ids.items():
  v=mesh.vertices[i].co;local=b.matrix_local.inverted()@v;landmarks[side][n]={'source_vertex_id':i,'ankle_rest_bone_local_xyz_m':list(local),'bone_name':name,'deform_weights':weights[i],'rest_vertex_relative_ankle_world_blender_xyz_m':list(v-b.head_local)}
  assert abs(weights[i].get(name,0)-1)<1e-6
sole={'scope':'actual Body-v03 Blender rest mesh rigid source sole landmark vertices, child joint ankle-local coordinates; must map/verify exact signed native GLB split vertex/rest inverse bind before runtime admission','body_v03_positions_sha256':'bd842531d00f0ffbf106df3e1f8f25d14754987a64f8765b8f14784597d8c35c','body_v03_weights_sha256':'f757a38dd1b3f0308a0931a0765e9a8b545de4f2965a410943cf191f9057df0a','rig_rest_signature':'01064a0fd465ced21f5a2106e46ac29c9e07d95cfb8299b5842815865ffffdd0','landmarks':landmarks,'native_admitted':False}
(out/'sole-landmark-offsets.json').write_text(json.dumps(sole,indent=2)+'\n')
# Actual one bounded rejected grip sample, identify residual source pairs and
# influence ownership. The same two pairs repeat at every 33 frame sample.
sc.frame_set(1);bpy.context.view_layer.update();e=body.evaluated_get(bpy.context.evaluated_depsgraph_get());em=e.to_mesh();pos=[v.co.copy()for v in em.vertices];e.to_mesh_clear();tree=BVHTree.FromPolygons(pos,tri,all_triangles=True,epsilon=0);pairs=sorted((a,b)for a,b in tree.overlap(tree)if a<b and not set(tri[a])&set(tri[b]))
rows=[]
for a,b in pairs:
 row={'triangle_ids':[a,b],'triangles':[]}
 for j in (a,b):row['triangles'].append({'triangle_vertex_ids':list(tri[j]),'vertices':[{'id':i,'deform_weights':weights[i],'semantic_groups':sem[i]}for i in tri[j]]})
 rows.append(row)
(out/'thumb-residual-ownership.json').write_text(json.dumps({'scope':'actual offline rejected grip source Body-v03 frame1 nonadjacent true BVH candidate pairs, no native art acceptance','source_private_grip_sha256':hashlib.sha256(Path(bpy.data.filepath).read_bytes()).hexdigest(),'pairs':rows},indent=2)+'\n');print('actual sole landmark offsets+thumb residual',len(pairs));print(json.dumps(sole,indent=2))
