"""Distinct design-first mature anime primary connected volume prototype.
Actual CC0 neutral FaceStyle01 geometry as editable independent study,
broad monotone z/neck cross-section map and exact topological enclosed
ocular/nasal/oral positive affines, biharmonic residual. No reference pixels,
VRoid mesh, clinical sphere scaling or signed Fate asset. Skin-only stage.
"""
import argparse,json,hashlib
from pathlib import Path
from collections import defaultdict,Counter
import numpy as np
import scipy.sparse as sp
from scipy.sparse.csgraph import dijkstra
from scipy.sparse.linalg import spsolve
from scipy.interpolate import PchipInterpolator
def need(ok,msg):
 if not ok:raise ValueError(msg)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
ap=argparse.ArgumentParser()
for a in ("graph","orbit_selection","style_selection","style_delta","style_receipt","output"):ap.add_argument(a,type=Path)
a=ap.parse_args();a.output.mkdir(exist_ok=False)
g=json.loads(a.graph.read_text());o=json.loads(a.orbit_selection.read_text());s=json.loads(a.style_selection.read_text());d=json.loads(a.style_delta.read_text());r=json.loads(a.style_receipt.read_text())
need(g["body_topology_sha256"]==o["source_topology_sha256"]==s["source_topology_sha256"]==d["body_topology_sha256"] and sha(a.style_delta)==r["style_delta_sha256"] and sha(a.style_selection)==d["selection_sha256"],"Exact connected source provenance changed")
B=np.array(g["vertices"],dtype=np.float64);V=B+np.array(d["body_combined_displacement"],dtype=np.float64);E=np.asarray(g["edges"],dtype=np.int64);F=g["faces"];N=len(V)
T=np.asarray([[q[0],q[j],q[j+1]]for q in F for j in range(1,len(q)-1)],dtype=np.int64);adj=defaultdict(set)
for u,v in E:adj[int(u)].add(int(v));adj[int(v)].add(int(u))
def cut(row,n):
 need(len(set(row))==len(row)and all(y in adj[x]for x,y in zip(row,row[1:]+row[:1])),"Explicit source boundary path changed")
 U=set(range(N))-set(row);C=[]
 while U:
  a0=U.pop();q={a0};queue=[a0]
  while queue:
   a0=queue.pop()
   for b0 in adj[a0]&U:U.remove(b0);q.add(b0);queue.append(b0)
  C.append(q)
 need(sorted(map(len,C))==[n,N-n-len(row)],"Actual source anatomical enclosure changed")
 return min(C,key=len)|set(row)
P={"z_control_source_m":[1.34,1.36,1.38,1.395,1.405,1.415,1.425,1.435,1.45,1.465,1.48,1.50,1.52,1.535,1.56,1.60,1.64],"z_control_delta_m":[0,0,.001,.003,.005,.007,.009,.009,.008,.007,.005,.002,-.001,-.0025,-.001,0,0],
"x_cross_section_source_z_m":[1.34,1.36,1.375,1.385,1.395,1.405,1.415,1.425,1.435,1.45,1.465,1.48,1.50,1.52,1.535,1.56,1.60,1.64],"x_cross_section_scale":[1,1,.98,.91,.82,.76,.76,.83,.90,.94,.95,.95,.96,.97,.98,.99,1,1],
"neck_depth_control_z_m":[1.34,1.375,1.385,1.395,1.405,1.415,1.425,1.44,1.64],"neck_depth_scale":[1,1,.94,.88,.85,.92,1,1,1],"neck_depth_center_y_m":-.035,
"ocular_center_x_scale":1.15,"ocular_center_z_delta_m":-.0025,"ocular_region_scale_xyz":[1.20,.95,1.62],"nasal_positive_affine_scale_xyz":[.91,1.18,.87],"nasal_center":[0.,-.140,1.500],"mouth_positive_affine_scale_xyz":[.76,1.0,.88],"mouth_center":[0.,-.145,1.467],"mouth_posterior_delta_m":.0045,"residual_geodesic_radius_m":.095,"residual_lower_neck_locked_z_m":1.415,"residual_rear_locked_y_m":.015,"method":"actual source explicit broad primary proportion design, PCHIP monotone z map and positive neck/cheek cross-section scalings; positive affines of entire graph-cut oral/nasal/orbital regions; biharmonic residual over exact graph, no radial patches"}
zsrc=np.asarray(P["z_control_source_m"]);zout=zsrc+np.asarray(P["z_control_delta_m"]);zm=PchipInterpolator(zsrc,zout,extrapolate=False);ztest=np.linspace(zsrc.min(),zsrc.max(),4096);mind=float(zm.derivative()(ztest).min());need(mind>.4,"Primary z map not safely monotone")
xc=PchipInterpolator(P["x_cross_section_source_z_m"],P["x_cross_section_scale"],extrapolate=False);yc=PchipInterpolator(P["neck_depth_control_z_m"],P["neck_depth_scale"],extrapolate=False)
def globalmap(X):
 X=np.asarray(X);Y=X.copy();z=X[...,2];mask=(z>=zsrc[0])&(z<=zsrc[-1]);q=np.clip(z,zsrc[0],zsrc[-1]);Y[...,0]=X[...,0]*np.where(mask,xc(q),1);Y[...,1]=P["neck_depth_center_y_m"]+(X[...,1]-P["neck_depth_center_y_m"])*np.where(mask,yc(q),1);Y[...,2]=np.where(mask,zm(q),z);return Y
