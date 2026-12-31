"""Distinct expressive oral-rim smile, exact FaceStyle01 identity untouched.
Actual mouth topology enclosure, coherent differentiable positive shear in
actual local x, small explicit bilateral cheek support. No eye geometry edit.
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
for k in ("graph","orbital_selection","style_selection","style_delta","style_receipt","smile_selection","output"):ap.add_argument(k,type=Path)
a=ap.parse_args();a.output.mkdir(exist_ok=False)
g=json.loads(a.graph.read_text());o=json.loads(a.orbital_selection.read_text());s=json.loads(a.style_selection.read_text());D=json.loads(a.style_delta.read_text());r=json.loads(a.style_receipt.read_text());w=json.loads(a.smile_selection.read_text())
need(g["body_topology_sha256"]==o["source_topology_sha256"]==s["source_topology_sha256"]==D["body_topology_sha256"]==w["source_topology_sha256"] and sha(a.style_delta)==r["style_delta_sha256"] and sha(a.style_selection)==D["selection_sha256"],"Exact style01 identity source proof mismatch")
B=np.asarray(g["vertices"],dtype=np.float64);V=B+np.asarray(D["body_combined_displacement"],dtype=np.float64);E=np.asarray(g["edges"],dtype=np.int64);F=g["faces"];N=len(V)
T=np.asarray([[q[0],q[j],q[j+1]]for q in F for j in range(1,len(q)-1)],dtype=np.int64)
adj=defaultdict(set)
for a0,b0 in E:adj[int(a0)].add(int(b0));adj[int(b0)].add(int(a0))
def path(row,closed=False):
 need(len(set(row))==len(row)and all(y in adj[x]for x,y in zip(row,row[1:]+(row[:1]if closed else []))),"Actual explicit source path disconnected")
def cut(row,n):
 path(row,True);U=set(range(N))-set(row);C=[]
 while U:
  i=U.pop();q={i};queue=[i]
  while queue:
   i=queue.pop()
   for j in adj[i]&U:U.remove(j);q.add(j);queue.append(j)
  C.append(q)
 need(sorted(map(len,C))==[n,N-n-len(row)],"Actual topological enclosure changed")
 return min(C,key=len)|set(row)
mouth=cut(s["lip_vermilion_outer"],s["lip_vermilion_outer_interior_count"]);rim=set(s["oral_rim"])
need(rim<mouth and w["mouth_corner_L"] in rim and w["mouth_corner_R"] in rim and w["mouth_upper_middle"]in rim and w["mouth_lower_middle"]in rim,"Actual lip corner/rim landmarks invalid")
protect=cut(s["nasal_boundary"],s["nasal_interior_count"])
for side,x in o["sides"].items():protect|=cut(x["outer"],288)|set(x["broad"])
need(not protect&mouth,"Protected eye/nose overlaps oral enclosure")
P={"mouth_width_scale":1.045,"mouth_corner_lift_m":.00325,"mouth_corner_posterior_shift_m":.0007,"mouth_lift_width_m":w["corner_outward_reference_width_m"],"cheek_soft_weight":.16,"neck_fixed_z_m":1.418,"rear_fixed_y_m":-.035,"domain_geodesic_radius_m":.075,"method":"one C1 smooth monotonic transverse oral shear across exact enclosed cavity and visible lip loops; x scale positive; z/y shifts only depend x; explicit graph cheek line supports; preserve exact nose/eye/neck/rear"}
def transverse(p):
 t=min(1.,abs(p[0])/P["mouth_lift_width_m"]);u=t*t*(3-2*t);q=p.copy();q[0]*=P["mouth_width_scale"];q[1]+=P["mouth_corner_posterior_shift_m"]*u;q[2]+=P["mouth_corner_lift_m"]*u;return q-p
hard={i:(transverse(V[i]),"ActualOralVermilionEnclosure")for i in mouth};soft={};seed=list(mouth)
for side in ("L","R"):
 row=w["cheek_path"][side];path(row)
 for i,lift,outer,forward in zip(row,w["cheek_path"]["lift_mm"],w["cheek_path"]["outward_mm"],w["cheek_path"]["forward_mm"]):
  need(i not in mouth and i not in protect and ((V[i,0]>0)==(side=="L")),"Actual cheek support ownership changed")
  soft[i]=(np.asarray([np.sign(V[i,0])*outer,-forward,lift])*.001,P["cheek_soft_weight"]);seed.append(i)
length=np.linalg.norm(V[E[:,0]]-V[E[:,1]],axis=1);need(np.all(length>1e-8),"Source graph edge degenerate")
rr=np.r_[E[:,0],E[:,1]];cc=np.r_[E[:,1],E[:,0]];ll=np.r_[length,length]
dist=sp.csr_matrix((ll,(rr,cc)),shape=(N,N));W=sp.csr_matrix((1/ll,(rr,cc)),shape=(N,N));L=sp.eye(N,format="csr")-sp.diags(1/np.asarray(W.sum(axis=1)).ravel())@W;Q=(L.T@L+sp.eye(N,format="csr")*1e-6).tocsr()
gd=dijkstra(dist,directed=False,indices=np.asarray(sorted(set(seed))),min_only=True)
outside=(gd>=P["domain_geodesic_radius_m"])|(V[:,2]<=P["neck_fixed_z_m"])|(V[:,1]>=P["rear_fixed_y_m"]);outside[list(protect)]=True
need(not any(outside[i] for i in mouth),"Oral source protected-region overlap")
for i in np.flatnonzero(outside):hard[int(i)]=(np.zeros(3),"ProtectedNoseEyeNeckRearFar")
fixed=np.asarray(sorted(hard),dtype=int);unknown=np.asarray([i for i in range(N)if i not in hard],dtype=int);Z=np.zeros_like(V)
for i,(x,k)in hard.items():Z[i]=x
sw=np.zeros(N);st=np.zeros_like(V)
for i,(v,w0)in soft.items():
 if i in hard:continue
 sw[i]=w0;st[i]=v*w0
A=Q[unknown][:,unknown]+sp.diags(sw[unknown]);rhs=st[unknown]-Q[unknown][:,fixed]@Z[fixed]
for k in range(3):Z[unknown,k]=spsolve(A,rhs[:,k])
need(np.isfinite(Z).all()and np.all(Z[outside]==0),"Strict protected source geometry changed")
region=np.any(np.linalg.norm(Z[T],axis=2)>1e-10,axis=1);t=T[region]
def metrics(Y):
 a=np.cross(V[t[:,1]]-V[t[:,0]],V[t[:,2]]-V[t[:,0]]);b=np.cross(Y[t[:,1]]-Y[t[:,0]],Y[t[:,2]]-Y[t[:,0]]);na=np.linalg.norm(a,axis=1);nb=np.linalg.norm(b,axis=1);valid=na>1e-12;ar=np.divide(nb,na,out=np.ones_like(nb),where=valid);dot=np.divide(np.sum(a*b,axis=1),na*nb,out=np.ones_like(nb),where=na*nb>1e-24)
 return {"region_triangles":len(t),"min_area_ratio":float(ar[valid].min()),"min_normal_dot":float(dot[valid].min()),"low_area":int(((ar<.1)&valid).sum()),"reversed":int(((dot<=0)&valid).sum())}
landmark={k:{"source":list(V[i]),"smile":list(V[i]+Z[i]),"delta_mm":list(Z[i]*1000)}for k,i in [(k,w[k])for k in ("mouth_corner_L","mouth_corner_R","mouth_upper_middle","mouth_lower_middle")]}
new={"source_sha256":g["source_sha256"],"body_topology_sha256":g["body_topology_sha256"],"style_delta_sha256":sha(a.style_delta),"smile_selection_sha256":sha(a.smile_selection),"style_selection_sha256":sha(a.style_selection),"parameters":P,"body_relative_displacement":[list(x)for x in Z],"body_combined_displacement":[list(x)for x in V+Z-B]}
(a.output/"private-smile-displacement.json").write_text(json.dumps(new,separators=(",",":")))
report={"kind":"actual_style01_independent_subtle_smile_solve","source_sha256":g["source_sha256"],"style_delta_sha256":sha(a.style_delta),"style_selection_sha256":sha(a.style_selection),"smile_selection_sha256":sha(a.smile_selection),"smile_delta_sha256":sha(a.output/"private-smile-displacement.json"),"parameters":P,"actual_oral_enclosure_vertices":len(mouth),"exact_protected_count":int(outside.sum()),"actual_changed_additive_vertices":int((np.linalg.norm(Z,axis=1)>1e-8).sum()),"max_delta_mm":float(np.linalg.norm(Z,axis=1).max()*1000),"landmark_actual":landmark,"actual_raw_half":metrics(V+Z*.5),"actual_raw_full":metrics(V+Z),"blender_contact_pending":True,"expression_accepted":False,"runtime_accepted":False}
(a.output/"receipt.json").write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
