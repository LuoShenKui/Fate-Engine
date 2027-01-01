"""Technical-only derived private physical GLB marker fixture, no human art.

Reuse exact prior authored synthetic rank/alpha/bangs/reveal/stripe geometry.
Append independent head-bound streams to the final existing non-morph mesh;
original source nodes, skin, all primitive and binary prefixes stay exact.
Only the existing private test closure may call this generator.
"""
import copy
import hashlib
import json
import math
import struct
from pathlib import Path
from make_trio_mono_fixture import actor_glb

ORIGINAL_GLB="b7dadcf02a7a91860bc2f12f80352b33201560869dbb77fa572037c4cc40b4a4"
ORIGINAL_MATERIAL="6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f"
MARKERS={"primary":((255,0,255),False),"alpha":((0,255,255),True),
         "beta":((255,255,0),False),"gamma":((255,128,0),True)}

def digest(raw):return hashlib.sha256(raw).hexdigest()
def decode(raw):
    magic,version,size=struct.unpack_from("<4sII",raw)
    assert (magic,version,size)==(b"glTF",2,len(raw))
    n,j=struct.unpack_from("<I4s",raw,12);assert j==b"JSON"
    doc=json.loads(raw[20:20+n]);m,b=struct.unpack_from("<I4s",raw,20+n)
    assert b==b"BIN\0" and 28+n+m==len(raw) and len(doc["buffers"])==1 and "uri" not in doc["buffers"][0]
    length=doc["buffers"][0]["byteLength"];assert 0<=m-length<=3
    return doc,raw[28+n:28+n+length]

def encode(doc,data):
    doc["buffers"][0]["byteLength"]=len(data)
    text=json.dumps(doc,separators=(",",":"),allow_nan=False).encode()
    text+=b" "*((-len(text))%4);data=bytes(data)+b"\0"*((-len(data))%4)
    return struct.pack("<4sII",b"glTF",2,28+len(text)+len(data))+struct.pack("<I4s",len(text),b"JSON")+text+struct.pack("<I4s",len(data),b"BIN\0")+data

def rows(doc,data,index,fmt):
    a=doc["accessors"][index];v=doc["bufferViews"][a["bufferView"]]
    assert not a.get("sparse") and v["buffer"]==0
    start=v.get("byteOffset",0)+a.get("byteOffset",0);stride=v.get("byteStride",struct.calcsize("<"+fmt))
    assert start+(a["count"]-1)*stride+struct.calcsize("<"+fmt)<=v.get("byteOffset",0)+v["byteLength"]
    return [struct.unpack_from("<"+fmt,data,start+i*stride) for i in range(a["count"])]

def mul(a,b):
    return [sum(a[k*4+i]*b[j*4+k] for k in range(4)) for j in range(4) for i in range(4)]
def transform_point(m,p):
    return tuple(sum(m[4*k+i]*p[k] for k in range(3))+m[12+i] for i in range(3))
def local(node):
    if "matrix" in node:return node["matrix"]
    x,y,z,w=node.get("rotation",(0,0,0,1));sx,sy,sz=node.get("scale",(1,1,1));tx,ty,tz=node.get("translation",(0,0,0))
    return [(1-2*(y*y+z*z))*sx,2*(x*y+z*w)*sx,2*(x*z-y*w)*sx,0,
            2*(x*y-z*w)*sy,(1-2*(x*x+z*z))*sy,2*(y*z+x*w)*sy,0,
            2*(x*z+y*w)*sz,2*(y*z-x*w)*sz,(1-2*(x*x+y*y))*sz,0,tx,ty,tz,1]
