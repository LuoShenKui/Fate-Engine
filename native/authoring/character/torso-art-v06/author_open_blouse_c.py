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
(out/'rig-rest-matrix-inspection.json').write_text(json.dumps({'scope':'actual quarantined V04b unchanged original rig rest matrix inspection for separate fullrun review','rig_rest_signature':restsig,'rig_matrix_world':[[float(rig.matrix_world[i][j])for j in range(4)]for i in range(4)],'bones':[[b.name,b.parent.name if b.parent else None,[[float(b.matrix_local[i][j])for j in range(4)]for i in range(4)]]for b in sorted(rig.data.bones,key=lambda x:x.name)]},indent=2)+'\n')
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
# Separate parametric SEWN outwear pattern; no body surface faces or offset
# inflation. Actual body geometry used only for explicit nearest-source
# correspondence. 40 columns with 18-edge shared armhole seams, lower
# gusset drops beyond the concave skin-fold, independently authored sleeve
# rings and a folded V-neck band profile.
N=40
# z, width, front, back, centerY, front central vertical drape drop.
# Hem is tucked under original waistband (still strict zero intersections).
PROFILES=[
 (1.008,.139,.077,.072,.003,0.),
 (1.053,.145,.087,.079,.001,0.),
 (1.105,.146,.093,.083,0.,0.),
 (1.155,.151,.101,.085,-.002,0.),
 (1.225,.166,.106,.088,-.003,0.),
 (1.275,.171,.096,.083,.001,.019),
 (1.315,.174,.089,.079,.003,.052),
 (1.354,.155,.091,.069,.005,.077),
 (1.385,.084,.083,.054,.008,.092)]
V=[];own=[];regions=[];vweights=[];faces=[];panel=[];uv_corners=[]
def tw(z):
 if z<=1.005:return {'Fate_Pelvis':1.}
 if z<1.12:t=(z-1.005)/.115;return {'Fate_Pelvis':1-t,'Fate_Spine':t}
 if z<1.25:t=(z-1.12)/.13;return {'Fate_Spine':1-t,'Fate_Chest':t}
 return {'Fate_Chest':1.}
def add(p,w,role):
 i=len(V);V.append(Vector(p));vweights.append(dict(w));regions.append(role);return i
def ix(i,j):return i*N+j%N
neck_fit_tree=BVHTree.FromPolygons(xy,tr,all_triangles=True,epsilon=0)
neck_fit_rows=[]
for i,(z,w,front,back,yc,drop) in enumerate(PROFILES):
 for j in range(N):
  ang=2*math.pi*j/N;cs=math.cos(ang);ss=math.sin(ang)
  # broad garment folds only at belly / waist; low-frequency, original
  # drape, not a skin emboss. Upper center front V cut dips low.
  fold=1+.035*gauss(z,1.115,.075)*(math.cos(5*ang+.2)+.25*math.cos(9*ang))
  zz=z-drop*max(0,cs)**3
  p=(w*ss*fold,yc-(front if cs>=0 else back)*cs*fold,zz)
  # Only the sewn neckline edge is a fitted boundary: artist curve's
  # height/angle remains independent, but radial ray from the neck
  # center finds actual body cover and 4.5mm fabric lift. All torso
  # panel and sleeve coordinates remain the authored pattern.
  if i==len(PROFILES)-1:
   origin=Vector((0,.008,zz));direction=Vector((ss,-cs,0));hit,normal,fid,dist=neck_fit_tree.ray_cast(origin,direction,.30);assert hit is not None
   p=hit+direction*.0045;neck_fit_rows.append({'column':j,'source_triangle':fid,'fit_distance_m':dist,'edge_lift_m':.0045,'target_z_m':zz})
  add(p,tw(zz),'OpenNeckFacing'if i==len(PROFILES)-1 else 'TorsoPanel')
