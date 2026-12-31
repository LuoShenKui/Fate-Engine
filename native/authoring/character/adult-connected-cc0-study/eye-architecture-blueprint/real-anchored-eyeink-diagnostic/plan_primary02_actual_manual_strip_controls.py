"""One explicit artist-directed later diagnostic control recipe, math only.
Consumes pinned actual fixed neutral station metadata, chooses far child
triangle by explicit source row2 edge topology, no nearest location/ray.
No mesh generation, Blender/raster, contact pass, private user reference.
"""
import argparse,json,hashlib,math
from pathlib import Path
from collections import Counter,defaultdict
import numpy as np
p=argparse.ArgumentParser()
for k in ("actual_fixed_receipt","actual_cold_receipt","private_station_witness","private_parent_plan","output"):p.add_argument(k,type=Path)
a=p.parse_args();sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
R=json.loads(a.actual_fixed_receipt.read_text());C=json.loads(a.actual_cold_receipt.read_text());W=json.loads(a.private_station_witness.read_text());P=json.loads(a.private_parent_plan.read_text())
assert R["fixed_source_sha256"]==C["fixed_source_sha256"]=="50e2dba827b27854ee26c596d7c21e7b17fcd7fe34f193a2c118b065ce332ce3"and sha(a.private_station_witness)==R["private_actual_station_witness_sha256"]==C["private_station_witness_sha256"]=="87e3b454ecc9d2d97553c3242c072337d09a3aa1630518cec7adb95dedd929e8"and sha(a.private_parent_plan)==R["raw_parent_metadata_plan_sha256"]=="d12a3c70e7cf2e31d815f8298464e4eb2f4b559b43985f0b21988a6eb3d86c4c"
# Deliberate manual-design controls chosen once from exact actual source
# station metadata. Tapered ends use same near triangle, not arbitrary
# resampling. Interior far support is explicit row2 child edge topology.
T=[.65,.70,.75,.75,.75,.70,.65,.45]
MARGIN_MM=[.08,.14,.20,.25,.28,.22,.15,.06]
LIFT_MM=[.17,.18,.20,.20,.22,.20,.18,.15]
CENTER_THIRD=[.20,.25,.30,.35,.36,.32,.27,.20]
OUTER_THIRD=[.72,.18,.28,.35,.40,.30,.18,.72]
def edge(i,j):return tuple(sorted((i,j)))
def third(t,ids):return next(i for i in t["ordered_fixed_vertices"]if i not in ids)
def geometry(t,ids,t_edge,w,h,d=None):
 # Mathematical planned control point only; no Blender object/mesh.
 keys=t["ordered_fixed_vertices"];V={i:np.asarray(q)for i,q in zip(keys,t["actual_world_vertex_positions"])};n=np.cross(V[keys[1]]-V[keys[0]],V[keys[2]]-V[keys[0]]);n/=np.linalg.norm(n)
 k=third(t,ids);q=(1-t_edge)*V[ids[0]]+t_edge*V[ids[1]]
 if d is not None:
  E=V[ids[1]]-V[ids[0]];length=np.linalg.norm(E);tang=E/length;m=V[k]-q;m-=tang*np.dot(m,tang)+n*np.dot(m,n);m=-m/np.linalg.norm(m)
  assert 0<d<=min(.001,length*.5) and .00001<=h<=.0008
  rec={"kind":"MARGIN","actual_fixed_directed_edge":ids,"actual_fixed_exterior_triangle":t["fixed_triangle_id"],"actual_edge_t":t_edge,"positive_normal_lift_m":h,"margin_overhang_m":d,"actual_edge_length_mm":float(length*1000)}
  return q+n*h+m*d,n,rec
 b={ids[0]:(1-t_edge)*(1-w),ids[1]:t_edge*(1-w),k:w};weights=[float(b[i])for i in keys];assert all(1e-5<x<1-1e-5 for x in weights)and abs(sum(weights)-1)<1e-12 and .00001<=h<=.0008
 rec={"kind":"SKIN","actual_fixed_triangle_ID":t["fixed_triangle_id"],"ordered_fixed_triangle_vertices":keys,"ordered_barycentric_weights":weights,"positive_normal_lift_m":h,"explicit_support_row_edge":ids,"artist_third_vertex_weight":w}
 return q*(1-w)+V[k]*w+n*h,n,rec
