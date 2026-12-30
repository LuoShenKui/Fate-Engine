"""Independent artist reference-inspired 2D blouse pattern in actual Fate Garment.
No C garment topology, no source skin copy. Editable pattern and arranged
states, explicit matched seam paths. Actual prior original body only a
private optional initial collision snapshot; no native/visual approval.
"""
import bpy,bmesh,sys,json,hashlib,math,importlib
from pathlib import Path
from collections import defaultdict,Counter
from mathutils import Vector,Quaternion
from mathutils.geometry import delaunay_2d_cdt
from mathutils.bvhtree import BVHTree
args=sys.argv[sys.argv.index('--')+1:];module,out=args;out=Path(out);out.mkdir(parents=True,exist_ok=False);sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source=sha(bpy.data.filepath)
ext=importlib.import_module(module);m=ext.garment
# Original body remains independently owned. Read actual neutral snapshot,
# not its surface topology/measurement as the garment pattern.
orig=next(s for s in bpy.data.scenes if s.get('fate_offline_body_v04b'));bpy.context.window.scene=orig
rig=orig.objects[orig['fate_keypose_rig']];body=orig.objects['Fate_OriginalBody_Authoring_v04b_UNAPPROVED'];rig.animation_data.action=None
for b in rig.pose.bones:b.rotation_mode='QUATERNION';b.rotation_quaternion=Quaternion();b.location=(0,0,0);b.scale=(1,1,1)
for k in body.data.shape_keys.key_blocks:
 if k.name!='Basis':k.value=0
bpy.context.view_layer.update();bp,bt=m.collider_data(body,bpy.context.evaluated_depsgraph_get());body_hash=m.canonical({'p':[list(v)for v in bp],'t':[list(q)for q in bt]})
sc=bpy.data.scenes.new('Fate artist everyday open-collar blouse PATTERN DRAFT');bpy.context.window.scene=sc;st=sc.fate_garment;st.frames=60
# Pattern design in 2D meters; independent manual proportions, not copied
# body rings or C garment circumference. Back and front armhole curves
# intentionally differ, sleeve cap edges are exact isometric polylines.
spacing=.022
def V(p):return Vector(p)
def densify(points,h=spacing,n_fixed=None):
 P=[V(p)for p in points];out=[P[0]]
 for a,b in zip(P,P[1:]):
  n=n_fixed if n_fixed else max(1,math.ceil((b-a).length/h))
  out.extend(a.lerp(b,k/n)for k in range(1,n+1))
 return out
