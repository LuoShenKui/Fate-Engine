"""Actual Blender sewing/drape diagnostic with explicit original C panel seams.
This is not an artist-approved blouse or a signed Fate cloth asset.
Preserve all actual failed fit/contact cases; no native cage conversion.
"""
import bpy,sys,json,math,hashlib
from pathlib import Path
from collections import Counter,defaultdict
from mathutils import Vector,Quaternion
from mathutils.bvhtree import BVHTree
import numpy as np
args=sys.argv[sys.argv.index('--')+1:];recipe,out=map(Path,args);out.mkdir(parents=True,exist_ok=False)
sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source_sha=sha(bpy.data.filepath);C=json.loads(recipe.read_text());sc=next(s for s in bpy.data.scenes if s.get('fate_offline_torso_art_v06'));bpy.context.window.scene=sc
rig=sc.objects[sc['fate_keypose_rig']];body=sc.objects['Fate_OriginalBody_ShoulderArt_v06_UNAPPROVED'];shirt=sc.objects['Fate_ArtistOpenBlouse_v06_UNAPPROVED']
rig.animation_data.action=None
for b in rig.pose.bones:b.rotation_mode='QUATERNION';b.rotation_quaternion=Quaternion();b.scale=(1,1,1);b.location=(0,0,0)
for o in (body,shirt):
 for k in o.data.shape_keys.key_blocks:
  if k.name!='Basis':k.value=1. if k.name=='ART_TORSO_ClavicleShoulder_v01'else 0.
sc.frame_set(1);bpy.context.view_layer.update()
def evaluated(o):
 dg=bpy.context.evaluated_depsgraph_get();ev=o.evaluated_get(dg);m=ev.to_mesh();m.calc_loop_triangles();p=[o.matrix_world@v.co for v in m.vertices];t=[tuple(q.vertices)for q in m.loop_triangles];ev.to_mesh_clear();return p,t
base,ft=evaluated(shirt);assert len(base)==488 and len(ft)==864 and [list(q)for q in ft]==C['garment_faces']
bp,bt=evaluated(body);body_tree=BVHTree.FromPolygons(bp,bt,all_triangles=True,epsilon=0);old_tree=BVHTree.FromPolygons(base,ft,all_triangles=True,epsilon=0);assert not old_tree.overlap(body_tree),'C neutral must be actual collision-free initial pattern'
def selfpairs(p,t):
 tree=BVHTree.FromPolygons(p,t,all_triangles=True,epsilon=0)
 return {(i,j)for i,j in tree.overlap(tree)if i<j and not set(t[i])&set(t[j])}
assert not selfpairs(base,ft),'C neutral self contacts'
# Exact additional original neck/waist and hair surfaces in neutral.
# Neck/skirt are actual solver colliders; old hair recorded as strict
# contact diagnostic (not an inherited physical garment cage).
other_sources=[]
for ob in sc.objects:
 if ob.type=='MESH'and any(k in ob.name for k in ('Neck_Interface','Pleated_Skirt','SideLock','BackLock','Hair_Cap','Fringe_')):
  pp,tt=evaluated(ob);other_sources.append((ob.name,pp,tt,BVHTree.FromPolygons(pp,tt,all_triangles=True,epsilon=0)))
assert all(not old_tree.overlap(t)for n,p,t0,t in other_sources),'C neutral additional source clearance must be true'

