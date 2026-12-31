"""Original muted anime eye pigment on actual graph02 existing eye UVs/rim.
No geometry edits, no VRoid/reference pixels, no native signing.
"""
import bpy,sys,json,hashlib,math,struct,zlib
from pathlib import Path
from collections import defaultdict
import numpy as np
args=sys.argv[sys.argv.index('--')+1:];assert len(args) in (4,5);src,selpath,metapath,out=map(Path,args[:4]);variant=args[4] if len(args)==5 else "smoke-violet-v1";assert variant in ("smoke-violet-v1","flat-cel-v2");out.mkdir(exist_ok=False)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(src)=='1188a58ac79323729c700487d869dc0e3a63f142750a77a230f198878906d0ba' and sha(selpath)=='2c9122fad366c080b3aeda9b2ab5a79c7044f0a8a9df1f38ab44ff7e73406a63';before=sha(src);meta=json.loads(metapath.read_bytes());sel=json.loads(selpath.read_bytes());assert meta['source_sha256']==before and meta['selection_sha256']==sha(selpath)
bpy.ops.wm.open_mainfile(filepath=str(src),use_scripts=False);s=bpy.context.scene;body=s.objects['Fate_Artist_CC0_Adult_ConnectedBody_Draft'];eyes=[s.objects['Fate_Artist_CC0_Eye_'+side+'_Draft']for side in ('L','R')];objs=[body]+eyes;key='FATE_ARTIST_OrbitalAlmond_EnclosedSocket02';N=2048;IRIS_RADIUS=.485;PUPIL_RHO=.37;IRIS_CENTER=(0.,.035);SKIN=(212,184,174);SCLERA=(237,230,226);INK=(56,40,49)
if variant=="flat-cel-v2":PUPIL_RHO=.315;SCLERA=(251,245,234);INK=(52,33,53)

def geometry(o):
 m=o.data;return hashlib.sha256(json.dumps({'vertices':[list(v.co)for v in m.vertices],'faces':[list(p.vertices)for p in m.polygons],'edges':[list(e.vertices)for e in m.edges],'shape_keys':{k.name:[list(v.co)for v in k.data]for k in m.shape_keys.key_blocks},'groups':[[[g.group,g.weight]for g in v.groups]for v in m.vertices],'modifiers':[(m.name,m.type)for m in o.modifiers],'matrix':[list(a)for a in o.matrix_world]},sort_keys=True,separators=(',',':')).encode()).hexdigest()
def uvhash(o):return hashlib.sha256(json.dumps([list(q.uv)for q in o.data.uv_layers['UVMap'].data],separators=(',',':')).encode()).hexdigest()
protected={o.name:{'geometry':geometry(o),'original_uv':uvhash(o)}for o in objs}
for o in objs:o.data.shape_keys.key_blocks[key].value=1.0
bpy.context.view_layer.update()

def png(path,a):
 h,w,_=a.shape
 def chunk(tag,raw):return struct.pack('>I',len(raw))+tag+raw+struct.pack('>I',zlib.crc32(tag+raw)&0xffffffff)
 # Our arrays index v from bottom; PNG top-to-bottom rows.
 raw=b''.join(b'\0'+r.tobytes()for r in a[::-1]);data=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,6,0,0,0))+chunk(b'sRGB',b'\0')+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b'')
 with path.open('xb')as f:f.write(data)
 return sha(path)
def smooth(a,b,x):
 t=np.clip((x-a)/(b-a),0.,1.);return t*t*(3.-2.*t)