def rev(x):return list(reversed(x))
def eq(a,b):return (a-b).length<1e-7
W=(.160,0.);U=(.190,.205);S=(.218,.345);N=(.070,.375);Vfront=(0,.225);Vback=(0,.350);O=(0,0)
center_front=densify([O,Vfront]);center_back=densify([O,Vback]);hem=densify([O,W]);side=densify([W,(.158,.082),(.176,.150),U]);shoulder=densify([S,N])
arm_front=densify([U,(.169,.239),(.168,.282),(.187,.321),S]);arm_back=densify([U,(.181,.245),(.188,.291),(.201,.326),S])
neck_front=densify([Vfront,(.025,.282),(.048,.331),N]);neck_back=densify([N,(.037,.365),Vback])
# Explicit polygon segment orientation and seam path(s). Each path must
# map its exact boundary row through actual triangulation.
pieces={}
def add_panel(name,segments,path_defs,arranger,flip=False,grid=.023):
 # segments are ordered boundary polylines; true enclosed artist panel.
 pts=[];mapping={}
 for key,P in segments:
  need_closed=not pts
  if pts:assert eq(pts[-1],P[0]),(name,key,list(pts[-1]),list(P[0]))
  ix=[]
  for q in P:
   if pts and eq(pts[-1],q):idx=len(pts)-1
   elif pts and eq(pts[0],q):idx=0
   else:idx=len(pts);pts.append(q.copy())
   ix.append(idx)
  mapping[key]=ix
 assert mapping[segments[-1][0]][-1]==0
 # The last boundary point is not duplicated; exact constrained Delaunay
 # mesh with regular internal cloth points and preserved source paths.
 n=len(pts);poly=list(pts);lo=(min(p.x for p in poly),min(p.y for p in poly));hi=(max(p.x for p in poly),max(p.y for p in poly))
 def inside(x,y):
  z=False
  for a,b in zip(poly,poly[1:]+poly[:1]):
   if (a.y>y)!=(b.y>y)and x<(b.x-a.x)*(y-a.y)/(b.y-a.y)+a.x:z=not z
  return z
 def edge_dist(p,a,b):
  d=b-a;t=max(0,min(1,(p-a).dot(d)/d.length_squared));return (p-a-d*t).length
 for ix in range(1,math.ceil((hi[0]-lo[0])/grid)):
  for iy in range(1,math.ceil((hi[1]-lo[1])/grid)):
   x=lo[0]+ix*grid;y=lo[1]+iy*grid;p=Vector((x,y))
   if inside(x,y) and min(edge_dist(p,a,b)for a,b in zip(poly,poly[1:]+poly[:1]))>grid*.32:pts.append(p)
 # Robust exact-boundary constrained triangulation: CDT on designer
 # corners only (dense virtually-collinear samples previously caused
 # actual 3.54e-11 area sliver). Reinsert *every* exact dense seam vertex
 # into the proper boundary chord triangle as fan; no seam resampling,
 # geometry change or reduced area gate.
 coarse=[]
 for i in range(n):
  a,b,c=poly[(i-1)%n],poly[i],poly[(i+1)%n];u=b-a;v=c-b
  cross=abs(u.x*v.y-u.y*v.x);distance=cross/max(1e-12,(c-a).length)
  if distance>1e-6 or u.dot(v)<=0:coarse.append(i)
 assert len(coarse)>=3
 ci=[pts[i]for i in coarse]+pts[n:];nc=len(coarse);ce=[(i,(i+1)%nc)for i in range(nc)]
 vv,ee,ff,ov,oe,of=delaunay_2d_cdt(ci,ce,[list(range(nc))],1,1e-7,True)
 vv=list(vv);assert all(len(q)==3 for q in ff)
 # Blender CDT returns some hull triangles outside explicitly supplied
 # concave outline for this output mode. Keep only triangles whose
 # centroid lies strictly inside the actual artist polygon, then exact
 # coarse boundary owner must be unique. Never discard valid seam IDs.
 F0=[]
 for q in ff:
  c=sum((vv[i]for i in q),Vector((0,0)))/3
  if inside(c.x,c.y):F0.append(tuple(q))
 idmap={}
 for k,rows in enumerate(ov):
  for j in rows:
   if j<nc:idmap[coarse[j]]=k
 assert len(idmap)==nc
 retri=0
 for j,a in enumerate(coarse):
  b=coarse[(j+1)%nc];chain=[];k=(a+1)%n
  while k!=b:chain.append(k);k=(k+1)%n
  if not chain:continue
  A=idmap[a];B=idmap[b];owner=[i for i,q in enumerate(F0)if A in q and B in q];assert len(owner)==1,(name,a,b,owner)
  i=owner[0];tip=next(x for x in F0[i]if x not in (A,B));F0.pop(i);row=[A]
  for k in chain:
   assert k not in idmap;idmap[k]=len(vv);vv.append(poly[k].copy());row.append(idmap[k]);retri+=1
  row.append(B)
  F0.extend((a,b,tip)for a,b in zip(row,row[1:]))
 assert len(idmap)==n
 used=sorted({i for t in F0 for i in t});assert set(idmap.values())<=set(used),'Artist seam vertex unused after triangulation';remap={i:j for j,i in enumerate(used)};vv=[vv[i]for i in used];F0=[tuple(remap[i]for i in q)for q in F0];idmap={k:remap[v]for k,v in idmap.items()}
 edges=[(i,(i+1)%n)for i in range(n)]
 # Source polygon orientation from actual CDT, explicitly desired material
 # orientation in arranged pose; artist pattern remains nondegenerate.
 F=[]
 for q in F0:
  center=sum((vv[i]for i in q),Vector((0,0)))/3
  assert inside(center.x,center.y)
  area=(vv[q[1]]-vv[q[0]]).cross(vv[q[2]]-vv[q[0]]) if False else (vv[q[1]].x-vv[q[0]].x)*(vv[q[2]].y-vv[q[0]].y)-(vv[q[1]].y-vv[q[0]].y)*(vv[q[2]].x-vv[q[0]].x)
  assert abs(area)>1e-9,(name,tuple(q),area,[list(vv[i])for i in q],[ov[i]for i in q])
  desired=area<0 if flip else area>0;F.append(tuple(q)if desired else tuple(reversed(q)))
 boundary_actual=Counter(tuple(sorted((a,b)))for q in F for a,b in zip(q,q[1:]+q[:1]))
 assert all(boundary_actual[tuple(sorted((idmap[a],idmap[b])))]==1 for a,b in edges),'CDT changed declared boundary'
 seam=[]
 for seg,name_id,side_id,reverse in path_defs:
  row=[idmap[i]for i in mapping[seg]]
  if reverse:row=rev(row)
  seam.append({'id':name_id,'side':side_id,'vertices':row})
 data={'name':name,'flat':[Vector((q.x,q.y,0))for q in vv],'faces':F,'seams':seam,'arranged':[arranger(q)for q in vv],'orientation_flip_for_world':flip,'boundary_count':n,'cdt_boundary_sliver_retriangulations':retri,'bounds_xy':[lo,hi]}
 pieces[name]=data;return data
