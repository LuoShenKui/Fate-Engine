"""One explicitly approved reference-informed original eye-only diagnostic.
Immutable prior rejected skin, existing curved sclera geometry, new artist-
directed clipped iris contour + separate tapered eyelid/lash ribbons.
No external source geometry/pixels, no native signing or art acceptance."""
import bpy,sys,json,hashlib,math,struct,zlib
from pathlib import Path
from collections import Counter
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np
src,base_receipt,witness,eye_review_module,workbench_module,out=map(Path,sys.argv[sys.argv.index('--')+1:])
sys.path.insert(0,str(eye_review_module.parent));sys.path.insert(0,str(workbench_module.parent))
import fate_artist_eye_patch as ep
from fate_face_retopology_workbench import canonical as digest,edge
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
EXPECTED='ccc0f79ee19507b04e8d8e15ddf59a32cce99e9ff0cbb5f170d9c72ee6289da7'
W_SHA='37f0d8b2d09c94c0600cab156b8ad17bbe92ba102a446a27706b7696f00e6725'
r0=json.loads(base_receipt.read_text());assert sha(src)==EXPECTED==r0['candidate_sha256'] and sha(witness)==W_SHA==r0['rim_witness_sha256'];W=json.loads(witness.read_text());out.mkdir(exist_ok=False)
bpy.ops.wm.open_mainfile(filepath=str(src.resolve()),use_scripts=False);s=bpy.context.scene
skin=s.objects['Fate_Artist_CC0_MaturePrimary02Retopo_SkinDraft']
def object_digest(o,mat=True):
 m=o.data;return digest({'verts':[list(v.co)for v in m.vertices],'faces':[list(p.vertices)for p in m.polygons],'uv':{a.name:[list(q.uv)for q in a.data]for a in m.uv_layers},'groups':[(g.index,g.name)for g in o.vertex_groups],'weights':[[(g.group,g.weight)for g in v.groups]for v in m.vertices],'materials':[x.name for x in m.materials]if mat else None,'mat_indices':[p.material_index for p in m.polygons],'matrix':[list(x)for x in o.matrix_world],'mods':[(x.name,x.type,x.levels if x.type=='SUBSURF'else None,x.render_levels if x.type=='SUBSURF'else None)for x in o.modifiers]})
skin_before=object_digest(skin)
def tree(obj,m=None):
 m=m or obj.data;m.calc_loop_triangles();v=[obj.matrix_world@q.co for q in m.vertices];t=[tuple(q.vertices)for q in m.loop_triangles];return BVHTree.FromPolygons(v,t,all_triangles=True)
raw=tree(skin);mods=[(m,m.levels,m.render_levels)for m in skin.modifiers if m.type=='SUBSURF']
for m,x,y in mods:m.levels=m.render_levels=1
bpy.context.view_layer.update();o=skin.evaluated_get(bpy.context.evaluated_depsgraph_get());m=o.to_mesh();ev=tree(o,m);o.to_mesh_clear()
for m,x,y in mods:m.levels=x;m.render_levels=y
bpy.context.view_layer.update();assert object_digest(skin)==skin_before
def smooth(a,b,x):
 t=np.clip((x-a)/(b-a),0,1);return t*t*(3-2*t)
