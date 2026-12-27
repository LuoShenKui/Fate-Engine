"""Fate-owned anime head authoring v0.1.

All geometry is authored below from independent anatomical cross sections and
semantic eye aperture topology. No external character mesh, textures, rig,
weights, or VRoid data are loaded. Blender is used as a DCC, not a runtime.
The emitted .blend is editable source, GLB is an original-engine test asset.
Not a final art or production-body acceptance.
"""
import bpy, math, sys, json, hashlib
from pathlib import Path
from mathutils import Vector
from math import sin,cos,pi,sqrt,exp,atan2

out = Path(sys.argv[sys.argv.index('--')+1] if '--' in sys.argv else '/tmp/fate-head')
out.mkdir(parents=True,exist_ok=True)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
bpy.context.scene.cursor.location=(0,0,0)
H=.225; Z0=1.435; N=64; ROWS=40
# Artist-editable anatomical cross sections: vertical fraction, half width,
# front depth and rear depth, all in metres. These are original measurements
# chosen for an adult anime head, not fitted to imported character vertices.
PROFILE=[
 (0,.013,.039,.018),(.025,.022,.045,.026),(.075,.038,.053,.041),
 (.15,.054,.060,.052),(.25,.070,.067,.062),(.34,.079,.070,.072),
 (.44,.085,.070,.077),(.55,.089,.071,.080),(.65,.091,.071,.081),
 (.75,.087,.068,.077),(.84,.076,.060,.068),(.92,.058,.047,.051),
 (.97,.037,.030,.032),(1,0,0,0)]
def interp(t,c):
 for a,b in zip(PROFILE,PROFILE[1:]):
  if a[0]<=t<=b[0]:
   q=(t-a[0])/(b[0]-a[0]);return a[c]*(1-q)+b[c]*q
 return PROFILE[-1][c]
def surface(t,theta):
 t=max(0.,min(1.,t));w=interp(t,1); x=w*sin(theta);c=cos(theta)
 if c>=0:
  y=-interp(t,2)*c**.57
  # Shallow sockets, cheek volume, small nasal bridge, restrained lips.
  eye=exp(-((abs(x)-.041)/.028)**2-((t-.515)/.087)**2)
  nose=.011*exp(-(x/.014)**2-((t-.366)/.060)**2)+.0035*exp(-(x/.014)**2-((t-.455)/.10)**2)
  cheek=.0045*exp(-((abs(x)-.056)/.021)**2-((t-.37)/.12)**2)
  lip=.0035*exp(-(x/.024)**2-((t-.224)/.04)**2)
  y += .006*eye-nose-cheek-lip
 else:y=-interp(t,3)*c
 return (x,y,Z0+H*t)
def face_y(x,t):
 w=interp(t,1);theta=math.asin(max(-.995,min(.995,x/max(w,1e-5))))
 return surface(t,theta)[1]

def material(name,color,rough=.8):
 m=bpy.data.materials.new(name);m.diffuse_color=(*color,1);m.use_nodes=True
 p=m.node_tree.nodes.get('Principled BSDF');p.inputs['Base Color'].default_value=(*color,1);p.inputs['Roughness'].default_value=rough
 return m
skin=material('Fate_Head_Skin',(0.92,.65,.48))
white=material('Fate_Eye_Surface',(1.,1.,1.))
neck_skin=material('Fate_Neck_Skin',(0.92,.65,.48))
iris=material('Fate_Eye_Iris',(.095,.35,.42))
irisrim=material('Fate_Eye_Iris_Rim',(.035,.105,.15))
pupil=material('Fate_Eye_Pupil',(.012,.020,.032))
shine=material('Fate_Eye_Catchlight',(1.,1.,1.),.4)
ink=material('Fate_Eyelid_Ink',(.035,.022,.040))
brow=material('Fate_Brow',(.10,.054,.038))
mouthmat=material('Fate_Mouth_Ink',(.28,.082,.078))
hairmat=material('Fate_Hair_Base',(.095,.059,.035))
hairline=material('Fate_Hair_Detail',(.050,.029,.018))

