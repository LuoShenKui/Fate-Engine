"""Fate Artist Garment Studio — local DCC pattern and sewing drafts.
No automatic source changes, native cage transfer, Cook, signing or art approval.
MPL-2.0; independent artist flat panels and explicit boundary seam paths.
"""
import bpy,bmesh,json,hashlib,math,re
from pathlib import Path
from collections import defaultdict,Counter
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from bpy.props import StringProperty,EnumProperty,IntProperty,PointerProperty
bl_info={'name':'Fate Artist Garment Studio','blender':(4,3,0),'category':'3D View'}
FLAT='FATE_GARMENT_FLAT';ARR='FATE_GARMENT_ARRANGED';PIN='FATE_GARMENT_PIN'
TAG='fate_garment_panel_id';TOPO='fate_garment_panel_topology_sha256';SEAMS='fate_garment_explicit_boundary_paths';SEAM_UNDO='fate_garment_last_seam_edit';DRAFT='fate_garment_draft_manifest';PROOF='fate_garment_draft_proof';REVIEW='fate_garment_imported_review'
MAX_VERTICES=50000;MAX_FRAMES=120;CLOSURE=.002;SEAM_METRIC=.002
class GuardError(ValueError):pass
def need(ok,msg):
 if not ok:raise GuardError(msg)
def canonical(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(',',':'),allow_nan=False).encode()).hexdigest()
def finite(v):return all(math.isfinite(float(x))for x in v)
def topo(mesh):return canonical({'vertex_count':len(mesh.vertices),'polygons':[list(p.vertices)for p in mesh.polygons]})
def source_paths(o):
 raw=o.get(SEAMS,'{}')
 try:x=json.loads(raw)
 except Exception as e:raise GuardError('Invalid saved seam paths on '+o.name) from e
 need(isinstance(x,dict),'Invalid saved seam path map')
 return x
def label(x):return bool(re.fullmatch(r'[A-Za-z][A-Za-z0-9_.-]{0,47}',x))
def panel_ready(o):
 need(o and o.type=='MESH'and label(o.get(TAG,'')),'Select an explicit Fate garment panel')
 need(o.get(TOPO)==topo(o.data),'Panel topology changed after capture: '+o.name+'; create independent new panel and recapture seams')
 need(not o.modifiers and not o.parent,'Artist panels must have independent editable mesh and no modifiers/parent')
 need(all(abs(x-1)<1e-5 for x in o.scale),'Apply panel object scale in meters before building')
 need(o.data.shape_keys and set(k.name for k in o.data.shape_keys.key_blocks)=={'Basis',FLAT,ARR},'Panel needs exactly Basis, flat and arranged keys')
 return o
def raw_arrays(o):
 panel_ready(o);m=o.data;m.calc_loop_triangles();flat=[v.co.copy()for v in m.shape_keys.key_blocks[FLAT].data];arr=[o.matrix_world@v.co for v in m.shape_keys.key_blocks[ARR].data];tri=[tuple(t.vertices)for t in m.loop_triangles]
 need(0<len(flat)<=MAX_VERTICES and all(finite(v)for v in flat+arr),'Nonfinite/oversized panel')
 need(max(v.z for v in flat)-min(v.z for v in flat)<1e-5,'Flat rest not planar XY: '+o.name)
 for a,b,c in tri:
  need((flat[b]-flat[a]).cross(flat[c]-flat[a]).length>1e-10,'Degenerate flat panel triangle')
  need((arr[b]-arr[a]).cross(arr[c]-arr[a]).length>1e-10,'Degenerate arranged panel triangle')
 edges=Counter(tuple(sorted((a,b)))for p in m.polygons for a,b in zip(p.vertices,list(p.vertices[1:])+[p.vertices[0]]))
 need(all(n<=2 for n in edges.values()),'Nonmanifold artist panel')
 return flat,arr,tri,[t.polygon_index for t in m.loop_triangles],{e for e,n in edges.items()if n==1}
def capture_panel(o,pid):
 need(o and o.type=='MESH'and o.mode=='OBJECT'and label(pid),'Choose independent object-mode mesh and panel ID (letters/numbers/._-)')
 need(TAG not in o and not o.data.shape_keys and not o.modifiers and not o.parent,'New panel must have no existing shape keys, modifiers, parent or Fate ID')
 need(o.data.users==1,'Make panel mesh data single-user first')
 need(all(abs(x-1)<1e-5 for x in o.scale),'Apply scale before capturing meter pattern')
 pts=[v.co for v in o.data.vertices]
 need(3<=len(pts)<=MAX_VERTICES and all(finite(v)for v in pts)and max(v.z for v in pts)-min(v.z for v in pts)<1e-5,'Create a flat XY panel mesh in real meters')
 o.data.calc_loop_triangles();need(bool(o.data.loop_triangles),'Panel needs faces')
 need(all((pts[t.vertices[1]]-pts[t.vertices[0]]).cross(pts[t.vertices[2]]-pts[t.vertices[0]]).length>1e-10 for t in o.data.loop_triangles),'Panel contains degenerate faces')
 o.shape_key_add(name='Basis');o.shape_key_add(name=FLAT);a=o.shape_key_add(name=ARR);a.value=1.;o.active_shape_key_index=2
 o[TAG]=pid;o[TOPO]=topo(o.data);o[SEAMS]='{}'
