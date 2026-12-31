"""Blender background, read-only anatomy benchmark. Input exact GLB/VRM bytes.
Reports neutral world mesh geometry and diagnostic 10um position-weld topology;
never welds/modifies source assets, saves Blender files, or transfers geometry.
"""
import bpy,collections,hashlib,json,math,sys,struct
from pathlib import Path
from mathutils.kdtree import KDTree

SCALE=100_000.0 # 10 micrometre coordinate quantization, diagnostic only
ROLES={
 'shino':{'head':{'F00_000_00_Face_00_SKIN'},'body':{'F00_001_01_Body_00_SKIN'}},
 'fate':{'head':{'Fate_Head_Skin'},'neck':{'Fate_Neck_Skin'},'head_shell':{'Fate_Head_Skin'},'neck_shell':{'Fate_Neck_Skin'},'body':{'Fate_BaseBody_Neutral'}}}

def parse(path):
 raw=path.read_bytes();assert raw[:4]==b'glTF';n=struct.unpack_from('<I',raw,12)[0];return raw,json.loads(raw[20:20+n])
def poskey(p):return tuple(round(float(v)*SCALE)for v in p)
def dist(a,b):return math.sqrt(sum((x-y)**2 for x,y in zip(a,b)))
def aabb(points):
 if not points:return None
 lo=[min(p[i]for p in points)for i in range(3)];hi=[max(p[i]for p in points)for i in range(3)];return {'min_m':lo,'max_m':hi,'extent_m':[b-a for a,b in zip(lo,hi)]}
def components(graph):
 seen=set();out=[]
 for v in graph:
  if v in seen:continue
  stack=[v];seen.add(v);part=[]
  while stack:
   a=stack.pop();part.append(a)
   for b in graph[a]:
    if b not in seen:seen.add(b);stack.append(b)
  out.append(part)
 return sorted(out,key=len,reverse=True)

def topology(rows,remap=None):
 remap=remap or {};links=collections.defaultdict(lambda:collections.defaultdict(set));normals=collections.defaultdict(set)
 edges=collections.Counter();rawedges=collections.Counter();directed=collections.Counter();graph=collections.defaultdict(set);points={};weights=collections.defaultdict(set);triangles=0;degen=0
 for objid,ids,coords,ws,ns in rows:
  keys=[remap.get((objid,poskey(p)),poskey(p))for p in coords]
  for i,p,w,n in zip(keys,coords,ws,ns):points.setdefault(i,p);weights[i].add(w);normals[i].add(n);graph[i]
  for i,x in enumerate(keys):
   a,b=keys[i-1],keys[(i+1)%len(keys)];links[x][a].add(b);links[x][b].add(a)
  if len(keys)==3:triangles+=1
  if len(set(keys))!=len(keys):degen+=1
  for i in range(len(keys)):
   a,b=keys[i],keys[(i+1)%len(keys)];ra,rb=(objid,ids[i]),(objid,ids[(i+1)%len(ids)])
   if a==b:continue
   e=tuple(sorted((a,b)));edges[e]+=1;directed[a,b]+=1;rawedges[tuple(sorted((ra,rb)))]+=1;graph[a].add(b);graph[b].add(a)
 boundary={e for e,n in edges.items()if n==1};bgraph=collections.defaultdict(set)
 for a,b in boundary:bgraph[a].add(b);bgraph[b].add(a)
 loops=[]
 for part in components(bgraph):
  loops.append({'vertices':len(part),'closed_ring':all(len(bgraph[x])==2 for x in part),'bbox':aabb([points[x]for x in part])})
 comp=components(graph)
 bad_links=0
 for link in links.values():
  degrees=[len(v)for v in link.values()];bad_links+=int(len(components(link))!=1 or not(all(x==2 for x in degrees)or(degrees.count(1)==2 and all(x in (1,2)for x in degrees))))
 stats={'faces':len(rows),'triangle_faces':triangles,'geometric_vertices_10um':len(points),'raw_index_boundary_edges':sum(v==1 for v in rawedges.values()),'position_weld_boundary_edges':len(boundary),'position_weld_nonmanifold_edges':sum(v>2 for v in edges.values()),'invalid_vertex_link_fans':bad_links,'same_direction_shared_edges':sum(v==2 and (directed[a,b]==2 or directed[b,a]==2)for (a,b),v in edges.items()),'degenerate_faces_by_weld':degen,'geometric_components':len(comp),'largest_component_vertices':[len(v)for v in comp[:8]],'boundary_components':loops[:12],'bbox':aabb(list(points.values()))}
 return stats,points,weights,boundary,directed,normals