def source_anchor(doc,data):
    # Actual exact source positive-Z eye; resolve head joint index through
    # skin palette, not an assumed bone slot. Verify actual bind-world*IBM
    # maps existing mesh coordinates to model rest (identity within float
    # import noise). Thus appended source positions in model rest are valid.
    nodes=doc["nodes"];head=next(i for i,n in enumerate(nodes) if n["name"]=="Fate_Head")
    assert sum(n["name"]=="Fate_Head" for n in nodes)==1
    eye=next(n for n in nodes if n["name"]=="Fate_Eye_Surface_L")
    tail=nodes[86];assert len(nodes)==88 and tail["name"]=="Fate_UpperLid_R" and tail["mesh"]==48 and tail["skin"]==eye["skin"]==0
    assert all(k not in tail for k in ("matrix","translation","rotation","scale"))
    skin=doc["skins"][0];assert len(doc["skins"])==1 and len(skin["joints"])==38
    palette=skin["joints"].index(head)
    ep=doc["meshes"][eye["mesh"]]["primitives"][0]["attributes"]
    for j,w in zip(rows(doc,data,ep["JOINTS_0"],"4B"),rows(doc,data,ep["WEIGHTS_0"],"4f")):
        assert sum(w)==1 and all(i==palette for i,a in zip(j,w) if a>0)
    parents={c:i for i,n in enumerate(nodes) for c in n.get("children",[])}
    def world(i):return mul(world(parents[i]),local(nodes[i])) if i in parents else local(nodes[i])
    ib=rows(doc,data,skin["inverseBindMatrices"],"16f")[palette]
    bind=mul(world(head),ib)
    assert max(abs(x-(1 if i%5==0 else 0)) for i,x in enumerate(bind))<1e-5
    positions=rows(doc,data,ep["POSITION"],"3f")
    bounds=tuple((min(p[i] for p in positions),max(p[i] for p in positions)) for i in range(3))
    assert len(positions)==79 and bounds[2][0]>0
    # Witness only, derived from existing eye envelope; no human design claim.
    # Positive Z ahead of actual eye, same known synthetic local arrangement.
    origin=((bounds[0][0]+bounds[0][1])/2,(bounds[1][0]+bounds[1][1])/2,bounds[2][1]+.015)
    return palette,origin,bind

def derive(raw,marker):
    assert digest(raw)==ORIGINAL_GLB
    old,old_bin=decode(raw);doc=copy.deepcopy(old);data=bytearray(old_bin)
    palette,origin,bind=source_anchor(old,old_bin)
    synthetic,sbin=decode(actor_glb(marker))
    offsets={k:len(doc.get(k,[])) for k in ("samplers","textures","images","materials")}
    for k in offsets:doc.setdefault(k,[])
    def put(raw0,target=None):
        data.extend(b"\0"*((-len(data))%4));off=len(data);data.extend(raw0)
        view={"buffer":0,"byteOffset":off,"byteLength":len(raw0)}
        if target is not None:view["target"]=target
        doc["bufferViews"].append(view);return len(doc["bufferViews"])-1
    def acc(values,fmt,kind,component,target,bounds=False):
        a={"bufferView":put(b"".join(struct.pack("<"+fmt,*v) for v in values),target),
           "componentType":component,"count":len(values),"type":kind}
        if bounds:
            # glTF bounds must reflect stored float32, not Python double.
            rounded=[struct.unpack("<"+fmt,struct.pack("<"+fmt,*v)) for v in values]
            a.update(min=[min(v[i] for v in rounded) for i in range(len(values[0]))],
                     max=[max(v[i] for v in rounded) for i in range(len(values[0]))])
        doc["accessors"].append(a);return len(doc["accessors"])-1
    doc["samplers"]+=copy.deepcopy(synthetic["samplers"])
    for image in synthetic["images"]:
        image=copy.deepcopy(image);v=synthetic["bufferViews"][image["bufferView"]]
        off=v.get("byteOffset",0);image["bufferView"]=put(sbin[off:off+v["byteLength"]]);doc["images"].append(image)
    for texture in synthetic["textures"]:
        texture=copy.deepcopy(texture);texture["source"]+=offsets["images"];texture["sampler"]+=offsets["samplers"];doc["textures"].append(texture)
    for material in synthetic["materials"]:
        material=copy.deepcopy(material);p=material["pbrMetallicRoughness"]
        if "baseColorTexture" in p:p["baseColorTexture"]["index"]+=offsets["textures"]
        assert material["name"] not in {m["name"] for m in doc["materials"]}
        doc["materials"].append(material)
    mesh=doc["meshes"][48];assert len(mesh["primitives"])==1 and "targets" not in mesh["primitives"][0]
    new_primitives=[]
    for primitive in synthetic["meshes"][0]["primitives"]:
        a=primitive["attributes"]
        src=rows(synthetic,sbin,a["POSITION"],"3f")
        pts=[(origin[0]+.12*x,origin[1]+.12*(y-1.49),origin[2]+.12*z) for x,y,z in src]
        normals=rows(synthetic,sbin,a["NORMAL"],"3f");uv=rows(synthetic,sbin,a["TEXCOORD_0"],"2f")
        idx=rows(synthetic,sbin,primitive["indices"],"H")
        assert all(math.isfinite(x) for p in pts for x in p) and all(0<=j[0]<len(pts) for j in idx)
        new_primitives.append({"mode":4,"material":offsets["materials"]+primitive["material"],
          "attributes":{"POSITION":acc(pts,"3f","VEC3",5126,34962,True),"NORMAL":acc(normals,"3f","VEC3",5126,34962),
          "TEXCOORD_0":acc(uv,"2f","VEC2",5126,34962),"JOINTS_0":acc([(palette,palette,palette,palette)]*len(pts),"4B","VEC4",5121,34962),
          "WEIGHTS_0":acc([(1.,0.,0.,0.)]*len(pts),"4f","VEC4",5126,34962)},
          "indices":acc(idx,"H","SCALAR",5123,34963)})
    mesh["primitives"]+=new_primitives
    out=encode(doc,data);actual,actual_bin=decode(out)
    assert actual_bin[:len(old_bin)]==old_bin and len(actual["meshes"])==len(old["meshes"])
    # Whole existing JSON and binary data exactly preserved, apart from
    # permitted array append operations and buffer length.
    check=copy.deepcopy(actual);check["meshes"][48]["primitives"]=check["meshes"][48]["primitives"][:1]
    for k in ("accessors","bufferViews","samplers","textures","materials","images"):check[k]=check[k][:len(old.get(k,[]))]
    check["buffers"]=old["buffers"]
    assert check==old and len(new_primitives)==9 and source_anchor(actual,actual_bin)==(palette,origin,bind)
    return out

