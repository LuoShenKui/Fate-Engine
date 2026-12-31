"""Opt-in neutral artist eye-ink surface attachment draft.
No source mesh write, nearest/ray projection, curve generation, pose/rig,
contact exceptions, native admission or automatic extension registration.
"""
bl_info={"name":"Fate Artist Eye Ink Attachment (Draft)","author":"Fate Engine","version":(0,1,0),"blender":(4,3,0),"location":"View3D > Fate Retopo","category":"Object"}
import bpy,math,json,hashlib,os
from pathlib import Path
from collections import defaultdict,Counter
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from bpy.props import PointerProperty,StringProperty,IntProperty,EnumProperty
from bpy.types import PropertyGroup,Operator,Panel
try:
 from . import fate_face_retopology_workbench as retopo
 from . import fate_artist_eyelid_review as eyelid
 from . import fate_artist_eye_patch as ep
except ImportError:
 import fate_face_retopology_workbench as retopo
 import fate_artist_eyelid_review as eyelid
 import fate_artist_eye_patch as ep
need=retopo.need;edge=retopo.edge;canonical=retopo.canonical
KIND="fate.artist.eye-ink-attachment-neutral.v1"
BAND="fate.artist.eye-ink-exterior-band.v1"
MAX_BYTES=512*1024;MAX_VERTS=512;MAX_FACES=4096
# Narrow neutral source fixture constraints, not runtime thresholds.
CURSOR_PLANE=.000025;RECON=.000025;LIFT_MIN=.00001;LIFT_MAX=.0008;MARGIN_MAX=.001;BARY_MIN=1e-5
def finite(v):
 try:return type(v)in(int,float)and math.isfinite(v)
 except (ValueError,OverflowError,TypeError):return False
def vec(x):
 need(isinstance(x,(list,tuple,Vector))and len(x)==3 and all(finite(v)and abs(v)<=10000 for v in x),"Finite bounded source coordinates required")
 return Vector(x)
def frows(seq):return [[float(x)for x in q]for q in seq]
def encode(doc):
 try:b=(json.dumps(doc,sort_keys=True,indent=2,allow_nan=False)+"\n").encode("utf-8")
 except (TypeError,ValueError,OverflowError,RecursionError)as e:raise ValueError("Malformed attachment witness")from e
 need(0<len(b)<=MAX_BYTES,"Attachment witness exceeds bounded serialized size")
 return b
def parse(raw):
 need(isinstance(raw,(bytes,bytearray))and 0<len(raw)<=MAX_BYTES,"Attachment witness byte limit")
 def pairs(rows):
  d={}
  for k,v in rows:
   need(k not in d,"Duplicate witness JSON key");d[k]=v
  return d
 def num(x):
  need(len(x)<=308,"Oversized witness numeric token");v=int(x)if "."not in x and "e"not in x.lower()else float(x);need(finite(v),"Nonfinite witness numeric token");return v
 def bad(x):raise ValueError("Nonfinite witness token")
 try:return json.loads(raw.decode("utf-8"),object_pairs_hook=pairs,parse_int=num,parse_float=num,parse_constant=bad)
 except (UnicodeError,OverflowError,RecursionError)as e:raise ValueError("Malformed attachment witness JSON")from e
def path_read(path,expected):
 p=Path(path);need(p.is_file()and p.suffix==".json","Explicit witness JSON required")
 with p.open("rb")as f:raw=f.read(MAX_BYTES+1)
 need(hashlib.sha256(raw).hexdigest()==expected,"Exact saved witness SHA differs");return parse(raw)
def write_new(path,record):
 p=Path(path);need(p.parent.is_dir()and p.suffix==".json","New JSON path required")
 raw=encode(record);created=None
 try:
  with p.open("xb")as f:
   created=os.fstat(f.fileno());need(f.write(raw)==len(raw),"Incomplete write");f.flush();os.fsync(f.fileno())
 except(OSError,ValueError):
  if created is not None:
   try:
    st=p.stat(follow_symlinks=False)
    if (st.st_dev,st.st_ino)==(created.st_dev,created.st_ino):p.unlink()
   except OSError:pass
  raise
 return hashlib.sha256(raw).hexdigest()
def ensure_local(o):
 need(o and o.type=="MESH"and o.mode=="OBJECT"and not o.library and not o.data.library and o.data.users==1,"Choose distinct local editable Object Mode mesh (no linked data)")
 need(not o.modifiers and not o.constraints and not o.animation_data and not o.data.animation_data and not o.parent,"V1 fixed neutral source rejects modifiers, animation, constraints and parent")
 need(not o.get("fate_eye_ink_preview"),"Cannot use generated preview as authored source")
 need(o.matrix_world.to_3x3().determinant()>0 and all(finite(float(v))for r in o.matrix_world for v in r),"Source transform must preserve orientation")
 if o.data.shape_keys:
  k=o.data.shape_keys;need(k.use_relative and not k.animation_data and all(abs(q.value)<1e-9 for q in k.key_blocks),"V1 neutral source requires relative shape keys, values zero, no animation")
