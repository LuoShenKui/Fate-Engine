"""Explicit neutral control A: derived Skin atlas UV only, no paint.
Original measured witness and GLB remain immutable. No native or art authority.
"""
import copy,hashlib,json,math,struct,zlib
from static_inspection_export import encode,png
from static_inspection_raw_check import raw_check
from static_inspection_request import canonical,need,pin,sha,ROLES

def f32(x):return struct.unpack("<f",struct.pack("<f",x))[0]
def decode_constant_rgba(raw):
    """Narrow actual original flat source format: RGBA8, 4x4, filter0."""
    need(png(raw)==(4,4),"exact original flat skin PNG dimensions")
    at=8;compressed=[];srgb=None
    while at<len(raw):
        n,k=struct.unpack_from(">I4s",raw,at);b=raw[at+8:at+8+n]
        if k==b"IHDR":need(struct.unpack(">IIBBBBB",b)==(4,4,8,6,0,0,0),"original RGBA8 source")
        elif k==b"sRGB":need(srgb is None and len(b)==1 and b[0]<=3,"source sRGB chunk");srgb=b
        elif k==b"IDAT":compressed.append(b)
        else:need(k==b"IEND","no unknown source PNG payload")
        at+=12+n
    need(srgb is not None,"source image declares sRGB")
    dec=zlib.decompressobj();data=dec.decompress(b"".join(compressed),69)
    need(dec.eof and not dec.unused_data and not dec.unconsumed_tail and len(data)==68,"bounded original pixel decode")
    color=data[1:5];need(color[3]==255 and data==(b"\0"+color*4)*4,"actual constant opaque original pigment")
    return color,srgb
def neutral_control_png(color,srgb):
    """4096 square, all original constant color, no paint or resampling."""
    def chunk(k,b):return struct.pack(">I",len(b))+k+b+struct.pack(">I",zlib.crc32(k+b)&0xffffffff)
    z=zlib.compressobj(level=6);row=b"\0"+color*4096;parts=[]
    for _ in range(4096):parts.append(z.compress(row))
    parts.append(z.flush())
    return b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",4096,4096,8,6,0,0,0))+chunk(b"sRGB",srgb)+chunk(b"IDAT",b"".join(parts))+chunk(b"IEND",b"")
def verify_control_png(raw,color,srgb):
    need(png(raw)==(4096,4096),"actual derived atlas dimensions")
    at=8;data=[];seen=[]
    while at<len(raw):
        n,k=struct.unpack_from(">I4s",raw,at);b=raw[at+8:at+8+n];seen.append(k)
        if k==b"IHDR":need(struct.unpack(">IIBBBBB",b)==(4096,4096,8,6,0,0,0),"derived RGBA8")
        elif k==b"sRGB":need(b==srgb,"exact original sRGB metadata")
        elif k==b"IDAT":data.append(b)
        at+=12+n
    need(seen==[b"IHDR",b"sRGB",b"IDAT",b"IEND"],"exact control PNG chunks")
    # Independent bounded decompression of emitted atlas (no full pixel copy in receipt).
    row=b"\0"+color*4096;dec=zlib.decompressobj();tail=b"".join(data)
    for _ in range(4096):
        actual=dec.decompress(tail,len(row));tail=dec.unconsumed_tail
        need(actual==row,"every actual control atlas pixel exact")
    need(dec.decompress(tail,1)==b"" and dec.eof and not dec.unused_data and not dec.unconsumed_tail,"actual exact atlas pixel closure")

def unpack(raw):
    n=struct.unpack_from("<I",raw,12)[0]
    return json.loads(raw[20:20+n]),memoryview(raw)[28+n:]
def buffers(doc,binary):
    return [bytes(binary[v["byteOffset"]:v["byteOffset"]+v["byteLength"]]) for v in doc["bufferViews"]]
def replace_views(doc,views):
    b=bytearray()
    for v,content in zip(doc["bufferViews"],views):
        b.extend(b"\0"*((-len(b))%4));v["byteOffset"]=len(b);v["byteLength"]=len(content);b.extend(content)
    doc["buffers"]=[{"byteLength":len(b)}]
    return encode(doc,b)

