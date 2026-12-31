"""One artist-directed explicit connected face style sketch on graph02.
Actual anatomical graph cuts / mouth topology + landmarks; broad biharmonic
support, no radial nose/lip patches, no private image pixel fit, no signing.
"""
import argparse,json,hashlib
from pathlib import Path
from collections import defaultdict,Counter
import numpy as np
import scipy.sparse as sp
from scipy.sparse.csgraph import dijkstra
from scipy.sparse.linalg import spsolve
def need(ok,msg):
 if not ok:raise ValueError(msg)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
ap=argparse.ArgumentParser()
for a in ("graph","orbital_selection","prior_delta","prior_solve_receipt","selection","output"):ap.add_argument(a,type=Path)
a=ap.parse_args();a.output.mkdir(exist_ok=False)
g=json.loads(a.graph.read_text());orb=json.loads(a.orbital_selection.read_text());dd=json.loads(a.prior_delta.read_text());prev=json.loads(a.prior_solve_receipt.read_text());s=json.loads(a.selection.read_text())
need(g["body_topology_sha256"]==orb["source_topology_sha256"]==s["source_topology_sha256"]==dd["body_topology_sha256"]==prev["body_topology_sha256"] and sha(a.prior_delta)==prev["private_displacement_sha256"] and sha(a.orbital_selection)==dd["selection_sha256"] and sha(a.graph)==dd["graph_sha256"],"Exact graph02 source/input proof mismatch")
B=np.asarray(g["vertices"],dtype=np.float64);V=B+np.asarray(dd["body_displacement"],dtype=np.float64);F=g["faces"];E=np.asarray(g["edges"],dtype=np.int64);N=len(V)
T=np.asarray([[q[0],q[j],q[j+1]]for q in F for j in range(1,len(q)-1)],dtype=np.int64)
adj=defaultdict(set);link=defaultdict(set)
for q in F:
 for j,i in enumerate(q):
  x,y=q[j-1],q[(j+1)%len(q)];adj[i]|={x,y};link[i,x].add(y);link[i,y].add(x)
def path(row,closed=False):
 need(len(set(row))==len(row)and len(row)>2,"Explicit path not simple")
 need(all(y in adj[x]for x,y in zip(row,row[1:]+(row[:1]if closed else []))),"Explicit source edge path disconnected")
def cut(row,count,regular=False):
 path(row,True)
 if regular:
  for x,i,y in zip(row[-1:]+row[:-1],row,row[1:]+row[:1]):need(len(adj[i])==4 and adj[i]-link[i,x]-{x}=={y},"Actual regular lip ring changed")
 U=set(range(N))-set(row);C=[]
 while U:
  i=U.pop();q={i};queue=[i]
  while queue:
   i=queue.pop()
   for j in U&adj[i]:U.remove(j);q.add(j);queue.append(j)
  C.append(q)
 need(sorted(map(len,C))==[count,N-count-len(row)],"Actual source cut component changed")
 return min(C,key=len)|set(row)
nose=cut(s["nasal_boundary"],s["nasal_interior_count"])
mouth=cut(s["oral_rim"],s["oral_rim_interior_count"],True)
lipcrest=cut(s["lip_crest"],s["lip_crest_interior_count"],True);lipouter=cut(s["lip_vermilion_outer"],s["lip_vermilion_outer_interior_count"],True);lipsupport=cut(s["lip_skin_support"],s["lip_skin_support_interior_count"],True)
need(mouth<lipcrest<lipouter<lipsupport and not nose&lipsupport,"Oral nested cuts or nasal disjointness changed")
protected_orbit=set()
for side,r in orb["sides"].items():
 q=cut(r["outer"],288)|set(r["broad"])
 need(not q&(nose|lipsupport|protected_orbit),"Nasal/oral region or opposite orbit overlaps actual protected eyes")
 protected_orbit|=q
