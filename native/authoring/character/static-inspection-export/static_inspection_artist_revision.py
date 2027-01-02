"""Portable private manifest writer for a completed measured static review.
No source opens, auto-save, signing or Project authority.
"""
import json,math,struct,stat,os,tempfile
from pathlib import Path
from static_inspection_request import canonical,sha,pin,need,regular,read_request,exclusive,ROLES
from static_inspection_raw_check import raw_check
SCHEMA="fate.static-inspection.artist-revision.v1"
MARKER="artist-revision.json"
FILES=("selection.json","measured.json","inspection.glb","receipt.json")
LIMITS={"selection.json":8*1024*1024,"measured.json":256*1024*1024,"inspection.glb":128*1024*1024,"receipt.json":65536}
def f32(x):return struct.unpack("<f",struct.pack("<f",x))[0]
def validate_metric(frame,positions):
    need(type(frame)is dict and set(frame)=={"pivot","radius","front"} and frame["front"] in ("+z","-z"),"explicit metric front")
    p=frame["pivot"];r=frame["radius"]
    need(type(p)is list and len(p)==3 and all(type(x) in (int,float) and math.isfinite(x) and abs(x)<=8 for x in p) and type(r) in (int,float) and math.isfinite(r) and .15<=r<=2,"bounded explicit native metric pivot/radius")
    p=[f32(x) for x in p];r=f32(r);low=[128.]*3;high=[-128.]*3;count=0
    for v in positions:
        need(len(v)==3 and all(math.isfinite(x) for x in v),"actual finite native position")
        for i in range(3):low[i]=min(low[i],v[i]);high[i]=max(high[i],v[i])
        need(math.hypot(*(x-y for x,y in zip(v,p)))<=f32(r*f32(.43)),"head-only source outside fixed camera framing")
        count+=1
    need(count>0 and all(high[i]-low[i]<=f32(.65) and low[i]<=p[i]<=high[i] for i in range(3)),"head-only metric extent/pivot")
    return {"pivot":p,"radius":r,"front":frame["front"]}
def canonical_json(b):
    v=json.loads(b);need(canonical(v)==b,"exact canonical JSON bytes");return v