def switch_key(o,name):
 panel_ready(o);need(o.mode=='OBJECT','Return to object mode to switch pattern edit state')
 for k in o.data.shape_keys.key_blocks:
  if k.name!='Basis':k.value=1. if k.name==name else 0.
 o.active_shape_key_index=o.data.shape_keys.key_blocks.find(name)
def capture_path(o,seam,side):
 panel_ready(o);need(o.mode=='EDIT'and label(seam)and side in ('A','B'),'Edit one panel, valid seam name and side A/B')
 bm=bmesh.from_edit_mesh(o.data);bm.verts.ensure_lookup_table();bm.edges.ensure_lookup_table()
 chosen=[e for e in bm.edges if e.select];need(chosen and all(len(e.link_faces)==1 for e in chosen),'Select only a connected boundary edge path')
 g=defaultdict(set)
 for e in chosen:
  a,b=(v.index for v in e.verts);g[a].add(b);g[b].add(a)
 ends=[i for i,n in g.items()if len(n)==1];need(len(ends)==2 and all(1<=len(n)<=2 for n in g.values()),'Seam path must be one open chain, not a loop or branch')
 active=bm.select_history.active;need(isinstance(active,bmesh.types.BMVert)and active.index in ends,'Select one seam endpoint vertex last (active start), in vertex selection mode')
 first=active.index;path=[first];prev=None
 while True:
  nxt=g[path[-1]]-({prev}if prev is not None else set())
  if not nxt:break
  need(len(nxt)==1,'Branched seam path');prev=path[-1];path.append(next(iter(nxt)))
 need(len(path)==len(g),'Disconnected boundary path')
 existing=source_paths(o);key=seam+':'+side
 need(key not in existing,'Seam side already recorded; clear selected side explicitly first')
 prior=o[SEAMS];existing[key]={'id':seam,'side':side,'ordered_vertices':path,'source_topology_sha256':o[TOPO]}
 new=json.dumps(existing,sort_keys=True);o[SEAMS]=new;o[SEAM_UNDO]=json.dumps({'topology':o[TOPO],'prior':prior,'expected':new})
 return path
def clear_path(o,seam,side):
 panel_ready(o);need(o.mode=='OBJECT','Return to object mode before clearing seam')
 x=source_paths(o);key=seam+':'+side;need(key in x,'No recorded seam side');prior=o[SEAMS];del x[key];new=json.dumps(x,sort_keys=True);o[SEAMS]=new;o[SEAM_UNDO]=json.dumps({'topology':o[TOPO],'prior':prior,'expected':new})
def undo_path(o):
 panel_ready(o);need(o.mode=='OBJECT','Return to object mode for seam undo');need(SEAM_UNDO in o,'No recorded Fate seam edit');u=json.loads(o[SEAM_UNDO]);need(u.get('topology')==o[TOPO]and u.get('expected')==o[SEAMS],'Seam path changed since edit; refusing stale undo');prior=json.loads(u['prior']);need(isinstance(prior,dict),'Malformed prior path');o[SEAMS]=u['prior'];del o[SEAM_UNDO]
def pin_rows(o):
 g=o.vertex_groups.get(PIN)
 if not g:return {}
 return {v.index:float(x.weight)for v in o.data.vertices for x in v.groups if x.group==g.index and x.weight>0}
def collider_data(o,dg):
 need(o and o.type=='MESH'and o.mode=='OBJECT'and TAG not in o,'Choose original body collision mesh (not a pattern panel)')
 ev=o.evaluated_get(dg);m=ev.to_mesh()
 try:
  m.calc_loop_triangles();p=[o.matrix_world@v.co for v in m.vertices];t=[tuple(x.vertices)for x in m.loop_triangles];need(bool(t)and len(t)<=150000 and all(finite(v)for v in p),'Collider has no valid bounded geometry (max150k triangles)');return p,t
 finally:ev.to_mesh_clear()
def raw_self(p,t,union):
 tree=BVHTree.FromPolygons(p,t,all_triangles=True,epsilon=0);pairs={(a,b)for a,b in tree.overlap(tree)if a<b and not set(t[a])&set(t[b])}
 declared={q for q in pairs if set(union[i]for i in t[q[0]])&set(union[i]for i in t[q[1]])}
 return tree,len(pairs),len(declared),len(pairs-declared)