PARAM={"nose_scale_xyz":[.84,.70,.94],"nose_center":[0.,-.140,1.500],"mouth_enclosure_scale_xz":[.91,.95],"mouth_enclosure_z_center":1.467,"mouth_enclosure_posterior_shift_m":.002,"lip_crest_scale_xz":[.90,.80],"lip_crest_posterior_shift_m":.0038,"lip_vermilion_outer_scale_xz":[.92,.80],"lip_vermilion_outer_posterior_shift_m":.0032,"lip_skin_soft_scale_xz":[.95,.90],"lip_skin_soft_posterior_shift_m":.0015,"lip_skin_soft_weight":.16,"neck_fixed_z_m":1.418,"rear_fixed_y_m":-.035,"domain_geodesic_radius_m":.115,"solver":"same inverse source edge length normalized graph biharmonic, exact positive affine nested nasal/oral regions, explicit bilateral jaw and profile anchors; exact prior eye exterior and rear/neck fixed"}
hard={};soft={};seed=[]
def add(i,d,k):
 need(i not in hard or np.linalg.norm(hard[i][0]-d)<1e-10,"Conflicting explicit source anchor")
 hard[i]=(np.asarray(d),k);seed.append(i)
def aff(x,center,scale):return center+(x-center)*scale
c=np.asarray(PARAM["nose_center"]);scale=np.asarray(PARAM["nose_scale_xyz"])
for i in nose:add(i,aff(V[i],c,scale)-V[i],"NasalEnclosure")
def mouth_target(i,scale,posterior):
 x=V[i].copy();x[0]*=scale[0];x[1]+=posterior;x[2]=PARAM["mouth_enclosure_z_center"]+(x[2]-PARAM["mouth_enclosure_z_center"])*scale[1]
 return x-V[i]
for i in mouth:add(i,mouth_target(i,PARAM["mouth_enclosure_scale_xz"],PARAM["mouth_enclosure_posterior_shift_m"]),"OralEnclosure")
for k,region,scale,depth in (("LipCrest",s["lip_crest"],PARAM["lip_crest_scale_xz"],PARAM["lip_crest_posterior_shift_m"]),("VermilionOuter",s["lip_vermilion_outer"],PARAM["lip_vermilion_outer_scale_xz"],PARAM["lip_vermilion_outer_posterior_shift_m"])):
 for i in region:add(i,mouth_target(i,scale,depth),k)
for i in s["lip_skin_support"]:soft[i]=(mouth_target(i,PARAM["lip_skin_soft_scale_xz"],PARAM["lip_skin_soft_posterior_shift_m"]),PARAM["lip_skin_soft_weight"]);seed.append(i)
for side in ("L","R"):
 row=s["jaw"][side];path(row)
 for i,mm in zip(row,s["jaw"]["medial_shift_mm"]):
  need((V[i,0]>0)==(side=="L"),"Jaw side ownership changed")
  add(i,np.array([-np.sign(V[i,0])*mm*.001,0.,0.]),"MandibleContour")
path(s["chin_profile"]["ids"])
for i,zmm,fmm in zip(s["chin_profile"]["ids"],s["chin_profile"]["vertical_shift_mm"],s["chin_profile"]["front_shift_mm"]):add(i,np.array([0.,-fmm*.001,zmm*.001]),"ChinProfile")
length=np.linalg.norm(V[E[:,0]]-V[E[:,1]],axis=1);need(np.all(length>1e-8),"Source graph coincident edge")
rr=np.r_[E[:,0],E[:,1]];cc=np.r_[E[:,1],E[:,0]];ddist=np.r_[length,length]
dist=sp.csr_matrix((ddist,(rr,cc)),shape=(N,N));W=sp.csr_matrix((1/ddist,(rr,cc)),shape=(N,N));L=sp.eye(N,format="csr")-sp.diags(1/np.asarray(W.sum(axis=1)).ravel())@W;Q=(L.T@L+sp.eye(N,format="csr")*1e-6).tocsr()
gd=dijkstra(dist,directed=False,indices=np.asarray(sorted(set(seed))),min_only=True)
fixedmask=(gd>=PARAM["domain_geodesic_radius_m"])|(V[:,2]<=PARAM["neck_fixed_z_m"])|(V[:,1]>=PARAM["rear_fixed_y_m"])
fixedmask[list(protected_orbit)]=True
need(not any(fixedmask[i]and np.linalg.norm(d)>1e-12 for i,(d,k)in hard.items()),"Facial anchor conflicts with protected eye/neck/rear")
for i in np.flatnonzero(fixedmask):add(int(i),np.zeros(3),"ProtectedEyeNeckRearFar")
fixed=np.asarray(sorted(hard),dtype=int);unknown=np.asarray([i for i in range(N)if i not in hard],dtype=int)
D=np.zeros_like(V)
for i,(d,_)in hard.items():D[i]=d
sw=np.zeros(N);st=np.zeros_like(V)
for i,(v,w) in soft.items():
 if i in hard:continue
 sw[i]=w;st[i]=v*w