def make_revision(source,request,request_sha,out,frame,*,existing_marker=False):
    source,request,out=map(Path,(source,request,out))
    need(source.suffix==".blend" and request.suffix==".json" and out.is_absolute() and out.resolve()==out and out.is_dir() and stat.S_IMODE(out.stat().st_mode)==0o700 and not out.is_relative_to(source.parent) and not out.is_relative_to(request.parent),"canonical existing output outside input trees")
    r=read_request(source,request,request_sha)
    expected_members=set(FILES)|({MARKER} if existing_marker else set())
    need(set(x.name for x in out.iterdir())==expected_members,"exact completed child output inventory")
    contents={n:regular(out/n,LIMITS[n]) for n in FILES}
    need(sum(map(len,contents.values()))+source.stat().st_size+request.stat().st_size<=640*1024*1024,"bounded local review aggregate")
    w=canonical_json(contents["measured.json"]);mask=canonical_json(contents["selection.json"]);c=canonical_json(contents["receipt.json"]);raw=contents["inspection.glb"]
    need(set(c)=={"kind","source_sha256","request_sha256","mask_sha256","witness_sha256","serializer","actual_raw_proof","native_verified","stageable","art_accepted"} and c["kind"]=="local unsigned static inspection" and set(c["serializer"])=={"glb_sha256","role_counts","native_verified","stageable","art_accepted"},"exact cold receipt fields")
    need(set(w)=={"schema","source_sha256","mask_sha256","evaluated_l2_sha256","surfaces"} and w["schema"]=="fate.static-inspection.measured-triangles.v1" and set(mask)=={"schema","source_sha256","evaluated_l2_sha256","skin_triangles"} and mask["schema"]=="fate.static-inspection.explicit-l2-mask.v1","exact measured/selection schema")
    wh=sha(contents["measured.json"]);mh=sha(contents["selection.json"]);gh=sha(raw)
    need(c["source_sha256"]==r["source_sha256"] and c["request_sha256"]==request_sha and c["witness_sha256"]==wh and c["mask_sha256"]==mh and c["serializer"]["glb_sha256"]==gh and all(c[k] is False and c["serializer"][k] is False for k in ("native_verified","stageable","art_accepted")),"exact cold receipt source/derived pins and refusal flags")
    need(w["source_sha256"]==mask["source_sha256"]==r["source_sha256"] and w["mask_sha256"]==mh and w["evaluated_l2_sha256"]==mask["evaluated_l2_sha256"]==r["roles"][0]["evaluated_sha256"] and [s["role"] for s in w["surfaces"]]==list(ROLES),"exact actual source witness and selection")
    need([t["triangle"] for t in w["surfaces"][0]["triangles"]]==mask["skin_triangles"] and all([t["triangle"] for t in s["triangles"]]==list(range(s["source_triangle_count"])) for s in w["surfaces"][1:]),"exact selected Skin / complete eyes")
    n=struct.unpack_from("<I",raw,12)[0];doc=json.loads(raw[20:20+n]);binary=memoryview(raw)[28+n:]
    def view(i):
        v=doc["bufferViews"][i];need(v["buffer"]==0 and 0<=v["byteOffset"]<=v["byteOffset"]+v["byteLength"]<=len(binary),"actual GLB view bounds")
        return binary[v["byteOffset"]:v["byteOffset"]+v["byteLength"]]
    images={}
    for i,(sr,mr) in enumerate(zip(r["roles"],w["surfaces"])):
        need(sr["role"]==mr["role"] and sr["object"]==mr["node"] and sr["material"]==mr["material"] and sr["png_sha256"]==mr["image_sha256"],"actual named role provenance")
        images[sr["role"]]=bytes(view(doc["images"][i]["bufferView"]));need(sha(images[sr["role"]])==sr["png_sha256"],"actual embedded PNG pin")
    proof=raw_check(raw,w,images);need(proof==c["actual_raw_proof"] and set(c["serializer"]["role_counts"])==set(ROLES),"independent actual emitted raw proof equals cold receipt")
    for sr in w["surfaces"]:
        role=sr["role"];pr=proof[role];q=c["serializer"]["role_counts"][role]
        need(q=={"source_triangles":len(sr["triangles"]),"export_vertices":pr["actual_unique_vertices"],"indices":pr["actual_oriented_corners"],"mirrored_source":sr["mirrored"],"png_sha256":sr["image_sha256"]},"exact actual serializer count/ownership metadata")
    def positions():
        for mesh in doc["meshes"]:
            a=doc["accessors"][mesh["primitives"][0]["attributes"]["POSITION"]]
            yield from struct.iter_unpack("<3f",view(a["bufferView"]))
    metric=validate_metric(frame,positions())
    # Full child/source/request inventory recheck immediately before marker.
    need(read_request(source,request,request_sha)==r and set(x.name for x in out.iterdir())==expected_members and all(regular(out/n,LIMITS[n])==contents[n] for n in FILES),"exact source and complete child output unchanged")
    return {"schema":SCHEMA,"source":{"path":str(source),"sha256":r["source_sha256"]},"request":{"path":str(request),"sha256":request_sha},"files":{n:{"sha256":sha(contents[n]),"size_bytes":len(contents[n])} for n in FILES},"roles":r["roles"],"frame":metric,"provenance":{"kind":"local-blender-static-review","source_selection":"explicit-raw-skin-faces-complete-eyes","geometry":"measured-l2-static"},"unsigned":True,"native_verified":False,"stageable":False,"art_accepted":False}
def publish_revision(source,request,request_sha,out,frame):
    manifest=make_revision(source,request,request_sha,out,frame);b=canonical(manifest)
    need(len(b)<=65536,"bounded final marker")
    out=Path(out);p=out/MARKER
    # Trusted private local output. Same-filesystem no-replace atomic link
    # publishes only a complete fsynced and independently reread marker.
    fd,tmpname=tempfile.mkstemp(prefix=".artist-revision-pending-",dir=out)
    tmp=Path(tmpname);linked=False;identity=None
    try:
        with os.fdopen(fd,"wb") as f:
            f.write(b);f.flush();os.fsync(f.fileno())
        need(regular(tmp,65536)==b,"actual complete staged marker readback")
        st=tmp.stat();identity=(st.st_dev,st.st_ino)
        os.link(tmp,p,follow_symlinks=False);linked=True
        tmp.unlink()
        directory=os.open(out,os.O_RDONLY|os.O_DIRECTORY)
        try:os.fsync(directory)
        finally:os.close(directory)
        need(regular(p,65536)==b and set(x.name for x in out.iterdir())==set(FILES)|{MARKER},"exact final private marker readback")
    except Exception:
        # Never remove a foreign marker. Preserve incomplete staging on
        # failure; if our own marker was linked, revoke only that inode.
        if linked and p.exists():
            st=p.lstat()
            if (st.st_dev,st.st_ino)==identity:p.unlink()
        raise
    return sha(b)


def verify_existing_revision(marker,expected_sha):
    """Recheck exact existing v1 base marker and actual closure, no writes."""
    marker=Path(marker);need(marker.name==MARKER and pin(expected_sha),"explicit existing base marker pin")
    raw=regular(marker,65536);need(sha(raw)==expected_sha,"exact selected base marker")
    m=canonical_json(raw)
    rebuilt=make_revision(Path(m["source"]["path"]),Path(m["request"]["path"]),m["request"]["sha256"],marker.parent,m["frame"],existing_marker=True)
    need(rebuilt==m and regular(marker,65536)==raw,"existing base closure exact unchanged")
    return m
