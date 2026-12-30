"""Original art-directed shell study; replaces all old visible hair, not production rig.
Blender 4.3: blender -b BASELINE.blend -t 2 --python-exit-code 2 --python sculpt_anime_shell.py -- OUTPUT
No private ref pixels or external mesh. Coordinates from manually chosen design rails.
"""
import bpy,bmesh,math,sys,json
from pathlib import Path
from mathutils import Vector
import numpy as np
out=Path(sys.argv[sys.argv.index('--')+1]);out.mkdir(parents=True,exist_ok=True)
sc=bpy.context.scene;S=.00065;X=256;Y=210;Z=1.435
def W(x,y,r):return Vector(((x-X)*S,(y-Y)*S,Z+(497-r)*S))
def art(v):return v.x/S+X,v.y/S+Y,497-(v.z-Z)/S
def smooth(a,b,x):
 t=max(0,min(1,(x-a)/(b-a)));return t*t*(3-2*t)
def col(p):
 def l(x):
  q=x/255.;return q/12.92 if q<=.04045 else ((q+.055)/1.055)**2.4
 return tuple(l(x) for x in p)
def newmesh(name,verts,faces,mat,uvs,sub=1,thick=.0015):
 m=bpy.data.meshes.new(name);m.from_pydata(verts,[],faces);m.update()
 o=bpy.data.objects.new(name,m);sc.collection.objects.link(o);m.materials.append(mat)
 u=m.uv_layers.new(name='ArtistFlow')
 for p in m.polygons:
  p.use_smooth=True
  for li in p.loop_indices:u.data[li].uv=uvs[m.loops[li].vertex_index]
 bm=bmesh.new();bm.from_mesh(m);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(m);bm.free()
 if sub:
  q=o.modifiers.new('Cohesive sculpted surface','SUBSURF');q.levels=sub;q.render_levels=sub
 if thick:
  q=o.modifiers.new('Closed thickness','SOLIDIFY');q.thickness=thick;q.offset=-.5
 return o
# Authored, subtle palette and longitudinal paint. No yellow/specular noise;
# one elongated painterly zone with discrete curved edges and a fine side ink.
def lockmat(name,base,highlight,shadow,phase=0,cap=False):
 w=h=512
 u,v=np.meshgrid(np.linspace(0,1,w),np.linspace(0,1,h))
 length=1-v
 base,highlight,shadow=map(np.asarray,[col(base),col(highlight),col(shadow)])
 if cap:
  # Broad coherent cap; a few sculpted flow lines, no per-vertex strips.
  tone=.14+.17*np.cos(2*np.pi*(u+.075*np.sin(length*4)+phase))
  band=np.exp(-((length-.28-.065*np.cos(u*2*np.pi+phase))/.15)**4)*.70
  ribbon=(.5+.5*np.sin(2*np.pi*(u*9+.33*length+.08*np.sin(length*7))))**18
  edge=.42*ribbon*np.sin(np.pi*np.clip(length,0,1))**.3
  blend=np.clip(tone+band,0,.9)
 else:
  band=(length>.15+.07*np.sin(u*6+phase))&(length<.40+.07*np.sin(u*5+phase))
  mask=band*(.52+.07*np.cos(7*u+phase))
  fine=(.5+.5*np.cos(2*np.pi*(u*3.2+.13*np.sin(length*5)+phase)))**32
  edge=np.clip((np.abs(u-.5)-.35)/.15,0,1)*.62+.13*fine
  blend=.16+1.25*mask*np.sin(np.pi*u)**.7
 a=np.clip(base[None,None,:]*(1-blend[:,:,None])+highlight[None,None,:]*blend[:,:,None],0,1)
 a=a*(1-np.clip(edge,0,.7)[:,:,None])+shadow[None,None,:]*np.clip(edge,0,.7)[:,:,None]
 px=np.ones((h,w,4),np.float32);px[:,:,:3]=a
 im=bpy.data.images.new(name+' pigment',width=w,height=h,alpha=True,float_buffer=True);im.pixels.foreach_set(px.ravel());im.pack()
 m=bpy.data.materials.new(name);m.use_nodes=True;nt=m.node_tree;nt.nodes.clear()
 uv=nt.nodes.new('ShaderNodeUVMap');uv.uv_map='ArtistFlow';t=nt.nodes.new('ShaderNodeTexImage');t.image=im;nt.links.new(uv.outputs[0],t.inputs[0])
 g=nt.nodes.new('ShaderNodeNewGeometry');d=nt.nodes.new('ShaderNodeVectorMath');d.operation='DOT_PRODUCT';d.inputs[1].default_value=Vector((-.35,-.78,.52)).normalized();nt.links.new(g.outputs['Normal'],d.inputs[0])
 ramp=nt.nodes.new('ShaderNodeValToRGB');cr=ramp.color_ramp;cr.interpolation='EASE';cr.elements[0].position=0;cr.elements[0].color=(.81,.76,.80,1);cr.elements[1].position=.45;cr.elements[1].color=(1,1,1,1);nt.links.new(d.outputs['Value'],ramp.inputs[0])
 mul=nt.nodes.new('ShaderNodeMixRGB');mul.blend_type='MULTIPLY';mul.inputs[0].default_value=1;nt.links.new(t.outputs['Color'],mul.inputs[1]);nt.links.new(ramp.outputs[0],mul.inputs[2])
 e=nt.nodes.new('ShaderNodeEmission');nt.links.new(mul.outputs[0],e.inputs[0]);o=nt.nodes.new('ShaderNodeOutputMaterial');nt.links.new(e.outputs[0],o.inputs[0]);return m
