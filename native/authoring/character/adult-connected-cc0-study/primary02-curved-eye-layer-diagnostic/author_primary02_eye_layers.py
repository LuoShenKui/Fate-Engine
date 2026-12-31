"""One explicitly approved Primary02 eye-layer architecture diagnostic.
Actual artist aperture witness, independent curved rows, original pigments.
No skin edits, sphere, copied geometry, runtime/signature/art acceptance.
"""
import bpy,sys,json,hashlib,math,struct,zlib
from pathlib import Path
from mathutils import Vector,Matrix
from mathutils.bvhtree import BVHTree
import numpy as np
src,witness,probe,canonical,out=map(Path,sys.argv[sys.argv.index('--')+1:])
sys.path.insert(0,str(canonical));from fate_face_retopology_workbench import canonical as digest,edge
import fate_artist_eye_patch as ep
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
expected_src='19412a00e16089b66693aabe66a16edcccc43464d617102c262014600b9bf206'
expected_witness='37f0d8b2d09c94c0600cab156b8ad17bbe92ba102a446a27706b7696f00e6725'
assert sha(src)==expected_src and sha(witness)==expected_witness
W=json.loads(witness.read_text());P=json.loads(probe.read_text());assert P['source_sha256']==expected_src and P['witness_sha256']==expected_witness
out.mkdir(exist_ok=False);bpy.ops.wm.open_mainfile(filepath=str(src.resolve()),use_scripts=False);scene=bpy.context.scene
skin=scene.objects['Fate_Artist_CC0_MaturePrimary02Retopo_SkinDraft'];assert len([o for o in scene.objects if o.type=='MESH'])==1 and skin.data.shape_keys is None
def skin_digest():
 m=skin.data;return digest({'v':[list(v.co)for v in m.vertices],'faces':[list(p.vertices)for p in m.polygons],'uv':{a.name:[list(q.uv)for q in a.data]for a in m.uv_layers},'groups':[(g.index,g.name)for g in skin.vertex_groups],'weights':[[(g.group,g.weight)for g in v.groups]for v in m.vertices],'materials':[a.name for a in m.materials],'material_indices':[p.material_index for p in m.polygons],'matrix':[list(x)for x in skin.matrix_world],'mods':[(x.name,x.type,x.levels if x.type=='SUBSURF'else None,x.render_levels if x.type=='SUBSURF'else None)for x in skin.modifiers]})
skin_before=skin_digest()
def bvhtree(obj,m=None):
 m=m or obj.data;m.calc_loop_triangles();v=[obj.matrix_world@r.co for r in m.vertices];t=[tuple(q.vertices)for q in m.loop_triangles];return BVHTree.FromPolygons(v,t,all_triangles=True),v,t
raw,rv,rt=bvhtree(skin)
settings=[(m,m.levels,m.render_levels)for m in skin.modifiers if m.type=='SUBSURF']
for m,_,_ in settings:m.levels=1;m.render_levels=1
bpy.context.view_layer.update();eo=skin.evaluated_get(bpy.context.evaluated_depsgraph_get());em=eo.to_mesh();ev,evv,evt=bvhtree(eo,em);eo.to_mesh_clear()
for m,a,b in settings:m.levels=a;m.render_levels=b
bpy.context.view_layer.update();assert skin_digest()==skin_before and len(rt)==20820 and len(evt)==83524
# Deliberate author design in physical millimetres; no sphere or auto-eye.
SCL_ROWS=((.99,-.00035),(.72,.00025),(.42,.00095),(.16,.00118))
SCL_HUB=.00125
IRIS_CENTER=(0.,.00225)
IRIS_OUTLINE_MM=((8.20,0),(7.65,3.45),(5.55,6.35),(2.95,8.45),(0,8.8),(-2.95,8.45),(-5.55,6.35),(-7.65,3.45),(-8.20,0),(-7.55,-3.55),(-5.6,-6.4),(-3.0,-7.8),(0,-8.2),(3.0,-7.8),(5.6,-6.4),(7.55,-3.55))
IRIS_ROWS=((1.,.00060),(.62,.00055),(.27,.00050));IRIS_HUB=.00050
N=512
# encode original author textures exactly, bottom-up UV to top-down PNG.
def png(p,img):
 h,w,_=img.shape
 def chunk(k,d):return struct.pack('>I',len(d))+k+d+struct.pack('>I',zlib.crc32(k+d)&0xffffffff)
 raw=b''.join(b'\0'+q.tobytes()for q in img[::-1]);data=b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,6,0,0,0))+chunk(b'sRGB',b'\0')+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b'');p.write_bytes(data)
 return sha(p)