# Cut front/back/side panel armholes from shoulder rings. Seam is a sewn
# topology (no coplanar overlaps). Lower gusset intentionally hangs below
# the old armpit fold, bridging opposing source torso and inner arm.
lo,hi=4,7;seams={}
for side,j0,j1 in [(1,7,13),(-1,27,33)]:
 loop=[(lo,j)for j in range(j0,j1+1)]+[(i,j1)for i in range(lo+1,hi+1)]+[(hi,j)for j in range(j1-1,j0-1,-1)]+[(i,j0)for i in range(hi-1,lo,-1)]
 assert len(loop)==18
 suff='.L' if side>0 else '.R';arm='Fate_UpperArm'+suff;ids=[];angles=[]
 for i,j in loop:
  a=math.atan2(2*(i-lo)/(hi-lo)-1,2*(j-j0)/(j1-j0)-1);sn=math.sin(a);cs=math.cos(a);idx=ix(i,j)
  # Underarm gusset: asymmetric ellipse with a lower drop and broad
  # front/back fabric, outer shoulder follows designed softer slope.
  V[idx]=Vector((side*(.187+.032*sn),side*.061*cs,1.290+(.074 if sn<0 else .064)*sn))
  t=.18+.19*smooth((sn+1)/2);vweights[idx]={'Fate_Chest':1-t,arm:t};regions[idx]='ArmholeGusset'+suff;ids.append(idx);angles.append(a)
 seams[side]=(ids,angles)
def put(q,p,uv):
 faces.append(tuple(q));panel.append(p);uv_corners.append(uv)
for i in range(len(PROFILES)-1):
 for j in range(N):
  if lo<=i<hi and (7<=j<13 or 27<=j<33):continue
  q=(ix(i,j),ix(i,j+1),ix(i+1,j+1),ix(i+1,j));u0=j/N;u1=(j+1)/N;v0=.48*i/(len(PROFILES)-1);v1=.48*(i+1)/(len(PROFILES)-1)
  put(q,'Torso',[(u0,v0),(u1,v0),(u1,v1),(u0,v1)])
# Neck facing is a continuous sewn fold-back band, not detached leaves.
# Each point is independently shaped along blouse panel's own surface
# toward its upper shoulder row with artist front lapel peaks; lift it
# above that surface so fold is a visible fabric ridge with clearance.
last=len(PROFILES)-1;collar=[];collar_profile=[]
for j in range(N):
 ang=2*math.pi*j/N;theta=min(ang,2*math.pi-ang);peak=gauss(theta,.60,.20);front=max(0,math.cos(ang));f=.14+.30*peak+.08*(1-front)
 a=V[ix(last,j)];b=V[ix(last-1,j)];tangent=V[ix(last,j+1)]-V[ix(last,j-1)];normal=tangent.cross(a-b).normalized();assert normal.length>.9
 lift=.008+.004*peak;p=a.lerp(b,f)+normal*lift
 collar.append(add(p,tw(p.z),'OpenNeckFoldEdge'));collar_profile.append({'column':j,'panel_fold_fraction':f,'outward_lift_m':lift})
for j in range(N):
 q=(ix(last,j),ix(last,j+1),collar[(j+1)%N],collar[j]);u0=j/N;u1=(j+1)/N;put(q,'CollarFacing',[(u0,.97),(u1,.97),(u1,1.),(u0,1.)])
for side,(prev,angles)in seams.items():
 suff='.L' if side>0 else '.R';arm='Fate_UpperArm'+suff;b=rig.data.bones[arm];axis=(b.tail_local-b.head_local).normalized();u=Vector((0,side,0));v=Vector((side*-axis.z,0,abs(axis.x))).normalized()
 # Designed sleeve support rings along actual existing bone, independent
 # seam profile. Cuff goes farther than original V06b skin-copy ring.
 profile=[(.37,.054,.057,.76),(.45,.053,.053,.92),(.53,.049,.050,1.)]
 for k,(t,r1,r2,aw) in enumerate(profile):
  c=b.head_local.lerp(b.tail_local,t)+Vector((side*.008,0,0));new=[]
  for a in angles:new.append(add(c+u*r1*math.cos(a)+v*r2*math.sin(a),{'Fate_Chest':1-aw,arm:aw},'Cuff'+suff if k==2 else 'SleevePanel'+suff))
  for j in range(len(prev)):
   q=(prev[j],prev[(j+1)%len(prev)],new[(j+1)%len(prev)],new[j]);a0=(0 if side>0 else .5)+.48*j/len(prev);a1=(0 if side>0 else .5)+.48*(j+1)/len(prev);v0=.53+.14*k;v1=.53+.14*(k+1)
   put(q,'Sleeve'+suff,[(a0,v0),(a1,v0),(a1,v1),(a0,v1)])
  prev=new
