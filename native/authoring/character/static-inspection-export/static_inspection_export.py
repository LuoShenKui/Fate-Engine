"""Portable explicit static inspection GLB serialization, no rig/admission.
Only externally measured evaluated source rows and exact supplied pigments.
"""
import hashlib,json,math,struct,zlib
ROLES=("Skin","LeftEye","RightEye")
SCHEMA="fate.static-inspection.measured-triangles.v1"
def need(x,msg):
    if not x:raise ValueError(msg)
def sha(b):return hashlib.sha256(b).hexdigest()
def keys(x,k):need(type(x)is dict and set(x)==set(k),"Exact schema fields")
def pin(x):return type(x)is str and len(x)==64 and all(c in "0123456789abcdef" for c in x)
def f32(x):
    need(type(x) in (int,float) and math.isfinite(x) and abs(x)<=128,"Finite bounded measured coordinate")
    return struct.unpack("<f",struct.pack("<f",x))[0]
def vec(x,n):
    need(type(x)is list and len(x)==n,"Exact measured vector")
    return tuple(f32(v) for v in x)
def png(raw):
    need(type(raw)is bytes and 45<=len(raw)<=32*1024*1024 and raw[:8]==b"\x89PNG\r\n\x1a\n","Exact embedded PNG required")
    at=8;seen=[];dims=None
    while at<len(raw):
        need(at+12<=len(raw),"Truncated PNG")
        n,kind=struct.unpack_from(">I4s",raw,at);end=at+12+n
        need(end<=len(raw),"PNG chunk bounds");payload=raw[at+8:at+8+n]
        need(zlib.crc32(kind+payload)&0xffffffff==struct.unpack_from(">I",raw,at+8+n)[0],"PNG CRC")
        if not seen:
            need(kind==b"IHDR" and n==13,"PNG header")
            w,h,depth,color,compression,flt,interlace=struct.unpack(">IIBBBBB",payload)
            need(0<w<=4096 and 0<h<=4096 and depth==8 and color in (2,6) and compression==flt==interlace==0,"RGB/RGBA bounded PNG")
            dims=(w,h)
        else:need(kind!=b"IHDR","Duplicate PNG header")
        seen.append(kind);at=end
        if kind==b"IEND":need(n==0 and at==len(raw),"PNG trailing bytes");break
    need(seen[-1]==b"IEND" and b"IDAT" in seen,"Complete PNG data")
    return dims
def transform(c):
    keys(c,("vertex","position","normal","uv"))
    need(type(c["vertex"])is int and 0<=c["vertex"]<500000,"Actual source vertex ID")
    x,y,z=vec(c["position"],3);a,b,d=vec(c["normal"],3);u,v=vec(c["uv"],2)
    need(abs(math.hypot(a,b,d)-1)<=.002,"Actual smooth unit loop normal")
    return c["vertex"],(x,z,-y),(a,d,-b),(u,f32(1-v))
def encode(doc,binary):
    j=json.dumps(doc,sort_keys=True,separators=(",",":"),allow_nan=False).encode();j+=b" "*((-len(j))%4)
    b=bytes(binary);b+=b"\0"*((-len(b))%4)
    return struct.pack("<III",0x46546c67,2,28+len(j)+len(b))+struct.pack("<II",len(j),0x4e4f534a)+j+struct.pack("<II",len(b),0x004e4942)+b