# Split actual original C pattern along explicit front/back torso, two
# sleeve cylindrical seams and separate collar facing. Own author UV0
# identifies cylindrical seam corners; never infer weld near arbitrary
# spatial points (source vertex IDs are the only seam ownership).
split=[];split_src=[];split_panel=[];split_uv=[];split_map={};newfaces=[];face_panel=[];original_face=[]
for fi,q in enumerate(ft):
 panel=C['garment_source_correspondence'][fi]['garment_panel'];pu=C['garment_own_pattern_corner_uv'][fi]
 if panel=='Torso':panel='Torso.Front'if sum(base[i].y for i in q)<0 else 'Torso.Back'
 ids=[]
 for j,src in enumerate(q):
  u,v=pu[j]
  if panel=='Torso.Front' and u>.5:u-=1
  key=(panel,src,round(u,8),round(v,8))
  if key not in split_map:
   split_map[key]=len(split);split.append(base[src].copy());split_src.append(src);split_panel.append(panel);split_uv.append((u,v))
  ids.append(split_map[key])
 assert len(set(ids))==3;newfaces.append(tuple(ids));face_panel.append(panel);original_face.append(fi)
# Exact seam ownership pairs (there may be three panel incidences at a
# junction); tree/chain loose edges only, no hidden nearby-point weld.
dups=defaultdict(list)
for i,src in enumerate(split_src):dups[src].append(i)
sew=[]
for src,ids in sorted(dups.items()):
 if len(ids)>1:
  ids=sorted(ids,key=lambda i:(split_panel[i],split_uv[i],i));sew.extend((ids[0],j)for j in ids[1:])
assert sew
# Create actual panel mesh with no loose edges first; UV unwrap disks
# (existing explicit seams produce independent panels). Scale each island
# into physical-meter planar pattern using least-squares edge length fit.
tempmesh=bpy.data.meshes.new('Fate temporary pattern unwrap');tempmesh.from_pydata(split,[],newfaces);tempmesh.update();temp=bpy.data.objects.new('Fate temporary pattern unwrap',tempmesh);sc.collection.objects.link(temp)
for o in sc.objects:
 if o.type=='MESH':o.select_set(False)
temp.hide_set(False);temp.hide_viewport=False;temp.select_set(True);bpy.context.view_layer.objects.active=temp
uv=tempmesh.uv_layers.new(name='Initial_C_pattern_UV')
for p in tempmesh.polygons:
 for li in p.loop_indices:uv.data[li].uv=split_uv[tempmesh.loops[li].vertex_index]
bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.uv.unwrap(method='ANGLE_BASED',margin=.001);bpy.ops.object.mode_set(mode='OBJECT')
flat_uv={}
for p in tempmesh.polygons:
 for li in p.loop_indices:
  i=tempmesh.loops[li].vertex_index;u=tuple(tempmesh.uv_layers.active.data[li].uv)
  if i in flat_uv and max(abs(a-b)for a,b in zip(u,flat_uv[i]))>1e-5:raise ValueError('Unexpected unwrap seam; panel topology must preserve explicit source seam')
  flat_uv[i]=u
assert len(flat_uv)==len(split)
panel_indices=defaultdict(list)
for i,p in enumerate(split_panel):panel_indices[p].append(i)
edges=Counter(tuple(sorted((a,b)))for q in newfaces for a,b in zip(q,q[1:]+q[:1]));flat=[None]*len(split);metrics={};cursor=0.
for panel,ids in sorted(panel_indices.items()):
 s=set(ids);pe=[(a,b)for (a,b) in edges if a in s and b in s];X=[];Y=[]
 for a,b in pe:
  u=Vector(flat_uv[a])-Vector(flat_uv[b]);X.append([u.x*u.x,u.y*u.y]);Y.append((split[a]-split[b]).length_squared)
 sol=np.linalg.lstsq(np.asarray(X),np.asarray(Y),rcond=None)[0]
 # If reshape is too ill-conditioned, use uniform metric fit (not
 # fabricate a negative scale); report resulting edge distortion.
 if any(v<=1e-9 for v in sol):
  scale=sum(Y)/max(1e-12,sum(x+y for x,y in X));sol=[scale,scale]
 sx,sy=(math.sqrt(float(v))for v in sol);xmin=min(flat_uv[i][0]*sx for i in ids);ymin=min(flat_uv[i][1]*sy for i in ids)
 for i in ids:flat[i]=Vector((flat_uv[i][0]*sx-xmin+cursor,flat_uv[i][1]*sy-ymin,0))
 width=max(flat[i].x for i in ids)-cursor;height=max(flat[i].y for i in ids);cursor+=width+.06
 rr=[(flat[a]-flat[b]).length/max(1e-8,(split[a]-split[b]).length)for a,b in pe];metrics[panel]={'vertices':len(ids),'physical_width_m':width,'physical_height_m':height,'flat_vs_arranged_edge_ratio_min':min(rr),'flat_vs_arranged_edge_ratio_max':max(rr),'flat_vs_arranged_edge_ratio_median':float(np.median(rr)),'metric_scale_xy':[sx,sy]}
