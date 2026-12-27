"""Reconstruct selected original A30 bust from executed artist control data
after workspace reset. Not the missing original binary. Genuine 3D surfaces,
original fixed UV paint; no reference image used in visible materials."""
from pathlib import Path
import bpy,bmesh,math,sys,json
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np
src,paint,out=map(Path,sys.argv[sys.argv.index('--')+1:]);out.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(src));sc=bpy.context.scene
S=.00065;X=256;Y=210;Z=1.435
def W(x,y,r):return Vector(((x-X)*S,(y-Y)*S,Z+(497-r)*S))
def xyz(v):return (v.co.x/S+X,v.co.y/S+Y,497-(v.co.z-Z)/S)
def smooth(a,b,x):
 t=max(0,min(1,(x-a)/(b-a)));return t*t*(3-2*t)
def lin(c):v=c/255.;return v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4
def col(c):return tuple(lin(x) for x in c)+(1,)
def mat(n,c):
 m=bpy.data.materials.new(n);m.use_nodes=True;nt=m.node_tree;nt.nodes.clear();e=nt.nodes.new('ShaderNodeEmission');e.inputs[0].default_value=col(c);o=nt.nodes.new('ShaderNodeOutputMaterial');nt.links.new(e.outputs[0],o.inputs[0]);return m
def tex(n,p):
 m=mat(n,(60,39,40));nt=m.node_tree;e=next(q for q in nt.nodes if q.type=='EMISSION');t=nt.nodes.new('ShaderNodeTexImage');t.image=bpy.data.images.load(str((paint/p).resolve()));t.image.pack();u=nt.nodes.new('ShaderNodeUVMap');u.uv_map='FateHairFlow';nt.links.new(u.outputs[0],t.inputs[0]);nt.links.new(t.outputs['Color'],e.inputs[0]);return m
hm=[tex('A11 | original curved lock '+str(i),f'original-curved-lock-{i}.png') for i in range(4)];fm=[tex('A13 | original front graphic paint '+str(i),f'original-front-sweep-{i}.png') for i in range(3)]
capmat=tex('A14 | original cohesive back atlas','original-back-collective.png')
def mesh(n,vs,fs,m,sub=0,solid=0,weld=False):
 d=bpy.data.meshes.new(n);d.from_pydata([tuple(p) for p in vs],[],fs);d.update();o=bpy.data.objects.new(n,d);sc.collection.objects.link(o);d.materials.append(m)
 if weld:
  bm=bmesh.new();bm.from_mesh(d);bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=1e-6);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(d);bm.free()
 for p in d.polygons:p.use_smooth=True
 if sub:s=o.modifiers.new('Editable artist surface','SUBSURF');s.levels=sub;s.render_levels=sub
 if solid:s=o.modifiers.new('Physical plate thickness','SOLIDIFY');s.thickness=solid
 return o
def uvgrid(o,N,rows):
 u=o.data.uv_layers.new(name='FateHairFlow')
 for p in o.data.polygons:
  for li in p.loop_indices:
   i,j=divmod(o.data.loops[li].vertex_index,N);u.data[li].uv=(j/(N-1),1-i/max(1,rows-1))
def sheet(n,rows,mat,N=5,camber=5,axis=1,phase=False,solid=.0014):
 v=[];f=[]
 for i,(a,b) in enumerate(rows):
  a,b=Vector(a),Vector(b)
  for j in range(N):
   t=j/(N-1);p=a.lerp(b,t);p[axis]+=camber*math.sin(math.pi*t)*(math.sin(math.pi*(i+.4)/(len(rows)+.1)) if phase else 1);v.append(W(*p))
 for i in range(len(rows)-1):
  for j in range(N-1):q=i*N+j;f.append((q,q+1,q+1+N,q+N))
 o=mesh(n,v,f,mat,2,solid);uvgrid(o,N,len(rows));return o
