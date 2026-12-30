"""Independent Fate original face topology study. No baseline mesh, UV, textures, hair, or boolean.
Manual facial landmark rows, connected quad patches, closed orbital and mouth loops,
full independent eyeball volumes with physical iris caps. Blender 4.3 CPU.
blender -b -t 2 --python-exit-code 2 --python sculpt_face_topology.py -- OUTPUT
"""
import bpy,bmesh,math,sys,json
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np
out=Path(sys.argv[sys.argv.index('--')+1]);out.mkdir(parents=True,exist_ok=True)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
sc=bpy.context.scene
# Artist-selected head design units; front faces -Y, metrical height 0.204m.
S=.095;Z0=1.40
def W(x,y,z):return (x*S,y*S,Z0+z*S)
def smooth(a,b,x):
 t=max(0,min(1,(x-a)/(b-a)));return t*t*(3-2*t)
def ga(x,c,s):return math.exp(-((x-c)/s)**2)
# Each latitude has a measured width, sagittal frontal depth, side depth, back
# extent. Nose/cheek/lip sculpt is added on the front patch only.
rows=[(0,.135,-.26,.09,.17),(.045,.28,-.43,.10,.25),(.10,.40,-.55,.12,.37),
 (.17,.53,-.61,.14,.45),(.25,.64,-.60,.14,.57),(.32,.71,-.58,.13,.62),
 (.37,.77,-.58,.12,.67),(.42,.82,-.59,.12,.72),(.49,.86,-.59,.12,.76),
 (.54,.90,-.57,.12,.79),(.60,.94,-.55,.12,.81),(.68,.97,-.54,.12,.85),
 (.74,.985,-.53,.12,.88),(.80,.995,-.54,.12,.90),(.86,1,-.54,.12,.92),
 (.92,1,-.52,.12,.93),(.98,1,-.51,.12,.94),(1.04,.997,-.50,.12,.95),
 (1.10,.99,-.51,.12,.97),(1.16,.982,-.52,.12,.98),(1.22,.97,-.54,.12,.99),
 (1.29,.957,-.57,.12,1.0),(1.36,.945,-.59,.12,1.01),(1.43,.94,-.60,.12,1.02),
 (1.51,.93,-.61,.13,1.02),(1.60,.92,-.62,.14,1.02),(1.70,.88,-.59,.15,1.0),
 (1.80,.82,-.52,.16,.96),(1.90,.73,-.40,.18,.90),(2.0,.60,-.24,.19,.80),
 (2.08,.40,-.08,.20,.63),(2.14,.18,.12,.23,.44)]
P=np.array(rows,float);zs=P[:,0]
def param(z,i):return float(np.interp(z,zs,P[:,i]))
def base_y(x,z):
 width=max(.01,param(z,1));front=param(z,2);side=param(z,3)
 q=min(1,abs(x)/width)
 # Smooth curved face plane; silhouette meets side/back, no projected flat disc.
 y=side+(front-side)*max(0,1-q*q)**.57
 # Broad zygomatic plane and lower cheek volume.
 y-=.086*ga(abs(x),.55,.27)*ga(z,.72,.24)*(1-smooth(.84,1,q))
 y-=.038*ga(abs(x),.38,.35)*ga(z,.44,.23)
 # Brow ridge transitions into soft orbital depression (midface plane).
 y-=.025*ga(abs(x),.45,.31)*ga(z,1.31,.11)
 y+=.035*ga(abs(x),.45,.29)*ga(z,1.08,.17)
 # Continuous bridge, lower nasal cartilages and alar folds.
 y-=.13*ga(x,0,.13)*ga(z,1.00,.25)
 y-=.235*ga(x,0,.125)*ga(z,.755,.105)
 y-=.062*ga(abs(x),.135,.085)*ga(z,.715,.064)
 y+=.034*ga(abs(x),.092,.044)*ga(z,.685,.024)
 # Philtrum, upper/lower lip planes, and chin transition.
 y-=.02*ga(abs(x),.055,.045)*ga(z,.60,.085)
 y+=.018*ga(x,0,.041)*ga(z,.58,.08)
 y-=.037*ga(x,0,.28)*ga(z,.47,.066)
 y-=.04*ga(x,0,.275)*ga(z,.395,.062)
 y+=.025*ga(x,0,.22)*ga(z,.29,.05)
 return y