# One coherent sewing-pattern constraint correction from actual D1
# localization, not force/gate change. True matching 2D seam metric:
# corresponding panel edge lengths use the same physical source C edge
# target; solve only declared seam edges, harmonic small interior
# displacement preserves panel shape. Explicit planar inversion guard.
flat_before=[p.copy()for p in flat];source_edges=defaultdict(list)
for a,b in sorted(edges):
 source_edges[tuple(sorted((split_src[a],split_src[b])))].append((a,b))
matched={src:rows for src,rows in source_edges.items()if len(rows)>1}
constraints=[];boundary=set()
for (sa,sb),rows in sorted(matched.items()):
 target=(base[sa]-base[sb]).length
 for a,b in rows:constraints.append((a,b,target));boundary.update((a,b))
def mismatch(coords):
 return max(max((coords[a]-coords[b]).length for a,b in E)-min((coords[a]-coords[b]).length for a,b in E)for E in matched.values())
before_mismatch=mismatch(flat)
for _ in range(100):
 for a,b,target in constraints:
  d=flat[b]-flat[a];L=d.length
  if L>1e-9:
   u=d*((L-target)/L*.5);flat[a]+=u;flat[b]-=u
neighbor_flat=[set()for _ in flat]
for a,b in edges:neighbor_flat[a].add(b);neighbor_flat[b].add(a)
deltas=[flat[i]-flat_before[i]if i in boundary else Vector()for i in range(len(flat))]
for _ in range(40):
 nd=[v.copy()for v in deltas]
 for i in range(len(flat)):
  if i not in boundary and neighbor_flat[i]:nd[i]=.92*sum((deltas[j]for j in neighbor_flat[i]),Vector())/len(neighbor_flat[i])
 deltas=nd
for i in range(len(flat)):
 if i not in boundary:flat[i]=flat_before[i]+deltas[i]
after_mismatch=mismatch(flat);assert after_mismatch<=.00015,'Physical matched sewing edge lengths did not converge'
rat=[]
for a,b,c in newfaces:
 A=(flat_before[b]-flat_before[a]).cross(flat_before[c]-flat_before[a]).z;B=(flat[b]-flat[a]).cross(flat[c]-flat[a]).z
 assert abs(A)>1e-10 and A*B>0,'Planar seam correction inverted/degenerate pattern face'
 rat.append(abs(B/A))
assert min(rat)>.1
seam_metric={'matched_source_edge_count':len(matched),'original_flat_mismatch_max_m':before_mismatch,'corrected_flat_mismatch_max_m':after_mismatch,'planar_min_area_ratio_vs_previous':min(rat),'max_pattern_vertex_displacement_m':max((a-b).length for a,b in zip(flat,flat_before)),'interior_harmonic_transfer':True,'explicit_source_edge_length_targets':[[a,b,t]for a,b,t in constraints]}
# Offset only duplicate seam vertices toward own panel interior by 1.5mm
# plus 0.8mm outward surface normal, to give actual initial sewing gap.
# The C original arrangement is not modified and source IDs preserved.
norm=[Vector()for _ in split];neighbor=[set()for _ in split]
for a,b,c in newfaces:
 n=(split[b]-split[a]).cross(split[c]-split[a])
 for i in (a,b,c):norm[i]+=n
 for i,j,k in ((a,b,c),(b,a,c),(c,a,b)):neighbor[i].update((j,k))