def evalmesh(o,name):
 bpy.context.view_layer.update();dep=bpy.context.evaluated_depsgraph_get();ev=o.evaluated_get(dep)
 d=bpy.data.meshes.new_from_object(ev,preserve_all_data_layers=True,depsgraph=dep)
 res=bpy.data.objects.new(name,d);sc.collection.objects.link(res);res.matrix_world=o.matrix_world.copy();o.hide_render=True;o.hide_set(True);return res
# A04 posterior control surface and A10 near-side ear corridor.
rings=[(35,245,35,180,285),(60,245,112,128,355),(105,245,155,115,409),(165,245,181,108,451),(245,245,192,190,474),(330,244,204,268,484),(415,245,211,265,490),(490,246,206,225,473),(557,247,184,216,440),(599,250,145,212,399),(617,250,96,198,320)]
v=[];f=[];N=17
for r,c,w,front,back in rings:
 for j in range(N):a=math.pi*j/(N-1);x=c+w*math.cos(a);y=front+(back-front)*math.sin(a)**.77;v.append(W(x,y,r))
for i in range(len(rings)-1):
 for j in range(N-1):q=i*N+j;f.append((q,q+1,q+1+N,q+N))
capsrc=mesh('Original posterior hair volume source',v,f,capmat,2,.002);uvgrid(capsrc,N,len(rings))
def corridor(o):
 for v in o.data.vertices:
  x,y,r=xyz(v)
  if x-X<65:continue
  if 255<r<412 and 205<y<321:
   q=max(0,1-abs(r-335)/82);v.co.y=(y+max(0,308-y)*q*.8-Y)*S
 o.data.update()
corridor(capsrc);cap=evalmesh(capsrc,'A10 flow | Original posterior hair volume')
# Actual front A04 artist controls reconstructed, fixed original front pigment.
frontrows=[
 [((309,166,43),(335,175,67)),((237,135,52),(321,114,92)),((168,112,88),(294,83,150)),((110,104,143),(270,65,209)),((75,97,208),(234,73,258)),((47,103,278),(186,82,286)),((34,112,334),(118,87,320)),((43,110,377),(47,107,372))],
 [((308,115,73),(322,126,94)),((260,88,105),(305,77,147)),((230,72,174),(281,58,215)),((203,76,239),(255,66,259)),((178,88,287),(224,78,280)),((152,91,307),(159,90,309))],
 [((300,82,94),(319,96,104)),((280,67,152),(302,74,157)),((261,63,216),(282,69,220)),((238,72,264),(260,71,268)),((214,85,306),(221,83,306))]
]
front=[]
for j,(n,rows) in enumerate(zip(['01 | dominant side-part sweep','02 | interior swept wedge','03 | narrow central swept fringe'],frontrows)):
 s=sheet(n+' source',rows,fm[j],5,-[12,8,4][j])
 if j<2:
  for v in s.data.vertices:
   x,y,r=xyz(v)
   if 255<r<335 and 128<x<227:v.co.x-=14*S*max(0,1-abs(r-290)/43)*max(0,min(1,(x-128)/35))
 o=evalmesh(s,'A13 front flow | '+n);front.append(o)
