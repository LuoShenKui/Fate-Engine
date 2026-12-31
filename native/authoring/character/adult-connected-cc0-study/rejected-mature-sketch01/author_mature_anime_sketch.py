"""One explicit artist-directed mature anime *sketch morph* on CC0 real connected topology.
No old Fate mesh, VRoid, user-image pixels, generated head/neck surfaces, native admission.
Actual Basis/half/end geometry and eyeball/body contact witness; reject failures.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from collections import Counter
source,upstream_receipt,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def need(ok,msg):
 if not ok:raise ValueError(msg)
def smooth(x):
 x=max(0.,min(1.,x));return x*x*(3-2*x)
def radial(q,center,scale,inner,outer):
 d=q-center;r=math.sqrt(sum((d[i]/scale[i])**2 for i in range(3)))
 return 1-smooth((r-inner)/(outer-inner))
receipt0=json.loads(upstream_receipt.read_text());before=sha(source);need(before==receipt0["draft_source_sha256"],"Exact real adult source required")
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);scene=bpy.context.scene
body=scene.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"];eyes=[scene.objects["Fate_Artist_CC0_Eye_"+s+"_Draft"]for s in ("L","R")]
objs=[body]+eyes
for o in objs:
 need(o.type=="MESH"and not o.data.shape_keys and not o.animation_data and not o.constraints,"Expected explicit neutral independent CC0 source")
 need(digest({"vertices":[list(v.co)for v in o.data.vertices],"faces":[list(p.vertices)for p in o.data.polygons]})==receipt0["source_geometry_local_digest"][o["source_upstream_object"]],"Source local topology changed")
# Independent editable sketch copy at actual upstream base topology. The
# high-res Multires stock source remains untouched in the input .blend.
# Baseline and sketch render with the SAME Catmull-Clark subdivided base.
for o in objs:
 for m in list(o.modifiers):
  need(m.type=="MULTIRES","Unexpected source modifier")
  o.modifiers.remove(m)
 if o==body:
  sub=o.modifiers.new("Draft same-topology clay subdivision","SUBSURF");sub.subdivision_type="CATMULL_CLARK";sub.levels=1;sub.render_levels=1
 for p in o.data.polygons:p.use_smooth=True
# Explicit professional source geometry landmarks derived from existing
# separate eyes and centerline adult profile, not from reference pixels.
W=body.matrix_world.copy();inv=W.inverted();centers=[];eye_to_body=[]
for eye in eyes:
 M=inv@eye.matrix_world;pp=[M@v.co for v in eye.data.vertices]
 centers.append(Vector([(min(x[i]for x in pp)+max(x[i]for x in pp))*.5 for i in range(3)]));eye_to_body.append(M)
need(centers[0].x>0>centers[1].x,"Explicit bilateral eye ownership changed")
# One deliberate coherent sketch. Adult bone/neck is protected below
# local z1.418m. Artist-directed experimental magnitudes manually selected in coding workflow not selected by pixel fit.
PARAM={"eye_scale_xyz":[1.33,1.08,1.42],"eye_center_lower_m":.0035,"eye_center_outward_m":.001,"eye_support_radii_m":[.024,.027,.024],"eye_support_inner":.88,"eye_support_outer":1.33,"nose_projection_reduction_m":.0075,"nose_ala_width_reduction":.09,"lip_projection_reduction_m":.003,"lip_width_reduction":.07,"lip_vertical_reduction":.12,"jaw_width_reduction":.07,"neck_protected_below_local_z_m":1.418,"method":"one continuous real-topology artist-directed morph; no user pixel fitting, no automatic anatomical inference"}
def eye_affine(p,c):
 d=p-c;sign=1 if c.x>0 else -1
 return c+Vector((d.x*PARAM["eye_scale_xyz"][0]+sign*PARAM["eye_center_outward_m"],d.y*PARAM["eye_scale_xyz"][1],d.z*PARAM["eye_scale_xyz"][2]-PARAM["eye_center_lower_m"]))
def body_change(p):
 if p.z<=PARAM["neck_protected_below_local_z_m"]:return p.copy(),{}
 # Disjoint bilateral support is deliberately compact about actual
 # source eyeball socket. Every eyeball point is inside the strong support.
 c=centers[0]if p.x>=0 else centers[1]
 w=radial(p,c,PARAM["eye_support_radii_m"],PARAM["eye_support_inner"],PARAM["eye_support_outer"])
 q=p.lerp(eye_affine(p,c),w)
 # Keep nose/lip/jaw shaping outside fully paired eye socket support.
 protect=1-w
 nose=radial(p,Vector((0,-.157,1.504)),(.025,.040,.027),.32,1.25)*protect if p.y<-.105 else 0
 q.y+=PARAM["nose_projection_reduction_m"]*nose;q.x*=1-PARAM["nose_ala_width_reduction"]*nose
 lip=radial(p,Vector((0,-.151,1.463)),(.035,.035,.019),.40,1.25)*protect if p.y<-.105 else 0
 q.y+=PARAM["lip_projection_reduction_m"]*lip;q.x*=1-PARAM["lip_width_reduction"]*lip;q.z+=(1.463-p.z)*PARAM["lip_vertical_reduction"]*lip
 jaw=smooth((p.z-1.418)/.018)*(1-smooth((p.z-1.468)/.038))*protect
 q.x*=1-PARAM["jaw_width_reduction"]*jaw
 return q,{"eye":w,"nose":nose,"lip":lip,"jaw":jaw}
name="FATE_ARTIST_MatureAnime_Sketch01"
records={}
for i,o in enumerate(objs):
 b=o.shape_key_add(name="Basis",from_mix=False);k=o.shape_key_add(name=name,from_mix=False)
 affected=Counter();maxdelta=0.;changed=0
 for n,p in enumerate(b.data):
  v=p.co.copy()
  if o==body:
   q,weights=body_change(v)
   for a,w in weights.items():
    if w>1e-6:affected[a]+=1
  else:
   M=eye_to_body[i-1];q=M.inverted()@eye_affine(M@v,centers[i-1]);affected["eye"]+=1
   need(radial(M@v,centers[i-1],PARAM["eye_support_radii_m"],PARAM["eye_support_inner"],PARAM["eye_support_outer"])>.999999,"Eye sphere lies outside exact strong support")
  k.data[n].co=q;d=(q-v).length
  if d>1e-7:changed+=1
  maxdelta=max(maxdelta,d)
  if o==body and v.z<=PARAM["neck_protected_below_local_z_m"]:need(d==0,"Protected neck/body changed")
 records[o.name]={"vertices":len(b.data),"changed_vertices":changed,"max_delta_m":maxdelta,"region_support_counts":dict(affected)}
 k.value=0.
# Real source topology fixed. Compute actual region geometry using raw
# triangle correspondence and separately evaluated level1 meshes.
def fan(m):
 return [(q[0],q[i],q[i+1]) for p in m.polygons for q in [tuple(p.vertices)] for i in range(1,len(q)-1)]
def triangle_stream(o,ev=False):
 if not ev:
  V=[o.matrix_world@p.co for p in o.data.vertices];T=fan(o.data)
 else:
  d=bpy.context.evaluated_depsgraph_get();e=o.evaluated_get(d);m=e.to_mesh();m.calc_loop_triangles()
  V=[e.matrix_world@p.co for p in m.vertices];T=fan(m);e.to_mesh_clear()
 return V,T
def raw_shape(o,alpha):
 b=o.data.shape_keys.key_blocks["Basis"];k=o.data.shape_keys.key_blocks[name]
 V=[o.matrix_world@a.co.lerp(c.co,alpha)for a,c in zip(b.data,k.data)];T=fan(o.data);return V,T
def geometry(V,T):
 return BVHTree.FromPolygons(V,T,all_triangles=True)
def selfhits(V,T,ids):
 tt=[T[i]for i in ids];tree=geometry(V,tt)
 return {(ids[a],ids[b])for a,b in tree.overlap(tree)if a<b and not set(tt[a])&set(tt[b])}
def pair_hits(V,T,ids,EV,ET):
 t=[T[i]for i in ids];A=geometry(V,t);B=geometry(EV,ET)
 return {(ids[a],b)for a,b in A.overlap(B)}
def orientation(base,V,T,ids):
 a_min=1.;d_min=1.;bad_area=0;bad_orientation=0
 for i in ids:
  a,b,c=T[i];n=(base[b]-base[a]).cross(base[c]-base[a]);q=(V[b]-V[a]).cross(V[c]-V[a])
  if n.length<=1e-12:continue
  area=q.length/n.length;dot=q.normalized().dot(n.normalized())if q.length else-1
  a_min=min(a_min,area);d_min=min(d_min,dot);bad_area+=area<.1;bad_orientation+=dot<=0
 return {"min_area_ratio":a_min,"min_rest_normal_dot":d_min,"low_area_triangles":int(bad_area),"reversed_triangles":int(bad_orientation)}
def audit_stream(evalmesh):
 get=lambda o,x:triangle_stream(o,True)if evalmesh else raw_shape(o,x)
 # Apply actual artist key values, update evaluation before each source sample.
 for o in objs:o.data.shape_keys.key_blocks[name].value=0
 bpy.context.view_layer.update()
 BV,BT=get(body,0);E0=[get(o,0)for o in eyes]
 neck_world=(W@Vector((0,0,PARAM["neck_protected_below_local_z_m"]))).z
 ids=[i for i,t in enumerate(BT)if any(BV[j].z>=neck_world-.012 for j in t)]
 orig_self=selfhits(BV,BT,ids);orig_pair=[pair_hits(BV,BT,ids,*e)for e in E0]
 result=[]
 for alpha in (0.,.5,1.):
  for o in objs:o.data.shape_keys.key_blocks[name].value=alpha
  bpy.context.view_layer.update()
  V,T=get(body,alpha);actualE=[get(o,alpha)for o in eyes]
  need(T==BT and all(e[1]==x[1]for e,x in zip(actualE,E0)),"Source shape changed topology")
  selfpair=selfhits(V,T,ids);paired=[pair_hits(V,T,ids,*e)for e in actualE]
  result.append({"alpha":alpha,"body_region_triangles":len(ids),"body_orientation":orientation(BV,V,T,ids),"body_self_pairs":len(selfpair),"body_new_nonadjacent_pairs":len(selfpair-orig_self),"eye_body_pairs":[len(x)for x in paired],"eye_body_new_pairs":[len(x-y)for x,y in zip(paired,orig_pair)],"eye_orientation":[orientation(e0[0],e[0],e[1],range(len(e[1])))for e,e0 in zip(actualE,E0)],"eye_eye_pairs":len(geometry(*actualE[0]).overlap(geometry(*actualE[1])))})
 return result
raw=audit_stream(False);evaluated=audit_stream(True)
# Strict absolute geometric gate is NOT weakened to accept inherited overlap.
def strict(a):
 return all(r["body_orientation"]["low_area_triangles"]==r["body_orientation"]["reversed_triangles"]==r["body_self_pairs"]==r["eye_eye_pairs"]==0 and all(x==0 for x in r["eye_body_pairs"])and all(x["low_area_triangles"]==x["reversed_triangles"]==0 for x in r["eye_orientation"])for r in a)
# Keep source draft even on failure for actual visual review; no product signature.
for o in objs:
 o["fate_artist_sketch_only"]=True;o["fate_artist_art_accepted"]=False;o.data.shape_keys.key_blocks[name].value=1.
# Retain editable neutral basis, not runtime morph key, and all original cameras.
scene["fate_artist_mature_anime_experiment"]="CC0 anatomical derivative art sketch; separate source, no signing or final likeness"
body.modifiers[0].levels=2;body.modifiers[0].render_levels=2
target=out/"Fate-CC0-MatureAnime-editable-sketch01-DRAFT.blend";bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True)
doc={"kind":"fate.cc0.connected_adult_mature_anime_sketch.v1","input_licensed_reference_sha256":before,"upstream_receipt_sha256":sha(upstream_receipt),"procedure":PARAM,"body_eye_edit":records,"triangulation":"deterministic face-first fan on same actual source/evaluated polygon topology for morph correspondence; separate native GLB triangulation still unreviewed","actual_raw_poses":raw,"actual_subsurf_level1_poses":evaluated,"strict_absolute_source_geometry_pass":strict(raw)and strict(evaluated),"source_unchanged":sha(source)==before,"candidate_source_sha256":sha(target),"actual_visual_pending":True,"artist_acceptance":False,"native_binding":False,"runtime_accepted":False}
(out/"receipt.json").write_text(json.dumps(doc,indent=2));print("SKETCH",doc["strict_absolute_source_geometry_pass"],records,"raw",raw,"evaluated",evaluated)