def smooth(a,b,x):
 t=np.clip((x-a)/(b-a),0,1);return t*t*(3-2*t)
def mix(a,b,t):return a*(1-t[...,None])+b*t[...,None]
def uv_bounds(rows):
 p=np.array(rows);lo=p[:,:2].min(0);hi=p[:,:2].max(0);span=hi-lo;return lo-span*.035,hi+span*.035
def tex_grid(bounds):
 lo,hi=bounds;u=(np.arange(N)+.5)/N;xx,yy=np.meshgrid(lo[0]+u*(hi[0]-lo[0]),lo[1]+u*(hi[1]-lo[1]));return xx,yy
def sclera_paint(bounds,upper):
 x,y=tex_grid(bounds);p=np.stack((x,y),-1);a=np.broadcast_to(np.array([248.,241.,233.]),p.shape[:-1]+(3,)).copy()
 upper=np.array(upper);maxy=upper[:,1].max();miny=upper[:,1].min()
 shade=smooth(maxy-.006,maxy-.0005,y)*.30;a=mix(a,np.array([196.,180.,178.]),shade)
 # Actual upper curve pigment restricted to the sclera-owned chart; never
 # painted over cheek/skin or fabricated an eyelash mesh.
 ds=np.linalg.norm(upper[1:]-upper[:-1],axis=1);cum=np.concatenate(([0.],np.cumsum(ds)));total=cum[-1];dist=np.full(x.shape,1.);t=np.zeros(x.shape)
 for j,(u,v)in enumerate(zip(upper,upper[1:])):
  d=v-u;f=np.clip(((p-u)*d).sum(-1)/np.dot(d,d),0,1);q=np.linalg.norm(p-(u+f[...,None]*d),axis=-1);mask=q<dist;dist[mask]=q[mask];t[mask]=(cum[j]+f[mask]*ds[j])/total
 width=.00075*np.sin(math.pi*t)**.70;ink=(1-smooth(width*.65,width+0.00012,dist))*smooth(.025,.13,t)*(1-smooth(.87,.985,t))*.96
 a=mix(a,np.array([52.,36.,48.]),ink);rgba=np.empty((N,N,4),dtype=np.uint8);rgba[:,:,:3]=np.uint8(np.clip(a,0,255));rgba[:,:,3]=255
 return rgba
def iris_paint(bounds,outline):
 x,y=tex_grid(bounds);x=x-IRIS_CENTER[0];y=y-IRIS_CENTER[1];theta=np.arctan2(y,x);r=np.hypot(x,y);d=np.stack((np.cos(theta),np.sin(theta)),-1)
 # Exact radial boundary of the explicitly authored polygon, not a copied
 # eye image or an automatically fitted clinical sphere.
 radius=np.full(x.shape,np.inf)
 for a,b in zip(outline,np.roll(outline,-1,axis=0)):
  e=b-a;den=d[...,0]*e[1]-d[...,1]*e[0];good=np.abs(den)>1e-12
  rr=np.divide(a[0]*e[1]-a[1]*e[0],den,out=np.zeros_like(x),where=good)
  u=np.divide(a[0]*d[...,1]-a[1]*d[...,0],den,out=np.zeros_like(x),where=good)
  mask=good&(rr>0)&(u>=-1e-6)&(u<=1+1e-6);radius[mask]=np.minimum(radius[mask],rr[mask])
 rho=np.divide(r,radius,out=np.ones_like(r),where=np.isfinite(radius));top=smooth(-.0002,.0020,y)
 rgb=mix(np.broadcast_to(np.array([158.,129.,182.]),x.shape+(3,)),np.array([85.,59.,108.]),top)
 arc=(1-smooth(-.0014,-.0002,y))*smooth(.44,.52,rho)*(1-smooth(.76,.85,rho));rgb=mix(rgb,np.array([195.,166.,212.]),arc*.92)
 rim=smooth(.84,.95,rho);rgb=mix(rgb,np.array([58.,37.,75.]),rim)
 pupil=1-smooth(.00246,.00268,r);rgb=mix(rgb,np.array([39.,27.,48.]),pupil)
 hl=np.hypot((x+.0020)/.00065,(y-.0030)/.00083);minor=np.hypot((x-.0020)/.00025,(y+.00185)/.00032)
 highlight=np.maximum((1-smooth(.75,1.08,hl))*.98,(1-smooth(.72,1.08,minor))*.84);rgb=mix(rgb,np.array([250.,244.,239.]),highlight)
 a=(1-smooth(.95,1.005,rho))*np.isfinite(radius)
 rgba=np.empty((N,N,4),dtype=np.uint8);rgba[:,:,:3]=np.uint8(np.clip(rgb,0,255));rgba[:,:,3]=np.uint8(np.clip(a*255,0,255))
 return rgba