# Temporary supporting older side plates from selected actual A04 controls,
# solely to reproduce A11 surface-fitted art rails; hidden after fitting.
temp=[]
older=[
 [((316,153,54),(355,191,75)),((330,111,104),(398,173,143)),((348,106,167),(421,168,214)),((359,173,239),(433,232,278)),((367,220,311),(436,281,355)),((381,241,379),(426,293,438)),((398,247,455),(405,267,501)),((368,235,507),(369,235,509))],
 [((49,135,252),(102,112,256)),((32,145,337),(124,115,329)),((29,147,421),(126,113,417)),((42,150,502),(113,113,496)),((62,143,557),(122,113,552)),((91,130,597),(145,119,590)),((159,121,627),(161,121,627))],
 [((99,102,317),(135,98,334)),((82,105,387),(136,106,389)),((78,113,465),(130,110,466)),((93,118,521),(143,115,524)),((119,119,559),(164,115,557)),((178,112,568),(179,112,568))],
 [((394,205,272),(425,235,263)),((392,265,352),(441,300,348)),((393,265,423),(447,310,417)),((382,242,485),(432,287,492)),((352,208,543),(411,270,553)),((317,175,588),(378,235,597)),((302,168,590),(303,168,590))],
 [((377,219,328),(399,252,324)),((382,246,407),(414,280,414)),((374,219,478),(406,261,478)),((345,181,527),(384,222,531)),((312,168,549),(314,168,549))],
 [((91,333,96),(224,395,59)),((56,374,184),(211,469,165)),((42,390,295),(207,496,275)),((44,380,407),(208,490,390)),((62,381,510),(205,463,504)),((103,340,576),(219,402,581)),((183,292,606),(183,293,606))],
 [((248,359,44),(350,343,83)),((242,462,155),(404,386,190)),((241,492,274),(436,395,306)),((235,490,390),(438,393,430)),((234,463,499),(411,359,524)),((226,409,577),(370,307,587)),((276,321,608),(277,321,608))]
]
for i,rows in enumerate(older):
 s=sheet('Historical side supporting '+str(i),rows,hm[i%4],5,-[6,9,6,7,4,-4,-4][i])
 if i in (0,3,4):corridor(s)
 temp.append(evalmesh(s,'Supporting evaluated '+str(i)))
# A11 side rails follow actual cap mass via BVH.
def tree_for(objs):
 dep=bpy.context.evaluated_depsgraph_get();v=[];f=[]
 for o in objs:
  e=o.evaluated_get(dep);m=e.to_mesh();m.calc_loop_triangles();k=len(v);v.extend([o.matrix_world@p.co for p in m.vertices]);f.extend([tuple(k+j for j in t.vertices) for t in m.loop_triangles]);e.to_mesh_clear()
 return BVHTree.FromPolygons(v,f,all_triangles=True)
tree=tree_for([cap]+front+temp)
side_rails=[
 ([(135,72),(158,109),(183,163),(207,220),(239,273),(303,315),(315,375),(303,440),(267,505),(215,557),(181,587)],[(170,60),(209,96),(242,144),(267,207),(294,266),(333,310),(356,371),(344,445),(303,519),(247,565),(181,588)],0),
 ([(204,50),(227,77),(253,122),(278,189),(303,260),(330,329),(337,402),(318,480),(280,541),(229,584),(188,601)],[(251,42),(296,72),(322,116),(346,180),(371,255),(396,326),(399,400),(375,477),(329,551),(272,594),(188,602)],2),
 ([(294,45),(332,74),(358,121),(383,195),(404,268),(416,343),(406,424),(376,495),(333,550),(276,582)],[(338,53),(377,82),(407,125),(432,190),(459,260),(469,342),(455,421),(423,500),(375,550),(277,584)],1),
 ([(382,90),(414,128),(438,185),(455,247),(468,315),(474,386),(460,456),(438,509),(399,552),(365,576)],[(401,102),(442,149),(464,205),(482,267),(491,334),(493,398),(478,467),(451,527),(412,563),(366,577)],3)]
sideplates=[]
for k,(left,right,mi) in enumerate(side_rails):
 vs=[];fs=[];N=7
 for i,(a,b) in enumerate(zip(left,right)):
  for j in range(N):
   t=j/(N-1);y,r=np.asarray(a)*(1-t)+np.asarray(b)*t;h,_,_,_=tree.ray_cast(W(750,y,r),Vector((-1,0,0)))
   if h is None:h=W(X+142,y,r)
   else:h.x+=.00065+.0011*math.sin(math.pi*t)*math.sin(math.pi*(i+.4)/(len(left)+.1))
   vs.append(h)
 for i in range(len(left)-1):
  for j in range(N-1):q=i*N+j;fs.append((q,q+1,q+1+N,q+N))
 o=mesh('A11 | near-side sculpted plate '+str(k),vs,fs,hm[mi],2,.0012);uvgrid(o,N,len(left));sideplates.append(o)
