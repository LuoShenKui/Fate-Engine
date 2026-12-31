"""Actual authorized Shino VRM vs original rejected Primary02 eye-layer study.
Reads sources only. Records aggregate projected neutral footprint, material
ownership, topology and depth; no mesh, textures, user image, or renders saved.
Analytic frontal ray/alpha threshold only, not actual MToon transparency."""
import bpy,sys,json,hashlib,struct,math
import numpy as np
from pathlib import Path
from collections import Counter,defaultdict
from mathutils import Vector
from mathutils.bvhtree import BVHTree
shino,primary,witness,shino_view,primary_view,out=map(Path,sys.argv[sys.argv.index('--')+1:])
out.mkdir(exist_ok=False)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
expected_shino='1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5';expected_primary='ccc0f79ee19507b04e8d8e15ddf59a32cce99e9ff0cbb5f170d9c72ee6289da7';expected_w='37f0d8b2d09c94c0600cab156b8ad17bbe92ba102a446a27706b7696f00e6725'
assert (sha(shino),sha(primary),sha(witness))==(expected_shino,expected_primary,expected_w)
sv=json.loads(shino_view.read_text());pv=json.loads(primary_view.read_text())
assert sv['source_sha256']==expected_shino and pv['candidate_sha256']==expected_primary
W=json.loads(witness.read_text())
roles={}
raw=shino.read_bytes();n=struct.unpack_from("<I",raw,12)[0];g=json.loads(raw[20:20+n]);assert g['extensions']['VRM']['meta']['licenseName']=='CC0'
matinfo={x['name']:x for x in g['materials']}
def need(bool_,message):
 if not bool_:raise ValueError(message)
def mesh_role(o,material_index,forward,side):
 m=o.data;verts=np.array([list(o.matrix_world@v.co)for v in (m.shape_keys.key_blocks[0].data if m.shape_keys else m.vertices)])
 uv=m.uv_layers.active;m.calc_loop_triangles()
 V=[];U=[];ids=[];poly=[]
 for tri in m.loop_triangles:
  p=m.polygons[tri.polygon_index]
  if material_index is not None and p.material_index!=material_index:continue
  # All eye roles bilateral source, select by actual geometric side.
  # Skin remains full for real lid occlusion, not culling near midplane.
  if side and np.mean(verts[list(tri.vertices),0])*side<=0:continue
  V.append(verts[list(tri.vertices)].copy());ids.append(list(tri.vertices));poly.append(p.index)
  U.append([list(uv.data[i].uv)for i in tri.loops] if uv else [[0.,0.]]*3)
 return {"v":np.asarray(V),"uv":np.asarray(U),"ids":ids,"verts":verts,"poly":poly}
def boundary_and_flow(R):
 V=R['verts'];W=lambda i:tuple(np.round(V[i]*1e5).astype(int))
 edges=Counter();adj=defaultdict(set);xyz={};count=defaultdict(int)
 for t in R['ids']:
  q=[W(i)for i in t]
  for j,k in zip(t,q):xyz[k]=V[j]
  for a,b in zip(q,q[1:]+q[:1]):
   if a!=b:edges[tuple(sorted((a,b)))]+=1;adj[a].add(b);adj[b].add(a)
 B=defaultdict(set)
 for (a,b),c in edges.items():
  if c==1:B[a].add(b);B[b].add(a)
 U=set(B);loops=[]
 while U:
  seed=min(U);U.remove(seed);Q=[seed];seen={seed}
  while Q:
   p=Q.pop()
   for i in B[p]-seen:seen.add(i);U.discard(i);Q.append(i)
  closed=all(len(B[i])==2 for i in seen)
  if not closed:continue
  chain=[seed];prev=None
  while True:
   a=chain[-1];opts=B[a]-({prev}if prev else set());b=min(opts)
   if b==seed:break
   assert b not in chain;prev=a;chain.append(b)
  assert len(chain)==len(seen)
  arr=np.array([xyz[i]for i in chain]);levels=[len(chain)];visited=set(chain);last=visited.copy()
  for _ in range(3):
   last=set(j for i in last for j in adj[i])-visited;visited|=last;levels.append(len(last))
  loops.append({'ring':arr,'graph_levels':levels})
 return loops
