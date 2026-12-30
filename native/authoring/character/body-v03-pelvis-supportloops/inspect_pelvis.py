import bpy,json,sys,math
from collections import defaultdict,Counter
from pathlib import Path
args=sys.argv[sys.argv.index('--')+1:];out=Path(args[0]);sc=next(s for s in bpy.data.scenes if s.get('fate_offline_body_v02'));bpy.context.window.scene=sc;src=next(o for o in sc.objects if o.name.startswith('Fate_BaseBody_v01_KeyposeDraft'));m=src.data;rig=sc.objects[sc['fate_keypose_rig']];g={a.index:a.name for a in src.vertex_groups};bones=set(rig.data.bones.keys());w=[{g[x.group]:float(x.weight)for x in v.groups if g[x.group]in bones}for v in m.vertices];sem=[{g[x.group]:float(x.weight)for x in v.groups if g[x.group]not in bones}for v in m.vertices];faces=[tuple(p.vertices)for p in m.polygons];bad=[600,601,602,603,626,627,1067,1068,1069,1070,1071,1076];edge=defaultdict(list)
for fi,f in enumerate(faces):
 for i,a in enumerate(f):edge[tuple(sorted((a,f[(i+1)%len(f)])))].append(fi)
rows=[]
for f in bad:
 ids=faces[f];near=set()
 for i,a in enumerate(ids):near.update(edge[tuple(sorted((a,ids[(i+1)%len(ids)])))])
 rows.append({'face':f,'vertices':[{'i':i,'co':list(m.vertices[i].co),'deform':w[i],'semantic':sem[i]}for i in ids],'adjacent_face_ids':sorted(near-{f})})
ring={}
for side in ('L','R'):
 hip=rig.data.bones['Fate_Thigh.'+side].head_local;knee=rig.data.bones['Fate_Shin.'+side].head_local;axis=(knee-hip).normalized();a=[]
 for i,v in enumerate(m.vertices):
  if 'Fate_Thigh.'+side in w[i]and v.co.z>.70:
   a.append({'id':i,'co':list(v.co),'axial':float((v.co-hip).dot(axis)),'w':w[i],'sem':sem[i]})
 ring[side]=a
out.write_text(json.dumps({'bad_source_faces':rows,'thigh_upper_vertices':ring},indent=2)+'\n')
for r in rows:
 print('face',r['face'],'verts',[(v['i'],[round(x,4)for x in v['co']], {n:round(x,3)for n,x in v['deform'].items()},v['semantic'])for v in r['vertices']],'adj',r['adjacent_face_ids'])