def mix(a,b,t):return a*(1.-t[...,None])+b*t[...,None]
def paint_smoke(q):
 x=q[...,0]-IRIS_CENTER[0];z=q[...,2]-IRIS_CENTER[1];rho=np.hypot(x,z)/IRIS_RADIUS;theta=np.arctan2(z,x)
 # Restrained warm ivory sclera, muted smoke-violet iris and warm inner fibers.
 upper=np.clip(z/IRIS_RADIUS,-1.,1.);scl=np.broadcast_to(np.array(SCLERA,dtype=np.float32),q.shape).copy();scl-=np.clip((z+.04)*.05,0,.025)[...,None]*255
 lower=(1.-np.clip((upper+1.)*.5,0.,1.));iris=mix(np.array([59.,47.,73.]),np.array([138.,113.,141.]),lower*.88)
 fibers=(np.sin(29.*theta+rho*8.)*.36+np.sin(47.*theta-rho*11.)*.22+np.sin(71.*theta+rho*18.)*.12)*7.
 iris+=fibers[...,None]*np.array([.9,.6,1.]);warm=np.exp(-((rho-.47)/.14)**2)*.23;iris=mix(iris,np.array([138.,100.,112.]),warm)
 rim=smooth(.78,.98,rho)*.86;iris=mix(iris,np.array([45.,34.,49.]),rim);pupil=1.-smooth(PUPIL_RHO-.025,PUPIL_RHO+.035,rho);iris=mix(iris,np.array([36.,26.,39.]),pupil)
 # One restrained painted upper-left reflection, no large white pupil or fake shell.
 hl=np.sqrt(((x+.13)/.038)**2+((z-.17)/.050)**2);highlight=(1.-smooth(.55,1.1,hl))*.92;iris=mix(iris,np.array([232.,221.,225.]),highlight)
 inside=(1.-smooth(.975,1.025,rho))*smooth(.68,.76,q[...,1]);rgb=mix(scl,iris,inside)
 return np.clip(rgb,0,255).astype(np.uint8),inside,highlight

def paint_flat_cel(q):
 # Deliberate 2D pigment hierarchy on the same original eye chart. All
 # contours are softened by only a narrow antialiasing transition.
 x=q[...,0]-IRIS_CENTER[0];z=q[...,2]-IRIS_CENTER[1];rho=np.hypot(x,z)/IRIS_RADIUS
 scl=np.broadcast_to(np.array(SCLERA,dtype=np.float32),q.shape).copy()
 scl-=smooth(.22,.50,q[...,2])[...,None]*np.array([10.,14.,15.])
 # Three distinct muted violet bands plus a short bright lavender lower arc.
 top=smooth(.02,.12,z/IRIS_RADIUS)
 iris=mix(np.broadcast_to(np.array([158.,132.,181.]),q.shape),np.array([91.,65.,113.]),top)
 arc=(1.-smooth(-.20,-.08,z/IRIS_RADIUS))*smooth(.43,.51,rho)*(1.-smooth(.78,.86,rho))
 iris=mix(iris,np.array([194.,162.,211.]),arc*.93)
 rim=smooth(.86,.94,rho);iris=mix(iris,np.array([62.,40.,83.]),rim)
 pupil=1.-smooth(PUPIL_RHO-.018,PUPIL_RHO+.025,rho);iris=mix(iris,np.array([42.,27.,55.]),pupil)
 # One restrained primary reflected shape and a tiny offset secondary.
 hl=np.hypot((x+.117)/.047,(z-.159)/.054);highlight=(1.-smooth(.81,1.05,hl))*.96
 minor=np.hypot((x-.105)/.018,(z+.105)/.021);highlight=np.maximum(highlight,(1.-smooth(.72,1.1,minor))*.84)
 iris=mix(iris,np.array([251.,244.,239.]),highlight)
 inside=(1.-smooth(.978,1.022,rho))*smooth(.68,.76,q[...,1]);rgb=mix(scl,iris,inside)
 return np.clip(rgb,0,255).astype(np.uint8),inside,highlight

def paint(q):
 return paint_flat_cel(q) if variant=="flat-cel-v2" else paint_smoke(q)

