"""Strict independent raw-GLB/source-witness comparison (neutral, review only).

No Blender, native import, signing, scene admission or source mutation.
The caller must independently measure and pin the source witness and GLB.
A SHA and this comparison establish byte identity/correspondence, not trust.
"""
import hashlib
import json
import math
import struct
import sys
from pathlib import Path

# Reuse existing pure dense GLB accessor decoder. No Blender import.
try:
    from preflight_original_dcc_glb import GLB, expect, array_item
except ModuleNotFoundError:
    sys.path.insert(0,str(Path(__file__).resolve().parent.parent))
    from preflight_original_dcc_glb import GLB, expect, array_item

SCHEMA="fate.artist.generic-multisurface-source-witness.v1"
EPS=2e-5
WEIGHT_EPS=2e-6
MAX_NODES=1024
MAX_SURFACES=16
MAX_VERTICES=196608
MAX_INDICES=393216
MAX_WITNESS=32*1024*1024
I=(1.,0.,0.,0.,0.,1.,0.,0.,0.,0.,1.,0.,0.,0.,0.,1.)

def sha(raw):return hashlib.sha256(raw).hexdigest()
def digest_string(s):return type(s) is str and len(s)==64 and all(c in "0123456789abcdef" for c in s)
def need(x,msg):expect(x,msg)
def number(x):return type(x) in (int,float) and abs(x)<=1e12 and math.isfinite(x)
def ident(x):return type(x) is str and 0<len(x)<=128 and all(c.isascii() and (c.isalnum() or c in "-_.:") for c in x)
def label(x):return type(x) is str and 0<len(x.encode("utf-8"))<=128 and all(ord(c)>=32 for c in x)
def shape(x,required,optional=()):
    need(type(x) is dict and set(required)<=set(x)<=set(required)|set(optional),"Unexpected or missing object member")
def arr(x,lo,hi):
    need(type(x)is list and lo<=len(x)<=hi,"Array count outside review bound")
    return x
def vector(x,n):
    need(type(x) in (list,tuple) and len(x)==n and all(number(v) for v in x),"Invalid finite vector")
    return tuple(x)
def close(a,b,eps=EPS):return len(a)==len(b) and all(number(x) and number(y) and abs(x-y)<=eps for x,y in zip(a,b))
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def multiply(a,b):return tuple(sum(a[4*k+r]*b[4*c+k] for k in range(4)) for c in range(4) for r in range(4))
def rigid(x):
    m=vector(x,16);cols=[m[4*c:4*c+3] for c in range(3)]
    need(close((m[3],m[7],m[11],m[15]),(0,0,0,1)) and all(abs(dot(cols[i],cols[j])-(1 if i==j else 0))<=EPS for i in range(3) for j in range(3)) and abs(dot(cross(cols[0],cols[1]),cols[2])-1)<=EPS,"Nonrigid rest/bind matrix")
    return m
def local(n):
    if "matrix" in n:
        need(not set(n)&{"translation","rotation","scale"},"Ambiguous transform")
        return rigid(n["matrix"])
    t=vector(n.get("translation",[0,0,0]),3);x,y,z,w=vector(n.get("rotation",[0,0,0,1]),4)
    need(abs(x*x+y*y+z*z+w*w-1)<=EPS and close(vector(n.get("scale",[1,1,1]),3),(1,1,1)),"Only proper rigid TRS supported")
    return rigid((1-2*(y*y+z*z),2*(x*y+w*z),2*(x*z-w*y),0,
                  2*(x*y-w*z),1-2*(x*x+z*z),2*(y*z+w*x),0,
                  2*(x*z+w*y),2*(y*z-w*x),1-2*(x*x+y*y),0,*t,1))