def png(p,img):
 h,w,_=img.shape
 def c(k,d):return struct.pack('>I',len(d))+k+d+struct.pack('>I',zlib.crc32(k+d)&0xffffffff)
 raw=b''.join(b'\0'+q.tobytes()for q in img[::-1]);p.write_bytes(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',w,h,8,6,0,0,0))+c(b'sRGB',b'\0')+c(b'IDAT',zlib.compress(raw,9))+c(b'IEND',b''))
def mat(name,role,mode,tex):
 q=bpy.data.materials.new(name);q.use_nodes=True;q[ep.LAYER]=role;q[ep.ALPHA]=mode;q.surface_render_method='BLENDED'if mode=='BLEND'else'DITHERED';bs=next(x for x in q.node_tree.nodes if x.type=='BSDF_PRINCIPLED');bs.inputs['Roughness'].default_value=.83;bs.inputs['Specular IOR Level'].default_value=.08
 im=bpy.data.images.load(str(tex.resolve()),check_existing=False);im.colorspace_settings.name='sRGB';im.pack();t=q.node_tree.nodes.new('ShaderNodeTexImage');t.image=im;t.interpolation='Linear';q.node_tree.links.new(t.outputs['Color'],bs.inputs['Base Color'])
 if mode=='BLEND':q.node_tree.links.new(t.outputs['Alpha'],bs.inputs['Alpha'])
 q.node_tree.nodes.active=t;q.diffuse_color=(.30,.19,.26,1.);return q,im
def grid(w,h):
 return np.meshgrid((np.arange(w)+.5)/w,(np.arange(h)+.5)/h)
def image_rgba(rgb,alpha):
 a=np.empty((*alpha.shape,4),np.uint8);a[:,:,:3]=np.clip(rgb,0,255).astype(np.uint8);a[:,:,3]=(np.clip(alpha,0,1)*255).astype(np.uint8);return a
def mix(a,b,t):return a*(1-t[...,None])+np.asarray(b)*t[...,None]
def sclera_color():
 u,v=grid(512,512);a=np.broadcast_to([244.,237.,229.],(*u.shape,3)).copy();a=mix(a,[193.,174.,175.],smooth(.70,.98,v)*.45);return image_rgba(a,np.ones(u.shape))
# Deliberately authored cubic curve handles in eye-local mm, nasal to
# temporal asymmetric canthus. Upper clipped edge follows current real
# upper aperture rather than an entire circular disk.
IRIS_CURVES=[
 ((-10.55,3.6),(-10.60,6.6),(-9.0,8.7),(-7.0,9.75)),
 ((-7.0,9.75),(-4.3,10.8),(-1.2,11.45),(1.0,11.35)),
 ((1.0,11.35),(4.4,11.3),(7.7,10.0),(9.1,8.4)),
 ((9.1,8.4),(11.1,6.3),(11.4,3.7),(10.55,1.0)),
 ((10.55,1.0),(9.9,-2.5),(7.2,-5.0),(3.0,-6.03)),
 ((3.0,-6.03),(-.7,-6.65),(-4.5,-6.17),(-7.55,-4.4)),
 ((-7.55,-4.4),(-10.0,-2.6),(-11.0,.4),(-10.55,3.6))]
CENTER=np.array((0.,.00385))
def bezier(c,t):
 c=np.asarray(c);return (1-t)**3*c[0]+3*(1-t)**2*t*c[1]+3*(1-t)*t*t*c[2]+t**3*c[3]
def curve_outline(sign):
 a=np.array([bezier(c,j/7)for c in IRIS_CURVES for j in range(7)])*.001;a[:,0]*=sign
 if ep.signed_area(a.tolist())<0:a=a[::-1]
 return a
def bounds(rows):
 a=np.array(rows);lo=a[:,:2].min(0);hi=a[:,:2].max(0);return lo-(hi-lo)*.035,hi+(hi-lo)*.035
def disk(name,rows,hub,frame,material,bounds_):
 n=len(rows[0]);nr=len(rows);pts=[q for row in rows for q in row]+[hub];faces=[(r*n+j,r*n+(j+1)%n,(r+1)*n+(j+1)%n,(r+1)*n+j)for r in range(nr-1)for j in range(n)]+[(nr*n,(nr-1)*n+j,(nr-1)*n+(j+1)%n)for j in range(n)]
 m=bpy.data.meshes.new(name);m.from_pydata([tuple(frame@Vector(q))for q in pts],[],faces);m.update();o=bpy.data.objects.new(name,m);s.collection.objects.link(o);m.materials.append(material)
 for r in range(nr):
  a=m.attributes.new(f'{ep.ROW}{r:03d}','INT','EDGE');wanted={edge(r*n+j,r*n+(j+1)%n)for j in range(n)}
  for e in m.edges:a.data[e.index].value=int(edge(*e.vertices)in wanted)
 lay=m.uv_layers.new(name=name+'_ArtistUV0');lay.active_render=True;m.uv_layers.active=lay;lo,hi=bounds_
 for f in m.polygons:
  f.use_smooth=True
  for i in f.loop_indices:
   q=pts[m.loops[i].vertex_index];lay.data[i].uv=tuple((np.asarray(q[:2])-lo)/(hi-lo))
 return o
def tri_local(obj,frame):
 m=obj.data;m.calc_loop_triangles();iv=frame.inverted();p=[tuple(iv@(obj.matrix_world@q.co))for q in m.vertices];return [tuple(p[i]for i in t.vertices)for t in m.loop_triangles]
def depth(tris,p):
 h=[ep.lifted_z(t,p)for t in tris if all(ep.cross(t[i],t[(i+1)%3],p)>=-1e-12 for i in range(3))]
 if not h or max(h)-min(h)>1e-7:raise ValueError('Explicit clipped iris is not fully actual sclera-supported: '+str(tuple(p)))
 return sum(h)/len(h)
def iris_color(b,sign,outline):
 u,v=grid(512,512);lo,hi=b;x=(lo[0]+u*(hi[0]-lo[0]))*sign;y=lo[1]+v*(hi[1]-lo[1]);X=x/.0112;Y=(y-.00385)/.0106;rho=np.hypot(X,Y);theta=np.arctan2(Y,X)
 rgb=np.broadcast_to([146.,119.,166.],(*u.shape,3)).copy();rgb=mix(rgb,[54.,39.,76.],smooth(-.0003,.0055,y)*.75)
 # Quiet violet radial texture, not external iris pixels: modest engraved
 # arcs rather than neon or oversized bright highlights.
 arc=(1-smooth(-.001,-.0003,y))*smooth(.42,.56,rho)*(1-smooth(.77,.85,rho));rgb=mix(rgb,[181.,155.,198.],arc*.72)
 vein=(.5+.5*np.cos(29*theta+5*rho))*smooth(.46,.58,rho)*(1-smooth(.88,.99,rho));rgb=mix(rgb,[90.,65.,109.],vein*.14)
 rgb=mix(rgb,[49.,34.,65.],smooth(.84,.98,rho)*.92)
 pupil=1-smooth(.0027,.0030,np.hypot(x,y-.0040));rgb=mix(rgb,[34.,25.,43.],pupil)
 hl=np.hypot((x+.00275)/.00082,(y-.0061)/.00068);minor=np.hypot((x-.0020)/.00030,(y-.0005)/.00027);rgb=mix(rgb,[247.,239.,238.],np.maximum((1-smooth(.75,1.10,hl))*.96,(1-smooth(.62,1.,minor))*.66))
 # Active opacity is full on deliberately truncated top contour. Actual
 # geometry, not a fake texture ring, clips the theoretical complete oval.
 alpha=1-smooth(.985,1.025,rho)
 return image_rgba(rgb,alpha)
def ink_color(kind):
 u,v=grid(512,96);a=(smooth(0,.065,u)*(1-smooth(.96,1,u)))*smooth(.03,.15,v)*(1-smooth(.85,.97,v))
 rgb=np.broadcast_to([43.,28.,39.]if kind=='EyeLine'else[32.,23.,35.],(*u.shape,3)).copy()
 return image_rgba(rgb,a)
def path_catmull(P):
 P=np.asarray(P);Q=np.vstack([P[0]+(P[0]-P[1]),P,P[-1]+(P[-1]-P[-2])]);A=[]
 for i in range(len(P)-1):
  a,b,c,d=Q[i:i+4]
  for j in range(8):
   t=j/8;A.append(.5*((2*b)+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t*t*t))
 return np.vstack([A,P[-1]])
def ray_z(frame,trees,x,y):
 inv=frame.inverted();values=[]
 for t in trees:
  p=frame@Vector((float(x),float(y),.075));d=frame.to_3x3()@Vector((0,0,-1));h,_,_,dist=t.ray_cast(p,d,.35)
  if h is not None:values.append((inv@h).z)
 if not values:raise ValueError('No actual skin or eye support under authored curve')
 return max(values)
def ribbon(name,center,width,frame,trees,material,depth_lift,side):
 # Artist 2D centerline/path and width nodes, projected to reviewed actual
 # raw/S1 surface depth. Small neighborhood max prevents chord intersection
 # with nearby actual skin triangulation. No whole-head geometry edit.
 Q=np.asarray(center)
 # Structural correction after actual projected overlap: same authored
 # path and widths, monotonic X sections (not offset normals which cross
 # near a curled canthus). UV sections remain unique and vertical width
 # matches actual author width values; no art handle retuning.
 if not np.all(np.diff(Q[:,0])*side>1e-9):raise ValueError('Authored centerline not monotonic x, explicit layout required')
 normal=np.tile(np.asarray([0.,1.]),(len(Q),1))
 n=len(Q);nv=5;pts=[];uv=[];maxlift=0.;acc=np.r_[0,np.cumsum(np.linalg.norm(np.diff(Q,axis=0),axis=1))];w=np.asarray(width)
 for j in range(n):
  for k,v in enumerate(np.linspace(-.5,.5,nv)):
   x,y=Q[j]+normal[j]*w[j]*v
   probes=[ray_z(frame,trees,x+dx,y+dy)for dx,dy in ((0,0),(.00012,0),(-.00012,0),(0,.00012),(0,-.00012))]
   h=max(probes)+depth_lift;maxlift=max(maxlift,h-probes[0]);pts.append((float(x),float(y),float(h)));uv.append([acc[j]/acc[-1],float(k/(nv-1))])
 faces=[(j*nv+k,(j+1)*nv+k,(j+1)*nv+k+1,j*nv+k+1)for j in range(n-1)for k in range(nv-1)]
 if ep.signed_area([pts[i][:2]for i in faces[0]])<0:
  faces=[tuple(reversed(f))for f in faces]
  for p in uv:p[1]=1-p[1]
 m=bpy.data.meshes.new(name);m.from_pydata([tuple(frame@Vector(q))for q in pts],[],faces);m.update();o=bpy.data.objects.new(name,m);s.collection.objects.link(o);m.materials.append(material);lay=m.uv_layers.new(name=name+'_ArtistUV0');lay.active_render=True
 for f in m.polygons:
  f.use_smooth=True
  for i in f.loop_indices:lay.data[i].uv=uv[m.loops[i].vertex_index]
 m.calc_loop_triangles();pr=[tuple(pts[j][:2]for j in t.vertices)for t in m.loop_triangles];uu=[tuple(uv[j]for j in t.vertices)for t in m.loop_triangles];neg=sum(ep.signed_area(t)<=1e-12 for t in pr);un=sum(ep.signed_area(t)<=1e-10 for t in uu)
 # UV triangles can meet at seams only. Actual projected triangle support
 # never folds; independently check interior overlap.
 ep.nonoverlap(pr,1e-12,'Actual artist ribbon projection');ep.nonoverlap(uu,1e-10,'Actual artist ribbon UV')
 if neg or un:raise ValueError('Artist ribbon projected or UV orientation invalid')
 return o,{'triangles':len(pr),'vertices':len(pts),'projected_negative':neg,'uv_negative':un,'max_actual_support_lift_mm':maxlift*1000,'uv0_active':lay.name,'independent_alpha_material':material.name}
def raster_mask_details(frame,polyring,skin_tree,sc,ir,ink):
 # True actual projection using BVH rays and exact skin source; active alpha
 # decoded from independent UV0 via actual triangle interpolation.
 m=ir.data;m.calc_loop_triangles();inv=frame.inverted();it=tri_local(ir,frame)
 def mask(obj):
  a=obj.data;lay=a.uv_layers.active;tr=tri_local(obj,frame);uv=[tuple(tuple(lay.data[k].uv)for k in t.loops)for t in a.loop_triangles];im=next(n.image for n in obj.data.materials[0].node_tree.nodes if n.type=='TEX_IMAGE')
  w,h=im.size;px=np.empty(w*h*4,np.float32);im.pixels.foreach_get(px);al=px.reshape(h,w,4)[:,:,3].copy()
  return tr,uv,al
 def hits(data,p):
  tr,uv,al=data;best=-np.inf
  for t,coords in zip(tr,uv):
   if not all(ep.cross(t[j],t[(j+1)%3],p)>=-1e-11 for j in range(3)):continue
   de=ep.cross(*t);b=ep.cross(t[0],p,t[2])/de;c=ep.cross(t[0],t[1],p)/de;a=1-b-c;u=a*coords[0][0]+b*coords[1][0]+c*coords[2][0];v=a*coords[0][1]+b*coords[1][1]+c*coords[2][1];h,w=al.shape
   if al[min(h-1,max(0,int(v*h))),min(w-1,max(0,int(u*w)))]>=.5:best=max(best,ep.lifted_z(t,p))
  return best
 def inside(p,R):
  ok=False
  for a,b in zip(R,np.roll(R,-1,axis=0)):
   if (a[1]>p[1])!=(b[1]>p[1])and p[0]<(b[0]-a[0])*(p[1]-a[1])/(b[1]-a[1])+a[0]:ok=not ok
  return ok
 # Compact bounded frontal active-layer test, actual UV and actual mesh,
 # not MToon or native sorting. Use vector raster separately per triangle
 # for speed instead of per-ray Python triangle traversal.
 lo=np.min(polyring,axis=0);hi=np.max(polyring,axis=0);rx,ry=hi-lo;cx,cy=(lo+hi)/2
 X,Y=np.meshgrid(np.linspace(cx-rx*.65,cx+rx*.65,128),np.linspace(cy-ry*.72,cy+ry*.72,112))
 domain=np.zeros(X.shape,bool)
 for a,b in zip(polyring,np.roll(polyring,-1,axis=0)):
  if abs(b[1]-a[1])>1e-12:domain^=((a[1]>Y)!=(b[1]>Y))&(X<(b[0]-a[0])*(Y-a[1])/(b[1]-a[1])+a[0])
 def depthmap(data):
  T,U,A=data;D=np.full(X.shape,-np.inf);h,w=A.shape
  for t,coords in zip(T,U):
   P=np.asarray(t);x=P[:,0];y=P[:,1];de=ep.cross(*t)
   ix=np.flatnonzero((X[0]>=x.min())&(X[0]<=x.max()));iy=np.flatnonzero((Y[:,0]>=y.min())&(Y[:,0]<=y.max()))
   if not len(ix)or not len(iy):continue
   sl=np.ix_(iy,ix);xp=X[sl]-x[0];yp=Y[sl]-y[0];b=(xp*(y[2]-y[0])-yp*(x[2]-x[0]))/de;c=((x[1]-x[0])*yp-(y[1]-y[0])*xp)/de;a=1-b-c;U0=np.asarray(coords);uv=a[...,None]*U0[0]+b[...,None]*U0[1]+c[...,None]*U0[2]
   al=A[np.clip((uv[...,1]*h).astype(int),0,h-1),np.clip((uv[...,0]*w).astype(int),0,w-1)];good=(a>=-1e-8)&(b>=-1e-8)&(c>=-1e-8)&(al>=.5);Z=a*P[0,2]+b*P[1,2]+c*P[2,2];D[sl]=np.where(good,np.maximum(D[sl],Z),D[sl])
  return D
 I=depthmap(mask(ir));J=np.maximum.reduce([depthmap(mask(o))for o in ink]);A=np.isfinite(I)&domain;B=A&(J>I+1e-5);visible=A&~B;den=max(A.sum(),1)
 return {'grid':[128,112],'actual_iris_alpha50_area_over_aperture':float(A.sum()/domain.sum()),'actual_separate_ink_in_front_of_iris_fraction':float(B.sum()/den),'remaining_iris_area_over_aperture':float(visible.sum()/domain.sum()),'actual_ink_alpha50_outside_aperture_fraction':float((np.isfinite(J)&~domain).sum()/max(np.isfinite(J).sum(),1)),'note':'True independent depth + alpha threshold overlap; does not claim physically intersecting iris outside aperture, inverse renderer alpha ordering, blink, or true skin clipping.'}
stats={};eyes=[];fail=[]
for side,q in W.items():
 sign=1 if side=='L'else -1;frame_obj=s.objects['Fate_Primary02_ArtistEyeFrame_'+side];frame=frame_obj.matrix_world;inv=frame.inverted();sc=s.objects['Fate_Primary02_CurvedSclera_'+side];old=s.objects['Fate_Primary02_CurvedIrisMask_'+side];sc_before=object_digest(sc,False)
 bpy.data.objects.remove(old,do_unlink=True)
 sp=out/f'sclera-neutral-{side}.png';png(sp,sclera_color());sm,_=mat('MatureDiagnostic_Sclera_'+side,'Sclera','OPAQUE',sp);sc.data.materials[0]=sm;assert object_digest(sc,False)==sc_before
 contour=curve_outline(sign);st=tri_local(sc,frame);rows=[]
 for ratio,lift in ((1.,.00055),(.69,.00050),(.32,.00045)):
  qrow=[]
  for v in CENTER+ratio*(contour-CENTER):
   x,y=v;qrow.append((float(x),float(y),float(depth(st,v)+lift)))
  rows.append(qrow)
 hub=(*CENTER,float(depth(st,CENTER)+.00045));ib=bounds([p for q0 in rows for p in q0]);ip=out/f'iris-artist-{side}.png';png(ip,iris_color(ib,sign,contour));im,_=mat('MatureDiagnostic_Iris_'+side,'Iris','BLEND',ip);ir=disk('Fate_MatureDiagnostic_ArtistIris_'+side,rows,hub,frame,im,ib)
 pair=ep.review_pair(sc,ir,frame_obj,.00010,.00150)
 ids=W[side]['new_source_rim_vertex_ids'];p=np.array([list(inv@Vector(v))for v in W[side]['actual_world_positions']]);upper=np.array([p[ids.index(i),:2]for i in W[side]['upper_arc']])
 # Existing genuine canthi and upper margin control curve; explicitly
 # asymmetric artist stroke with temporal tail and no drawn full annulus.
 U=upper.copy();U[:,0]*=sign
 # More upper contour weight over temporal half; line center slightly
 # above real lid; final tail pointed, no huge spike or circular ring.
 U[:,1]+=.00022;U=np.vstack([U,[U[-1,0]+.0015,U[-1,1]+.0013],[U[-1,0]+.0031,U[-1,1]+.0020]])
 Q=path_catmull(U);Q[:,0]*=sign
 t=np.r_[0,np.cumsum(np.linalg.norm(np.diff(Q,axis=0),axis=1))];t/=t[-1];width=np.interp(t,[0,.12,.32,.58,.78,.91,1.],[.00032,.00070,.00136,.00195,.00216,.00130,.00018])
 epg=out/f'upper-eyeline-{side}.png';png(epg,ink_color('EyeLine'));line_mat,_=mat('MatureDiagnostic_EyeLine_'+side,'EyeLine','BLEND',epg)
 tr=[raw,ev,tree(sc),tree(ir)]
 line,line_rec=ribbon('Fate_MatureDiagnostic_UpperEyeLine_'+side,Q,width,frame,tr,line_mat,.00035,sign)
 # Two distinct artist-drawn temporal lashes. Source depth evaluated over
 # exact line layer too; not a single thick opaque eyelet.
 lash_mat_p=out/f'lateral-lash-{side}.png';png(lash_mat_p,ink_color('Eyelash'));lashmat,_=mat('MatureDiagnostic_Lash_'+side,'Eyelash','BLEND',lash_mat_p)
 tip_defs=[((-1.8,.3),(-.4,1.25),(1.4,2.0),(2.5,2.45)),((-.3,.45),(1.15,.9),(2.7,1.6),(3.55,2.0))]
 lashes=[];lash_records=[];outer=upper[-1].copy();outer[0]*=sign
 for j,c in enumerate(tip_defs):
  coords=np.array([bezier(c,k/24)for k in range(25)])*.001+outer;coords[:,0]*=sign;tt=np.linspace(0,1,len(coords));ww=np.interp(tt,[0,.25,.63,1.],[.00092,.00080,.00045,.00013])
  lo,lr=ribbon('Fate_MatureDiagnostic_TemporalLash_'+side+'_'+str(j+1),coords,ww,frame,tr+[tree(line)]+[tree(l)for l in lashes],lashmat,.00024,sign);lashes.append(lo);lash_records.append(lr)
 objs=[sc,ir,line]+lashes;eyes+=objs
 contact={}
 for o in objs:
  B=tree(o);contact[o.name]={'raw_skin_pairs':len(B.overlap(raw)),'subsurf1_skin_pairs':len(B.overlap(ev))}
  if any(contact[o.name].values()):fail.append({'object':o.name,'actual_skin_contact':contact[o.name]})
 stats[side]={'actual_iris_pair_review':pair,'existing_sclera_geometry_unchanged':object_digest(sc,False)==sc_before,'upper_eyeline':line_rec,'temporal_lashes':lash_records,'actual_contact':contact,'actual_uv_alpha_depth_witness':raster_mask_details(frame,p[:,:2],raw,sc,ir,[line,*lashes]),'new_authored_texture_shas':{q.name:sha(q)for q in (sp,ip,epg,lash_mat_p)}}
for j,o in enumerate(eyes):
 B=tree(o)
 for q in eyes[:j]:
  n=len(B.overlap(tree(q)))
  if n:fail.append({'actual_cross_layer_pair':[o.name,q.name],'raw_pairs':n})
assert object_digest(skin)==skin_before and sha(src)==EXPECTED and sha(witness)==W_SHA
bpy.context.preferences.filepaths.save_version=0
candidate=out/('Fate-Primary02-MatureEyeLayers-REJECTED.blend'if fail else'Fate-Primary02-MatureEyeLayers-DIAGNOSTIC.blend');bpy.ops.wm.save_as_mainfile(filepath=str(candidate),compress=True)
doc={'kind':'one_original_primary02_mature_artist_ink_and_clipped_iris_diagnostic','exact_baseline_sha256':EXPECTED,'rim_witness_sha256':W_SHA,'candidate_sha256':sha(candidate),'source_unchanged':True,'skin_all_geometry_uv_material_groups_modifiers_and_transform_unchanged':True,'skin_absolute_geometry_pass':False,'skin_art_accepted':False,'iris_author_cubic_contour_mm':IRIS_CURVES,'iris_artist_oval_center_m':CENTER.tolist(),'eye_role_witness':stats,'actual_contact_failures':fail,'neutral_eye_layer_geometry_pass':not fail,'art_accepted':False,'native_signed':False,'existing_sclera_geometry_preserved':True,'artist_directed_original_uv_and_alpha':True,'structural_ribbon_change_vs_initial_failed_attempt':'same authored centerline and width nodes; monotonic x-aligned vertical sections replace crossing normal offsets','no_source_external_geometry_or_texture_copy':True}
(out/'receipt.json').write_text(json.dumps(doc,indent=2,default=lambda x:x.item() if isinstance(x,np.generic)else list(x)));print(json.dumps({'candidate_sha256':sha(candidate),'actual_contact_failures':fail,'actual_projected':{k:r['actual_uv_alpha_depth_witness']for k,r in stats.items()}},indent=2,default=lambda x:x.item() if isinstance(x,np.generic)else list(x)))