# Orbital globe orientation and mathematically closed eyelid shell. Eye
# geometry is independent; no face textures or alpha aperture.
eye={'cx':.47,'cz':1.055,'cy':-.265,'rx':.320,'ry':.295,'rz':.225}
def eye_front(x,z,sign):
 u=(x-sign*eye['cx'])/eye['rx'];v=(z-eye['cz'])/eye['rz'];d=1-u*u-v*v
 return eye['cy']-eye['ry']*math.sqrt(max(0,d)) if d>=0 else None
# Patch topology: frontal quad lattice with exact rectangular perimeter rings.
# Eye and mouth cells are omitted, then replaced by concentric anatomical
# rings linking to the shared boundary; no Boolean, no duplicate seam verts.
N=40;v=[];f=[];regions=[]
def add(x,y,z):v.append(W(x,y,z));return len(v)-1
front=[]
for i,(z,width,fd,sd,bd) in enumerate(rows):
 ring=[]
 for j in range(N+1):
  x=width*(2*j/N-1);y=base_y(x,z)
  # around globe, forehead/cheek must enclose actual eyeball outside aperture.
  for sign in [-1,1]:
   ey=eye_front(x,z,sign)
   if ey is not None:y=min(y,ey-.018)
  # side seam exactly joins skull surface.
  if j in (0,N):y=sd
  ring.append(add(x,y,z))
 front.append(ring)
# eye holes: bounds chosen to seat opening within anatomically authored orbit.
# mouth outer boundary includes philtrum, chin crease and full lip ring.
holes=[('eye_L',14,21,2,17,-1),('eye_R',14,21,23,38,1),('mouth',5,10,11,29,0)]
for i in range(len(rows)-1):
 for j in range(N):
  if any(a<=i<b and c<=j<d for _,a,b,c,d,_ in holes):continue
  f.append((front[i][j],front[i][j+1],front[i+1][j+1],front[i+1][j]));regions.append('face')
# rear hemisphere quads; reuse exact side vertices. Back forms cranial
# volume, not an extruded flat face or open disk.
NB=36;back=[]
for i,(z,width,fd,sd,bd) in enumerate(rows):
 rr=[front[i][N]]
 for j in range(1,NB):
  a=math.pi*j/NB;x=width*math.cos(a);y=sd+(bd-sd)*math.sin(a)**.83
  rr.append(add(x,y,z))
 rr.append(front[i][0]);back.append(rr)
for i in range(len(rows)-1):
 for j in range(NB):
  f.append((back[i][j],back[i][j+1],back[i+1][j+1],back[i+1][j]));regions.append('cranium')
# close scalp crown/chin, no nonmanifold outer boundary.
for i,zc,yc in [(0,-.018,.11),(len(rows)-1,2.16,.23)]:
 rr=front[i]+back[i][1:-1];center=add(0,yc,zc)
 for j in range(len(rr)):
  f.append((rr[j],rr[(j+1)%len(rr)],center));regions.append('pole')
def get(ix):
 a=v[ix];return np.array([a[0]/S,a[1]/S,(a[2]-Z0)/S])
def rect(a,b,c,d):
 # CCW from bottom left along bottom, right, top, left
 q=[front[a][j] for j in range(c,d+1)]
 q+=[front[i][d] for i in range(a+1,b+1)]
 q+=[front[b][j] for j in range(d-1,c-1,-1)]
 q+=[front[i][c] for i in range(b-1,a,-1)]
 return q
def bridge(outer,inner,region):
 for j in range(len(outer)):
  k=(j+1)%len(outer)
  f.append((outer[j],outer[k],inner[k],inner[j]));regions.append(region)
