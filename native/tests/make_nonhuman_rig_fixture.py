#!/usr/bin/env python3
"""Original tiny technical fixture: 4 arms, 2 branched wings, 1 three-link tail.
No art, VRM, humanoid semantic or external model. Embedded GLB + clips."""
import copy,hashlib,json,math,struct,sys
from pathlib import Path
out=Path(sys.argv[1]);out.mkdir(exist_ok=False)
# (name,parent,local translation), logical order only. Actual GLB node
# IDs are independently permuted below, including interleaved sibling trees.
spec=[
 ("TechnicalMesh",None,(0,0,0)),("Chassis",None,(0,0,0)),
 ("GraspA",1,(-.75,.5,0)),("GraspA_End",2,(-.5,0,.125)),
 ("GraspB",1,(.75,.5,0)),("GraspB_End",4,(.5,0,.125)),
 ("GraspC",1,(-.625,-.5,0)),("GraspC_End",6,(-.5,0,-.125)),
 ("GraspD",1,(.625,-.5,0)),("GraspD_End",8,(.5,0,-.125)),
 ("TailPivot",1,(0,-.75,-.25)),("TailLink",10,(0,-.375,-.25)),("TailEnd",11,(0,-.375,-.25)),
 ("WingA",1,(-.875,.75,-.125)),("WingA_Ray1",13,(-.625,.375,0)),("WingA_Ray2",13,(-.625,.0625,-.25)),
 ("WingB",1,(.875,.75,-.125)),("WingB_Ray1",16,(.625,.375,0)),("WingB_Ray2",16,(.625,.0625,-.25)),
]
roots=[2,4,6,8,10,13,16]
W=[]
for _,p,t in spec:W.append(tuple(a+b for a,b in zip(W[p] if p is not None else (0,0,0),t)))
N=[{"name":n,"translation":list(t)} for n,p,t in spec]
for j in reversed(range(len(spec))):
 p=spec[j][1]
 if p is not None:N[p].setdefault("children",[]).append(j)
N[0].update(mesh=0,skin=0)
palette=list(reversed(range(1,len(spec))));slot={n:i for i,n in enumerate(palette)}
buf=bytearray();views=[];access=[]
def stream(rows,typ,ctype,fmt,**kw):
 width={"SCALAR":1,"VEC3":3,"VEC4":4,"MAT4":16}[typ]
 raw=b"".join(struct.pack("<"+fmt*width,*r) for r in rows)
 buf.extend(b"\0"*((-len(buf))%4));i=len(views)
 views.append({"buffer":0,"byteOffset":len(buf),"byteLength":len(raw)});buf.extend(raw)
 a=len(access);access.append({"bufferView":i,"componentType":ctype,"count":len(rows),"type":typ,**kw});return a
pos=[];norm=[];joints=[];weights=[];delta=[]
for n in range(1,len(spec)):
 p=spec[n][1] or n
 for k,o in enumerate(((.02,.01,0),(.30,.03,0),(.06,.20,0))):
  pos.append(tuple(a+b for a,b in zip(W[n],o)));norm.append((0,0,1))
  joints.append((slot[n],slot[p],0,0));weights.append((.5,.5,0,0) if k==1 and p!=n else (1,0,0,0))
  delta.append((.075,.025,0) if n==12 and k==0 else (0,0,0))
attrs={"POSITION":stream(pos,"VEC3",5126,"f",min=[min(v[i] for v in pos) for i in range(3)],max=[max(v[i] for v in pos) for i in range(3)]),
 "NORMAL":stream(norm,"VEC3",5126,"f"),"JOINTS_0":stream(joints,"VEC4",5121,"B"),"WEIGHTS_0":stream(weights,"VEC4",5126,"f")}