def collect(panels,collider,dg,frames=60):
 need(len(panels)>=2 and 2<=frames<=MAX_FRAMES,'Select at least two independent panels and 2–120 frames')
 pp={};arr=[];flat=[];faces=[];face_source=[];vertex_source=[];pins={};cursor=0.;raw_seams=defaultdict(dict)
 for o in sorted(panels,key=lambda x:x.get(TAG,'')):
  panel_ready(o);pid=o[TAG];need(pid not in pp,'Duplicate panel ID '+pid);f,a,t,pol,boundary=raw_arrays(o);off=len(arr);need(off+len(a)<=MAX_VERTICES,'Draft exceeds 50k panel vertices')
  xmin=min(v.x for v in f);ymin=min(v.y for v in f);xmax=max(v.x for v in f)
  flat.extend(Vector((p.x-xmin+cursor,p.y-ymin,0))for p in f);cursor+=xmax-xmin+.05;arr.extend(a);faces.extend(tuple(off+i for i in q)for q in t);face_source.extend({'panel':pid,'polygon':i}for i in pol);vertex_source.extend({'panel':pid,'vertex':i}for i in range(len(a)))
  w=pin_rows(o);pins.update({off+i:q for i,q in w.items()});pp[pid]={'offset':off,'vertex_count':len(a),'source_topology_sha256':o[TOPO],'flat_key_sha256':canonical([list(v)for v in f]),'arranged_world_sha256':canonical([list(v)for v in a]),'panel_pins':{str(i):q for i,q in w.items()}}
  for key,row in source_paths(o).items():
   name=row.get('id');side=row.get('side');path=row.get('ordered_vertices')
   need(label(name or '')and side in ('A','B')and key==name+':'+side and row.get('source_topology_sha256')==o[TOPO],'Invalid/stale seam path '+key)
   need(isinstance(path,list)and len(path)>=2 and len(path)==len(set(path))and all(type(i)==int and 0<=i<len(a)for i in path),'Invalid ordered seam vertices')
   need(all(tuple(sorted((i,j)))in boundary for i,j in zip(path,path[1:])),'Seam path is no longer boundary topology')
   need(side not in raw_seams[name],'Duplicate seam side '+name+':'+side)
   raw_seams[name][side]={'panel':pid,'source_indices':path,'draft_indices':[off+i for i in path]}
 need(raw_seams,'Record explicit A/B boundary paths before assembly')
 seamrows=[];pairs=[];used_boundary=set();parent=list(range(len(arr)))
 def root(i):
  while parent[i]!=i:parent[i]=parent[parent[i]];i=parent[i]
  return i
 for name,sides in sorted(raw_seams.items()):
  need(set(sides)=={'A','B'},'Seam '+name+' must have both A and B sides')
  A=sides['A'];B=sides['B'];aa=A['draft_indices'];bb=B['draft_indices'];need(not set(aa)&set(bb),'Seam sides must be distinct boundary paths (same-panel sleeve seams allowed)')
  need(len(aa)==len(bb),'Mismatched seam vertex count: '+name)
  # One ordered matched edge path; artist controls start direction.
  gaps=[];metric=[]
  for ix,(a,b) in enumerate(zip(aa,bb)):
   need(a!=b,'Self sewing pair')
   gap=(arr[a]-arr[b]).length;gaps.append(gap)
   need(gap<=.15,'Arranged seam separation >15cm; check direction: '+name)
   pa=pins.get(a,0.);pb=pins.get(b,0.)
   need((max(pa,pb)==0.)or(abs(pa-pb)<1e-6 and gap<=CLOSURE),'Conflicting structural seam pin targets/weights: '+name+'; match anchors explicitly')
   e=tuple(sorted((a,b)));need(e not in pairs,'Duplicate sewing pair');pairs.append(e);parent[root(a)]=root(b)
   if ix:
    ea=tuple(sorted((aa[ix-1],a)));eb=tuple(sorted((bb[ix-1],b)));need(ea not in used_boundary and eb not in used_boundary,'Boundary edge sewn twice');used_boundary.update([ea,eb])
    metric.append(abs((flat[a]-flat[aa[ix-1]]).length-(flat[b]-flat[bb[ix-1]]).length))
  need(max(metric)<=SEAM_METRIC,'Flat seam edge-length mismatch >2mm: '+name+'; adjust pattern seam metrics (ease not supported)')
  seamrows.append({'id':name,'A':A,'B':B,'max_flat_edge_length_mismatch_m':max(metric),'max_initial_arranged_gap_m':max(gaps),'explicit_pair_order':True})
 union=[root(i)for i in range(len(arr))]
 c,ct=collider_data(collider,dg);tree,raw,declared,other=raw_self(arr,faces,union);ctree=BVHTree.FromPolygons(c,ct,all_triangles=True,epsilon=0);body=len(tree.overlap(ctree))
 need(body==0,'Initial arranged panels intersect selected body collider: '+str(body))
 need(other==0,'Initial nonseam panel intersections: '+str(other))
 doc={'version':1,'kind':'fate_artist_garment_sewing_draft','panels':pp,'vertex_source':vertex_source,'face_source':face_source,'flat_metric_rest_xyz_m':[list(v)for v in flat],'arranged_world_xyz_m':[list(v)for v in arr],'faces':[list(x)for x in faces],'explicit_seams':seamrows,'sewing_edges':[list(x)for x in pairs],'declared_seam_union':union,'pins':{str(i):w for i,w in pins.items()},'source_collider_name':collider.name,'collider_geometry_sha256':canonical({'p':[list(v)for v in c],'t':[list(x)for x in ct]}),'initial_body_pairs':body,'initial_raw_self_pairs':raw,'initial_declared_seam_pairs':declared,'initial_nonseam_self_pairs':other,'frames':frames,'finite_sewing_force':30.,'body_distance_m':.0025,'self_distance_m':.002,'seam_closure_gate_m':CLOSURE,'native_cage_signed':False,'runtime_accepted':False,'visual_accepted':False}
 return doc,c,ct
