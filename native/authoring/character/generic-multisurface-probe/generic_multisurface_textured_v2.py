"""Separate strict textured artist handoff profile. Pure raw GLB proof only."""
import json,struct,zlib
from verify_generic_multisurface_glb import (
    need,shape,arr,label,digest_string,strict,sha,number,close,vector,verify,MAX_WITNESS,
)
from generic_multisurface_handoff_v2 import SCHEMA as NEUTRAL_SCHEMA,canonical,validate,pin,MAX_PLAN,MiB
SCHEMA="fate.artist.generic-deform-rig-textured.v2"
PIGMENT_SCHEMA="fate.artist.generic-multisurface-pigment-witness.v1"
def validate_plan(p):
    shape(p,("schema","rig","bones","surfaces","semantic_groups"))
    need(p["schema"]==SCHEMA,"explicit separate textured v2 profile")
    used=set();ss=[]
    for s in arr(p["surfaces"],2,8):
        shape(s,("id","node_id","object","role","material","allowed_bones","exclusive_bone","image"))
        need(label(s["image"]) and s["image"] not in used and s["image"]!="Render Result","distinct explicit actual packed image name")
        used.add(s["image"]);ss.append({k:v for k,v in s.items() if k!="image"})
    validate({"schema":NEUTRAL_SCHEMA,"rig":p["rig"],"bones":p["bones"],"surfaces":ss,"semantic_groups":p["semantic_groups"]})
    return p
def read_plan(p,h):
    b=pin(p,h,MAX_PLAN);v=validate_plan(strict(b,MAX_PLAN));need(canonical(v)==b,"exact canonical textured plan");return v
def neutral_plan(p):
    # Pure plan projection for existing geometry contract only. No source or
    # material is converted/dropped; textured capture is separately mandatory.
    return validate({"schema":NEUTRAL_SCHEMA,"rig":p["rig"],"bones":p["bones"],"surfaces":[{k:v for k,v in s.items() if k!="image"} for s in p["surfaces"]],"semantic_groups":p["semantic_groups"]})

def rgb_png(b):
    """Opaque RGB8 noninterlaced PNG, bounded complete decompression and CRC."""
    need(type(b)is bytes and 45<=len(b)<=32*MiB and b[:8]==b"\x89PNG\r\n\x1a\n","bounded original packed RGB8 PNG")
    at=8;data=[];dims=None;ended=False;has_data=False;ancillary=set()
    while at<len(b):
        need(at+12<=len(b),"truncated packed PNG")
        n,k=struct.unpack_from(">I4s",b,at);end=at+12+n;need(end<=len(b),"bounded packed PNG chunk")
        payload=b[at+8:at+8+n];need(zlib.crc32(k+payload)&0xffffffff==struct.unpack_from(">I",b,end-4)[0],"actual packed PNG CRC")
        if dims is None:
            need(k==b"IHDR" and n==13,"exact first PNG header")
            w,h,depth,color,compression,filtering,interlace=struct.unpack(">IIBBBBB",payload)
            need(0<w<=4096 and 0<h<=4096 and (depth,color,compression,filtering,interlace)==(8,2,0,0,0),"opaque RGB8 noninterlaced PNG only")
            dims=(w,h)
        elif k==b"IDAT":
            need(not ended,"contiguous PNG IDAT");data.append(payload);has_data=True
        elif k==b"IEND":
            need(n==0 and end==len(b) and has_data,"exact complete PNG end");ended=True;break
        else:
            allowed={b"sRGB":1,b"gAMA":4,b"cHRM":32,b"pHYs":9}
            need(not has_data and k in allowed and n==allowed[k] and k not in ancillary,"unsupported PNG metadata, transparency or hidden payload")
            if k==b"sRGB":need(payload[0]<=3,"valid actual PNG sRGB rendering intent")
            elif k==b"gAMA":need(struct.unpack(">I",payload)[0]==45455,"exact supported sRGB PNG gamma")
            elif k==b"cHRM":need(struct.unpack(">8I",payload)==(31270,32900,64000,33000,30000,60000,15000,6000),"exact supported sRGB PNG chromaticities")
            elif k==b"pHYs":
                x,y,unit=struct.unpack(">IIB",payload);need(x>0 and y>0 and unit in (0,1),"valid PNG physical pixel metadata")
            ancillary.add(k)
        at=end
    need(ended and dims,"complete original RGB PNG")
    stride=dims[0]*3+1;size=stride*dims[1];z=zlib.decompressobj()
    try:raw=z.decompress(b"".join(data),size+1)
    except zlib.error as e:raise ValueError("invalid original PNG compressed pixels") from e
    need(len(raw)==size and z.eof and not z.unconsumed_tail and not z.unused_data and all(raw[i]<=4 for i in range(0,len(raw),stride)),"exact RGB PNG scanline inventory")
    return dims