G=globalmap(V);hard={};region_owner={};observations={}
def setregion(ids,center,dest,scale,label):
 for i in ids:
  need(i not in hard,"Discrete source anatomical region overlap")
  x=dest+(V[i]-center)*scale;hard[i]=(x-G[i],label);region_owner[i]=label
nose=cut(s["nasal_boundary"],136);mouth=cut(s["lip_vermilion_outer"],400)
c=np.array(P["nasal_center"]);setregion(nose,c,globalmap(c),np.array(P["nasal_positive_affine_scale_xyz"]),"NasalEnclosure")
c=np.array(P["mouth_center"]);q=globalmap(c);q[1]+=P["mouth_posterior_delta_m"];setregion(mouth,c,q,np.array(P["mouth_positive_affine_scale_xyz"]),"OralVermilion")
newcenters={}
for side,x in o["sides"].items():
 enclosed=cut(x["outer"],288);c=np.array(g["orbits"]["Fate_Artist_CC0_Eye_"+side+"_Draft"]["center"])
 q=c.copy();q[0]*=P["ocular_center_x_scale"];q[2]+=P["ocular_center_z_delta_m"];newcenters[side]=q
 setregion(enclosed,c,q,np.array(P["ocular_region_scale_xyz"]),"OcularEnclosure_"+side)
 rim=np.array(x["rim"]);R0=V[rim];R1=q+(R0-c)*np.array(P["ocular_region_scale_xyz"])
 observations[side]={"actual_enclosure_vertices":len(enclosed),"actual_rim_vertices":len(rim),"source_center":list(c),"target_center":list(q),"actual_rim_width_height_before_m":[float(np.ptp(R0[:,0])),float(np.ptp(R0[:,2]))],"actual_rim_width_height_after_m":[float(np.ptp(R1[:,0])),float(np.ptp(R1[:,2]))]}
seed=np.array(sorted(hard),dtype=int);length=np.linalg.norm(G[E[:,0]]-G[E[:,1]],axis=1);need(np.all(length>1e-8),"Primary map caused coincident graph edge")
rr=np.r_[E[:,0],E[:,1]];cc=np.r_[E[:,1],E[:,0]];dl=np.r_[length,length]
dist=sp.csr_matrix((dl,(rr,cc)),shape=(N,N));W=sp.csr_matrix((1/dl,(rr,cc)),shape=(N,N));L=sp.eye(N,format="csr")-sp.diags(1/np.asarray(W.sum(axis=1)).ravel())@W;Q=(L.T@L+sp.eye(N,format="csr")*1e-6).tocsr()
gd=dijkstra(dist,directed=False,indices=seed,min_only=True);locked=(gd>=P["residual_geodesic_radius_m"])|(V[:,2]<=P["residual_lower_neck_locked_z_m"])|(V[:,1]>=P["residual_rear_locked_y_m"])
need(not any(locked[i] for i in hard),"Explicit region conflicts with locked residual boundary")
for i in np.flatnonzero(locked):hard[int(i)]=(np.zeros(3),"OnlyBroadPrimaryMap")
fixed=np.asarray(sorted(hard),dtype=int);unknown=np.asarray([i for i in range(N)if i not in hard],dtype=int);R=np.zeros_like(V)
for i,(v,k)in hard.items():R[i]=v
A=Q[unknown][:,unknown];rhs=-Q[unknown][:,fixed]@R[fixed]
for k in range(3):R[unknown,k]=spsolve(A,rhs[:,k])
need(np.isfinite(R).all()and np.all(R[locked]==0),"Residual locked source drift")
Y=G+R;D=Y-V;need(np.all(D[V[:,2]<=1.34]==0),"Lower body/shoulder protection failed")
region=np.any(np.linalg.norm(D[T],axis=2)>1e-10,axis=1);t=T[region]
def metrics(X,Z):
 a=np.cross(X[t[:,1]]-X[t[:,0]],X[t[:,2]]-X[t[:,0]]);b=np.cross(Z[t[:,1]]-Z[t[:,0]],Z[t[:,2]]-Z[t[:,0]]);na=np.linalg.norm(a,axis=1);nb=np.linalg.norm(b,axis=1);valid=na>1e-12;ar=np.divide(nb,na,out=np.ones_like(nb),where=valid);dot=np.divide(np.sum(a*b,axis=1),na*nb,out=np.ones_like(na),where=na*nb>1e-24)
 return {"changed_region_triangles":len(t),"min_area_ratio":float(ar[valid].min()),"min_normal_dot":float(dot[valid].min()),"low_area":int(((ar<.1)&valid).sum()),"reversed":int(((dot<=0)&valid).sum()),"low_area_source_triangle_ids":[int(i)for i in np.flatnonzero(region)[((ar<.1)&valid)]],"reversed_source_triangle_ids":[int(i)for i in np.flatnonzero(region)[((dot<=0)&valid)]]}
