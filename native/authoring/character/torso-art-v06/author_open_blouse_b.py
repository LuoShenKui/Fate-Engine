"""Original V04b separate editable shoulder/continuous open-neck blouse study.
Uses source body surface as draping scaffold, explicit barycentric source lineage.
No old native asset, garment cage, signing or accepted art replaced.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from collections import Counter,defaultdict
from mathutils import Vector,Quaternion
from mathutils.bvhtree import BVHTree
args=sys.argv[sys.argv.index('--')+1:];runrecipe,griprecipe,upstream_map,out=map(Path,args);out.mkdir(parents=True,exist_ok=False)
sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source_sha=sha(bpy.data.filepath);canon=lambda x:hashlib.sha256(json.dumps(x,sort_keys=True,separators=(',',':'),allow_nan=False).encode()).hexdigest()
sc=next(s for s in bpy.data.scenes if s.get('fate_offline_body_v04b'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];src=sc.objects['Fate_OriginalBody_Authoring_v04b_UNAPPROVED'];old=src.data;up=json.loads(upstream_map.read_text());action=rig.animation_data.action;rig.animation_data.action=None
for b in rig.pose.bones:b.rotation_mode='QUATERNION';b.rotation_quaternion=Quaternion();b.scale=(1,1,1);b.location=(0,0,0)
bpy.context.view_layer.update();names=set(rig.data.bones.keys());gn={g.index:g.name for g in src.vertex_groups};ws=[{gn[x.group]:float(x.weight)for x in v.groups if x.weight>0}for v in old.vertices];rest=[v.co.copy()for v in old.vertices];assert len(rest)==3000 and len(old.polygons)==3100
restsig=hashlib.sha256(json.dumps([[b.name,b.parent.name if b.parent else None,[[float(b.matrix_local[i][j])for j in range(4)]for i in range(4)]]for b in sorted(rig.data.bones,key=lambda a:a.name)],separators=(',',':')).encode()).hexdigest()
def stream(ob):
 z=ob.data;gm={g.index:g.name for g in ob.vertex_groups}
 return {'positions_sha256':canon([list(v.co)for v in z.vertices]),'faces_sha256':canon([list(q.vertices)for q in z.polygons]),'uv_corner_sha256':canon({l.name:[[list(l.data[i].uv)for i in q.loop_indices]for q in z.polygons]for l in z.uv_layers}),'shape_key_positions_sha256':canon({q.name:[list(v.co)for v in q.data]for q in z.shape_keys.key_blocks}),'all_weight_rows_sha256':canon([{gm[g.group]:float(g.weight)for g in v.groups if g.weight>0}for v in z.vertices]),'rig_rest_signature':restsig}
assert stream(src)==up['candidate_stream_digests'];oldstream=stream(src)
smooth=lambda x:(min(1,max(0,x))**2)*(3-2*min(1,max(0,x)))
gauss=lambda x,c,s:math.exp(-.5*((x-c)/s)**2)
# Sculpt only shoulder cap/clavicle transitions, not bone positions,
# protected support elbow/pelvis or root tracks. Lower the boxlike outer
# shelving toward upper arm, gently convex clavicle/chest.
cand=src.copy();cand.data=src.data.copy();cand.name='Fate_OriginalBody_ShoulderArt_v06_UNAPPROVED';cand.data.name=cand.name;sc.collection.objects.link(cand)
for k in cand.data.shape_keys.key_blocks:
 if k.name!='Basis':k.value=0
sk=cand.shape_key_add(name='ART_TORSO_ClavicleShoulder_v01',from_mix=False);sk.slider_min=0;sk.slider_max=1;sk.value=1
delta={}
for i,p in enumerate(rest):
 x,y,z=p
 if z<1.245 or z>1.406 or abs(x)<.018 or abs(x)>.25:continue
 a=abs(x);outer=smooth((a-.075)/.10);height=gauss(z,1.355,.036);root=1-smooth((a-.218)/.028)
 # Shoulder outer shelf: inward and descending toward deltoid; chest/neck
 # middle has a gentler low-amplitude collarbone plane rather than flat box.
 d=Vector((-math.copysign(.011*outer*height*root,x),-.0025*gauss(a,.072,.035)*gauss(z,1.366,.021)*smooth((-y+.005)/.05),-.017*outer*height*root))
 d*=smooth((z-1.245)/.045)*smooth((1.406-z)/.025)
 if d.length>1e-7:sk.data[i].co=p+d;delta[i]=list(d)
# Actual sculpt rest geometric vertex normals, no source shading-normal
# assumption. Compute polygon triangulation and geometric normal transport.
old.calc_loop_triangles();tr=[tuple(q.vertices)for q in old.loop_triangles];pol=[q.polygon_index for q in old.loop_triangles];xy=[v.co.copy()for v in sk.data];gnorm=[Vector()for _ in xy]
for a,b,c in tr:
 n=(xy[b]-xy[a]).cross(xy[c]-xy[a])
 for i in (a,b,c):gnorm[i]+=n
gnorm=[n.normalized()for n in gnorm];assert all(x.length>.9 for x in gnorm)
# Bounded upper-body source surface topology. Sleeve cuffs end at exact
# existing ShoulderSupportB rings; retain connected tissue inside shoulder.
allow=set(range(615));supports={i for i,w in enumerate(ws)if any(k.startswith(('SEM_ShoulderSupportA','SEM_ShoulderSupportB'))for k in w)}
allow|=supports
for q in tr:
 if supports.intersection(q):
  for i in q:
   if ws[i].get('Fate_Chest',0)>.25:allow.add(i)
assert len(supports)==64
# Neck opening: continuous V front to softly scooped back; hem above the
# unchanged skirt top. Scalar clipping across explicit source triangles.
HEM=1.024
def necklimit(p):
 x,y,z=p;front=smooth((.027-y)/.065);v=1.285+min(.111,1.38*abs(x))
 back=1.372+min(.035,.60*max(0.,abs(x)-.045))
 return (1-front)*back+front*v
def field(p):return min(p.z-HEM,necklimit(p)-p.z)
# Source surface inside/outside intersections share exact edge lineage;
# garment has its own named UV layer, source UV samples recorded.
def bary_key(d):return tuple((i,round(v,10))for i,v in sorted(d.items())if v>1e-9)
def mixdict(a,b,t):return {i:(1-t)*a.get(i,0)+t*b.get(i,0)for i in a.keys()|b.keys()}
source_v=[];source_keys={};faces=[];face_source=[];uv_corners=[];boundary_class=[]
layer=old.uv_layers.active;assert layer
for ti,q in enumerate(tr):
 if not set(q)<=allow:continue
 F={i:field(rest[i]) for i in q};poly=[]
 for a,b in zip(q,q[1:]+q[:1]):
  va,vb=F[a],F[b]
  if va>=0:poly.append({a:1.})
  if (va>0 and vb<0)or(va<0 and vb>0):poly.append({a:1-va/(va-vb),b:va/(va-vb)})
 if len(poly)<3:continue
 ids=[]
 for p in poly:
  k=bary_key(p)
  if k not in source_keys:source_keys[k]=len(source_v);source_v.append(dict(k))
  ids.append(source_keys[k])
 # Clip UV per source loop corner, not welded by source vertex seam.
 qpoly=old.polygons[pol[ti]];uv={old.loops[l].vertex_index:layer.data[l].uv.copy()for l in qpoly.loop_indices}
 for j in range(1,len(ids)-1):
  ft=(ids[0],ids[j],ids[j+1]);ps=(poly[0],poly[j],poly[j+1])
  if len(set(ft))<3:continue
  faces.append(ft);face_source.append({'source_triangle':ti,'source_polygon':pol[ti]});uv_corners.append([list(sum((uv[i]*w for i,w in row.items()),Vector((0,0))))for row in ps])
# Separate authored fitted garment surface. Draft shell uses source normal
# displacement and deliberate fabric volume/fold profile from neckline/cuff/
# waist; no detached collar mesh. UV still source-derived proof, not final art.
verts=[];offsets=[];weights=[];blendrows=[]
for row in source_v:
 p=sum((xy[i]*w for i,w in row.items()),Vector());b=sum((rest[i]*w for i,w in row.items()),Vector());n=sum((gnorm[i]*w for i,w in row.items()),Vector()).normalized()
 x,y,z=b
 arm=sum((sum(ws[i].get('Fate_UpperArm.'+s,0)for s in ('L','R'))*w for i,w in row.items()))
 # Blouse tucked into skirt, soft waist blousing and broad vertical cloth
 # folds, chest volume not rigid flat shell. Shoulder cloth tapered toward
 # collarbone. Sleeve hem rounds rather than a sharp ended arm.
 tor=.012+.012*gauss(z,1.112,.078)+.010*gauss(z,1.23,.10)
 tor*=.42+.58*smooth((z-HEM)/.055)
 a=math.atan2(x,-y)
 folds=.0038*(math.cos(5*a+.4)+.35*math.cos(9*a-.15))*gauss(z,1.115,.07)
 collar=.006*gauss(necklimit(b)-z,0,.019)*smooth((z-1.265)/.045)
 # Offset no more than 32mm on torso, sleeves thinner near armpit.
 off=(tor+folds+collar)*(1-arm)+(.007+.005*gauss(z,1.26,.028))*arm
 # Deliberately keep the concave armhole seam fitted instead of ballooning
 # each facing side into the other. A broad artist-owned clearance
 # envelope removes excess fabric only in actual source armpit region.
 underarm=smooth((abs(x)-.105)/.025)*smooth((.205-abs(x))/.027)*gauss(z,1.277,.047)*gauss(y,0,.052)
 hem_neck=smooth((z-1.355)/.025)*smooth((.135-abs(x))/.040)
 off=off*(1-.925*underarm)*(1-.72*hem_neck)
 off=max(.0016,min(.032,off))
 d=n*off
 verts.append(p+d);offsets.append(list(d)); ww=defaultdict(float)
 for i,w in row.items():
  for k,v in ws[i].items():
   if k in names:ww[k]+=v*w
 total=sum(ww.values());weights.append({k:v/total for k,v in sorted(ww.items())if v>1e-8});blendrows.append({str(i):w for i,w in sorted(row.items())})
# Explicit edge roles, connected open neckline/cuff/hem on a single shell.
edges=Counter(tuple(sorted((a,b)))for f in faces for a,b in zip(f,f[1:]+f[:1]));border={i for e,c in edges.items()if c==1 for i in e};assert max(edges.values())==2
role={i:('Hem'if sum(rest[j].z*w for j,w in source_v[i].items())<HEM+.001 else 'Cuff'if any(any(n.startswith('SEM_ShoulderSupportB')for n in ws[j])for j in source_v[i]) else 'OpenNeckline')for i in border}
# Separate garment topology/rig, exact original body identity preserved.
m=bpy.data.meshes.new('Artist_OpenBlouse_v06_Surface');m.from_pydata(verts,[],faces);m.update();shirt=bpy.data.objects.new('Fate_ArtistOpenBlouse_v06_UNAPPROVED',m);sc.collection.objects.link(shirt);shirt.parent=src.parent;shirt.matrix_parent_inverse=src.matrix_parent_inverse.copy();shirt.matrix_basis=src.matrix_basis.copy()
for p in m.polygons:p.use_smooth=True
mat=bpy.data.materials.new('Artist Blouse Ivory draft');mat.diffuse_color=(.92,.88,.80,1);m.materials.append(mat)
uv=m.uv_layers.new(name='ArtistBlouse_SourceUV0')
for p,tri_uv in zip(m.polygons,uv_corners):
 for i,u in zip(p.loop_indices,tri_uv):uv.data[i].uv=u
for n in names:
 ids=[(i,w[n])for i,w in enumerate(weights)if n in w]
 if ids:
  g=shirt.vertex_groups.new(name=n)
  for i,w in ids:g.add([i],w,'REPLACE')
for k in set(role.values()):shirt.vertex_groups.new(name='ART_Blouse_'+k).add([i for i,v in role.items()if v==k],1.,'REPLACE')
mod=shirt.modifiers.new('Original Fate skeleton attachment','ARMATURE');mod.object=rig
shirt.shape_key_add(name='Basis')
# Existing identity morph endpoints translated through all explicit source
# barycentric rows; garment's own contour/offets stay independent.
for key in old.shape_keys.key_blocks:
 if key.name=='Basis':continue
 k=shirt.shape_key_add(name=key.name)
 for i,row in enumerate(source_v):
  k.data[i].co=verts[i]+sum(((key.data[j].co-rest[j])*w for j,w in row.items()),Vector())
shirt['FateDraftOnly']=True;shirt['FateSourceBodyTopology']=oldstream['faces_sha256'];shirt['FateGarmentPolicy']='Independent fitted skinned source draft; no existing native cloth/cage reuse'
# All only private authored study. Preserve input object unchanged and old
# apparel in scene separately. Store explicit replay source deltas/attachment.
recipe={'kind':'independent_artist_shoulder_blouse_source_draft_not_signed','source_body_stream_digests':oldstream,'upstream_map_sha256':sha(upstream_map),'source_fullrun_recipe_sha256':sha(runrecipe),'source_grip2_recipe_sha256':sha(griprecipe),'body_shape_name':sk.name,'body_position_deltas_xyz_m':{str(i):d for i,d in sorted(delta.items())},'garment_source_vertex_barycentric_rows':blendrows,'garment_surface_offsets_xyz_m':offsets,'garment_faces':faces,'garment_source_face_ownership':face_source,'garment_source_corner_uv':uv_corners,'garment_boundaries':{str(i):r for i,r in sorted(role.items())},'garment_deform_weights':weights,'source_morphs_transferred':[k.name for k in old.shape_keys.key_blocks if k.name!='Basis'],'no_native_admission':True}
(out/'torso-blouse-source-recipe.json').write_text(json.dumps(recipe,indent=2)+'\n')
# Reconstruct exact complete skinned source pose audit using existing offline
# run + Grip2 recipes, and strict body/garment/contact diagnostics. Source
# hidden vest/bow not evaluated as candidate apparel; old unchanged skirt.
full=json.loads(runrecipe.read_text());grip=json.loads(griprecipe.read_text());assert grip['source_recipe_sha256']==sha(runrecipe)
qrot=full['new_authored_rotation_keys_xyzw_local'];qloc=full['new_visual_root_translation_keys_xyz_local'];gd=grip['digit_only_local_rotations_xyzw'];Q=lambda q:Quaternion((q[3],q[0],q[1],q[2])).normalized()
def pose(tag,sample):
 j=sample//2;f=(sample%2)*.5
 for b in rig.pose.bones:
  n=b.name;b.rotation_mode='QUATERNION';b.scale=(1,1,1);b.location=(0,0,0)
  if tag=='neutral':b.rotation_quaternion=Quaternion((1,0,0,0))
  else:
   track=gd[n]if tag=='grip2'and n in gd else qrot[n];q=Q(track[j]);b.rotation_quaternion=q if not f else q.slerp(Q(track[j+1]),f)
 if tag!='neutral':
  root=rig.pose.bones['Fate_Root'];a=Vector(qloc[j]);root.location=a if not f else a.lerp(Vector(qloc[j+1]),f)
 bpy.context.view_layer.update()
 return canon({b.name:[[float(b.matrix[i][j])for j in range(4)]for i in range(4)]for b in rig.pose.bones})
def initial(ob,coords):
 z=ob.data;z.calc_loop_triangles();tri=[tuple(q.vertices)for q in z.loop_triangles];pol=[q.polygon_index for q in z.loop_triangles];gm={g.index:g.name for g in ob.vertex_groups};ww=[{gm[g.group]:float(g.weight)for g in v.groups if gm[g.group]in names}for v in z.vertices];nr=[];area=[]
 for a,b,c in tri:
  n=(coords[b]-coords[a]).cross(coords[c]-coords[a]);nr.append(n.normalized());area.append(n.length*.5)
 return tri,pol,ww,nr,area
def evaluated(ob,dg):
 e=ob.evaluated_get(dg);em=e.to_mesh();em.calc_loop_triangles();p=[ob.matrix_world@v.co for v in em.vertices];tri=[tuple(q.vertices)for q in em.loop_triangles];e.to_mesh_clear();return p,tri
def sample(ob,desc,dg):
 p,tri=evaluated(ob,dg);t,poly,w,no,area=desc;assert len(t)==len(tri) and len(p)==len(w);tree=BVHTree.FromPolygons(p,t,all_triangles=True,epsilon=0);pairs={(i,j)for i,j in tree.overlap(tree)if i<j and not set(t[i])&set(t[j])};mat={b.name:(b.matrix@b.bone.matrix_local.inverted()).to_3x3()for b in rig.pose.bones};ds=[];ratio=[];bad=[];low=[];degen=0
 for i,(a,b,c)in enumerate(t):
  n=(p[b]-p[a]).cross(p[c]-p[a]);A=n.length*.5;degen+=A<1e-10
  if area[i]>1e-10:
   rr=A/area[i];ratio.append(rr)
   if rr<.1:low.append((i,poly[i],rr))
  exp=Vector()
  for j in (a,b,c):
   for name,ww in w[j].items():exp+=(mat[name]@no[i])*ww
  if n.length>1e-9 and exp.length>1e-9:
   dot=n.normalized().dot(exp.normalized());ds.append(dot)
   if dot<=0:bad.append((i,poly[i],dot))
 return tree,{'self_pairs':len(pairs),'self_pairs_first':sorted(pairs)[:10],'inverse':len(bad),'inverse_first':bad[:10],'degenerate':int(degen),'low_area':len(low),'low_area_first':low[:10],'min_orientation':min(ds),'min_area_ratio':min(ratio)}
srcdesc=initial(src,rest);canddesc=initial(cand,xy);shirtdesc=initial(shirt,[v.co.copy()for v in m.vertices])
skirt=next(o for o in sc.objects if o.type=='MESH'and 'Pleated_Skirt' in o.name);oldapp=[o for o in sc.objects if o.type=='MESH'and any(k in o.name for k in ('Tailored_Vest','Original_Collar','Original_Bow'))]
headneck=[o for o in sc.objects if o.type=='MESH' and 'Neck_Interface' in o.name]
hair=[o for o in sc.objects if o.type=='MESH' and any(k in o.name for k in ('SideLock','BackLock','Hair_Cap','Fringe_'))]
def other_tree(ob,dg):
 p,t=evaluated(ob,dg);return BVHTree.FromPolygons(p,t,all_triangles=True,epsilon=0)
def audit(tag,j,identity=None):
 for o in (src,cand,shirt):
  for k in o.data.shape_keys.key_blocks:
   if k.name!='Basis':k.value=1. if k.name==identity or k.name==sk.name else 0.
 # original skirt identity uses hidden corresponding name
 for k in skirt.data.shape_keys.key_blocks:
  if k.name!='Basis':k.value=1. if identity and k.name.split('_')[-1]==identity.removeprefix('FATE_ID_Body') else 0.
 ph=pose(tag,j);dg=bpy.context.evaluated_depsgraph_get();A,aa=sample(src,srcdesc,dg);B,bb=sample(cand,canddesc,dg);S,ss=sample(shirt,shirtdesc,dg);K=other_tree(skirt,dg);haircounts={};neckcounts={}
 for o in headneck:neckcounts[o.name]=len(S.overlap(other_tree(o,dg)))
 # Hair on source may have pre-existing contacts; record new garment
 # geometry explicitly, no inherited-contact exemption.
 for o in hair:
  h=other_tree(o,dg);n=len(S.overlap(h))
  if n:haircounts[o.name]=n
 newskirt=set(B.overlap(K))-set(A.overlap(K));shirtbody=S.overlap(B);shirt_skirt=S.overlap(K)
 return {'tag':tag,'sample':j,'identity':identity,'pose_sha256':ph,'old_body':aa,'new_body':bb,'shirt':ss,'shirt_body_pairs':len(shirtbody),'shirt_body_pairs_first':shirtbody[:15],'shirt_skirt_pairs':len(shirt_skirt),'shirt_skirt_pairs_first':shirt_skirt[:15],'new_body_skirt_pairs':len(newskirt),'shirt_neck_pairs':neckcounts,'shirt_hair_pairs':haircounts}
proof=[audit('neutral',0)]+[audit(t,i)for t in ('fullrun','grip2')for i in range(33)]+[audit('neutral',0,k.name)for k in old.shape_keys.key_blocks if k.name!='Basis']
strict=all(all(x[m][k]==0 for m in ('new_body','shirt')for k in ('self_pairs','inverse','degenerate','low_area'))and x['shirt_body_pairs']==0 and x['shirt_skirt_pairs']==0 and x['new_body_skirt_pairs']==0 and sum(x['shirt_neck_pairs'].values())==0 and sum(x['shirt_hair_pairs'].values())==0 for x in proof)
# Strict identity/source topology invariants for independent editable body
# and shirt; original unmoved source Basis/UV/deform rows and all inherited
# creator morph position streams must be exact (candidate adds one ART key).
candstream=stream(cand)
assert all(candstream[k]==oldstream[k]for k in ('positions_sha256','faces_sha256','uv_corner_sha256','all_weight_rows_sha256','rig_rest_signature'))
assert all([list(v.co)for v in cand.data.shape_keys.key_blocks[k.name].data]==[list(v.co)for v in k.data]for k in old.shape_keys.key_blocks)
# Check rest sculpt orientation and area against old geometry, not only
# candidate rest. The authored neckline is a true connected four-boundary shell.
rest_orientation=[];rest_ratio=[]
for a,b,c in tr:
 A=(rest[b]-rest[a]).cross(rest[c]-rest[a]);B=(xy[b]-xy[a]).cross(xy[c]-xy[a])
 if A.length>1e-10 and B.length>1e-10:rest_orientation.append(A.normalized().dot(B.normalized()));rest_ratio.append(B.length/A.length)
assert min(rest_orientation)>0 and min(rest_ratio)>.1
adj=defaultdict(set)
for (a,b),cnt in edges.items():
 if cnt==1:adj[a].add(b);adj[b].add(a)
assert all(len(v)==2 for v in adj.values());pending=set(adj);loops=[]
while pending:
 todo=[pending.pop()];seen=set(todo)
 while todo:
  for q in adj[todo.pop()]&pending:pending.remove(q);todo.append(q);seen.add(q)
 loops.append({'vertices':len(seen),'roles':dict(Counter(role[k]for k in seen))})
assert len(loops)==4
receipt={'source_body_basis_uv_topology_weights_old_morphs_exact':True,'body_rest_sculpt_min_orientation_vs_original':min(rest_orientation),'body_rest_sculpt_min_area_ratio_vs_original':min(rest_ratio),'garment_boundary_loops':loops,'scope':'actual original V04b independent shoulder and continuous open-neck short-sleeve blouse DCC draft; no native Physics/Cook/art acceptance','source_body_stream_digests':oldstream,'source_private_sha256':source_sha,'source_recipe_sha256':sha(out/'torso-blouse-source-recipe.json'),'body_sculpt_vertices':len(delta),'body_sculpt_max_m':max(Vector(d).length for d in delta.values()),'garment_vertices':len(verts),'garment_triangles':len(faces),'boundary_roles':dict(Counter(role.values())),'old_apparel_retained_hidden_in_candidate': [o.name for o in oldapp],'old_source_unchanged':True,'strict_allbody_shirt_66_and_endpoints_pass':strict,'native_admitted':False,'visual_accepted':False,'samples':proof}
(out/'torso-blouse-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
for o in (src,cand,shirt,skirt):
 for k in o.data.shape_keys.key_blocks:
  if k.name!='Basis':k.value=1. if k.name==sk.name else 0.
for o in oldapp+[src]:o.hide_render=True;o.hide_viewport=True
for o in (cand,shirt):o.hide_render=False;o.hide_viewport=False
rig.animation_data.action=action;sc.frame_set(1);sc.name='UNAPPROVED Torso Art Open Blouse v06';sc['fate_offline_torso_art_v06']=True
bpy.data.libraries.write(str(out/'private-editable-torso-blouse.blend'),{sc},compress=True,fake_user=True)
assert stream(src)==oldstream and sha(bpy.data.filepath)==source_sha
print('DONE actual shoulder blouse',len(delta),len(verts),len(faces),'strict',strict,'recipe',receipt['source_recipe_sha256'])
print('MAX body:',{k:max(x['new_body'][k]for x in proof)for k in ('self_pairs','inverse','degenerate','low_area')},'shirt:',{k:max(x['shirt'][k]for x in proof)for k in ('self_pairs','inverse','degenerate','low_area')},'contacts:',{k:max(x[k]for x in proof)for k in ('shirt_body_pairs','shirt_skirt_pairs','new_body_skirt_pairs')},'neck',max(sum(x['shirt_neck_pairs'].values())for x in proof),'hair',max(sum(x['shirt_hair_pairs'].values())for x in proof))