for o in temp:o.hide_render=True;o.hide_set(True)
# Reconstruct exact A13 smooth root and A10 cheek contour ribbon.
rootrows=[((239,170,42),(327,205,48)),((253,135,64),(356,179,77)),((271,111,93),(380,167,114)),((286,99,121),(393,167,147)),((302,92,147),(405,175,177)),((324,96,165),(416,186,210)),((344,114,198),(425,210,246)),((354,139,236),(433,236,275)),((361,171,274),(437,265,310)),((369,205,302),(432,289,334))]
sheet('A13 | smooth hairline root',rootrows,fm[1],7,-8,solid=.0012)
sheet('A10 | cheek contour ribbon',[((354,144,178),(365,154,185)),((359,159,233),(370,170,238)),((369,175,295),(379,183,299)),((379,193,350),(388,200,354)),((389,210,411),(396,218,413)),((376,215,458),(383,224,461)),((349,205,501),(353,209,505)),((335,195,522),(336,196,522))],mat('Original soft ink strand',(46,30,32)),5,-2,solid=.00075)
# A16 and A18/24 actual frontal fringe edits.
for j,o in enumerate(front):
 for v in o.data.vertices:
  x,y,r=xyz(v);f=1-smooth(205,310,x);d=float(np.interp(r,[44,100,150,200,250,300,350,376],[0,0,13,30,54,68,39,0]))*f;v.co.y-=d*S
  if j<2 and 138<x<210 and 266<r<314:
   q=math.exp(-((r-292)/18)**2)*math.exp(-((x-175)/32)**2);v.co.z+=6*S*q;v.co.x-=4*S*q
  x,y,r=xyz(v)
  if j==0:rise=21*smooth(120,150,x)*(1-smooth(184,213,x))*smooth(249,275,r)*(1-smooth(312,335,r))
  elif j==1:rise=23*smooth(139,156,x)*(1-smooth(204,231,x))*smooth(249,275,r)*(1-smooth(313,336,r))
  else:rise=0
  v.co.z+=rise*S
 o.data.update()
# A16 sculpted cap/near-side, A19/A20 shortened/partial restored and A21 rear hem.
for o in [cap]+sideplates:
 for v in o.data.vertices:
  x,y,r=xyz(v);nx,ny,nr=x,y,r
  if o==cap:nx-=(1-smooth(55,175,x))*float(np.interp(r,[200,250,350,450,550,575,620],[0,8,9,17,23,22,5]))
  if o==cap or o in sideplates[2:]:nr-=28*smooth(500,615,r)*smooth(272,410,y)
  ny+=66*smooth(335,395,x)*smooth(190,242,y)*(1-smooth(305,360,y))*math.exp(-((r-348)/47)**2)
  if o==cap:
   nr-=.5*(17+42*(1-smooth(225,325,ny)))*smooth(505,610,nr)
   if ny>=310 and 510<=nr<=591:nr=min(589,nr+26*smooth(510,560,nr)*smooth(310,405,ny))
  elif o in sideplates[2:] and nr>=510 and ny>=340:nr=min(589,nr+15*smooth(510,560,nr)*smooth(340,420,ny))
  v.co=W(nx,ny,nr)
 o.data.update()
# Actual A20 crown/rear cleanup against cap.
ct=tree_for([cap])
for o in sideplates:
 for v in o.data.vertices:
  x,y,r=xyz(v)
  if r<120:
   w=1-smooth(85,120,r);h,_,_,_=ct.ray_cast(Vector((1,v.co.y,v.co.z)),Vector((-1,0,0)))
   if h is None:
    h,_,_,dist=ct.find_nearest(v.co)
    if h is not None and dist<.045:v.co=v.co.lerp(h+Vector((.0012,0,0)),w)
   elif v.co.x>h.x+.0017:v.co.x-=((v.co.x-h.x)-.0017)*w
  if y>320:
   h,_,_,_=ct.ray_cast(Vector((v.co.x,1,v.co.z)),Vector((0,-1,0)))
   if h is not None and v.co.y>h.y-.0006:v.co.y-=(v.co.y-h.y+.0006)*smooth(320,375,y)
 o.data.update()
