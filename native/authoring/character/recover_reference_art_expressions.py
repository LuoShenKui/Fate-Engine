"""Reconstruct selected A34 original Blender expression art state after
cloud reset. Real shape keys and physical eyelids, not the missing binary.
A31/A33/A34 control data; neutral art remains separate. No native runtime.
"""
import bpy,bmesh,math,sys,json
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np
src,out=map(Path,sys.argv[sys.argv.index('--')+1:]);out.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(src));sc=bpy.context.scene
S=.00065;Z=1.435;X=256;Y=210
def W(x,y,r):return Vector(((x-X)*S,(y-Y)*S,Z+(497-r)*S))
def bvh(o):
 m=o.data;m.calc_loop_triangles();return BVHTree.FromPolygons([v.co for v in m.vertices],[tuple(t.vertices) for t in m.loop_triangles],all_triangles=True)
head=bpy.data.objects['Fate Art A01 | independent face control cage'];ht=bvh(head)
skin=bpy.data.materials['A07 | skin toon base'];ink=bpy.data.materials['A07 | soft brown ink']
def mesh(n,vs,fs,mat,collection=None):
 d=bpy.data.meshes.new(n);d.from_pydata(vs,[],fs);d.update();o=bpy.data.objects.new(n,d);(collection or sc.collection).objects.link(o);d.materials.append(mat)
 for p in d.polygons:p.use_smooth=True
 return o
def key(o,n,vs):
 if not o.data.shape_keys:o.shape_key_add(name='Basis')
 k=o.shape_key_add(name=n,from_mix=False)
 for v,p in zip(k.data,vs):v.co=p
 return k
def curve(p,n=5):
 p=np.asarray(p,float);r=[]
 for i in range(len(p)-1):
  a,b,c,d=p[max(0,i-1)],p[i],p[i+1],p[min(len(p)-1,i+2)]
  for j in range(n):
   t=j/n;r.append(.5*((2*b)+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t*t*t))
 return r+[p[-1]]
# Recreate the subtle A02 mouth strip that remained in A30 (42v/40 tri).
# Current sculpt ray depth reconstructed; not a byte-exact historic mesh.
vs=[];fs=[];raw=curve([(223,419),(236,424),(256,427),(276,424),(288,419)])
for i,p in enumerate(raw):
 a=np.array(raw[min(i+1,len(raw)-1)])-np.array(raw[max(0,i-1)]);a/=np.linalg.norm(a);n=np.array([-a[1],a[0]]);w=.8+1.4*math.sin(math.pi*i/(len(raw)-1))
 for sign in (-1,1):
  x,r=p+n*w*.5*sign;q=W(x,0,r);h,_,_,_=ht.ray_cast(Vector((q.x,-1,q.z)),Vector((0,1,0)));q=h if h is not None else q;q.y-=.0006;vs.append(q)
for i in range(len(raw)-1):fs.append((2*i,2*i+2,2*i+3,2*i+1))
mouth=mesh('Subtle mouth line',vs,fs,ink)
# Keep source face pigment doing the visible mouth shading; subtly set
# independent line material close to actual original graphic color.
m=bpy.data.materials.new('Original subtle mouth ink');m.use_nodes=True;nt=m.node_tree;nt.nodes.clear();e=nt.nodes.new('ShaderNodeEmission');e.inputs[0].default_value=(.24,.09,.08,1);o=nt.nodes.new('ShaderNodeOutputMaterial');nt.links.new(e.outputs[0],o.inputs[0]);mouth.data.materials.clear();mouth.data.materials.append(m)
co=bpy.data.collections.new('A32 | skin lids no independent contour');sc.collection.children.link(co)
outline=[(285,307),(294,299),(305,292),(316,287),(329,286),(341,289),(353,296),(361,300),(355,310),(347,318),(335,324),(320,327),(307,324),(295,318),(287,312)]
def bounds(x):
 h=[]
 for a,b in zip(outline,outline[1:]+outline[:1]):
  if abs(a[0]-b[0])<1e-7:
   if abs(x-a[0])<1e-6:h.extend([a[1],b[1]])
  elif min(a[0],b[0])-1e-6<=x<=max(a[0],b[0])+1e-6:
   t=max(0,min(1,(x-a[0])/(b[0]-a[0])));h.append(a[1]+(b[1]-a[1])*t)
 return min(h),max(h)