# Artist's 3D staging guides, not a cloth fit solved from body. Explicit
# loose front/back drape curve and broad shoulder/waist volume; physical
# solver/preflight decides whether arranged pieces are admissible.
def interp(rows,t):
 for (a,x),(b,y) in zip(rows,rows[1:]):
  if t<=b:return x+(y-x)*max(0,min(1,(t-a)/(b-a)))
 return rows[-1][1]
DEPTH_FRONT=[(0,.095),(.08,.10),(.205,.125),(.285,.105),(.345,.068),(.375,.05)]
DEPTH_BACK=[(0,.087),(.08,.09),(.205,.100),(.285,.09),(.345,.064),(.375,.05)]
WIDTH=[(0,.16),(.082,.158),(.15,.176),(.205,.19),(.285,.208),(.375,.218)]
def torso_world(q,sgn,front):
 x,y=q;w=interp(WIDTH,y);rad=max(0,min(1,abs(x)/w));bubble=math.sqrt(max(0,1-rad*rad));depth=interp(DEPTH_FRONT if front else DEPTH_BACK,y);yworld=(-1 if front else 1)*(.010+(depth-.010)*bubble)
 return Vector((sgn*(x+(.009 if front else 0)),yworld,1.005+y))
for sgn,suf in [(1,'L'),(-1,'R')]:
 for isfront in (True,False):
  name=('Front_'if isfront else 'Back_')+suf;arm=arm_front if isfront else arm_back;neck=rev(neck_front)if isfront else neck_back;center=rev(center_front)if isfront else rev(center_back)
  seg=[('hem',hem),('side',side),('armhole',arm),('shoulder',shoulder),('neck',neck),('center',center)]
  paths=[('side','Side_'+suf,'A'if isfront else 'B',False),('armhole',('ArmholeFront_'if isfront else 'ArmholeBack_')+suf,'A',False),('shoulder','Shoulder_'+suf,'A'if isfront else 'B',False),('neck',('NeckFront_'if isfront else 'NeckBack_')+suf,'A',isfront)]
  paths.append(('center','Placket_'+suf if isfront else 'BackCenter','A'if isfront or sgn>0 else 'B',True))
  add_panel(name,seg,paths,lambda q,s=sgn,f=isfront:torso_world(q,s,f),flip=(sgn<0 if isfront else sgn>0))