def export(w,mask,images):
    keys(w,("schema","source_sha256","mask_sha256","evaluated_l2_sha256","surfaces"))
    need(w["schema"]==SCHEMA and pin(w["source_sha256"]) and pin(w["mask_sha256"]),"Exact independently measured source binding")
    keys(mask,("schema","source_sha256","evaluated_l2_sha256","skin_triangles"))
    need(mask["schema"]=="fate.static-inspection.explicit-l2-mask.v1" and mask["source_sha256"]==w["source_sha256"] and pin(mask["evaluated_l2_sha256"]) and w["evaluated_l2_sha256"]==mask["evaluated_l2_sha256"],"Explicit source L2 selection")
    mb=json.dumps(mask,sort_keys=True,separators=(",",":"),allow_nan=False).encode()
    need(sha(mb)==w["mask_sha256"],"Exact explicit mask digest")
    selected=mask["skin_triangles"]
    need(type(selected)is list and selected and all(type(i)is int and 0<=i<1500000 for i in selected) and selected==sorted(set(selected)),"Explicit unique sorted actual triangle IDs")
    need(type(w["surfaces"])is list and len(w["surfaces"])==3 and set(images)==set(ROLES),"Exact three role owners")
    surfaces={s["role"]:s for s in w["surfaces"]};need(set(surfaces)==set(ROLES),"Duplicate or missing role")
    image_hashes={role:sha(images[role]) for role in ROLES};need(len(set(image_hashes.values()))==3,"Distinct pigment bytes")
    doc={"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0,1,2]}],"nodes":[],"meshes":[],"materials":[],"images":[],"textures":[],"bufferViews":[],"accessors":[],"buffers":[]}
    binary=bytearray();total_v=total_i=0;proof={};names=set()
    def view(raw,target=None):
        binary.extend(b"\0"*((-len(binary))%4));row={"buffer":0,"byteOffset":len(binary),"byteLength":len(raw)}
        if target is not None:row["target"]=target
        binary.extend(raw);doc["bufferViews"].append(row);return len(doc["bufferViews"])-1
    def accessor(rows,typ,component,fmt,target):
        a={"bufferView":view(b"".join(struct.pack("<"+fmt,*row) for row in rows),target),"componentType":component,"count":len(rows),"type":typ}
        doc["accessors"].append(a);return len(doc["accessors"])-1
    for i,role in enumerate(ROLES):
        s=surfaces[role];keys(s,("role","node","material","image_sha256","mirrored","source_triangle_count","triangles"))
        need(all(type(s[k])is str and 0<len(s[k])<=128 for k in ("node","material")) and not names&{s["node"],s["material"]} and s["node"]!=s["material"],"Distinct named role objects/materials")
        names.update((s["node"],s["material"]));need(type(s["mirrored"])is bool and s["image_sha256"]==image_hashes[role],"Exact measured mirror and pigment pin")
        png(images[role]);triangles=s["triangles"];count=s["source_triangle_count"]
        need(type(count)is int and 0<count<=500000 and type(triangles)is list and 0<len(triangles)<=count,"Source indexed triangle budget")
        ids=[t["triangle"] for t in triangles]
        need(all(type(t)is int and 0<=t<count for t in ids) and ids==sorted(set(ids)),"Actual unique sorted triangle IDs")
        need(ids==(selected if role=="Skin" else list(range(count))),"Exact explicit skin subset / complete eyes")
        # Connectivity based on source indexed edges, not position welding.
        need(total_i+3*len(triangles)<=1500000,"Native aggregate index budget before graph")
        first_edge_owner={};adj=[set() for _ in triangles]
        for k,t in enumerate(triangles):
            cs=t["corners"];need(type(cs)is list and len(cs)==3,"Actual corner triple")
            vv=[c["vertex"] for c in cs]
            need(all(type(v)is int for v in vv) and len(set(vv))==3,"Actual indexed source triangle")
            for a,b in zip(vv,vv[1:]+vv[:1]):
                edge=tuple(sorted((a,b)))
                other=first_edge_owner.setdefault(edge,k)
                if other!=k:adj[k].add(other);adj[other].add(k)
        seen={0};queue=[0]
        while queue:
            for j in adj[queue.pop()]-seen:seen.add(j);queue.append(j)
        need(len(seen)==len(triangles),"Disconnected selected surface subset")
        vertices=[];lookup={};indices=[];source_positions={}
        for t in triangles:
            keys(t,("triangle","corners"));need(type(t["corners"])is list and len(t["corners"])==3,"Actual oriented corner triple")
            corners=[transform(c) for c in t["corners"]]
            need(len({c[0] for c in corners})==3,"Distinct source triangle vertices")
            for vertex,position,_,_ in corners:
                need(source_positions.setdefault(vertex,position)==position,"Conflicting position for repeated actual source vertex ID")
            p,q,r=[c[1] for c in corners];u=tuple(y-x for x,y in zip(p,q));v=tuple(y-x for x,y in zip(p,r))
            cross=(u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]);need(sum(x*x for x in cross)>1e-24,"Nondegenerate actual triangle")
            if s["mirrored"]:corners=[corners[0],corners[2],corners[1]]
            for key in corners:
                if key not in lookup:lookup[key]=len(vertices);vertices.append(key)
                indices.append(lookup[key])
        total_v+=len(vertices);total_i+=len(indices);need(total_v<=500000 and total_i<=1500000,"Native aggregate indexed budget")
        pos=[v[1] for v in vertices];norm=[v[2] for v in vertices];uv=[v[3] for v in vertices]
        pa=accessor(pos,"VEC3",5126,"3f",34962);doc["accessors"][pa].update(min=[min(v[k] for v in pos) for k in range(3)],max=[max(v[k] for v in pos) for k in range(3)])
        na=accessor(norm,"VEC3",5126,"3f",34962);ua=accessor(uv,"VEC2",5126,"2f",34962)
        ia=accessor([(j,) for j in indices],"SCALAR",5125,"I",34963)
        doc["nodes"].append({"name":s["node"],"mesh":i});doc["meshes"].append({"name":s["node"]+".mesh","primitives":[{"attributes":{"POSITION":pa,"NORMAL":na,"TEXCOORD_0":ua},"indices":ia,"material":i}]})
        doc["materials"].append({"name":s["material"],"pbrMetallicRoughness":{"baseColorTexture":{"index":i},"metallicFactor":0,"roughnessFactor":.8},"alphaMode":"OPAQUE"})
        doc["images"].append({"bufferView":view(images[role]),"mimeType":"image/png"});doc["textures"].append({"source":i})
        proof[role]={"source_triangles":len(triangles),"export_vertices":len(vertices),"indices":len(indices),"mirrored_source":s["mirrored"],"png_sha256":image_hashes[role]}
    doc["buffers"]=[{"byteLength":len(binary)}];raw=encode(doc,binary);need(len(raw)<=128*1024*1024,"Native GLB byte budget")
    return raw,{"glb_sha256":sha(raw),"role_counts":proof,"native_verified":False,"stageable":False,"art_accepted":False}