def landmark(i):
 return {"source":list(V[i]),"target":list(Y[i]),"delta_mm":list(D[i]*1000)}
space=float(abs(newcenters["L"][0]-newcenters["R"][0]));eye_z=float(np.mean([v[2]for v in newcenters.values()]));menton_id=7974;mouth_ids=[8005,7985];nose_tip=8014;lip_crest=8006
new={"source_sha256":g["source_sha256"],"body_topology_sha256":g["body_topology_sha256"],"style_delta_sha256":sha(a.style_delta),"orbit_selection_sha256":sha(a.orbit_selection),"style_selection_sha256":sha(a.style_selection),"parameters":P,"body_relative_displacement":[list(x)for x in D],"body_combined_displacement":[list(x)for x in Y-B],"new_eyes_reference_centers":{side:list(c)for side,c in newcenters.items()},"ocular_affine_region_owned_ids_sha256":{side:digest(sorted([i for i,k in region_owner.items()if k=="OcularEnclosure_"+side]))for side in ("L","R")}}
(a.output/"private-primary-displacement.json").write_text(json.dumps(new,separators=(",",":")))
doc={"kind":"actual_connected_mature_primary_surface_geometry_solve","source_sha256":g["source_sha256"],"style_delta_sha256":sha(a.style_delta),"primary_delta_sha256":sha(a.output/"private-primary-displacement.json"),"orbit_selection_sha256":sha(a.orbit_selection),"style_selection_sha256":sha(a.style_selection),"parameters":P,"global_z_map_min_derivative":mind,"global_x_cross_section_min_positive_scale":min(P["x_cross_section_scale"]),"locked_residual_vertices":int(locked.sum()),"exact_lower_body_fixed_vertices":int((V[:,2]<=1.34).sum()),"actual_changed_vertices":int((np.linalg.norm(D,axis=1)>1e-8).sum()),"max_additive_delta_mm":float(np.linalg.norm(D,axis=1).max()*1000),"hard_residual_anchor_categories":dict(Counter(k for v,k in hard.values())),"actual_ocular_regions":observations,"new_center_spacing_m":space,"primary_profile_landmarks":{"menton":landmark(menton_id),"nose_tip":landmark(nose_tip),"upper_lip_crest":landmark(lip_crest),"mouth_upper_rim":landmark(mouth_ids[0]),"mouth_lower_rim":landmark(mouth_ids[1])},"actual_new_geometry_relative_ratios":{"eye_center_to_source_menton_control_over_center_spacing":float((eye_z-Y[menton_id,2])/space),"eye_center_to_mouth_control_over_center_spacing":float((eye_z-Y[mouth_ids,2].mean())/space),"nose_tip_lip_crest_projection_over_eye_menton":float(abs(Y[nose_tip,1]-Y[lip_crest,1])/(eye_z-Y[menton_id,2]))},"actual_relative_to_style01_raw_half":metrics(V,V+D*.5),"actual_relative_to_style01_raw_full":metrics(V,Y),"actual_relative_to_adult_basis_raw_full":metrics(B,Y),"clinical_globes_not_intended_as_prototype_eye_surface":True,"blender_contact_pending":True,"art_accepted":False,"runtime_accepted":False}
(a.output/"receipt.json").write_text(json.dumps(doc,indent=2));print(json.dumps(doc,indent=2))