def stage(doc,c,ct):
 # No source objects/scene settings overwritten. A distinct draft scene
 # owns actual copied collider, independent arranged mesh and flat rest.
 sc=bpy.data.scenes.new('Fate_Garment_Sewing_DRAFT');sc.render.fps=24;sc.frame_start=1;sc.frame_end=doc['frames']
 arr=[Vector(v)for v in doc['arranged_world_xyz_m']];flat=[Vector(v)for v in doc['flat_metric_rest_xyz_m']];faces=[tuple(x)for x in doc['faces']];edges=[tuple(x)for x in doc['sewing_edges']]
 m=bpy.data.meshes.new('Fate Artist Garment Draft');m.from_pydata(arr,edges,faces);m.update();o=bpy.data.objects.new('Fate_ArtistGarment_DRAFT',m);sc.collection.objects.link(o)
 uv=m.uv_layers.new(name='ArtistPatternUV0');maxx=max(v.x for v in flat);maxy=max(v.y for v in flat);need(maxx>0 and maxy>0,'Invalid packed flat UV')
 for p in m.polygons:
  p.use_smooth=True
  for li in p.loop_indices:
   i=m.loops[li].vertex_index;uv.data[li].uv=(flat[i].x/maxx,flat[i].y/maxy)
 o.shape_key_add(name='Basis');k=o.shape_key_add(name=FLAT)
 for i,v in enumerate(flat):k.data[i].co=v
 pin=o.vertex_groups.new(name=PIN)
 for i,w in doc['pins'].items():pin.add([int(i)],w,'REPLACE')
 cm=bpy.data.meshes.new('Fate selected source collision snapshot');cm.from_pydata(c,[],ct);cm.update();co=bpy.data.objects.new('Fate_Garment_BodyCollider_DRAFT',cm);sc.collection.objects.link(co);co.modifiers.new('Exact body snapshot collision','COLLISION');co.collision.thickness_outer=.0015
 cloth=o.modifiers.new('Actual Blender sewing draft','CLOTH');st=cloth.settings;cs=cloth.collision_settings
 st.quality=7;st.mass=.055;st.tension_stiffness=24;st.compression_stiffness=18;st.shear_stiffness=12;st.bending_stiffness=.45;st.tension_damping=5;st.compression_damping=5;st.shear_damping=5;st.bending_damping=.5;st.vertex_group_mass=PIN;st.pin_stiffness=10
 st.use_sewing_springs=True;st.sewing_force_max=30.;st.rest_shape_key=k;cs.use_collision=True;cs.distance_min=.0025;cs.collision_quality=5;cs.use_self_collision=True;cs.self_distance_min=.002;cloth.point_cache.frame_start=1;cloth.point_cache.frame_end=doc['frames']
 doc['draft_assembly_name']=o.name;doc['draft_collider_name']=co.name;doc['draft_assembly_topology_sha256']=topo(m)
 sc[DRAFT]=json.dumps(doc,sort_keys=True);sc['fate_garment_draft_status']='Built, not simulated or accepted'
 return sc