# Original graphic iris atlas; one continuous skinned corneal surface, no
# floating iris/pupil disks. User-authored parameters are reusable.
size=256; eye_image=bpy.data.images.new('Fate_Eye_Original_Atlas',size,size,alpha=True)
pixels=[]
for j in range(size):
 for i in range(size):
  x=(i/(size-1)-.5)*2; z=(j/(size-1)-.5)*2
  # cool shaded upper sclera, subtly warmer lower edge
  base=(.94-.16*max(0,z),.95-.12*max(0,z),.98-.065*max(0,z))
  rr=sqrt((x/.46)**2+(z/.86)**2)
  if rr<1:
   ang=atan2(z/.86,x/.46); filament=(.5+.5*sin(28*ang+3*sin(7*ang)))*.08
   light=max(0,-z)*.34; rim=max(0,min(1,(1-rr)/.12));inner=(.06+light+filament,.24+light+filament,.30+light+filament)
   base=tuple(.025*(1-rim)+c*rim for c in inner)
   if (x/.19)**2+(z/.57)**2<1:base=(.014,.02,.038)
   if ((x+.15)/.12)**2+((z-.34)/.16)**2<1 or ((x-.17)/.047)**2+((z+.32)/.065)**2<1:base=(.995,.995,1.)
  pixels.extend((*base,1.))
eye_image.pixels.foreach_set(pixels);eye_image.pack()
tex=white.node_tree.nodes.new('ShaderNodeTexImage');tex.image=eye_image
white.node_tree.links.new(tex.outputs['Color'],white.node_tree.nodes.get('Principled BSDF').inputs['Base Color'])

def mesh(name,v,faces,m,uv=None):
 data=bpy.data.meshes.new(name);data.from_pydata(v,[],faces);data.update()
 obj=bpy.data.objects.new(name,data);bpy.context.collection.objects.link(obj);data.materials.append(m)
 for p in data.polygons:p.use_smooth=True
 if uv:
  lay=data.uv_layers.new(name='Fate_UV0')
  for p in data.polygons:
   for li in p.loop_indices:lay.data[li].uv=uv[data.loops[li].vertex_index]
 return obj

# Regular lateral/vertical structure, interior topological eye aperture
# loops on the face with shared indices, not eyeballs floating over a sphere.
verts=[];uv=[];faces=[]
def ix(i,j):return i*N+(j%N)
for i in range(ROWS):
 t=i/ROWS
 for j in range(N):
  verts.append(surface(t,2*pi*j/N));uv.append((j/N,t))
# exact 4-corner perimeter of structured eye patch then round to almond
# using same shared vertices. Keep full ear/cheek/skull adjacency.
eye_loops={}
for sign,(j0,j1) in [(1,(2,9)),(-1,(N-9,N-2))]:
 lo,hi=17,23
 loop=[(lo,j) for j in range(j0,j1+1)]+[(i,j1) for i in range(lo+1,hi+1)]+[(hi,j) for j in range(j1-1,j0-1,-1)]+[(i,j0) for i in range(hi-1,lo,-1)]
 ring=[]
 for i,j in loop:
  xx=2*(j-j0)/(j1-j0)-1
  # x direction across the negative theta patch still increases with j
  zz=2*(i-lo)/(hi-lo)-1
  angle=atan2(zz,xx);u=cos(angle);v=sin(angle)
  x=sign*.044 + .0295*u
  tz=.515 + (.066 if v>=0 else .057)*v + .012*sign*u
  y=face_y(x,tz)-.0004
  verts[ix(i,j)]=(x,y,Z0+H*tz)
  ring.append(ix(i,j))
 eye_loops[sign]=ring
for i in range(ROWS-1):
 for j in range(N):
  if 17<=i<23 and (2<=j<9 or N-9<=j<N-2):continue
  faces.append((ix(i,j),ix(i,j+1),ix(i+1,j+1),ix(i+1,j)))
# crown and chin caps. Head remains a continuous manifold except eyes.
top=len(verts);verts.append((0,0,Z0+H));uv.append((.5,1))
bottom=len(verts);verts.append((0,0,Z0-.003));uv.append((.5,0))
for j in range(N):
 faces.append((ix(ROWS-1,j),ix(ROWS-1,j+1),top))
 faces.append((ix(0,j+1),ix(0,j),bottom))