m0=lockmat('New chestnut collective painted mass',(58,40,44),(94,67,72),(39,27,30),.2,True)
m1=lockmat('New dominant lock',(63,44,48),(102,73,78),(48,33,37),.1)
m2=lockmat('New layered lock',(60,41,46),(91,64,70),(44,30,34),.5)
m3=lockmat('New rear lock',(55,38,42),(82,57,61),(44,30,33),.8)
# Hide old hair only; source remains inside .blend for comparison.
prefix=('A10 flow','A13 front flow','A11 | near-side','A13 | smooth hairline','A10 | cheek contour','A17 |','A26 |','A27 |')
retired=[]
for o in sc.objects:
 if o.type=='MESH' and not o.hide_render and o.name.startswith(prefix):
  o.hide_render=True;o.hide_set(True);retired.append(o.name)
# One continuous cap with actual front hairline opening. Bottom height is
# determined independently by both sides; latitude sections establish volume,
# and the ear corridor of the visible/right profile remains exposed.
profile=np.array([
 [28,7,204,231],[48,82,156,290],[83,133,118,340],[124,163,89,378],
 [173,181,76,408],[235,190,72,428],[315,195,76,441],
 [400,194,95,442],[485,186,121,422],[547,173,135,395],
 [592,147,148,365],[630,104,167,324],[654,86,185,290]
],float)
angles=np.array([-180,-145,-108,-90,-76,-65,-54,-42,-32,-20,-8,5,18,32,45,60,73,89,103,120,145,180],float)
bottom=np.array([592,600,622,637,619,540,330,210,149,115,91,82,92,111,151,207,255,300,485,591,604,592],float)
N=96;M=36;verts=[];uv=[];faces=[]
# sample wrap using seam duplicate. Welding not used; seam placed at rear,
# dark volume under overlapping cap and rear locks prevents physical gap.
for i in range(M+1):
 q=i/M
 for j in range(N+1):
  th=-180+360*j/N;a=math.radians(th)
  rr=28+(float(np.interp(th,angles,bottom))-28)*q
  rr-=9*(.5+.5*math.cos(a*8+.3))*smooth(.68,1,q)*smooth(60,100,abs(th))
  wx,yf,yb=[float(np.interp(rr,profile[:,0],profile[:,k])) for k in [1,2,3]]
  # offset part/crown slightly right, asymmetrical volume around ear.
  x=X+wx*math.sin(a)+8*(1-smooth(90,300,rr))
  center=(yf+yb)/2;y=center-(yb-yf)/2*math.cos(a)
  y+=16*(1-smooth(26,65,abs(th)))*smooth(38,95,rr)
  # longitudinal gentle sculpt waves in outer shell. Single surface, not tubes.
  sculpt=8.0*math.sin(a*8+q*3.1)*math.sin(math.pi*q)**.65
  x+=sculpt*math.sin(a);y-=sculpt*math.cos(a)
  verts.append(W(x,y,rr));uv.append((j/N,1-q))