# Independent flat sleeve cap: rigid 2D rotations/reflections of the
# authored armhole edge chains to exact matched sewing lengths, not
# body surface contour/circumference. Equal underarm side seams.
def sleeve_cap(path,sgn):
 a=path[-1];b=path[0];u=(b-a).normalized();v=Vector((-u.y,u.x));angle=math.radians(30);dst=Vector((sgn*math.cos(angle),-math.sin(angle)));perp=Vector((-dst.y,dst.x));P=[]
 for p in path:
  d=p-a;P.append(Vector((0,.213))+dst*d.dot(u)+perp*d.dot(v)*(1 if sgn>0 else -1))
 return P
capF=sleeve_cap(arm_front,-1);capB=sleeve_cap(arm_back,1);assert eq(capF[-1],capB[-1]);lf=capF[0];rb=capB[0]
def cuff_end(a):
 dx=-math.copysign(.012,a.x);dy=-math.sqrt(.113*.113-dx*dx);return a+Vector((dx,dy))
lc=cuff_end(lf);rc=cuff_end(rb);sleft=densify([lc,lf],n_fixed=6);sright=densify([rb,rc],n_fixed=6);cuff=densify([rc,lc],h=.019)
for sgn,suf in [(1,'L'),(-1,'R')]:
 name='Sleeve_'+suf;seg=[('underA',sleft),('capfront',capF),('capback',rev(capB)),('underB',sright),('cuff',cuff)]
 paths=[('underA','SleeveUnderarm_'+suf,'A',False),('capfront','ArmholeFront_'+suf,'B',False),('capback','ArmholeBack_'+suf,'B',True),('underB','SleeveUnderarm_'+suf,'B',True)]
 arm=rig.data.bones['Fate_UpperArm.'+suf];axis=(arm.tail_local-arm.head_local).normalized();outward=Vector((sgn*-axis.z,0,abs(axis.x))).normalized();front=Vector((0,-1,0));xmin=min(lf.x,lc.x);xmax=max(rb.x,rc.x);ylo=min(lc.y,rc.y);yhi=.213
 def sleeve_world(q,s=sgn,b=arm,u=outward,f=front):
  x,y=q;theta=(x-xmin)/(xmax-xmin)*2*math.pi;t=.05+.58*max(0,min(1,(yhi-y)/(yhi-ylo)));center=b.head_local.lerp(b.tail_local,t)+Vector((s*.012,0,0));radius=.052+.003*math.cos(theta);direction=-u*math.cos(theta)+f*math.sin(theta)
  # Free underarm skirt seam starts slightly separated; explicit seams
  # later pull, no copying source skin surface or actual C geometry.
  return center+direction*radius
 add_panel(name,seg,paths,sleeve_world,flip=sgn<0,grid=.020)
# Button placket is a distinct independent flat piece with matched two
# long seam sides and visible narrow front center; no floating bow.
height=Vfront[1];leftP=densify([(-.009,0),(-.009,height)],n_fixed=len(center_front)-1);rightP=densify([(.009,height),(.009,0)],n_fixed=len(center_front)-1);topP=densify([(-.009,height),(.009,height)],n_fixed=2);bottomP=densify([(.009,0),(-.009,0)],n_fixed=2)
add_panel('Front_Placket',[('L',leftP),('top',topP),('R',rightP),('bottom',bottomP)],[('L','Placket_R','B',False),('R','Placket_L','B',True)],lambda q:Vector((q.x,-interp(DEPTH_FRONT,q.y)-.003,1.005+q.y)),flip=False,grid=.009)
# Two original pointed lapel/collar flat pieces. Inner seam lengths
# exact concatenated front and back artist neckline curves; broad
# pointed leaf outer edge with separate back collar seam.
def lengths(path):
 L=[0.]
 for a,b in zip(path,path[1:]):L.append(L[-1]+(b-a).length)
 return L