def pigment_witness(source_sha,plan_sha,wr,rows):
    return {"schema":PIGMENT_SCHEMA,"source_sha256":source_sha,"plan_sha256":plan_sha,"geometry_witness_sha256":sha(wr),"surfaces":rows}
def validate_pigments(p,wr,expected,images):
    shape(p,("schema","source_sha256","plan_sha256","geometry_witness_sha256","surfaces"))
    w=strict(wr,MAX_WITNESS)
    need(p["schema"]==PIGMENT_SCHEMA and p["source_sha256"]==w["source_sha256"] and digest_string(p["plan_sha256"]) and p["geometry_witness_sha256"]==sha(wr) and p["plan_sha256"]==expected,"exact measured pigment/geometry/source plan binding")
    by_id={s["id"]:s for s in w["surfaces"]};rows={};names=set();hashes=set();total=0
    for r in arr(p["surfaces"],len(by_id),len(by_id)):
        shape(r,("id","material","image","png_sha256","size_bytes","width","height","uv_set","projection","wrap","interpolation","double_sided"))
        k=r["id"];need(k in by_id and k not in rows and r["material"]==by_id[k]["material"]["name"] and by_id[k]["material"]["base_color"]==[1,1,1,1] and label(r["image"]) and r["image"] not in names and type(r["double_sided"])is bool,"exact actual pigment owner and white base factor")
        need(r["uv_set"]==0 and type(r["uv_set"])is int and (r["projection"],r["wrap"],r["interpolation"])==("FLAT","REPEAT","Linear"),"explicit supported actual source UV sampling")
        need(k in images,"missing independent actual packed image bytes");b=images[k];dims=rgb_png(b);total+=len(b)
        need(type(r["size_bytes"])is int and r["size_bytes"]==len(b) and type(r["width"])is int and type(r["height"])is int and (r["width"],r["height"])==dims and sha(b)==r["png_sha256"] and r["png_sha256"] not in hashes and total<=64*MiB,"exact distinct measured original pigment bytes/dimensions")
        names.add(r["image"]);hashes.add(r["png_sha256"]);rows[k]=r
    need(set(rows)==set(images)==set(by_id),"complete independent measured original image owners")
    return rows