def make_material(name,role,alpha,imgpath):
 mat=bpy.data.materials.new(name);mat.use_nodes=True;mat[ep.LAYER]=role;mat[ep.ALPHA]=alpha;mat.surface_render_method='BLENDED' if alpha=='BLEND' else 'DITHERED'
 bs=next(n for n in mat.node_tree.nodes if n.type=='BSDF_PRINCIPLED');bs.inputs['Roughness'].default_value=.72;bs.inputs['Specular IOR Level'].default_value=.18
 im=bpy.data.images.load(str(imgpath.resolve()),check_existing=False);im.colorspace_settings.name='sRGB';im.pack();tex=mat.node_tree.nodes.new('ShaderNodeTexImage');tex.image=im;tex.interpolation='Linear';mat.node_tree.links.new(tex.outputs['Color'],bs.inputs['Base Color'])
 if alpha=='BLEND':mat.node_tree.links.new(tex.outputs['Alpha'],bs.inputs['Alpha'])
 mat.node_tree.nodes.active=tex;tex.select=True;mat.diffuse_color=(.85,.79,.73,1.) if role=='Sclera' else (.35,.22,.48,1.)
 return mat
def disk(name,local_rows,hub,frame,mat,bounds):
 n=len(local_rows[0]);nr=len(local_rows);p=[q for row in local_rows for q in row]+[hub];faces=[(r*n+j,r*n+(j+1)%n,(r+1)*n+(j+1)%n,(r+1)*n+j)for r in range(nr-1)for j in range(n)]+[(nr*n,(nr-1)*n+j,(nr-1)*n+(j+1)%n)for j in range(n)]
 m=bpy.data.meshes.new(name);m.from_pydata([tuple(frame@Vector(q))for q in p],[],faces);m.update();o=bpy.data.objects.new(name,m);scene.collection.objects.link(o)
 for r in range(nr):
  a=m.attributes.new(f'{ep.ROW}{r:03d}','INT','EDGE');wanted={edge(r*n+j,r*n+(j+1)%n)for j in range(n)}
  for e in m.edges:a.data[e.index].value=int(edge(*e.vertices) in wanted)
 lay=m.uv_layers.new(name=name+'_ArtistUV0');lay.active_render=True;m.uv_layers.active=lay;lo,hi=bounds
 for f in m.polygons:
  f.use_smooth=True
  for i in f.loop_indices:
   q=p[m.loops[i].vertex_index];lay.data[i].uv=((q[0]-lo[0])/(hi[0]-lo[0]),(q[1]-lo[1])/(hi[1]-lo[1]))
 m.materials.append(mat);return o
def actual_tri_local(obj,frame):
 m=obj.data;m.calc_loop_triangles();inv=frame.inverted();p=[tuple(inv@(obj.matrix_world@q.co)) for q in m.vertices]
 return [tuple(p[i] for i in t.vertices)for t in m.loop_triangles]
def evaluate_depth(tris,p):
 found=[ep.lifted_z(t,p) for t in tris if all(ep.cross(t[i],t[(i+1)%3],p)>=-1e-12 for i in range(3))]
 assert found and max(found)-min(found)<1e-7,'Iris design point unsupported or ambiguous actual sclera depth'
 return sum(found)/len(found)