for i in range(M):
 for j in range(N):
  a=i*(N+1)+j;faces.append((a,a+1,a+N+2,a+N+1))
# Close crown with actual disk and rear seam connectivity (both edge rails meet).
for i in range(M):
 a=i*(N+1)+N;b=i*(N+1)
 # Duplicate seam vertices share exact position; weld after creation.
cap=newmesh('ArtR1 | continuous outer hair shell',verts,faces,m0,uv,1,.002)
# Merge seam/crown through bmesh; preserve loop UV discontinuity.
bm=bmesh.new();bm.from_mesh(cap.data);bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=.000001)
# Close small apex with fan to slightly lifted crown vertex.
rim=[v for v in bm.verts if v.co.z>W(X,210,29).z-.0008]
if rim:
 edges=[e for e in bm.edges if e.is_boundary and all(v in rim for v in e.verts)]
 if edges:bmesh.ops.holes_fill(bm,edges=edges,sides=0)
bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(cap.data);bm.free()
# Artist-selected continuous swept lobe rails, physically thick and curved.
# x/depth/r are all authored together. Root enters cap, tip merges into side
# mass; lower fringe is never a disconnected visor.
def sheet(name,rows,material,camber=6,axis=1,thick=.002):
 v=[];f=[];uv=[];N=11
 for i,(a,b) in enumerate(rows):
  a,b=Vector(a),Vector(b)
  for j in range(N):
   q=j/(N-1);t=i/(len(rows)-1);p=a.lerp(b,q)
   p[axis]+=camber*math.sin(math.pi*q)*math.sin(math.pi*(t*.85+.08))
   v.append(W(*p));uv.append((q,1-t))
 for i in range(len(rows)-1):
  for j in range(N-1):
   k=i*N+j;f.append((k,k+1,k+N+1,k+N))
 return newmesh(name,v,f,material,uv,2,thick)
