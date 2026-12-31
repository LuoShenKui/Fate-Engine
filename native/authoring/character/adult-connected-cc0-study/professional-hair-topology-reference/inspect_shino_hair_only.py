"""Read only the authorized pixiv CC0 Shino hair/backshell geometry.
No geometry copy, pixels, coordinates, body or eye streams in output.
"""
import collections, hashlib, json, math, pathlib, statistics, struct, sys
p=pathlib.Path(sys.argv[1]); b=p.read_bytes()
assert hashlib.sha256(b).hexdigest()=="1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5"
assert b[:4]==b'glTF'; n=struct.unpack_from('<I',b,12)[0]; j=json.loads(b[20:20+n]);binary=b[28+n:]
assert j['extensions']['VRM']['meta']['title']=='Sendagaya Shino' and j['extensions']['VRM']['meta']['licenseName']=='CC0'
def accessor(i):
 a=j['accessors'][i];v=j['bufferViews'][a['bufferView']];fmt='<'+{'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[a['type']]*{5123:'H',5125:'I',5126:'f'}[a['componentType']]
 n=struct.calcsize(fmt);stride=v.get('byteStride',n);offset=v.get('byteOffset',0)+a.get('byteOffset',0)
 return [struct.unpack_from(fmt,binary,offset+k*stride)for k in range(a['count'])]
def stats(xs):
 return dict(min=min(xs),median=statistics.median(xs),max=max(xs))
def measure(mesh_idx, index, prim):
 a=prim['attributes']; ids=[r[0] for r in accessor(prim['indices'])];used=set(ids); pos=accessor(a['POSITION']); UV=accessor(a['TEXCOORD_0']); normal=accessor(a['NORMAL']); joint=accessor(a['JOINTS_0']);weight=accessor(a['WEIGHTS_0'])
 # Exact-position weld diagnostic within each primitive (not an authoring weld).
 key={i:pos[i] for i in used}; geom=set(key.values()); edges=collections.Counter();adj=collections.defaultdict(set); area=0;degenerate=0;uvdeg=0
 uvs=set(UV[i]for i in used)
 for x,y,z in zip(ids[0::3],ids[1::3],ids[2::3]):
  t=[key[x],key[y],key[z]]
  if len(set(t))<3:degenerate+=1
  for u,v in ((t[0],t[1]),(t[1],t[2]),(t[2],t[0])):
   edges[tuple(sorted((u,v)))]+=1;adj[u].add(v);adj[v].add(u)
  u=[t[1][d]-t[0][d]for d in range(3)];v=[t[2][d]-t[0][d]for d in range(3)]
  area+=.5*math.sqrt(sum((u[(d+1)%3]*v[(d+2)%3]-u[(d+2)%3]*v[(d+1)%3])**2 for d in range(3)))
  u=UV[x];v=UV[y];w=UV[z]
  if abs((v[0]-u[0])*(w[1]-u[1])-(v[1]-u[1])*(w[0]-u[0]))<=1e-12:uvdeg+=1
 remain=set(geom); components=[]
 while remain:
  seen={remain.pop()};st=list(seen)
  while st:
   for v in adj[st.pop()]:
    if v in remain:remain.remove(v);seen.add(v);st.append(v)
  components.append(len(seen))
 skin=next(j['skins'][node['skin']]for node in j['nodes'] if node.get('mesh')==mesh_idx)
 names={j['nodes'][skin['joints'][k]].get('name','') for i in used for k,w in zip(joint[i],weight[i]) if w>0}
 bbox=[round(1000*(max(v[d]for v in geom)-min(v[d]for v in geom)),3)for d in range(3)]
 return dict(primitive=index,material=j['materials'][prim['material']]['name'],alpha=j['materials'][prim['material']]['alphaMode'],triangles=len(ids)//3,split_vertices=len(used),exact_welded_vertices=len(geom),components=sorted(components,reverse=True),boundary_edges=sum(n==1 for n in edges.values()),nonmanifold_edges=sum(n>2 for n in edges.values()),degenerate_triangles=degenerate,uv_degenerate_triangles=uvdeg,uv_distinct=len(uvs),UV_span=[round(max(v[d]for v in uvs)-min(v[d]for v in uvs),6)for d in range(2)],bbox_extent_mm=bbox,surface_area_mm2=round(area*1e6,2),positive_bone_count=len(names),root_has_head=any(n.lower().endswith('head')for n in names),joint_names=sorted(names))
hair=[measure(2,i,v)for i,v in enumerate(j['meshes'][2]['primitives'])]
# Select actual HairBack only, not any other surface.
back=[measure(1,i,v)for i,v in enumerate(j['meshes'][1]['primitives']) if v['material']==14]
mats=[]
for i in (14,15,16):
 m=j['materials'][i];ext=j['extensions']['VRM']['materialProperties'][i]
 mats.append(dict(name=m['name'],alpha=m['alphaMode'],doubleSided=m.get('doubleSided',False),shader=ext['shader'],cutoff=ext['floatProperties'].get('_Cutoff'),textures=sorted(ext['textureProperties']),outline_width=ext['floatProperties'].get('_OutlineWidth')))
report=dict(source_sha256=hashlib.sha256(b).hexdigest(),asset_title=j['extensions']['VRM']['meta']['title'],license='CC0',exporter=j['extensions']['VRM']['exporterVersion'],hair_only=True,primitive_count=len(hair),hair_triangle_count=sum(h['triangles']for h in hair),exact_welded_component_counts=collections.Counter(len(h['components'])for h in hair),triangles=stats([h['triangles']for h in hair]),split_vertices_per_primitive=stats([h['split_vertices']for h in hair]),boundary_edges=stats([h['boundary_edges']for h in hair]),joint_count=stats([h['positive_bone_count']for h in hair]),hair_primitives=hair,hairback=back,materials=mats)
print(json.dumps(report,indent=2))
