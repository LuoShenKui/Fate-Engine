"""One structural correction to exact rejected primary02. Actual outer edge
face tangent constraints and piecewise-linear gradient continuity over fixed
projected annulus, not per-index fading. Preserve shared outer seam and actual
artist aperture xyz. Regularize deep posterior cap topology sampling only.
No private guide pixels or fallback body; all geometry requires pinned source.
"""
import argparse,json,hashlib
from pathlib import Path
from collections import defaultdict,Counter
import numpy as np
from scipy.linalg import lstsq
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,s):
 if not ok:raise ValueError(s)
ap=argparse.ArgumentParser()
for k in ("graph","primary_delta","selection","recipe","solve_receipt","actual_receipt","orientation_receipt","out"):ap.add_argument(k,type=Path)
a=ap.parse_args();a.out.mkdir(exist_ok=False)
G=json.loads(a.graph.read_text());D=json.loads(a.primary_delta.read_text());S=json.loads(a.selection.read_text());R=json.loads(a.recipe.read_text());Q=json.loads(a.solve_receipt.read_text());A=json.loads(a.actual_receipt.read_text());O=json.loads(a.orientation_receipt.read_text())
need(sha(a.recipe)==A["replacement_recipe_sha256"]==Q["private_recipe_sha256"] and sha(a.primary_delta)==R["primary_delta_sha256"] and sha(a.selection)==R["boundary_selection_sha256"] and O["source_sha256"]==A["candidate_source_sha256"] and O["negative_child_count"]==2,"Exact rejected source required")
V=(np.asarray(G["vertices"])+np.asarray(D["body_combined_displacement"]))*1000;F=G["faces"];W=np.vstack([V,np.asarray(R["new_vertices"])*1000]);orig=W.copy();N=len(V);base_count=len(F);remove=set(R["removed_source_face_ids"]);P=R["new_faces"];source_edges=defaultdict(list)
for j,p in enumerate(F):
 if j not in remove:
  for x,y in zip(p,p[1:]+p[:1]):source_edges[tuple(sorted((x,y)))].append(j)
def grad(tr,W):
 xz=W[tr][:,[0,2]];Q=np.column_stack([np.ones(3),xz-xz[0]]);return np.linalg.inv(Q)[1:] # slope coefficient
def fan(q):return [[q[0],q[j],q[j+1]]for j in range(1,len(q)-1)]
def face_normal(q,W):
 return sum((np.cross(W[t[1]]-W[t[0]],W[t[2]]-W[t[0]])for t in fan(q)),np.zeros(3))
