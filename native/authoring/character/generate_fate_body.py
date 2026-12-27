"""Build an original articulated Fate adult anime base body.

Consumes ONLY our own head .blend from generate_fate_head.py (no imported
character, model weights, rig or textures). Continuous torso/shoulder/arm/
pelvis/leg topology with shared boundary vertices. Neutral fitted maquette
surface for character-creator test, not finished anatomy or clothing art.
"""
import bpy,bmesh,math,sys,json,hashlib
from pathlib import Path
from mathutils import Vector
from math import pi,sin,cos,atan2
args=sys.argv[sys.argv.index('--')+1:];assert len(args)==2
src=Path(args[0]);out=Path(args[1]);out.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(src))
rig=bpy.data.objects['Fate_HeadRig_v01']
N=48
# z, halfwidth, front/rear depth, horizontal center depth. Adult proportions
# (neutral stylized 7.35-head-tall template).
P=[
 (.895,.158,.077,.079,.006),(.922,.169,.085,.083,.006),
 (.965,.161,.087,.080,.004),(1.005,.138,.075,.069,.003),
 (1.055,.114,.065,.060,.001),(1.105,.116,.069,.063,.0),
 (1.155,.132,.077,.067,-.002),(1.225,.147,.085,.071,-.003),
 (1.275,.156,.078,.070,.001),(1.315,.164,.074,.066,.003),
 (1.365,.153,.058,.054,.004),(1.395,.095,.043,.042,.007),
 (1.425,.037,.034,.033,.012)]
v=[];f=[];weights=[];semantic={}
def append(p,w,group=None):
 i=len(v);v.append(tuple(p));weights.append(dict(w))
 if group:semantic.setdefault(group,[]).append(i)
 return i
def blend(a,b,t):return {a:1-t,b:t}
def torso_w(z):
 if z<=1.005:return {'Fate_Pelvis':1}
 if z<1.12:return blend('Fate_Pelvis','Fate_Spine', (z-1.005)/.115)
 if z<1.25:return blend('Fate_Spine','Fate_Chest',(z-1.12)/.13)
 return {'Fate_Chest':1}
def ix(i,j):return i*N+j%N
for i,(z,w,fr,back,yc) in enumerate(P):
 for j in range(N):
  th=j*2*pi/N;c=cos(th);x=w*sin(th);y=yc-(fr if c>=0 else back)*c
  append((x*(1-.075*max(0,1-abs(z-1.24)/.09)*abs(sin(th))**8),y,z),torso_w(z),'Waist' if i==4 else 'Hip' if i==1 else 'Chest' if i==8 else 'NeckRing' if i==12 else None)
# Upper arm apertures at sides, with shared original torso indices.
arm_lo,arm_hi=8,10
arms={}
for s,j0,j1 in [(1,9,15),(-1,33,39)]:
 loop=[(arm_lo,j) for j in range(j0,j1+1)]+[(i,j1) for i in range(arm_lo+1,arm_hi+1)]+[(arm_hi,j) for j in range(j1-1,j0-1,-1)]+[(i,j0) for i in range(arm_hi-1,arm_lo,-1)]
 center=Vector((s*.179,0,1.326));axis=Vector((s*.53,0,-.848));axis.normalize();u=Vector((0,s,0));vv=Vector((s*.848,0,.53));vv.normalize()
 ring=[];angles=[]
 for i,j in loop:
  a=atan2(2*(i-arm_lo)/(arm_hi-arm_lo)-1,2*(j-j0)/(j1-j0)-1)
  index=ix(i,j);v[index]=tuple(center+u*.044*cos(a)+vv*.046*sin(a))
  suffix='.L' if s>0 else '.R';weights[index]=blend('Fate_Chest','Fate_UpperArm'+suffix,.52)
  semantic.setdefault('ShoulderRing'+suffix,[]).append(index);ring.append(index);angles.append(a)
 arms[s]=(ring,angles)
for i in range(len(P)-1):
 for j in range(N):
  if arm_lo<=i<arm_hi and (9<=j<15 or 33<=j<39):continue
  f.append((ix(i,j),ix(i,j+1),ix(i+1,j+1),ix(i+1,j)))
# top body neck connection closed cap (head/neck source owns separate skin)
top=append((0,.012,1.429),{'Fate_Neck':1})
for j in range(N):f.append((ix(len(P)-1,j),ix(len(P)-1,j+1),top));weights[ix(len(P)-1,j)]={'Fate_Neck':1}
def connect(a,b,flip=False):
 assert len(a)==len(b);n=len(a)
 for j in range(n):
  q=(a[j],a[(j+1)%n],b[(j+1)%n],b[j]);f.append(q[::-1] if flip else q)
