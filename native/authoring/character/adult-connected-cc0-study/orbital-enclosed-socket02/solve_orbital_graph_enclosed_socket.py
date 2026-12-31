"""One artist-directed experimental orbital sketch on explicit CC0 graph rings.
Sparse edge-weighted biharmonic displacement, exact actual eye-depth rays.
No old Fate geometry, radial eye weighting, user reference pixels or signing.
"""
import argparse,json,hashlib,math
from pathlib import Path
from collections import defaultdict
import numpy as np
import scipy.sparse as sp
from scipy.sparse.csgraph import dijkstra
from scipy.sparse.linalg import spsolve
def need(ok,msg):
 if not ok:raise ValueError(msg)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def digest(a):return hashlib.sha256(json.dumps(a,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
ap=argparse.ArgumentParser();ap.add_argument("graph",type=Path);ap.add_argument("selection",type=Path);ap.add_argument("output",type=Path);a=ap.parse_args();a.output.mkdir(exist_ok=False)
g=json.loads(a.graph.read_text());s=json.loads(a.selection.read_text());need(g["body_topology_sha256"]==s["source_topology_sha256"],"Exact explicit source graph required")
V=np.asarray(g["vertices"],dtype=np.float64);E=np.asarray(g["edges"],dtype=np.int64);F=g["faces"];N=len(V)
T=np.asarray([[q[0],q[i],q[i+1]]for q in F for i in range(1,len(q)-1)],dtype=np.int64)
edges={tuple(sorted(x))for x in g["edges"]};adj=defaultdict(set);link=defaultdict(set)
for q in F:
 for j,i in enumerate(q):
  prev,nxt=q[j-1],q[(j+1)%len(q)];adj[i]|={prev,nxt};link[(i,prev)].add(nxt);link[(i,nxt)].add(prev)
def verify_cycle(row,exceptions):
 need(len(row)>=4 and len(set(row))==len(row),"Explicit ring must be simple")
 for prev,cur,nxt in zip(row[-1:]+row[:-1],row,row[1:]+row[:1]):
  need(tuple(sorted((prev,cur)))in edges and tuple(sorted((cur,nxt)))in edges,"Actual ring contains disconnected edge")
  actual=(len(adj[cur]),tuple(sorted(adj[cur]-link[(cur,prev)]-{prev})))
  need(actual==exceptions.get(cur,(4,(nxt,))),"Actual ring connectivity or documented pole/turn changed")
for side,d in s["sides"].items():
 # Outer ring goes through one actual valence-5 pole; broad support
 # deliberately turns at one actual valence-4 vertex to close an
 # independent cheek/temple route. Exact exceptions are pinned, not
 # inferred or mistaken for regular opposite-edge rim continuity.
 expected={"L":{"outer":{6724:(5,(7218,7628))},"broad":{7382:(4,(7650,))}},"R":{"outer":{1591:(5,(2085,2494))},"broad":{2249:(4,(1851,))}}}
 for name in ("rim","inner","outer","broad"):verify_cycle(d[name],expected[side].get(name,{}))
 need(not set(d["rim"])&set(d["inner"])and not set(d["rim"])&set(d["outer"])and not set(d["inner"])&set(d["outer"]),"Distinct lid support cycles required")
 u,l=d["upper_arc"],d["lower_arc"];need(u[0]==l[0]==d["canthus_inner"] and u[-1]==l[-1]==d["canthus_outer"] and set(u[1:-1]).isdisjoint(l[1:-1]) and set(u+l)==set(d["rim"]),"Actual rim arc ownership mismatch")
 need(all(tuple(sorted((x,y)))in edges for row in (u,l)for x,y in zip(row,row[1:])),"Actual arcs disconnected")
LENGTH=np.linalg.norm(V[E[:,0]]-V[E[:,1]],axis=1);need(np.all(LENGTH>1e-8),"Coincident source graph edge")
row=np.concatenate((E[:,0],E[:,1]));col=np.concatenate((E[:,1],E[:,0]));distmat=sp.csr_matrix((np.concatenate((LENGTH,LENGTH)),(row,col)),shape=(N,N))
W=sp.csr_matrix((1/np.concatenate((LENGTH,LENGTH)),(row,col)),shape=(N,N));degree=np.asarray(W.sum(axis=1)).ravel();need(np.all(degree>0),"Disconnected source vertices")
L=sp.eye(N,format="csr")-sp.diags(1/degree)@W
Q=(L.T@L+sp.eye(N,format="csr")*1e-6).tocsr()
# Deliberate moderate almond aperture target. Horizontal width grows;
# upper/lower arc controlled separately, no circular uniform region scale.
PARAM={"rim_width_scale":1.18,"upper_lid_raise_m":.0015,"lower_lid_drop_m":.0006,"outer_canthus_raise_m":.0009,"eye_uniform_globe_scale":1.18,"geodesic_support_radius_m":.095,"protected_neck_local_z_m":1.418,"outer_support_soft_weight":.14,"contact_outer_soft_weight":.26,"outer_support_nearest_rim_fraction":.7,"solver":"inverse-edge-length random-walk graph L; minimize ||L*d||² with exact inner/rim/enclosed socket/fixed neck+far anchors and soft outer support; 1e-6 Tikhonov displacement regularization","selection_method":"actual explicitly inspected vertex-link graph opposite-edge loops, manually selected canthi/arcs; no user pixel fit"}
def arc_fraction(row):
 x=V[row];q=np.r_[0,np.cumsum(np.linalg.norm(np.diff(x,axis=0),axis=1))];return q/q[-1]
def front_ray(EV,ET,x,z):
 P=EV[ET];a=P[:,0][:,[0,2]];b=P[:,1][:,[0,2]]-a;c=P[:,2][:,[0,2]]-a;r=np.array([x,z])-a;det=b[:,0]*c[:,1]-b[:,1]*c[:,0]
 good=abs(det)>1e-14;u=np.zeros(len(P));w=np.zeros(len(P));u[good]=(r[good,0]*c[good,1]-r[good,1]*c[good,0])/det[good];w[good]=(b[good,0]*r[good,1]-b[good,1]*r[good,0])/det[good]
 hit=good&(u>=-1e-8)&(w>=-1e-8)&(u+w<=1+1e-8)
 if not hit.any():return None
 y=P[:,0,1]+u*(P[:,1,1]-P[:,0,1])+w*(P[:,2,1]-P[:,0,1]);return float(y[hit].min())
hard={};soft={};observations={};allseeds=[]
def hard_add(i,x,why):
 need(i not in hard or np.linalg.norm(hard[i][0]-x)<1e-9,"Conflicting explicit hard anchor")
 hard[i]=(np.asarray(x),why)
def soft_add(i,x,w):
 if i in hard:return
 soft.setdefault(i,[]).append((np.asarray(x),w))
for side,d in s["sides"].items():
 orb=g["orbits"]["Fate_Artist_CC0_Eye_"+side+"_Draft"]
 c=np.asarray(orb["center"]);EV=np.asarray(orb["eye_vertices_body_local"]);ET=np.asarray(orb["eye_triangles"],dtype=int);EV2=c+(EV-c)*PARAM["eye_uniform_globe_scale"]
 rim=np.asarray(d["rim"]);inner=np.asarray(d["inner"]);outer=np.asarray(d["outer"]);broad=np.asarray(d["broad"]);allseeds+=list(rim)+list(inner)
 xcenter=.5*(V[d["canthus_inner"],0]+V[d["canthus_outer"],0])
 target={}
 rays=0;misses=0;offsets=[]
 for name,sign,amp in (("upper_arc",1,PARAM["upper_lid_raise_m"]),("lower_arc",-1,PARAM["lower_lid_drop_m"])):
  for idx,t in zip(d[name],arc_fraction(d[name])):
   p=V[idx];q=p.copy();q[0]=xcenter+(p[0]-xcenter)*PARAM["rim_width_scale"]
   q[2]+=sign*amp*math.sin(math.pi*t)+PARAM["outer_canthus_raise_m"]*t
   old=front_ray(EV,ET,p[0],p[2]);new=front_ray(EV2,ET,q[0],q[2])
   if old is not None and new is not None:
    offset=p[1]-old;q[1]=new+offset*PARAM["eye_uniform_globe_scale"];rays+=1;offsets.append(offset)
   else:
    # Actual canthus extends beyond the geometry's forward eye projection;
    # preserve its signed adult-source depth by globe rigid scaling, not
    # inventing a ray hit or opening.
    q[1]=c[1]+(p[1]-c[1])*PARAM["eye_uniform_globe_scale"];misses+=1
   if idx in target:need(np.linalg.norm(target[idx]-q)<1e-9,"Canthus target differs between arcs")
   target[idx]=q
 for idx,q in target.items():hard_add(idx,q-V[idx],"actual_rim")
 # Source topology, not radius: cutting the explicitly selected inner loop
 # must separate its actual closed posterior socket component from the
 # visible head cage. Preserve that entire posterior component coherently.
 domain=set(range(N))-set(inner);components=[]
 while domain:
  start=domain.pop();component={start};queue=[start]
  while queue:
   i=queue.pop()
   for j in adj[i]&domain:domain.remove(j);component.add(j);queue.append(j)
  components.append(component)
 need(sorted(map(len,components))==[216,10346],"Actual inner cut component changed")
 enclosed=min(components,key=len);need(not enclosed&set(rim) and len(enclosed)==216,"Posterior enclosure includes visible rim")
 # Deep inner socket support follows the exact actual globe's uniform
 # affine. Only contact vertices nearer graph-inner than rim are hard;
 # other actual stock contact supports are soft to avoid contradictory
 # constraints at visible lid transitions.
 globed=(V-c)*(PARAM["eye_uniform_globe_scale"]-1)
 for idx in inner:hard_add(int(idx),globed[idx],"inner_socket")
 for idx in enclosed:hard_add(int(idx),globed[idx],"topological_posterior_enclosure")
 di=dijkstra(distmat,directed=False,indices=inner,min_only=True);dr=dijkstra(distmat,directed=False,indices=rim,min_only=True)
 deep=[]
 for idx in orb["contact_vertex_ids"]:
  if idx in hard:continue
  if di[idx]+.0008<dr[idx]:
   hard_add(idx,globed[idx],"deep_contact");deep.append(idx)
  else:soft_add(idx,globed[idx],PARAM["contact_outer_soft_weight"])
 D_r=dijkstra(distmat,directed=False,indices=rim);nearest=rim[np.argmin(D_r,axis=0)]
 for idx in outer:
  x=nearest[idx];w=PARAM["outer_support_nearest_rim_fraction"];soft_add(int(idx),w*(target[int(x)]-V[x])+(1-w)*globed[idx],PARAM["outer_support_soft_weight"])
 R0=V[rim];R1=np.asarray([target[int(i)]for i in rim])
 observations[side]={"rim_vertices":len(rim),"inner_vertices":len(inner),"outer_vertices":len(outer),"broader_support_vertices":len(broad),"upper_arc_vertices":len(d["upper_arc"]),"lower_arc_vertices":len(d["lower_arc"]),"actual_depth_ray_hits_including_shared_canthus":rays,"explicit_outside_globe_canthus_ray_misses":misses,"old_rim_depth_offsets_m":[min(offsets),max(offsets)]if offsets else[],"deep_contact_anchors":len(deep),"closed_back_socket_cut_vertices":len(enclosed),"outer_body_cut_vertices":max(map(len,components)),"closed_back_socket_cut_vertex_ids_sha256":digest(sorted(enclosed)),"rim_width_height_m_before":[float(np.ptp(R0[:,0])),float(np.ptp(R0[:,2]))],"rim_width_height_m_target":[float(np.ptp(R1[:,0])),float(np.ptp(R1[:,2]))],"eye_center":list(c),"eye_globe_source_diameter_m":orb["eye_diameter_m"]}
# Broad source graph support extends over upper cheek, forehead and temple.
# This is a geodesic domain, NOT a compact per-vertex radial affine weight.
gd=dijkstra(distmat,directed=False,indices=np.asarray(sorted(set(allseeds))),min_only=True)
outside=(gd>=PARAM["geodesic_support_radius_m"])|(V[:,2]<=PARAM["protected_neck_local_z_m"])
for i in np.flatnonzero(outside):hard_add(int(i),np.zeros(3),"protected_far_or_neck")
fixed=np.asarray(sorted(hard),dtype=int);fixedset=set(fixed);unknown=np.asarray([i for i in range(N)if i not in fixedset],dtype=int)
D=np.zeros_like(V)
for i,(v,k)in hard.items():D[i]=v
sw=np.zeros(N);st=np.zeros_like(V)
for i,rows in soft.items():
 if i in fixedset:continue
 for val,w in rows:sw[i]+=w;st[i]+=val*w
A=Q[unknown][:,unknown]+sp.diags(sw[unknown]);rhs=st[unknown]-Q[unknown][:,fixed]@D[fixed]
for k in range(3):D[unknown,k]=spsolve(A,rhs[:,k])
need(np.isfinite(D).all() and np.all(D[outside]==0),"Nonfinite or protected neck/far moved")
# Actual source triangle geometric orientation/area diagnostics. Blender
# evaluated shape/contact validation is a separate next gate, not inferred.
Y=V+D;region=np.any(~outside[T],axis=1);t=T[region]
n0=np.cross(V[t[:,1]]-V[t[:,0]],V[t[:,2]]-V[t[:,0]]);n1=np.cross(Y[t[:,1]]-Y[t[:,0]],Y[t[:,2]]-Y[t[:,0]])
a0=np.linalg.norm(n0,axis=1);a1=np.linalg.norm(n1,axis=1);valid=a0>1e-12;area=np.divide(a1,a0,out=np.ones_like(a1),where=valid);dot=np.divide(np.sum(n0*n1,axis=1),a0*a1,out=np.ones_like(a1),where=(a0*a1>1e-24))
for side,d in s["sides"].items():
 observations[side]["broader_orbit_displacement_mm"]=[float(np.linalg.norm(D[d["broad"]],axis=1).min()*1000),float(np.linalg.norm(D[d["broad"]],axis=1).max()*1000)]
 observations[side]["outer_support_displacement_mm"]=[float(np.linalg.norm(D[d["outer"]],axis=1).min()*1000),float(np.linalg.norm(D[d["outer"]],axis=1).max()*1000)]
np.savez_compressed(a.output/"private-displacement.npz",displacement=D)
# Exact body-local source delta for Blender import; private geometry output
# is not a public artifact. Public source+explicit ring IDs reproduce it.
(a.output/"private-displacement.json").write_text(json.dumps({"graph_sha256":sha(a.graph),"selection_sha256":sha(a.selection),"body_topology_sha256":s["source_topology_sha256"],"source_sha256":g["source_sha256"],"style":PARAM,"body_displacement":[list(x)for x in D],"eyes":{side:{"center":o["eye_center"],"uniform_scale":PARAM["eye_uniform_globe_scale"]}for side,o in observations.items()}},separators=(",",":")))
report={"kind":"actual_cc0_orbital_graph_enclosed_socket_sketch_solve","source_sha256":g["source_sha256"],"body_topology_sha256":s["source_topology_sha256"],"graph_sha256":sha(a.graph),"selection_sha256":sha(a.selection),"private_displacement_sha256":sha(a.output/"private-displacement.json"),"parameters":PARAM,"explicit_ring_observations":observations,
"domain_vertices":int((~outside).sum()),"unknown_solved_vertices":len(unknown),"fixed_protected_far_or_neck":int(outside.sum()),"hard_anchors_total":len(fixed),"hard_anchor_categories":dict(__import__('collections').Counter(k for v,k in hard.values())),"soft_support_vertices":int((sw>0).sum()),"max_displacement_mm":float(np.linalg.norm(D,axis=1).max()*1000),"actual_changed_vertices":int((np.linalg.norm(D,axis=1)>1e-8).sum()),"protected_neck_far_max_delta":float(np.linalg.norm(D[outside],axis=1).max()),"raw_source_region_triangles":len(t),"raw_region_min_area_ratio":float(area[valid].min()),"raw_region_min_normal_dot":float(dot[valid].min()),"raw_region_low_area_triangles":int(((area<.1)&valid).sum()),"raw_region_reversed_triangles":int(((dot<=0)&valid).sum()),"blender_evaluated_contact_pending":True,"art_accepted":False,"runtime_accepted":False}
(a.output/"receipt.json").write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