blink=[];smile=[];stats={}
cx=[283,291,305,319,333,346,357,366,374];cr=[308,302,294,288,288,291,297,300,290]
for sign in (-1,1):
 eye=bpy.data.objects['Eye aperture white '+str(sign)];et=bvh(eye)
 def point(x,r,offset=.00085):
  p=W(X+sign*(x-X),0,r);hits=[]
  for t in (ht,et):
   h,_,_,_=t.ray_cast(Vector((p.x,-1,p.z)),Vector((0,1,0)))
   if h is not None:hits.append(h)
  if not hits:raise RuntimeError(('no face/eye surface',x,r,sign))
  q=min(hits,key=lambda q:q.y);q.y-=offset;return q
 xs=np.linspace(285.15,360.85,44);N=9
 for upper in (True,False):
  vs=[];closed=[];fs=[]
  for i,x in enumerate(xs):
   top,bot=bounds(float(x));h=bot-top;seam=top+.78*h;ext=1.5*(1-min(i,43-i)/5) if min(i,43-i)<5 else 0
   for j in range(N):
    t=j/(N-1);neutral=top+h*.014*t if upper else bot-h*.010*t;vs.append(point(x,neutral))
    outside=top-3 if upper else bot+3;rr=outside+(seam-outside)*t;xx=float(x)+(-ext if i<22 else ext)*(1-.3*t);closed.append(point(xx,rr,.00115))
  for i in range(len(xs)-1):
   for j in range(N-1):q=i*N+j;fs.append((q,q+1,q+1+N,q+N))
  o=mesh('A31 | actual '+('upper' if upper else 'lower')+' movable lid '+str(sign),vs,fs,skin,co);blink.append(key(o,'Original_Blink',closed));stats[o.name]=len(vs)
 for o in sc.objects:
  if o.type!='MESH' or o.hide_render or not o.name.startswith(('A18 | sculpted tapered upper lash','A18 | graphic upper flare','A18 | delicate lower lash')):continue
  if o.name.split()[-1].split(':')[0]!=str(sign):continue
  arr=[]
  for v in o.data.vertices:
   x=X+sign*v.co.x/S;r=497-(v.co.z-Z)/S;xx=max(285.15,min(360.85,x));top,bot=bounds(xx);seam=top+.78*(bot-top)
   if o.name.startswith('A18 | sculpted tapered upper lash'):
    if x<285.15:seam-=.20*(285.15-x)
    if x>360.85:seam-=.45*(x-360.85)
    target=seam+.30*(r-np.interp(x,cx,cr));offset=.0025
   else:
    rel=(r-bot)*.22 if o.name.startswith('A18 | delicate lower lash') else (r-top)*.20
    target=max(top+.001,min(bot-.001,seam+rel));offset=-.00035 if o.name.startswith('A18 | delicate lower lash') else .0028
   # Closed upper stroke no inflection clamp; maintain true taper.
   try:p=point(x if o.name.startswith('A18 | sculpted tapered upper lash') else xx,target,offset)
   except RuntimeError:p=point(xx,max(top+.001,min(bot-.001,target)),offset)
   p.x=sign*(x-X)*S;arr.append(p)
  blink.append(key(o,'Original_Blink',arr));stats[o.name]=len(arr)
# Smile source A31 exact spatial sculpt field, real skin and mouth line.
arr=[];changed=0
for v in head.data.vertices:
 p=v.co.copy();x=p.x/S;r=497-(p.z-Z)/S;y=p.y/S+Y
 if -80<x<80 and 330<r<460 and y<185:
  c=math.exp(-((abs(x)-30)/15)**2-((r-420)/20)**2);ch=math.exp(-((abs(x)-61)/22)**2-((r-375)/33)**2)
  p.z+=S*(5.5*c+3.2*ch);p.x+=math.copysign(2.2*S*c,x);changed+=1
 arr.append(p)
smile.append(key(head,'Original_Smile',arr));arr=[]
for v in mouth.data.vertices:
 p=v.co.copy();x=p.x/S;r=497-(p.z-Z)/S;f=math.exp(-((abs(x)-30)/15)**2-((r-420)/20)**2);p.z+=5.5*S*f;p.x+=math.copysign(2.2*S*f,x);arr.append(p)
smile.append(key(mouth,'Original_Smile',arr))
ls=sc.view_layers[0].freestyle_settings.linesets[0];ls.select_by_collection=True;ls.collection=co;ls.collection_negation='EXCLUSIVE'
def setkeys(b,s):
 for k in blink:k.value=b
 for k in smile:k.value=s
 bpy.context.view_layer.update()
def audit(b,s):
 setkeys(b,s);dg=bpy.context.evaluated_depsgraph_get();bad=[]
 for o in sc.objects:
  if o.type!='MESH' or o.hide_render:continue
  ev=o.evaluated_get(dg);m=ev.to_mesh();m.calc_loop_triangles();n=0
  for t in m.loop_triangles:
   a,b1,c=(m.vertices[i].co for i in t.vertices)
   if (b1-a).cross(c-a).length*.5<1e-12:n+=1
  if n:bad.append((o.name,n))
  ev.to_mesh_clear()
 return {'blink':b,'smile':s,'zero_area':sum(n for _,n in bad),'affected':bad}
states=[audit(b,s) for s in (0.,1.) for b in (0.,.25,.5,.75,1.)]
cam=bpy.data.objects['A01 front'];sc.camera=cam;cam.data.ortho_scale=.43;target=Vector((0,0,1.55));sc.render.resolution_x=sc.render.resolution_y=768;sc.cycles.samples=8
def state(b,s,yaw):
 setkeys(b,s);a=math.radians(yaw);cam.location=target+Vector((2*math.sin(a),-2*math.cos(a),0));cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler()
state(0,0,0);bpy.ops.wm.save_as_mainfile(filepath=str((out/'recovered-original-blink-smile.blend').resolve()),compress=True)
for n,b,s,yaw in [('neutral',0,0,0),('half-blink',.5,0,0),('closed',1,0,0),('smile',0,1,0),('closed-quarter',1,0,45),('closed-profile',1,0,90),('smile-quarter',0,1,45)]:
 state(b,s,yaw);sc.render.filepath=str((out/('recovered-'+n+'.png')).resolve());bpy.ops.render.render(write_still=True)
(out/'receipt.json').write_text(json.dumps({'reconstruction_not_original_binary':True,'actual_blink_channels':len(blink),'actual_smile_channels':len(smile),'actual_blink_shape_objects':stats,'actual_smile_head_vertices':changed,'actual_combined_states':states,'actual_views':7,'art_accepted':False,'runtime_accepted':False},indent=2)+'\n')