def inspect_draft(sc):
 need(DRAFT in sc,'Build a separate sewing draft first')
 d=json.loads(sc[DRAFT]);need(d.get('kind')=='fate_artist_garment_sewing_draft','Invalid draft manifest')
 o=sc.objects.get(d['draft_assembly_name']);c=sc.objects.get(d['draft_collider_name']);need(o and c and topo(o.data)==d['draft_assembly_topology_sha256'],'Draft assembly topology changed; rebuild from artist panels')
 need(canonical([list(v.co)for v in o.data.vertices])==canonical(d['arranged_world_xyz_m']),'Draft arrangement changed; rebuild source')
 need(canonical([list(v.co)for v in o.data.shape_keys.key_blocks[FLAT].data])==canonical(d['flat_metric_rest_xyz_m']),'Draft flat rest changed; rebuild source')
 need(abs(o.data.shape_keys.key_blocks[FLAT].value)<1e-7,'Draft flat rest key must not be active as arranged geometry')
 face_edges={tuple(sorted((a,b)))for p in o.data.polygons for a,b in zip(p.vertices,list(p.vertices[1:])+[p.vertices[0]])}
 loose={tuple(sorted(e.vertices))for e in o.data.edges if tuple(sorted(e.vertices))not in face_edges}
 need(loose=={tuple(sorted(x))for x in d['sewing_edges']},'Draft loose sewing edge mapping changed')
 pin=pin_rows(o);expected={int(i):w for i,w in d['pins'].items()}
 need(set(pin)==set(expected)and all(abs(pin[i]-expected[i])<1e-6 for i in pin),'Draft artist pin groups changed')
 need(sc.frame_start==1 and sc.frame_end==d['frames']and sc.render.fps==24,'Draft physical clock changed')

 m=o.modifiers.get('Actual Blender sewing draft');need(m and m.type=='CLOTH'and m.settings.use_sewing_springs and abs(m.settings.sewing_force_max-30)<1e-5 and m.collision_settings.use_self_collision and m.collision_settings.use_collision,'Draft physical contract modified')
 need(abs(m.collision_settings.distance_min-.0025)<1e-6 and abs(m.collision_settings.self_distance_min-.002)<1e-6,'Draft collision tolerances modified')
 need(len([x for x in o.modifiers])==1,'Draft modifier contract modified')
 need(m.settings.rest_shape_key==o.data.shape_keys.key_blocks[FLAT]and m.settings.vertex_group_mass==PIN,'Draft flat rest or pin connection changed')
 need(m.settings.quality==7 and m.collision_settings.collision_quality==5 and abs(m.settings.mass-.055)<1e-6 and abs(m.settings.pin_stiffness-10)<1e-6,'Draft cloth settings modified')
 for name,value in {'tension_stiffness':24,'compression_stiffness':18,'shear_stiffness':12,'bending_stiffness':.45,'tension_damping':5,'compression_damping':5,'shear_damping':5,'bending_damping':.5}.items():need(abs(getattr(m.settings,name)-value)<1e-5,'Draft cloth setting modified: '+name)

 return d,o,c,m
def simulate(sc,context):
 d,o,c,m=inspect_draft(sc);need(PROOF not in sc,'This draft already has a measured receipt; build a new draft to rerun without stale cache');need(context.scene==sc,'Activate separate draft scene')
 cp=[c.matrix_world@v.co for v in c.data.vertices];ct=[tuple(x.vertices)for x in c.data.polygons];need(canonical({'p':[list(v)for v in cp],'t':[list(x)for x in ct]})==d['collider_geometry_sha256'],'Draft collider changed')
 tree=BVHTree.FromPolygons(cp,ct,all_triangles=True,epsilon=0);faces=[tuple(q)for q in d['faces']];flat=[Vector(v)for v in d['flat_metric_rest_xyz_m']];arr=[Vector(v)for v in d['arranged_world_xyz_m']];pairs=d['sewing_edges'];union=d['declared_seam_union'];basearea=[(arr[b]-arr[a]).cross(arr[c]-arr[a]).length*.5 for a,b,c in faces];edges={tuple(sorted((a,b)))for q in faces for a,b in zip(q,q[1:]+q[:1])};frames=d['frames'];rows=[];last=None;abort=None
 for f in range(1,frames+1):
  sc.frame_set(f);context.view_layer.update();ev=o.evaluated_get(context.evaluated_depsgraph_get());em=ev.to_mesh()
  try:
   em.calc_loop_triangles();p=[v.co.copy()for v in em.vertices];need([tuple(q.vertices)for q in em.loop_triangles]==faces and len(p)==len(arr),'Actual simulation topology drift')
  finally:ev.to_mesh_clear()
  if not all(finite(v)for v in p):abort='Actual solver nonfinite positions at frame '+str(f);break
  # Every frame checked, not only final. Preserve all actual results.
  T,raw,dec,other=raw_self(p,faces,union);r=[(p[b]-p[a]).cross(p[c]-p[a]).length*.5/max(1e-12,basearea[i])for i,(a,b,c)in enumerate(faces)];gap=[(p[a]-p[b]).length for a,b in pairs];stretch=[(p[a]-p[b]).length/max(1e-12,(flat[a]-flat[b]).length)for a,b in edges];rows.append({'frame':f,'body_pairs':len(T.overlap(tree)),'raw_self_pairs':raw,'declared_seam_pairs':dec,'nonseam_self_pairs':other,'max_seam_gap_m':max(gap),'mean_seam_gap_m':sum(gap)/len(gap),'min_area_ratio':min(r),'low_area_triangles':sum(x<.1 for x in r),'max_flat_edge_stretch_ratio':max(stretch)});last=p
  if max(stretch)>10 or min(r)<1e-5:abort='Actual solver severe distortion at frame '+str(f);break
 final=rows[-1]if rows else None;strict=not abort and len(rows)==frames and all(x['body_pairs']==0 and x['nonseam_self_pairs']==0 and x['low_area_triangles']==0 for x in rows)and final['max_seam_gap_m']<=CLOSURE
 receipt={'kind':'actual_local_sewing_draft_simulation','source_draft_sha256':canonical(d),'frames':len(rows),'requested_frames':frames,'abort_reason':abort,'rows':rows,'final_split_position_deltas_from_arranged_xyz_m':[list(a-b)for a,b in zip(last or [],arr)],'source_contact_and_seam_gate_pass':strict,'native_cage_signed':False,'runtime_accepted':False,'visual_accepted':False}
 sc[PROOF]=json.dumps(receipt,sort_keys=True);sc['fate_garment_draft_status']=('Measured source/closure pass; artist review and native transfer still required'if strict else 'Rejected measured source/closure gate; no native export')
 return receipt
