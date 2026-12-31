"""Read-only actual subdivision child orientation and topology localization."""
import bpy,sys,json,hashlib
from pathlib import Path
from collections import defaultdict
from mathutils import Vector
source,receipt,recipe,out=map(Path,sys.argv[sys.argv.index('--')+1:]);out.mkdir(exist_ok=False)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
before=sha(source);r=json.loads(receipt.read_text());R=json.loads(recipe.read_text());assert before==r['candidate_source_sha256'] and sha(recipe)==r['replacement_recipe_sha256']
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);o=next(x for x in bpy.context.scene.objects if x.type=='MESH');m=o.data
owners=m.attributes['ART_OrbitalRetopo_SourceFaceID'];parent={};face_by_id={};normal=lambda q:(q[1]-q[0]).cross(q[2]-q[0])
base_max=owners.data[r['actual_retained_source_faces_exact']].value-1
allfaces=R['new_faces'];newoldids=sorted({int(i)for q in allfaces for i in q if i>=R['old_source_vertex_count']});assert len(newoldids)==len(R['new_vertices'])
for p in m.polygons:
 i=owners.data[p.index].value;q=[o.matrix_world@m.vertices[j].co for j in p.vertices]
 parent[i]=sum((normal([q[0],q[j],q[j+1]])for j in range(1,len(q)-1)),Vector());face_by_id[i]=p.index
bpy.context.view_layer.update();e=o.evaluated_get(bpy.context.evaluated_depsgraph_get());me=e.to_mesh();A=me.attributes['ART_OrbitalRetopo_SourceFaceID'];counts=defaultdict(int);defects=[]
for p in me.polygons:
 i=A.data[p.index].value;k=counts[i];counts[i]+=1
 if i<=base_max:continue
 q=[e.matrix_world@me.vertices[j].co for j in p.vertices]
 for j in range(1,len(q)-1):
  n=normal([q[0],q[j],q[j+1]]);dot=n.normalized().dot(parent[i].normalized())
  if dot<=0:
   p0=m.polygons[face_by_id[i]];defects.append({'parent_lineage':i,'new_recipe_face_index':i-base_max-1,'child':k,'fan':j-1,'normal_dot':dot,'actual_parent_vertex_ids':list(p0.vertices),'actual_parent_positions':[list(m.vertices[x].co)for x in p0.vertices],'recipe_face_vertex_ids':allfaces[i-base_max-1],'child_positions':[list(q[x])for x in [0,j,j+1]],'parent_normal':list(parent[i].normalized()),'child_normal':list(n.normalized())})
e.to_mesh_clear();assert sha(source)==before
(out/'receipt.json').write_text(json.dumps({'source_sha256':before,'source_unchanged':True,'negative_child_count':len(defects),'defects':defects},indent=2));print(json.dumps(defects,indent=2))