A=Q[unknown][:,unknown]+sp.diags(sw[unknown]);rhs=st[unknown]-Q[unknown][:,fixed]@D[fixed]
for k in range(3):D[unknown,k]=spsolve(A,rhs[:,k])
need(np.isfinite(D).all() and np.all(D[fixedmask]==0),"Protected source geometry changed")
Y=V+D;region=np.any(np.linalg.norm(D[T],axis=2)>1e-10,axis=1);t=T[region]
def tri_metrics(X,Z):
 n=np.cross(X[t[:,1]]-X[t[:,0]],X[t[:,2]]-X[t[:,0]]);q=np.cross(Z[t[:,1]]-Z[t[:,0]],Z[t[:,2]]-Z[t[:,0]]);na=np.linalg.norm(n,axis=1);qa=np.linalg.norm(q,axis=1);valid=na>1e-12;ar=np.divide(qa,na,out=np.ones_like(qa),where=valid);dot=np.divide(np.sum(n*q,axis=1),na*qa,out=np.ones_like(na),where=na*qa>1e-24)
 return {"region_triangles":len(t),"min_area_ratio":float(ar[valid].min()),"min_normal_dot":float(dot[valid].min()),"low_area":int(((ar<.1)&valid).sum()),"reversed":int(((dot<=0)&valid).sum()),"reversed_source_triangle_ids":[int(i)for i in np.flatnonzero(region)[((dot<=0)&valid)]]}
def landmark(rows):
 return {k:{"before":list(V[i]),"after":list(Y[i]),"delta_mm":list(D[i]*1000)}for k,i in rows.items()}
doc={"kind":"actual_graph02_connected_face_style_sketch_solve","source_sha256":g["source_sha256"],"body_topology_sha256":g["body_topology_sha256"],"selection_sha256":sha(a.selection),"prior_delta_sha256":sha(a.prior_delta),"prior_solve_receipt_sha256":sha(a.prior_solve_receipt),"parameters":PARAM,"nasal_cut_vertices":len(nose),"oral_rim_cut_vertices":len(mouth),"protected_orbit_vertices":len(protected_orbit),"exact_protected_total":int(fixedmask.sum()),"changed_additive_vertices":int((np.linalg.norm(D,axis=1)>1e-8).sum()),"max_additive_delta_mm":float(np.linalg.norm(D,axis=1).max()*1000),"hard_anchor_categories":dict(Counter(k for v,k in hard.values())),"nose_profile":landmark(s["nose_profile_landmarks"]),"mouth_profile":landmark(s["mouth_profile_landmarks"]),"actual_relative_to_graph02_raw_end":tri_metrics(V,Y),"actual_relative_to_graph02_raw_half":tri_metrics(V,V+D*.5),"actual_relative_to_adult_basis_raw_end":tri_metrics(B,Y),"blender_geometry_contact_pending":True,"art_accepted":False,"runtime_accepted":False}
delta={"source_sha256":g["source_sha256"],"body_topology_sha256":g["body_topology_sha256"],"selection_sha256":sha(a.selection),"prior_delta_sha256":sha(a.prior_delta),"style":PARAM,"body_relative_displacement":[list(x)for x in D],"body_combined_displacement":[list(x)for x in Y-B],"protected_eye_neck_rear_vertex_ids_sha256":digest(list(map(int,np.flatnonzero(fixedmask))))}
(a.output/"private-style-displacement.json").write_text(json.dumps(delta,separators=(",",":")));doc["style_delta_sha256"]=sha(a.output/"private-style-displacement.json");(a.output/"receipt.json").write_text(json.dumps(doc,indent=2));print(json.dumps(doc,indent=2))