# A22 actual connected right shoulder rails and A17 far bang underside.
outer=[((398,304,223),(429,353,244)),((418,325,280),(452,393,300)),((423,346,340),(456,414,354)),((421,312,396),(453,396,410)),((417,275,448),(452,355,459)),((407,227,500),(444,302,513)),((396,185,545),(435,244,560)),((391,157,578),(424,194,588)),((395,136,602),(419,158,609)),((410,130,620),(411,131,621))]
near=[((353,178,75),(378,236,93)),((372,193,126),(406,276,151)),((393,215,185),(425,304,206)),((409,241,240),(441,327,254)),((417,277,280),(448,350,292)),((420,309,320),(453,369,327)),((423,311,363),(451,379,369)),((416,271,405),(445,350,414)),((399,228,456),(432,301,465)),((378,188,504),(416,252,515)),((354,156,546),(395,207,557)),((331,139,576),(372,168,589)),((312,126,599),(337,140,608)),((309,124,612),(310,125,613))]
far=[((188,116,95),(213,163,108)),((163,75,145),(198,127,150)),((127,36,193),(165,100,200)),((102,17,238),(142,82,250)),((83,9,283),(121,72,294)),((73,20,313),(96,66,323)),((61,40,341),(82,64,346)),((49,56,366),(50,57,367))]
sheet('A17 | layered outer shoulder lobe',outer,hm[1],9,5,0,True,.0013)
sheet('A17 | near temple-to-shoulder swept lobe',near,hm[2],9,5,0,True,.0013)
sheet('A17 | far bang curved underside',far,hm[0],9,-4,0,True,.0013)
# A26 and A27 original far-side roots.
side_outer=[((210,146,65),(184,228,79)),((170,139,106),(137,253,133)),((118,148,159),(91,284,180)),((79,169,219),(48,307,241)),((52,195,276),(26,338,291)),((43,221,330),(18,356,353)),((41,236,381),(20,357,399)),((48,225,433),(31,334,456)),((59,203,486),(47,306,514)),((78,180,539),(70,263,562)),((100,157,580),(104,211,598)),((126,145,613),(139,169,620)),((145,141,625),(146,142,625))]
side_inner=[((186,156,110),(155,224,136)),((134,154,166),(109,248,193)),((90,166,218),(66,271,242)),((65,184,268),(42,291,291)),((55,199,323),(32,309,348)),((54,207,376),(35,314,399)),((64,204,430),(46,289,455)),((78,188,478),(63,264,504)),((103,165,524),(93,225,545)),((134,148,555),(138,192,567)),((169,145,574),(170,146,575))]
sheet('A26 | far temple continuous flowing broad plate',side_outer,hm[2],9,-5,0,True,.0013);sheet('A26 | far flowing side inner lobe',side_inner,hm[0],9,-4,0,True,.0013)
left_outer=[((186,146,104),(218,193,112)),((150,150,151),(184,211,165)),((105,153,205),(146,227,219)),((68,165,253),(121,230,265)),((46,171,301),(105,230,314)),((32,175,350),(101,226,365)),((22,180,400),(97,218,416)),((20,184,451),(103,212,466)),((30,186,502),(114,198,514)),((42,177,548),(128,184,557)),((67,167,582),(144,169,594)),((99,152,611),(154,153,620)),((131,148,625),(151,147,626)),((154,144,628),(155,145,628))]
left_inner=[((176,154,142),(203,193,158)),((143,159,189),(177,213,207)),((111,166,240),(150,220,259)),((92,172,292),(133,218,310)),((81,174,339),(122,211,354)),((82,177,389),(131,202,403)),((94,174,438),(144,188,450)),((112,165,478),(160,174,492)),((134,156,514),(177,162,530)),((159,148,548),(190,152,560)),((190,146,563),(191,147,564))]
sheet('A27 | continuous rooted left foreground lobe',left_outer,hm[2],9,-4,0,True,.0012);sheet('A27 | rooted left cheek taper',left_inner,hm[1],9,-3,0,True,.0012)
# Actual A26 undercoat clipped directly from original head surface.
head=bpy.data.objects['Fate Art A01 | independent face control cage'];m=head.data;m.calc_loop_triangles();angles=np.radians([0,30,60,90,120,150,180]);limit=[145,161,220,266,328,385,430]
def value(p):return 497-(p.z-Z)/S-float(np.interp(abs(math.atan2(p.x,-p.y)),angles,limit))
points=[];faces=[];ids={}
def add(p,n):
 q=p+n.normalized()*.0033;k=tuple(round(v,8) for v in q)
 if k not in ids:ids[k]=len(points);points.append(q)
 return ids[k]