arr=[p.copy()for p in split]
for src,ids in dups.items():
 if len(ids)<2:continue
 for i in ids:
  n=norm[i].normalized();d=sum((split[j]-split[i]for j in neighbor[i]),Vector());d-=n*d.dot(n)
  if d.length>1e-9:arr[i]+=d.normalized()*.0015+n*.0008
# Shared structural seam anchors. D1 actual worst seam330 had two
# competing pinned positions; shoulder270/290 had mixed pinned/free
# copies of same physical stitch. Use one target position at the exact
# original sewn C source vertex, with common existing strongest pin
# strength for all duplicate copies; nonstructural seam vertices stay
# free and still use finite actual sewing springs and self collision.
pinmap={};pin_anchor_rows=[]
for i,src in enumerate(split_src):
 reg=C['garment_vertex_regions'][src];p=base[src];w=0.
 if reg in ('OpenNeckFacing','OpenNeckFoldEdge'):w=.65
 elif p.z>1.335 and abs(p.x)>.07 and abs(p.x)<.25 and 'Sleeve' not in split_panel[i]:w=.45
 if w:pinmap[i]=w
for src,ids in dups.items():
 w=max(pinmap.get(i,0)for i in ids)
 if len(ids)>1 and w>0:
  oldpin=[pinmap.get(i,0)for i in ids]
  for i in ids:pinmap[i]=w;arr[i]=base[src].copy()
  pin_anchor_rows.append({'source_vertex_id':src,'split_ids':ids,'previous_pin_weights':oldpin,'shared_existing_max_pin_weight':w,'common_target_arranged_xyz_m':list(base[src])})
initial_tree=BVHTree.FromPolygons(arr,newfaces,all_triangles=True,epsilon=0)
initial_body=len(initial_tree.overlap(body_tree));initial_other={n:len(initial_tree.overlap(t))for n,p,tt,t in other_sources if initial_tree.overlap(t)}
# Save actual static original body collision surface, no source mesh write.
# All simulation in separate scene context with exact C neutral positions.
mesh=bpy.data.meshes.new('Fate sewing assembly panels');mesh.from_pydata(arr,sew,newfaces);mesh.update();garment=bpy.data.objects.new('Fate_ArtistSewingPanels_DRAFT',mesh);sc.collection.objects.link(garment)
# Explicit UV layout reflects 2D metric pattern; separate portable actual
# flat pattern points retained, not an implicit texture/material approval.
uv=mesh.uv_layers.new(name='ArtistFlatPatternUV');maxx=max(p.x for p in flat);maxy=max(p.y for p in flat)
for p in mesh.polygons:
 for li in p.loop_indices:
  i=mesh.loops[li].vertex_index;uv.data[li].uv=(flat[i].x/maxx,flat[i].y/maxy)
for p in mesh.polygons:p.use_smooth=True
garment.shape_key_add(name='Basis');rest=garment.shape_key_add(name='ART_FlatMetricPatternRest',from_mix=False)
for i,p in enumerate(flat):rest.data[i].co=p
rest.value=0
# Preserve source mapping/artist roles in mesh groups for honest transfer
# targets later (not deform weights or accepted physical cages).
for panel,ids in panel_indices.items():garment.vertex_groups.new(name='ART_Panel_'+panel).add(ids,1,'REPLACE')
g=garment.vertex_groups.new(name='ART_NeckShoulderPins');pins=pinmap
for i,w in pins.items():g.add([i],w,'REPLACE')
# Collider is exact actual neutral body geometry. Source body/rig, vest,
# shirt and skirt remain private unchanged; hide source render/viewport
# to avoid accidental other colliders and all old physical cloth claims.
cm=bpy.data.meshes.new('Fate original neutral body collision mesh');cm.from_pydata(bp,[],bt);cm.update();collider=bpy.data.objects.new('Fate_OriginalBodySewingCollider_DRAFT',cm);sc.collection.objects.link(collider)
collision=collider.modifiers.new('Actual body collision','COLLISION');collider.collision.thickness_outer=.0015
extra_colliders=[]
for n,p,t0,t in other_sources:
 if not any(k in n for k in ('Neck_Interface','Pleated_Skirt')):continue
 m=bpy.data.meshes.new(n+' Sewing exact collision');m.from_pydata(p,[],t0);m.update();o=bpy.data.objects.new(n+' Sewing exact collision',m);sc.collection.objects.link(o);o.modifiers.new('Actual source neck/waist collision','COLLISION');o.collision.thickness_outer=.0015;extra_colliders.append(o)

