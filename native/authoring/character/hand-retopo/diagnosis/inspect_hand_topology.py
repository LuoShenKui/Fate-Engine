import bpy,sys,json,hashlib
from collections import Counter,defaultdict
from pathlib import Path
from mathutils import Vector
mode,out=sys.argv[sys.argv.index("--")+1:]
out=Path(out)
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def topology(m,faces):
 ef=defaultdict(list);adj=defaultdict(set);verts=set()
 for i,face in enumerate(faces):
  verts.update(face)
  for a,b in zip(face,face[1:]+face[:1]):ef[tuple(sorted((a,b)))].append(i);adj[a].add(b);adj[b].add(a)
 boundary=[e for e,fs in ef.items()if len(fs)==1];b=defaultdict(set)
 for a,c in boundary:b[a].add(c);b[c].add(a)
 seen=set();cycles=[]
 for a in b:
  if a in seen:continue
  todo=[a];part=set()
  while todo:
   u=todo.pop()
   if u in part:continue
   part.add(u);todo+=list(b[u]-part)
  seen|=part;cycles.append({"vertices":len(part),"closed":all(len(b[x])==2 for x in part)})
 return {"vertices":len(verts),"faces":len(faces),"face_vertex_count":dict(Counter(map(len,faces))),"boundary_edges":len(boundary),"boundary_components":cycles,"nonmanifold_edges":sum(len(v)>2 for v in ef.values()),"interior_valence":dict(Counter(len(adj[v])for v in verts if v not in b)),"edge_count":len(ef)}
result={"scope":"read-only private topology statistics; no benchmark geometry transfer","source_sha256":sha(bpy.data.filepath)}
if mode=="original":
 sc=next(s for s in bpy.data.scenes if s.get('fate_offline_body_v03'));bpy.context.window.scene=sc
 o=sc.objects['Fate_OriginalBody_Authoring_v03_UNAPPROVED'];rig=sc.objects[sc['fate_keypose_rig']];m=o.data
 names={x.index:x.name for x in o.vertex_groups};bones=set(rig.data.bones.keys());w=[{names[g.group]:float(g.weight) for g in v.groups if names[g.group] in bones and g.weight>1e-8}for v in m.vertices]
 result["hands"]={}
 for side in ("L","R"):
  h='Fate_Hand.'+side;digits=('Thumb','Index','Middle','Ring','Little')
  n={h}|{f"Fate_{d}{i}.{side}" for d in digits for i in (1,2)}
  included={i for i,a in enumerate(w) if set(a)&n}
  faces=[tuple(p.vertices) for p in m.polygons if set(p.vertices)<=included]
  H=rig.data.bones[h].matrix_local.inverted();Y=Vector((0,1,0))
  a=H@rig.data.bones['Fate_Index1.'+side].head_local;b=H@rig.data.bones['Fate_Little1.'+side].head_local
  width=b-a;width=(width-Y*width.dot(Y)).normalized();normal=width.cross(Y).normalized()
  palm=[(H@m.vertices[i].co)for i in included if set(w[i])=={h}]
  rows=[]
  for lo,hi in ((0,.04),(.04,.08),(.08,.11)):
   ps=[v for v in palm if lo<=v.y<hi]
   if ps:rows.append({"n":len(ps),"longitudinal_mm":[min(v.y for v in ps)*1000,max(v.y for v in ps)*1000],"width_mm":(max(v.dot(width)for v in ps)-min(v.dot(width)for v in ps))*1000,"depth_mm":(max(v.dot(normal)for v in ps)-min(v.dot(normal)for v in ps))*1000})
  # Actual semantic groups and deformation weight bands, never inferred new geometry.
  sem={g.name:sum(any(a.group==g.index and a.weight>0 for a in m.vertices[i].groups)for i in included) for g in o.vertex_groups if g.name.startswith("SEM_")}
  digit={}
  for d in digits:
   d1,d2=f'Fate_{d}1.{side}',f'Fate_{d}2.{side}'
   l=rig.data.bones[d1];r=rig.data.bones[d2]
   profiles=Counter(tuple(sorted((k,round(v,3))for k,v in w[i].items()))for i in included if d1 in w[i]or d2 in w[i])
   digit[d]={"bones":[d1,d2],"first_length_mm":l.length*1000,"second_length_mm":r.length*1000,
     "weights":[{"influences":dict(k),"vertex_count":v}for k,v in sorted(profiles.items())],
     "root_parent":l.parent.name,"second_parent":r.parent.name}
  result["hands"][side]={"topology":topology(m,faces),"rigid_hand_vertices":len(palm),"rigid_palm_rows":rows,
    "semantic_counts":{k:v for k,v in sem.items()if v},"digit":digit,
    "palm_finger_root_count":sem.get("SEM_PalmFingerRoot."+side,0),"hand_skeleton_bones":sorted(n)}
elif mode=="benchmark":
 o=next(o for o in bpy.data.objects if o.name.strip()=="Hand - Stylized")
 m=o.data;result["benchmark"]={"object":"CC0 stylized hand construction (private analysis only)","topology":topology(m,[tuple(p.vertices)for p in m.polygons]),"modifiers":[x.type for x in o.modifiers],"shape_key_count":len(m.shape_keys.key_blocks)if m.shape_keys else 0,"rigged":any(x.type=="ARMATURE"for x in o.modifiers),"vertex_groups_count":len(o.vertex_groups)}
out.write_text(json.dumps(result,indent=2))
print(result)