def cut(a,b):
 p,n,f=a;q,m,g=b;t=f/(f-g);return p.lerp(q,t),n.lerp(m,t),0.
for tri in m.loop_triangles:
 seq=[(m.vertices[i].co.copy(),m.vertices[i].normal.copy(),value(m.vertices[i].co)) for i in tri.vertices];poly=[]
 for a,b in zip(seq,seq[1:]+seq[:1]):
  if a[2]<=0:poly.append(a)
  if (a[2]<=0)!=(b[2]<=0):poly.append(cut(a,b))
 if len(poly)<3:continue
 ix=[add(p,n) for p,n,f in poly]
 for j in range(1,len(ix)-1):
  if len({ix[0],ix[j],ix[j+1]})==3:faces.append((ix[0],ix[j],ix[j+1]))
mesh('A26 | independent scalp undercoat',points,faces,mat('A26 | warm chestnut root undercoat',(54,35,37)),0,.0015)
# A13 neck and A12 independent shadow pigment, continuous real skin.
skin=bpy.data.materials['A07 | skin toon base'];N=48;v=[];f=[]
neckrows=[(460,32,27,194),(489,46,35,190),(535,64,49,183),(571,73,54,186),(610,99,66,192),(650,132,73,198),(704,173,90,203),(748,184,96,210)]
for r,wx,wy,cy in neckrows:
 for j in range(N):a=2*math.pi*j/N;v.append(W(X+wx*math.cos(a),cy+wy*math.sin(a),r))
for i in range(len(neckrows)-1):
 for j in range(N):f.append((i*N+j,i*N+(j+1)%N,(i+1)*N+(j+1)%N,(i+1)*N+j))
neck=mesh('A09 | sculpted original neck/chest',v,f,skin,2)
size=256;a=np.linspace(0,2*math.pi,size)[None,:];r=np.linspace(748,472,size)[:,None];fr=np.maximum(0,-np.sin(a));ba=np.maximum(0,np.sin(a));lower=493+45*fr**3+7*ba
w=np.clip((lower-r)/2.5,0,1)*np.clip((r-472)/3.,0,1)*(1-.4*ba);pix=np.empty((size,size,4),np.float32);base=np.array(col((249,217,199))[:3]);sh=np.array(col((202,144,126))[:3]);pix[:,:,:3]=base[None,None,:]*(1-w[:,:,None])+sh[None,None,:]*w[:,:,None];pix[:,:,3]=1
im=bpy.data.images.new('A12 | tapered actual neck shadow',width=size,height=size,alpha=True,float_buffer=True);im.pixels.foreach_set(pix.ravel());im.pack()
m=mat('Original fixed neck pigment',(249,217,199));nt=m.node_tree;e=next(q for q in nt.nodes if q.type=='EMISSION');t=nt.nodes.new('ShaderNodeTexImage');t.image=im;nt.links.new(t.outputs[0],e.inputs[0]);neck.data.materials.clear();neck.data.materials.append(m)
u=neck.data.uv_layers.new(name='FixedNeckPigment')
oldrows=[472,493,535,571,610,650,704,748]
for p in neck.data.polygons:
 for li in p.loop_indices:
  idx=neck.data.loops[li].vertex_index;ri,j=divmod(idx,N);q=j/N
  if p.index%N==N-1 and j==0:q=1
  u.data[li].uv=(q,1-(oldrows[ri]-472)/276)