def strict(raw,limit):
    need(type(raw)is bytes and 0<len(raw)<=limit,"JSON byte budget")
    def pairs(rows):
        result={}
        for k,v in rows:
            need(k not in result,"Duplicate JSON member")
            result[k]=v
        return result
    def bad(_):raise ValueError("Nonfinite JSON token")
    try:
        d=json.loads(raw,object_pairs_hook=pairs,parse_constant=bad)
    except RecursionError as exc:raise ValueError("JSON nesting budget") from exc
    stack=[(d,0)]
    while stack:
        v,depth=stack.pop();need(depth<=32,"JSON nesting budget")
        if type(v)is dict:stack.extend((x,depth+1) for x in v.values())
        elif type(v)is list:stack.extend((x,depth+1) for x in v)
        elif type(v) in (int,float):need(number(v),"Nonfinite or excessive JSON number")
    return d

def stable_weights(x,allowed,exclusive=None):
    need(type(x)is dict and 1<=len(x)<=4 and set(x)<=allowed and all(number(w) and 0<w<=1 for w in x.values()) and abs(sum(x.values())-1)<=WEIGHT_EPS,"Invalid source or raw positive named weights")
    if exclusive is not None:need(x=={exclusive:1},"Exclusive surface requires exact unit owner")
    return x

def cycle(t):
    t=tuple(t);return min(t[i:]+t[:i] for i in range(len(t)))