# Remove unused vertices strictly inside armhole cut, stable source order.
used=sorted(set(i for q in faces for i in q));remap={i:k for k,i in enumerate(used)};verts=[V[i]for i in used];weights=[{k:w for k,w in sorted(vweights[i].items())if w>1e-8}for i in used];verts_role=[regions[i]for i in used];faces=[tuple(remap[i]for i in q)for q in faces]
# Verify shared edge winding with neighboring panel orientation; derive
# orientable closed connected strip. Direction corrected by front panel
# outward sign and per-face parity, no pose-dependent mesh triangulation.
edge_inc=defaultdict(list)
for i,q in enumerate(faces):
 for a,b in zip(q,q[1:]+q[:1]):edge_inc[tuple(sorted((a,b)))].append((i,a,b))
assert max(map(len,edge_inc.values()))==2
adj=defaultdict(list)
for e,r in edge_inc.items():
 if len(r)==2:
  i,a,b=r[0];j,c,d=r[1];same=(a==c and b==d);adj[i].append((j,same));adj[j].append((i,same))
flip={0:False};todo=[0]
while todo:
 i=todo.pop()
 for j,same in adj[i]:
  x=flip[i]^same
  if j in flip:assert flip[j]==x
  else:flip[j]=x;todo.append(j)
assert len(flip)==len(faces)
for i,x in flip.items():
 if x:faces[i]=tuple(reversed(faces[i]));uv_corners[i]=list(reversed(uv_corners[i]))
# Triangulate explicitly by same chosen authored diagonal, immutable
# triangle IDs. Preserve own panel UV seams and source correspondence.
qfaces=faces;quv=uv_corners;qpan=panel;faces=[];uv_corners=[];panel=[]
for q,u,pan in zip(qfaces,quv,qpan):
 for a,b,c in ((0,1,2),(0,2,3)):
  faces.append((q[a],q[b],q[c]));uv_corners.append([u[a],u[b],u[c]]);panel.append(pan)
# Barycentric source to transfer identity shape endpoints and give
# explicit source face/UV correspondence only; NOT a geometry copy or
# inherited physical cloth cage. Own authored weights separate.
tree=BVHTree.FromPolygons(xy,tr,all_triangles=True,epsilon=0)
source_v=[];offsets=[];blendrows=[];source_triangles=[];source_uv=[];layer=old.uv_layers.active;assert layer
def bary(p,a,b,c):
 v0=b-a;v1=c-a;v2=p-a;d00=v0.dot(v0);d01=v0.dot(v1);d11=v1.dot(v1);d20=v2.dot(v0);d21=v2.dot(v1);den=d00*d11-d01*d01;assert den>1e-18
 v=(d11*d20-d01*d21)/den;w=(d00*d21-d01*d20)/den;ww=[max(0,1-v-w),max(0,v),max(0,w)];return [x/sum(ww)for x in ww]
for p in verts:
 near,n,ti,dist=tree.find_nearest(p);abc=tr[ti];bc=bary(near,*[xy[i]for i in abc]);row={i:w for i,w in zip(abc,bc)if w>1e-9};source_v.append(row);blendrows.append({str(i):w for i,w in sorted(row.items())});offsets.append(list(p-sum((xy[i]*w for i,w in row.items()),Vector())));source_triangles.append(ti)
 qpoly=old.polygons[pol[ti]];u={old.loops[l].vertex_index:layer.data[l].uv.copy()for l in qpoly.loop_indices};source_uv.append(list(sum((u[i]*w for i,w in row.items()),Vector((0,0)))))