def export_manifest(scene,path):
 d,o,c,m=inspect_draft(scene);p=Path(bpy.path.abspath(path));need(str(path).strip() and p.is_absolute()and not p.exists(),'Choose NEW output folder (no overwrite)')
 p.mkdir(parents=True,exist_ok=False)
 doc={'draft':d,'proof':json.loads(scene[PROOF])if PROOF in scene else None,'native_cage_signed':False,'runtime_accepted':False,'visual_accepted':False}
 (p/'fate-garment-draft.json').write_text(json.dumps(doc,indent=2,allow_nan=False)+'\n')
 return p/'fate-garment-draft.json'
def import_review(scene,pattern_path,receipt_path):
 # Read-only local review of explicitly selected DCC sewing diagnostic.
 # It never creates/changes source geometry, loads images or approves
 # a rejected garment, and verifies receipt is tied to exact pattern.
 pp=Path(bpy.path.abspath(pattern_path));rp=Path(bpy.path.abspath(receipt_path))
 need(pp.is_file()and rp.is_file()and pp.stat().st_size<=16*1024*1024 and rp.stat().st_size<=16*1024*1024,'Select bounded local pattern and actual receipt JSON files')
 raw=pp.read_bytes();pat=json.loads(raw);rec=json.loads(rp.read_bytes());h=hashlib.sha256(raw).hexdigest()
 need(pat.get('kind')=='actual Blender panel sewing rest source, no native admission'and rec.get('source_recipe_sha256')==h,'Pattern/actual receipt provenance mismatch')
 need(pat.get('native_admitted')is False and rec.get('native_admitted')is False and rec.get('dynamic_skin_accepted')is False and rec.get('visual_accepted')is False,'Review-only unsigned DCC receipt required')
 sampled=rec.get('actual_samples');w=rec.get('welded_preview')
 need(isinstance(sampled,list)and sampled and isinstance(w,dict)and isinstance(w.get('eligible_for_neutral_review'),bool),'Missing actual sampled review/weld diagnostic')
 last=sampled[-1];gap=last.get('seam_gap_max_m');threshold=w.get('threshold_seam_gap_m')
 need(type(gap)in (int,float)and math.isfinite(gap)and gap>=0 and threshold==CLOSURE,'Invalid measured closure gate')
 eligible=w['eligible_for_neutral_review'];need(not eligible or gap<=CLOSURE,'Review claims closure unlike measured seam gap')
 doc={'kind':'read_only_imported_actual_sewing_review','pattern_sha256':h,'receipt_sha256':hashlib.sha256(rp.read_bytes()).hexdigest(),'panel_count':len(pat.get('panel_names',[])),'sewing_pairs':len(pat.get('sewing_pairs_source_identity_only',[])),'measured_samples':len(sampled),'last_measured_frame':last.get('frame'),'final_gap_m':gap,'closure_gate_m':threshold,'final_body_pairs':last.get('actual_body_pairs'),'final_nonseam_self_pairs':last.get('nonseam_self_pairs'),'eligible_neutral_review':eligible,'native_cage_signed':False,'runtime_accepted':False,'visual_accepted':False}
 scene[REVIEW]=json.dumps(doc,sort_keys=True);return doc
class FateGarmentSettings(bpy.types.PropertyGroup):
 panel_id:StringProperty(name='Panel ID',default='Front')
 seam_id:StringProperty(name='Seam ID',default='SideSeam')
 seam_side:EnumProperty(name='Side',items=[('A','A','First ordered boundary'),('B','B','Second ordered boundary')],default='A')
 collider:PointerProperty(name='Body collider',type=bpy.types.Object)
 frames:IntProperty(name='Simulation frames',default=60,min=2,max=MAX_FRAMES)
 output_dir:StringProperty(name='New output folder',subtype='DIR_PATH')
 review_pattern_path:StringProperty(name='Pattern source JSON',subtype='FILE_PATH')
 review_receipt_path:StringProperty(name='Actual review JSON',subtype='FILE_PATH')
 status:StringProperty(name='Status',default='No pattern draft')
class Base:
 def fail(self,e):self.report({'ERROR'},str(e));return {'CANCELLED'}