def snapshot(o,strip=False):
 ensure_local(o);m=o.data;V=frows(v.co for v in m.vertices);W=frows(o.matrix_world@v.co for v in m.vertices);F=[list(p.vertices)for p in m.polygons]
 need(0<len(V)<=100000 and 0<len(F)<=200000 and all(len(q)in (3,4)and len(set(q))==len(q)for q in F)and all(math.isfinite(x)for q in W for x in q),"Invalid actual source geometry")
 need(all(p.area>1e-14 for p in m.polygons),"Degenerate actual source polygon")
 m.calc_loop_triangles()
 tri=[{"parent":q.polygon_index,"vertices":list(q.vertices),"loops":list(q.loops)}for q in m.loop_triangles]
 uv={l.name:{"active_render":bool(l.active_render),"rows":[[float(x)for x in x.uv]for x in l.data]}for l in m.uv_layers}
 need(all(math.isfinite(x)for a in uv.values()for q in a["rows"]for x in q),"Nonfinite UV")
 keys=[]
 if m.shape_keys:
  need(len(m.shape_keys.key_blocks)*len(V)<=2000000,"Bounded actual pose metadata rows required")
  for k in m.shape_keys.key_blocks:keys.append({"name":k.name,"relative":k.relative_key.name,"vertex_group":k.vertex_group,"mute":bool(k.mute),"value":float(k.value),"slider_min":float(k.slider_min),"slider_max":float(k.slider_max),"interpolation":k.interpolation,"rows":frows(v.co for v in k.data)})
 mats=[x.name if x else None for x in m.materials]
 if strip:
  need(len(V)<=MAX_VERTS and o.get("fate_art_material_role")=="EyeInk","Select bounded artist-owned EyeInk strip (not preview)")
  need(not keys,"V1 artist strip itself has no shape keys")
  l=m.uv_layers.active;need(l and l.active_render and all(0<=x<=1 for q in uv[l.name]["rows"]for x in q),"Explicit finite active rendered strip UV0 in [0,1]")
  # Source-only UV topology witness. Material alpha/visual review separate.
  need(len(mats)==1 and mats[0]and all(p.material_index==0 for p in m.polygons),"One explicit independent artist strip material")
 return {"object":o.name,"mesh":m.name,"vertices":len(V),"faces":len(F),"topology_sha256":canonical({"faces":F,"edges":[list(e.vertices)for e in m.edges],"loops":[l.vertex_index for l in m.loops],"fixed_neutral_loop_triangles":tri}),"neutral_local_geometry_sha256":canonical(V),"world_matrix_sha256":canonical(frows(o.matrix_world)),"uv_loop_sha256":canonical(uv),"active_uv":m.uv_layers.active.name if m.uv_layers.active else None,"pose_metadata_sha256":canonical({"shape_rows":keys,"named_weights":[sorted((o.vertex_groups[g.group].name,float(g.weight))for g in v.groups)for v in m.vertices]}),"material_slot_and_faces_sha256":canonical({"mats":mats,"indices":[p.material_index for p in m.polygons]}),"source_role":o.get("fate_art_material_role","")}
def cycles_edges(path):
 need(isinstance(path,list)and len(path)>=3 and len(set(path))==len(path)and all(type(i)is int and i>=0 for i in path),"Explicit simple source boundary cycle")
 return {edge(a,b)for a,b in zip(path,path[1:]+path[:1])}
def arc_edges(path):
 need(isinstance(path,list)and len(path)>=2 and len(set(path))==len(path)and all(type(i)is int and i>=0 for i in path),"Explicit directed upper rim arc")
 return {edge(a,b)for a,b in zip(path,path[1:])}
def path_from_edges(ed,start):
 G=defaultdict(set)
 for a,b in ed:need(a!=b,"Repeated edge");G[a].add(b);G[b].add(a)
 ends=[v for v,q in G.items()if len(q)==1]
 need(len(ends)==2 and start in ends and all(1<=len(x)<=2 for x in G.values()),"Choose simple open arc; enter explicit starting canthus vertex")
 A=[start];prev=None
 while True:
  nxt=G[A[-1]]-({prev}if prev is not None else set())
  if not nxt:break
  need(len(nxt)==1,"Ambiguous arc order");v=next(iter(nxt));need(v not in A,"Repeated arc vertex");prev=A[-1];A.append(v)
 need(len(A)==len(G),"Selected arc disconnected");return A
