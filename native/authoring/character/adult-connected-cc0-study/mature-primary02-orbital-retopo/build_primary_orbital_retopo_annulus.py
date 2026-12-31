"""Explicit new connected orbital skin replacement, not old orbit scaling.
Actual Primary01 shared broad boundary; new artist-shaped upper/lower lid
curves, smooth transfinite cheek/temple strips, shallow lid margin and
closed posterior socket. Exact outside source geometry preserved later in
Blender, no sphere/eye patch yet, no native signature, no user image.
"""
import argparse,json,hashlib,math
from pathlib import Path
from collections import Counter,defaultdict
import numpy as np
def need(ok,msg):
 if not ok:raise ValueError(msg)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
ap=argparse.ArgumentParser()
for k in ("graph","primary_delta","primary_receipt","boundary_selection","output"):ap.add_argument(k,type=Path)
a=ap.parse_args();a.output.mkdir(exist_ok=False)
g=json.loads(a.graph.read_text());d=json.loads(a.primary_delta.read_text());r=json.loads(a.primary_receipt.read_text());s=json.loads(a.boundary_selection.read_text())
need(g["body_topology_sha256"]==d["body_topology_sha256"]==s["source_topology_sha256"] and sha(a.primary_delta)==r["primary_delta_sha256"],"Exact primary source and boundary selection required")
V=np.asarray(g["vertices"],dtype=np.float64)+np.asarray(d["body_combined_displacement"],dtype=np.float64);F=g["faces"];N=len(V);edgefaces=defaultdict(list)
for i,q in enumerate(F):
 for x,y in zip(q,q[1:]+q[:1]):edgefaces[tuple(sorted((x,y)))].append(i)
PARAM={"inner_canthus_xz_mm":[-19.5,-3.4],"outer_canthus_xz_mm":[19.5,.4],"upper_lid_bezier_controls_xz_mm":[[-13.6,14.0],[11.0,14.8]],"lower_lid_bezier_controls_xz_mm":[[-13.4,-12.4],[11.0,-10.4]],"exterior_strip_fraction":[.20,.62,.86,1.0],"first_shared_boundary_normal_offset_mm":1.05,"outer_rim_support_offset_mm":2.0,"inner_rim_support_offset_mm":.8,"rim_recess_into_smooth_boundary_plane_mm":.7,"inner_margin_depth_mm":2.0,"cavity_wide_depth_mm":7.5,"cavity_taper_depth_mm":15.0,"cavity_posterior_depth_mm":22.5,"method":"explicit upper/lower cubic artist contour; 34 shared source vertices, new independently drawn lid/transition quad strips; source outer facial depth plane fitted only as broad support, explicit smooth Hermite-like seam residual, real posterior cavity rings and cap; no old socket vertex scaling/binding"}
def Bezier(p0,c1,c2,p1,t):
 t=np.asarray(t)[:,None];return (1-t)**3*p0+3*(1-t)**2*t*c1+3*(1-t)*t*t*c2+t**3*p1
def paths(row,inner,outer,pts):
 i=row.index(inner);q=row[i:]+row[:i];j=q.index(outer);p1=q[:j+1];p2=[q[0]]+q[:j-1:-1];lookup={x:v for x,v in zip(row,pts)}
 need(p1[0]==p2[0]==inner and p1[-1]==p2[-1]==outer and len(p1)+len(p2)==len(row)+2,"Explicit seam paths wrong")
 return (p1,p2)if np.mean([lookup[i][2]for i in p1])>np.mean([lookup[i][2]for i in p2])else(p2,p1)
def depthA(x,z):
 x=np.asarray(x)/30.;z=np.asarray(z)/20.;return np.stack([np.ones_like(x),x,z,x*x,x*z,z*z],axis=-1)