# Original crotch seam; both legs share this boundary, deriving full body
# torso/leg split without separate floating cylinders.
seam=[]
for k in range(1,8):
 t=k/8;y=(.006+.079)*(1-t)+(.006-.077)*t
 seam.append(append((0,y,.855+.040*abs(2*t-1)),{'Fate_Pelvis':1},'CrotchSeam'))
legs={1:list(range(0,25))+seam,-1:list(range(24,48))+[0]+seam[::-1]}
bones=[]
for s,ring in legs.items():
 suff='.L' if s>0 else '.R';hip=(s*.083,0,.91);knee=(s*.088,-.003,.51);ankle=(s*.103,.001,.092);toe=(s*.103,-.105,.038)
 bones.extend([(f'Fate_Thigh{suff}',hip,knee,'Fate_Pelvis'),(f'Fate_Shin{suff}',knee,ankle,f'Fate_Thigh{suff}'),(f'Fate_Foot{suff}',ankle,toe,f'Fate_Shin{suff}')])
 centerx=s*.083;angles=[atan2((v[i][0]-centerx)/.083,-(v[i][1]-.006)/.08) for i in ring]
 prev=ring
 profiles=[(.835,.077,.069,.001),(.765,.074,.066,-.001),(.685,.061,.052,-.002),(.59,.046,.041,-.001),(.515,.039,.037,-.003),(.49,.037,.034,-.003),(.405,.044,.041,.001),(.315,.040,.037,.003),(.22,.031,.028,.001),(.125,.024,.024,.001),(.085,.025,.032,-.010),(.050,.039,.075,-.038),(.022,.039,.082,-.043)]
 for z,rx,ry,yc in profiles:
  cx=s*(.083+.020*(.895-z)/.873)
  if z>.56:w={'Fate_Thigh'+suff:1}
  elif z>=.46:w=blend('Fate_Thigh'+suff,'Fate_Shin'+suff,(.56-z)/.10)
  elif z>.14:w={'Fate_Shin'+suff:1}
  elif z>=.08:w=blend('Fate_Shin'+suff,'Fate_Foot'+suff,(.14-z)/.06)
  else:w={'Fate_Foot'+suff:1}
  new=[append((cx+rx*sin(a),yc-ry*cos(a),z),w,'KneeRing'+suff if z==.515 else 'AnkleRing'+suff if z==.085 else None) for a in angles]
  connect(prev,new);prev=new
 last=append((s*.103,-.05,.020),{'Fate_Foot'+suff:1})
 for j in range(len(prev)):f.append((prev[j],prev[(j+1)%len(prev)],last))