class FATE_GARMENT_OT_capture(bpy.types.Operator,Base):
 bl_idname='fate_garment.capture_panel';bl_label='Capture Flat Panel';bl_options={'REGISTER','UNDO'}
 def execute(self,c):
  try:
   o=c.object;pid=c.scene.fate_garment.panel_id;need(not any(x!=o and x.get(TAG)==pid for x in c.scene.objects),'Panel ID already in scene');capture_panel(o,pid);c.scene.fate_garment.status='Captured independent flat and arranged pattern keys';return {'FINISHED'}
  except (GuardError,ValueError,RuntimeError)as e:return self.fail(e)
class FATE_GARMENT_OT_state(bpy.types.Operator,Base):
 bl_idname='fate_garment.edit_state';bl_label='Select Pattern Edit State';bl_options={'REGISTER','UNDO'}
 state:EnumProperty(items=[('FLAT','Flat pattern',''),('ARR','Arranged garment','')])
 def execute(self,c):
  try:switch_key(c.object,FLAT if self.state=='FLAT'else ARR);c.scene.fate_garment.status='Edit active shape key; source pattern retained';return {'FINISHED'}
  except (GuardError,ValueError,RuntimeError)as e:return self.fail(e)
class FATE_GARMENT_OT_path(bpy.types.Operator,Base):
 bl_idname='fate_garment.capture_seam_path';bl_label='Record Selected Boundary Path';bl_options={'REGISTER','UNDO'}
 def execute(self,c):
  try:
   st=c.scene.fate_garment;path=capture_path(c.object,st.seam_id,st.seam_side);st.status=f'Recorded {len(path)} ordered boundary vertices (active endpoint first)';return {'FINISHED'}
  except (GuardError,ValueError,RuntimeError)as e:return self.fail(e)
class FATE_GARMENT_OT_clear(bpy.types.Operator,Base):
 bl_idname='fate_garment.clear_seam_path';bl_label='Clear Named Seam Side';bl_options={'REGISTER','UNDO'}
 def execute(self,c):
  try:st=c.scene.fate_garment;clear_path(c.object,st.seam_id,st.seam_side);st.status='Cleared explicit seam side';return {'FINISHED'}
  except (GuardError,ValueError,RuntimeError)as e:return self.fail(e)
class FATE_GARMENT_OT_undo(bpy.types.Operator,Base):
 bl_idname='fate_garment.undo_seam_edit';bl_label='Undo Last Fate Seam Edit';bl_options={'REGISTER','UNDO'}
 def execute(self,c):
  try:undo_path(c.object);c.scene.fate_garment.status='Restored exact prior explicit seam paths';return {'FINISHED'}
  except (GuardError,ValueError,RuntimeError)as e:return self.fail(e)
class FATE_GARMENT_OT_validate(bpy.types.Operator,Base):
 bl_idname='fate_garment.validate_pattern';bl_label='Validate Selected Pattern'
 def execute(self,c):
  try:
   need(c.mode=='OBJECT','Object mode required for assembled preview');st=c.scene.fate_garment;d,_,_=collect([x for x in c.selected_objects if TAG in x],st.collider,c.evaluated_depsgraph_get(),st.frames);st.status=f'Validated {len(d["panels"])} panels, {len(d["explicit_seams"])} seams; no initial body/nonseam contact';return {'FINISHED'}
  except (GuardError,ValueError,RuntimeError)as e:return self.fail(e)
class FATE_GARMENT_OT_stage(bpy.types.Operator,Base):
 bl_idname='fate_garment.stage_draft';bl_label='Build Separate Sewing Draft'
 def execute(self,c):
  try:
   need(c.mode=='OBJECT'and c.window,'Object mode active window required');st=c.scene.fate_garment;d,p,t=collect([x for x in c.selected_objects if TAG in x],st.collider,c.evaluated_depsgraph_get(),st.frames);before=set(bpy.data.scenes)
   try:sc=stage(d,p,t)
   except Exception:
    for created in set(bpy.data.scenes)-before:
     owned=list(created.objects);bpy.data.scenes.remove(created,do_unlink=True)
     for obj in owned:
      if obj.users==0:bpy.data.objects.remove(obj,do_unlink=True)
    raise
   c.window.scene=sc;sc.fate_garment.status='Independent draft built; click Simulate explicitly';return {'FINISHED'}
  except (GuardError,ValueError,RuntimeError)as e:return self.fail(e)
class FATE_GARMENT_OT_sim(bpy.types.Operator,Base):
 bl_idname='fate_garment.simulate_draft';bl_label='Run Bounded Sewing Simulation'
 def execute(self,c):
  try:r=simulate(c.scene,c);c.scene.fate_garment.status=c.scene['fate_garment_draft_status'];self.report({'INFO'},f'{r["frames"]} actual frames, final max seam {r["rows"][-1]["max_seam_gap_m"]*1000:.2f}mm'if r['rows']else 'Actual simulation aborted before finite measurement');return {'FINISHED'}
  except (GuardError,ValueError,RuntimeError)as e:return self.fail(e)