def band(skin,side,mode,rim,outer,arc,faces):
 ss=snapshot(skin);m=skin.data;need(side in("L","R")and mode in("OPEN_RETOPO_DRAFT","CLOSED_RIM_DRAFT"),"Explicit draft support mode/side required")
 re,oe=cycles_edges(rim),cycles_edges(outer);ae=arc_edges(arc);need(not set(rim)&set(outer)and ae<=re,"Distinct outer support and actual directed rim arc")
 F=[list(p.vertices)for p in m.polygons];owners=defaultdict(list);uses=[]
 for i,f in enumerate(F):
  q={(edge(a,b))for a,b in zip(f,f[1:]+f[:1])};uses.append(q)
  for a,b in zip(f,f[1:]+f[:1]):owners[edge(a,b)].append((i,a,b))
 need(all(e in owners for e in re|oe),"Band rim/support edges absent from source")
 need(all(len(t)<=2 and(len(t)==1 or (t[0][1],t[0][2])==(t[1][2],t[1][1]))for t in owners.values()),"Source nonmanifold or inconsistent winding")
 G=defaultdict(set)
 for a,c in owners:G[a].add(c);G[c].add(a)
 need(set(owners)=={edge(*e.vertices)for e in m.edges}and len(G)==len(m.vertices)and retopo.component(0,G)==set(G),"Explicit owner skin contains loose/disconnected geometry")
 need(type(faces)is list and 0<len(faces)<=MAX_FACES and len(set(faces))==len(faces)and all(type(i)is int and 0<=i<len(F)and len(F[i])==3 for i in faces),"Stage1 select actual existing triangle band faces, no hidden quad diagonal")
 S=set(faces);boundary={e for i in S for e in uses[i]if sum(q[0]in S for q in owners[e])==1};need(boundary==re|oe,"Selected exterior band boundary must exactly equal rim plus support cycle")
 A=defaultdict(set)
 for e in owners:
  q=[a[0]for a in owners[e]if a[0]in S]
  if len(q)==2:A[q[0]].add(q[1]);A[q[1]].add(q[0])
 need(retopo.component(min(S),A)==S,"Actual selected support band disconnected")
 links=defaultdict(lambda:defaultdict(set))
 for i in S:
  f=F[i]
  for j,v in enumerate(f):
   a,c=f[j-1],f[(j+1)%len(f)];links[v][a].add(c);links[v][c].add(a)
 bv={v for q in boundary for v in q}
 for v,g in links.items():
  ds=[len(q)for q in g.values()];need(retopo.component(next(iter(g)),g)==set(g)and all(z in (1,2)for z in ds)and ds.count(1)==(2 if v in bv else 0),"Selected exterior band nonmanifold vertex fan")
 # A band is explicitly authored; actual rim side and upper arc need no
 # nearest projection. Closed draft never passes open-face eligibility.
 if mode=="OPEN_RETOPO_DRAFT":
  witness=retopo.audit(skin);r=witness["explicit_cycles"]["eye_aperture_"+side]["ordered_local_vertex_rows"];o=witness["explicit_cycles"]["orbital_support_"+side]["ordered_local_vertex_rows"]
  need(re==cycles_edges(r)and oe==cycles_edges(o)and arc==witness["eyelid_arcs"][side]["upper"],"Actual open retopo semantic eye/upper arc mismatch")
  need(S==eyelid.eyelid_region(m,r,o),"Selected explicit triangle band differs from actual audited open annulus")
  eligibility=canonical(witness)
 else:
  need(all(len(owners[e])==2 for e in re|oe),"Closed-rim draft must be an actual interior rim and support (not open aperture)");eligibility=None
 # Every rim edge has exactly one chosen exterior owner and that side is
 # the artist-selected region, not guessed from geometry/normal.
 rimowners={str(a)+":"+str(b):next(q[0]for q in owners[edge(a,b)]if q[0]in S)for a,b in zip(arc,arc[1:])}
 return {"schema":BAND,"mode":mode,"side":side,"skin_source":ss,"rim":rim,"outer_support":outer,"directed_upper_arc":arc,"selected_triangle_faces":sorted(S),"upper_edge_exterior_face_owners":rimowners,"open_retopo_witness_sha256":eligibility,"closed_rim_draft_only":mode=="CLOSED_RIM_DRAFT","anatomical_side_verified_by_open_retopo":mode=="OPEN_RETOPO_DRAFT","artist_face_acceptance":False,"runtime_accepted":False}
def review_band(skin,b):
 actual=band(skin,b["side"],b["mode"],b["rim"],b["outer_support"],b["directed_upper_arc"],b["selected_triangle_faces"]);need(actual==b,"Stale/tampered exact skin support witness");return actual