def source(w):
    shape(w,("schema","source_kind","source_sha256","nodes","surfaces"))
    need(w["schema"]==SCHEMA and w["source_kind"] in ("abstract-authored","externally-measured") and digest_string(w["source_sha256"]),"Explicit independent witness provenance")
    nodes={};names=set()
    for n in arr(w["nodes"],1,MAX_NODES):
        shape(n,("id","node","kind","parent","world"))
        need(ident(n["id"]) and label(n["node"]) and n["id"] not in nodes and n["node"] not in names and n["kind"] in ("structural","deform","surface"),"Duplicate or invalid source node ID/name/kind")
        rigid(n["world"]);nodes[n["id"]]=n;names.add(n["node"])
    for k,n in nodes.items():
        p=n["parent"];need(p is None or (ident(p) and p in nodes and p!=k),"Invalid source parent")
    for k,n in nodes.items():
        p=n["parent"];seen={k}
        while p is not None:
            need(p not in seen,"Cyclic source graph");seen.add(p);p=nodes[p]["parent"]
    deform={k for k,n in nodes.items() if n["kind"]=="deform"}
    need(deform,"No declared deform nodes")
    surfaces={};owned=set();positive_nodes=set();total_v=total_i=0
    for s in arr(w["surfaces"],1,MAX_SURFACES):
        shape(s,("id","node","palette","allowed","exclusive","material","vertices","triangles"))
        k=s["id"];n=s["node"]
        need(ident(k) and k not in surfaces and ident(n) and n in nodes and nodes[n]["kind"]=="surface" and n not in owned,"Duplicate/invalid source surface owner")
        owned.add(n);surfaces[k]=s
        for field in ("palette","allowed"):
            l=arr(s[field],1,MAX_NODES);need(all(ident(x) and x in deform for x in l) and len(set(l))==len(l),"Invalid explicit palette/domain")
        need(set(s["allowed"])<=set(s["palette"]),"Allowed joints absent from actual target palette")
        ex=s["exclusive"];need(ex is None or (ident(ex) and set(s["allowed"])=={ex}),"Invalid exclusive owner")
        m=s["material"];shape(m,("name","base_color"));need(label(m["name"]) and all(0<=q<=1 for q in vector(m["base_color"],4)) and m["base_color"][3]==1,"Expected neutral opaque source material")
        vv=arr(s["vertices"],3,MAX_VERTICES);tt=arr(s["triangles"],1,MAX_INDICES//3)
        total_v+=len(vv);total_i+=3*len(tt);need(total_v<=MAX_VERTICES and total_i<=MAX_INDICES,"Aggregate source geometry budget")
        for v in vv:
            shape(v,("position","normal","uv","weights"))
            vector(v["position"],3);normal=vector(v["normal"],3);need(abs(dot(normal,normal)-1)<=EPS,"Expected unit source normal")
            vector(v["uv"],2);stable_weights(v["weights"],set(s["allowed"]),ex);positive_nodes.update(v["weights"])
        used=set();keys=set()
        for tri in tt:
            need(type(tri)is list and len(tri)==3 and all(type(i)is int and 0<=i<len(vv) for i in tri) and len(set(tri))==3,"Invalid source index")
            corners=tuple(corner(vv[i]) for i in tri);key=cycle(corners)
            need(len(set(corners))==3 and key not in keys,"Duplicate/ambiguous source triangle")
            nondegenerate([vv[i]["position"] for i in tri]);keys.add(key);used.update(tri)
        need(used==set(range(len(vv))),"Loose source vertex")
    need(owned=={i for i,n in nodes.items() if n["kind"]=="surface"},"Unowned source surface")
    ex=[s["exclusive"] for s in surfaces.values() if s["exclusive"] is not None]
    need(len(ex)==len(set(ex)),"Aliased exclusive source joint")
    for s in surfaces.values():
        need(not (set(s["allowed"])-({s["exclusive"]} if s["exclusive"] else set()))&set(ex),"Foreign exclusive joint domain")
    need(set().union(*(set(s["palette"]) for s in surfaces.values()))==deform and positive_nodes==deform,"Unused declared deform node or positive weight")
    return nodes,surfaces

def corner(v):return tuple(v["position"])+tuple(v["normal"])+tuple(v["uv"])
def nondegenerate(v):
    a,b,c=v;u=tuple(y-x for x,y in zip(a,b));w=tuple(y-x for x,y in zip(a,c));n=cross(u,w)
    need(dot(n,n)>1e-24,"Degenerate indexed triangle")
def read_material(m,expected):
    shape(m,("name",),("pbrMetallicRoughness","alphaMode","doubleSided"))
    need(m["name"]==expected["name"] and m.get("alphaMode","OPAQUE")=="OPAQUE" and type(m.get("doubleSided",False))is bool,"Actual neutral material differs")
    p=m.get("pbrMetallicRoughness",{});shape(p,(),("baseColorFactor","metallicFactor","roughnessFactor"))
    rgba=vector(p.get("baseColorFactor",[1,1,1,1]),4)
    need(all(0<=x<=1 for x in rgba) and close(rgba,expected["base_color"],WEIGHT_EPS) and rgba[3]==1,"Actual neutral base color differs")
    need(all(number(p.get(k,1)) and 0<=p.get(k,1)<=1 for k in ("metallicFactor","roughnessFactor")),"Invalid neutral factor")

def verify(raw,witness_raw,expected_glb_sha,expected_witness_sha,*,_texture_review=None):
    need(type(raw)is bytes and 28<=len(raw)<=64*1024*1024 and digest_string(expected_glb_sha) and sha(raw)==expected_glb_sha,"GLB exact byte pin required")
    need(type(witness_raw)is bytes and 0<len(witness_raw)<=MAX_WITNESS and digest_string(expected_witness_sha) and sha(witness_raw)==expected_witness_sha,"Witness exact byte pin required")
    w=strict(witness_raw,MAX_WITNESS);nodes,surfaces=source(w)
    # Check strict duplicate-key JSON independently before existing GLB accessor reader.
    jsize=struct.unpack_from("<I",raw,12)[0];need(jsize<=len(raw)-28,"Invalid JSON chunk length")
    d=strict(raw[20:20+jsize],64*1024*1024)
    fields=("asset","scene","scenes","nodes","meshes","skins","materials","buffers","bufferViews","accessors")
    if _texture_review is None:shape(d,fields)
    else:shape(d,fields+("images","textures"),("samplers",))
    buf=arr(d["buffers"],1,1)[0];shape(buf,("byteLength",))
    need(type(buf["byteLength"])is int and buf["byteLength"]>0,"Invalid embedded buffer length")
    g=GLB(raw)
    shape(d["asset"],("version",),("generator","copyright"))
    need(d["asset"]["version"]=="2.0" and all(label(d["asset"][k]) for k in ("generator","copyright") if k in d["asset"]),"Unsupported GLB asset header")
    need(type(d["scene"])is int and d["scene"]==0,"Single explicit selected scene")
    scene=arr(d["scenes"],1,1)[0];shape(scene,("nodes",),("name",));need("name" not in scene or label(scene["name"]),"Invalid optional scene name")
    raw_nodes=arr(d["nodes"],1,MAX_NODES);byname={n["node"]:k for k,n in nodes.items()};actual=[];parents={}
    for i,n in enumerate(raw_nodes):
        shape(n,("name",),("children","matrix","translation","rotation","scale","mesh","skin"))
        need(label(n["name"]) and n["name"] in byname,"Unknown actual node")
        actual.append(byname[n["name"]]);local(n)
        for j in arr(n.get("children",[]),0,MAX_NODES):
            array_item(raw_nodes,j,"child");need(j!=i and j not in parents,"Duplicate/self/aliased child");parents[j]=i
    need(len(actual)==len(set(actual))==len(nodes),"Actual exact node inventory")
    roots=arr(scene["nodes"],1,MAX_NODES)
    need(all(type(i)is int and 0<=i<len(actual) for i in roots) and len(set(roots))==len(roots) and set(roots)==set(range(len(actual)))-set(parents),"Actual scene graph closure")
    # Match exact parent names before ancestor traversal, then finite rigid world.
    worlds={}
    for i,k in enumerate(actual):
        n=nodes[k];p=parents.get(i);need(n["parent"]==(actual[p] if p is not None else None),"Actual source parent differs")
        need(("mesh" in raw_nodes[i])==("skin" in raw_nodes[i])==(n["kind"]=="surface"),"Unskinned or unexpected mesh owner")
        chain=[];seen=set();j=i
        while j not in worlds:
            need(j not in seen,"Actual cyclic graph");seen.add(j);chain.append(j)
            if j not in parents:break
            j=parents[j]
        for j in reversed(chain):
            m=local(raw_nodes[j]);worlds[j]=rigid(multiply(worlds[parents[j]],m) if j in parents else m)
            need(close(worlds[j],nodes[actual[j]]["world"]),"Actual rest world differs from source")
    meshes=arr(d["meshes"],1,MAX_SURFACES);skins=arr(d["skins"],1,MAX_SURFACES);mats=arr(d["materials"],1,MAX_SURFACES)
    access=arr(d["accessors"],1,MAX_SURFACES*7);views=arr(d["bufferViews"],1,MAX_SURFACES*(7 if _texture_review is None else 8))
    for vi,v in enumerate(views):
        shape(v,("buffer","byteLength"),("byteOffset","target"))
        need(type(v["buffer"])is int and v["buffer"]==0 and ("target" not in v or type(v["target"]) is int and v["target"] in (34962,34963)),"Invalid buffer owner/target")
        g.view(vi)
    seen_a=set();seen_v=set();seen_m=set();seen_s=set();seen_mat=set();skin_data={};ranges={};access_roles={};view_roles={};view_access={}
    if _texture_review is not None:_texture_review.begin(d,g,views,seen_v,ranges,view_roles)
    # Initial review subset is tightly packed dense streams. Require every
    # declared byte view to be consumed exactly, with only up to three zero
    # alignment bytes outside views. No hidden unreferenced BIN payload.
    def unpack(i,kind,allowed,limit,role):
        a=array_item(access,i,"accessor")
        shape(a,("bufferView","componentType","count","type"),("byteOffset","min","max","normalized"))
        need(type(a["componentType"])is int and ("normalized" not in a or a["normalized"] is False),"Only raw unnormalized accessor")
        if role=="POSITION":need("min" in a and "max" in a,"POSITION requires explicit min/max")
        v=a["bufferView"];view=array_item(views,v,"view")
        category="bind" if role=="inverse-bind" else "index" if role=="indices" else "vertex"
        need(access_roles.setdefault(i,role)==role and view_roles.setdefault(v,category)==category,"Incompatible accessor or bufferView role alias")
        need(view_access.setdefault(v,i)==i,"Dense bufferView must have one distinct accessor")
        target=view.get("target")
        need("target" not in view or category!="bind" and target==(34963 if category=="index" else 34962),"Invalid semantic bufferView target")
        seen_a.add(i);seen_v.add(v)
        n,c,rows=g.accessor(i,kind,allowed);need(n<=limit,"Accessor review budget")
        count={"SCALAR":1,"VEC2":2,"VEC3":3,"VEC4":4,"MAT4":16}[kind]
        width=count*{5121:1,5123:2,5125:4,5126:4}[c]
        view,start,size=g.view(v);off=a.get("byteOffset",0)
        if category=="vertex":need(off%4==0 and (start+off)%4==0,"Vertex attribute requires relative and absolute 4-byte alignment")
        need(off+n*width<=size,"Initial review requires tightly packed dense accessors")
        ranges.setdefault(v,{})[i]=(off,off+n*width)
        out=list(rows);need(all(all(number(x) for x in row) for row in out),"Nonfinite actual accessor")
        for k,fn in (("min",min),("max",max)):
            if k in a:
                q=vector(a[k],len(out[0]));need(close(q,tuple(fn(row[z] for row in out) for z in range(len(q)))),"Actual accessor extent metadata differs")
        return out
    for si,s in enumerate(skins):
        shape(s,("joints","inverseBindMatrices"),("skeleton","name"));need("name" not in s or label(s["name"]),"Invalid optional skin name")
        jj=arr(s["joints"],1,MAX_NODES)
        need(all(type(j)is int and 0<=j<len(actual) and nodes[actual[j]]["kind"]=="deform" for j in jj) and len(set(jj))==len(jj),"Invalid actual deform palette")
        if "skeleton" in s:
            root=s["skeleton"];array_item(raw_nodes,root,"skeleton")
            for j in jj:
                while j!=root and j in parents:j=parents[j]
                need(j==root,"Skin skeleton not common ancestor")
        ib=unpack(s["inverseBindMatrices"],"MAT4",[5126],MAX_NODES,"inverse-bind")
        need(len(ib)==len(jj),"Actual inverse bind count")
        skin_data[si]=(jj,[rigid(x) for x in ib])
    raw_v=raw_i=0;correspondence=[]
    ids={k:i for i,k in enumerate(actual)}
    ex={s["exclusive"] for s in surfaces.values() if s["exclusive"] is not None}
    material_names=set()
    for m in mats:
        need(type(m)is dict and label(m.get("name")) and m["name"] not in material_names,"Duplicate/invalid actual material name");material_names.add(m["name"])
    for sid,s in surfaces.items():
        i=ids[s["node"]];n=raw_nodes[i];mi=n["mesh"];si=n["skin"];mesh=array_item(meshes,mi,"mesh");array_item(skins,si,"skin")
        need(mi not in seen_m,"Aliased actual mesh owner");seen_m.add(mi);seen_s.add(si)
        jj,ib=skin_data[si];pal=[actual[j] for j in jj]
        need(set(pal)==set(s["palette"]),"Actual palette differs from explicit source owner")
        for j,m in zip(jj,ib):need(close(multiply(worlds[j],m),worlds[i]),"Actual inverse bind not mesh owner world")
        shape(mesh,("primitives",),("name",));need("name" not in mesh or label(mesh["name"]),"Invalid optional mesh name");p=arr(mesh["primitives"],1,1)[0]
        shape(p,("attributes","indices","material"),("mode",));need(type(p.get("mode",4))is int and p.get("mode",4)==4,"Only indexed triangles")
        mat=p["material"];material=array_item(mats,mat,"material")
        if _texture_review is None:read_material(material,s["material"])
        else:_texture_review.material(sid,material,s["material"])
        seen_mat.add(mat)
        a=p["attributes"];shape(a,("POSITION","NORMAL","TEXCOORD_0","JOINTS_0","WEIGHTS_0"))
        pos=unpack(a["POSITION"],"VEC3",[5126],MAX_VERTICES,"POSITION")
        normal=unpack(a["NORMAL"],"VEC3",[5126],MAX_VERTICES,"NORMAL");uv=unpack(a["TEXCOORD_0"],"VEC2",[5126],MAX_VERTICES,"TEXCOORD_0")
        js=unpack(a["JOINTS_0"],"VEC4",[5121,5123],MAX_VERTICES,"JOINTS_0");ws=unpack(a["WEIGHTS_0"],"VEC4",[5126],MAX_VERTICES,"WEIGHTS_0")
        count=len(pos);need(count>=3 and all(len(q)==count for q in (normal,uv,js,ws)),"Actual vertex stream sizes differ")
        ind=[q[0] for q in unpack(p["indices"],"SCALAR",[5121,5123,5125],MAX_INDICES,"indices")]
        raw_v+=count;raw_i+=len(ind);need(raw_v<=MAX_VERTICES and raw_i<=MAX_INDICES and len(ind)%3==0 and all(0<=j<count for j in ind) and set(ind)==set(range(count)),"Actual indexed coverage or total budget")
        observed=[]
        for j in range(count):
            need(abs(dot(normal[j],normal[j])-1)<=EPS and all(0<=q<len(pal) for q in js[j]) and all(0<=v<=1 for v in ws[j]) and abs(sum(ws[j])-1)<=WEIGHT_EPS,"Actual raw four slots, normal or unnormalized weights invalid")
            positive=[(pal[q],v) for q,v in zip(js[j],ws[j]) if v>0]
            named=dict(positive);need(len(positive)==len(named),"Duplicate positive joint ID")
            stable_weights(named,set(s["allowed"]),s["exclusive"])
            need(not (set(named)-({s["exclusive"]} if s["exclusive"] else set()))&ex,"Actual foreign exclusive joint")
            observed.append({"position":pos[j],"normal":normal[j],"uv":uv[j],"weights":named})
        # Exact float32 corner identity (source witness must explicitly record
        # target-space exported float32 corners); allow only cyclic winding.
        vv=s["vertices"];lookup={cycle(tuple(corner(vv[j]) for j in tri)):tri for tri in s["triangles"]};seen=set()
        for z in range(0,len(ind),3):
            tri=ind[z:z+3];cc=tuple(corner(observed[j]) for j in tri);key=cycle(cc)
            nondegenerate([pos[j] for j in tri])
            need(len(set(cc))==3 and key in lookup and key not in seen,"Actual triangle corner/winding mismatch")
            seen.add(key);src=lookup[key];source_corners=[corner(vv[j]) for j in src]
            for j,c in zip(tri,cc):
                source_index=src[source_corners.index(c)];expected=vv[source_index]["weights"];got=observed[j]["weights"]
                need(set(got)==set(expected) and all(abs(got[k]-expected[k])<=WEIGHT_EPS for k in expected),"Actual source named weight correspondence differs")
                correspondence.append((sid,source_index,j))
        need(seen==set(lookup),"Actual source triangle omitted")
    if _texture_review is not None:_texture_review.finish()
    need(seen_m==set(range(len(meshes))) and seen_s==set(range(len(skins))) and seen_mat==set(range(len(mats))) and seen_a==set(range(len(access))) and seen_v==set(range(len(views))),"Unused raw mesh/skin/material/accessor/bufferView")
    cursor=0
    bounds=[]
    for vi in seen_v:
        _,start,size=g.view(vi);bounds.append((start,start+size))
        end=0
        for a,b in sorted(ranges[vi].values()):
            need(a==end and b>a,"Overlapping or unconsumed bufferView bytes");end=b
        need(end==size,"Unconsumed bufferView tail")
    for a,b in sorted(bounds):
        need(0<=a-cursor<=3 and not any(g.buf[cursor:a]) and b>a,"Overlapping views or unexpected BIN payload/padding")
        cursor=b
    need(0<=len(g.buf)-cursor<=3 and not any(g.buf[cursor:]),"Unexpected trailing BIN payload")
    return {"schema":"fate.generic-multisurface-raw-comparison.v1","glb_sha256":expected_glb_sha,"witness_sha256":expected_witness_sha,
            "source_sha256":w["source_sha256"],"source_kind":w["source_kind"],"nodes":len(actual),"surfaces":len(surfaces),"skins":len(skins),
            "vertices":raw_v,"triangles":raw_i//3,"corner_matches":len(correspondence),"raw_source_witness_matched":True,
            "native_import_verified":False,"blender_verified":False,"signed":False,"production_admitted":False,"art_accepted":False}