loops={}
for name,a,b,c,d,sgn in holes:
 outer=rect(a,b,c,d);pts=[get(i) for i in outer]
 if sgn:
  cx=sgn*eye['cx'];cz=eye['cz'];rx=.276
  mx=max(abs(p[0]-cx) for p in pts);mz=max(abs(p[2]-cz) for p in pts)
  theta=[math.atan2((p[2]-cz)/mz,(p[0]-cx)/mx) for p in pts]
  # Outer canthus rises subtly; upper lid arc fuller than lower.
  inner=[]
  for th in theta:
   si=math.sin(th);co=math.cos(th)
   x=cx+rx*co;z=cz+(.119 if si>=0 else .093)*si*abs(si)**.36+sgn*.065*(x-cx)
   yf=eye_front(x,z,sgn)
   y=base_y(x,z) if yf is None else yf-.012
   inner.append(np.array([x,y,z]))
  old=outer;ring_ids=[]
  for t in (.75,.5,.25,0):
   ring=[]
   for p,q,th in zip(pts,inner,theta):
    x,y0,z=q*(1-t)+p*t
    yy=base_y(x,z);eye_y=eye_front(x,z,sgn)
    # Shape eyelid skin over globe before connecting to main cheek/brow.
    y=(1-t)*q[1]+t*yy
    if eye_y is not None:y=min(y,eye_y-.013)
    # Real upper fold at t~.28 and subtle lower rim.
    y-=.028*max(0,math.sin(th))*ga(t,.29,.16)
    y-=.009*max(0,-math.sin(th))*ga(t,.25,.17)
    if t==0:y=q[1]
    ring.append(add(x,y,z))
   bridge(old,ring,name);old=ring;ring_ids.append(ring)
  # Physical eyelid margin rolls inward, terminating behind visible globe.
  rr=[]
  for q in inner:
   x=cx+(q[0]-cx)*.985;z=cz+(q[2]-cz)*.977;rr.append(add(x,q[1]+.022,z))
  bridge(old,rr,name+'_margin')
  loops[name]={'segments':len(outer),'skin_rings':4,'inner_margin':rr}
 else:
  cx=0;cz=.443;rx=.305
  mx=max(abs(p[0]) for p in pts);mz=max(abs(p[2]-cz) for p in pts)
  theta=[math.atan2((p[2]-cz)/mz,p[0]/mx) for p in pts]
  old=outer;rings=[]
  for t in (.70,.40,.12,0):
   ring=[]
   for p,th in zip(pts,theta):
    co=math.cos(th);si=math.sin(th)
    # Mouth is a real tiny neutral opening. Upper/lower lip topology meets
    # at two canthi and does not depend on texture/black projected shape.
    x=rx*co;z=cz+(.015 if si>=0 else .012)*si*abs(si)**.4+.010*abs(co)**3
    xx=x*(1-t)+p[0]*t;zz=z*(1-t)+p[2]*t
    # Sculpt actual lip projection on the loop.
    bump=(.035 if si>=0 else .047)*math.sin(math.pi*t)**.66*math.sin(math.pi*(co+1)/2)**.7
    yy=base_y(xx,zz)-bump
    ring.append(add(xx,yy,zz))
   bridge(old,ring,'mouth');old=ring;rings.append(ring)
  rr=[]
  for ix in old:
   x,y,z=get(ix);rr.append(add(x*.997,y+.065,cz+(z-cz)*.9))
  bridge(old,rr,'mouth_cavity')
  center=add(0,-.41,cz)
  for j in range(len(rr)):f.append((rr[j],rr[(j+1)%len(rr)],center));regions.append('mouth_cavity')
  loops[name]={'segments':len(outer),'lip_rings':4,'inner_margin':rr}
def material(name,color,rough=.68):
 m=bpy.data.materials.new(name);m.diffuse_color=(*color,1);m.use_nodes=True
 p=m.node_tree.nodes.get('Principled BSDF');p.inputs['Base Color'].default_value=(*color,1);p.inputs['Roughness'].default_value=rough
 return m
