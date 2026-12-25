"""Synthetic local GLB input: independent of network or third-party assets."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib

def png(blend=False,checker=False,alpha_checker=False):
    def chunk(label, data):
        return struct.pack(">I", len(data)) + label + data + struct.pack(">I", zlib.crc32(label+data))
    if alpha_checker:
        pixels=b"".join(b"\0"+bytes(v for x in range(64) for v in ((255,0,0,255) if (x+y)%2 else (0,255,0,0))) for y in range(64))
        return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR",struct.pack(">IIBBBBB",64,64,8,6,0,0,0))
                + chunk(b"IDAT",zlib.compress(pixels)) + chunk(b"IEND",b""))
    if checker:
        pixels=b"".join(b"\0"+bytes(v for x in range(64) for v in ((255 if (x+y)%2 else 0),)*3) for y in range(64))
        return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR",struct.pack(">IIBBBBB",64,64,8,2,0,0,0))
                + chunk(b"IDAT",zlib.compress(pixels)) + chunk(b"IEND",b""))
    pixels = (bytes((0,255,0,0,128,0,255,0,0,0,255,0,0,128,0,255,0,0)) if blend
              else bytes((0,255,0,0,0,255,0,0,0,0,255,255,255,255)))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB",2,2,8,6 if blend else 2,0,0,0))
        + chunk(b"IDAT", zlib.compress(pixels)) + chunk(b"IEND", b""))

def emit(path, mode, points=(0,0,0, 0,0,1, 1,0,0), two=True):
    uv = (0, 0, float("nan") if mode=="nan" else 1, 0, 0, 1)
    image = b"bad signature" if mode=="bad" else png(mode=="blend",mode=="checker",mode=="alpha_checker")
    data = struct.pack("<9f6f", *points, *uv) + image
    data += b"\0" * (-len(data) % 4)
    attributes = {"POSITION":0}
    if mode!="missing": attributes["TEXCOORD_0"] = 1
    primitive={"attributes":attributes, "material":0}
    normal={"mesh":0,"scale":[-1,1,1]}
    doc={"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[normal],
         "meshes":[{"primitives":[primitive] * (2 if two else 1)}],
         "buffers":[{"byteLength":len(data)}],
         "bufferViews":[{"buffer":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":24},
                        {"buffer":0,"byteOffset":60,"byteLength":len(image)}],
         "accessors":[{"bufferView":0,"count":3,"componentType":5126,"type":"VEC3","min":[0,0,0],"max":[1,0,1]},
                      {"bufferView":1,"count":3,"componentType":5126,"type":"VEC2"}],
         "images":[{"uri":"never-load-this.png"} if mode=="external" else {"bufferView":2,"mimeType":"image/png"}],
         "textures":[{"source":0,"sampler":0}],
         "samplers":[{"wrapS":33071,"wrapT":33648,"minFilter":9728,"magFilter":9728}],
         "materials":[{"pbrMetallicRoughness":{"baseColorFactor":[.5,.75,1,1],
                     "baseColorTexture":{"index":0,"texCoord":1 if mode=="alt" else 0}}}]}
    if mode=="bad_filter": doc["samplers"][0]["minFilter"]=123
    if mode=="mixed":
        doc["samplers"].append({"wrapS":33071,"wrapT":33648,"minFilter":9985,"magFilter":9729})
        doc["textures"].append({"source":0,"sampler":1})
        doc["materials"].append({"pbrMetallicRoughness":{"baseColorFactor":[.5,.75,1,1],
                                  "baseColorTexture":{"index":1}}})
        doc["meshes"][0]["primitives"][1]=dict(primitive,material=1)
    if mode=="blend": doc["materials"][0]["alphaMode"]="BLEND"
    data_json=json.dumps(doc,separators=(",",":")).encode()
    data_json+=b" "*(-len(data_json)%4)
    path.write_bytes(struct.pack("<4sII",b"glTF",2,len(data_json)+len(data)+28)+
                     struct.pack("<I4s",len(data_json),b"JSON")+data_json+
                     struct.pack("<I4s",len(data),b"BIN\0")+data)

if __name__=="__main__":
    with tempfile.TemporaryDirectory(prefix="fate-static-texture-") as temp:
        if len(sys.argv)>2 and sys.argv[2]=="--graphics-mips":
            path=Path(temp)/"checker.glb"
            close=Path(temp)/"close.glb"
            alpha=Path(temp)/"alpha.glb"
            emit(path,"checker",two=False)
            emit(close,"embedded",two=False)
            emit(alpha,"alpha_checker",two=False)
            subprocess.run([sys.argv[1],str(path),"--static-texture-mips",str(close),str(alpha)],timeout=50,check=True)
            raise SystemExit
        if len(sys.argv)>2 and sys.argv[2]=="--graphics-blend":
            path=Path(temp)/"blend.glb"
            emit(path,"blend",two=False)
            subprocess.run([sys.argv[1],str(path),"--static-texture-blend"],timeout=15,check=True)
            raise SystemExit
        if len(sys.argv)>2 and sys.argv[2]=="--graphics":
            path=Path(temp)/"texture.glb"
            emit(path,"embedded",two=False)
            subprocess.run([sys.argv[1],str(path),"--static-texture"],timeout=15,check=True)
            raise SystemExit
        files=[]
        for mode in ("embedded","external","missing","bad","nan","alt","mixed","bad_filter"):
            path=Path(temp)/(mode+".glb")
            emit(path,mode)
            files.append(str(path))
        subprocess.run([sys.argv[1],*files],timeout=10,check=True)