# A19 original white blouse and pointed 3D collar reconstructed.
cloth=mat('A19 | original white blouse',(240,238,241));shade=mat('A19 | original lavender fold',(190,185,200));dark=mat('A19 | seam ink',(152,145,166));light=mat('A19 | lapel lit white',(246,244,246))
rows=[(548,[(74,155),(90,179),(107,212),(118,251),(91,286),(45,296),(0,301)]),(575,[(79,135),(112,157),(154,188),(176,232),(147,281),(78,311),(0,319)]),(610,[(66,120),(122,137),(184,165),(216,225),(184,292),(96,336),(0,341)]),(645,[(42,111),(125,126),(211,155),(237,217),(207,302),(107,350),(0,357)]),(692,[(0,108),(119,114),(221,149),(248,216),(214,310),(111,355),(0,363)]),(756,[(0,96),(115,110),(220,153),(247,219),(212,313),(112,357),(0,365)]),(825,[(0,91),(119,108),(224,157),(251,225),(213,318),(115,357),(0,367)]),(900,[(0,94),(118,110),(225,160),(250,228),(215,323),(116,360),(0,370)])]
v=[];f=[];N=7
for sign in (-1,1):
 k=len(v)
 for r,pts in rows:v.extend([W(X+sign*x,y,r) for x,y in pts])
 for i in range(len(rows)-1):
  for j in range(N-1):q=k+i*N+j;f.append((q,q+1,q+1+N,q+N))
mesh('A19 | continuous original white blouse torso',v,f,cloth,1,.0016,True)
for sign in (-1,1):
 def P(x,y,r):return W(X+sign*x,y,r)
 pts=[P(72,151,548),P(84,179,550),P(116,191,577),P(137,147,613),P(132,112,694),P(52,103,627),P(0,106,692),P(56,123,599),P(73,145,568)];leaf=mesh('A19 | actual pointed lapel '+str(sign),pts,[(0,1,8),(1,2,7,8),(2,3,5,7),(3,4,5),(5,6,7)],light,0,.0012);leaf.data.materials.append(shade);leaf.data.polygons[-1].material_index=1
 mesh('A19 | collar underside '+str(sign),[P(73,151,548),P(62,130,592),P(52,103,627),P(0,106,692),P(10,110,678),P(64,126,618),P(79,151,568)],[(0,1,6),(1,2,5,6),(2,3,4,5)],shade)
 mesh('A19 | lapel seam '+str(sign),[P(132,111,694),P(53,102,626),P(52,102,629),P(129,111,694)],[(0,1,2,3)],dark)
 mesh('A19 | shoulder fold '+str(sign),[P(154,155,618),P(214,145,649),P(177,147,643),P(148,151,625)],[(0,1,2,3)],shade)
# A23 actual independent art key, preserve original pigment color.
key=Vector((-.35,-.78,.52)).normalized();profiles={'skin':[(0,(.94,.87,.87)),(.35,(.98,.94,.93)),(.54,(1,1,1))],'hair':[(0,(.75,.69,.71)),(.25,(.87,.84,.87)),(.52,(1,1,1))],'cloth':[(0,(.73,.71,.83)),(.32,(.87,.84,.93)),(.56,(1,1,1))],'ink_eye':[(0,(.98,.96,.97)),(.6,(1,1,1))]}
mats={}
for o in sc.objects:
 if o.type!='MESH' or o.hide_render:continue
 role='skin' if o.name.startswith(('Fate Art A01','A09 | sculpted','Original ear')) else 'cloth' if o.name.startswith('A19') else 'ink_eye' if o.name.startswith(('Eye aperture','A18')) else 'hair'
 for m in o.data.materials:
  if m and m.use_nodes:mats[m.name]=(m,role)