def triangle(skin,face):
 m=skin.data;need(type(face)is int and 0<=face<len(m.polygons),"Explicit source triangle index invalid")
 p=m.polygons[face];need(len(p.vertices)==3 and len(set(p.vertices))==3,"No implicit quad triangulation")
 m.calc_loop_triangles();T=[q for q in m.loop_triangles if q.polygon_index==face]
 need(len(T)==1 and set(T[0].vertices)==set(p.vertices),"Ambiguous triangle tessellation ownership")
 t=T[0];ids=list(t.vertices);vs=[skin.matrix_world@m.vertices[i].co for i in ids];a,b,c=vs;n=(b-a).cross(c-a);need(n.length>1e-10,"Degenerate source triangle")
 return {"face":face,"ordered_vertices":ids,"ordered_loop_corners":list(t.loops)},vs,n.normalized()
def vertex_world(strip,i):
 need(type(i)is int and 0<=i<len(strip.data.vertices),"Explicit authored strip vertex index invalid");return strip.matrix_world@strip.data.vertices[i].co
def attach(skin,strip,b,index,kind,face,cursor,margin_edge=None,review_sources=True,strip_source=None):
 if review_sources:review_band(skin,b);strip_source=snapshot(strip,True)
 need(strip_source is not None,"Exact strip source snapshot required")
 cp=vec(cursor);p=vertex_world(strip,index)
 need(face in b["selected_triangle_faces"],"Triangle not within artist selected exterior support band")
 tri,vs,n=triangle(skin,face);a,v,c=vs
 if kind=="SKIN":
  need(margin_edge is None,"Ordinary skin anchor cannot include a margin edge")
  d=(cp-a).dot(n);need(abs(d)<=CURSOR_PLANE,"Cursor off selected triangle plane")
  q=cp-n*d;e=v-a;f=c-a;g=q-a;d00=e.dot(e);d01=e.dot(f);d11=f.dot(f);det=d00*d11-d01*d01;need(det>1e-20,"Degenerate barycentric frame")
  y=(d11*g.dot(e)-d01*g.dot(f))/det;z=(d00*g.dot(f)-d01*g.dot(e))/det;x=1-y-z;w=[float(t)for t in(x,y,z)]
  need(all(BARY_MIN<t<1-BARY_MIN for t in w),"Cursor must be strict selected triangle interior")
  q=a*x+v*y+c*z;h=(p-q).dot(n);recon=q+n*h;extra={"barycentric":w,"cursor_plane_distance_m":float(d),"margin_edge":None}
 elif kind=="MARGIN":
  need(type(margin_edge)is list and len(margin_edge)==2 and all(type(x)is int for x in margin_edge),"Explicit directed margin edge required")
  i,j=margin_edge;key=str(i)+":"+str(j);need(b["upper_edge_exterior_face_owners"].get(key)==face and {i,j}<=set(tri["ordered_vertices"]),"Margin is not actual directed upper arc and explicitly selected exterior owner")
  A=skin.matrix_world@skin.data.vertices[i].co;B=skin.matrix_world@skin.data.vertices[j].co;v=B-A;length=v.length;need(length>1e-7,"Degenerate margin edge");t=(cp-A).dot(v)/v.length_squared;need(BARY_MIN<t<1-BARY_MIN,"Cursor must lie strictly inside actual margin edge")
  q=A+t*v;need((q-cp).length<=CURSOR_PLANE,"Cursor off explicit directed margin edge")
  third=next(k for k in tri["ordered_vertices"]if k not in (i,j));e=(skin.matrix_world@skin.data.vertices[third].co)-q;T=v.normalized();m=e-T*e.dot(T)-n*e.dot(n);need(m.length>1e-7,"Degenerate exterior triangle tangent direction");m=-m.normalized()
  h=(p-q).dot(n);over=(p-q).dot(m);need(0<over<=min(MARGIN_MAX,length*.5),"Artist margin overhang exceeds narrow physical guard or points outside opening")
  recon=q+n*h+m*over;extra={"barycentric":None,"margin_edge":margin_edge,"margin_edge_t":float(t),"margin_overhang_m":float(over),"direction_to_aperture_world":list(m),"directed_tangent_world":list(T)}
 else:raise ValueError("Unsupported anchor role")
 need(LIFT_MIN<=h<=LIFT_MAX,"Positive bounded geometric normal lift required")
 need((recon-p).length<=RECON,"Artist strip vertex not reconstructed by selected attachment; no auto snap")
 return {"strip_vertex":index,"strip_source_sha256":canonical(strip_source),"skin_band_sha256":canonical(b),"kind":kind,"triangle":tri,"cursor_world":list(cp),"support_world":list(q),"normal_world":list(n),"positive_normal_lift_m":float(h),"reconstructed_world":list(recon),"artist_vertex_world":list(p),"reconstruction_residual_m":float((recon-p).length),**extra}