indices=stream([(i,) for i in range(len(pos))],"SCALAR",5123,"H")
morph=stream(delta,"VEC3",5126,"f")
bind=stream([(1,0,0,0,0,1,0,0,0,0,1,0,*[-x for x in W[j]],1) for j in palette],"MAT4",5126,"f")
times=stream([(0,),(.5,),(1,)],"SCALAR",5126,"f",min=[0],max=[1])
rot=stream([(0,0,0,1),(0,0,math.sqrt(.5),math.sqrt(.5)),(0,0,0,1)],"VEC4",5126,"f")
animations=[{"name":"Move_"+spec[j][0],"samplers":[{"input":times,"output":rot,"interpolation":"LINEAR"}],"channels":[{"sampler":0,"target":{"node":j,"path":"rotation"}}]} for j in roots]
data={"asset":{"version":"2.0","generator":"Fate original non-human technical fixture"},
 "buffers":[{"byteLength":len(buf)}],"bufferViews":views,"accessors":access,"nodes":N,
 "skins":[{"joints":palette,"skeleton":1,"inverseBindMatrices":bind}],
 "materials":[{"name":"GenericTechnical","pbrMetallicRoughness":{"baseColorFactor":[.45,.65,.8,1],"metallicFactor":0,"roughnessFactor":.8}}],
 "meshes":[{"weights":[0],"extras":{"targetNames":["TailAccent"]},"primitives":[{"attributes":attrs,"indices":indices,"material":0,"targets":[{"POSITION":morph}]}]}],
 "animations":animations,"scenes":[{"nodes":[0,1]}],"scene":0}
def write(name,d):
 enc=json.dumps(d,separators=(",",":")).encode();enc+=b" "*((-len(enc))%4)
 binary=bytes(buf)+b"\0"*((-len(buf))%4)
 blob=struct.pack("<4sII",b"glTF",2,28+len(enc)+len(binary))+struct.pack("<I4s",len(enc),b"JSON")+enc+struct.pack("<I4s",len(binary),b"BIN\0")+binary
 (out/name).write_bytes(blob);return hashlib.sha256(blob).hexdigest()
# Actual glTF node IDs are NOT DFS order. Keep mesh/scene, parent children,
# skin joint palette, skeleton and motion target correspondence consistent.
actual_to_logical=[0,1,13,8,3,16,10,4,14,2,18,5,6,12,15,7,9,17,11]
assert sorted(actual_to_logical)==list(range(len(spec)))
logical_to_actual={n:i for i,n in enumerate(actual_to_logical)}
data["nodes"]=[N[n] for n in actual_to_logical]
for node in data["nodes"]:
 if "children" in node:node["children"]=[logical_to_actual[n] for n in node["children"]]
for sk in data["skins"]:
 sk["joints"]=[logical_to_actual[n] for n in sk["joints"]];sk["skeleton"]=logical_to_actual[sk["skeleton"]]
for sc in data["scenes"]:sc["nodes"]=[logical_to_actual[n] for n in sc["nodes"]]
for anim in data["animations"]:
 for ch in anim["channels"]:ch["target"]["node"]=logical_to_actual[ch["target"]["node"]]
# Production Ozz builds child rows by actual parent/ascending actual node ID,
# disregarding glTF children order. This deliberately produces nonidentity DFS.
actual_parent=[None if spec[n][1] is None else logical_to_actual[spec[n][1]] for n in actual_to_logical]
dfs=[]
def visit(n):
 dfs.append(n)
 for i,p in enumerate(actual_parent):
  if p==n:visit(i)
for i,p in enumerate(actual_parent):
 if p is None:visit(i)
assert dfs!=list(range(len(spec)))
positive=write("nonhuman.glb",data)
bad=copy.deepcopy(data);a=bad["meshes"][0]["primitives"][0]["attributes"];a["JOINTS_1"]=a["JOINTS_0"];a["WEIGHTS_1"]=a["WEIGHTS_0"]
negative=write("unsupported-eight-weight.glb",bad)
(out/"fixture.json").write_text(json.dumps({"kind":"nonhuman technical rig synthetic only","actual_glb_sha256":positive,"unsupported_eight_weight_glb_sha256":negative,"nodes":len(N),"deform_joints":len(palette),"triangles":len(pos)//3,"separate_branch_clips":len(roots),"actual_to_logical_node_ids":actual_to_logical,"expected_ozz_dfs_actual_node_ids":dfs,"source_only":True,"art_accepted":False,"native_signed":False},indent=2))
