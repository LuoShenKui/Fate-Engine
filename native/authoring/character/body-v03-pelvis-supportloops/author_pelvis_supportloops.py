"""Independent Body-v03 pelvis support-loop proposal; NOT native asset admission.
Actual versioned Body-v02 source mesh pelvis strip inference, explicit UV and morph
interpolation, normalized two-bone joints, strict real skin/contact gate.
No signed asset, renderer or guard mutation. No renders by default.
"""
import bpy,sys,json,math,hashlib,importlib
from pathlib import Path
from collections import Counter,defaultdict
from mathutils import Vector,Quaternion
from mathutils.bvhtree import BVHTree
args=sys.argv[sys.argv.index('--')+1:];base,recipe,upstream_map,out=map(Path,args);out.mkdir(parents=True,exist_ok=False);upstream=json.loads(upstream_map.read_text())
sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();oldfile=sha(bpy.data.filepath)
m=importlib.import_module('bl_ext.fate_local.fate_authoring').motion
sc=next(s for s in bpy.data.scenes if s.get('fate_offline_body_v02'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];src=sc.objects['Fate_OriginalBody_Authoring_v02_UNAPPROVED'];old=src.data;restsig=m.rest_signature(rig);old_action=rig.animation_data.action
orig_verts=[v.co.copy()for v in old.vertices];old_faces=[tuple(p.vertices)for p in old.polygons];groups={g.index:g.name for g in src.vertex_groups};defnames=set(rig.data.bones.keys());oldw=[{groups[x.group]:float(x.weight)for x in v.groups if x.weight>0}for v in old.vertices]
assert len(orig_verts)==2708 and len(old_faces)==2808 and len(upstream['new_face_source_indices'])==len(old_faces);assert all(abs(sum(v for n,v in w.items()if n in defnames)-1)<1e-5 for w in oldw)
old_uv={l.name:[[tuple(l.data[i].uv)for i in p.loop_indices]for p in old.polygons]for l in old.uv_layers};old_shapes={k.name:[v.co.copy()for v in k.data]for k in old.shape_keys.key_blocks};assert list(old_shapes)==['Basis','FATE_ID_BodyWaist','FATE_ID_BodyShoulder','FATE_ID_BodyLegBuild'];assert len(old_uv)==1
# Source body v02 manifold topology, actual exact first leg ring inferred by
# existing thigh ownership and B05 original generated z=.835m profile (not
# old numeric vertex IDs). Traverse adjacent quad strips toward source shared
# pelvis/crotch boundary, then down two proximal thigh rings. Explicitly
# support the diagonal crotch seam without splitting its shared vertices.
edge_faces=defaultdict(list)
for fi,f in enumerate(old_faces):
 for j,a in enumerate(f):edge_faces[tuple(sorted((a,f[(j+1)%len(f)])))].append(fi)
assert all(len(v)==2 for v in edge_faces.values())
def ordered_ring(ids):
 adj={i:{b if a==i else a for a,b in edge_faces if i in(a,b)and a in ids and b in ids}for i in ids};assert all(len(a)==2 for a in adj.values())
 ring=[min(ids),min(adj[min(ids)])]
 while len(ring)<len(ids):ring.append(next(x for x in adj[ring[-1]]if x!=ring[-2]))
 assert len(set(ring))==len(ids)and ring[0]in adj[ring[-1]];return ring

def deform(i):return {n:w for n,w in oldw[i].items()if n in defnames and w>1e-9}
def next_strip(ring,selector):
 mapping={};faces=[]
 for j,a in enumerate(ring):
  b=ring[(j+1)%len(ring)];valid=[]
  for fi in edge_faces[tuple(sorted((a,b)))]:
   f=old_faces[fi];other=set(f)-set(ring)
   if len(f)==4 and len(other)==2 and selector(other):valid.append(fi)
  assert len(valid)==1,(a,b,valid)
  fi=valid[0];f=old_faces[fi];ia=f.index(a);ib=f.index(b)
  if (ia+1)%4==ib:aa=f[(ia-1)%4];bb=f[(ib+1)%4]
  else:aa=f[(ia+1)%4];bb=f[(ib-1)%4]
  for ov,nv in [(a,aa),(b,bb)]:assert ov not in mapping or mapping[ov]==nv;mapping[ov]=nv
  faces.append(fi)
 nxt=[mapping[a]for a in ring];assert len(set(nxt))==len(ring)and len(set(faces))==len(ring)
 return nxt,faces
legs={}
for side in ('L','R'):
 th='Fate_Thigh.'+side;pl='Fate_Pelvis';first=ordered_ring({i for i,v in enumerate(orig_verts)if abs(v.z-.835)<1e-5 and deform(i)=={th:1.}});assert len(first)==32
 root,rootfaces=next_strip(first,lambda other:all(deform(v)=={pl:1.}for v in other));assert len(root)==32
 second,f1=next_strip(first,lambda other:all(deform(v)=={th:1.}and orig_verts[v].z<.80 for v in other));third,f2=next_strip(second,lambda other:all(deform(v)=={th:1.}and orig_verts[v].z<.70 for v in other));assert all(len(q)==32 for q in (second,third))
 legs[side]=([root,first,second,third],[(root,first,rootfaces),(first,second,f1),(second,third,f2)])
shared=set(legs['L'][0][0])&set(legs['R'][0][0]);assert len(shared)==9 and all(abs(orig_verts[i].x)<1e-6 and deform(i)=={'Fate_Pelvis':1.}for i in shared)
# Insert two genuine support loops before rigid first thigh ring and one in
# each next proximal band. Source pelvis root boundary remains exact shared
# seam. All original coordinates, shape values and nondeform group membership
# unchanged. Each new vertex interpolates two actual old source IDs.
verts=orig_verts.copy();neww=[dict(w)for w in oldw];interp={};support_info=[];replace={};new_columns={};face_meta=[]
fractions={0:(.3333333333333333,.6666666666666666),1:(.5,),2:(.5,)}
for side,(rings,strips)in legs.items():
 root=rings[0];col={i:j for j,rr in enumerate(root)for i in [rr]};th='Fate_Thigh.'+side
 for j in range(1,4):
  for k,v in enumerate(rings[j]):new_columns[v]=(side,root[k])
 for si,(ring,next_ring,fs)in enumerate(strips):
  middles=[]
  for j,f in enumerate(fractions[si]):
   mm={};g=f'SEM_HipSupport_B{si+1}_{j+1}.{side}'
   for k,(a,b)in enumerate(zip(ring,next_ring)):
    idx=len(verts);verts.append(orig_verts[a].lerp(orig_verts[b],f));interp[idx]=(a,b,f);new_columns[idx]=(side,root[k]);mm[a]=mm[b]=idx
    w={n:(1-f)*oldw[a].get(n,0)+f*oldw[b].get(n,0)for n in set(oldw[a])|set(oldw[b])if n in defnames};w.update({n:(1-f)*oldw[a][n]+f*oldw[b][n]for n in set(oldw[a])&set(oldw[b])if n not in defnames});w[g]=1.;neww.append(w)
   middles.append(mm);support_info.append({'side':side,'source_band_index':si,'fraction':f,'semantic_support_group':g,'vertex_count':32})
  before=set(ring)
  for fi in fs:
   face=list(old_faces[fi]);k=next(i for i in range(4)if face[i]in before and face[(i+1)%4]in before);a,b,c,d0=(face[(k+j)%4]for j in range(4));assert all(mm[a]==mm[d0]and mm[b]==mm[c]for mm in middles)
   left=[a]+[mm[a]for mm in middles]+[d0];right=[b]+[mm[b]for mm in middles]+[c];ts=[0.,*fractions[si],1.];pieces=[]
   for j in range(len(ts)-1):pieces.append(((left[j],right[j],right[j+1],left[j+1]),((k,(k+3)%4,ts[j]),((k+1)%4,(k+2)%4,ts[j]),((k+1)%4,(k+2)%4,ts[j+1]),(k,(k+3)%4,ts[j+1]))))
   replace[fi]=pieces
faces=[];uv_new={n:[]for n in old_uv}
for fi,f in enumerate(old_faces):
 if fi in replace:
  for q,idxs in replace[fi]:
   faces.append(q);face_meta.append(fi)
   for n,uv in old_uv.items():
    a=uv[fi];uv_new[n].append([tuple((1-t)*a[i][k]+t*a[j][k]for k in range(2))for i,j,t in idxs])
 else:
  faces.append(f);face_meta.append(fi)
  for n,uv in old_uv.items():uv_new[n].append(uv[fi])
# Anatomical bounded weight transfer from each shared source pelvis/crotch
# column root (shorter medial column remains pelvis-dominant longer). Do not
# change root/seam itself, lower distal knee/foot weights, v02 arms, chest,
# or any unrelated skin. Smoothstep along actual thigh axis across .16m.
W=.16;pelvis_changes=0;smooth=lambda f:max(0.,min(1.,f))**2*(3-2*max(0.,min(1.,f)))
for i,(side,root)in new_columns.items():
 th='Fate_Thigh.'+side;pl='Fate_Pelvis';w=neww[i];df={n:x for n,x in w.items()if n in defnames and x>1e-9};assert set(df)<={pl,th};axis=(rig.data.bones[th].tail_local-rig.data.bones[th].head_local).normalized();dist=(verts[i]-verts[root]).dot(axis);f=smooth(dist/W);target={pl:1-f,th:f};new={n:x for n,x in w.items()if n not in defnames};new.update({n:x for n,x in target.items()if x>1e-9})
 if new!=w:pelvis_changes+=1;neww[i]=new
assert all(neww[i]==oldw[i]for i in shared)
assert all(abs(sum(x for n,x in w.items()if n in defnames)-1)<1e-5 and len([n for n in w if n in defnames and w[n]>1e-9])<=4 for w in neww)
# Rebuild independent object, no source mesh/action data changes. UVs and shape
# keys transferred explicitly; previous material role not rewritten here.
me=bpy.data.meshes.new('Fate_OriginalBody_Authoring_v03_pelvis_supportloops_UNAPPROVED');me.from_pydata(verts,[],faces);me.update();me.calc_loop_triangles();o=bpy.data.objects.new('Fate_OriginalBody_Authoring_v03_UNAPPROVED',me);sc.collection.objects.link(o);o.matrix_world=src.matrix_world.copy()
for material in old.materials:me.materials.append(material)
for p,fi in zip(me.polygons,face_meta):p.material_index=old.polygons[fi].material_index;p.use_smooth=old.polygons[fi].use_smooth
for n,uv in uv_new.items():
 l=me.uv_layers.new(name=n)
 for p,q in zip(me.polygons,uv):
  for li,v in zip(p.loop_indices,q):l.data[li].uv=v
for name in sorted(set().union(*(w.keys()for w in neww))):
 vg=o.vertex_groups.new(name=name)
 for i,w in enumerate(neww):
  if w.get(name,0)>1e-9:vg.add([i],w[name],'REPLACE')
for k in old.shape_keys.key_blocks:
 kk=o.shape_key_add(name=k.name,from_mix=False)
 for i,v in enumerate(k.data):kk.data[i].co=v.co
 for i,(a,b,f)in interp.items():kk.data[i].co=k.data[a].co.lerp(k.data[b].co,f)
 kk.slider_min=k.slider_min;kk.slider_max=k.slider_max;kk.value=0
for k in old.shape_keys.key_blocks:
 if k.name!='Basis':o.data.shape_keys.key_blocks[k.name].relative_key=o.data.shape_keys.key_blocks[k.relative_key.name]
mod=o.modifiers.new('Fate original skin contract','ARMATURE');mod.object=rig;mod.use_deform_preserve_volume=False
# Verify topology connected and manifold, source exact unchanged old semantic
# corners and UVs, split face UV interpolants; normals derive from real mesh.
edge_count=Counter();adj=defaultdict(set)
for f in faces:
 for i,a in enumerate(f):
  b=f[(i+1)%len(f)];edge_count[tuple(sorted((a,b)))]+=1;adj[a].add(b);adj[b].add(a)
assert all(v==2 for v in edge_count.values())
seen={0};stack=[0]
while stack:
 a=stack.pop()
 for b in adj[a]-seen:seen.add(b);stack.append(b)
assert len(seen)==len(verts)
assert all((me.vertices[i].co-orig_verts[i]).length==0 for i in range(len(orig_verts)))and m.rest_signature(rig)==restsig
assert all(tuple(src.data.vertices[i].co)==tuple(orig_verts[i])for i in range(len(orig_verts)))
for n,x in old_shapes.items():
 k=me.shape_keys.key_blocks[n];assert all(k.data[i].co==a for i,a in enumerate(x))
for n,oldvalues in old_uv.items():
 l=me.uv_layers[n]
 for p,q in zip(me.polygons,uv_new[n]):
  assert all((l.data[i].uv-Vector(v)).length<1e-6 for i,v in zip(p.loop_indices,q))
assert all(all(neww[i].get(n,0)==x for n,x in w.items()if n not in defnames)for i,w in enumerate(oldw))
# Existing legacy source unchanged; independent candidate rig same matrices.
recipe_doc=json.loads(recipe.read_text());d,t,c=m.baseline(base.read_bytes());assert recipe_doc['source_baseline_sha256']==sha(base)and recipe_doc['native_key_count']==len(c)
r={b.name:(b.parent.matrix_local.inverted()@b.matrix_local).to_quaternion().normalized() if b.parent else m.QID for b in rig.data.bones}
# Read actual original offline study action 24Hz key values. Use source action
# to reproduce exactly rather than reconstruct approximate native inverse bind.
rig.animation_data.action=old_action;offline=[]
for j in range(17):
 sc.frame_set(j+1);bpy.context.view_layer.update();offline.append({b.name:b.rotation_quaternion.copy()for b in rig.pose.bones})
rig.animation_data.action=None
# Audit 33 key and in-between sample exposures. Half-key slerp matches normalized
# midpoint orientation; legs/root identical between old and alternative pose.
def pose(tag,j):
 i=j//2;alpha=(j%2)*.5
 for b in rig.pose.bones:
  n=b.name;b.rotation_mode='QUATERNION';b.location=(0,0,0);b.scale=(1,1,1)
  if tag=='neutral':q=m.QID
  elif tag=='baseline':
   a=m.original_basis(n,i,t,r);q=a if not alpha else a.slerp(m.original_basis(n,i+1,t,r),alpha)
  else:
   a=offline[i][n];q=a if not alpha else a.slerp(offline[i+1][n],alpha)
  b.rotation_quaternion=q
 bpy.context.view_layer.update()
# Strict source body self-intersections and linear-skinned geometric orientation.
# Neutral vertex normals and UV, shape endpoints preserved; actual candidate
# LBS matrix skin proof, not dual-quaternion preview or shading normals.
def mkgeo(obj):
 z=obj.data;z.calc_loop_triangles();tri=[tuple(q.vertices)for q in z.loop_triangles];v=[q.co.copy()for q in z.vertices];gm={g.index:g.name for g in obj.vertex_groups};w=[{gm[g.group]:float(g.weight)for g in a.groups if gm[g.group]in defnames}for a in z.vertices];normal=[];area=[];region=[]
 for q in tri:
  a,b,c0=q;u=(v[b]-v[a]).cross(v[c0]-v[a]);area.append(u.length*.5);normal.append(u.normalized());ag=Counter()
  for i in q:ag.update(w[i])
  region.append(ag.most_common(1)[0][0])
 return tri,v,w,normal,area,region,[x.polygon_index for x in z.loop_triangles]
G={src.name:mkgeo(src),o.name:mkgeo(o)}
PROTECTED_JOINTS=sorted(set(m.PROTECTED)|{b.name for b in rig.data.bones if b.parent is None or b.name=='Fate_Pelvis'})
protected_pose_values={}
def protected_snapshot():return {n:[[float(rig.pose.bones[n].matrix[i][j])for j in range(4)]for i in range(4)]for n in PROTECTED_JOINTS}

def measure(obj,tag,j):
 pose(tag,j);protected=protected_snapshot();protected_pose_values[obj.name,tag,j]=protected;protected_sha=hashlib.sha256(json.dumps(protected,sort_keys=True,separators=(',',':')).encode()).hexdigest();tri,v,w,norm,area,reg,poly=G[obj.name];dg=bpy.context.evaluated_depsgraph_get();ev=obj.evaluated_get(dg);em=ev.to_mesh();p=[a.co.copy()for a in em.vertices];ev.to_mesh_clear();assert len(p)==len(v)
 tree=BVHTree.FromPolygons(p,tri,all_triangles=True,epsilon=0);pairs=sorted((a,b)for a,b in tree.overlap(tree)if a<b and not set(tri[a])&set(tri[b]));minrat=float('inf');deg=0;badarea=0;armdots=[];alldots=[];bad_nonarm=[];mat={b.name:(b.matrix@b.bone.matrix_local.inverted()).to_3x3()for b in rig.pose.bones}
 for fi,q in enumerate(tri):
  a,b,c0=q;cross=(p[b]-p[a]).cross(p[c0]-p[a]);A=cross.length*.5;deg+=A<1e-10
  if area[fi]>1e-10:ratio=A/area[fi];minrat=min(minrat,ratio);badarea+=ratio<.1
  exp=Vector();
  for i in q:
   for n,ww in w[i].items():exp+=(mat[n]@norm[fi])*ww
  if cross.length>1e-9 and exp.length>1e-9:
   dot=cross.normalized().dot(exp.normalized());alldots.append(dot)
   if any(k in reg[fi]for k in ('Arm','Hand','Thumb','Index','Middle','Ring','Little')):armdots.append(dot)
   elif dot<=0:bad_nonarm.append({'source_face':poly[fi] if obj==src else face_meta[poly[fi]],'original_vertex_ids':sorted(q),'dominant_group':reg[fi],'dot':dot})
 # Actual body vs garment arm-hand intersection; separate B05 skinned garment
 # source diagnostic only, no cloth acceptance.
 armtri=[q for q,n in zip(tri,reg)if any(k in n for k in ('Arm','Hand','Thumb','Index','Middle','Ring','Little'))];at=BVHTree.FromPolygons(p,armtri,all_triangles=True,epsilon=0);garment={};full_garment={}
 for g in sc.objects:
  if g.type=='MESH'and ('Tailored_Vest'in g.name or 'Pleated_Skirt'in g.name):
   eg=g.evaluated_get(dg);gm=eg.to_mesh();gm.calc_loop_triangles();gp=[obj.matrix_world.inverted()@g.matrix_world@v.co for v in gm.vertices];gt=[tuple(x.vertices)for x in gm.loop_triangles];eg.to_mesh_clear();garment_tree=BVHTree.FromPolygons(gp,gt,all_triangles=True,epsilon=0);garment[g.name]=len(set(at.overlap(garment_tree)));lineage={(poly[i] if obj==src else face_meta[poly[i]],j)for i,j in tree.overlap(garment_tree)};full_garment[g.name]=[list(x)for x in sorted(lineage)]
 return {'sample_48hz_index':j,'protected_root_pelvis_leg_pose_matrix_sha256':protected_sha,'body_self_pairs':len(pairs),'self_pair_groups':dict(Counter('/'.join(sorted((reg[a],reg[b])))for a,b in pairs)),'first_pairs':[list(a)for a in pairs[:12]],'degenerate_triangles':int(deg),'min_area_ratio':minrat,'area_ratio_below_.1':int(badarea),'arm_normal_min':min(armdots),'arm_nonpositive':sum(a<=0 for a in armdots),'all_normal_min':min(alldots),'all_nonpositive':sum(a<=0 for a in alldots),'nonarm_negative_source_faces':bad_nonarm,'arm_garment_intersections':garment,'full_garment_contact_source_face_lineage':full_garment}
reports={}
for label,obj in [('old',src),('candidate',o)]:
 rows={};rows['neutral']=[measure(obj,'neutral',0)]
 for tag in ('baseline','offline'):rows[tag]=[measure(obj,tag,j)for j in range(33)]
 reports[label]=rows
# All 3 source morph endpoints AND neutral should remain valid and semantic
# controls only transferred (no art claim). Verify endpoint topology/skin at rest.
endpoint={}
for obj in (src,o):
 endpoint[obj.name]={}
 for k in obj.data.shape_keys.key_blocks:
  if k.name=='Basis':continue
  for q in obj.data.shape_keys.key_blocks:
   if q.name!='Basis':q.value=1. if q==k else 0.
  endpoint[obj.name][k.name]=measure(obj,'neutral',0)
 for q in obj.data.shape_keys.key_blocks:
  if q.name!='Basis':q.value=0
# Acceptance strict; save rejected independent edit asset without promoting.
C=reports['candidate'];strict=all(x['body_self_pairs']==0 and x['all_nonpositive']==0 and x['degenerate_triangles']==0 and x['area_ratio_below_.1']==0 and max(x['arm_garment_intersections'].values(),default=0)==0 for tag in ('neutral','baseline','offline')for x in C[tag])and all(x['body_self_pairs']==0 and x['all_nonpositive']==0 and x['degenerate_triangles']==0 and x['area_ratio_below_.1']==0 for x in endpoint[o.name].values())
assert sha(bpy.data.filepath)==oldfile and m.rest_signature(rig)==restsig
# Structural explicit source/candidate stream digests, independent of Blender
# library metadata, and exact local weight rows for all affected/new vertices.
def canon(data):return hashlib.sha256(json.dumps(data,sort_keys=True,separators=(',',':'),allow_nan=False).encode()).hexdigest()
def content(obj):
 z=obj.data;gm={g.index:g.name for g in obj.vertex_groups};p=[list(v.co)for v in z.vertices];f=[list(f.vertices)for f in z.polygons];u={l.name:[[list(l.data[i].uv)for i in p.loop_indices]for p in z.polygons]for l in z.uv_layers};k={q.name:[list(v.co)for v in q.data]for q in z.shape_keys.key_blocks};w=[{gm[g.group]:float(g.weight)for g in v.groups if g.weight>0}for v in z.vertices]
 return {'positions_sha256':canon(p),'faces_sha256':canon(f),'uv_corner_sha256':canon(u),'shape_key_positions_sha256':canon(k),'all_weight_rows_sha256':canon(w),'rig_rest_signature':restsig},w
oldstream,ow=content(src);newstream,nw=content(o);weight_delta={str(i):w for i,w in enumerate(nw) if i>=len(ow)or w!=ow[i]}
# Compare original lineage mapped full B05 garment overlap sets conservatively.
# These are existing skinned garment surfaces (not posed Jolt cloth). Any new
# source-face/garment-triangle pair is a blocker to native rebind; no threshold
# hidden. Compare neutral/legacy/offline exact poses and morph endpoints.
for tag in ('neutral','baseline','offline'):
 for before,after in zip(reports['old'][tag],reports['candidate'][tag]):
  after['new_garment_lineage_pairs']={g:[list(x)for x in sorted(set(map(tuple,after['full_garment_contact_source_face_lineage'][g]))-set(map(tuple,before['full_garment_contact_source_face_lineage'][g])))]for g in after['full_garment_contact_source_face_lineage']}
for n,row in endpoint[o.name].items():
 row['new_garment_lineage_pairs']={g:[list(x)for x in sorted(set(map(tuple,row['full_garment_contact_source_face_lineage'][g]))-set(map(tuple,endpoint[src.name][n]['full_garment_contact_source_face_lineage'][g])))]for g in row['full_garment_contact_source_face_lineage']}
new_garment_count=sum(len(q)for tag in ('neutral','baseline','offline')for after in reports['candidate'][tag]for q in after['new_garment_lineage_pairs'].values())+sum(len(q)for after in endpoint[o.name].values()for q in after['new_garment_lineage_pairs'].values())
assert oldstream==upstream['candidate_stream_digests'],'Input v02 source semantic stream drift'
assert all(ow[i]==nw[i]for i in range(len(ow))if i not in new_columns),'Unexpected change to existing outside localized pelvis column weights'
assert all(ow[i]==nw[i]for i in shared),'Shared crotch seam weights changed'
assert all(ow[i]==nw[i]for i in range(2484,2708)),'Body-v02 arm support weights changed'
protected_exact=all(protected_pose_values[src.name,tag,j]==protected_pose_values[o.name,tag,j]for tag in ('baseline','offline')for j in range(33))
assert protected_exact,'Existing root/pelvis/foot pose changed between old/new topology'
# Offline authored source preserves original exact native lower tracks; current
# proof reconstructs original baseline rest from Blender bone matrices, so
# record floating conversion tolerance rather than overclaim byte equality
# between separately decoded legacy and offline quaternion paths.
protected_legacy_offline_max=max(abs(protected_pose_values[o.name,'baseline',j][n][a][b]-protected_pose_values[o.name,'offline',j][n][a][b])for j in range(33)for n in PROTECTED_JOINTS for a in range(4)for b in range(4))
assert protected_legacy_offline_max<1e-5,'Offline lower pose mismatched legacy protected motion'
whole_body_pose_gate=strict
strict=whole_body_pose_gate and new_garment_count==0
receipt={'scope':'actual Blender independent Body-v03 pelvis supports on exact Body-v02 source, neutral+33 legacy+33 offline, full-body orientation; no native or physics acceptance','old_source_blend_sha256':oldfile,'original_baseline_sha256':sha(base),'offline_recipe_sha256':sha(recipe),'rig_rest_signature':restsig,'old_vertices':len(orig_verts),'new_vertices':len(verts),'old_triangles':len(G[src.name][0]),'new_triangles':len(G[o.name][0]),'new_support_bands':support_info,'old_original_vertex_coordinates_exact':True,'source_uv_semantics_interpolated_face_corner_exact':True,'source_shape_keys_exact_on_old_vertices_and_interpolated_on_new':True,'source_semantic_existing_weights_exact':True,'deform_weights_normalized_max4':True,'pelvis_thigh_weight_affected_rows':pelvis_changes,'shared_crotch_vertex_ids_preserved':sorted(shared),'connected_manifold':True,'protected_root_pelvis_foot_pose_joint_names':PROTECTED_JOINTS,'old_new_protected_pose_matrices_exact_all66':protected_exact,'legacy_vs_offline_protected_pose_matrix_max_numeric_delta':protected_legacy_offline_max,'all_existing_weights_outside_hip_columns_exact':True,'all_v02_arm_support_weights_exact':True,'reports':reports,'shape_endpoint_neutral':endpoint,'strict_zero_skin_and_garment_contact_pass':strict,'strict_scope':'full-body self contact/all orientation/area plus source-face lineage no-new garment pairs, separate physical native gate','whole_body_skin_pose_gate_pass':whole_body_pose_gate,'new_garment_source_face_lineage_pair_count':new_garment_count,'global_all_body_orientation_pass':all(x['all_nonpositive']==0 for tag in ('neutral','baseline','offline')for x in reports['candidate'][tag]),'old_source_stream_digests':oldstream,'candidate_stream_digests':newstream,'native_admitted':False,'visual_accepted':False}
(out/'body-v03-pelvis-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
# Compose direct B05 mapping. V02 arm-added vertices and V03 pelvic-added
# vertices are independent source strips; recursively resolve two-source
# barycentric lineage even if a future band references an upstream new vertex.
B05_N=upstream['old_vertices_exact'];upinterp={int(i):row for i,row in upstream['new_vertex_interpolation'].items()};combined={**upinterp,**interp}
def original_mix(i):
 if i<B05_N:return {i:1.}
 a,b,f=combined[i];q=defaultdict(float)
 for j,w in original_mix(a).items():q[j]+=(1-f)*w
 for j,w in original_mix(b).items():q[j]+=f*w
 return dict(q)
b05mix={str(i):[[j,q]for j,q in sorted(original_mix(i).items())]for i in range(B05_N,len(verts))};assert len(b05mix)==480 and all(abs(sum(x[1]for x in a)-1)<1e-8 for a in b05mix.values())
composed_weight_delta=dict(upstream['generated_candidate_weight_rows_for_changed_old_and_new_vertices']);composed_weight_delta.update(weight_delta)
mapdoc={'kind':'independent_body_version_source_barycentric_map_not_runtime_identity','old_source_stream_digests':oldstream,'candidate_stream_digests':newstream,'old_asset_binary_sha256':oldfile,'rig_rest_signature':restsig,'old_vertices_exact':len(orig_verts),'v02_arm_support_weights_exact':True,'all_other_existing_weights_exact':True,'new_vertex_interpolation':{str(i):list(x)for i,x in interp.items()},'support_bands':support_info,'new_face_source_indices':face_meta,'uv_transfer':'old face loop corners and explicit fraction interpolation; no seam averaging','shape_key_transfer':'exact old source positions and explicit fraction new positions','generated_candidate_weight_rows_for_changed_old_and_new_vertices':weight_delta,'new_face_original_b05_lineage':[upstream['new_face_source_indices'][i]for i in face_meta],'original_b05_source_stream_digests':upstream['old_source_stream_digests'],'original_b05_old_vertex_count':B05_N,'composed_added_vertex_original_b05_barycentric_sources':b05mix,'composed_generated_weight_rows_relative_original_b05':composed_weight_delta,'upstream_v02_map_sha256':sha(upstream_map),'shared_crotch_vertex_ids_preserved':sorted(shared),'native_admitted':False}
(out/'body-v03-explicit-topology-map.json').write_text(json.dumps(mapdoc,indent=2)+'\n')
# Preserve both candidate and old inside private study, never overwrite source.
sc.name='UNAPPROVED Body v03 pelvis support-loop study';sc['fate_offline_body_v03']=True;src.hide_render=True;src.hide_viewport=True;o.hide_render=False;o.hide_viewport=False;rig.animation_data.action=old_action;sc.frame_set(1);bpy.data.libraries.write(str(out/'body-v03-private-study.blend'),{sc},compress=True,fake_user=True)
print('DONE strict pass?',strict,'new verts',len(verts),'triangles',len(G[o.name][0]),'support',len(support_info))