def make_record(skin,strip,b,rows):
 need(skin!=strip,"Distinct artist skin and strip required");review_band(skin,b);ss=snapshot(strip,True)
 need(type(rows)is list and len(rows)==ss["vertices"],"Every actual artist strip vertex needs one explicit attachment")
 need(all(type(q)is dict and type(q.get("strip_vertex"))is int for q in rows),"Malformed strip vertex owner")
 need(sorted(q["strip_vertex"]for q in rows)==list(range(ss["vertices"])),"Duplicate or missing artist strip vertex anchor")
 actual=[]
 for q in sorted(rows,key=lambda r:r["strip_vertex"]):
  r=attach(skin,strip,b,q["strip_vertex"],q["kind"],q["triangle"]["face"],q["cursor_world"],q["margin_edge"],False,ss);need(r==q,"Tampered source face/corner/barycentric or margin witness");actual.append(r)
 return {"schema":KIND,"band":b,"strip_source":ss,"attachments":actual,"neutral_only":True,"contact_exception":False,"material_alpha_reviewed":False,"pose_or_rig_reviewed":False,"art_accepted":False,"native_signed":False}
def _tree(o,V=None):
 m=o.data;m.calc_loop_triangles();pts=V if V is not None else [o.matrix_world@v.co for v in m.vertices];T=[tuple(q.vertices)for q in m.loop_triangles];return BVHTree.FromPolygons(pts,T,all_triangles=True),T
def reconstructed_mesh(strip,V):
 m=strip.data.copy()
 try:
  inv=strip.matrix_world.inverted()
  for v,q in zip(m.vertices,V):v.co=inv@q
  m.update();m.calc_loop_triangles();return m
 except BaseException:bpy.data.meshes.remove(m);raise