sides={}
for side,v in W["sides"].items():
 stations=[];points=[];normals=[]
 for i,(st,raw) in enumerate(zip(v["actual_station_source_triangles_for_manual_review"],P["side_plans"][side]["proposed_upper_station_sectors"])):
  j=st["upper_arc_ordinal"];assert j==i+5
  near=st["actual_exterior_triangle_for_margin_and_center"];rim=st["actual_fixed_directed_margin_edge"];t=T[i];h=LIFT_MM[i]*.001;d=MARGIN_MM[i]*.001
  nq=raw["actual_two_upper_support_quads"][1]["actual_ordered_raw_vertices"];ri=raw["directed_raw_rim_edge"];ra,rb=[next(k for k in (nq[(nq.index(x)-1)%4],nq[(nq.index(x)+1)%4])if k not in ri)for x in ri]
  cand=st["actual_farther_support_triangle_candidates"];C=Counter()
  for z in cand:
   ids=z["ordered_fixed_vertices"]
   for x,y in zip(ids,ids[1:]+ids[:1]):C[edge(x,y)]+=1
  adj=defaultdict(set)
  for (x,y),n in C.items():
   if n==1:adj[x].add(y);adj[y].add(x)
  mids=adj[ra]&adj[rb];assert len(mids)==1
  mid=next(iter(mids));de=[ra,mid]if st["actual_evaluated_subedge_index"]==0 else[mid,rb];far=[z for z in cand if set(de)<=set(z["ordered_fixed_vertices"])];assert len(far)==1;far=far[0]
  A,n0,r0=geometry(near,rim,t,None,h,d);B,n1,r1=geometry(near,rim,t,CENTER_THIRD[i],h)
  taper_end=i in (0,7);outer=near if taper_end else far;ed=rim if taper_end else de
  C0,n2,r2=geometry(outer,ed,t,OUTER_THIRD[i],h)
  points.extend((A,B,C0));normals.extend((n0,n1,n2));stations.append({"actual_upper_arc_ordinal":j,"actual_margin_edge":rim,"actual_center_triangle":near["fixed_triangle_id"],"actual_far_triangle_from_explicit_same_sector_row2_child_edge":far["fixed_triangle_id"],"actual_far_directed_child_edge":de,"far_triangle_used_for_outer_anchor":not taper_end,"outer_taper_near_triangle_exception":taper_end,"margin":r0,"center":r1,"outer":r2,"planned_3d_rail_width_mm":float(np.linalg.norm(C0-A)*1000),"planned_margin_center_width_mm":float(np.linalg.norm(B-A)*1000),"planned_center_outer_width_mm":float(np.linalg.norm(C0-B)*1000)})
 V=np.asarray(points);N=np.asarray(normals);F=[(i*3+j,(i+1)*3+j,(i+1)*3+j+1,i*3+j+1)for i in range(7)for j in range(2)]
 # Planned connectivity orientation only; actual source tessellation must
 # be independently reviewed, no claims of contact or geometry pass.
 if side=="R":F=[tuple(reversed(f))for f in F]
 dots=[];areas=[]
 for f in F:
  for x,y,z in ((f[0],f[1],f[2]),(f[0],f[2],f[3])):
   n=np.cross(V[y]-V[x],V[z]-V[x]);areas.append(float(np.linalg.norm(n)*.5))
   avg=N[x]+N[y]+N[z];dots.append(float(n@avg/(np.linalg.norm(n)*np.linalg.norm(avg))))
 sides[side]={"explicit_stations":stations,"planned_winding":"station-forward, transverse margin-to-outer"if side=="L"else"reverse same station connectivity for opposite side","planned_vertex_count":24,"planned_quad_count":14,"planned_min_fan_area_m2":min(areas),"planned_min_fan_support_normal_dot":min(dots),"planned_min_max_rail_width_mm":[min(q["planned_3d_rail_width_mm"]for q in stations),max(q["planned_3d_rail_width_mm"]for q in stations)],"actual_geometry_material_contact_verified":False}
doc={"kind":"primary02_actual_fixed_source_explicit_artist_station_control_plan_only","exact_fixed_skin_source_sha256":R["fixed_source_sha256"],"exact_actual_source_receipt_sha256":sha(a.actual_fixed_receipt),"exact_cold_source_receipt_sha256":sha(a.actual_cold_receipt),"private_actual_station_witness_sha256":sha(a.private_station_witness),"prior_raw_parent_plan_sha256":sha(a.private_parent_plan),"same_fixed_actual_skin_no_changes":True,"artist_direction":"crest to temporal, narrow tips, controlled wider mid-upper, no whole-eye/medial seam","sides":sides,"no_actual_mesh_geometry_created":True,"no_actual_alpha_or_contact_proof":True,"art_or_native_accepted":False}
assert not a.output.exists();a.output.write_text(json.dumps(doc,indent=2))
for s,q in sides.items():print(s,q["planned_min_max_rail_width_mm"],q["planned_min_fan_area_m2"],q["planned_min_fan_support_normal_dot"],[x["actual_far_triangle_from_explicit_same_sector_row2_child_edge"]for x in q["explicit_stations"]])
