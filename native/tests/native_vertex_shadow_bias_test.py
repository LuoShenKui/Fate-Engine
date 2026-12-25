#!/usr/bin/env python3
"""Real importer tests on tiny licensed-in-repo skin fixture, plus author conflict guard."""
import copy,json,struct,subprocess,sys,tempfile
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from author_vertex_shadow_bias import derive,ATTR

def unpack(raw):
    jlen=struct.unpack_from("<I",raw,12)[0]
    j=json.loads(raw[20:20+jlen])
    return j,bytearray(raw[28+jlen:28+jlen+j["buffers"][0]["byteLength"]])

def pack(j,b):
    j["buffers"][0]["byteLength"]=len(b)
    s=json.dumps(j,separators=(",",":")).encode()
    s+=b" "*((-len(s))%4); b=bytearray(b);b.extend(bytes((-len(b))%4))
    return struct.pack("<4sIIII",b"glTF",2,28+len(s)+len(b),len(s),0x4E4F534A)+s+struct.pack("<II",len(b),0x004E4942)+b

def add(j,b,values):
    b.extend(bytes((-len(b))%4))
    view=len(j["bufferViews"]);j["bufferViews"].append({"buffer":0,"byteOffset":len(b),"byteLength":4*len(values)})
    b.extend(struct.pack("<"+"f"*len(values),*values))
    i=len(j["accessors"]);j["accessors"].append({"bufferView":view,"componentType":5126,"count":len(values),"type":"SCALAR"})
    return i

def main():
    exe,fixture=sys.argv[1:]
    raw=Path(fixture).read_bytes()
    j,b=unpack(raw)
    j["materials"]=[{"name":"A"},{"name":"B"}]
    for i,p in enumerate(j["meshes"][0]["primitives"]):p["material"]=i
    base=pack(j,b)
    values=[-.75,0,.75]; painted=derive(base,{"A":{"0":values}})
    assert painted==derive(base,{"A":{"0":values},"B":{"0":values}})
    a,ab=unpack(painted)
    assert ab[:len(b)]==b
    keys=[p["attributes"][ATTR] for p in a["meshes"][0]["primitives"]]
    assert len(set(keys))==1
    for invalid in ({"A":{"0":values},"B":{"0":[.5,0,.75]}},{"A":{"0":[1,2,3]}},{"A":{"0":[0]}},{"A":{"0":[0,float("nan"),0]}},{"X":{"0":values}},{},):
        try:derive(base,invalid)
        except ValueError:pass
        else:raise AssertionError("Invalid artist map accepted")
    try:derive(painted,{"A":{"0":values}})
    except ValueError:pass
    else:raise AssertionError("Existing paint overwritten")
    k,c=unpack(painted); i=add(k,c,[.5,.25,-.5]);k["meshes"][0]["primitives"][1]["attributes"][ATTR]=i
    split=pack(k,c)
    fixtures={"neutral":(base,"neutral"),"shared":(painted,"shared"),"split":(split,"split")}
    for name,vals in (("above",[0,1.01,0]),("below",[0,-1.01,0]),("nan",[0,float("nan"),0]),("inf",[0,float("inf"),0]),("wrong_count",[0,0])):
        k,c=unpack(base); i=add(k,c,vals);k["meshes"][0]["primitives"][0]["attributes"][ATTR]=i
        fixtures[name]=(pack(k,c),"reject")
    for name,fields in (("wrong_type",{"type":"VEC2"}),("normalized",{"normalized":True}),("no_buffer",{"bufferView":None})):
        k,c=unpack(painted)
        for key,v in fields.items():
            if v is None:k["accessors"][keys[0]].pop(key)
            else:k["accessors"][keys[0]][key]=v
        fixtures[name]=(pack(k,c),"reject")
    with tempfile.TemporaryDirectory() as d:
        for name,(data,mode) in fixtures.items():
            p=Path(d)/(name+".glb");p.write_bytes(data)
            subprocess.run([exe,str(p),mode],check=True)
    print(f"{len(fixtures)} native importer cases; 7 invalid authoring cases rejected.")

if __name__=="__main__":main()