# Main left sweep: crown→side. Lower edge arcs over left almond eye rather
# than cutting a rigid triangular peak. The secondary small lobe merges
# into same broad shape instead of three overlapping wedge strips.
sheet('ArtR1 | dominant flowing left sweep',[
 ((302,126,48),(332,145,69)),
 ((248,111,54),(326,124,119)),
 ((190,102,83),(306,93,156)),
 ((136,98,127),(274,76,207)),
 ((100,112,176),(238,77,251)),
 ((77,127,228),(201,83,277)),
 ((71,139,277),(146,103,302)),
 ((81,149,325),(111,120,340)),
 ((100,150,361),(104,151,363))
],m1,-6)
sheet('ArtR1 | inner soft edge',[
 ((301,109,94),(323,124,118)),
 ((279,86,140),(299,89,171)),
 ((260,76,183),(283,80,209)),
 ((233,76,228),(256,80,245)),
 ((205,88,262),(230,86,277)),
 ((182,99,282),(199,100,296)),
 ((169,111,309),(172,109,311))
],m2,-3)
sheet('ArtR1 | right temple broad sweep',[
 ((306,132,47),(346,168,63)),
 ((323,120,78),(386,188,104)),
 ((340,117,119),(411,205,155)),
 ((355,120,165),(431,221,202)),
 ((369,141,213),(438,249,254)),
 ((380,173,250),(443,283,292)),
 ((392,205,284),(441,318,322)),
 ((398,242,318),(432,333,354)),
 ((405,289,348),(410,294,353))
],m2,5,0)
# temple-to-collar side locks tucked behind ear. Prominent lobes at hem
# are chosen in x/y/r so front/side silhouettes are both intentional.
sheet('ArtR1 | left cheek-to-collar broad lock',[
 ((121,154,146),(79,224,178)),
 ((99,154,196),(58,243,221)),
 ((83,163,248),(48,267,273)),
 ((78,167,302),(42,290,325)),
 ((81,168,357),(44,296,381)),
 ((91,168,416),(54,287,444)),
 ((104,156,472),(73,260,501)),
 ((123,140,520),(103,222,548)),
 ((150,127,566),(145,183,581)),
 ((171,136,599),(173,141,601))
],m2,-7,0)
sheet('ArtR1 | right shoulder curtain',[
 ((386,239,239),(438,310,262)),
 ((406,284,303),(453,376,330)),
 ((418,311,355),(454,397,385)),
 ((414,287,414),(451,386,441)),
 ((404,245,476),(442,347,498)),
 ((388,207,532),(420,302,551)),
 ((366,170,570),(393,249,588)),
 ((344,150,598),(362,192,614)),
 ((330,145,617),(332,147,619))
],m3,6,0)
sheet('ArtR1 | fine right temple curl',[
 ((362,119,174),(371,126,180)),
 ((368,137,219),(381,143,225)),
 ((371,159,268),(382,166,275)),
 ((376,181,320),(384,189,328)),
 ((377,205,365),(385,213,373)),
 ((368,216,402),(375,222,409)),
 ((354,214,435),(359,218,438)),
 ((346,205,453),(347,206,455))
],m2,1,0,.0011)
# Face proportion study: use one smooth deformation of all original face
# meshes including eye/ink/lip and their shape keys. It does not alter UVs;
# actual shape geometry follows face instead of painting larger eyes on texture.
def face_transform(p):
 x,y,r=art(p);dx=x-X
 # Fuller lower face contour, gentle chin—not a giant doll jaw.
 gain=float(np.interp(r,[50,200,270,315,365,415,455,485,500],[1,1.015,1.035,1.055,1.075,1.105,1.12,1.075,1]))
 x=X+dx*gain
 # wider almond eyes, slight vertical opening. Smooth local volume remap
 # applied identically to eyelids, head and sclera around each orbit.
 c=X+(65 if dx>=0 else -65)*gain
 g=math.exp(-((r-307)/32)**4)*math.exp(-((abs(dx)-65)/46)**4)
 x+=(x-c)*.075*g
 r+=(r-307)*.075*g
 # Soften the squared lower-profile corner, but do not erase chin.
 # Rear/neck and ears remain stable.
 if 446<r<495 and y<170:
  w=smooth(446,478,r)*(1-smooth(490,497,r))*(1-smooth(75,160,abs(dx)))
  y+=2*w
 return W(x,y,r)
faceprefix=('Fate Art A01','Eye aperture','A18 |','Original ear','Subtle mouth line','A31 |')
changed=[]
for o in sc.objects:
 if o.type!='MESH' or o.hide_render or not o.name.startswith(faceprefix):continue
 coords=[p.co.copy() for p in o.data.vertices]
 if o.data.shape_keys:
  for k in o.data.shape_keys.key_blocks:
   for p in k.data:p.co=face_transform(p.co)
 for p,q in zip(o.data.vertices,coords):p.co=face_transform(q)
 o.data.update();changed.append(o.name)
# Keep exact prior camera/light and same resolution. Actual geometry only.
cam=bpy.data.objects['A01 front'];sc.camera=cam;target=Vector((0,0,1.52));cam.data.ortho_scale=.5
sc.render.resolution_x=sc.render.resolution_y=640;sc.cycles.samples=8
for n,yaw,pitch in [('front',0,0),('quarter',45,0),('profile',90,0),('opposite',270,0),('rear',180,0),('pitch',35,25)]:
 a=math.radians(yaw);p=math.radians(pitch)
 cam.location=target+Vector((2*math.sin(a)*math.cos(p),-2*math.cos(a)*math.cos(p),2*math.sin(p)))
 cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
 sc.render.filepath=str(out/(n+'.png'));bpy.ops.render.render(write_still=True)
sc.camera=cam;cam.location=(0,-2,1.52);cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Fate-ArtR2-coherent-shell-study.blend'),compress=True)
(out/'receipt.json').write_text(json.dumps({'retired_old_visible_hair':retired,'transform_face_objects':changed,'new_shell_meshes':[o.name for o in sc.objects if o.name.startswith('ArtR1')],'art_acceptance':False,'runtime_acceptance':False},indent=2))