# Delete eye patch interior unused vertices deterministically, preserving IDs
# and recording semantic remap for future sculpt targets.
used=sorted({i for p in faces for i in p});remap={old:i for i,old in enumerate(used)}
verts=[verts[i] for i in used];uv=[uv[i] for i in used];faces=[tuple(remap[i] for i in p) for p in faces]
eye_loops={s:[remap[i] for i in r] for s,r in eye_loops.items()}
# Symmetric frontal projection for the original authored face field.
uv=[(.5+v[0]/.2,max(0.,min(1.,(v[2]-Z0)/H))) for v in verts]
head=mesh('Fate_Head_Base_v01',verts,faces,skin,uv)
# Mesh orientation checked with Blender bmesh by recalculation to outward.
import bmesh
bm=bmesh.new();bm.from_mesh(head.data);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(head.data);bm.free()
head['asset_origin']='Fate original cross sections + semantic connected eye aperture topology';head['template_revision']='FATE_BASE_HEAD_V01'
for s,ring in eye_loops.items():
 vg=head.vertex_groups.new(name='EyeAperture.L' if s>0 else 'EyeAperture.R');vg.add(ring,1,'REPLACE')

# Sculptable authored bounded face shape examples. Use stable vertex IDs,
# preserve eye boundary by local falloff. Production cross-shape acceptance
# and runtime retarget are separate work.
basis=head.shape_key_add(name='Basis')
for name,kind in [('FATE_ID_JawTaper','jaw'),('FATE_ID_ChinLength','chin'),('FATE_ID_CheekFull','cheek')]:
 key=head.shape_key_add(name=name)
 for i,v in enumerate(verts):
  x,y,z=v;t=(z-Z0)/H
  if kind=='jaw':
   f=max(0.,1-((t-.225)/.075)**2)**2;key.data[i].co.x=x*(1-.15*f)
  elif kind=='chin':key.data[i].co.z=z-.009*max(0.,1-((t-.025)/.075)**2)**2
  else:
   f=max(0.,1-((t-.39)/.045)**2)**2*exp(-((abs(x)-.055)/.027)**2);key.data[i].co.x=x+.005*f*(1 if x>0 else -1)
 key.slider_min=0;key.slider_max=1;key.value=0

def lens(name,ring,mat,center,bulge=0.006):
 points=[verts[i] for i in ring]
 # center + concentric topology, exact aperture boundary
 v=[center];f=[];n=len(points)
 for scale in (.33,.66,1.0):
  for p in points:
   v.append((center[0]+scale*(p[0]-center[0]),center[1]+scale*(p[1]-center[1])-bulge*(1-scale)*scale,center[2]+scale*(p[2]-center[2])))
 for j in range(n):f.append((0,1+(j+1)%n,1+j))
 for r in range(2):
  for j in range(n):a=1+r*n+j;b=1+r*n+(j+1)%n;c=b+n;d=a+n;f.append((a,b,c,d))
 return mesh(name,v,f,mat,[(.5+(p[0]-center[0])/.064,.5+(p[2]-center[2])/.034) for p in v])
def disk(name,x,z,y,rx,rz,mat,base_depth=0.001,steps=48):
 v=[(x,y-base_depth,z)]+[(x+rx*cos(2*pi*i/steps),y,z+rz*sin(2*pi*i/steps)) for i in range(steps)]
 return mesh(name,v,[(0,1+(i+1)%steps,1+i) for i in range(steps)],mat)
def ribbon(name,points,widths,mat):
 v=[];f=[]
 for i,p in enumerate(points):
  prev=Vector(points[max(0,i-1)]);nxt=Vector(points[min(len(points)-1,i+1)])
  d=nxt-prev;perp=Vector((-d.z,0,d.x));perp.normalize();q=Vector(p)
  v.extend([tuple(q-perp*widths[i]/2),tuple(q+perp*widths[i]/2)])
 for i in range(len(points)-1):f.append((2*i,2*i+1,2*i+3,2*i+2))
 return mesh(name,v,f,mat)