def raster_eye(obj,side):
 m=obj.data;uv=m.uv_layers['UVMap'];m.calc_loop_triangles();ps=np.array([tuple(obj.matrix_world@v.co)for v in m.shape_keys.key_blocks[key].data],dtype=np.float64);center=np.array(meta['eyes'][side]['eye_center_world']);radii=np.array(meta['eyes'][side]['eye_radii_world']);q=(ps-center)/radii;q[:,1]*=-1
 # The original UV chart is preserved. Bound raster to actual front-facing UV
 # triangle envelope, then inspect all other triangles in that ROI for aliases.
 tri=[];front_uv=[]
 for t in m.loop_triangles:
  u=np.array([tuple(uv.data[i].uv)for i in t.loops],dtype=np.float64);a=q[list(t.vertices)];tri.append((u,a))
  if np.max(a[:,1])>.68:front_uv.extend(u)
 fu=np.array(front_uv);xmin=max(0,int(np.floor(fu[:,0].min()*N))-2);xmax=min(N,int(np.ceil(fu[:,0].max()*N))+2);ymin=max(0,int(np.floor(fu[:,1].min()*N))-2);ymax=min(N,int(np.ceil(fu[:,1].max()*N))+2);assert (xmax-xmin)*(ymax-ymin)<N*N//3
 H,W=ymax-ymin,xmax-xmin;qmap=np.zeros((H,W,3),dtype=np.float32);covered=np.zeros((H,W),dtype=bool);alias=np.zeros((H,W),dtype=bool);strict=np.zeros((H,W),dtype=bool);max_alias=0.
 for uvtri,xyz in tri:
  a,b,c=uvtri;mat=np.column_stack((b-a,c-a));det=np.linalg.det(mat)
  if abs(det)<1e-12:continue
  x0=max(xmin,int(np.floor(uvtri[:,0].min()*N)));x1=min(xmax,int(np.ceil(uvtri[:,0].max()*N)));y0=max(ymin,int(np.floor(uvtri[:,1].min()*N)));y1=min(ymax,int(np.ceil(uvtri[:,1].max()*N)))
  if x1<=x0 or y1<=y0:continue
  xx,yy=np.meshgrid((np.arange(x0,x1)+.5)/N,(np.arange(y0,y1)+.5)/N);uvp=np.stack((xx-a[0],yy-a[1]),axis=-1);bc=uvp@np.linalg.inv(mat).T;b0=1.-bc.sum(axis=-1);inside=(bc[...,0]>=-1e-7)&(bc[...,1]>=-1e-7)&(b0>=-1e-7);interior=(bc[...,0]>1e-6)&(bc[...,1]>1e-6)&(b0>1e-6);val=(b0[...,None]*xyz[0]+bc[...,0,None]*xyz[1]+bc[...,1,None]*xyz[2]).astype(np.float32)
  ys=slice(y0-ymin,y1-ymin);xs=slice(x0-xmin,x1-xmin);dst=qmap[ys,xs];cov=covered[ys,xs];prev=strict[ys,xs];delta=np.max(abs(dst-val),axis=-1);conf=interior&prev&(delta>.02);alias[ys,xs]|=conf
  if np.any(conf):max_alias=max(max_alias,float(np.max(delta[conf])))
  assign=inside&(~cov|interior);dst[assign]=val[assign];cov|=inside;prev|=interior
 rgb,iris,highlight=paint(qmap);painted=(iris>.005)&covered
 alias_iris=int(np.sum(alias&painted));assert alias_iris==0,'Existing author UV chart aliases different visible iris coordinates; no automatic shared paint';assert int(painted.sum())>1000,'Inadequate actual iris UV coverage'
 img=np.empty((N,N,4),dtype=np.uint8);img[:,:,:3]=SCLERA;img[:,:,3]=255;view=img[ymin:ymax,xmin:xmax,:3];view[covered]=rgb[covered];image_path=out/(f'original-iris-{variant}-{side}.png' if variant=='flat-cel-v2' else f'original-iris-smoke-violet-{side}.png');image_sha=png(image_path,img)
 mask=np.zeros((N,N,4),dtype=np.uint8);mask[:,:,3]=255;mask[ymin:ymax,xmin:xmax,0:3]=np.repeat(np.uint8(np.clip(iris*255,0,255))[...,None],3,axis=-1);mask_sha=png(out/f'iris-region-mask-{side}.png',mask)
 return image_path,{'image_sha256':image_sha,'iris_region_mask_sha256':mask_sha,'resolution':[N,N],'original_uv_chart':'UVMap','front_roi':[xmin,ymin,xmax,ymax],'uv_coverage_texels':int(covered.sum()),'iris_painted_texels':int(painted.sum()),'sampled_strict_uv_alias_texels':int(alias.sum()),'sampled_alias_on_iris_texels':alias_iris,'sampled_alias_max_normalized_xyz_delta':max_alias,'iris_radius_m_lateral':float(radii[0]*IRIS_RADIUS),'pupil_radius_m_lateral':float(radii[0]*IRIS_RADIUS*PUPIL_RHO),'highlight_half_width_m':float(radii[0]*(.047 if variant=='flat-cel-v2' else .038))}