def contains(p,poly): # explicit actual (possibly nonconvex) aperture loop
 hit=False
 for a,b in zip(poly,poly[1:]+poly[:1]):
  if (a[1]>p[1])!=(b[1]>p[1]) and p[0]<(b[0]-a[0])*(p[1]-a[1])/(b[1]-a[1])+a[0]:hit=not hit
 return hit
def coverage(poly,frame,fit,sc,ir):
 st,_,_=bvhtree(sc);it,_,_=bvhtree(ir);lo,hi=np.min(poly,0),np.max(poly,0);rows={}
 for label,tree in [('raw',raw),('subsurf1',ev)]:
  visible=covered=0;miss=[]
  # Actual raw rim domain, projected posterior first-hit >3 mm is the
  # explicitly measured socket interior, not a skin-covered lip ray.
  for u in (np.arange(128)+.5)/128:
   for v in (np.arange(64)+.5)/64:
    x,y=lo+(hi-lo)*[u,v]
    if not contains((x,y),poly):continue
    p=frame@Vector((float(x),float(y),.08));d=Vector((0,1,0));q,_,_,sd=tree.ray_cast(p,d,.35)
    if q is None:continue
    plane=fit[0]*x+fit[1]*y+fit[2]
    if q.y-plane<=.003:continue
    visible+=1
    ds=[t.ray_cast(p,d,.35)[3]for t in (st,it)];ds=[float(z)for z in ds if z is not None]
    if ds and min(ds)<sd:covered+=1
    else:miss.append([float(x),float(y)])
  ratio=covered/visible if visible else 0
  rows[label]={'actual_posterior_visible_rays':visible,'new_layer_in_front_covered_rays':covered,'covered_fraction':ratio,'misses':len(miss)}
 return rows
stats={};eyes=[];fail=[]
for side,a in W.items():
 pos=np.array(a['actual_world_positions']);ids=a['new_source_rim_vertex_ids'];assert np.max(abs(pos-np.array([list(skin.matrix_world@skin.data.vertices[i].co)for i in ids])))<1e-8
 center=np.array(P['eyes'][side]['center']);fit=P['eyes'][side]['actual_rim_plane_y_coeff_xz_offset'];origin=(float(center[0]),float(fit[2]),float(center[2]))
 frame=Matrix(((1,0,0,origin[0]),(0,0,-1,origin[1]),(0,1,0,origin[2]),(0,0,0,1)))
 frame_obj=bpy.data.objects.new('Fate_Primary02_ArtistEyeFrame_'+side,None);scene.collection.objects.link(frame_obj);frame_obj.matrix_world=frame
 local=np.array([(q[0]-center[0],q[2]-center[2])for q in pos])
 if ep.signed_area(local.tolist())<0:local=local[::-1]
 localpoly=[tuple(q)for q in local]
 upper=np.array([(pos[ids.index(i),0]-center[0],pos[ids.index(i),2]-center[2])for i in a['upper_arc']])*.99
 def surface(x,y,bow):return -fit[0]*x-fit[1]*y+bow
 sr=[[(float(x*f),float(y*f),float(surface(x*f,y*f,bow)))for x,y in local]for f,bow in SCL_ROWS]
 sb=uv_bounds([q for row in sr for q in row]);sp=out/f'original-primary02-sclera-{side}.png';png(sp,sclera_paint(sb,upper))
 sm=make_material('Fate_Primary02_IndependentSclera_'+side,'Sclera','OPAQUE',sp);sc=disk('Fate_Primary02_CurvedSclera_'+side,sr,(0.,0.,SCL_HUB),frame,sm,sb)
 st=actual_tri_local(sc,frame);outline=np.array(IRIS_OUTLINE_MM)*.001;ic=np.array(IRIS_CENTER)
 ir=[]
 try:
  for f,offset in IRIS_ROWS:
   row=[]
   for q in outline*f+ic:
    x,y=q;row.append((float(x),float(y),float(evaluate_depth(st,q)+offset)))
   ir.append(row)
  hub=(float(ic[0]),float(ic[1]),float(evaluate_depth(st,ic)+IRIS_HUB))
 except AssertionError as e:
  fail.append({'side':side,'stage':'iris footprint source design','error':str(e)});eyes.append(sc);continue
 ib=uv_bounds([q for row in ir for q in row]);ip=out/f'original-primary02-iris-mask-{side}.png';png(ip,iris_paint(ib,outline))
 im=make_material('Fate_Primary02_IndependentIrisMask_'+side,'Iris','BLEND',ip);io=disk('Fate_Primary02_CurvedIrisMask_'+side,ir,hub,frame,im,ib)
 eyes.extend((sc,io));bpy.context.view_layer.update()
 r={'actual_aperture_rim_sha256':digest(a),'actual_aperture_width_height_m':[float(np.ptp(local[:,0])),float(np.ptp(local[:,1]))],'actual_sclera_projected_area_fraction_of_raw_rim':abs(ep.signed_area([(x*.99,y*.99)for x,y in local]))/abs(ep.signed_area(localpoly)),'sclera_pigment_sha256':sha(sp),'iris_mask_pigment_sha256':sha(ip)}
 try:r['patch_review']=ep.review_pair(sc,io,frame_obj,.00010,.00150)
 except ValueError as e:fail.append({'side':side,'stage':'explicit eye patch review','error':str(e)})
 for o in (sc,io):
  tree,_,_=bvhtree(o);contacts={'raw_skin_pairs':len(tree.overlap(raw)),'subsurf1_skin_pairs':len(tree.overlap(ev))}
  r[o.name+'_actual_skin_contact']=contacts
  if any(contacts.values()):fail.append({'side':side,'stage':'actual whole skin contact','object':o.name,'counts':contacts})
 r['actual_posterior_coverage']=coverage(localpoly,frame,fit,sc,io)
 if r['actual_sclera_projected_area_fraction_of_raw_rim']<.975 or any(x['covered_fraction']<.97 for x in r['actual_posterior_coverage'].values()):fail.append({'side':side,'stage':'actual aperture coverage','counts':r['actual_posterior_coverage']})
 stats[side]=r