def gvalue(tr,W):return grad(tr,W)@W[tr,1]
def edge(a,b):return tuple(sorted((a,b)))
def stats(v):return {"mean":float(np.mean(v)),"p95":float(np.percentile(v,95)),"max":float(np.max(v))}
counts={};offset=0
for side in ("L","R"):
 p=Q["patches"][side];n=p["new_faces"];k=p["new_exterior_skin_quads"]+p["new_exterior_transition_triangles"];ext=P[offset:offset+k];local=P[offset:offset+n];offset+=n
 boundary=S["sides"][side]["directed_shared_boundary"];rim=R["new_rim_ids"][side];start=min(min(q)for q in local if min(q)>=N);# actual new rows begin immediately after old source
 if side=="L":start=N
 else:start=N+Q["patches"]["L"]["new_vertices"]
 rows=[list(range(start+34*i,start+34*(i+1)))for i in range(8)];hub=start+272
 need(rows[3]==rim and set(range(start,start+273))<={x for q in local for x in q},"Exact posterior/exterior row lineage")
 unknown=sorted({x for q in ext for x in q}-set(boundary)-set(rim));need(set(unknown)==set(sum(rows[:3],[])),"Explicit three free exterior support rows")
 ii={x:i for i,x in enumerate(unknown)};T=[t for q in ext for t in fan(q)];gradT=[grad(t,W)for t in T]
 E=defaultdict(list)
 for j,t in enumerate(T):
  for x,y in zip(t,t[1:]+t[:1]):E[edge(x,y)].append(j)
 # Physical triangle gradient vectors continuous across shared edges.
 # Pair residuals weighted by edge length divided by local triangle
 # widths, approximating integral of curvature across the annular sheet.
 lhs=[];rhs=[];before=[];boundary_before=[];items=[];boundary_items=[]
 def linear(coeff,goal,w):
  b=goal.copy();mat=np.zeros((2,len(unknown)))
  for v,c in coeff.items():
   if v in ii:mat[:,ii[v]]+=c
   else:b-=c*W[v,1]
  lhs.extend(mat*w);rhs.extend(b*w)
 for e,incident in E.items():
  length=np.linalg.norm(W[e[0],[0,2]]-W[e[1],[0,2]])
  if len(incident)==2:
   j,h=incident;co=defaultdict(lambda:np.zeros(2))
   for v,c in zip(T[j],gradT[j].T):co[v]+=c
   for v,c in zip(T[h],gradT[h].T):co[v]-=c
   # Avoid overemphasizing sliver triangle gradients solely due tiny edge.
   w=np.sqrt(max(length,.10));linear(co,np.zeros(2),w);items.append((j,h));before.append(np.linalg.norm(gvalue(T[j],W)-gvalue(T[h],W)))
  elif len(incident)==1 and set(e)<=set(boundary):
   j=incident[0];owner=source_edges[e];need(len(owner)==1,"Shared source exterior face ambiguous")
   fn=face_normal(F[owner[0]],W);need(abs(fn[1])>1e-7,"Source boundary face not projectable")
   tangent=-fn[[0,2]]/fn[1]
   # Actual retained adjacent source face normal, no private reference fit;
   # exact source derivative constrained on this physical edge.
   co={v:c for v,c in zip(T[j],gradT[j].T)};w=3.*np.sqrt(max(length,.10));linear(co,tangent,w);boundary_items.append((j,tangent));boundary_before.append(np.linalg.norm(gvalue(T[j],W)-tangent))
 need(len(boundary_items)==34,"Actual shared exterior derivative edge count")
 x,res,rank,_=lstsq(np.asarray(lhs),np.asarray(rhs),lapack_driver='gelsy');need(rank==len(unknown)and np.isfinite(x).all(),"Actual tangent system rank deficient");W[unknown,1]=x
 after=[np.linalg.norm(gvalue(T[j],W)-gvalue(T[h],W))for j,h in items];boundary_after=[np.linalg.norm(gvalue(T[j],W)-t)for j,t in boundary_items]
 # The two actual child inversions belonged to bilateral deep posterior
 # cap triangles, where irregular rim arc sampling created adjacent
 # minuscule edge and giant spoke. Keep broad intermediate cavity row,
 # resample the last two posterior contours with monotonic even angular
 # placement, planar positive ellipse and flat cap. No eyelid geometry
 # or exterior support adjusted here.
 deep_ids=rows[6]+rows[7]+[hub];need(any(set(d["recipe_face_vertex_ids"])<=set(rows[7]+[hub])for d in O["defects"]),"Expected actual negative belongs to deep cap")
 sx=1 if side=="L"else -1;center=np.asarray(D["new_eyes_reference_centers"][side])*1000
 # Define ellipse phase by first existing contour point and orientation;
 # target even angular samples on same clockwise/ccw cyclic order.
 for idrow,blend in ((rows[6],.55),(rows[7],1.0)):
  old=orig[idrow];xz=old[:,[0,2]];c=np.mean(xz,axis=0);rad=.5*np.ptp(xz,axis=0);ang=np.unwrap(np.arctan2((xz[:,1]-c[1])/rad[1],(xz[:,0]-c[0])/rad[0]));sign=np.sign(np.sum(np.diff(ang)))
  regular=ang[0]+sign*np.arange(34)*2*np.pi/34
  theta=ang*(1-blend)+regular*blend
  W[idrow,0]=c[0]+rad[0]*np.cos(theta);W[idrow,2]=c[1]+rad[1]*np.sin(theta)
  # Depth follows the same old physical anterior/posterior tilt but
  # posterior closure flattened to one coherent cap plane.
  z=np.column_stack([np.ones(34),xz-c]);coeff=np.linalg.lstsq(z,old[:,1],rcond=None)[0]
  W[idrow,1]=np.column_stack([np.ones(34),W[idrow][:,[0,2]]-c])@coeff
 W[hub,[0,2]]=np.mean(W[rows[7]][:,[0,2]],axis=0);W[hub,1]=np.mean(W[rows[7],1])+1.5
 # Exact new exterior artist contours and old retained source fixed.
 need(np.array_equal(W[boundary],orig[boundary])and np.array_equal(W[rim],orig[rim]),"Fixed artist contour changed")
 outerdots=[]
 for t in T:
  no=face_normal(t,W);outerdots.append(-no[1]/np.linalg.norm(no))
 newcap_edges=[np.linalg.norm(W[rows[7][j]]-W[rows[7][(j+1)%34]])for j in range(34)];oldcap_edges=[np.linalg.norm(orig[rows[7][j]]-orig[rows[7][(j+1)%34]])for j in range(34)]
 counts[side]={"retained_tangent_constraints":len(boundary_items),"actual_internal_gradient_edges":len(items),"unknown_exterior_depth_vertices":len(unknown),"gradient_jump_before":stats(before),"gradient_jump_after":stats(after),"boundary_gradient_error_before":stats(boundary_before),"boundary_gradient_error_after":stats(boundary_after),"max_exterior_depth_change_mm":float(np.max(abs(W[unknown,1]-orig[unknown,1]))),"minimum_raw_exterior_front_dot":min(outerdots),"old_cap_min_edge_mm":min(oldcap_edges),"new_cap_min_edge_mm":min(newcap_edges),"new_cap_max_edge_mm":max(newcap_edges),"rear_source_depth_max_change_mm":float(np.max(np.linalg.norm(W[deep_ids]-orig[deep_ids],axis=1)))}
 need(min(outerdots)>0,"New exterior projection fold")
need(np.array_equal(W[:N],orig[:N]),"Retained source vertices changed")
newtri=[t for q in P for t in fan(q)];area=np.array([np.linalg.norm(face_normal(t,W))*.5*1e-6 for t in newtri]);need(min(area)>1e-12,"New source triangle degenerate")
R["new_vertices"]=(W[N:]/1000).tolist()
Q["kind"]="actual_primary02_structural_tangent_continuity_and_posterior_cap_sampling_correction"
Q["prior_recipe_sha256"]=sha(a.recipe);Q["prior_actual_source_sha256"]=A["candidate_source_sha256"];Q["prior_actual_orientation_failure_sha256"]=sha(a.orientation_receipt);Q["structural_correction"]=counts;Q["new_patch_min_triangle_area_m2"]=float(min(area));Q["new_patch_zero_area_triangles"]=int(sum(area<=1e-12));Q["art_accepted"]=False;Q["runtime_accepted"]=False
(a.out/"private-replacement-patch-recipe.json").write_text(json.dumps(R,separators=(",",":")));Q["private_recipe_sha256"]=sha(a.out/"private-replacement-patch-recipe.json");(a.out/"receipt.json").write_text(json.dumps(Q,indent=2));print(json.dumps(counts,indent=2))