def srgb(v):return v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4
def material(name,path,color):
 mat=bpy.data.materials.new(name);mat.diffuse_color=tuple(srgb(c/255.)for c in color)+(1.,);mat.use_nodes=True;n=mat.node_tree.nodes;links=mat.node_tree.links;bsdf=next(x for x in n if x.type=='BSDF_PRINCIPLED');bsdf.inputs['Roughness'].default_value=.86;bsdf.inputs['Specular IOR Level'].default_value=.14
 im=bpy.data.images.load(str(path.resolve()),check_existing=False);im.colorspace_settings.name='sRGB';im.pack();tex=n.new('ShaderNodeTexImage');tex.image=im;tex.interpolation='Linear';links.new(tex.outputs['Color'],bsdf.inputs['Base Color']);n.active=tex;tex.select=True;return mat

def solid(name,color):
 a=np.empty((4,4,4),dtype=np.uint8);a[:,:,:3]=color;a[:,:,3]=255;p=out/name;png(p,a);return p
skin_path=solid('neutral-skin-palette.png',SKIN);sclera_path=solid('neutral-sclera-palette.png',SCLERA)
skin=material('Fate_Artist_EyeStudy_NeutralSkin_Draft',skin_path,SKIN);sclera=material('Fate_Artist_EyeStudy_ScleraOnly_Compare',sclera_path,SCLERA)
body.data.materials.append(skin);assert len(body.data.materials)==1;eye_proof={}
for side,obj in zip(('L','R'),eyes):
 p,r=raster_eye(obj,side);eye_proof[side]=r;mat=material('Fate_Artist_EyeSurface_PaintedOpaque_'+side+'_Draft',p,SCLERA);obj.data.materials.append(mat);assert len(obj.data.materials)==1
 # Existing globe has no exact circular iris topology in its actual facing.
 # One opaque material, explicit iris/sclera texture ownership only.
 for face in obj.data.polygons:face.material_index=0