# Cross-layer actual 3D intersection, including the opposite eye.
for i,o in enumerate(eyes):
 t,_,_=bvhtree(o)
 for q in eyes[:i]:
  g,_,_=bvhtree(q);count=len(t.overlap(g))
  if count:fail.append({'stage':'actual cross-layer contact','objects':[o.name,q.name],'pairs':count})
assert sha(src)==expected_src and sha(witness)==expected_witness and skin_digest()==skin_before
bpy.context.preferences.filepaths.save_version=0
candidate=out/('Fate-Primary02-CurvedEyeLayers-REJECTED.blend' if fail else 'Fate-Primary02-CurvedEyeLayers-DIAGNOSTIC.blend')
bpy.ops.wm.save_as_mainfile(filepath=str(candidate.resolve()),compress=True)
rec={'kind':'actual_primary02_independent_curved_eye_layer_architecture_diagnostic','source_sha256':expected_src,'rim_witness_sha256':expected_witness,'probe_sha256':sha(probe),'candidate_sha256':sha(candidate),'skin_geometry_uv_groups_materials_modifiers_transform_unchanged':True,'skin_source_asset_unchanged':True,'skin_prior_relative_geometry_pass':True,'skin_prior_absolute_geometry_pass':False,'sclera_explicit_artist_row_fraction_bow_m':SCL_ROWS,'iris_explicit_artist_outline_mm':IRIS_OUTLINE_MM,'iris_explicit_center_offset_m':IRIS_CENTER,'iris_explicit_layer_depth_rows_m':IRIS_ROWS,'source_eye_roles':stats,'actual_gate_failures':fail,'eye_layer_geometry_pass':not fail,'eye_layer_visual_accepted':False,'art_accepted':False,'native_signed':False,'no_sphere_or_external_geometry':True}
(out/'receipt.json').write_text(json.dumps(rec,indent=2,sort_keys=True)+'\n');print('Actual independent eye architecture diagnostic',sha(candidate),json.dumps(fail,sort_keys=True))
if fail:raise ValueError('Strict initial eye architecture candidate rejected; preserved without retuning')