def material_alpha(mat,mode,cutoff):
 if mode=='OPAQUE':return None
 need(mat and mat.use_nodes,"Actual texture alpha nodes required")
 tex=[n for n in mat.node_tree.nodes if n.type=='TEX_IMAGE'and n.image and n.outputs.get("Alpha") and n.outputs["Alpha"].is_linked]
 # imported glTF may route alpha via a math node but actual texture output linked.
 need(len(tex)==1,"Expected exactly one linked source image alpha: "+mat.name)
 im=tex[0].image; w,h=im.size;pix=np.empty(w*h*4,np.float32);im.pixels.foreach_get(pix);a=pix.reshape(h,w,4)[:,:,3].copy()
 return a
def signed2(t):
 q=t[:,1]-t[:,0];r=t[:,2]-t[:,0];return q[:,0]*r[:,1]-q[:,1]*r[:,0]
def metrics(R,f):
 v=R['v'];u=R['uv'];p=v[:,:,[0,2]];a=signed2(u);dn=signed2(p)*(-f)
 return {'triangles':len(v),'projected_front_winding_positive':int((dn>1e-12).sum()),'projected_front_winding_negative':int((dn< -1e-12).sum()),'projected_edge_on':int((abs(dn)<=1e-12).sum()),'uv_signed_positive':int((a>1e-12).sum()),'uv_signed_negative':int((a< -1e-12).sum()),'uv_degenerate':int((abs(a)<=1e-12).sum())}
def point_in_poly(poly,xx,zz):
 inside=np.zeros(xx.shape,dtype=bool)
 for a,b in zip(poly,np.roll(poly,-1,axis=0)):
  if abs(b[1]-a[1])>1e-12:
   inside^=((a[1]>zz)!=(b[1]>zz))&(xx<(b[0]-a[0])*(zz-a[1])/(b[1]-a[1])+a[0])
 return inside
def raster(R,f,xx,zz,mode,alpha,cutoff,front_only=False):
 # Independent geometric maximum depth and active alpha threshold depth.
 # UV linear interpolation; nearest texel sample explicit, no compositing claim.
 depth=np.full(xx.shape,-np.inf);opaque=np.full(xx.shape,-np.inf);alpha005=np.full(xx.shape,-np.inf);projected=np.zeros(xx.shape,bool)
 for t,u in zip(R['v'],R['uv']):
  x=t[:,0];z=t[:,2];d=t[:,1]*f
  den=(x[1]-x[0])*(z[2]-z[0])-(x[2]-x[0])*(z[1]-z[0])
  if abs(den)<1e-14 or (front_only and -f*den<=0):continue
  ix=np.flatnonzero((xx[0]>=x.min())&(xx[0]<=x.max()));iz=np.flatnonzero((zz[:,0]>=z.min())&(zz[:,0]<=z.max()))
  if not len(ix)or not len(iz):continue
  sl=np.ix_(iz,ix);X=xx[sl]-x[0];Z=zz[sl]-z[0];b=(X*(z[2]-z[0])-Z*(x[2]-x[0]))/den;c=((x[1]-x[0])*Z-(z[1]-z[0])*X)/den;a=1-b-c
  good=(a>=-1e-8)&(b>=-1e-8)&(c>=-1e-8);dd=a*d[0]+b*d[1]+c*d[2]
  projected[sl]|=good;depth[sl]=np.where(good,np.maximum(depth[sl],dd),depth[sl])
  if mode=='OPAQUE':al=np.ones(a.shape)
  else:
   uv=a[...,None]*u[0]+b[...,None]*u[1]+c[...,None]*u[2];h,w=alpha.shape
   # Blender active UV local image y=bottom. Exact source images in [0,1],
   # clamp at edge, do not infer wrap beyond source observed UV.
   X=np.minimum(w-1,np.maximum(0,np.floor(uv[...,0]*w).astype(int)));Y=np.minimum(h-1,np.maximum(0,np.floor(uv[...,1]*h).astype(int)));al=alpha[Y,X]
  t50=cutoff if mode=='MASK'else .5;t05=cutoff if mode=='MASK'else .05
  for arr,cut in ((opaque,t50),(alpha005,t05)):
   hit=good&(al>=cut);arr[sl]=np.where(hit,np.maximum(arr[sl],dd),arr[sl])
 return depth,opaque,alpha005