for name,(m,role) in mats.items():
 nt=m.node_tree;e=next((q for q in nt.nodes if q.type=='EMISSION'),None)
 if not e:continue
 base=e.inputs[0];old=base.links[0].from_socket if base.is_linked else None;default=tuple(base.default_value)
 if base.is_linked:nt.links.remove(base.links[0])
 geom=nt.nodes.new('ShaderNodeNewGeometry');dot=nt.nodes.new('ShaderNodeVectorMath');dot.operation='DOT_PRODUCT';dot.inputs[1].default_value=key;nt.links.new(geom.outputs['Normal'],dot.inputs[0]);r=nt.nodes.new('ShaderNodeValToRGB');r.color_ramp.interpolation='EASE';r.color_ramp.elements.remove(r.color_ramp.elements[1]);p,c=profiles[role][0];r.color_ramp.elements[0].position=p;r.color_ramp.elements[0].color=(*c,1)
 for p,c in profiles[role][1:]:q=r.color_ramp.elements.new(p);q.color=(*c,1)
 nt.links.new(dot.outputs['Value'],r.inputs['Fac']);mul=nt.nodes.new('ShaderNodeMixRGB');mul.blend_type='MULTIPLY';mul.inputs[0].default_value=1
 if old:nt.links.new(old,mul.inputs[1])
 else:mul.inputs[1].default_value=default
 nt.links.new(r.outputs[0],mul.inputs[2]);nt.links.new(mul.outputs[0],base)
sc.render.use_freestyle=True;ls=sc.view_layers[0].freestyle_settings.linesets[0];ls.select_silhouette=True;ls.select_border=False;ls.select_crease=False;ls.select_external_contour=True;ls.linestyle.color=(.11,.065,.067);ls.linestyle.thickness=.8
cam=bpy.data.objects['A01 front'];sc.camera=cam;cam.data.ortho_scale=.5;target=Vector((0,0,1.52));sc.render.resolution_x=sc.render.resolution_y=768
bpy.ops.wm.save_as_mainfile(filepath=str((out/'recovered-original-bust.blend').resolve()),compress=True)
for n,yaw,pitch in [('front',0,0),('quarter',45,0),('profile',90,0),('opposite',270,0),('rear',180,0),('pitch',35,25)]:
 a=math.radians(yaw);p=math.radians(pitch);cam.location=target+Vector((2*math.sin(a)*math.cos(p),-2*math.cos(a)*math.cos(p),2*math.sin(p)));cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler();sc.render.filepath=str((out/('recovered-'+n+'.png')).resolve());bpy.ops.render.render(write_still=True)
# Actual geometry/art provenance audit.
dep=bpy.context.evaluated_depsgraph_get();nvert=ntri=nmesh=0;bad=[];refs=[]
for o in sc.objects:
 if o.type!='MESH' or o.hide_render:continue
 nmesh+=1;e=o.evaluated_get(dep);d=e.to_mesh();d.calc_loop_triangles();nvert+=len(d.vertices);ntri+=len(d.loop_triangles);n=0
 for t in d.loop_triangles:
  a,b,c=(d.vertices[i].co for i in t.vertices)
  if (b-a).cross(c-a).length*.5<1e-12:n+=1
 if n:bad.append((o.name,n))
 e.to_mesh_clear()
 for mat in o.data.materials:
  if mat and mat.use_nodes:
   for node in mat.node_tree.nodes:
    if node.type=='TEX_IMAGE' and node.image:refs.append(node.image.name)
(out/'receipt.json').write_text(json.dumps({'reconstruction_not_original_binary':True,'actual_visible_meshes':nmesh,'evaluated_vertices':nvert,'evaluated_triangles':ntri,'degenerate_triangles':bad,'visible_image_refs':len(refs),'private_material_references':[n for n in refs if 'private-' in n],'actual_views':6,'art_accepted':False,'runtime_accepted':False},indent=2)+'\n')
