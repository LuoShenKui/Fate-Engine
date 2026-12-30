"""Independent Body-v02 support-loop proposal; NOT native asset admission.
Actual B05 source mesh topology strip inference, explicit UV and morph
interpolation, normalized two-bone joints, strict real skin/contact gate.
No signed asset, renderer or guard mutation. No renders by default.
"""
import bpy,sys,json,math,hashlib,importlib
from pathlib import Path
from collections import Counter,defaultdict
from mathutils import Vector,Quaternion
from mathutils.bvhtree import BVHTree
args=sys.argv[sys.argv.index('--')+1:];base,recipe,out=map(Path,args);out.mkdir(parents=True,exist_ok=False)
sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();oldfile=sha(bpy.data.filepath)
m=importlib.import_module('bl_ext.fate_local.fate_authoring').motion
sc=next(s for s in bpy.data.scenes if s.get('fate_offline_motion_study'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];src=next(o for o in sc.objects if o.name.startswith('Fate_BaseBody_v01_KeyposeDraft'));old=src.data;restsig=m.rest_signature(rig);old_action=rig.animation_data.action
orig_verts=[v.co.copy()for v in old.vertices];old_faces=[tuple(p.vertices)for p in old.polygons];groups={g.index:g.name for g in src.vertex_groups};defnames=set(rig.data.bones.keys());oldw=[{groups[x.group]:float(x.weight)for x in v.groups if x.weight>0}for v in old.vertices]
assert len(orig_verts)==2484 and len(old_faces)==2584;assert all(abs(sum(v for n,v in w.items()if n in defnames)-1)<1e-5 for w in oldw)
old_uv={l.name:[[tuple(l.data[i].uv)for i in p.loop_indices]for p in old.polygons]for l in old.uv_layers};old_shapes={k.name:[v.co.copy()for v in k.data]for k in old.shape_keys.key_blocks};assert list(old_shapes)==['Basis','FATE_ID_BodyWaist','FATE_ID_BodyShoulder','FATE_ID_BodyLegBuild'];assert len(old_uv)==1
# Infer 16-segment contiguous arm strip from original semantic shoulder and
# wrist rings and actual manifold quad adjacency, no hard-coded vertex IDs.
edge_faces=defaultdict(list)
for fi,f in enumerate(old_faces):
 for j,a in enumerate(f):edge_faces[tuple(sorted((a,f[(j+1)%len(f)])))].append(fi)
assert all(len(v)==2 for v in edge_faces.values())

def members(name):return {i for i,w in enumerate(oldw)if name in w}
def ordered_ring(ids):
 adj={i:{b if a==i else a for a,b in edge_faces if i in (a,b)and a in ids and b in ids}for i in ids};assert all(len(a)==2 for a in adj.values()),adj
 start=min(ids);ring=[start,min(adj[start])]
 while len(ring)<len(ids):ring.append(next(x for x in adj[ring[-1]]if x!=ring[-2]))
 assert len(set(ring))==len(ids)and start in adj[ring[-1]];return ring

def strip(side):
 ua='Fate_UpperArm.'+side;fa='Fate_ForeArm.'+side;hand='Fate_Hand.'+side;should=members('SEM_ShoulderRing.'+side);el=members('SEM_ElbowRing.'+side);wr=members('SEM_WristRing.'+side);assert len(should)==len(el)==len(wr)==16
 ring=ordered_ring(should);rings=[ring];strips=[];used=set();last=set()
 while set(ring)!=wr:
  mapping={};faces=[]
  for j,a in enumerate(ring):
   b=ring[(j+1)%16];fi=[]
   for fidx in edge_faces[tuple(sorted((a,b)))]:
    f=old_faces[fidx];other=set(f)-set(ring)
    if len(f)!=4 or len(other)!=2 or other&last or fidx in used:continue
    # Initial outward strip is identified by exclusively arm/Chest influences,
    # and next ring vertices all have upper arm influence (torso outside lacks it).
    if not last and not all(oldw[v].get(ua,0)>.6 for v in other):continue
    if not all(any(oldw[v].get(n,0)>0 for n in (ua,fa,hand))for v in other):continue
    fi.append(fidx)
   assert len(fi)==1,(side,j,ring,fi)
   fidx=fi[0];f=old_faces[fidx];ia=f.index(a);ib=f.index(b);assert (ia-ib)%4 in (1,3)
   if (ia+1)%4==ib:aa=f[(ia-1)%4];bb=f[(ib+1)%4]
   else:aa=f[(ia+1)%4];bb=f[(ib-1)%4]
   assert aa not in ring and bb not in ring
   for oldv,newv in ((a,aa),(b,bb)):
    assert oldv not in mapping or mapping[oldv]==newv;mapping[oldv]=newv
   faces.append(fidx)
  assert len(set(faces))==16 and len(set(mapping.values()))==16
  nxt=[mapping[x]for x in ring];strips.append((ring,nxt,faces));rings.append(nxt);used.update(faces);last=set(ring);ring=nxt
  assert len(rings)<20
 assert len(rings)==12 and set(rings[6])==el,(side,[len(x)for x in rings]);return rings,strips
arm={s:strip(s)for s in ('L','R')}
# Explicit local retopology: insert shoulder support bands before/after original
# first upper ring and elbow support bands around original center. Every new
# vertex has an explicit two-source barycentric interpolation, UV per-corner
# interpolation retains island seams; shape keys transferred by same mapping.
# New identity retains source old vertices as landmarks, but no mapping is
# inferred from numeric vertex equality by any runtime system.
verts=orig_verts.copy();neww=[dict(x)for x in oldw];interp={};support_groups={};replace={};mapped_face=[];support_info=[]
# Add shoulder span 0→1 and 1→2; elbow bands 3→4,4→5,5→6,6→7,7→8.
# Resulting span shoulder to elbow has additional longitudinal density;
# original inner and outer loop positions kept neutral exact, no shape sculpt.
selected={0:'ShoulderSupportA',1:'ShoulderSupportB',3:'ElbowSupportA',4:'ElbowSupportB',5:'ElbowSupportC',6:'ElbowSupportD',7:'ElbowSupportE'}
for side,(rings,strips)in arm.items():
 for si,label in selected.items():
  ring,next_ring,faces=strips[si];mid={};g='SEM_'+label+'.'+side
  for a,b in zip(ring,next_ring):
   idx=len(verts);verts.append(orig_verts[a].lerp(orig_verts[b],.5));interp[idx]=(a,b,.5);mid[a]=mid[b]=idx
   w={n:.5*(oldw[a].get(n,0)+oldw[b].get(n,0))for n in (set(oldw[a])|set(oldw[b]))if n in defnames};w.update({n:.5*(oldw[a][n]+oldw[b][n])for n in set(oldw[a])&set(oldw[b])if n not in defnames});w[g]=1.;neww.append(w);support_groups[idx]=g
  for fi in faces:
   f=list(old_faces[fi]);before=set(ring);after=set(next_ring);assert set(f)&before and set(f)&after
   # find source oriented longitudinal quad cycle [a,b,c,d] with a,b old ring
   k=next(i for i in range(4)if f[i]in before and f[(i+1)%4]in before)
   a,b,c,d0=(f[(k+j)%4]for j in range(4));assert mid[a]==mid[d0]and mid[b]==mid[c]
   ma,mb=mid[a],mid[b];replace[fi]=[((a,b,mb,ma),(k,(k+1)%4,((k+1)%4,(k+2)%4),((k+3)%4,k))),((ma,mb,c,d0),(((k+3)%4,k),((k+1)%4,(k+2)%4),(k+2)%4,(k+3)%4))]
  support_info.append({'side':side,'band_index':si,'semantic_support_group':g,'vertex_count':16})
faces=[];face_meta=[];uv_new={n:[]for n in old_uv}
for fi,f in enumerate(old_faces):
 if fi in replace:
  for q,idxs in replace[fi]:
   faces.append(q);face_meta.append(fi)
   for n,uv in old_uv.items():
    a=uv[fi];uv_new[n].append([tuple((a[t[0]][j]+a[t[1]][j])*.5 for j in range(2))if isinstance(t,tuple)else a[t]for t in idxs])
 else:
  faces.append(f);face_meta.append(fi)
  for n,uv in old_uv.items():uv_new[n].append(uv[fi])
# Weights from anatomical support, not a global reprojection. Elbow proven
# .095m half-width smoothstep; shoulder broader 0.155m ramp, e.g. socket
# rim low UpperArm influence and gradual proximal upper-arm transfer.
W=.095;shoulder_changes=0;elbow_changes=0
smooth=lambda f:max(0.,min(1.,f))**2*(3-2*max(0.,min(1.,f)))
for side in ('L','R'):
 ua='Fate_UpperArm.'+side;fa='Fate_ForeArm.'+side;ch='Fate_Chest';sh=rig.data.bones[ua].head_local;el=rig.data.bones[fa].head_local;axis=(rig.data.bones[fa].tail_local-sh).normalized();sh_axis=(el-sh).normalized()
 for i,v in enumerate(verts):
  w=neww[i];deform={n:x for n,x in w.items()if n in defnames and x>1e-9};new=None
  dist=(v-el).dot(axis);sd=(v-sh).dot(sh_axis)
  if set(deform)<={ua,fa} and deform and abs(dist)<W:
   f=smooth((dist+W)/(2*W));new={ua:1-f,fa:f};elbow_changes+=1
  elif set(deform)<={ch,ua} and ua in deform and -.03<sd<.13:
   f=smooth((sd+.025)/.155);new={ch:1-f,ua:f};shoulder_changes+=1
  if new is not None:
   w={n:x for n,x in w.items()if n not in defnames};w.update({n:x for n,x in new.items()if x>1e-9});neww[i]=w
assert all(abs(sum(x for n,x in w.items()if n in defnames)-1)<1e-5 and len([n for n in w if n in defnames and w[n]>1e-9])<=4 for w in neww)
# Rebuild independent object, no source mesh/action data changes. UVs and shape
# keys transferred explicitly; previous material role not rewritten here.
me=bpy.data.meshes.new('Fate_OriginalBody_Authoring_v02_supportloops_UNAPPROVED');me.from_pydata(verts,[],faces);me.update();me.calc_loop_triangles();o=bpy.data.objects.new('Fate_OriginalBody_Authoring_v02_UNAPPROVED',me);sc.collection.objects.link(o);o.matrix_world=src.matrix_world.copy()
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

def measure(obj,tag,j):
 pose(tag,j);tri,v,w,norm,area,reg,poly=G[obj.name];dg=bpy.context.evaluated_depsgraph_get();ev=obj.evaluated_get(dg);em=ev.to_mesh();p=[a.co.copy()for a in em.vertices];ev.to_mesh_clear();assert len(p)==len(v)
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
 armtri=[q for q,n in zip(tri,reg)if any(k in n for k in ('Arm','Hand','Thumb','Index','Middle','Ring','Little'))];at=BVHTree.FromPolygons(p,armtri,all_triangles=True,epsilon=0);garment={}
 for g in sc.objects:
  if g.type=='MESH'and ('Tailored_Vest'in g.name or 'Pleated_Skirt'in g.name):
   eg=g.evaluated_get(dg);gm=eg.to_mesh();gm.calc_loop_triangles();gp=[obj.matrix_world.inverted()@g.matrix_world@v.co for v in gm.vertices];gt=[tuple(x.vertices)for x in gm.loop_triangles];eg.to_mesh_clear();garment[g.name]=len(set(at.overlap(BVHTree.FromPolygons(gp,gt,all_triangles=True,epsilon=0))))
 return {'sample_48hz_index':j,'body_self_pairs':len(pairs),'self_pair_groups':dict(Counter('/'.join(sorted((reg[a],reg[b])))for a,b in pairs)),'first_pairs':[list(a)for a in pairs[:12]],'degenerate_triangles':int(deg),'min_area_ratio':minrat,'area_ratio_below_.1':int(badarea),'arm_normal_min':min(armdots),'arm_nonpositive':sum(a<=0 for a in armdots),'all_normal_min':min(alldots),'all_nonpositive':sum(a<=0 for a in alldots),'nonarm_negative_source_faces':bad_nonarm,'arm_garment_intersections':garment}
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
C=reports['candidate'];strict=all(x['body_self_pairs']==0 and x['arm_nonpositive']==0 and x['degenerate_triangles']==0 and x['area_ratio_below_.1']==0 and max(x['arm_garment_intersections'].values(),default=0)==0 for tag in ('neutral','baseline','offline')for x in C[tag])and all(x['body_self_pairs']==0 and x['arm_nonpositive']==0 and x['degenerate_triangles']==0 for x in endpoint[o.name].values())
assert sha(bpy.data.filepath)==oldfile and m.rest_signature(rig)==restsig
# Structural explicit source/candidate stream digests, independent of Blender
# library metadata, and exact local weight rows for all affected/new vertices.
def canon(data):return hashlib.sha256(json.dumps(data,sort_keys=True,separators=(',',':'),allow_nan=False).encode()).hexdigest()
def content(obj):
 z=obj.data;gm={g.index:g.name for g in obj.vertex_groups};p=[list(v.co)for v in z.vertices];f=[list(f.vertices)for f in z.polygons];u={l.name:[[list(l.data[i].uv)for i in p.loop_indices]for p in z.polygons]for l in z.uv_layers};k={q.name:[list(v.co)for v in q.data]for q in z.shape_keys.key_blocks};w=[{gm[g.group]:float(g.weight)for g in v.groups if g.weight>0}for v in z.vertices]
 return {'positions_sha256':canon(p),'faces_sha256':canon(f),'uv_corner_sha256':canon(u),'shape_key_positions_sha256':canon(k),'all_weight_rows_sha256':canon(w),'rig_rest_signature':restsig},w
oldstream,ow=content(src);newstream,nw=content(o);weight_delta={str(i):w for i,w in enumerate(nw) if i>=len(ow)or w!=ow[i]}
# Explicit legacy nonarm defects must be reported; do not silently claim whole
# body's signed orientation pass. Match original triangle IDs and values.
def negset(row):return sorted((x['source_face'],tuple(x['original_vertex_ids']),x['dominant_group'],x['dot'])for x in row['nonarm_negative_source_faces'])
legacy_nonarm_exact=all(negset(a)==negset(b)==negset(c0)for a,b,c0 in zip(reports['old']['baseline'],reports['candidate']['baseline'],reports['candidate']['offline']))
assert legacy_nonarm_exact,'Candidate changed legacy nonarm orientation defects'
receipt={'scope':'actual Blender original B05 independent topology support loops/weights, neutral+33 existing legacy+33 offline anatomical study samples, no B25 native or physical acceptance','old_source_blend_sha256':oldfile,'original_baseline_sha256':sha(base),'offline_recipe_sha256':sha(recipe),'rig_rest_signature':restsig,'old_vertices':len(orig_verts),'new_vertices':len(verts),'old_triangles':len(G[src.name][0]),'new_triangles':len(G[o.name][0]),'new_support_bands':support_info,'old_original_vertex_coordinates_exact':True,'source_uv_semantics_interpolated_face_corner_exact':True,'source_shape_keys_exact_on_old_vertices_and_interpolated_on_new':True,'source_semantic_existing_weights_exact':True,'deform_weights_normalized_max4':True,'shoulder_weight_affected_rows':shoulder_changes,'elbow_weight_affected_rows':elbow_changes,'connected_manifold':True,'reports':reports,'shape_endpoint_neutral':endpoint,'strict_zero_skin_and_garment_contact_pass':strict,'strict_scope':'body self contact, arm orientation, degenerate/low area and arm garment contact only; legacy nonarm orientation defect remains','legacy_nonarm_negative_source_face_ids_and_values_exact_all33':legacy_nonarm_exact,'global_all_body_orientation_pass':False,'old_source_stream_digests':oldstream,'candidate_stream_digests':newstream,'native_admitted':False,'visual_accepted':False}
(out/'body-v02-supportloop-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
mapdoc={'kind':'independent_body_version_source_barycentric_map_not_runtime_identity','old_source_stream_digests':oldstream,'candidate_stream_digests':newstream,'old_asset_binary_sha256':oldfile,'rig_rest_signature':restsig,'old_vertices_exact':len(orig_verts),'new_vertex_interpolation':{str(i):list(x)for i,x in interp.items()},'support_bands':support_info,'new_face_source_indices':face_meta,'uv_transfer':'old face loop corners and midpoint interpolation; no seam averaging','shape_key_transfer':'exact old source positions and midpoint new positions','generated_candidate_weight_rows_for_changed_old_and_new_vertices':weight_delta,'legacy_nonarm_negative_source_faces_exact':legacy_nonarm_exact,'native_admitted':False}
(out/'body-v02-explicit-topology-map.json').write_text(json.dumps(mapdoc,indent=2)+'\n')
# Preserve both candidate and old inside private study, never overwrite source.
sc.name='UNAPPROVED Body v02 support-loop study';sc['fate_offline_body_v02']=True;src.hide_render=True;src.hide_viewport=True;o.hide_render=False;o.hide_viewport=False;rig.animation_data.action=old_action;sc.frame_set(1);bpy.data.libraries.write(str(out/'body-v02-private-study.blend'),{sc},compress=True,fake_user=True)
print('DONE strict pass?',strict,'new verts',len(verts),'triangles',len(G[o.name][0]),'support',len(support_info))