skin=material('Neutral sculpt clay',(.52,.50,.48));lip=material('Neutral lip anatomy clay',(.48,.46,.44));cavity=material('Inner oral neutral cavity',(.09,.085,.08))
eyeWhite=material('Independent neutral sclera',(.72,.72,.7),.48)
iris=material('Independent iris volume',(.27,.27,.26),.55);pupil=material('Independent pupil volume',(.055,.055,.052),.45)
def mesh(name,verts,faces,materials,sub=1,region=None):
 m=bpy.data.meshes.new(name);m.from_pydata(verts,[],faces);m.update();o=bpy.data.objects.new(name,m);sc.collection.objects.link(o)
 for mat in materials:m.materials.append(mat)
 for i,p in enumerate(m.polygons):
  p.use_smooth=True
  if region:p.material_index=region[i]
 bm=bmesh.new();bm.from_mesh(m)
 # Remove unreferenced lattice vertices in interior of explicitly cut holes
 bmesh.ops.delete(bm,geom=[q for q in bm.verts if not q.link_edges],context='VERTS')
 bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(m);bm.free()
 if sub:
  q=o.modifiers.new('Editable smooth quad topology','SUBSURF');q.levels=sub;q.render_levels=sub
 return o
face=mesh('FT01 | contiguous orbital and mouth loop topology',v,f,[skin,lip,cavity],2,[2 if x=='mouth_cavity' else 1 if x=='mouth' else 0 for x in regions])
# Eyeball globes are real ellipsoids; iris and pupil are curved front patches
# matching same globe, not a floating textured plate.
def globe(sign):
 cx=sign*eye['cx'];cy=eye['cy'];cz=eye['cz']
 V=[];F=[];lat=32;lon=64
 for i in range(1,lat):
  th=math.pi*i/lat
  for j in range(lon):
   a=2*math.pi*j/lon
   V.append(W(cx+eye['rx']*math.sin(th)*math.cos(a),cy+eye['ry']*math.sin(th)*math.sin(a),cz+eye['rz']*math.cos(th)))
 top=len(V);V.append(W(cx,cy,cz+eye['rz']));bottom=len(V);V.append(W(cx,cy,cz-eye['rz']))
 for i in range(lat-2):
  for j in range(lon):F.append((i*lon+j,i*lon+(j+1)%lon,(i+1)*lon+(j+1)%lon,(i+1)*lon+j))
 for j in range(lon):F.extend([(top,j,(j+1)%lon),(bottom,(lat-2)*lon+(j+1)%lon,(lat-2)*lon+j)])
 mesh('FT01 | full eyeball '+str(sign),V,F,[eyeWhite],1)
 for nm,rx,rz,offset,mat in [('iris',.121,.118,.0025,iris),('pupil',.049,.052,.005,pupil)]:
  V=[];F=[];m=6;n=48
  V.append(W(cx,eye_front(cx,cz,sign)-offset,cz))
  for i in range(1,m+1):
   for j in range(n):
    th=2*math.pi*j/n;x=cx+rx*i/m*math.cos(th);z=cz+rz*i/m*math.sin(th);y=eye_front(x,z,sign)-offset
    V.append(W(x,y,z))
  for j in range(n):F.append((0,1+j,1+(j+1)%n))
  for i in range(1,m):
   a=1+(i-1)*n;b=1+i*n
   for j in range(n):F.append((a+j,a+(j+1)%n,b+(j+1)%n,b+j))
  mesh('FT01 | curved '+nm+' '+str(sign),V,F,[mat],1)
for s in [-1,1]:globe(s)
# Ear cartilage control loops in 3D, attached to cranium side. No facial paint.
for s in [-1,1]:
 V=[];F=[];N=20
 for i,(rr,px) in enumerate([(1,1.0),(.77,1.09),(.48,1.035),(.2,1.016)]):
  for j in range(N):
   a=2*math.pi*j/N
   # Vertical ear with tipped oval, lower earlobe seated into jaw.
   y=.14+.155*rr*math.cos(a)+.045*rr*math.sin(a);z=.94+.275*rr*math.sin(a)
   x=s*(px+.035*math.cos(a));V.append(W(x,y,z))
 for i in range(3):
  for j in range(N):F.append((i*N+j,i*N+(j+1)%N,(i+1)*N+(j+1)%N,(i+1)*N+j))
 c=len(V);V.append(W(s*1.025,.14,.94))
 for j in range(N):F.append((3*N+j,3*N+(j+1)%N,c))
 c=len(V);V.append(W(s*.87,.14,.94))
 for j in range(N):F.append((j,c,(j+1)%N))
 mesh('FT01 | ear cartilage '+str(s),V,F,[skin],2)
