"""Faithful original B25 blink migration + actual editable B05 smile keys.

The eight historical B25 v2 blink targets are copied only from the exact
owner-original signed archive GLB after actual iris/ink/rest streams match.
No missing expressions are inferred, no recovered unrelated topology mapped.
The new smile comes from independently authored editable full B05 Blender
keys on the canonical head and mouth line. Original B05 BIN remains exact.
"""
import argparse
import copy
import hashlib
import json
import math
from pathlib import Path
import shutil
import struct
import tempfile

from preflight_original_dcc_glb import GLB,expect,report
from bind_original_dcc_expressions import bind

B05="06c52a3e2d1ead930b97fb41c3508bb45aa5d24d10f0a0e600b3bf9a8ab74c76"
B25="f00f14308bc02bf7640dcd1cba3369457b0bbb964d5d88312bd5d15d785422f1"
COVERS={f"Fate_EyelidSkin_{part}_{side}" for side in ("L","R") for part in ("Upper","Lower")}
INK={f"Fate_{part}Lid_{side}" for side in ("L","R") for part in ("Upper","Lower")}
EYES={"Fate_Eye_Surface_L","Fate_Eye_Surface_R"}
SMILE={"Fate_Head_Base_v01","Fate_MouthLine"}


def sha(b):return hashlib.sha256(b).hexdigest()


def nodes(g):return {n["name"]:(i,n) for i,n in enumerate(g.doc["nodes"]) if "mesh" in n}
def primitive(g,name):
    i,n=nodes(g)[name];m=g.doc["meshes"][n["mesh"]]
    expect(len(m["primitives"])==1,f"{name}: unique primitive required")
    return i,n,m,m["primitives"][0]

def stream(g,i):
    a=g.doc["accessors"][i]
    return (a["type"],a["componentType"],list(g.accessor(i,a["type"],[a["componentType"]],morph="sparse" in a)[2]))

def same_base(a,b,name):
    _,an,am,x=primitive(a,name);_,bn,bm,y=primitive(b,name)
    expect(x["attributes"].keys()==y["attributes"].keys() and an["skin"]==bn["skin"] and
           all(stream(a,i)==stream(b,y["attributes"][k]) for k,i in x["attributes"].items()) and
           stream(a,x["indices"])==stream(b,y["indices"]) and
           a.doc["materials"][x["material"]]["name"]==b.doc["materials"][y["material"]]["name"],
           f"{name}: exact neutral geometry/skin/UV/index/material streams mismatch")

def rig(g):
    ns=g.doc["nodes"];s=g.doc["skins"]
    expect(len(s)==1,"Exactly one original rig skin required")
    parents={i:n["name"] for n in ns for i in n.get("children",[])}
    return ([(ns[i]["name"],parents.get(i),{k:ns[i].get(k) for k in ("matrix","translation","rotation","scale")})
             for i in s[0]["joints"]],stream(g,s[0]["inverseBindMatrices"]))

class Append:
    def __init__(self,base):
        self.d=copy.deepcopy(base.doc);self.b=bytearray(base.buf);self.views={};self.accessors={}
    def view(self,g,i):
        key=(id(g),i)
        if key not in self.views:
            v,off,size=g.view(i);v=copy.deepcopy(v)
            self.b.extend(b"\0"*((-len(self.b))%4));v["byteOffset"]=len(self.b)
            self.b.extend(g.buf[off:off+size]);self.views[key]=len(self.d["bufferViews"])
            self.d["bufferViews"].append(v)
        return self.views[key]
    def accessor(self,g,i):
        key=(id(g),i)
        if key in self.accessors:return self.accessors[key]
        a=copy.deepcopy(g.doc["accessors"][i])
        expect("bufferView" in a or "sparse" in a,"Explicit original/accessor source data required")
        if "bufferView" in a:a["bufferView"]=self.view(g,a["bufferView"])
        if "sparse" in a:
            # Blender's own authored smile exports sparse morph deltas.
            # Preserve the actual source sparse indices and values exactly.
            for part in ("indices","values"):
                ref=a["sparse"][part]
                ref["bufferView"]=self.view(g,ref["bufferView"])
        self.accessors[key]=len(self.d["accessors"]);self.d["accessors"].append(a)
        return self.accessors[key]
    def finish(self):
        self.d["buffers"][0]["byteLength"]=len(self.b)
        self.b.extend(b"\0"*((-len(self.b))%4))
        j=json.dumps(self.d,separators=(",",":"),allow_nan=False).encode();j+=b" "*((-len(j))%4)
        return struct.pack("<4s4I",b"glTF",2,28+len(j)+len(self.b),len(j),0x4e4f534a)+j+struct.pack("<2I",len(self.b),0x004e4942)+self.b