def evaluate(skin,strip,record):
 need(record.get("schema")==KIND,"Wrong source attachment witness schema")
 actual=make_record(skin,strip,record["band"],record["attachments"]);need(actual==record,"Stale/tampered exact strip witness")
 V=[Vector(q["reconstructed_world"])for q in actual["attachments"]];raw_V=[strip.matrix_world@v.co for v in strip.data.vertices];sk,ST=_tree(skin)
 distance=[float((a-b).length)for a,b in zip(raw_V,V)];need(max(distance)<=RECON,"Actual raw/reconstructed residual exceeds capture guard")
 # Source topology must be genuine connected disk/open ribbon, no loose
 # faces. No screen-space projection rule: actual 3D and independent UV.
 m=strip.data;edges=defaultdict(list);G=defaultdict(set);UV=[];layers=m.uv_layers.active
 for p in m.polygons:
  f=list(p.vertices)
  for a,b in zip(f,f[1:]+f[:1]):edges[edge(a,b)].append((a,b));G[a].add(b);G[b].add(a)
 need(set(G)==set(range(len(V)))and retopo.component(0,G)==set(G)and all(1<=len(q)<=2 and (len(q)==1 or q[0]==q[1][::-1])for q in edges.values()),"Artist strip disconnected/nonmanifold/inconsistent winding")
 boundary={e for e,q in edges.items()if len(q)==1};retopo.ordered_cycle(boundary);need(len(V)-len(edges)+len(m.polygons)==1,"Stage1 strip must be one authored open disk/ribbon")
 bv={v for e in boundary for v in e};links=defaultdict(lambda:defaultdict(set))
 for p in m.polygons:
  f=list(p.vertices)
  for j,v in enumerate(f):
   a,c=f[j-1],f[(j+1)%len(f)];links[v][a].add(c);links[v][c].add(a)
 for v,g in links.items():
  ds=[len(q)for q in g.values()];need(retopo.component(next(iter(g)),g)==set(g)and all(z in (1,2)for z in ds)and ds.count(1)==(2 if v in bv else 0),"Artist strip nonmanifold vertex fan")
 # Review each actual mesh coordinate set and its own evaluated neutral
 # loop triangulation. A quad can choose a different diagonal when its
 # reconstructed vertices change; check the actual throwaway preview mesh,
 # not just raw source triangles with substituted coordinates.
 def geometry(mesh,points):
  mesh.calc_loop_triangles();T=[tuple(q.vertices)for q in mesh.loop_triangles];areas=[];dots=[];UV=[];uv=mesh.uv_layers.active
  need(T and uv and uv.active_render,"Actual source/preview triangulation or rendered UV absent")
  for q,t in zip(mesh.loop_triangles,T):
   a,b,c=[points[i]for i in t];n=(b-a).cross(c-a);areas.append(float(n.length*.5));N=sum((Vector(actual["attachments"][i]["normal_world"])for i in t),Vector());need(N.length>1e-8,"Conflict between authored strip support normals");dots.append(float(n.normalized().dot(N.normalized()))if n.length else -1.0)
   u=[tuple(uv.data[k].uv)for k in q.loops];need(ep.signed_area(u)>1e-10,"Strip active UV0 degenerate or reversed");UV.append(u)
  ep.nonoverlap(UV,1e-10,"Actual artist strip UV")
  st=BVHTree.FromPolygons(points,T,all_triangles=True)
  skin_pairs=len(st.overlap(sk));self_pairs=sum(1 for a,b in st.overlap(st)if a<b and not set(T[a])&set(T[b]))
  return {"triangles":len(T),"world_vertex_rows_sha256":canonical(frows(points)),"triangle_rows_sha256":canonical([{"parent":q.polygon_index,"vertices":list(q.vertices),"loops":list(q.loops)}for q in mesh.loop_triangles]),"min_area_m2":min(areas),"min_actual_support_orientation_dot":min(dots),"skin_bvh_pairs":skin_pairs,"nonadjacent_strip_self_bvh_pairs":self_pairs,"geometry_pass":min(areas)>1e-12 and min(dots)>0 and skin_pairs==0 and self_pairs==0}
 raw_proof=geometry(m,raw_V)
 tmp=reconstructed_mesh(strip,V)
 try:
  preview_world=[strip.matrix_world@v.co for v in tmp.vertices]
  preview_delta=[float((a-b).length)for a,b in zip(raw_V,preview_world)]
  # Reconstruction tolerance applies also to actual mesh storage, rather
  # than treating Python vector calculations as evaluated preview proof.
  need(max(preview_delta)<=RECON,"Actual reconstructed mesh storage exceeds capture guard")
  preview_proof=geometry(tmp,preview_world)
 finally:bpy.data.meshes.remove(tmp)
 proof={"kind":"actual_neutral_eye_ink_attachment_geometry_review_v2_raw_and_preview","actual_authored_strip":raw_proof,"actual_reconstructed_preview":preview_proof,"max_authored_to_anchor_reconstruction_distance_m":max(distance),"max_authored_to_actual_preview_distance_m":max(preview_delta),"capture_reconstruction_limit_m":RECON,"triangles":raw_proof["triangles"],"aggregate_metric_policy":"top-level minima/worst contact counts across actual raw and actual rebuilt preview; both required","min_area_m2":min(raw_proof["min_area_m2"],preview_proof["min_area_m2"]),"min_actual_support_orientation_dot":min(raw_proof["min_actual_support_orientation_dot"],preview_proof["min_actual_support_orientation_dot"]),"skin_bvh_pairs":max(raw_proof["skin_bvh_pairs"],preview_proof["skin_bvh_pairs"]),"nonadjacent_strip_self_bvh_pairs":max(raw_proof["nonadjacent_strip_self_bvh_pairs"],preview_proof["nonadjacent_strip_self_bvh_pairs"]),"source_unchanged":True,"neutral_geometry_pass":raw_proof["geometry_pass"]and preview_proof["geometry_pass"],"material_alpha_reviewed":False,"whole_face_art_accepted":False,"pose_or_rig_reviewed":False,"native_signed":False}
 return V,proof
def require_review(skin,strip,record):
 V,p=evaluate(skin,strip,record);need(p["neutral_geometry_pass"],"Actual neutral strip contact/orientation gate failed: "+json.dumps(p,sort_keys=True));return V,p
def preview(skin,strip,record,scene):
 V,p=require_review(skin,strip,record);c=bpy.data.collections.get("Fate Eye Ink Draft Preview")
 if c is None:c=bpy.data.collections.new("Fate Eye Ink Draft Preview");scene.collection.children.link(c)
 need(c.name in scene.collection.children,"Preview owner collection not in current scene")
 m=reconstructed_mesh(strip,V);o=bpy.data.objects.new("Fate Eye Ink Review Preview",m);c.objects.link(o);o.matrix_world=strip.matrix_world.copy()
 try:
  need(canonical([{"parent":q.polygon_index,"vertices":list(q.vertices),"loops":list(q.loops)}for q in m.loop_triangles])==p["actual_reconstructed_preview"]["triangle_rows_sha256"] and canonical(frows(o.matrix_world@v.co for v in m.vertices))==p["actual_reconstructed_preview"]["world_vertex_rows_sha256"],"Actual preview world points/triangle rows differ from reviewed reconstruction");o["fate_eye_ink_preview"]=True;o["fate_art_staged"]=False;o["fate_art_export_node"]="";o["fate_art_material_role"]="";o["fate_eye_ink_witness_sha256"]=canonical(record)
 except BaseException:bpy.data.objects.remove(o,do_unlink=True);bpy.data.meshes.remove(m);raise
 return o,p