def derive_control(original,w,mask,images,expected_original_sha,expected_witness_sha,expected_mask_sha):
    need(all(pin(p) for p in (expected_original_sha,expected_witness_sha,expected_mask_sha)) and sha(original)==expected_original_sha and sha(canonical(w))==expected_witness_sha and sha(canonical(mask))==expected_mask_sha,"independent source pins")
    need(w["mask_sha256"]==expected_mask_sha and w["source_sha256"]==mask["source_sha256"] and w["evaluated_l2_sha256"]==mask["evaluated_l2_sha256"] and [s["role"] for s in w["surfaces"]]==list(ROLES),"exact measured source binding")
    need([t["triangle"] for t in w["surfaces"][0]["triangles"]]==mask["skin_triangles"] and all([t["triangle"] for t in s["triangles"]]==list(range(s["source_triangle_count"])) for s in w["surfaces"][1:]),"exact explicit skin and complete eye footprint")
    raw_check(original,w,images)
    orig,bin0=unpack(original);old= buffers(orig,bin0)
    need("samplers" not in orig,"original default unmodified sampler")
    doc=copy.deepcopy(orig);views=old.copy();dw=json.loads(canonical(w))
    p=doc["meshes"][0]["primitives"][0]
    uv_view=doc["accessors"][p["attributes"]["TEXCOORD_0"]]["bufferView"]
    ix_view=doc["accessors"][p["indices"]]["bufferView"]
    image_view=doc["images"][0]["bufferView"]
    indices=[i[0] for i in struct.iter_unpack("<I",old[ix_view])]
    values={};at=0;tiles=set()
    for t in dw["surfaces"][0]["triangles"]:
        # Every actual source triangle lies strictly inside one tile.
        cs=t["corners"];xy=[tuple(map(f32,c["uv"])) for c in cs]
        tile=(math.floor(min(u for u,v in xy)),math.floor(min(v for u,v in xy)))
        need(0<=tile[0]<2 and 0<=tile[1]<4 and all(tile[0]<u<tile[0]+1 and tile[1]<v<tile[1]+1 for u,v in xy),"actual source triangle crosses or touches tile boundary")
        tiles.add(tile)
        for c,(u,v) in zip(cs,xy):c["uv"]=[f32(u/2),f32(v/4)]
        for k in ((0,2,1) if dw["surfaces"][0]["mirrored"] else (0,1,2)):
            i=indices[at];at+=1;u,v=cs[k]["uv"];new=(u,f32(1-v))
            need(values.setdefault(i,new)==new,"derived UV identity across actual shared indexed corner")
    need(at==len(indices) and set(values)==set(range(len(old[uv_view])//8)),"exact original indexed UV coverage")
    views[uv_view]=b"".join(struct.pack("<2f",*values[i]) for i in range(len(values)))
    color,srgb=decode_constant_rgba(images["Skin"]);atlas=neutral_control_png(color,srgb);views[image_view]=atlas
    doc["samplers"]=[{"magFilter":9729,"minFilter":9729,"wrapS":33071,"wrapT":33071}];doc["textures"][0]["sampler"]=0
    out=replace_views(doc,views);need(len(out)<=128*1024*1024,"derived native GLB byte budget")
    # Verify all other actual buffer data and JSON fields preserved.
    after,bin1=unpack(out);new=buffers(after,bin1)
    need(all(a==b for i,(a,b) in enumerate(zip(old,new)) if i not in (uv_view,image_view)),"exact original non-Skin-UV/PNG bytes")
    normalized=copy.deepcopy(after);normalized.pop("samplers");normalized["textures"][0].pop("sampler")
    normalized["bufferViews"]=orig["bufferViews"];normalized["buffers"]=orig["buffers"]
    need(normalized==orig and len(new)==len(old),"only exact authorized JSON sampler/buffer offsets")
    verify_control_png(new[image_view],color,srgb)
    # Derived witness is not a new measured source: explicit UV-only transform.
    derived_images=dict(images);derived_images["Skin"]=atlas;dw["surfaces"][0]["image_sha256"]=sha(atlas)
    proof=raw_check(out,dw,derived_images,skin_atlas=True)
    return out,{"schema":"fate.static-inspection.neutral-atlas-control.v1","original_glb_sha256":expected_original_sha,"original_witness_sha256":expected_witness_sha,"original_mask_canonical_sha256":expected_mask_sha,"derived_glb_sha256":sha(out),"derived_skin_png_sha256":sha(atlas),"derived_uv_rule":"Skin only: u/2, 1-v/4; source UV remains original","tile_count":len(tiles),"actual_indexed_raw_proof":proof,"other_payload_bytes_exact":True,"all_control_pixels_original":True,"painted":False,"native_verified":False,"stageable":False,"art_accepted":False}