Lf=lengths(neck_front);Lb=lengths(neck_back);front_len=Lf[-1];total=Lf[-1]+Lb[-1]
inF=[Vector((t,0))for t in Lf];inB=[Vector((front_len+t,0))for t in Lb];backEdge=densify([(total,0),(total,.026)],n_fixed=2)
outer=densify([(total,.026),(.15,.035),(.085,.050),(.032,.071),(0,0)],h=.016)
for sgn,suf in [(1,'L'),(-1,'R')]:
 Fw=[torso_world(q,sgn,True)for q in neck_front];Bw=[torso_world(q,sgn,False)for q in neck_back];P=Fw+Bw[1:];L=Lf+[front_len+t for t in Lb[1:]]
 def collar_world(q,sign=sgn,points=P,L=L):
  x,y=q;x=max(0,min(total,x))
  for k,(a,b) in enumerate(zip(L,L[1:])):
   if x<=b+1e-7:
    p=points[k].lerp(points[k+1],max(0,min(1,(x-a)/(b-a))));break
  else:p=points[-1]
  back=x>front_len;direction=Vector((sign*.61,.35 if back else -.41,-.67)).normalized();lift=Vector((0,.015 if back else -.015,.008));p+=lift*y/.071+direction*y + Vector((0,.003 if back else -.003,.004))
  return p
 add_panel('Collar_'+suf,[('front',inF),('back',inB),('join',backEdge),('outer',outer)],[('front','NeckFront_'+suf,'B',False),('back','NeckBack_'+suf,'B',False),('join','CollarBack','A'if sgn>0 else 'B',False)],collar_world,flip=sgn<0,grid=.013)
# Actual artist module registration, separate independent panel objects.
# Flat layout object transforms offset pieces into a usable drafting table;
# arranged shape keys compensate transform and place original manual art.
assert len(pieces)==9
cursor=0.;row_y=0.;row_h=0.;objects=[];all_paths={};layout=[]
def choose(o):
 for q in sc.objects:q.select_set(q==o)
 bpy.context.view_layer.objects.active=o
for name,data in pieces.items():
 P=data['flat'];lo=(min(v.x for v in P),min(v.y for v in P));hi=(max(v.x for v in P),max(v.y for v in P));w=hi[0]-lo[0];h=hi[1]-lo[1]
 if cursor+w>1.3:cursor=0;row_y+=row_h+.09;row_h=0.
 location=Vector((cursor-lo[0],row_y-lo[1],0));cursor+=w+.07;row_h=max(row_h,h);layout.append({'panel':name,'layout_offset_xyz_m':list(location),'flat_bounds_m':[list(lo),list(hi)]})
 mesh=bpy.data.meshes.new(name+' independent 2D artist pattern');mesh.from_pydata(P,[],data['faces']);mesh.update();o=bpy.data.objects.new(name,mesh);sc.collection.objects.link(o);o.location=location;choose(o);st.panel_id=name
 assert bpy.ops.fate_garment.capture_panel()=={'FINISHED'};key=o.data.shape_keys.key_blocks[m.ARR]
 for i,v in enumerate(data['arranged']):key.data[i].co=v-location
 for row in data['seams']:
  choose(o);st.seam_id=row['id'];st.seam_side=row['side'];bpy.ops.object.mode_set(mode='EDIT');bm=bmesh.from_edit_mesh(o.data);bm.verts.ensure_lookup_table();bm.select_mode={'VERT'}
  for x in bm.verts:x.select_set(False)
  for e in bm.edges:e.select_set(False)
  bm.select_history.clear();path=row['vertices'];E={tuple(sorted((a,b)))for a,b in zip(path,path[1:])}
  for e in bm.edges:
   if tuple(sorted(v.index for v in e.verts))in E:e.select_set(True)
  bm.select_history.add(bm.verts[path[0]]);bmesh.update_edit_mesh(o.data)
  assert bpy.ops.fate_garment.capture_seam_path()=={'FINISHED'};bpy.ops.object.mode_set(mode='OBJECT')
  actual=m.source_paths(o)[row['id']+':'+row['side']]['ordered_vertices'];assert actual==path
 assert bpy.ops.fate_garment.edit_state(state='ARR')=={'FINISHED'}
 o['ArtistPatternIntent']='Everyday mature open-collar button-front blouse sample; independent flat design, no accepted art';objects.append(o)
 # Only source artist geometry not body skin or private texture included.
 mat=bpy.data.materials.new('Pattern guide '+name);mat.diffuse_color=(*({'Front':(.75,.86,.93),'Back':(.78,.88,.79),'Sleeve':(.90,.80,.68),'Collar':(.95,.88,.71)}.get(name.split('_')[0],(.92,.92,.92))),1);mesh.materials.append(mat)
 # Independent per-piece metric seam proof before actual arrangement.
 f,a,t,poly,bd=m.raw_arrays(o)
 for row in data['seams']:all_paths.setdefault(row['id'],{})[row['side']]={'panel':name,'path':row['vertices'],'flat_edge_lengths_m':[(f[i]-f[j]).length for i,j in zip(row['vertices'],row['vertices'][1:])]}