class FATE_GARMENT_OT_export(bpy.types.Operator,Base):
 bl_idname='fate_garment.export_draft';bl_label='Export Source Draft Manifest'
 def execute(self,c):
  try:st=c.scene.fate_garment;p=export_manifest(c.scene,st.output_dir);st.status='Draft-only manifest saved: '+p.name;return {'FINISHED'}
  except (GuardError,OSError,ValueError,RuntimeError)as e:return self.fail(e)
class FATE_GARMENT_OT_import_review(bpy.types.Operator,Base):
 bl_idname='fate_garment.import_review';bl_label='Inspect Local Actual Sewing Review'
 def execute(self,c):
  try:
   st=c.scene.fate_garment;r=import_review(c.scene,st.review_pattern_path,st.review_receipt_path);st.status='Read-only measured review: '+('neutral review eligible'if r['eligible_neutral_review']else 'rejected');return {'FINISHED'}
  except (GuardError,OSError,ValueError,RuntimeError)as e:return self.fail(e)
class FATE_GARMENT_PT_pattern(bpy.types.Panel):
 bl_label='Fate Garment Pattern';bl_idname='FATE_GARMENT_PT_pattern';bl_space_type='VIEW_3D';bl_region_type='UI';bl_category='Fate Garment'
 def draw(self,c):
  l=self.layout;st=c.scene.fate_garment;l.label(text='Artist source only — never signed',icon='INFO')
  if DRAFT in c.scene:
   d=json.loads(c.scene[DRAFT]);l.label(text=f'{len(d["panels"])} panels | {len(d["sewing_edges"])} stitches');l.label(text=f'{d["frames"]} frames | 30N | 2mm closure')
   l.operator('fate_garment.simulate_draft')
   if PROOF in c.scene:
    r=json.loads(c.scene[PROOF]);f=r['rows'][-1]if r['rows']else None;box=l.box();box.label(text=('Source closure pass'if r['source_contact_and_seam_gate_pass']else 'Measured rejection'),icon='CHECKMARK'if r['source_contact_and_seam_gate_pass']else 'ERROR')
    if f:
     box.label(text=f'Final seam: {f["max_seam_gap_m"]*1000:.2f} mm');box.label(text=f'Body/nonseam: {f["body_pairs"]}/{f["nonseam_self_pairs"]}')
   l.prop(st,'output_dir');l.operator('fate_garment.export_draft')
  else:
   l.prop(st,'panel_id');l.operator('fate_garment.capture_panel');r=l.row();r.operator('fate_garment.edit_state',text='Flat').state='FLAT';r.operator('fate_garment.edit_state',text='Arrange').state='ARR'
   l.label(text='Select boundary endpoint last');l.prop(st,'seam_id');l.prop(st,'seam_side');l.operator('fate_garment.capture_seam_path');l.operator('fate_garment.clear_seam_path');l.operator('fate_garment.undo_seam_edit')
   if c.object and TAG in c.object:
    l.label(text='Active: '+c.object[TAG])
    try:
     for k,row in list(source_paths(c.object).items())[:8]:l.label(text=f'{k}: {len(row["ordered_vertices"])} verts')
    except (GuardError,KeyError,TypeError):l.label(text='Invalid seam paths; recapture',icon='ERROR')
   l.label(text='Assign artist pins: '+PIN);l.prop(st,'collider');l.prop(st,'frames');l.operator('fate_garment.validate_pattern');l.operator('fate_garment.stage_draft')
  l.separator();box=l.box();box.label(text='Review previously measured source');box.prop(st,'review_pattern_path');box.prop(st,'review_receipt_path');box.operator('fate_garment.import_review')
  if REVIEW in c.scene:
   rr=json.loads(c.scene[REVIEW]);box.label(text='Neutral review eligible'if rr['eligible_neutral_review']else 'Measured rejection',icon='CHECKMARK'if rr['eligible_neutral_review']else 'ERROR');box.label(text=f'{rr["panel_count"]} panels | {rr["sewing_pairs"]} stitches');box.label(text=f'Actual gap {rr["final_gap_m"]*1000:.2f} mm')
  l.separator();l.label(text=st.status[:70])
classes=(FateGarmentSettings,FATE_GARMENT_OT_capture,FATE_GARMENT_OT_state,FATE_GARMENT_OT_path,FATE_GARMENT_OT_clear,FATE_GARMENT_OT_undo,FATE_GARMENT_OT_validate,FATE_GARMENT_OT_stage,FATE_GARMENT_OT_sim,FATE_GARMENT_OT_export,FATE_GARMENT_OT_import_review,FATE_GARMENT_PT_pattern)
def register():
 for x in classes:bpy.utils.register_class(x)
 bpy.types.Scene.fate_garment=PointerProperty(type=FateGarmentSettings)
def unregister():
 if hasattr(bpy.types.Scene,'fate_garment'):del bpy.types.Scene.fate_garment
 for x in reversed(classes):bpy.utils.unregister_class(x)
if __name__=='__main__':register()