class TextureReview:
    def __init__(self,rows,images):
        self.rows=rows;self.images=images;self.observed=[];self.seen_t=set();self.seen_i=set();self.seen_s=set()
    def begin(self,d,g,views,seen_v,ranges,view_roles):
        self.g=g;self.views=views;self.seen_v=seen_v;self.ranges=ranges;self.view_roles=view_roles
        n=len(self.rows);self.textures=arr(d["textures"],n,n);self.actual_images=arr(d["images"],n,n)
        self.samplers=arr(d.get("samplers",[]),1,n)
    @staticmethod
    def index(a,i,msg):
        need(type(i)is int and 0<=i<len(a),msg);return a[i]
    def material(self,sid,m,expected):
        r=self.rows[sid];shape(m,("name","pbrMetallicRoughness"),("alphaMode","doubleSided"))
        need(m["name"]==expected["name"]==r["material"] and m.get("alphaMode","OPAQUE")=="OPAQUE" and type(m.get("doubleSided",False))is bool and m.get("doubleSided",False)==r["double_sided"],"actual opaque named textured material/double sided")
        p=m["pbrMetallicRoughness"];shape(p,("baseColorTexture",),("baseColorFactor","metallicFactor","roughnessFactor"))
        need(close(vector(p.get("baseColorFactor",[1,1,1,1]),4),(1,1,1,1),2e-6) and number(p.get("metallicFactor",1)) and abs(p.get("metallicFactor",1))<=2e-6 and number(p.get("roughnessFactor",1)) and abs(p.get("roughnessFactor",1)-.5)<=2e-6,"actual textured material factors")
        t=p["baseColorTexture"];shape(t,("index",),("texCoord",));need(type(t.get("texCoord",0))is int and t.get("texCoord",0)==0,"actual texture UV0/no transform")
        ti=t["index"];tex=self.index(self.textures,ti,"actual texture index");shape(tex,("source","sampler"),("name",))
        need("name" not in tex or label(tex["name"]),"bounded texture name");need(ti not in self.seen_t,"distinct actual texture owner");self.seen_t.add(ti)
        si=tex["sampler"];s=self.index(self.samplers,si,"actual explicit sampler index");shape(s,("magFilter","minFilter"),("wrapS","wrapT","name"))
        need("name" not in s or label(s["name"]),"bounded sampler name")
        need(type(s["magFilter"])is int and type(s["minFilter"])is int and s["magFilter"]==9729 and s["minFilter"] in (9729,9987)
             and type(s.get("wrapS",10497))is int and type(s.get("wrapT",10497))is int and s.get("wrapS",10497)==s.get("wrapT",10497)==10497,"actual explicit linear/repeat stock sampler")
        self.seen_s.add(si);ii=tex["source"];im=self.index(self.actual_images,ii,"actual image index")
        shape(im,("name","mimeType","bufferView"))
        need(ii not in self.seen_i and im["name"]==r["image"] and im["mimeType"]=="image/png","distinct named embedded actual RGB image");self.seen_i.add(ii)
        vi=im["bufferView"];v=self.index(self.views,vi,"actual image view")
        need(vi not in self.seen_v and vi not in self.view_roles and "target" not in v,"image bufferView must not alias geometry or image")
        _,start,size=self.g.view(vi);b=bytes(self.g.buf[start:start+size])
        need(b==self.images[sid] and sha(b)==r["png_sha256"] and rgb_png(b)==(r["width"],r["height"]),"actual stock PNG differs from independently measured original packed bytes")
        self.seen_v.add(vi);self.view_roles[vi]="image";self.ranges[vi]={"image":(0,size)}
        self.observed.append({"id":sid,"material":r["material"],"image":r["image"],"texture_index":ti,"image_index":ii,"buffer_view":vi,"png_sha256":sha(b),"size_bytes":size,
                              "sampler":{"wrap_s":s.get("wrapS",10497),"wrap_t":s.get("wrapT",10497),"mag_filter":s["magFilter"],"min_filter":s["minFilter"]}})
    def finish(self):
        need(self.seen_t==set(range(len(self.textures))) and self.seen_i==set(range(len(self.actual_images))) and self.seen_s==set(range(len(self.samplers))) and len(self.observed)==len(self.rows),"complete used actual texture/image/sampler closure")

def verify_textured(gb,wr,pr,images,plan_sha):
    p=strict(pr,MiB);need(canonical(p)==pr,"exact measured pigment witness")
    rows=validate_pigments(p,wr,plan_sha,images);profile=TextureReview(rows,images)
    geometry=verify(gb,wr,sha(gb),sha(wr),_texture_review=profile)
    return {"schema":"fate.generic-multisurface-textured-raw-comparison.v2","geometry":geometry,"pigment_witness_sha256":sha(pr),"actual_texture_owners":profile.observed,"native_verified":False,"stageable":False,"art_accepted":False}