face_source=[{'garment_panel':p,'corner_nearest_source_triangles':[source_triangles[i]for i in q]}for q,p in zip(faces,panel)]
edges=Counter(tuple(sorted((a,b)))for q in faces for a,b in zip(q,q[1:]+q[:1]));border={i for e,c in edges.items()if c==1 for i in e};assert max(edges.values())==2
role={i:('Hem'if used[i]<N else 'Cuff'if verts_role[i].startswith('Cuff')else 'OpenNeckline')for i in border}
# Separate garment topology/rig, exact original body identity preserved.
m=bpy.data.meshes.new('Artist_OpenBlouse_v06_Surface');m.from_pydata(verts,[],faces);m.update();shirt=bpy.data.objects.new('Fate_ArtistOpenBlouse_v06_UNAPPROVED',m);sc.collection.objects.link(shirt);shirt.parent=src.parent;shirt.matrix_parent_inverse=src.matrix_parent_inverse.copy();shirt.matrix_basis=src.matrix_basis.copy()
for p in m.polygons:p.use_smooth=True
mat=bpy.data.materials.new('Artist Blouse Ivory draft');mat.diffuse_color=(.92,.88,.80,1);m.materials.append(mat)
uv=m.uv_layers.new(name='ArtistBlouse_PatternUV0')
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
shirt['FateDraftOnly']=True;shirt['FateSourceBodyTopology']=oldstream['faces_sha256'];shirt['FateGarmentPolicy']='Independent sewn torso sleeve panel and gusset pattern; no existing native cloth/cage reuse'
# All only private authored study. Preserve input object unchanged and old
# apparel in scene separately. Store explicit replay source deltas/attachment.
recipe={'kind':'independent_artist_shoulder_blouse_source_draft_not_signed','source_body_stream_digests':oldstream,'upstream_map_sha256':sha(upstream_map),'source_fullrun_recipe_sha256':sha(runrecipe),'source_grip2_recipe_sha256':sha(griprecipe),'body_shape_name':sk.name,'body_position_deltas_xyz_m':{str(i):d for i,d in sorted(delta.items())},'garment_source_vertex_barycentric_rows':blendrows,'garment_surface_offsets_xyz_m':offsets,'garment_faces':faces,'garment_source_correspondence':face_source,'garment_own_pattern_corner_uv':uv_corners,'garment_nearest_source_vertex_uv':source_uv,'garment_vertex_regions':verts_role,'garment_panel_profiles':PROFILES,'garment_fitted_neckline_edge_samples':neck_fit_rows,'garment_continuous_foldback_collar_profile':collar_profile,'garment_boundaries':{str(i):r for i,r in sorted(role.items())},'garment_deform_weights':weights,'source_morphs_transferred':[k.name for k in old.shape_keys.key_blocks if k.name!='Basis'],'no_native_admission':True}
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
receipt={'source_body_basis_uv_topology_weights_old_morphs_exact':True,'body_rest_sculpt_min_orientation_vs_original':min(rest_orientation),'body_rest_sculpt_min_area_ratio_vs_original':min(rest_ratio),'garment_boundary_loops':loops,'scope':'actual original V04b independent shoulder and artist sewn panel open-neck gusset blouse DCC draft; no native Physics/Cook/art acceptance','source_body_stream_digests':oldstream,'source_private_sha256':source_sha,'source_recipe_sha256':sha(out/'torso-blouse-source-recipe.json'),'body_sculpt_vertices':len(delta),'body_sculpt_max_m':max(Vector(d).length for d in delta.values()),'garment_vertices':len(verts),'garment_triangles':len(faces),'boundary_roles':dict(Counter(role.values())),'old_apparel_retained_hidden_in_candidate': [o.name for o in oldapp],'old_source_unchanged':True,'strict_allbody_shirt_66_and_endpoints_pass':strict,'native_admitted':False,'visual_accepted':False,'samples':proof}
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