# Exact artist seam metric mapping independent of C and current fit.
seam_checks=[]
for name,sides in sorted(all_paths.items()):
 assert set(sides)=={'A','B'};A=sides['A'];B=sides['B'];assert len(A['path'])==len(B['path'])
 err=max(abs(a-b)for a,b in zip(A['flat_edge_lengths_m'],B['flat_edge_lengths_m']));assert err<1e-6
 seam_checks.append({'id':name,'A':A,'B':B,'max_length_mismatch_m':err})
# Recipe original independent patterns and source arrangement, no original
# body vertices/images in portable source file.
recipe={'kind':'independent_artist_reference_open_collar_blouse_pattern_sample','source_body_snapshot_sha256':body_hash,'source_body_private_sha256':source,'artist_intent':'mature everyday button-front open pointed collar blouse, no vest/bow; independent front/back/sleeves/collar/placket, not user reference reconstruction','flat_piece_count':len(pieces),'pieces':{n:{'flat_xyz_m':[list(v)for v in d['flat']],'arranged_world_xyz_m':[list(v)for v in d['arranged']],'faces':d['faces'],'seams':d['seams'],'boundary_count':d['boundary_count'],'cdt_boundary_sliver_retriangulations':d['cdt_boundary_sliver_retriangulations']}for n,d in pieces.items()},'actual_artist_tool_recorded_seams':seam_checks,'flat_layout':layout,'native_cage_signed':False,'runtime_accepted':False,'visual_accepted':False}
(out/'artist-everyday-blouse-pattern-source.json').write_text(json.dumps(recipe,indent=2)+'\n')
# Portable pattern-only independent source, explicit flat state for
# opening with no original body/collider or input path. Artist may toggle
# Arrange on each piece, inspect/edit keys and choose actual body later.
for o in objects:m.switch_key(o,m.FLAT)
st.collider=None;st.output_dir='';st.review_pattern_path='';st.review_receipt_path='';sc['fate_artist_pattern_sample_only']=True;sc['FatePatternNoProductionArt']=True
bpy.data.libraries.write(str(out/'Fate-reference-blouse-pattern-only.blend'),{sc},compress=True,fake_user=True)
# Private original body initial arrangement review: actual source tool
# preflight and strict geometry; do not simulate if starting fit invalid.
for o in objects:m.switch_key(o,m.ARR)
cm=bpy.data.meshes.new('Actual original neutral body collider for private pattern fit');cm.from_pydata(bp,[],bt);cm.update();collider=bpy.data.objects.new('Original_Body_Collider_Private',cm);sc.collection.objects.link(collider);st.collider=collider
for o in sc.objects:o.select_set(o in objects)
bpy.context.view_layer.objects.active=objects[0];bpy.context.view_layer.update()
# Independently measure actual preflight contacts and orientation before
# using tool; if initial pattern touches body, preserve concrete evidence.
arr=[];faces=[];facepanel=[];pn={};offsets={};tree=BVHTree.FromPolygons(bp,bt,all_triangles=True,epsilon=0)
for o in objects:
 f,a,t,poly,bd=m.raw_arrays(o);off=len(arr);offsets[o[m.TAG]]=off;arr.extend(a);faces.extend(tuple(off+i for i in q)for q in t);facepanel.extend([o[m.TAG]]*len(t))