# Arms continuous at shoulder. Parametric rings follow original bone axes and
# include dedicated elbow/wrist deformation rings.
for s,(ring,angles) in arms.items():
 suff='.L' if s>0 else '.R'
 shoulder=(s*.159,0,1.326);elbow=(s*.294,-.005,1.075);wrist=(s*.419,-.011,.846);end=(s*.464,-.012,.766)
 bones.extend([(f'Fate_UpperArm{suff}',shoulder,elbow,'Fate_Chest'),(f'Fate_ForeArm{suff}',elbow,wrist,f'Fate_UpperArm{suff}'),(f'Fate_Hand{suff}',wrist,end,f'Fate_ForeArm{suff}')])
 axis=(Vector(elbow)-Vector(shoulder)).normalized();u=Vector((0,s,0));vv=Vector((s*-axis.z,0,abs(axis.x))).normalized()
 def point(a,b,t):return Vector(a).lerp(Vector(b),t)
 profiles=[]
 for t,rx,ry in [(.22,.040,.038),(.38,.041,.037),(.58,.039,.036),(.83,.032,.031),(.96,.030,.030)]:
  c=point(shoulder,elbow,t)+Vector((s*.009*max(0,1-t/.65),0,0))
  w=blend('Fate_Chest','Fate_UpperArm'+suff,min(1,.58+t*1.15))
  profiles.append((c,rx,ry,w,None))
 profiles.append((Vector(elbow),.030,.029,blend('Fate_UpperArm'+suff,'Fate_ForeArm'+suff,.5),'ElbowRing'+suff))
 for t,rx,ry in [(.11,.032,.031),(.34,.034,.033),(.56,.029,.028),(.82,.023,.025)]:
  profiles.append((point(elbow,wrist,t),rx,ry,{'Fate_ForeArm'+suff:1},None))
 profiles.append((Vector(wrist),.019,.022,blend('Fate_ForeArm'+suff,'Fate_Hand'+suff,.5),'WristRing'+suff))
 # Transition to a single continuous palm and all five fingers. A palm
 # cross-section is a rectangular 4-column / 4-depth grid boundary (16
 # vertices). Each finger shares its root boundary with its neighbors.
 # Thumb occupies an actual side aperture rather than an overlapping shell.
 prev=ring
 for c,rx,ry,w,group in profiles:
  new=[append(c+u*rx*cos(a)+vv*ry*sin(a),w,group) for a in angles];connect(prev,new);prev=new
 grid_boundary=[(col,row) for col in range(5) for row in range(5) if col in (0,4) or row in (0,4)]
 def ga(col,row):return atan2((col-2)/2,(row-2)/2)
 # Ordered boundary starts at negative depth / negative width, same as
 # shoulder ring. Sort angles rather than assuming uniform subdivisions.
 grid_boundary.sort(key=lambda cr:ga(*cr))
 assert len(grid_boundary)==len(prev)==16
 def palm_ring(t,width,depth,all_points=False):
  c=point(wrist,end,t)
  return {(col,row):append(c+vv*((col-2)*width/2)+u*((row-2)*depth/2),{'Fate_Hand'+suff:1},
          'PalmFingerRoot'+suff if all_points else None)
          for col,row in ([(i,j) for i in range(5) for j in range(5)] if all_points else grid_boundary)}
 proximal=palm_ring(.29,.026,.016)
 distal=palm_ring(.78,.032,.013)
 knuckle=palm_ring(1.,.032,.011,True)
 connect(prev,[proximal[k] for k in grid_boundary])
 # Remove two adjacent side quads between proximal and distal rings,
 # forming a six-vertex thumb socket, with original boundary indices.
 thumb_edges=[((0,1),(0,2)),((0,2),(0,3))]
 omitted={frozenset(e) for e in thumb_edges}
 for i,k in enumerate(grid_boundary):
  nk=grid_boundary[(i+1)%16]
  if frozenset((k,nk)) not in omitted:
   f.append((proximal[k],proximal[nk],distal[nk],distal[k]))
 connect([distal[k] for k in grid_boundary],[knuckle[k] for k in grid_boundary])
 thumb_ring=[proximal[(0,1)],proximal[(0,2)],proximal[(0,3)],distal[(0,3)],distal[(0,2)],distal[(0,1)]]
 def articulated_digit(label,root,start,direction,length,radius):
  direction=direction.normalized()
  mid=start+direction*length*.55;tip=start+direction*length
  b1=f'Fate_{label}1{suff}';b2=f'Fate_{label}2{suff}'
  bones.extend([(b1,tuple(start),tuple(mid),f'Fate_Hand{suff}'),(b2,tuple(mid),tuple(tip),b1)])
  # Derive correspondence of each root index from projected position;
  # maintain the shared boundary order through the digit.
  side=u;other=direction.cross(side).normalized()
  ctr=sum((Vector(v[i]) for i in root),Vector())/len(root)
  aa=[atan2((Vector(v[i])-ctr).dot(other),(Vector(v[i])-ctr).dot(side)) for i in root]
  last=root
  if label=='Thumb':
   for i in root:weights[i]=blend('Fate_Hand'+suff,b1,.15)
  for t,fac in ([(.28,.96),(.40,.92),(.48,.87),(.56,.84),(.72,.77),(.90,.55)] if label=='Thumb' else [(.15,1),(.30,.95),(.48,.87),(.56,.84),(.72,.77),(.90,.55)]):
   c=start+direction*length*t
   w=blend('Fate_Hand'+suff,b1,.45 if label=='Thumb' else .75) if t in (.15,.28) else blend('Fate_Hand'+suff,b1,.85) if label=='Thumb' and t==.40 else {b1:1} if t<.43 else blend(b1,b2,.5) if t<.6 else {b2:1}
   new=[append(c+side*cos(a)*radius*fac+other*sin(a)*radius*fac,w,'DigitJoint_'+label+suff if t==.56 else None) for a in aa]
   connect(last,new);last=new
  cap=append(tip,{b2:1})
  for j in range(len(last)):f.append((last[j],last[(j+1)%len(last)],cap))
 for fi,(label,length,radius) in enumerate([('Index',.061,.0068),('Middle',.071,.0070),('Ring',.065,.0066),('Little',.049,.0060)]):
  a,b=fi,fi+1
  # 10-vertex root; shared interior columns are the web seam.
  loop=[(a,0),(b,0)]+[(b,r) for r in range(1,5)]+[(a,4)]+[(a,r) for r in range(3,0,-1)]
  root=[knuckle[k] for k in loop]
  start=Vector(end)+vv*((fi-1.5)*.016)
  direction=(axis+vv*((fi-1.5)*.065)).normalized()
  articulated_digit(label,root,start,direction,length,radius)
 thumb_start=sum((Vector(v[i]) for i in thumb_ring),Vector())/len(thumb_ring)
 articulated_digit('Thumb',thumb_ring,thumb_start,(axis*.46-vv*.89).normalized(),.055,.007)
