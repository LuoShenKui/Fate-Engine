"""Recover original reference-guided art geometry after cloud workspace reset.
Reconstruct from previously executed A01/A02/A07/A15/A18/A29/A30 artist
control data and operations. Not the missing original binary: visual rebuild.
No external model, no visible reference image, no native runtime acceptance.
Blender -- script.py -- output-dir (optional former reference path before output is ignored)
"""
import bpy,bmesh,math,sys,json
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np
args=sys.argv[sys.argv.index('--')+1:]
if len(args) not in (1,2):raise ValueError('Pass output directory; private reference pixels are not required')
out=Path(args[-1]);out.mkdir(parents=True,exist_ok=True)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
sc=bpy.context.scene;S=.00065;X=256;Y=210;Z=1.435
def W(x,y,r):return Vector(((x-X)*S,(y-Y)*S,Z+(497-r)*S))
def mat(n,c):
 m=bpy.data.materials.new(n);m.diffuse_color=(*c,1);return m
def lin(c):
 v=c/255.;return v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4
def color(c):return tuple(lin(x) for x in c)+(1,)
def emission(n,c):
 m=bpy.data.materials.new(n);m.diffuse_color=color(c);m.use_nodes=True;nt=m.node_tree;nt.nodes.clear();e=nt.nodes.new('ShaderNodeEmission');e.inputs[0].default_value=color(c);o=nt.nodes.new('ShaderNodeOutputMaterial');nt.links.new(e.outputs[0],o.inputs[0]);return m
def mesh(n,vs,fs,material=None):
 d=bpy.data.meshes.new(n);d.from_pydata([tuple(p) for p in vs],[],fs);d.update();o=bpy.data.objects.new(n,d);sc.collection.objects.link(o)
 if material:d.materials.append(material)
 for p in d.polygons:p.use_smooth=True
 bm=bmesh.new();bm.from_mesh(d);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(d);bm.free();return o
skin=emission('A07 | skin toon base',(249,217,199));ink=emission('A07 | soft brown ink',(51,31,32))
# Exact manually authored A01 control rails, not old B mesh.
rows=[
 (78, [(0,145),(26,147),(50,155),(75,177),(94,215),(92,257),(68,300),(36,323),(0,329)]),
 (120,[(0,121),(33,123),(67,138),(94,160),(117,210),(115,262),(89,311),(46,342),(0,350)]),
 (169,[(0,104),(36,106),(73,120),(101,149),(126,206),(124,267),(100,324),(53,356),(0,365)]),
 (222,[(0,88),(37,95),(73,110),(105,146),(127,204),(125,269),(101,329),(55,364),(0,374)]),
 (266,[(0,85),(29,92),(67,107),(104,136),(125,197),(125,266),(99,328),(56,360),(0,369)]),
 (299,[(0,87),(28,105),(64,119),(102,143),(123,191),(123,263),(96,320),(52,353),(0,360)]),
 (329,[(0,76),(28,99),(63,109),(100,139),(120,187),(118,250),(92,309),(50,340),(0,345)]),
 (363,[(0,54),(22,83),(62,105),(97,131),(111,183),(109,244),(84,292),(45,322),(0,329)]),
 (386,[(0,75),(19,84),(59,103),(89,132),(99,178),(96,230),(75,273),(39,302),(0,312)]),
 (410,[(0,76),(22,90),(53,110),(80,135),(89,175),(87,215),(64,255),(36,282),(0,292)]),
 (430,[(0,88),(21,92),(47,117),(67,141),(75,176),(74,211),(56,245),(29,264),(0,276)]),
 (454,[(0,95),(16,108),(36,132),(51,155),(58,187),(57,211),(44,232),(25,247),(0,255)]),
 (477,[(0,103),(11,116),(22,140),(30,163),(33,185),(34,205),(27,221),(15,235),(0,238)]),
 (493,[(0,109),(5,123),(9,143),(13,161),(15,181),(15,199),(12,215),(7,225),(0,228)]),
]
v=[];f=[];rings=[]
for r,half in rows:
 p=[W(X+x,y,r) for x,y in half]+[W(X-x,y,r) for x,y in half[-2:0:-1]]
 rings.append(list(range(len(v),len(v)+len(p))));v.extend(p)