rigid=[head]
for s,ring in eye_loops.items():
 suffix='L' if s>0 else 'R';x=s*.044
 cy=sum(verts[i][1] for i in ring)/len(ring)-.0015;cz=Z0+H*.515
 eye=lens(f'Fate_Eye_Surface_{suffix}',ring,white,(x,cy,cz),.0015)
 rigid.append(eye)
 # Explicit upper/lower eyelid strokes, tapered corner thickness.
 for upper in [True,False]:
  pts=[];width=[]
  for j in range(25):
   u=-1+2*j/24;xx=x+.0295*u
   vv=sqrt(max(0,1-u*u))*(1 if upper else -1);tz=.515+(.066 if upper else .057)*vv+.012*s*u
   pts.append((xx,face_y(xx,tz)-.0016,Z0+H*tz))
   width.append((.0042 if upper else .00085)*(.3+.7*sqrt(max(0,1-u*u))))
  rigid.append(ribbon(f'Fate_{"Upper" if upper else "Lower"}Lid_{suffix}',pts,width,ink))
 # brow curves follow forehead, subtly lifted outward.
 pts=[];w=[]
 for j in range(19):
  t=j/18;xx=s*(.021+.052*t);zz=.620+.021*sin(pi*t)+.009*t
  pts.append((xx,face_y(xx,zz)-.0013,Z0+H*zz));w.append(.0005+.0035*(sin(pi*t)**.75))
 rigid.append(ribbon(f'Fate_Brow_{suffix}',pts,w,brow))
# small original nose underside and subtle closed mouth.
pts=[];width=[]
for j in range(25):
 u=-1+2*j/24;x=.019*u;t=.226+.012*u*u;pts.append((x,face_y(x,t)-.0011,Z0+H*t));width.append(.0018*(1-.75*abs(u))+.00035)
rigid.append(ribbon('Fate_MouthLine',pts,width,mouthmat))
pts=[];width=[]
for j in range(13):
 u=-1+2*j/12;x=.0065*u;t=.348+.009*(1-u*u);pts.append((x,face_y(x,t)-.0009,Z0+H*t));width.append(.0008*(1-.8*abs(u))+.0002)
rigid.append(ribbon('Fate_NoseInterior',pts,width,mouthmat))
# Neck: original separate reusable interface, 4 ring cross section.
nv=[];nf=[];nuv=[]
for i,(z,rx,ry) in enumerate([(1.352,.033,.030),(1.389,.032,.031),(1.423,.035,.033),(1.452,.039,.035)]):
 for j in range(32):
  th=2*pi*j/32;nv.append((rx*sin(th),ry*cos(th)+.012,z));nuv.append((j/32,i/3))
for i in range(3):
 for j in range(32):a=i*32+j;b=i*32+(j+1)%32;nf.append((a,b,b+32,a+32))
neck=mesh('Fate_Neck_Interface_v01',nv,nf,neck_skin,nuv)
# Original ear shells: concave inner bowl, broad root, soft helix and lobe;
# independently authorable component until full body topology is integrated.
for sign in (-1,1):
 ev=[(sign*.085,.003,Z0+H*.456)];ef=[];en=24
 for scale in (.35,.65,1.0):
  for i in range(en):
   a=2*pi*i/en;z=Z0+H*.465+.025*scale*sin(a);xx=sign*(.085+.012*scale*cos(a)+.004*(1-scale));yy=.004+.008*scale*cos(a)-.003*scale*sin(a)
   ev.append((xx,yy,z))
 for i in range(en):ef.append((0,1+i,1+(i+1)%en))
 for r in range(2):
  for i in range(en):a=1+r*en+i;b=1+r*en+(i+1)%en;ef.append((a,b,b+en,a+en))
 ear=mesh('Fate_Ear_L' if sign>0 else 'Fate_Ear_R',ev,ef,neck_skin);rigid.append(ear)
 # small inner curved ear graphic, original geometry.
 pts=[];wid=[]
 for j in range(17):
  t=j/16;pts.append((sign*(.091+.003*sin(pi*t)),-.0003+.004*sin(pi*t),Z0+H*.41+.020*t));wid.append(.0011*sin(pi*t)+.00035)
 rigid.append(ribbon('Fate_Ear_Fold_L' if sign>0 else 'Fate_Ear_Fold_R',pts,wid,mouthmat))
