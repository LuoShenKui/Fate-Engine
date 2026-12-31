"""Actual pinned VRM embedded texture alpha histograms only; no pixels saved."""
import json,struct,io,hashlib,sys
from pathlib import Path
from PIL import Image
source,out=map(Path,sys.argv[1:]);raw=source.read_bytes();sha=hashlib.sha256(raw).hexdigest();assert sha=="1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5"
n=struct.unpack_from("<I",raw,12)[0];g=json.loads(raw[20:20+n]);binstart=20+n+8;assert raw[20+n+4:20+n+8]==b"BIN\x00"
rows=[]
for m in g["materials"][:9]:
 t=m["pbrMetallicRoughness"]["baseColorTexture"]["index"];img=g["images"][g["textures"][t]["source"]];b=g["bufferViews"][img["bufferView"]];assert b.get("buffer",0)==0
 data=raw[binstart+b.get("byteOffset",0):binstart+b.get("byteOffset",0)+b["byteLength"]]
 im=Image.open(io.BytesIO(data)).convert("RGBA");a=im.getchannel("A");hist=a.histogram();N=im.width*im.height
 rows.append({"material":m["name"],"actual_texture_sha256":hashlib.sha256(data).hexdigest(),"texture_extent":[im.width,im.height],"glTF_alpha_mode":m.get("alphaMode","OPAQUE"),"alpha0_fraction":hist[0]/N,"alpha255_fraction":hist[255]/N,"alpha_below_128_fraction":sum(hist[:128])/N,"any_alpha_bbox":a.getbbox()})
out.write_text(json.dumps({"kind":"actual_shino_embedded_eye_texture_alpha_metadata","source_sha256":sha,"source_unchanged":hashlib.sha256(source.read_bytes()).hexdigest()==sha,"actual_texture_histograms":rows,"no_texture_pixels_exported":True,"reference_only":True},indent=2))