n=len(rings[0])
for a,b in zip(rings,rings[1:]):
 for j in range(n):f.append((a[j],a[(j+1)%n],b[(j+1)%n],b[j]))
for ring,rev in [(rings[0],True),(rings[-1],False)]:
 cen=tuple(sum(v[i][k] for i in ring)/n for k in range(3));i=len(v);v.append(cen)
 for j in range(n):f.append((ring[j],ring[(j+1)%n],i) if not rev else (ring[(j+1)%n],ring[j],i))
head=mesh('Fate Art A01 | independent face control cage',v,f,skin)
# A02 crown sculpt and subdivision.
zmax=max(v.co.z for v in head.data.vertices)
for v in head.data.vertices:
 if v.co.z>zmax-.026:
  t=(v.co.z-(zmax-.026))/.026;v.co.x*=1-.23*t;v.co.y=.022+(v.co.y-.022)*(1-.14*t);v.co.z+=.015*t*(1-min(1,abs(v.co.x)/.065))
bpy.context.view_layer.objects.active=head;head.select_set(True);s=head.modifiers.new('Editable subdivision study','SUBSURF');s.levels=2;s.render_levels=2;bpy.ops.object.modifier_apply(modifier=s.name)
tree=BVHTree.FromObject(head,bpy.context.evaluated_depsgraph_get())
def point(x,r,offset=0):
 p,_,_,_=tree.ray_cast(W(x,-100,r),Vector((0,1,0)))
 if p is None:raise ValueError(('outside face',x,r))
 p.y+=offset;return p