def stage_variants(root,base_character,ids,sha,dump):
    """Create only new private files in copied original closure."""
    manifest_path=root/base_character["asset_manifest"];manifest=json.loads(manifest_path.read_text())
    material_path=root/base_character["material_profile"]["path"];material=json.loads(material_path.read_text())
    raw=(manifest_path.parent/manifest["runtime"]["entry"]).read_bytes()
    assert manifest["license"]["id"]=="Fate-Internal-Original" and manifest["license"]["derivatives"] is True and manifest["license"]["redistribution"] is False
    assert manifest["runtime"]["sha256"]==digest(raw)==ORIGINAL_GLB and sha(material_path)==ORIGINAL_MATERIAL
    assert material["version"]==1
    original_consumed={manifest_path.relative_to(root).as_posix(),material_path.relative_to(root).as_posix(),
                       (manifest_path.parent/manifest["runtime"]["entry"]).relative_to(root).as_posix()}
    output={}
    for id in ids:
        marker,flip=MARKERS[id];glb=derive(raw,marker);runtime_sha=digest(glb)
        stem="technical-tagged-"+id
        payload=manifest_path.parent/(stem+".glb");asset_path=manifest_path.parent/(stem+".asset.json");profile_path=material_path.parent/(stem+".material.json")
        assert not any(p.exists() for p in (payload,asset_path,profile_path))
        payload.write_bytes(glb)
        asset=copy.deepcopy(manifest);asset["asset"]["id"]="fate.character.technical-tagged."+id
        asset["asset"]["name"]="Private technical tagged overlay witness"
        asset["runtime"]["entry"]=payload.name;asset["runtime"]["sha256"]=runtime_sha
        asset["provenance"]={"author":"Fate Engine technical tests","source":"Exact private original "+ORIGINAL_GLB+" with appended prior synthetic tagged witness streams; not art"}
        dump(asset_path,asset)
        slots=copy.deepcopy(material["materials"])
        slots.update({"Overlay.Base":{"semantic":"Skin","region":"Face"},"Overlay.Occluder":{"semantic":"Generic","region":""},
          "Overlay.Red":{"semantic":"Eye","region":"","eye_overlay_stack":{"group":"Eye.L","rank":int(flip)}},
          "Overlay.Green":{"semantic":"Generic","region":"Line","eye_overlay_stack":{"group":"Eye.L","rank":int(not flip)}},
          "Overlay.OrdinaryBlue":{"semantic":"Eye","region":""},
          "Trio.Bangs":{"semantic":"Hair","region":"","face_layer":"bangs_occluder"},
          "Trio.Reveal":{"semantic":"Generic","region":"Line","face_layer":"reveal_line"},
          "Trio.OwnBlock":{"semantic":"Generic","region":""}})
        dump(profile_path,{"version":2,"asset_sha256":runtime_sha,"materials":slots})
        deps={p.relative_to(root).as_posix():sha(p) for p in (payload,asset_path,profile_path)}
        output[id]=({"asset_manifest":asset_path.relative_to(root).as_posix(),"asset_manifest_sha256":sha(asset_path),
                     "material_profile":{"path":profile_path.relative_to(root).as_posix(),"sha256":sha(profile_path)}},deps)
    assert len({next(v for k,v in dep.items() if k.endswith(".glb")) for _,dep in output.values()})==len(ids)
    return original_consumed,output