def normals_tri(x):return np.cross(x[:,1]-x[:,0],x[:,2]-x[:,0])
removed=set();all_old_region=set();patches={};all_new=[];faces=[]
for side,b in s["sides"].items():
 source_faces=set(b["source_face_ids"]);row=b["directed_shared_boundary"];side_sign=1 if side=="L"else -1
 need(len(source_faces)==374 and len(row)==34 and len(set(row))==34 and not removed&source_faces,"Unexpected selected source boundary/overlap")
 region_ids={i for j in source_faces for i in F[j]};need(not all_old_region&region_ids,"Bilateral source region vertex overlap")
 removed|=source_faces;all_old_region|=region_ids
 # Exact shared directed boundary: existing outside face opposite winding.
 directed={}
 for j in source_faces:
  f=F[j]
  for x,y in zip(f,f[1:]+f[:1]):
   incident=edgefaces[tuple(sorted((x,y)))];need(len(incident)==2,"Source body not closed edge manifold")
   if sum(k in source_faces for k in incident)==1:directed[x]=y
 need(set(directed)==set(row) and all(directed[x]==y for x,y in zip(row,row[1:]+row[:1])),"Exact shared source seam differs")
 c=np.asarray(d["new_eyes_reference_centers"][side]);O=(V[row]-c)*1000;O[:,0]*=side_sign
 upper,lower=paths(row,b["seam_inner_alignment"],b["seam_outer_alignment"],O)
 ind={x:i for i,x in enumerate(row)}
 # Artist curves independent of old clinical rim. Explicit source seam
 # vertex correspondence uses actual projected edge arclength separately
 # along upper and lower paths; no radial deformer or spherical mapping.
 contour={}
 p0=np.asarray(PARAM["inner_canthus_xz_mm"]);p1=np.asarray(PARAM["outer_canthus_xz_mm"])
 for path,controls in ((upper,PARAM["upper_lid_bezier_controls_xz_mm"]),(lower,PARAM["lower_lid_bezier_controls_xz_mm"])):
  q=O[[ind[i]for i in path]][:,[0,2]];length=np.r_[0,np.cumsum(np.linalg.norm(np.diff(q,axis=0),axis=1))];t=length/length[-1]
  pts=Bezier(p0,np.array(controls[0]),np.array(controls[1]),p1,t)
  for i,x in zip(path,pts):
   if i in contour:need(np.linalg.norm(contour[i]-x)<1e-9,"Artist canthus agreement failed")
   contour[i]=x
 R=np.asarray([contour[i]for i in row]);fit=np.linalg.lstsq(depthA(O[:,0],O[:,2]),O[:,1],rcond=None)[0];fit_outer=depthA(O[:,0],O[:,2])@fit;res=O[:,1]-fit_outer
 # Face depth smoothly connects to actual retained outer boundary with
 # fading source seam residual. New aperture is slightly recessed rather
 # than an artificial raised ring. Actual old skin inside cut is discarded.
 rim_depth=depthA(R[:,0],R[:,1])@fit+PARAM["rim_recess_into_smooth_boundary_plane_mm"]
 # Exact first shared boundary normal-inset support and separately
 # constructed artist-rim offset supports. Both original invalid linear
 # interpolations crossed the medial irregular seam; the intervening region
 # is now genuinely re-topologized with a constrained annular zipper.
 X=O[:,[0,2]]
 def offset(X,distance):
  signed=.5*float(np.sum(X[:,0]*np.roll(X[:,1],-1)-X[:,1]*np.roll(X[:,0],-1)))
  orientation=np.sign(signed);need(orientation!=0,"Projected contour orientation undefined")
  prev=X-np.roll(X,1,axis=0);nxt=np.roll(X,-1,axis=0)-X;prev/=np.linalg.norm(prev,axis=1)[:,None];nxt/=np.linalg.norm(nxt,axis=1)[:,None]
  n0=np.c_[-prev[:,1],prev[:,0]]*orientation;n1=np.c_[-nxt[:,1],nxt[:,0]]*orientation;denom=1+np.sum(n0*n1,axis=1);need(np.all(denom>.15),"Actual contour needs authored corner topology")
  return X+distance*(n0+n1)/denom[:,None]
 inset=offset(X,PARAM["first_shared_boundary_normal_offset_mm"])
 outer_support=offset(R,-PARAM["outer_rim_support_offset_mm"]);inner_support=offset(R,-PARAM["inner_rim_support_offset_mm"])
 ring_rows=[]
 for xz,t in zip((inset,outer_support,inner_support,R),PARAM["exterior_strip_fraction"]):
  y=depthA(xz[:,0],xz[:,1])@fit+res*(1-t)**2+PARAM["rim_recess_into_smooth_boundary_plane_mm"]*(t*t)
  ring_rows.append(np.c_[xz[:,0],y,xz[:,1]])
 # True inner margin and posterior support; all new rows follow explicit
 # artist contour, depth into closed socket. The cavity widens slightly just
 # behind the aperture then tapers to a posterior enclosure. Neither old
 # clinical ring nor old spherical globe is used. Smooth topological loft.
 center_xz=np.array([0.,-1.5]);dr=R-center_xz
 for expansion,depth in ((1.015,PARAM["inner_margin_depth_mm"]),(1.025,PARAM["cavity_wide_depth_mm"]),(.60,PARAM["cavity_taper_depth_mm"]),(.24,PARAM["cavity_posterior_depth_mm"])):
  xz=center_xz+dr*expansion;y=rim_depth+depth
  ring_rows.append(np.c_[xz[:,0],y,xz[:,1]])
 # Each row has 34 vertices matching true broad boundary; retained vertices
 # are reused by index, no duplicate seam or implicit weld. Interior back
 # closure has explicit triangle hub (not in visible lid/cheek).
 base_index=N+len(all_new);rows_ids=[];new_positions=[]
 for q in ring_rows:
  q=q.copy();q[:,0]*=side_sign;q=q*.001+c
  ids=list(range(N+len(all_new),N+len(all_new)+len(q)));rows_ids.append(ids);all_new+=list(q);new_positions.extend(q)
 hub=np.array([center_xz[0]*side_sign,float(np.mean(rim_depth)+PARAM["cavity_posterior_depth_mm"]+1.5),center_xz[1]])*.001+c;hubid=N+len(all_new);all_new.append(hub);new_positions.append(hub)
 # True constrained planar annulus between actual outer support and
 # artist inner support. Dynamic zipper uses only valid positive-oriented
 # triangles/quads, visible connectors inside annulus and no edge crossing.
 # This changes face correspondence at irregular medial seam rather than
 # shifting arbitrary coordinates to pass.
 def cross(a,b,c):return float((b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]))
 def inside(q,X):
  x,y=q;yes=False
  for a,b in zip(X,np.roll(X,-1,axis=0)):
   if (a[1]>y)!=(b[1]>y) and x<(b[0]-a[0])*(y-a[1])/(b[1]-a[1])+a[0]:yes=not yes
  return yes
 def intersects(a,b,c,d):
  return cross(a,b,c)*cross(a,b,d)<-1e-12 and cross(c,d,a)*cross(c,d,b)<-1e-12
 def connected_zip(A,B,ida,idb,start):
  A=np.roll(A,-start,axis=0);B=np.roll(B,-start,axis=0);ida=ida[start:]+ida[:start];idb=idb[start:]+idb[:start];n=len(A);m=len(B)
  keep_sign=np.sign(sum(cross(np.zeros(2),x,y)for x,y in zip(A,np.roll(A,-1,axis=0))))
  need(all(inside(x,A)for x in B)and not any(intersects(a,b,c,d)for a,b in zip(A,np.roll(A,-1,axis=0))for c,d in zip(B,np.roll(B,-1,axis=0))),"Artist support contour crosses actual outer inset")
  def connector(i,j):
   x=A[i%n];y=B[j%m]
   if np.linalg.norm(x-y)<.03:return False
   for t in (.1,.35,.65,.9):
    q=x+(y-x)*t
    if not inside(q,A)or inside(q,B):return False
   for z,w in zip(A,np.roll(A,-1,axis=0)):
    if intersects(x,y,z,w):return False
   for z,w in zip(B,np.roll(B,-1,axis=0)):
    if intersects(x,y,z,w):return False
   return True
  conn={(i,j):connector(i,j)for i in range(n)for j in range(m)}
  need(conn[(0,0)],"Explicit temporal canthus opening connector invalid")
  def ok(i,j):return conn[(i%n,j%m)]
  def tr(a,b,c):
   ar=keep_sign*cross(a,b,c)
   if ar<=1e-5:return None
   return (np.dot(a-b,a-b)+np.dot(b-c,b-c)+np.dot(c-a,c-a))/ar
  DP={(0,0):(0.,[])}
  for i in range(n+1):
   for j in range(m+1):
    if (i,j)not in DP:continue
    co,fs=DP[i,j];x=A[i%n];y=B[j%m]
    def step(i2,j2,quad,cost):
     if cost is None or not ok(i2,j2):return
     z=co+cost
     if (i2,j2)not in DP or z<DP[i2,j2][0]:DP[i2,j2]=(z,fs+[quad])
    if i<n:
     x2=A[(i+1)%n];cost=tr(x,x2,y);step(i+1,j,[ida[i%n],ida[(i+1)%n],idb[j%m]],None if cost is None else cost+1.8)
    if j<m:
     y2=B[(j+1)%m];cost=tr(x,y2,y);step(i,j+1,[ida[i%n],idb[(j+1)%m],idb[j%m]],None if cost is None else cost+1.8)
    if i<n and j<m and ok(i,j+1)and ok(i+1,j):
     x2=A[(i+1)%n];y2=B[(j+1)%m];q0=tr(x,x2,y2);q1=tr(x,y2,y)
     if q0 is not None and q1 is not None:step(i+1,j+1,[ida[i%n],ida[(i+1)%n],idb[(j+1)%m],idb[j%m]],q0+q1+.15)
  need((n,m)in DP,"No positively oriented connected annular zipper for actual seam")
  return DP[n,m][1]
 strip_faces=[];prev=row;exterior=[]
 for ringj,ids in enumerate(rows_ids):
  if ringj==1:
   z=connected_zip(inset,outer_support,prev,ids,ind[b["seam_outer_alignment"]])
  else:
   z=[]
   for j,i in enumerate(prev):
    k=(j+1)%len(prev);z.append([i,prev[k],ids[k],ids[j]])
  strip_faces.extend(z)
  if ringj<len(PARAM["exterior_strip_fraction"]):exterior.extend(z)
  prev=ids
 strip_faces.extend([[prev[j],prev[(j+1)%len(prev)],hubid]for j in range(len(prev))])
 faces.extend(strip_faces)
 # Geometric projection on exterior skin newly constructed only: every
 # quad triangle must maintain same projected orientation as actual outer
 # boundary. Do not classify posterior cavity using exterior planar signs.
 W=np.vstack((V,np.asarray(all_new)))
 tri=np.asarray([[q[0],q[i],q[i+1]]for q in exterior for i in range(1,len(q)-1)],dtype=int);H=W[tri];n=normals_tri(H);frontdot=-n[:,1];area=np.linalg.norm(n,axis=1)*.5
 # A true source skin exterior should face outward/global camera -Y.
 # This also catches annular correspondence folds, not source basis normal.
 bad=int((frontdot<=0).sum());
 patches[side]={"source_removed_faces":len(source_faces),"shared_boundary_vertices":len(row),"upper_seam_path_vertices":len(upper),"lower_seam_path_vertices":len(lower),"new_vertices":len(new_positions),"new_faces":len(strip_faces),"new_exterior_skin_quads":sum(len(q)==4 for q in exterior),"new_exterior_transition_triangles":sum(len(q)==3 for q in exterior),"new_rim_vertex_ids":rows_ids[len(PARAM["exterior_strip_fraction"])-1],"new_rim_width_height_mm":[float(np.ptp(R[:,0])),float(np.ptp(R[:,1]))],"shared_boundary_depth_fit_rms_mm":float(np.sqrt(np.mean(res**2))),"shared_boundary_depth_fit_max_abs_mm":float(np.max(abs(res))),"new_exterior_raw_triangles":len(tri),"new_exterior_min_area_m2":float(area.min()),"new_exterior_non_front_facing_triangles":bad,"new_exterior_min_front_normal_dot":float((frontdot/np.maximum(np.linalg.norm(n,axis=1),1e-20)).min()),"new_rim_position_digest":digest([list(W[i])for i in rows_ids[len(PARAM["exterior_strip_fraction"])-1]])}