def bbox(mask,xx,zz,rw,rh):
 if not mask.any():return None
 return [float((xx[mask].max()-xx[mask].min())/rw),float((zz[mask].max()-zz[mask].min())/rh)]
def topology_tree(R):
 V=R['verts'];T=R['ids'];return BVHTree.FromPolygons([Vector(x)for x in V],T,all_triangles=True)
def eye_report(label,side,f,RR,ring,flow,materials):
 p=ring[:,[0,2]];lo=p.min(0);hi=p.max(0);rw,rh=hi-lo;center=(lo+hi)/2
 # Wider physical window includes independently authored overlay/clearance:
 # +/- 0.6 aperture width & +/- 1.15 aperture height around center.
 nx,nz=192,176;x=np.linspace(center[0]-.82*rw,center[0]+.82*rw,nx);z=np.linspace(center[1]-1.05*rh,center[1]+1.05*rh,nz);xx,zz=np.meshgrid(x,z);ap=point_in_poly(p,xx,zz);num=int(ap.sum());need(num>100,"Actual aperture raster empty")
 result={};ras={};cull={};trees={}
 for k,R in RR.items():
  if not len(R['v']):continue
  m,mode,cut,double_sided=materials[k];a=material_alpha(m,mode,cut)
  ras[k]=raster(R,f,xx,zz,mode,a,cut);geo,op,aa=ras[k];GM=np.isfinite(geo);M=np.isfinite(op);A=np.isfinite(aa)
  cull[k]=raster(R,f,xx,zz,mode,a,cut,front_only=not double_sided)[1]
  # True skin loops / separate support layer outer boundaries. Only count
  # topological cycles, not artist-assumed crease semantics.
  rings=boundary_and_flow(R)
  result[k]={**metrics(R,f),'material_name':m.name if m else None,'material_double_sided':double_sided,'actual_closed_boundary_vertex_counts_10um':sorted(len(q['ring'])for q in rings),'uv0_min_max':[R['uv'].min(axis=(0,1)).tolist(),R['uv'].max(axis=(0,1)).tolist()],'alpha50_source_culled_coverage_of_aperture':float((np.isfinite(cull[k])&ap).sum()/num),'alpha_mode':mode,'alpha_cutoff':cut if mode=='MASK'else None,'projected_geometry_width_height_over_aperture':bbox(GM,xx,zz,rw,rh),'alpha50_width_height_over_aperture':bbox(M,xx,zz,rw,rh),'alpha50_area_over_aperture':float(M.sum()/num),'alpha05_area_over_aperture':float(A.sum()/num),'alpha50_inside_aperture_fraction':float((M&ap).sum()/max(M.sum(),1)),'alpha50_coverage_of_aperture':float((M&ap).sum()/num)}
  if k!='skin':trees[k]=topology_tree(R)
 iris=ras['iris'][1];I=np.isfinite(iris);sd=ras['skin'][1];scl=ras['sclera'][1]
 # Skin-only opacity vs iris, and independent ink geometrical occlusion
 # against active alpha50. Strict >.01mm to avoid depth ties/noise.
 front_skin=I&(sd>iris+1e-5)
 ink_roles=[x for x in ('eyeline','lash')if x in ras]
 ink_depth=np.maximum.reduce([ras[k][1]for k in ink_roles])if ink_roles else np.full(iris.shape,-np.inf)
 visible=I&~front_skin&~(ink_depth>iris+1e-5)
 # Real aperture upper/lower z envelopes at same x, not simple iris bbox.
 upper=np.full(nx,-np.inf);lower=np.full(nx,np.inf)
 for j in range(nx):
  q=zz[:,j][ap[:,j]]
  if len(q):upper[j]=q.max();lower[j]=q.min()
 valid=np.isfinite(upper)&np.isfinite(lower);above=I&valid[None,:]&(zz>upper[None,:]);below=I&valid[None,:]&(zz<lower[None,:])
 overlap=I&np.isfinite(scl);dd=iris[overlap]-scl[overlap]
 for role in ink_roles:
  mk=np.isfinite(ras[role][1]);den=max(int(mk.sum()),1)
  result[role]['alpha50_above_upper_contour_fraction']=float((mk&valid[None,:]&(zz>upper[None,:])).sum()/den)
  result[role]['alpha50_below_lower_contour_fraction']=float((mk&valid[None,:]&(zz<lower[None,:])).sum()/den)
  result[role]['alpha50_lateral_to_rim_x_range_fraction']=float((mk&~valid[None,:]).sum()/den)
 ci=cull['iris'];cs=cull['sclera'];ct=cull['skin'];cv=np.isfinite(ci);ci_visible=cv&~(ct>ci+1e-5)&~(ink_depth>ci+1e-5)
 c_overlap=cv&np.isfinite(cs);cd=ci[c_overlap]-cs[c_overlap]
 result['cull_sensitivity']={'source_sidedness_applied':True,'iris_visible_area_over_aperture':float((ci_visible&ap).sum()/num),'sclera_alpha_coverage_over_aperture':float((np.isfinite(cs)&ap).sum()/num),'iris_sclera_overlap_samples':len(cd),'iris_minus_sclera_depth_mm_min_median_max':[float(v*1000)for v in (cd.min(),np.median(cd),cd.max())]if len(cd)else None,'note':'Analytic sidedness sensitivity only; not runtime rasterizer or source transparency ordering.'}
 # Frontal active iris outline fraction outside ideal actual ring and
 # cut by other surfaces. This is diagnostic, not MToon render ordering.
 iris_area=int(I.sum());need(iris_area>20,"Actual iris alpha footprint too small")
 result['iris_visibility']={'alpha50_mask_samples':iris_area,'alpha50_projected_visible_bbox_over_aperture':bbox(visible&ap,xx,zz,rw,rh),'alpha50_visible_area_over_aperture':float((visible&ap).sum()/num),'alpha50_outside_actual_aperture_fraction':float((I&~ap).sum()/iris_area),'alpha50_above_upper_contour_fraction':float(above.sum()/iris_area),'alpha50_below_lower_contour_fraction':float(below.sum()/iris_area),'alpha50_occluded_by_skin_depth_fraction':float(front_skin.sum()/iris_area),'alpha50_occluded_by_separate_eyeline_or_lash_fraction':float((I&(ink_depth>iris+1e-5)).sum()/iris_area),'sclera_depth_overlap_samples':len(dd),'iris_minus_sclera_depth_mm_min_median_max':[float(v*1000)for v in (dd.min(),np.median(dd),dd.max())]if len(dd)else None}
 # Actual geometry triangle intersection counts (nonzero intentional
 # overlap still requires artist role/contact review; no gate inferred).
 skin_tree=topology_tree(RR['skin']);pairs={}
 for k,t in trees.items():
  pairs[k+'_skin']=len(t.overlap(skin_tree))
 for i,k in enumerate(trees):
  for j,h in enumerate(trees):
   if j>i:pairs[k+'_'+h]=len(trees[k].overlap(trees[h]))
 # Aperture slope and topology support, distinct from crease paint.
 ix=int(np.argmin(p[:,0]));jx=int(np.argmax(p[:,0]));roll=p.tolist();q=roll[ix:]+roll[:ix];right=q.index(roll[jx]);A=np.asarray(q[:right+1]);B=np.asarray([q[0]]+q[:right-1:-1]);up,down=(A,B)if A[:,1].mean()>B[:,1].mean()else(B,A)
 result['aperture']={'raw_rim_vertices':len(ring),'upper_arc_vertices_inclusive_canthi':len(up),'lower_arc_vertices_inclusive_canthi':len(down),'width_height_mm':[float(rw*1000),float(rh*1000)],'width_to_height':float(rw/rh),'canthal_height_difference_over_width':float((p[jx,1]-p[ix,1])/rw),'geodesic_skin_vertex_counts_from_rim_0_1_2_3_edges':flow,'raw_aperture_sample_count':num,'frontal_grid_resolution':[nx,nz]}
 result['actual_raw_bvh_triangle_pairs']=pairs
 return result
bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.import_scene.gltf(filepath=str(shino),merge_vertices=False)
s=bpy.context.scene
need(all(s.objects.get(n)for n in ('Face','Body','Hair001')),"Shino intact original scene required")
for o in s.objects:
 if o.type=='ARMATURE':o.data.pose_position='REST'
 if o.type=='MESH'and o.data.shape_keys:
  for k in o.data.shape_keys.key_blocks[1:]:k.value=0
bpy.context.view_layer.update();o=s.objects['Face']
role_names={'skin':'Face_00_SKIN','sclera':'EyeWhite_00_EYE','iris':'EyeIris_00_EYE','highlight':'EyeHighlight_00_EYE','eyeline':'FaceEyeline_00_FACE','lash':'FaceEyelash_00_FACE','brow':'FaceBrow_00_FACE','extra':'EyeExtra_01_EYE'}
M={k:next(i for i,x in enumerate(o.material_slots)if name in x.material.name)for k,name in role_names.items()}
rawskin=mesh_role(o,M['skin'],1,None);loops=boundary_and_flow(rawskin)
eye_loops=[q for q in loops if len(q['ring'])==24];assert len(eye_loops)==2
reports={}
for side,sign in [('x_positive',1),('x_negative',-1)]:
 loop=next(q for q in eye_loops if np.mean(q['ring'][:,0])*sign>0)
 R={k:mesh_role(o,i,1,None if k=='skin'else sign)for k,i in M.items()};mats={}
 for k,i in M.items():
  m=o.material_slots[i].material;mi=matinfo[m.name];mats[k]=(m,mi.get('alphaMode','OPAQUE'),mi.get('alphaCutoff',.5),mi.get('doubleSided',False))
 reports[side]=eye_report('Shino',side,1,R,loop['ring'],loop['graph_levels'],mats)
