"""Build new independent topology fixtures and run the actual native importer/cook."""
import copy
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

def build():
    d={"asset":{"version":"2.0"},"nodes":[{"name":"Fate_Head"},{"name":"Other_Joint"}],
       "skins":[{"joints":[0,1]}],"materials":[],"meshes":[],"bufferViews":[],"accessors":[],
       "scenes":[{"nodes":[0,1,2,3,4]}],"scene":0}
    b=bytearray()
    def add(rows,c,t):
        index=len(d["accessors"])
        while len(b)%4:b.append(0)
        start=len(b)
        form={5121:"B",5123:"H",5126:"f"}[c]*{"SCALAR":1,"VEC3":3,"VEC4":4}[t]
        b.extend(b"".join(struct.pack("<"+form,*r) for r in rows))
        vi=len(d["bufferViews"]);d["bufferViews"].append(dict(buffer=0,byteOffset=start,byteLength=len(b)-start))
        d["accessors"].append(dict(bufferView=vi,count=len(rows),type=t,componentType=c))
        return index
    for name,material in (("Fate_BaseBody_v01","Fate_BaseBody_Neutral"),
                          ("Fate_Original_Pleated_Skirt","Fate_Original_Pleated_Skirt"),
                          ("Fate_AuthoredFace","Fate_Head_Skin")):
        face=name=="Fate_AuthoredFace"
        positions=[(0,0,0),(.03,0,0),(0,.03,0)]
        if face:positions +=[(.1,0,0),(.13,0,0),(.1,.03,0)]
        n=len(positions)
        a=dict(POSITION=add(positions,5126,"VEC3"),NORMAL=add([(0,0,1)]*n,5126,"VEC3"),
               JOINTS_0=add([(0,0,0,0)]*n,5121,"VEC4"),WEIGHTS_0=add([(1,0,0,0)]*n,5126,"VEC4"))
        m=len(d["meshes"]);d["nodes"].append(dict(name=name,skin=0,mesh=m))
        d["materials"].append(dict(name=material))
        p=dict(attributes=a,material=m,indices=add([(i,) for i in range(n)],5123,"SCALAR"))
        obj=dict(name=name,primitives=[p])
        if face:
            names=["FATE_ID_Test","FATE_EXP_Blink","FATE_EXP_Smile"]
            obj["extras"]={"targetNames":names}
            obj["weights"]=[0.]*3
            def delta(vertex,value):
                rows=[(0.,0.,0.)]*n;rows[vertex]=value
                return {"POSITION":add(rows,5126,"VEC3")}
            p["targets"]=[delta(1,(.001,0,0)),delta(0,(0,.002,0)),delta(3,(.002,0,0))]
        d["meshes"].append(obj)
    d["extensionsUsed"]=["FATE_npr_expression"]
    d["extensions"]={"FATE_npr_expression":{"version":3,"expressions":{
        "blink":[{"node":"Fate_AuthoredFace","target":"FATE_EXP_Blink"}],
        "smile":[{"node":"Fate_AuthoredFace","target":"FATE_EXP_Smile"}]}}}
    return d,b

def wire(d,b):
    d["buffers"]=[{"byteLength":len(b)}]
    j=json.dumps(d,separators=(",",":")).encode();j+=b" "*((-len(j))%4)
    b=bytes(b)+b"\0"*((-len(b))%4)
    return struct.pack("<4s4I",b"glTF",2,28+len(j)+len(b),len(j),0x4e4f534a)+j+struct.pack("<2I",len(b),0x004e4942)+b