# Prove exact topological closure using source retained faces and new
# explicit shared seams: zero boundary and inconsistent directed edges.
kept=[q for i,q in enumerate(F)if i not in removed];allF=kept+faces;used={i for q in allF for i in q};removed_vertices=sorted(set(range(N))-used)
edge_count=Counter();direct=Counter()
for q in allF:
 need(len(set(q))==len(q),"Repeated vertex in new topology")
 for x,y in zip(q,q[1:]+q[:1]):edge_count[tuple(sorted((x,y)))]+=1;direct[x,y]+=1
bad_edges=[e for e,n in edge_count.items()if n!=2 or direct[e[0],e[1]]!=1 or direct[e[1],e[0]]!=1]
W=np.vstack((V,np.asarray(all_new)));tri_new=np.asarray([[q[0],q[i],q[i+1]]for q in faces for i in range(1,len(q)-1)],dtype=int);area=np.linalg.norm(normals_tri(W[tri_new]),axis=1)*.5
doc={"kind":"actual_primary01_explicit_orbital_skin_retopology_constrained_annulus_source_design","source_sha256":g["source_sha256"],"primary_delta_sha256":sha(a.primary_delta),"boundary_selection_sha256":sha(a.boundary_selection),"parameters":PARAM,"patches":patches,"retained_source_faces":len(kept),"removed_source_faces":len(removed),"removed_interior_source_vertices":len(removed_vertices),"new_patch_vertices":len(all_new),"new_patch_faces":len(faces),"new_total_used_vertices":len(used),"new_total_faces":len(allF),"new_total_bad_boundary_or_direction_edges":len(bad_edges),"new_patch_raw_triangles":len(tri_new),"new_patch_min_triangle_area_m2":float(area.min()),"new_patch_zero_area_triangles":int((area<=1e-12).sum()),"all_new_exterior_front_facing":all(v["new_exterior_non_front_facing_triangles"]==0 for v in patches.values()),"blender_actual_source_and_contact_pending":True,"art_accepted":False,"runtime_accepted":False}
recipe={"primary_delta_sha256":sha(a.primary_delta),"boundary_selection_sha256":sha(a.boundary_selection),"old_source_topology_sha256":g["body_topology_sha256"],"old_source_vertex_count":N,"removed_source_face_ids":sorted(removed),"removed_source_interior_vertex_ids":removed_vertices,"new_vertices":[list(v)for v in all_new],"new_faces":faces,"new_rim_ids":{s:p["new_rim_vertex_ids"]for s,p in patches.items()},"source_new_face_owner":["L"for _ in range(patches["L"]["new_faces"])]+["R"for _ in range(patches["R"]["new_faces"])]}
(a.output/"private-replacement-patch-recipe.json").write_text(json.dumps(recipe,separators=(",",":")));doc["private_recipe_sha256"]=sha(a.output/"private-replacement-patch-recipe.json");(a.output/"receipt.json").write_text(json.dumps(doc,indent=2));print(json.dumps(doc,indent=2))
