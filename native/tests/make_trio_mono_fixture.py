"""Independent technical geometry fixture; no human assets or loader changes."""
import copy,hashlib,json,struct,subprocess,sys
from pathlib import Path
from make_eye_overlay_order_fixture import build_glb,png,write_json

def actor_glb(reveal_rgb):
    glb,_=build_glb()
    length=struct.unpack_from("<I",glb,12)[0]
    doc=json.loads(glb[20:20+length])
    data=bytearray(glb[28+length:])
    del data[doc["buffers"][0]["byteLength"]:]
    views=doc["bufferViews"];accessors=doc["accessors"]
    def view(raw,target=None):
        data.extend(b"\0"*((-len(data))%4));off=len(data);data.extend(raw)
        record={"buffer":0,"byteOffset":off,"byteLength":len(raw)}
        if target is not None:record["target"]=target
        views.append(record);return len(views)-1
    def acc(rows,fmt,kind,comp,target,bounds=False):
        record={"bufferView":view(b"".join(struct.pack("<"+fmt,*r) for r in rows),target),
            "componentType":comp,"count":len(rows),"type":kind}
        if bounds:record.update(min=[min(r[i] for r in rows) for i in range(len(rows[0]))],
            max=[max(r[i] for r in rows) for i in range(len(rows[0]))])
        accessors.append(record);return len(accessors)-1
    def quad(slot,x0,x1,y0,y1,z):
        pts=[(x0,y0,z),(x1,y0,z),(x1,y1,z),(x0,y1,z)]
        attrs={"POSITION":acc(pts,"3f","VEC3",5126,34962,True),
               "NORMAL":acc([(0.,0.,1.)]*4,"3f","VEC3",5126,34962),
               "TEXCOORD_0":acc([(.25,.375)]*4,"2f","VEC2",5126,34962),
               "JOINTS_0":acc([(0,0,0,0)]*4,"4B","VEC4",5121,34962),
               "WEIGHTS_0":acc([(1.,0.,0.,0.)]*4,"4f","VEC4",5126,34962)}
        return {"mode":4,"material":slot,"indices":acc([(i,) for i in (0,1,2,0,2,3)],"H","SCALAR",5123,34963),"attributes":attrs}
    # A separate lower witness does not touch rank patch. Own tagged bangs
    # are nearer than reveal line, while own hard stripe must still block it.
    tex=len(doc["textures"])
    for name,rgb in [("Bangs",(32,32,32)),("Reveal",reveal_rgb)]:
        im=len(doc["images"])
        doc["images"].append({"name":"Trio."+name,"mimeType":"image/png","bufferView":view(png(rgb))})
        doc["textures"].append({"source":im,"sampler":0})
    for name,mode,col,texture in [("Trio.Bangs","MASK",(1,1,1,1),tex),
            ("Trio.Reveal","BLEND",(1,1,1,1),tex+1),("Trio.OwnBlock","OPAQUE",(.1,.1,.1,1),None)]:
        material={"name":name,"alphaMode":mode,"pbrMetallicRoughness":{"baseColorFactor":list(col),"metallicFactor":0.,"roughnessFactor":1.}}
        if texture is not None:material["pbrMetallicRoughness"]["baseColorTexture"]={"index":texture}
        if mode=="MASK":material["alphaCutoff"]=.25
        doc["materials"].append(material)
    # Closed shallow black backing adds actual silhouette hull geometry
    # while the front card and ranked-patch depth remain exactly unchanged.
    # Smooth outward corner normals provide a meaningful extruded contour.
    import math
    pts=[(-.42,1.05,-.07),(.42,1.05,-.07),(.42,1.85,-.07),(-.42,1.85,-.07),
         (-.42,1.05,-.005),(.42,1.05,-.005),(.42,1.85,-.005),(-.42,1.85,-.005)]
    normals=[tuple(x/math.sqrt(3) for x in ((-1 if p[0]<0 else 1),(-1 if p[1]<1.45 else 1),(-1 if p[2]<-.03 else 1))) for p in pts]
    indices=[0,3,2,0,2,1,4,5,6,4,6,7,0,4,7,0,7,3,1,2,6,1,6,5,0,1,5,0,5,4,3,7,6,3,6,2]
    box={"mode":4,"material":0,"indices":acc([(i,)for i in indices],"H","SCALAR",5123,34963),
         "attributes":{"POSITION":acc(pts,"3f","VEC3",5126,34962,True),"NORMAL":acc(normals,"3f","VEC3",5126,34962),
             "TEXCOORD_0":acc([(.25,.375)]*8,"2f","VEC2",5126,34962),
             "JOINTS_0":acc([(0,0,0,0)]*8,"4B","VEC4",5121,34962),"WEIGHTS_0":acc([(1.,0.,0.,0.)]*8,"4f","VEC4",5126,34962)}}
    doc["meshes"][0]["primitives"].append(box)
    doc["meshes"][0]["primitives"] += [quad(5,-.30,.30,1.08,1.25,.18),
        quad(6,-.28,.28,1.10,1.23,.09),quad(7,-.045,.045,1.08,1.25,.13)]
    doc["buffers"][0]["byteLength"]=len(data)
    text=json.dumps(doc,separators=(",",":")).encode();text+=b" "*((-len(text))%4);data.extend(b"\0"*((-len(data))%4))
    return struct.pack("<4sII",b"glTF",2,12+8+len(text)+8+len(data))+struct.pack("<I4s",len(text),b"JSON")+text+struct.pack("<I4s",len(data),b"BIN\0")+data