bpy.data.objects.remove(temp,do_unlink=True)
for o in sc.objects:
 if o.type=='MESH'and o not in [garment,collider]+extra_colliders:o.hide_render=True;o.hide_viewport=True
garment.hide_render=False;garment.hide_viewport=False;collider.hide_render=False;collider.hide_viewport=False
# Actual Blender native cloth spring solver; finite force, body and self
# collision on, use explicit flat rest shape while beginning arranged.
cloth=garment.modifiers.new('Actual finite sewing and drape','CLOTH');st=cloth.settings;cs=cloth.collision_settings
st.quality=7;st.mass=.055;st.tension_stiffness=24;st.compression_stiffness=18;st.shear_stiffness=12;st.bending_stiffness=.45;st.tension_damping=5;st.compression_damping=5;st.shear_damping=5;st.bending_damping=.5
st.vertex_group_mass=g.name;st.pin_stiffness=10
st.use_sewing_springs=True;st.sewing_force_max=30.
st.rest_shape_key=rest
cs.use_collision=True;cs.distance_min=.0025;cs.collision_quality=5;cs.use_self_collision=True;cs.self_distance_min=.002
sc.render.fps=24;sc.frame_start=1;sc.frame_end=60;cloth.point_cache.frame_start=1;cloth.point_cache.frame_end=60
# Exact explicit seam gap and metric stretch proof from actual evaluated
# cloth mesh every sampled frame; no unsupported shape assumed.
pattern={'kind':'actual Blender panel sewing rest source, no native admission','source_c_recipe_sha256':sha(recipe),'source_private_c_blend_sha256':source_sha,'source_vertex_count':len(base),'panel_split_vertices':len(split),'triangles':len(newfaces),'panel_names':sorted(panel_indices),'panel_source_vertex_ids':split_src,'panel_vertex_roles':split_panel,'panel_faces':newfaces,'panel_original_c_face_ids':original_face,'panel_flat_rest_xyz_m':[list(v)for v in flat],'panel_initial_arranged_xyz_m':[list(v)for v in arr],'sewing_pairs_source_identity_only':sew,'pin_vertex_weight':{str(i):w for i,w in pins.items()},'panel_metric_fit_before_seam_correction':metrics,'actual_matched_seam_metric_correction':seam_metric,'shared_structural_seam_anchor_rows':pin_anchor_rows,'finite_sewing_force_N':st.sewing_force_max,'rest_shape_key':st.rest_shape_key.name,'body_collision_distance_m':cs.distance_min,'body_collider_outer_margin_m':collider.collision.thickness_outer,'self_collision_distance_m':cs.self_distance_min,'actual_initial_body_pairs':initial_body,'actual_initial_additional_contact_pairs':initial_other,'native_admitted':False}
(out/'sewing-pattern-source.json').write_text(json.dumps(pattern,indent=2)+'\n')
# Save an independent editable authored starting scene (the actual flat
# rest shape and seam edges). It is not a native runtime asset.
sc.name='UNAPPROVED actual panel sewing proof';sc['fate_offline_panel_sewing_draft']=True;sc.frame_set(1);bpy.context.view_layer.update();bpy.data.libraries.write(str(out/'private-editable-sewing-pattern.blend'),{sc},compress=True,fake_user=True)
samples=[];sample_frames={1,2,4,8,12,18,24,36,48,60}
base_area=[]
for a,b,c in newfaces:base_area.append((arr[b]-arr[a]).cross(arr[c]-arr[a]).length*.5)
def measure(p,f):
 tree=BVHTree.FromPolygons(p,newfaces,all_triangles=True,epsilon=0);pairs=selfpairs(p,newfaces);declared={q for q in pairs if set(split_src[i]for i in newfaces[q[0]])&set(split_src[i]for i in newfaces[q[1]])}
 gap=[(p[a]-p[b]).length for a,b in sew];ratio=[(p[a]-p[b]).length/max(1e-9,(flat[a]-flat[b]).length)for a,b in edges];ar=[]
 for i,(a,b,c)in enumerate(newfaces):ar.append((p[b]-p[a]).cross(p[c]-p[a]).length*.5/max(1e-12,base_area[i]))
 return {'frame':f,'actual_body_pairs':len(tree.overlap(body_tree)),'actual_other_source_pairs':{n:len(tree.overlap(t))for n,p,t0,t in other_sources if tree.overlap(t)},'raw_nonadjacent_self_pairs':len(pairs),'declared_same_source_seam_pair_count':len(declared),'nonseam_self_pairs':len(pairs-declared),'seam_gap_max_m':max(gap),'seam_gap_mean_m':sum(gap)/len(gap),'edge_stretch_min_ratio':min(ratio),'edge_stretch_max_ratio':max(ratio),'edge_stretch_p95_ratio':float(np.quantile(ratio,.95)),'min_area_ratio_vs_arranged':min(ar),'low_area_triangles':sum(x<.1 for x in ar),'actual_finite':all(math.isfinite(x)for v in p for x in v)}