pairs=[];union=list(range(len(arr)))
def root(i):
 while union[i]!=i:union[i]=union[union[i]];i=union[i]
 return i
for ss in seam_checks:
 A,B=ss['A'],ss['B'];aa=[offsets[A['panel']]+i for i in A['path']];bb=[offsets[B['panel']]+i for i in B['path']]
 for a,b in zip(aa,bb):pairs.append((a,b));union[root(a)]=root(b)
union=[root(i)for i in range(len(arr))];T,raw,declared,other=m.raw_self(arr,faces,union);cross=T.overlap(tree);panel_contact=Counter(facepanel[i]for i,j in cross)
gap=max((arr[a]-arr[b]).length for a,b in pairs)
actual_doc=None;preflight_error=None
try:actual_doc,cc,tt=m.collect(objects,collider,bpy.context.evaluated_depsgraph_get(),60)
except m.GuardError as e:preflight_error=str(e)
receipt={'scope':'actual 0.4 Garment Studio original independent artist pattern sample with explicit matched boundary paths; private actual neutral source body initial arrangement; no accepted clothing/model','pattern_source_sha256':sha(out/'artist-everyday-blouse-pattern-source.json'),'portable_pattern_only_sha256':sha(out/'Fate-reference-blouse-pattern-only.blend'),'actual_panel_count':len(pieces),'actual_vertices':len(arr),'actual_triangles':len(faces),'actual_seam_paths':len(seam_checks),'actual_stitches':len(pairs),'max_flat_seam_edge_mismatch_m':max(x['max_length_mismatch_m']for x in seam_checks),'actual_initial_arranged_gap_max_m':gap,'actual_initial_body_pairs':len(cross),'actual_initial_body_contact_by_panel':dict(panel_contact),'actual_initial_raw_self_pairs':raw,'actual_initial_declared_same_seam_pairs':declared,'actual_initial_nonseam_self_pairs':other,'actual_tool_preflight_pass':actual_doc is not None,'actual_tool_preflight_error':preflight_error,'actual_sequential_sewing_bake_performed':False,'native_cage_signed':False,'runtime_accepted':False,'visual_accepted':False}
# Preserve actual editable private staged pattern; source body untouched.
bpy.data.libraries.write(str(out/'private-reference-blouse-arranged-pattern.blend'),{sc},compress=True,fake_user=True)
# If valid actual setup, stage through the real module and measure finite
# actual local sewing; do not sign or claim dynamic visual acceptance.
if actual_doc is not None:
 draft=m.stage(actual_doc,cc,tt);bpy.context.window.scene=draft;proof=m.simulate(draft,bpy.context);(out/'actual-artist-example-sewing-proof.json').write_text(json.dumps(proof,indent=2)+'\n');receipt['actual_sequential_sewing_bake_performed']=True;receipt['actual_source_contact_and_seam_gate_pass']=proof['source_contact_and_seam_gate_pass'];receipt['actual_sewing_proof_sha256']=sha(out/'actual-artist-example-sewing-proof.json');bpy.data.libraries.write(str(out/'private-actual-artist-example-sewing-draft.blend'),{draft},compress=True,fake_user=True)
(out/'actual-artist-pattern-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');assert sha(bpy.data.filepath)==source
print('DONE ACTUAL PATTERN EXAMPLE',json.dumps(receipt,indent=2))