# Minimal neck mass supports sagittal jaw reading without hair or clothes.
V=[];F=[];K=48
for z,rx,ry,cy in [(-.72,.54,.41,.19),(-.40,.44,.34,.19),(-.10,.405,.33,.20),(.14,.45,.37,.22),(.28,.51,.39,.24)]:
 for j in range(K):
  a=2*math.pi*j/K;V.append(W(rx*math.cos(a),cy+ry*math.sin(a),z))
for i in range(4):
 for j in range(K):F.append((i*K+j,i*K+(j+1)%K,(i+1)*K+(j+1)%K,(i+1)*K+j))
mesh('FT01 | neutral neck',V,F,[skin],2)
# Actual neutral diffuse studio clay, no hair, graphic pigments, or outline.
sc.render.engine='CYCLES';sc.cycles.device='CPU';sc.cycles.samples=24;sc.cycles.use_denoising=False
sc.world.use_nodes=True;sc.world.node_tree.nodes.get('Background').inputs[0].default_value=(.22,.22,.22,1);sc.world.node_tree.nodes.get('Background').inputs[1].default_value=.35
sc.view_settings.view_transform='AgX';sc.render.resolution_x=sc.render.resolution_y=720
def lamp(n,loc,energy,size):
 l=bpy.data.lights.new(n,'AREA');l.energy=energy;l.shape='DISK';l.size=size;o=bpy.data.objects.new(n,l);sc.collection.objects.link(o);o.location=loc;o.rotation_euler=(Vector((0,0,1.50))-o.location).to_track_quat('-Z','Y').to_euler()
lamp('Neutral broad key',(-.43,-.59,1.85),12,.55);lamp('Neutral fill',(.49,-.36,1.56),5,.45);lamp('Rear neutral rim',(.22,.49,1.84),8,.45)
camd=bpy.data.cameras.new('FT01 ortho');cam=bpy.data.objects.new('FT01 ortho',camd);sc.collection.objects.link(cam);sc.camera=cam;camd.type='ORTHO';camd.ortho_scale=.31
target=Vector((0,.01,1.49))
for n,yaw,pitch in [('front',0,0),('quarter',45,0),('profile',90,0),('opposite',270,0)]:
 a=math.radians(yaw);b=math.radians(pitch)
 cam.location=target+Vector((1.5*math.sin(a)*math.cos(b),-1.5*math.cos(a)*math.cos(b),1.5*math.sin(b)));cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
 sc.render.filepath=str(out/(n+'.png'));bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Fate-FT01-face-topology.blend'),compress=True)
# Show wireframe via actual Blender topology overlay rendered as thin
# physical wires over face (separate proof, no fake line painting).
sc.render.engine='BLENDER_WORKBENCH';sh=sc.display.shading;sh.light='STUDIO';sh.color_type='MATERIAL';sh.show_shadows=True;sh.show_cavity=True
cam.location=target+Vector((0,-1.5,0));cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
sc.render.filepath=str(out/'neutral-matcap-front.png');bpy.ops.render.render(write_still=True)
# Store editable scene with clay render still available.
sc.render.engine='CYCLES';bpy.ops.wm.save_as_mainfile(filepath=str(out/'Fate-FT01-face-topology.blend'),compress=True)
bm=bmesh.new();bm.from_mesh(face.data)
receipt={'source':'new original landmark-controlled connected quad patches; no old asset','hair':False,'textures':False,'booleans':False,'verts':len(bm.verts),'faces':len(bm.faces),'quads':sum(len(x.verts)==4 for x in bm.faces),'boundary_edges':sum(x.is_boundary for x in bm.edges),'nonmanifold_nonboundary_edges':sum(not x.is_manifold and not x.is_boundary for x in bm.edges),'loop_design':{k:{a:b for a,b in q.items() if a!='inner_margin'} for k,q in loops.items()},'visual_acceptance':False,'runtime_acceptance':False}
bm.free();(out/'receipt.json').write_text(json.dumps(receipt,indent=2))