# Starting intersection is a strict failure and cannot begin a physical
# drape if source panels penetrate collider. Preserve diagnostic.
last=[];abort=None
if initial_body or initial_other:
 abort='Initial panel separation penetrates exact source collider; no simulation admitted'
else:
 for f in range(1,61):
  sc.frame_set(f);bpy.context.view_layer.update();p,t=evaluated(garment);assert t==newfaces and len(p)==len(arr)
  if f in sample_frames:
   row=measure(p,f);samples.append(row);print('SEW',f,row,flush=True)
   if not row['actual_finite'] or row['edge_stretch_max_ratio']>10 or row['min_area_ratio_vs_arranged']<1e-5:
    abort='Actual solver severe distortion/nonfinite; stop bounded run';last=p;break
  last=p
# Welded candidate preview only if declared seam closure passes.
# Never use arbitrary merge-by-distance or delete contacts. Preview is
# separate exactly source-ID-based welded topology from actual solver.
welded=None;preview=None
if last:
 gap=max((last[a]-last[b]).length for a,b in sew);wp=[sum((last[i]for i in dups[src]),Vector())/len(dups[src])for src in range(len(base))];wf=ft
 wt=BVHTree.FromPolygons(wp,wf,all_triangles=True,epsilon=0);wself=selfpairs(wp,wf)
 welded={'exact_original_c_vertices':len(wp),'exact_original_c_triangles':len(wf),'seam_gap_max_m_before_weld':gap,'welded_body_pairs':len(wt.overlap(body_tree)),'welded_self_pairs':len(wself),'welded_other_source_pairs':{n:len(wt.overlap(t))for n,p,t0,t in other_sources if wt.overlap(t)},'threshold_seam_gap_m':.002,'strict_all_sample_contacts_clear':all(x['actual_body_pairs']==0 and x['nonseam_self_pairs']==0 and not x['actual_other_source_pairs'] and x['low_area_triangles']==0 for x in samples),'eligible_for_neutral_review':gap<=.002 and not wt.overlap(body_tree) and not wself and not any(wt.overlap(t)for n,p,t0,t in other_sources)and not abort and all(x['actual_body_pairs']==0 and x['nonseam_self_pairs']==0 and not x['actual_other_source_pairs'] and x['low_area_triangles']==0 for x in samples),'dynamic_skin_accepted':False}
 # Always preserve actual diagnostic preview even if failed, but source
 # scene remains unapproved, no native/cloth map.
 pm=bpy.data.meshes.new('Rejected or neutral-only welded sew preview');pm.from_pydata(wp,[],wf);pm.update();preview=bpy.data.objects.new('Fate_SewnDrapeWeldedPreview_UNAPPROVED',pm);sc.collection.objects.link(preview);preview.hide_render=False;preview.hide_viewport=False
 for p in pm.polygons:p.use_smooth=True
 for o in (garment,):o.hide_render=True;o.hide_viewport=True
 bpy.data.libraries.write(str(out/'private-actual-welded-drape-preview.blend'),{sc},compress=True,fake_user=True)