outline=[(285,307),(294,299),(305,292),(316,287),(329,286),(341,289),(353,296),(361,300),(355,310),(347,318),(335,324),(320,327),(307,324),(295,318),(287,312)]
eye_rings={}
for sign in (1,-1):
 poly=[(X+sign*(p[0]-X),p[1]) for p in outline];pts=[point(*p) for p in poly];n=len(pts)
 v=[Vector((p.x,-.2,p.z)) for p in pts]+[p+Vector((0,.018,0)) for p in pts]
 f=[tuple(range(n-1,-1,-1)),tuple(range(n,2*n))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
 cut=mesh('Eye aperture boolean sculpt',v,f);s=head.modifiers.new('Actual aperture','BOOLEAN');s.operation='DIFFERENCE';s.solver='EXACT';s.object=cut;bpy.context.view_layer.objects.active=head;bpy.ops.object.modifier_apply(modifier=s.name);bpy.data.objects.remove(cut,do_unlink=True)
 cx=X+sign*(321-X);cz=307.
 def surface(x,z):
  r=((x-cx)/39)**2+((z-cz)/24)**2
  return point(x,z,.0018-.0040*max(0,1-r))
 eye_rings[sign]=[surface(*p) for p in poly]
# A07 actual reference sagittal profile corrections.
guide=np.array([(148,113),(180,100),(212,88),(257,84),(283,90),(314,85),(343,74),(363,55),(387,75),(400,76),(416,88),(427,89),(440,96),(473,102),(486,109)],float);guide[:,0]+=10
vs=np.array([v.co[:] for v in head.data.vertices],float);row=497-(vs[:,2]-Z)/S;x=vs[:,0]/S;y=vs[:,1]/S+Y
fc=(np.abs(x)<5)&(y<170);r0=row[fc];y0=y[fc];order=np.argsort(r0);r0=r0[order];y0=y0[order]
def current_min(r):
 near=np.abs(r0-r)<5;return float(y0[near].min()) if near.any() else float(np.interp(r,r0,y0))
correction=np.array([target-current_min(r) for r,target in guide]);width_data=np.array([[158,27],[275,17],[324,15],[353,19],[373,18],[397,25],[426,36],[463,43],[496,43]])
new=vs.copy()
for i,(r,px,py) in enumerate(zip(row,x,y)):
 if r<158 or r>495 or py>155:continue
 width=float(np.interp(r,width_data[:,0],width_data[:,1]))
 if abs(px)>width:continue
 weight=(1-(abs(px)/width)**2)**2
 if 275<r<337 and abs(px)>11:weight*=.1
 delta=max(-18,min(18,float(np.interp(r,guide[:,0],correction))));new[i,1]+=delta*S*weight
for i,(r,px,py) in enumerate(zip(row,x,y)):
 if 421<=r<=493 and py<210:new[i,0]*=1+np.interp(r,[421,448,475,493],[0,.03,.14,.10])
for v,p in zip(head.data.vertices,new):v.co=p
head.data.update()
# A15 cheek and jaw art sculpt, preserves actual aperture area.
rkeys=[327,345,370,390,410,430,450,465,480,493];fkeys=[0,.045,.12,.20,.23,.20,.12,.045,.025,0]
for v in head.data.vertices:
 r=497-(v.co.z-Z)/S;x=v.co.x/S;y=v.co.y/S+Y
 if r<327 or r>493 or y>245:continue
 v.co.x+=v.co.x*np.interp(r,rkeys,fkeys)*min(1,abs(x)/38)*max(0,min(1,(245-y)/65))
head.data.update()
def bvh(o):
 m=o.data;m.calc_loop_triangles();return BVHTree.FromPolygons([v.co for v in m.vertices],[tuple(t.vertices) for t in m.loop_triangles],all_triangles=True)
ht=bvh(head)
# Original authored pigment maps are supplied by independent local script.
def image_material(n,p,uvname):
 m=emission(n,(255,255,255));nt=m.node_tree;e=next(q for q in nt.nodes if q.type=='EMISSION');t=nt.nodes.new('ShaderNodeTexImage');t.image=bpy.data.images.load(str((out/p).resolve()));t.image.pack();uv=nt.nodes.new('ShaderNodeUVMap');uv.uv_map=uvname;nt.links.new(uv.outputs[0],t.inputs['Vector']);nt.links.new(t.outputs['Color'],e.inputs[0]);return m
def uvmap(o,name,func):
 u=o.data.uv_layers.new(name=name)
 for p in o.data.polygons:
  for li in p.loop_indices:u.data[li].uv=func(o.data.vertices[o.data.loops[li].vertex_index].co)
 o.data.uv_layers.active=u
face=image_material('A14 | independently authored fixed face pigment','original-bishoujo-face.png','FixedFacePigment')
uvmap(head,'FixedFacePigment',lambda v:((v.x/S+X)/460,1-(497-(v.z-Z)/S)/630))
head.data.materials.clear();head.data.materials.append(face);head.data.materials.append(skin)
for p in head.data.polygons:p.material_index=0 if p.normal.y<-.15 else 1
eye_mat=image_material('A14 | independently authored fixed iris','original-bishoujo-iris.png','FixedCornealAlbedo')
# A29 monotone horizontal orbital rows retaining original ring coordinates.
xf=[285,294,305,315,325,335,341,351,361];yf=[103,106,110,112,115,118,122,140,157]
def D(x):return float(np.interp(x,xf,yf))
eyes={}
for sign in (1,-1):
 ring=[(X+sign*p.x/S,p.y/S+Y,497-(p.z-Z)/S) for p in eye_rings[sign]]
 limits=sorted(set(round(p[2],7) for p in ring));rows=sorted(set(limits+list(np.arange(limits[0],limits[-1],1.8))))
 vs=[];fs=[];ids_all=[]
 for rr in rows:
  hits=[]
  for a,b in zip(ring,ring[1:]+ring[:1]):
   if abs(a[2]-b[2])<1e-8:
    if abs(rr-a[2])<1e-6:hits.extend([(a[0],a[1]),(b[0],b[1])])
   elif min(a[2],b[2])-1e-6<=rr<=max(a[2],b[2])+1e-6:
    q=max(0,min(1,(rr-a[2])/(b[2]-a[2])));hits.append((a[0]+(b[0]-a[0])*q,a[1]+(b[1]-a[1])*q))
  if not hits:continue
  xl,yl=min(hits,key=lambda a:a[0]);xr,yr=max(hits,key=lambda a:a[0])
  if xr-xl<1e-5:ids_all.append([len(vs)]);vs.append(W(X+sign*(xl-X),yl,rr));continue
  ids=[]
  for j in range(21):
   t=j/20;x=xl+(xr-xl)*t;den=D(xr)-D(xl);g=(D(x)-D(xl))/den if abs(den)>1e-6 else t;y=yl+(yr-yl)*g
   ids.append(len(vs));vs.append(W(X+sign*(x-X),y,rr))
  ids_all.append(ids)
 for a,b in zip(ids_all,ids_all[1:]):
  if len(a)==1 and len(b)>1:
   for j in range(len(b)-1):fs.append((a[0],b[j],b[j+1]))
  elif len(b)==1 and len(a)>1:
   for j in range(len(a)-1):fs.append((a[j],a[j+1],b[0]))
  elif len(a)==len(b):
   for j in range(len(a)-1):fs.append((a[j],a[j+1],b[j+1],b[j]))
 o=mesh('Eye aperture white '+str(sign),vs,fs,eye_mat)
 uvmap(o,'FixedCornealAlbedo',lambda v:((X+sign*v.x/S-280)/86,1-(497-(v.z-Z)/S-280)/52));eyes[sign]=o
# A18 upper ink and brow, actual A30 taper, physical mesh positions bound to
# the reconstructed eye/head depth. No old eyeliner or reference pixels.
upper=[(283,308),(291,298),(305,288),(319,282),(333,282),(346,286),(357,291),(370,292),(374,290)]
lower=[(283,308),(293,306),(306,299),(320,294),(333,294),(347,297),(358,303),(366,307),(374,290)]
bup=[(278,267),(287,257),(305,251),(326,251),(342,255),(352,262)]
blo=[(278,267),(291,265),(306,259),(326,257),(342,260),(352,262)]
def sample(poly):
 p=np.asarray(poly,float);outp=[]
 for i in range(len(p)-1):
  a,b,c,d=p[max(0,i-1)],p[i],p[i+1],p[min(len(p)-1,i+2)]
  for j in range(5):
   t=j/5;outp.append(.5*((2*b)+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t*t*t))
 return outp+[p[-1]]
def smooth(a,b,x):q=max(0,min(1,(x-a)/(b-a)));return q*q*(3-2*q)
for sign in (1,-1):
 et=bvh(eyes[sign])
 def actual(x,r,prefer,outer=False):
  if outer:
   w=smooth(349,368,x);x-=5*w;center=296+.10*(x-355);r=center+(r-center)*(1-.4*w)
  p=W(X+sign*(x-X),0,r);hits=[]
  for t in ((ht,et) if prefer else (ht,)):
   h,_,_,_=t.ray_cast(Vector((p.x,-1,p.z)),Vector((0,1,0)))
   if h is not None:hits.append(h)
  if hits:p=min(hits,key=lambda h:h.y)
  else:p.y=-.055
  p.y-=.00048;return p
 def strip(n,a,b,prefer,outer=False):
  vs=[];fs=[]
  for p,q in zip(sample(a),sample(b)):vs.extend([actual(*p,prefer,outer),actual(*q,prefer,outer)])
  for i in range(len(vs)//2-1):fs.append((2*i,2*i+1,2*i+3,2*i+2))
  o=mesh(n,vs,fs,ink);bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=1e-8);bmesh.ops.dissolve_degenerate(bm,edges=list(bm.edges),dist=1e-8);bm.to_mesh(o.data);bm.free();o.data.update()
 strip('A18 | sculpted tapered upper lash '+str(sign),upper,lower,True,True)
 strip('A18 | sculpted tapered eyebrow '+str(sign),bup,blo,False)
 for i,poly in enumerate([[(347,322),(351,320),(354,323)],[(354,319),(358,317),(360,320)],[(305,327),(309,326),(312,328)]]):
  mesh('A18 | delicate lower lash '+str(sign)+':'+str(i),[actual(x,r,True) for x,r in poly],[(0,1,2)],ink)
 for i,poly in enumerate([[(348,288),(354,288),(358,284)],[(359,291),(365,291),(369,287)]]):
  mesh('A18 | graphic upper flare '+str(sign)+':'+str(i),[actual(x,r,False,True) for x,r in poly],[(0,1,2)],ink)
# A07 original cartilage ears and A13 outward clearance sculpt. Original A14 ear pigment.
outer=[(246,310),(254,300),(268,294),(282,299),(291,311),(296,326),(292,340),(283,353),(271,359),(262,373),(249,376),(237,369),(233,353),(235,330)]
inner=[(252,318),(259,309),(268,305),(279,309),(284,319),(286,328),(283,339),(275,345),(267,351),(259,362),(253,365),(246,359),(243,349),(245,333)]
earmat=image_material('A14 | original ear cartilage pigment','original-ear-albedo.png','FateEarPigment')
for sign in (1,-1):
 vs=[];fs=[];n=len(outer)
 for ring,rx in [(outer,126),(inner,134)]:
  for j,(y,r) in enumerate(ring):
   dx=rx-5*(j in (0,11,12,13));vs.append(W(X+sign*dx,y,r+10))
 c=len(vs);vs.append(W(X+sign*120,266,348))
 for j in range(n):k=(j+1)%n;fs.extend([(j,k,n+k,n+j),(n+j,n+k,c)])
 back=len(vs);vs.append(W(X+sign*112,265,347))
 for j in range(n):fs.append((j,back,(j+1)%n))
 o=mesh('Original ear '+str(sign),vs,fs,earmat)
 for v in o.data.vertices:
  x=abs(v.co.x)/S;v.co.x+=sign*S*(4+max(0,min(1,(x-112)/25))*4)
 uvmap(o,'FateEarPigment',lambda v:((v.y/S+Y-230)/70,1-(497-(v.z-Z)/S-300)/95))
 s=o.modifiers.new('Cartilage sculpt subdivision','SUBSURF');s.levels=2;s.render_levels=2
# Private user reference may be viewed as original guide, but is NOT packed
# as any visible material. Keep external path local; remove viewport guide
# altogether from durable portable output so private pixels are not stored.
# Actual camera alignment and default neutral portrait.
def camera(n,at):
 d=bpy.data.cameras.new(n);o=bpy.data.objects.new(n,d);sc.collection.objects.link(o);o.location=at;o.rotation_euler=(Vector((0,0,1.52))-o.location).to_track_quat('-Z','Y').to_euler();d.type='ORTHO';d.ortho_scale=.50;return o
cams=[camera('A01 front',(0,-2,1.52)),camera('A01 quarter',(1.414,-1.414,1.52)),camera('A01 profile',(2,0,1.52)),camera('A10 rear',(0,2,1.52))]
sc.camera=cams[0];sc.render.engine='CYCLES';sc.cycles.device='CPU';sc.cycles.samples=8;sc.cycles.use_denoising=False;sc.view_settings.view_transform='Standard';sc.view_settings.look='None';sc.render.dither_intensity=0
sc.world.use_nodes=True;bg=sc.world.node_tree.nodes.get('Background');bg.inputs['Color'].default_value=color((237,234,231));bg.inputs['Strength'].default_value=1
sc.render.resolution_x=768;sc.render.resolution_y=768;sc.render.resolution_percentage=100
bpy.ops.wm.save_as_mainfile(filepath=str((out/'recovered-original-head.blend').resolve()),compress=True)
for c in cams[:3]:
 sc.camera=c;sc.render.filepath=str((out/(c.name.replace('A01 ','head-')+'.png')).resolve());bpy.ops.render.render(write_still=True)
(out/'receipt.json').write_text(json.dumps({'reconstruction_not_original_binary':True,'original_head_vertices':len(head.data.vertices),'original_eye_vertices':[len(e.data.vertices) for e in eyes.values()],'original_ear_meshes':2,'visible_private_reference_pigment':False,'runtime_accepted':False,'art_accepted':False},indent=2)+'\n')