# Hair is an original modular cap + authored lock surfaces, not a borrowed
# hairstyle. Cap profile follows the independently authored skull.
hv=[];hf=[];hrows=10
for i in range(hrows):
 q=i/(hrows-1)
 for j in range(N):
  theta=2*pi*j/N
  edge=.49+.23*max(0.,cos(theta))-.23*max(0.,-cos(theta))
  t=edge+(1-edge)*q*.995
  x,y,z=surface(t,theta)
  hv.append((x+.007*sin(theta)*(1-.3*q),y-.007*cos(theta)*(1-.3*q),z+.008*q))
for i in range(hrows-1):
 for j in range(N):a=i*N+j;b=i*N+(j+1)%N;hf.append((a,b,b+N,a+N))
cap_tip=len(hv);hv.append((0,0,Z0+H+.009))
for j in range(N):hf.append(((hrows-1)*N+j,(hrows-1)*N+(j+1)%N,cap_tip))
huv=[(j/N,i/(hrows-1)) for i in range(hrows) for j in range(N)]+[(.5,1)]
cap=mesh('Fate_Hair_Cap_Original',hv,hf,hairmat,huv);rigid.append(cap)
def hair_lock(name,controls,widths,thickness):
 # independent sculptable tapered lock, 4-corner cross-sections, no external
 # mesh. The curve is sampled by cubic Catmull-Rom over authored control points.
 pv=list(map(Vector,controls));v=[];f=[];h_uv=[];n=22;sections=8
 def sample(t):
  t=max(0,min(1,t));z=t*(len(pv)-1);i=min(len(pv)-2,int(z));q=z-i
  a=pv[max(0,i-1)];b=pv[i];c=pv[i+1];d=pv[min(len(pv)-1,i+2)]
  return .5*((2*b)+(-a+c)*q+(2*a-5*b+4*c-d)*q*q+(-a+3*b-3*c+d)*q*q*q)
 for i in range(n):
  t=i/(n-1);p=sample(t);d=sample(min(1,t+.015))-sample(max(0,t-.015));d.normalize()
  side=Vector((1,0,0));side-=d*side.dot(d)
  if side.length<.05:side=Vector((0,1,0));side-=d*side.dot(d)
  side.normalize();depth=d.cross(side);depth.normalize()
  x=t*(len(widths)-1);k=min(len(widths)-2,int(x));w=widths[k]*(1-(x-k))+widths[k+1]*(x-k)
  th=thickness*(.6+.4*sin(pi*t))*max(.17,1-t*.78)
  for j in range(sections):
   thj=2*pi*j/sections;v.append(tuple(p+side*cos(thj)*w/2+depth*sin(thj)*th/2));h_uv.append((j/sections,t))
 for i in range(n-1):
  for j in range(sections):a=i*sections+j;b=i*sections+(j+1)%sections;f.append((a,b,b+sections,a+sections))
 f.extend([tuple(reversed(range(sections))),tuple((n-1)*sections+j for j in range(sections))])
 o=mesh(name,v,f,hairmat,h_uv)
 return o
# side-swept fringe roots / hairline, typed as original authoring landmarks.
for i,(sx,ex,tend) in enumerate([(-.040,-.086,.58),(-.025,-.064,.60),(-.012,-.040,.64),(.002,-.012,.66),(.015,.024,.62),(.029,.055,.59),(.043,.079,.53)]):
 a=(sx,-.009,Z0+H*.93); b=(sx*.8+ex*.2,-.058,Z0+H*.78);t=tend
 c=(ex,face_y(ex,t)-.012,Z0+H*t)
 rigid.append(hair_lock(f'Fate_Fringe_{i:02}',[a,b,c],[.022,.031,.0018],.011))