# Pigment-only actual upper external lid tissue. No fake lashes/ink overlay mesh.
line_h,line_w=128,512;u,v=np.meshgrid((np.arange(line_w)+.5)/line_w,(np.arange(line_h)+.5)/line_h);taper=np.sin(math.pi*u)**.6;width=(.19+.08*u)*taper;
if variant=='flat-cel-v2':width=(.15+.18*u)*np.sin(math.pi*u)**.64
strength=(1.-smooth(width-.035,width+.035,v))*smooth(0.,.09,u)*(1.-smooth(.91,1.,u))*.94;line=np.empty((line_h,line_w,4),dtype=np.uint8);line[:,:,:3]=np.clip(mix(np.array(SKIN,dtype=np.float32),np.array(INK,dtype=np.float32),strength),0,255).astype(np.uint8);line[:,:,3]=255;line_path=out/'upper-lid-rim-pigment.png';line_sha=png(line_path,line);line_mat=material('Fate_Artist_ActualUpperLidRim_Pigment_Draft',line_path,SKIN);body.data.materials.append(line_mat)
mesh=body.data;line_uv=mesh.uv_layers.new(name='Fate_Artist_UpperLidRim_UV');line_uv.active_render=True;mesh.uv_layers.active=line_uv
for q in line_uv.data:q.uv=(.5,.99)
body_pos=np.array([tuple(body.matrix_world@v.co)for v in body.data.shape_keys.key_blocks[key].data]);line_proof={}
for side in ('L','R'):
 e=meta['eyes'][side];arc=e['upper_arc_vertices'];faces=e['external_upper_rim_faces'];assert len(faces)==11 and not e['ambiguous_upper_edges'];inner=set(sel['sides'][side]['inner']);ap=body_pos[arc];ds=np.linalg.norm(ap[1:]-ap[:-1],axis=1);cum=np.concatenate(([0.],np.cumsum(ds)));total=cum[-1]
 def nearest(p):
  best=(1e9,0.)
  for j,(a,b)in enumerate(zip(ap,ap[1:])):
   d=b-a;w=max(0.,min(1.,float(np.dot(p-a,d)/np.dot(d,d))));dist=float(np.linalg.norm(p-(a+w*d)));v=(dist,(cum[j]+w*ds[j])/total)
   if v[0]<best[0]:best=v
  return best
 distances=[]
 for fi in faces:
  poly=mesh.polygons[fi];assert not(set(poly.vertices)&inner) and len(set(poly.vertices)&set(arc))>=2,'Only actual upper external rim faces';poly.material_index=1
  for vi,li in zip(poly.vertices,poly.loop_indices):
   dist,u=nearest(body_pos[vi]);distances.append(dist);line_uv.data[li].uv=(u,min(1.,dist/.004))
 line_proof[side]={'actual_external_upper_rim_faces':len(faces),'face_ids_sha256':hashlib.sha256(json.dumps(faces).encode()).hexdigest(),'rim_arc_length_m':float(total),'max_tissue_distance_m':max(distances),'paint_width_max_m':.004*(.33 if variant=='flat-cel-v2' else .27),'no_inner_face_assignment':True}
# Explicit material UV choice for this draft; no original UV coordinates changed.
for o in objs:
 assert protected[o.name]=={'geometry':geometry(o),'original_uv':uvhash(o)},'Source geometry, shape keys, skin, transform or original UV changed'
assert sha(src)==before;assert sha(selpath)==meta['selection_sha256'];bpy.context.preferences.filepaths.save_version=0
candidate=out/('Fate-Graph02-FlatCelEyePigment-DRAFT.blend' if variant=='flat-cel-v2' else 'Fate-Graph02-MatureEyePigment-DRAFT.blend');bpy.ops.wm.save_as_mainfile(filepath=str(candidate),compress=True)
receipt={'kind':'actual_graph02_original_eye_pigment_source_draft','source_sha256':before,'selection_sha256':sha(selpath),'metadata_sha256':sha(metapath),'candidate_blend_sha256':sha(candidate),'source_asset_unchanged':True,'geometry_shape_key_skin_transform_original_uv_identical':True,'eye_pigment':eye_proof,'upper_lid_pigment':line_proof,'upper_lid_image_sha256':line_sha,'new_body_uv_chart':'Fate_Artist_UpperLidRim_UV','globe_topology':'original opaque globe; distinct iris/sclera UV region, no geometric iris/overlay or lash fabricated','native_signed':False,'visual_accepted':False,'declared_source_license':'CC0 adult derivative diagnostic; original new pigments only'}
if variant=='flat-cel-v2':receipt['pigment_variant']=variant
(out/'receipt.json').write_text(json.dumps(receipt,sort_keys=True,indent=2,allow_nan=False)+'\n');print('Eye pigment actual source',sha(candidate),json.dumps(eye_proof),json.dumps(line_proof))