def main(exe,legacy=None):
    d,b=build()
    with tempfile.TemporaryDirectory() as tmp:
        for case in ("valid","missing-binding","unknown-target","duplicate-bind","identity-alias",
                     "overlap","triangle-reversal","not-head-rigid","nonzero-default","missing-metadata"):
            doc=copy.deepcopy(d);buf=bytearray(b)
            group=doc["extensions"]["FATE_npr_expression"]["expressions"]
            face=doc["meshes"][2]
            p=face["primitives"][0]
            def offset(a):
                return doc["bufferViews"][doc["accessors"][a]["bufferView"]]["byteOffset"]
            if case=="missing-binding":group.pop("smile")
            elif case=="unknown-target":group["blink"][0]["target"]="FATE_EXP_Other"
            elif case=="duplicate-bind":group["blink"].append(dict(group["blink"][0]))
            elif case=="identity-alias":group["blink"][0]["target"]="FATE_ID_Test"
            elif case=="overlap":
                struct.pack_into("<f",buf,offset(p["targets"][2]["POSITION"]),.001)
            elif case=="triangle-reversal":
                # Scale base x extent down while retaining a small delta
                # within the 25mm budget, so a genuine triangle inverts.
                struct.pack_into("<f",buf,offset(p["attributes"]["POSITION"])+12,.001)
                struct.pack_into("<3f",buf,offset(p["targets"][1]["POSITION"]),.002,0.,0.)
            elif case=="not-head-rigid":
                buf[offset(p["attributes"]["JOINTS_0"])]=1
            elif case=="nonzero-default":face["weights"][1]=.5
            elif case=="missing-metadata":
                doc.pop("extensions");doc.pop("extensionsUsed")
            path=Path(tmp)/f"{case}.glb";path.write_bytes(wire(doc,buf))
            subprocess.run([exe,str(path),"valid" if case=="valid" else "reject"],check=True)
        # Use the real DCC binder entry point on an ordinary explicit
        # Blender-style target-named GLB, then run the same native proof.
        tool=Path(__file__).resolve().parents[1]/"authoring/character/bind_original_dcc_expressions.py"
        plain=copy.deepcopy(d)
        plain.pop("extensions");plain.pop("extensionsUsed")
        plain["meshes"][2]["extras"]["targetNames"]=["FATE_ID_Test","Original_Blink","Original_Smile"]
        src=Path(tmp)/"unbound.glb";src.write_bytes(wire(plain,b))
        initial=src.read_bytes()
        mapping={"version":1,"expressions":{
            "blink":[{"node":"Fate_AuthoredFace","authored_target":"Original_Blink"}],
            "smile":[{"node":"Fate_AuthoredFace","authored_target":"Original_Smile"}]}}
        recipe=Path(tmp)/"bindings.json";recipe.write_text(json.dumps(mapping))
        dest=Path(tmp)/"explicitly-bound.glb"
        run=subprocess.run([sys.executable,"-B",str(tool),str(src),str(recipe),str(dest)],
                           capture_output=True,text=True,check=True)
        receipt=json.loads(run.stdout)
        assert receipt["checks_pass"] and receipt["inventory"]["authored_expression_bindings"]==2
        assert not receipt["native_cook_verified"] and src.read_bytes()==initial
        other=dest.read_bytes()
        def bin_chunk(raw):
            return raw[struct.unpack_from("<I",raw,12)[0]+28:]
        assert bin_chunk(other)==bin_chunk(initial)
        subprocess.run([exe,str(dest),"valid"],check=True)
        # Explicitly reject accidental identity aliasing, absent rig, and overwrite.
        for variant in ("static-alias","missing-rig","existing-destination"):
            bad=copy.deepcopy(mapping);bad_src=src;bad_dest=Path(tmp)/(variant+".glb")
            if variant=="static-alias":bad["expressions"]["blink"][0]["authored_target"]="FATE_ID_Test"
            elif variant=="missing-rig":
                unrigged=copy.deepcopy(plain);unrigged["nodes"][4].pop("skin")
                bad_src=Path(tmp)/"unrigged.glb";bad_src.write_bytes(wire(unrigged,b))
            else:bad_dest=dest
            recipe.write_text(json.dumps(bad))
            run=subprocess.run([sys.executable,"-B",str(tool),str(bad_src),str(recipe),str(bad_dest)],
                               capture_output=True,text=True)
            assert run.returncode!=0 and (bad_dest.read_bytes()==other if bad_dest==dest else not bad_dest.exists())
        if legacy:
            subprocess.run([exe,legacy,"legacy"],check=True)
    print("Authored v3 native import/cook, 9 native negatives, DCC bridge BIN preservation and 3 CLI negatives passed.")

if __name__=="__main__":
    main(*sys.argv[1:])