bpy.ops.wm.open_mainfile(filepath=str(primary),use_scripts=False);s=bpy.context.scene;skin=s.objects['Fate_Artist_CC0_MaturePrimary02Retopo_SkinDraft'];Rskin=mesh_role(skin,None,-1,None);primary_results={}
# Primary source aperture is artificially closed posterior, explicit ring
# rather than a topological hole. Graph levels follow real source edges
# restricted to actual exterior skin+posterior combined; this is counted.
adj=defaultdict(set)
for e in skin.data.edges:
 a,b=e.vertices;adj[a].add(b);adj[b].add(a)
for side in ('L','R'):
 q=W[side];ids=q['new_source_rim_vertex_ids'];ring=np.array([list(skin.matrix_world@skin.data.vertices[i].co)for i in ids]);need(np.max(abs(ring-np.asarray(q['actual_world_positions'])))<1e-8,'Exact Primary02 aperture witness')
 last=set(ids);visited=last.copy();levels=[len(last)]
 for _ in range(3):
  last=set(j for i in last for j in adj[i])-visited;visited|=last;levels.append(len(last))
 sc=s.objects['Fate_Primary02_CurvedSclera_'+side];ir=s.objects['Fate_Primary02_CurvedIrisMask_'+side];RR={'skin':Rskin,'sclera':mesh_role(sc,None,-1,None),'iris':mesh_role(ir,None,-1,None)}
 mats={'skin':(None,'OPAQUE',.5,True),'sclera':(sc.data.materials[0],'OPAQUE',.5,not sc.data.materials[0].use_backface_culling),'iris':(ir.data.materials[0],'BLEND',.5,not ir.data.materials[0].use_backface_culling)}
 primary_results[side]=eye_report('Primary02',side,-1,RR,ring,levels,mats)
need((sha(shino),sha(primary),sha(witness))==(expected_shino,expected_primary,expected_w),'Source changed')
doc={'kind':'actual-source-comparative-eye-role-topology-alpha-frontal-witness','source_unchanged':True,'shino_source_sha256':expected_shino,'primary02_source_sha256':expected_primary,'primary_rim_witness_sha256':expected_w,'existing_shino_view_receipt_sha256':sha(shino_view),'existing_primary02_view_receipt_sha256':sha(primary_view),'shino_reference_only':True,'primary02_art_accepted':False,'native_art_or_rig_acceptance':False,'method':'Original neutral source actual vertices/active UV, position-welded source skin aperture rings (10um) versus Primary02 explicit artist rim; gather every material triangle; independent frontal projected geometric and nearest-texel alpha threshold 5% and50% (MASK source cutoff), unculled raw geometry support plus source-sidedness sensitivity, no anti-alias / transparency ordering / MToon or stereo render claim. Skin depth and independent layer depth, actual raw BVH geometry pairs, not semantic contact approval. No hair occlusion or source image output. Original Shino clothed intact.', 'shino':reports,'primary02':primary_results}
(out/'receipt.json').write_text(json.dumps(doc,indent=2));print(json.dumps({k:{s:v['iris_visibility']for s,v in doc[k].items()}for k in ('shino','primary02')},indent=2))