def seam(a,b):
 _,pa,wa,ea,da,na=a;_,pb,wb,eb,db,nb=b;sa={x for e in ea for x in e};sb={x for e in eb for x in e};shared=ea&eb;vs=sa&sb
 def matched(src,dst,ps,pd):
  if not src or not dst:return None,{}
  ordered=sorted(dst);kd=KDTree(len(ordered))
  for i,k in enumerate(ordered):kd.insert(pd[k],i)
  kd.balance();pairs={};ds=[]
  for k in src:
   _,i,d=kd.find(ps[k]);ds.append(d)
   if d<=1e-6:pairs[k]=ordered[i]
  ds.sort();return {'source_boundary_vertices':len(ds),'minimum_m':ds[0],'median_m':ds[len(ds)//2],'max_m':ds[-1],'within_0_1mm':sum(x<=.0001 for x in ds),'within_1mm':sum(x<=.001 for x in ds),'within_5mm':sum(x<=.005 for x in ds)},pairs
 def weight_distance(x,y):
  dx=dict(x);dy=dict(y);return sum(abs(dx.get(k,0)-dy.get(k,0))for k in dx.keys()|dy.keys())
 ab,forward=matched(sa,sb,pa,pb);ba,reverse=matched(sb,sa,pb,pa);mapping={k:v for k,v in reverse.items()if forward.get(v)==k}
 def symmetric_weight(x,y):return max(max(min(weight_distance(a,b)for b in y)for a in x),max(min(weight_distance(a,b)for a in x)for b in y))
 def normal_dot(a,b):return max(-1.,min(1.,sum(a[i]*b[i]for i in range(3))))
 def symmetric_normal(x,y):return min(min(max(normal_dot(a,b)for b in y)for a in x),min(max(normal_dot(a,b)for a in x)for b in y))
 w=[symmetric_weight(wa[v],wb[k])for k,v in mapping.items()]
 normal=[symmetric_normal(na[v],nb[k])for k,v in mapping.items()]
 shared_near=[(x,y,mapping[x],mapping[y])for x,y in eb if x in mapping and y in mapping and tuple(sorted((mapping[x],mapping[y])))in ea]
 opposite=sum((db[x,y]==1 and da[v,u]==1)or(db[y,x]==1 and da[u,v]==1)for x,y,u,v in shared_near)
 return {'shared_position_keys_10um_grid':len(vs),'shared_weld_boundary_edges_10um_grid':len(shared),'mutual_nearest_seam_vertices_le_1um':len(mapping),'matched_seam_edges_le_1um':len(shared_near),'opposite_winding_edges_le_1um':opposite,'shared_seam_bbox':aabb([pa[x]for x in mapping.values()]),'matching_named_weight_rows_le_1e5_l1':sum(v<1e-5 for v in w),'max_symmetric_named_weight_l1':max(w)if w else None,'min_symmetric_corner_normal_dot':min(normal)if normal else None,'mean_symmetric_corner_normal_dot':sum(normal)/len(normal)if normal else None,'a_to_b':ab,'b_to_a':ba},mapping

def import_measure(path,kind):
 raw,d=parse(path);src_hash=hashlib.sha256(raw).hexdigest();vrm=d.get('extensions',{}).get('VRM',{});bpy.ops.wm.read_factory_settings(use_empty=True)
 # .vrm is a GLB envelope; Blender operator accepts an explicit local path.
 bpy.ops.import_scene.gltf(filepath=str(path),merge_vertices=False)
 arms=[o for o in bpy.context.scene.objects if o.type=='ARMATURE'];mesh_names={n.get('name')for n in d.get('nodes',[])if 'mesh'in n};meshes=[o for o in bpy.context.scene.objects if o.type=='MESH' and o.name in mesh_names];helpers=[o.name for o in bpy.context.scene.objects if o.type=='MESH' and o not in meshes]
 for o in arms:o.data.pose_position='REST'
 for o in meshes:
  if o.data.shape_keys:
   for key in o.data.shape_keys.key_blocks[1:]:key.value=0
 bpy.context.view_layer.update();deps=bpy.context.evaluated_depsgraph_get();roles=ROLES[kind];role_rows={k:[]for k in roles};mesh_rows=[];all_skin=[]
 for obj in meshes:
  m=obj.data;basis=m.shape_keys.key_blocks[0].data if m.shape_keys else m.vertices;coords=[tuple(obj.matrix_world@v.co)for v in basis];evaluated=obj.evaluated_get(deps);em=evaluated.to_mesh()
  eval_delta=None
  if len(em.vertices)==len(coords):eval_delta=max((dist(p,tuple(evaluated.matrix_world@v.co))for p,v in zip(coords,em.vertices)),default=0.)
  evaluated.to_mesh_clear();materials=[x.material.name if x.material else ''for x in obj.material_slots];counts=collections.Counter();used=collections.defaultdict(set);vg={g.index:g.name for g in obj.vertex_groups}
  weight_rows=[tuple(sorted((vg[g.group],round(float(g.weight),7))for g in v.groups if g.group in vg and g.weight>1e-8))for v in m.vertices];normal_transform=obj.matrix_world.to_3x3().inverted_safe().transposed();loop_normals=[tuple((normal_transform@n.vector).normalized())for n in m.corner_normals]
  for p in m.polygons:
   mat=materials[p.material_index]if p.material_index<len(materials)else '';counts[mat]+=1;used[mat].update(p.vertices)
   for role,names in roles.items():
    if mat in names and (role!='head_shell' or obj.name=='Fate_Head_Base_v01') and (role!='neck_shell' or obj.name=='Fate_Neck_Interface_v01'):
     ids=list(p.vertices);role_rows[role].append((obj.name,ids,[coords[i]for i in ids],[weight_rows[i]for i in ids],[loop_normals[i]for i in p.loop_indices]));all_skin.extend(coords[i]for i in ids)
  keys=[]
  if m.shape_keys:
   for key in m.shape_keys.key_blocks[1:]:
    movement=[(key.data[i].co-basis[i].co).length for i in range(len(basis))];keys.append({'name':key.name,'affected_vertices_gt_1um':sum(x>1e-6 for x in movement),'max_local_delta_m':max(movement,default=0.)})
  mesh_rows.append({'object':obj.name,'vertices':len(m.vertices),'polygons':len(m.polygons),'materials':[{'name':mat,'polygons':n,'used_raw_vertices':len(used[mat])}for mat,n in counts.items()],'neutral_bbox':aabb(coords),'rest_evaluated_max_delta_m':eval_delta,'shape_key_count':len(keys),'shape_keys':keys})
 role_top={k:topology(rows)for k,rows in role_rows.items()};links={}
 for a,b in [('head','body'),('head','neck'),('neck','body'),('head_shell','neck_shell'),('neck_shell','body')]:
  if a in role_top and b in role_top:
   report,mapping=seam(role_top[a],role_top[b]);links[a+'__'+b]=report
   if kind=='shino' and a=='head' and b=='body':
    remap={(obj,k):v for obj in {row[0]for row in role_rows[b]}for k,v in mapping.items()};links[a+'__'+b]['matched_seam_union_diagnostic']=topology(role_rows[a]+role_rows[b],remap)[0]
 arm_rows=[];bone_pts={}
 for arm in arms:
  for b in arm.data.bones:bone_pts[b.name]=tuple(arm.matrix_world@b.head_local)
  arm_rows.append({'object':arm.name,'bones':len(arm.data.bones)})
 bone_map={x['bone']:d['nodes'][x['node']].get('name')for x in vrm.get('humanoid',{}).get('humanBones',[])} if kind=='shino' else {'hips':'Fate_Pelvis','neck':'Fate_Neck','head':'Fate_Head','leftEye':'Fate_Eye_L','rightEye':'Fate_Eye_R','leftShoulder':'Fate_UpperArm.L','rightShoulder':'Fate_UpperArm.R','leftUpperArm':'Fate_UpperArm.L','rightUpperArm':'Fate_UpperArm.R','leftFoot':'Fate_Foot.L','rightFoot':'Fate_Foot.R'}
 bone_metrics={}
 for a,b in [('head','neck'),('leftEye','rightEye'),('leftShoulder','rightShoulder'),('leftUpperArm','rightUpperArm'),('head','hips'),('leftFoot','head')]:
  x=bone_pts.get(bone_map.get(a));y=bone_pts.get(bone_map.get(b));bone_metrics[a+'__'+b]=dist(x,y)if x is not None and y is not None else None
 rawm=[]
 for i,m in enumerate(d.get('meshes',[])):
  pr=m['primitives'];rawm.append({'name':m.get('name'),'primitives':len(pr),'position_accessor_ids':sorted(set(p['attributes']['POSITION']for p in pr)),'target_counts':sorted(set(len(p.get('targets',[]))for p in pr)),'declared_target_names':pr[0].get('extras',{}).get('targetNames',m.get('extras',{}).get('targetNames',[]))})
 return {'asset_sha256':src_hash,'asset_generator':d.get('asset',{}).get('generator'),'vrm_exporter_version':vrm.get('exporterVersion'),'vrm_title':vrm.get('meta',{}).get('title'),'vrm_license':vrm.get('meta',{}).get('licenseName'),'vrm_author_declared':vrm.get('meta',{}).get('author'),'raw_nodes':len(d.get('nodes',[])),'raw_skins':[len(s['joints'])for s in d.get('skins',[])],'all_skins_same_joint_palette':all(s['joints']==d['skins'][0]['joints']for s in d.get('skins',[])),'raw_meshes':rawm,'raw_materials':[{'name':m.get('name'),'alpha':m.get('alphaMode','OPAQUE'),'primitives_using':sum(p.get('material')==i for mesh in d.get('meshes',[])for p in mesh['primitives'])}for i,m in enumerate(d.get('materials',[]))],'vrm_humanoid_count':len(bone_map)if kind=='shino'else None,'vrm_secondary_groups':len(vrm.get('secondaryAnimation',{}).get('boneGroups',[])),'vrm_expression_groups':[{'name':x.get('name'),'preset':x.get('presetName'),'bindings':len(x.get('binds',[]))}for x in vrm.get('blendShapeMaster',{}).get('blendShapeGroups',[])],'blender_importer_helper_meshes_excluded':helpers,'blender_meshes':mesh_rows,'blender_armatures':arm_rows,'bone_landmark_distances_m':bone_metrics,'bone_landmark_map':bone_map if kind=='fate' else {k:bone_map[k]for k in ('head','neck','hips','leftEye','rightEye','leftShoulder','rightShoulder','leftUpperArm','rightUpperArm','leftFoot','rightFoot')},'skin_body_bbox':aabb(all_skin),'role_topology':{k:v[0]for k,v in role_top.items()},'seams':links}

def main():
 args=sys.argv[sys.argv.index('--')+1:];assert len(args)==4
 a,b,fate_raw,out=map(Path,args);assert out.parent.is_dir() and not out.exists() and not out.is_symlink(),'Fresh output required';inputs=(a,b,fate_raw);before=[hashlib.sha256(x.read_bytes()).hexdigest()for x in inputs];raw,raw_doc=parse(fate_raw);unbaked={'asset_sha256':hashlib.sha256(raw).hexdigest(),'target_names_by_mesh':{m.get('name'):m.get('extras',{}).get('targetNames',[])for m in raw_doc['meshes'] if m.get('extras',{}).get('targetNames')}};result={'version':1,'kind':'read_only_blender_vroid_fate_neutral_anatomy_benchmark','blender_version':bpy.app.version_string,'weld_diagnostic_quantization_m':1/SCALE,'source_assets_mutated':False,'art_accepted':False,'shino':import_measure(a,'shino'),'fate':import_measure(b,'fate'),'fate_uncooked_authoring_morph_inventory':unbaked}
 assert [hashlib.sha256(x.read_bytes()).hexdigest()for x in inputs]==before,'Source changed during neutral inspection';result['all_input_hashes_unchanged']=True
 with out.open('x')as f:f.write(json.dumps(result,sort_keys=True,indent=2,allow_nan=False)+'\n')
if __name__=='__main__':main()
