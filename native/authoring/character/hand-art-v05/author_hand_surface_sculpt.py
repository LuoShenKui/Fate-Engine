"""Independent editable hand/anatomical surface study, exact Body-v04b
rest topology/weights/UV/rig and selected fullrun/Grip2 motion unchanged.
Artist shape key only, not native or signed asset. Strict actual skin gate.
"""
import bpy,sys,json,math,hashlib
from pathlib import Path
from collections import Counter
from mathutils import Vector,Quaternion
from mathutils.bvhtree import BVHTree
args=sys.argv[sys.argv.index('--')+1:];runrecipe,griprecipe,upstream_map,out=map(Path,args);out.mkdir(parents=True,exist_ok=False);sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source_sha=sha(bpy.data.filepath)
sc=next(s for s in bpy.data.scenes if s.get('fate_offline_body_v04b'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];src=sc.objects['Fate_OriginalBody_Authoring_v04b_UNAPPROVED'];old=src.data;up=json.loads(upstream_map.read_text());source_action=rig.animation_data.action;defnames=set(rig.data.bones.keys());gn={g.index:g.name for g in src.vertex_groups};ow=[{gn[x.group]:float(x.weight)for x in v.groups if x.weight>0}for v in old.vertices];rest=[v.co.copy()for v in old.vertices];assert len(rest)==3000 and len(old.polygons)==3100
canon=lambda x:hashlib.sha256(json.dumps(x,sort_keys=True,separators=(',',':'),allow_nan=False).encode()).hexdigest()
restsig=canon([[b.name,b.parent.name if b.parent else None,[[float(b.matrix_local[i][j])for j in range(4)]for i in range(4)]]for b in sorted(rig.data.bones,key=lambda a:a.name)])
# Rest digest formatting matches original library helper (compact JSON list).
restsig=hashlib.sha256(json.dumps([[b.name,b.parent.name if b.parent else None,[[float(b.matrix_local[i][j])for j in range(4)]for i in range(4)]]for b in sorted(rig.data.bones,key=lambda a:a.name)],separators=(',',':')).encode()).hexdigest();assert restsig==up['rig_rest_signature']
def stream(obj):
 z=obj.data;gm={g.index:g.name for g in obj.vertex_groups};p=[list(v.co)for v in z.vertices];f=[list(q.vertices)for q in z.polygons];u={l.name:[[list(l.data[i].uv)for i in q.loop_indices]for q in z.polygons]for l in z.uv_layers};k={q.name:[list(v.co)for v in q.data]for q in z.shape_keys.key_blocks};w=[{gm[g.group]:float(g.weight)for g in v.groups if g.weight>0}for v in z.vertices]
 return {'positions_sha256':canon(p),'faces_sha256':canon(f),'uv_corner_sha256':canon(u),'shape_key_positions_sha256':canon(k),'all_weight_rows_sha256':canon(w),'rig_rest_signature':restsig},w,k,u,f
oldstream,_,oldshapes,olduv,oldfaces=stream(src);assert oldstream==up['candidate_stream_digests'],'V04b source semantic input drift'
# New independent candidate and artist sculpt ShapeKey. Original shape-key
# data, topology, UVs and all old deform+semantic weights byte-equivalent.
cand=src.copy();cand.data=src.data.copy();cand.name='Fate_OriginalBody_HandArt_v05_UNAPPROVED';cand.data.name=cand.name;sc.collection.objects.link(cand);assert cand.data!=src.data and cand.data.shape_keys!=src.data.shape_keys
for k in cand.data.shape_keys.key_blocks:
 if k.name!='Basis':k.value=0
shape=cand.shape_key_add(name='ART_HAND_PalmSilhouette_v01',from_mix=False);shape.slider_min=0.;shape.slider_max=1.;shape.value=1.
# Art-directed palm contour sampling in original hand frame. Width/depth
# profile is deliberately tapered/rounded, with thumb socket exclusion and
# source landmark-derived bilateral transverse and palmar normal axes.
PROFILE=[(-.035,1.,1.,.020,.022),(-.010,.98,.98,.020,.022),(0.,.94,.94,.022,.023),(.026,.89,.92,.026,.016),(.071,.96,.89,.032,.013),(.092,1.,.96,.032,.011),(.105,1.,1.,.032,.011)]
def smooth(i):return max(0.,min(1.,i))**2*(3-2*max(0.,min(1.,i)))
def curve(y):
 for a,b in zip(PROFILE,PROFILE[1:]):
  if y<=b[0]:
   t=smooth((y-a[0])/(b[0]-a[0]));return tuple(x+(z-x)*t for x,z in zip(a[1:],b[1:]))
 return PROFILE[-1][1:]
def gauss(x,c,s):return math.exp(-.5*((x-c)/s)**2)
rec={};nail_groups={};nail_faces={};delta={}
for side in ('L','R'):
 h=rig.data.bones['Fate_Hand.'+side];H=h.matrix_local.inverted();HW=h.matrix_local.to_3x3();A=H@rig.data.bones['Fate_Index1.'+side].head_local;B=H@rig.data.bones['Fate_Little1.'+side].head_local;Y=Vector((0,1,0));W=B-A;W=(W-Y*W.dot(Y)).normalized();N=W.cross(Y).normalized();N=N if N.z>0 else -N;Nworld=HW@N;hand='Fate_Hand.'+side;fore='Fate_ForeArm.'+side;thumb1='Fate_Thumb1.'+side;thumb2='Fate_Thumb2.'+side
 count=Counter();maxd=Counter();nail_groups[side]={};nail_faces[side]={}
 for i,v in enumerate(rest):
  w=ow[i];local=H@v;wy=local.y;wx=local.dot(W);dz=local.dot(N);dworld=Vector((0,0,0));tag=None
  handw=w.get(hand,0);forew=w.get(fore,0);thumbw=w.get(thumb1,0)+w.get(thumb2,0)
  # Entire sculpt attenuated before hand joints, and intentionally no shape
  # change on thumb socket/IP weighted vertices or source thumb aperture.
  # Distal hand near finger joints fades by Hand weight and y.
  if -.035<wy<.108 and (handw>0 or forew>0) and thumbw<1e-9:
   widthscale,depthscale,wr,dr=curve(wy);mask=max(handw,forew*smooth((wy+.035)/.035) if wy<=.008 else 0.)
   # Thumb-side socket protection in actual proximal/distal palm band,
   # smoothly avoids abrupt surface displacement next to fixed root vertices.
   socket_side=1.-.78*smooth((-wx/wr-.56)/.44)*gauss(wy,.050,.026)
   mask*=socket_side
   edge= smooth((abs(wx)/wr-.56)/.44)*smooth((abs(dz)/dr-.52)/.48)*smooth((wy-.004)/.020)*(1.-.50*smooth((wy-.072)/.020))
   wx2=wx*widthscale*(1-.16*edge);dz2=dz*depthscale*(1-.16*edge)
   lateral=wx/wr;surface=smooth((abs(dz)/dr-.25)/.70)
   if dz>0:
    # Thenar/hypothenar pads, broad slight center hollow. Anatomy, not noisy
    # surface: ~2mm maximum palmar relief, localized to broad surface planes.
    pad=.0024*gauss(lateral,-.46,.27)*gauss(wy,.046,.019)+.0019*gauss(lateral,.56,.28)*gauss(wy,.049,.022)-.0009*gauss(lateral,0.,.30)*gauss(wy,.056,.017);dz2+=pad*surface
   else:
    dorsal=.0008*gauss(lateral,0.,.70)*gauss(wy,.057,.024)
    ridge=sum(am*gauss(lateral,k,.19)*gauss(wy,.088,.010)for k,am in [(-.72,.0009),(-.24,.0016),(.24,.0014),(.72,.0007)])
    dz2-=(dorsal+ridge)*surface
   dworld=HW@(W*((wx2-wx)*mask)+N*((dz2-dz)*mask));tag='palm_wrist_rounding_and_pad'
  # Nonthumb digit shaft taper only on high-weight shaft core, not socket or
  # flex rings; dorsal nail-bed source guide on rigid distal tops all digits.
  ds=[]
  for digit in ('Index','Middle','Ring','Little','Thumb'):
   for jj in (1,2):
    n=f'Fate_{digit}{jj}.{side}'
    if w.get(n,0)>.95:ds.append((digit,jj,n))
  if ds:
   digit,jj,n=ds[0];b=rig.data.bones[n];axis=(b.tail_local-b.head_local).normalized();s=(v-b.head_local).dot(axis)/b.length;rad=v-b.head_local-axis*(s*b.length);D=-Nworld;D=(D-axis*D.dot(axis)).normalized();sidevec=axis.cross(D).normalized();dors=rad.dot(D);lat=rad.dot(sidevec)
   if digit!='Thumb'and .10<s<.90:
    # Fine tapered shafts, not altered joint centers or web contour.
    taper=.055*gauss(s,.52,.23)*smooth((s-.10)/.12)*smooth((.90-s)/.12);dworld+=-rad*taper;tag='digit_shaft_taper'
   if jj==2 and .38<s<.96 and dors>.0025:
    # Sculpt a shallow dorsal nail bed (not floating geometry/material),
    # actual painted region guide is separate artist-only group/face IDs.
    nailmask=smooth((s-.38)/.18)*smooth((.96-s)/.15)*smooth((dors-.0025)/.002)*math.exp(-.5*(lat/.0038)**2)
    target=.0042+.0005*(1.-s);dd=max(-.0009,min(.00065,target-dors));dworld+=D*dd*nailmask
    if nailmask>.15:nail_groups[side].setdefault(digit,[]).append(i);tag='dorsal_nailbed'
  if dworld.length>1e-8:
   assert dworld.length<.009,'Unexpected large sculpt delta';delta[i]=list(dworld);shape.data[i].co=v+dworld;count[tag]+=1;maxd[tag]=max(maxd[tag],dworld.length)
 rec[side]={'width_axis_hand':list(W),'palmar_normal_hand':list(N),'affected_vertex_counts':dict(count),'max_delta_m':dict(maxd),'thumb_socket_and_IP_support_not_displaced':True,'affected_existing_artist_knuckle_root_vertices':sum(1 for i in delta if 'SEM_PalmFingerRoot.'+side in ow[i]),'affected_existing_wrist_ring_vertices':sum(1 for i in delta if 'SEM_WristRing.'+side in ow[i])}
# Nail guide uses actual source face IDs and vertex membership, no new mesh
# islands/material roles or source texture. Artist can paint guide later.
for side,groups in nail_groups.items():
 for digit,ids in groups.items():
  name='ART_NailBed_'+digit+'.'+side;vgroup=cand.vertex_groups.new(name=name);vgroup.add(ids,1,'REPLACE');S=set(ids);nail_faces[side][digit]=[q.index for q in old.polygons if len(set(q.vertices)&S)>=2]
assert delta and all(i<len(rest)for i in delta)
# Critical invariants: all actual anatomical thumb root and IP support vertices
# unchanged except rigid distal nailbed, prior artist/identity bone mapping
# untouched. Old topology/UV and source morph data exact.
for i,w in enumerate(ow):
 if any(n.startswith('SEM_ThumbIPSupport')and q>0 for n,q in w.items())or (w.get('Fate_Thumb1.L',0)+w.get('Fate_Thumb1.R',0)>.01):assert i not in delta,'Thumb socket/IP support changed'
newstream,nw,newshapes,newuv,newfaces=stream(cand);assert oldstream['positions_sha256']==newstream['positions_sha256']and oldstream['faces_sha256']==newstream['faces_sha256']and oldstream['uv_corner_sha256']==newstream['uv_corner_sha256'];assert all(newshapes[n]==x for n,x in oldshapes.items());assert all({n:x for n,x in w.items()if not n.startswith('ART_NailBed_')}==ow[i]for i,w in enumerate(nw));assert stream(src)[0]==oldstream
# Selected offline fullrun and Grip2 exact source recipe, same root/leg/
# wrist/torso timing; no motion action modification. Actual new key sculpt
# affects rest geometric reference for candidate skin, not old shader normals.
full=json.loads(runrecipe.read_text());grip=json.loads(griprecipe.read_text());assert grip['source_recipe_sha256']==sha(runrecipe);qrot=full['new_authored_rotation_keys_xyzw_local'];qloc=full['new_visual_root_translation_keys_xyz_local'];gd=grip['digit_only_local_rotations_xyzw'];rig.animation_data.action=None
Q=lambda q:Quaternion((q[3],q[0],q[1],q[2])).normalized()
PROTECTED={b.name for b in rig.data.bones if b.parent is None or b.name=='Fate_Pelvis'or any(x in b.name for x in ('Thigh.','Shin.','Foot.','Hand.','UpperArm.','ForeArm.'))}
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
 return canon({n:[[float(rig.pose.bones[n].matrix[i][j])for j in range(4)]for i in range(4)]for n in sorted(PROTECTED)})
def geo(obj,shaped):
 z=obj.data;z.calc_loop_triangles();tr=[tuple(x.vertices)for x in z.loop_triangles];xy=[v.co.copy()for v in (z.shape_keys.key_blocks['ART_HAND_PalmSilhouette_v01'].data if shaped else z.vertices)];gm={g.index:g.name for g in obj.vertex_groups};w=[{gm[g.group]:float(g.weight)for g in v.groups if gm[g.group]in defnames}for v in z.vertices];norm=[];area=[];region=[]
 for a,b,c in tr:
  d=(xy[b]-xy[a]).cross(xy[c]-xy[a]);norm.append(d.normalized());area.append(d.length*.5);ag=Counter()
  for i in (a,b,c):ag.update(w[i])
  region.append(ag.most_common(1)[0][0])
 return tr,xy,w,norm,area,region,[q.polygon_index for q in z.loop_triangles]
geo_map={src.name:geo(src,False),cand.name:geo(cand,True)};assert all(a==b for a,b in zip(geo_map[src.name][0],geo_map[cand.name][0]))
def audit(obj,tag,j):
 ph=pose(tag,j);tr,xy,w,norm,area,reg,poly=geo_map[obj.name];dg=bpy.context.evaluated_depsgraph_get();ev=obj.evaluated_get(dg);em=ev.to_mesh();p=[v.co.copy()for v in em.vertices];ev.to_mesh_clear();assert len(p)==len(xy);tree=BVHTree.FromPolygons(p,tr,all_triangles=True,epsilon=0);pairs={(a,b)for a,b in tree.overlap(tree)if a<b and not set(tr[a])&set(tr[b])};mat={b.name:(b.matrix@b.bone.matrix_local.inverted()).to_3x3()for b in rig.pose.bones};dots=[];armdots=[];rat=[];bad=[];low=[];degen=0
 for i,(a,b,c)in enumerate(tr):
  cross=(p[b]-p[a]).cross(p[c]-p[a]);A=cross.length*.5;degen+=A<1e-10
  if area[i]>1e-10:
   rr=A/area[i];rat.append(rr)
   if rr<.1:low.append({'triangle':i,'source_face':poly[i],'group':reg[i],'ratio':rr})
  exp=Vector()
  for v in (a,b,c):
   for n,ww in w[v].items():exp+=(mat[n]@norm[i])*ww
  if cross.length>1e-9 and exp.length>1e-9:
   dot=cross.normalized().dot(exp.normalized());dots.append(dot)
   if any(k in reg[i]for k in ('Hand','Thumb','Index','Middle','Ring','Little','Arm')):armdots.append(dot)
   if dot<=0:bad.append({'triangle':i,'source_face':poly[i],'group':reg[i],'dot':dot})
 garment={}
 for g in sc.objects:
  if g.type=='MESH'and ('Pleated_Skirt'in g.name or 'Tailored_Vest'in g.name):
   e=g.evaluated_get(dg);em=e.to_mesh();em.calc_loop_triangles();gp=[obj.matrix_world.inverted()@g.matrix_world@v.co for v in em.vertices];gt=[tuple(q.vertices)for q in em.loop_triangles];e.to_mesh_clear();garment[g.name]=[list(x)for x in sorted({(poly[a],b)for a,b in tree.overlap(BVHTree.FromPolygons(gp,gt,all_triangles=True,epsilon=0))})]
 return {'sample':j,'protected_pose_sha256':ph,'body_self_pairs':len(pairs),'self_pair_groups':dict(Counter('/'.join(sorted((reg[a],reg[b])))for a,b in pairs)),'first_pairs':[list(x)for x in sorted(pairs)[:15]],'all_inverse':len(bad),'inverse_faces':bad,'all_min_orientation':min(dots),'arm_min_orientation':min(armdots),'degenerate':int(degen),'min_area_ratio':min(rat),'low_area':len(low),'low_faces':low,'garment_source_face_pairs':garment}
# Source old shape keys unchanged; candidate artist key1 active for actual
# selected fullrun/Grip2 and all three neutral identity endpoint checks.
for o in (src,cand):
 for k in o.data.shape_keys.key_blocks:
  if k.name!='Basis':k.value=1. if k.name=='ART_HAND_PalmSilhouette_v01'else 0.
reports={};endpoints={}
for label,obj in [('old',src),('sculpt',cand)]:
 reports[label]={'neutral':[audit(obj,'neutral',0)]}
 for tag in ('fullrun','grip2'):reports[label][tag]=[audit(obj,tag,j)for j in range(33)]
 ep={}
 for name in oldshapes:
  if name=='Basis':continue
  for k in obj.data.shape_keys.key_blocks:
   if k.name!='Basis':k.value=1. if k.name in (name,'ART_HAND_PalmSilhouette_v01')else 0.
  ep[name]=audit(obj,'neutral',0)
 endpoints[label]=ep
 for k in obj.data.shape_keys.key_blocks:
  if k.name!='Basis':k.value=1. if k.name=='ART_HAND_PalmSilhouette_v01'else 0.
# Full-body strict zero defects and no NEW garment lineage contacts at same
# old neutral/selected pose/identity endpoint. Do not infer physical cloth.
newgarment=0
for tag in ('neutral','fullrun','grip2'):
 for a,b in zip(reports['old'][tag],reports['sculpt'][tag]):
  assert a['protected_pose_sha256']==b['protected_pose_sha256'];b['new_garment_pairs']={n:[list(x)for x in sorted(set(map(tuple,v))-set(map(tuple,a['garment_source_face_pairs'][n])))]for n,v in b['garment_source_face_pairs'].items()};newgarment+=sum(map(len,b['new_garment_pairs'].values()))
for n,b in endpoints['sculpt'].items():
 a=endpoints['old'][n];b['new_garment_pairs']={k:[list(x)for x in sorted(set(map(tuple,v))-set(map(tuple,a['garment_source_face_pairs'][k])))]for k,v in b['garment_source_face_pairs'].items()};newgarment+=sum(map(len,b['new_garment_pairs'].values()))
strict=all(x['body_self_pairs']==0 and x['all_inverse']==0 and x['degenerate']==0 and x['low_area']==0 for tag in ('neutral','fullrun','grip2')for x in reports['sculpt'][tag])and all(x['body_self_pairs']==0 and x['all_inverse']==0 and x['degenerate']==0 and x['low_area']==0 for x in endpoints['sculpt'].values())and newgarment==0
receipt={'scope':'actual original quarantined V04b independent editable hand surface shape key, selected fullrun and Grip2 33+33, source neutral and 3 morph endpoints; no native or art admission','source_body_stream_digests':oldstream,'source_body_private_sha256':source_sha,'source_fullrun_recipe_sha256':sha(runrecipe),'source_grip2_recipe_sha256':sha(griprecipe),'upstream_body_v04b_map_sha256':sha(upstream_map),'new_artist_shape_key_name':shape.name,'changed_source_position_deltas':len(delta),'same_topology_basis_uv_original_shape_keys_and_deform_weights':True,'source_thumb_socket_and_IP_support_unchanged':True,'old_new_protected_pose_hashes_exact_all66':True,'new_artist_nailbed_groups_and_face_preview_guide_only':True,'rec':rec,'max_displacement_m':max(Vector(d).length for d in delta.values()),'strict_fullbody_skin_and_nonew_garment_pass':strict,'new_garment_count':newgarment,'reports':reports,'morph_endpoints':endpoints,'native_admitted':False,'visual_accepted':False}
(out/'hand-sculpt-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
recipe={'kind':'independent_offline_editable_hand_surface_shape_key_not_signed_identity','source_body_stream_digests':oldstream,'source_upstream_map_sha256':sha(upstream_map),'source_fullrun_recipe_sha256':sha(runrecipe),'source_grip2_recipe_sha256':sha(griprecipe),'artist_shape_key_name':shape.name,'wrist_palm_contour_profile':PROFILE,'source_vertex_position_deltas_xyz_m':{str(i):d for i,d in sorted(delta.items())},'new_shape_key_positions_sha256':canon([list(v.co)for v in shape.data]),'artist_nailbed_vertex_groups':nail_groups,'artist_nailbed_source_face_guide':nail_faces,'unchanged_source_topology_basis_uv_morph_weights_and_rig':True,'no_automatic_native_bake':True,'native_admitted':False,'visual_accepted':False}
(out/'hand-sculpt-source-recipe.json').write_text(json.dumps(recipe,indent=2)+'\n')
# Save independent editable private study, old V04b hidden, new sculpt key
# active. Keep source Grip2 action on original rig, no new pose/clip mutation.
sc.name='UNAPPROVED HandArt v05 source shape study';sc['fate_offline_handart_v05']=True;sc['fate_offline_motion_native_admission']=False;src.hide_render=True;src.hide_viewport=True;cand.hide_render=False;cand.hide_viewport=False;rig.animation_data.action=source_action;sc.frame_set(1)
bpy.data.libraries.write(str(out/'private-editable-hand-sculpt.blend'),{sc},compress=True,fake_user=True);assert sha(bpy.data.filepath)==source_sha and stream(src)[0]==oldstream
print('DONE hand surface strict pass?',strict,'changed',len(delta),'max delta',receipt['max_displacement_m'],'recipe',sha(out/'hand-sculpt-source-recipe.json'))