# cheek-length side locks frame the face without touching active eye apertures.
for sign in (-1,1):
 for i in range(2):
  controls=[(sign*(.046+i*.014),.008,Z0+H*.86),(sign*(.094+i*.003),-.006,Z0+H*.51),(sign*(.085+i*.010),.005,Z0+H*(-.14+i*.03))]
  rigid.append(hair_lock(f'Fate_SideLock_{sign}_{i}',controls,[.034,.030,.0025],.020))
# layered back bob, distinct authored silhouette, gentle round inward curl.
for i in range(11):
 th=pi*.52+(pi*.96)*i/10
 controls=[]
 for t,extra in [(.88,.011),(.59,.014),(.29,.013)]:
  p=surface(t,th);controls.append((p[0]+extra*sin(th),p[1]-extra*cos(th),p[2]))
 tip_z=Z0-.025+.014*abs(i-5)/5
 tip_x=(.065+.007*sin(i))*sin(th);tip_y=-.070*cos(th)+.007
 controls.append((tip_x,tip_y,tip_z))
 rigid.append(hair_lock(f'Fate_BackLock_{i:02}',controls,[.032,.035,.033,.0018],.020))
# Armature: independent original joint names. Rigid head test skin; eyebrow
# and eye expression joints will gain dedicated local drives in a later pass.
arm=bpy.data.armatures.new('Fate_HeadRig_v01');rig=bpy.data.objects.new('Fate_HeadRig_v01',arm);bpy.context.collection.objects.link(rig)
bpy.context.view_layer.objects.active=rig;rig.select_set(True);bpy.ops.object.mode_set(mode='EDIT')
root=arm.edit_bones.new('Fate_Root');root.head=(0,0,0);root.tail=(0,0,1.30)
nb=arm.edit_bones.new('Fate_Neck');nb.head=(0,0,1.35);nb.tail=(0,0,1.445);nb.parent=root
hb=arm.edit_bones.new('Fate_Head');hb.head=(0,0,1.445);hb.tail=(0,0,1.64);hb.parent=nb
bpy.ops.object.mode_set(mode='OBJECT')
for obj,bone in [(o,'Fate_Head') for o in rigid]+[(neck,'Fate_Neck')]:
 vg=obj.vertex_groups.new(name=bone);vg.add(list(range(len(obj.data.vertices))),1,'REPLACE')
 mod=obj.modifiers.new('Fate authored skin','ARMATURE');mod.object=rig;obj.parent=rig
# Authored topology audit; preserve actual open eye boundaries and no other
# non-manifold edges beyond them.
from collections import Counter
edge=Counter()
for f in faces:
 for a,b in zip(f,f[1:]+f[:1]):edge[tuple(sorted((a,b)))]+=1
expected={tuple(sorted((a,b))) for ring in eye_loops.values() for a,b in zip(ring,ring[1:]+ring[:1])}
actual={e for e,n in edge.items() if n==1}
assert actual==expected and all(n<=2 for n in edge.values()),(len(actual),len(expected))
assert len(head.data.shape_keys.key_blocks)==4
proof={'origin':'original Fate authored cross sections, no imported assets','asset':'FATE_BASE_HEAD_V01','vertices':len(verts),'quads':sum(len(f)==4 for f in faces),'triangles':sum(len(f)==3 for f in faces),'eye_perimeter_edges':len(actual),'nonmanifold_edges':sum(n>2 for n in edge.values()),'semantic_eye_ring_vertices':{str(s):len(r) for s,r in eye_loops.items()},'shape_keys':[k.name for k in head.data.shape_keys.key_blocks],'bones':[b.name for b in arm.bones],'production_accepted':False}
(out/'topology-receipt.json').write_text(json.dumps(proof,indent=2))
# Save native editable Blender source, export skin & morphs in GLB.
bpy.ops.wm.save_as_mainfile(filepath=str(out/'fate-original-head-v01.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'fate-original-head-v01.glb'),export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=False)
proof['glb_sha256']=hashlib.sha256((out/'fate-original-head-v01.glb').read_bytes()).hexdigest()
(out/'topology-receipt.json').write_text(json.dumps(proof,indent=2));print(json.dumps(proof,indent=2))