def main():
    bounded=sys.argv[3:]==["--bounded-tagged"]
    if len(sys.argv)!=3 and not bounded:raise ValueError("expected repo out [--bounded-tagged]")
    repo,out=map(Path,sys.argv[1:3])
    subprocess.run([sys.executable,"-B",str(Path(__file__).with_name("make_eye_overlay_order_fixture.py")),str(repo),str(out)],check=True)
    dst=out/"native/fixtures"
    template=json.loads((dst/"overlay-red-green.project.json").read_text())
    rank_profile=json.loads((dst/"overlay-red-green.material.json").read_text())
    projects=[]
    markers=[("a",(255,0,255)),("b",(0,255,255)),("c",(255,255,0))]
    if bounded:markers.append(("d",(255,0,0)))
    for actor,marker in markers:
        raw=actor_glb(marker);sha=hashlib.sha256(raw).hexdigest()
        (dst/f"trio-{actor}.glb").write_bytes(raw)
        write_json(dst/f"trio-{actor}.asset.json",{"asset":{"id":f"fate.asset.trio-{actor}"},"runtime":{"format":"glb","entry":f"trio-{actor}.glb","sha256":sha},"license":{"id":"Fate-Internal-Original"},"compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},"dependencies":[]})
        for flip in [False,True]:
            profile=copy.deepcopy(rank_profile);profile["asset_sha256"]=sha
            slots=profile["materials"]
            slots["Overlay.Red"]["eye_overlay_stack"]["rank"]=int(flip)
            slots["Overlay.Green"]["eye_overlay_stack"]["rank"]=int(not flip)
            slots.update({"Trio.Bangs":{"semantic":"Hair","region":"","face_layer":"bangs_occluder"},
                          "Trio.Reveal":{"semantic":"Generic","region":"Line","face_layer":"reveal_line"},
                          "Trio.OwnBlock":{"semantic":"Generic","region":""}})
            name=f"trio-{actor}-{'gr' if flip else 'rg'}"
            profile_sha=write_json(dst/(name+".material.json"),profile)
            project=copy.deepcopy(template)
            project["character"]["asset_manifest"]=f"trio-{actor}.asset.json"
            project["character"]["material_profile"]={"path":name+".material.json","sha256":profile_sha}
            path=dst/(name+".project.json");write_json(path,project);projects.append(str(path))
    print("Trio signed fixture projects:",*projects,sep="\n")
if __name__=="__main__":main()