# Delete unused hole interior vertices and preserve semantic IDs via remap.
used=sorted({i for q in f for i in q});remap={old:i for i,old in enumerate(used)}
v=[v[i] for i in used];weights=[weights[i] for i in used];f=[tuple(remap[i] for i in q) for q in f];semantic={k:[remap[i] for i in a if i in remap] for k,a in semantic.items()}
from collections import Counter
edges=Counter(tuple(sorted((a,b))) for q in f for a,b in zip(q,q[1:]+q[:1]))
assert all(n==2 for n in edges.values()),{n:sum(v==n for v in edges.values()) for n in set(edges.values())}
# Add standardized original skeleton without reusing any imported rig.
bpy.ops.object.select_all(action='DESELECT');rig.select_set(True);bpy.context.view_layer.objects.active=rig;bpy.ops.object.mode_set(mode='EDIT')
arm=rig.data.edit_bones
for name,h,t,parent in [('Fate_Pelvis',(0,0,.895),(0,0,1.005),'Fate_Root'),('Fate_Spine',(0,0,1.005),(0,0,1.18),'Fate_Pelvis'),('Fate_Chest',(0,0,1.18),(0,0,1.35),'Fate_Spine')]+bones:
 b=arm.new(name);b.head=h;b.tail=t;b.parent=arm[parent]
arm['Fate_Neck'].parent=arm['Fate_Chest']
bpy.ops.object.mode_set(mode='OBJECT')
mat=bpy.data.materials.new('Fate_BaseBody_Neutral');mat.diffuse_color=(.18,.27,.38,1);mat.use_nodes=True;mat.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=mat.diffuse_color
def build(name,vert,faces,w):
 data=bpy.data.meshes.new(name);data.from_pydata(vert,[],faces);data.update();o=bpy.data.objects.new(name,data);bpy.context.collection.objects.link(o);data.materials.append(mat)
 for p in data.polygons:p.use_smooth=True
 bm=bmesh.new();bm.from_mesh(data);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(data);bm.free()
 groups={}
 for i,weights in enumerate(w):
  assert abs(sum(weights.values())-1)<1e-6
  for bone,value in weights.items():
   if value<=0:continue
   if bone not in groups:groups[bone]=o.vertex_groups.new(name=bone)
   groups[bone].add([i],value,'REPLACE')
 mod=o.modifiers.new('Fate standardized skin','ARMATURE');mod.object=rig;o.parent=rig;return o
body=build('Fate_BaseBody_v01',v,f,weights)
for k,ids in semantic.items():
 if ids:body.vertex_groups.new(name='SEM_'+k).add(ids,1,'REPLACE')
body['asset_origin']='Fate original continuous body topology; original own head source';body['template_revision']='FATE_BODY_V02'
# Editable original body targets are authored here, but existing runtime
# face-only identity guard must NOT expose them as accepted identity controls
# until body/garment refitting is implemented. Use non-FATE_ID_ prefix.
basis=body.shape_key_add(name='Basis')
for name,kind in [('FATE_BODY_DRAFT_Waist','waist'),('FATE_BODY_DRAFT_Shoulder','shoulder'),('FATE_BODY_DRAFT_LegBuild','leg')]:
 k=body.shape_key_add(name=name)
 for i,(x,y,z) in enumerate(v):
  if kind=='waist':
   torso=sum(w for bone,w in weights[i].items() if bone in ('Fate_Pelvis','Fate_Spine','Fate_Chest'));a=max(0,1-((z-1.055)/.15)**2)**2*torso;k.data[i].co.x=x*(1+.12*a)
  elif kind=='shoulder':a=max(0,1-((z-1.31)/.12)**2)**2;k.data[i].co.x=x*(1+.08*a)
  else:
   leg=sum(w for bone,w in weights[i].items() if bone.startswith(('Fate_Thigh','Fate_Shin')) or bone=='Fate_Pelvis');a=max(0,1-((z-.70)/.19)**2)**2*leg;cx=.09*(1 if x>0 else -1);k.data[i].co.x=x+(x-cx)*.14*a
 k.value=0;k.slider_min=0;k.slider_max=1
proof={'origin':'Fate original only; continuous torso arm pelvis leg palm digit mesh','body_vertices':len(v),'body_faces':len(f),'body_open_or_nonmanifold_edges':sum(n!=2 for n in edges.values()),'standalone_finger_components':0,'bones':[b.name for b in rig.data.bones],'semantic_groups':{k:len(a) for k,a in semantic.items()},'body_shape_drafts_not_runtime_accepted':True,'hand_seam_integrated':True,'clothing_fit_pending':True,'art_accepted':False}
bpy.ops.wm.save_as_mainfile(filepath=str(out/'fate-original-body-v01.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'fate-original-body-v01.glb'),export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=False)
proof['glb_sha256']=hashlib.sha256((out/'fate-original-body-v01.glb').read_bytes()).hexdigest()
(out/'topology-body-receipt.json').write_text(json.dumps(proof,indent=2));print(json.dumps(proof,indent=2))