# Actual final solver state and seam metric diagnosis. This is a
# source-only explicit derivative, not a model/image upload. Identify
# exact original C seam ownership and matched physical pattern edge
# length discrepancy; no parameter edit or gate change.
if last:
 edge_source=defaultdict(list)
 for a,b in edges:
  sa,sb=split_src[a],split_src[b];edge_source[tuple(sorted((sa,sb)))].append({'panel':split_panel[a],'split_edge':[a,b],'flat_length_m':(flat[a]-flat[b]).length,'initial_arranged_length_m':(arr[a]-arr[b]).length,'final_length_m':(last[a]-last[b]).length})
 seam_edge_rows=[]
 for src,rows in edge_source.items():
  if len(rows)>1:
   L=[r['flat_length_m']for r in rows];seam_edge_rows.append({'original_c_edge':list(src),'panel_edges':rows,'flat_length_mismatch_m':max(L)-min(L)})
 per=[]
 for a,b in sew:
  src=split_src[a];assert src==split_src[b]
  around=[x for x in seam_edge_rows if src in x['original_c_edge']]
  per.append({'source_vertex_id':src,'split_ids':[a,b],'panels':[split_panel[a],split_panel[b]],'source_arranged_xyz_m':list(base[src]),'pin_weights':[pins.get(a,0),pins.get(b,0)],'initial_gap_m':(arr[a]-arr[b]).length,'final_gap_m':(last[a]-last[b]).length,'neighboring_flat_seam_edges':around})
 per.sort(key=lambda x:-x['final_gap_m'])
 diag={'scope':'same exact actual solver replay, final seam gap and source metric ownership; no parameter changes','source_pattern_sha256':sha(out/'sewing-pattern-source.json'),'actual_final_frame':samples[-1]['frame'] if samples else None,'final_split_position_deltas_from_initial_xyz_m':[list(a-b)for a,b in zip(last,arr)],'final_seam_pairs_sorted':per,'declared_seam_edge_flat_length_rows':seam_edge_rows,'native_admitted':False}
 (out/'actual-final-seam-localization.json').write_text(json.dumps(diag,indent=2)+'\n')
receipt={'scope':'actual Blender native sewing/self/body collision diagnostic original C independent pattern and actual neutral body, not skinned/physical native acceptance','source_recipe_sha256':sha(out/'sewing-pattern-source.json'),'source_private_c_sha256':source_sha,'source_c_neutral_strict_body_self_zero':True,'actual_initial_panel_body_pairs':initial_body,'actual_initial_other_source_pairs':initial_other,'actual_sewing_edge_count':len(sew),'flat_metric_panel_count':len(panel_indices),'actual_samples':samples,'abort_reason':abort,'welded_preview':welded,'native_admitted':False,'dynamic_skin_accepted':False,'visual_accepted':False}
(out/'actual-sewing-drape-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
assert sha(bpy.data.filepath)==source_sha;print('DONE actual seam drape',len(samples),abort,welded)
