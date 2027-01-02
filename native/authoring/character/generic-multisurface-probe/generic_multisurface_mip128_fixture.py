"""Controlled high-contrast fixture pigment and independent stock identity."""
import copy,struct,zlib
from verify_generic_multisurface_glb import GLB,need,strict,sha
from generic_multisurface_handoff_v2 import MiB
from generic_multisurface_textured_v2 import rgb_png

SCHEMA="fate.technical.generic-multisurface-mip128-fixture.v1"
SIDE=128
LOW=((4,17,29),(23,5,41),(34,28,7),(11,35,19))
HIGH=((245,227,205),(211,248,225),(232,209,250),(206,238,252))
def color(i,x,y):
    need(type(i)is int and 0<=i<4 and type(x)is int and type(y)is int and 0<=x<SIDE and 0<=y<SIDE,"explicit bounded abstract pigment coordinate")
    high_block=(x//2+y//2+int((x//16+2*(y//8)+i)%3==0))%2==1
    rare=(x//8+2*(y//16)+i)%4;corner=2*(y%2)+x%2
    return HIGH[i] if high_block!=(corner==rare) else LOW[i]
def png128(i):
    def chunk(k,b):return struct.pack(">I",len(b))+k+b+struct.pack(">I",zlib.crc32(k+b)&0xffffffff)
    rows=[b"\0"+b"".join(bytes(color(i,x,y)) for x in range(SIDE)) for y in range(SIDE)]
    return b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",SIDE,SIDE,8,2,0,0,0))+chunk(b"IDAT",zlib.compress(b"".join(rows)))+chunk(b"IEND",b"")

def compare_stock(old,actual):
    """Never rewrites stock. Exact non-image views and all JSON semantics
    except BIN byte length, packed image lengths and relocated view offsets.
    Called only after both independently strict full raw reviews.
    """
    def parse(raw):
        need(type(raw)is bytes and 28<=len(raw)<=64*MiB,"bounded stock GLB")
        n=struct.unpack_from("<I",raw,12)[0];need(n<=len(raw)-28,"bounded stock JSON")
        g=GLB(raw);d=strict(raw[20:20+n],64*MiB);need(d==g.doc,"strict complete stock JSON")
        return g,d
    g,a=parse(old);h,b=parse(actual)
    need(len(a["images"])==len(b["images"]) and 2<=len(a["images"])<=8 and len(a["bufferViews"])==len(b["bufferViews"]),"exact image/view inventory")
    images=[im["bufferView"] for im in a["images"]]
    need(images==[im["bufferView"] for im in b["images"]] and len(set(images))==len(images),"same distinct ordered image views")
    image_set=set(images);aa=copy.deepcopy(a);bb=copy.deepcopy(b)
    rows=[];image_rows=[]
    for i,(x,y) in enumerate(zip(aa["bufferViews"],bb["bufferViews"],strict=True)):
        _,o,n=g.view(i);_,p,m=h.view(i);u=bytes(g.buf[o:o+n]);v=bytes(h.buf[p:p+m])
        x.pop("byteOffset",None);y.pop("byteOffset",None)
        if i in image_set:
            x.pop("byteLength");y.pop("byteLength")
            need(u!=v and rgb_png(u)==(4,4) and rgb_png(v)==(SIDE,SIDE),"actual distinct old 4 and new 128 RGB8 packed image")
            image_rows.append({"view":i,"old_png_sha256":sha(u),"new_png_sha256":sha(v),"old_size":len(u),"new_size":len(v)})
        else:
            need(u==v,"actual stock non-image BIN view differs")
            rows.append({"view":i,"size_bytes":len(u),"sha256":sha(u)})
    aa["buffers"][0].pop("byteLength");bb["buffers"][0].pop("byteLength")
    need(aa==bb and rows and len(image_rows)==len(images),"exact complete stock JSON except necessary image packing lengths/offsets")
    return {"non_image_views":rows,"image_views":image_rows,"metadata_unchanged_except_image_packing":True}