def migrate(base_raw,legacy_raw,smile_raw,smile_receipt):
    expect(sha(base_raw)==B05 and sha(legacy_raw)==B25,"Exact original B05 and archived B25 GLB hashes required")
    expect(smile_receipt["source_glb_sha256"]==B05 and smile_receipt["smile_glb_sha256"]==sha(smile_raw) and
           smile_receipt["kind"]=="original_full_head_editable_smile_diagnostic" and smile_receipt["art_accepted"] is False,
           "Original editable smile source receipt mismatch")
    a,b,c=map(GLB,(base_raw,legacy_raw,smile_raw))
    expect(rig(a)==rig(b)==rig(c),"Exact original joint names, rest hierarchy and inverse binds required")
    expect(nodes(a).keys()==nodes(c).keys(),"Editable smile changed original mesh owners")
    for name in nodes(a):
        same_base(a,c,name)
        _,_,m,x=primitive(a,name);_,_,n,y=primitive(c,name)
        names=m.get("extras",{}).get("targetNames",[]);new=n.get("extras",{}).get("targetNames",[])
        expect(new==names+(["Original_Smile"] if name in SMILE else []),"Smile changed existing static identity catalog")
        for t,u in zip(x.get("targets",[]),y.get("targets",[])):
            expect(t.keys()==u.keys() and all(stream(a,i)==stream(c,u[k]) for k,i in t.items()),"Smile changed original identity target")
    for name in EYES|INK:same_base(a,b,name)
    # Original B25 neutral head differs from B05 in other authored regions,
    # but migrated lids/iris must be attached to the exact same eye aperture.
    # Check topology and the spatial neighbourhood of each actual iris;
    # this is evidence of correspondence, not an index remapping.
    _,_,_,ah=primitive(a,"Fate_Head_Base_v01");_,_,_,bh=primitive(b,"Fate_Head_Base_v01")
    expect(stream(a,ah["indices"])==stream(b,bh["indices"]) and
           stream(a,ah["attributes"]["TEXCOORD_0"])==stream(b,bh["attributes"]["TEXCOORD_0"]),
           "Historical original head aperture topology/UV mismatch")
    av=stream(a,ah["attributes"]["POSITION"])[2];bv=stream(b,bh["attributes"]["POSITION"])[2]
    expect(len(av)==len(bv),"Historical original head vertex count mismatch")
    aperture_neighbourhood=set()
    for name in EYES:
        _,_,_,eye=primitive(a,name);p=stream(a,eye["attributes"]["POSITION"])[2]
        low=[min(v[i] for v in p) for i in range(3)];high=[max(v[i] for v in p) for i in range(3)]
        for i,v in enumerate(av):
            if low[0]-.003<=v[0]<=high[0]+.003 and low[1]-.003<=v[1]<=high[1]+.003 and v[2]>=low[2]-.008:
                aperture_neighbourhood.add(i)
    expect(len(aperture_neighbourhood)>50 and all(av[i]==bv[i] for i in aperture_neighbourhood),
           "Historical eyelid transfer rejected: actual eye-adjacent neutral head geometry differs")

    oldext=b.doc.get("extensions",{}).get("FATE_npr_expression",{})
    expect(oldext.get("version")==2 and len(oldext.get("blink",[]))==8,"Exact historical v2 blink binding required")
    legacy_owners={n["name"] for _,n in nodes(b).values() if n["mesh"] in oldext["blink"]}
    expect(legacy_owners==COVERS|INK,"Historical original blink owner set changed")
    ap=Append(a);d=ap.d;maps={"blink":[],"smile":[]};legacy_checks=[]
    for name in sorted(INK|COVERS):
        _,n,m,p=primitive(b,name)
        expect(m.get("extras",{}).get("targetNames")==["FATE_EXP_Blink"] and m.get("weights")==[0.] and
               len(p.get("targets",[]))==1 and set(p["targets"][0])=={"POSITION"},"Original historical blink layout changed")
        target=p["targets"][0]["POSITION"]
        if name in INK:
            _,bn,_,_=primitive(a,name);dst=d["meshes"][bn["mesh"]]
            expect(not dst["primitives"][0].get("targets"),"Existing ink dynamic target collision")
        else:
            expect(name not in nodes(a),"Unexpected historical eyelid cover already exists")
            parent=next(x["name"] for x in b.doc["nodes"] if n is not None and nodes(b)[name][0] in x.get("children",[]))
            expect(parent=="Fate_HeadRig_v01" and n.get("skin")==0 and set(n)=={"mesh","name","skin"},"Unexpected original cover bind transform")
            newnode=copy.deepcopy(n);newnode["mesh"]=len(d["meshes"])
            dst=copy.deepcopy(m);p0=dst["primitives"][0]
            p0["attributes"]={k:ap.accessor(b,i) for k,i in p["attributes"].items()}
            p0["indices"]=ap.accessor(b,p["indices"])
            slot=b.doc["materials"][p["material"]]["name"]
            materials=[i for i,x in enumerate(d["materials"]) if x["name"]==slot]
            expect(slot=="Fate_Head_Skin" and len(materials)==1,"Unexpected cover canonical Skin role")
            p0["material"]=materials[0]
            parentnode=next(x for x in d["nodes"] if x.get("name")==parent)
            parentnode.setdefault("children",[]).append(len(d["nodes"]))
            d["nodes"].append(newnode);d["meshes"].append(dst)
        dst["primitives"][0]["targets"]=[{"POSITION":ap.accessor(b,target)}]
        dst["weights"]=[0.];dst.setdefault("extras",{})["targetNames"]=["FATE_EXP_Blink"]
        maps["blink"].append({"node":name,"authored_target":"FATE_EXP_Blink"})
        delta=stream(b,target)[2]
        legacy_checks.append({"node":name,"vertices":len(delta),"max_displacement_m":max(math.sqrt(sum(x*x for x in v)) for v in delta)})
    for name in sorted(SMILE):
        _,n,m,p=primitive(c,name);_,base_node,_,_=primitive(a,name);dst=d["meshes"][base_node["mesh"]]
        index=m["extras"]["targetNames"].index("Original_Smile")
        target=p["targets"][index]
        expect(set(target)=={"POSITION"},"Editable smile must be real position-only key")
        dst["primitives"][0].setdefault("targets",[]).append({"POSITION":ap.accessor(c,target["POSITION"])})
        dst.setdefault("extras",{}).setdefault("targetNames",[]).append("Original_Smile")
        dst.setdefault("weights",[0.]*(len(dst["primitives"][0]["targets"])-1)).append(0.)
        maps["smile"].append({"node":name,"authored_target":"Original_Smile"})
    raw,preflight=bind(ap.finish(),{"version":1,"expressions":maps})
    q=GLB(raw);expect(bytes(q.buf[:len(a.buf)])==bytes(a.buf),"Original B05 BIN changed")
    for name in nodes(a):same_base(a,q,name)
    for name in COVERS|INK:
        same_base(b,q,name)
        _,_,_,x=primitive(b,name);_,_,_,y=primitive(q,name)
        expect(stream(b,x["targets"][0]["POSITION"])==stream(q,y["targets"][0]["POSITION"]),
               "Historical original blink delta not exact")
    for name in SMILE:
        _,_,m,x=primitive(c,name);_,_,n,y=primitive(q,name)
        expect(stream(c,x["targets"][m["extras"]["targetNames"].index("Original_Smile")]["POSITION"])==
               stream(q,y["targets"][n["extras"]["targetNames"].index("FATE_EXP_Smile")]["POSITION"]),
               "Editable original smile delta not exact")
    receipt={"schema":1,"kind":"original_full_head_v3_expression_diagnostic","source_glb_sha256":B05,
             "legacy_b25_glb_sha256":B25,"editable_smile_glb_sha256":sha(smile_raw),"glb_sha256":sha(raw),
             "rig_rest_preserved":True,"original_neutral_streams_exact":len(nodes(a)),"original_binary_prefix_exact":True,"eye_aperture_neutral_neighbourhood_vertices_exact":len(aperture_neighbourhood),
             "historical_blink_delta_exact":legacy_checks,"smile_source_deltas_exact":True,
             "expression_mapping":maps,"preflight":preflight,"art_accepted":False,
             "native_loader_verified":False,"native_cook_verified":False}
    return raw,receipt


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("base",type=Path);p.add_argument("legacy",type=Path)
    p.add_argument("smile_dir",type=Path);p.add_argument("output",type=Path);a=p.parse_args()
    expect(a.output.parent.is_dir() and not a.output.exists() and not a.output.is_symlink(),"Choose fresh private output")
    r=json.loads((a.smile_dir/"smile-authoring-receipt.json").read_text())
    raw,receipt=migrate(a.base.read_bytes(),a.legacy.read_bytes(),(a.smile_dir/"smile-source.glb").read_bytes(),r)
    with tempfile.TemporaryDirectory(prefix=".fate-full-head-",dir=a.output.parent) as folder:
        stage=Path(folder);(stage/"character.glb").write_bytes(raw)
        (stage/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
        a.output.mkdir();moved=[]
        try:
            for f in stage.iterdir():dest=a.output/f.name;f.rename(dest);moved.append(dest)
        except BaseException:
            for f in reversed(moved):f.rename(stage/f.name)
            a.output.rmdir();raise
    print(json.dumps(receipt,indent=2))

if __name__=="__main__":main()