class InkSettings(PropertyGroup):
 skin:PointerProperty(type=bpy.types.Object);strip:PointerProperty(type=bpy.types.Object)
 side:EnumProperty(items=[("L","Left",""),("R","Right","")],default="L")
 mode:EnumProperty(items=[("OPEN_RETOPO_DRAFT","Audited open aperture (draft)",""),("CLOSED_RIM_DRAFT","Explicit closed rim (draft-only)","")],default="OPEN_RETOPO_DRAFT")
 arc_start:IntProperty(name="Explicit arc start vertex",min=0)
 anchor_kind:EnumProperty(items=[("SKIN","Skin triangle",""),("MARGIN","Directed upper margin","")],default="SKIN")
 vertex:IntProperty(name="Authored strip vertex",min=0)
 rim_json:StringProperty();outer_json:StringProperty();arc_json:StringProperty();band_json:StringProperty();rows_json:StringProperty(default="[]");selection_sha:StringProperty()
 path:StringProperty(name="New or reviewed JSON",subtype="FILE_PATH");expected_sha:StringProperty(name="Exact saved JSON SHA")
def active(ctx,o):
 need(o and ctx.active_object==o and o.mode=="OBJECT","Explicitly select requested source in Edit Mode then exit to Object Mode")
def select_edges(o):return {edge(*e.vertices)for e in o.data.edges if e.select and not e.hide}
def settings(ctx):return ctx.scene.fate_eye_ink_attach
def draft(s):
 b=json.loads(s.band_json);need(b["side"]==s.side and b["mode"]==s.mode,"Explicit current side/mode differs from captured band; recapture")
 return make_record(s.skin,s.strip,b,json.loads(s.rows_json))
def capture_selection(s,ctx,kind):
 active(ctx,s.skin);ss=snapshot(s.skin);key=canonical(ss);need(not s.selection_sha or s.selection_sha==key,"Source changed; clear and recapture all explicit selections")
 ed=select_edges(s.skin);need(ed,"Select actual skin edges")
 if kind in("rim","outer"):
  value=retopo.ordered_cycle(ed);setattr(s,kind+"_json",json.dumps(value))
 else:value=path_from_edges(ed,s.arc_start);s.arc_json=json.dumps(value)
 s.selection_sha=key;s.band_json="";s.rows_json="[]"
class _Op:
 def execute(self,ctx):
  try:self.run(ctx);return {"FINISHED"}
  except(ValueError,KeyError,TypeError,RuntimeError,OSError,IndexError)as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class INK_OT_capture_cycle(_Op,Operator):
 bl_idname="fate_eyeink.capture_cycle";bl_label="Capture explicit rim/support/arc";bl_options={"REGISTER","UNDO"}
 kind:EnumProperty(items=[("rim","Rim",""),("outer","Outer",""),("arc","Upper arc","")],default="rim")
 def run(self,ctx):capture_selection(settings(ctx),ctx,self.kind)
class INK_OT_capture_band(_Op,Operator):
 bl_idname="fate_eyeink.capture_band";bl_label="Capture selected exterior triangle band";bl_options={"REGISTER","UNDO"}
 def run(self,ctx):
  s=settings(ctx);active(ctx,s.skin);need(s.selection_sha==canonical(snapshot(s.skin)),"Selected source changed; recapture")
  f=[p.index for p in s.skin.data.polygons if p.select and not p.hide];b=band(s.skin,s.side,s.mode,json.loads(s.rim_json),json.loads(s.outer_json),json.loads(s.arc_json),f);s.band_json=json.dumps(b);s.rows_json="[]"
class INK_OT_choose_vertex(_Op,Operator):
 bl_idname="fate_eyeink.choose_vertex";bl_label="Choose one actual artist strip vertex";bl_options={"REGISTER","UNDO"}
 def run(self,ctx):
  s=settings(ctx);active(ctx,s.strip);snapshot(s.strip,True);v=[v.index for v in s.strip.data.vertices if v.select and not v.hide];need(len(v)==1,"Choose exactly one strip vertex");s.vertex=v[0]
class INK_OT_capture_anchor(_Op,Operator):
 bl_idname="fate_eyeink.capture_anchor";bl_label="Capture selected triangle / margin and cursor";bl_options={"REGISTER","UNDO"}
 def run(self,ctx):
  s=settings(ctx);active(ctx,s.skin);b=json.loads(s.band_json);need(b["side"]==s.side and b["mode"]==s.mode,"Explicit current side/mode differs from captured band");me=None
  if s.anchor_kind=="SKIN":
   f=[p.index for p in s.skin.data.polygons if p.select and not p.hide];need(len(f)==1,"Select exactly one actual skin triangle");face=f[0]
  else:
   E=select_edges(s.skin);need(len(E)==1,"Select exactly one actual upper directed edge");e=next(iter(E));a=b["directed_upper_arc"];matches=[[x,y]for x,y in zip(a,a[1:])if edge(x,y)==e];need(len(matches)==1,"Selected edge not explicit upper margin");me=matches[0];face=b["upper_edge_exterior_face_owners"][str(me[0])+":"+str(me[1])]
  r=attach(s.skin,s.strip,b,s.vertex,s.anchor_kind,face,list(ctx.scene.cursor.location),me);rows=json.loads(s.rows_json);need(not any(q["strip_vertex"]==s.vertex for q in rows),"Vertex already captured; remove explicitly before replacing");rows.append(r);s.rows_json=json.dumps(rows)
class INK_OT_remove_anchor(_Op,Operator):
 bl_idname="fate_eyeink.remove_anchor";bl_label="Remove explicit captured vertex";bl_options={"REGISTER","UNDO"}
 def run(self,ctx):
  s=settings(ctx);rows=json.loads(s.rows_json);q=[a for a in rows if a["strip_vertex"]!=s.vertex];need(len(q)<len(rows),"Vertex anchor absent");s.rows_json=json.dumps(q)
class INK_OT_clear(_Op,Operator):
 bl_idname="fate_eyeink.clear";bl_label="Clear unsaved attachment selection and rows";bl_options={"REGISTER","UNDO"}
 def run(self,ctx):
  s=settings(ctx)
  for k in ("rim_json","outer_json","arc_json","selection_sha","band_json"):setattr(s,k,"")
  s.rows_json="[]"
class INK_OT_export(_Op,Operator):
 bl_idname="fate_eyeink.export";bl_label="Review and save exact neutral attachment JSON"
 def run(self,ctx):
  s=settings(ctx);r=draft(s);require_review(s.skin,s.strip,r);s.expected_sha=write_new(bpy.path.abspath(s.path),r)
class INK_OT_review(_Op,Operator):
 bl_idname="fate_eyeink.review";bl_label="Review exact saved attachment (no mutation)"
 def run(self,ctx):
  s=settings(ctx);r=path_read(bpy.path.abspath(s.path),s.expected_sha);require_review(s.skin,s.strip,r);self.report({"INFO"},"Neutral source geometry only; no art, alpha, pose or runtime acceptance")
class INK_OT_preview(_Op,Operator):
 bl_idname="fate_eyeink.preview";bl_label="Create separate nonexportable neutral preview";bl_options={"REGISTER","UNDO"}
 def run(self,ctx):
  s=settings(ctx);preview(s.skin,s.strip,draft(s),ctx.scene)
class INK_PT_panel(Panel):
 bl_label="Eye Ink Attachment (Draft)";bl_idname="FATE_PT_eye_ink_attachment_draft";bl_space_type="VIEW_3D";bl_region_type="UI";bl_category="Fate Retopo"
 def draw(self,ctx):
  s=settings(ctx);L=self.layout;L.label(text="Neutral source only. No auto-snap/signing.")
  for k in ("skin","strip","side","mode","arc_start"):L.prop(s,k)
  for k in ("rim","outer","arc"):
   o=L.operator("fate_eyeink.capture_cycle",text="Capture "+k);o.kind=k
  L.operator("fate_eyeink.capture_band");L.operator("fate_eyeink.choose_vertex");L.prop(s,"vertex");L.prop(s,"anchor_kind");L.operator("fate_eyeink.capture_anchor");L.operator("fate_eyeink.remove_anchor");L.operator("fate_eyeink.clear")
  L.operator("fate_eyeink.preview");L.prop(s,"path");L.prop(s,"expected_sha");L.operator("fate_eyeink.export");L.operator("fate_eyeink.review")
CLASSES=(InkSettings,INK_OT_capture_cycle,INK_OT_capture_band,INK_OT_choose_vertex,INK_OT_capture_anchor,INK_OT_remove_anchor,INK_OT_clear,INK_OT_export,INK_OT_review,INK_OT_preview,INK_PT_panel)
def register():
 for c in CLASSES:bpy.utils.register_class(c)
 bpy.types.Scene.fate_eye_ink_attach=PointerProperty(type=InkSettings)
def unregister():
 del bpy.types.Scene.fate_eye_ink_attach
 for c in reversed(CLASSES):bpy.utils.unregister_class(c)
