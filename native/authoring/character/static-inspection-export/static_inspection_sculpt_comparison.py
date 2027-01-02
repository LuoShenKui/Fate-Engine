"""Private static comparison writer: no source opens or v1/Project authority."""
import json,os,stat,struct,tempfile
from pathlib import Path
from static_inspection_request import canonical,sha,need,regular,pin,exclusive,ROLES
from static_inspection_sculpt_request import read_request
from static_inspection_artist_revision import validate_metric,LIMITS
from static_inspection_export import export,SCHEMA as WITNESS_SCHEMA
from static_inspection_raw_check import raw_check

SCHEMA="fate.static-inspection.artist-sculpt-comparison.v1"
RECEIPT="sculpt-comparison-receipt.json"
MARKER="artist-sculpt-comparison.json"
STATES=("neutral","posed")
MEMBERS=("selection.json","measured.json","inspection.glb")
FILES=tuple(f"{state}/{member}" for state in STATES for member in MEMBERS)+(RECEIPT,)
MiB=1024*1024

def parse(raw):
    v=json.loads(raw);need(canonical(v)==raw,"exact canonical comparison JSON");return v

def frame_read(path,expected):
    b=regular(path,65536);need(pin(expected) and sha(b)==expected,"explicit frame input pin")
    f=parse(b)
    # Actual metric bounds are applied against each separately emitted GLB.
    need(type(f)is dict and set(f)=={"pivot","radius","front"},"explicit frame fields")
    return f,b

def source_corner_proof(a,b,images_a,images_b):
    need(images_a==images_b and set(images_a)==set(ROLES),"exact actual paired pigment bytes")
    need(a["source_sha256"]==b["source_sha256"] and a["schema"]==b["schema"]==WITNESS_SCHEMA and a["evaluated_l2_sha256"]!=b["evaluated_l2_sha256"],"same source with different measured L2 state")
    need([s["role"] for s in a["surfaces"]]==list(ROLES)==[s["role"] for s in b["surfaces"]],"exact paired roles")
    changed=set();triangles=0;corners=0
    for i,(x,y) in enumerate(zip(a["surfaces"],b["surfaces"],strict=True)):
        need({k:v for k,v in x.items() if k!="triangles"}=={k:v for k,v in y.items() if k!="triangles"},"exact paired owner/material/mirror/full triangle count")
        if i:
            need(x==y,"exact independent eye source rows")
            continue
        triangles=len(x["triangles"]);need(triangles>0 and triangles==len(y["triangles"]),"exact selected Skin triangle count")
        for t,u in zip(x["triangles"],y["triangles"],strict=True):
            need(t["triangle"]==u["triangle"] and len(t["corners"])==len(u["corners"])==3,"exact source triangle IDs")
            for p,q in zip(t["corners"],u["corners"],strict=True):
                need(p["vertex"]==q["vertex"] and p["uv"]==q["uv"],"exact source corner ID/UV order")
                corners+=1
                # Match actual numeric float32 positions used by the native
                # reader; opposite zero signs alone are not deformation.
                if struct.unpack("<3f",struct.pack("<3f",*p["position"]))!=struct.unpack("<3f",struct.pack("<3f",*q["position"])):
                    changed.add(p["vertex"])
    need(changed,"actual positive selected Skin float32 vertex change")
    return {"skin_source_triangles":triangles,"skin_oriented_corners":corners,
            "changed_skin_source_vertices":len(changed),"exact_source_corner_ids_uv_order":True,
            "exact_eye_rows":True,"exact_pigment_bytes":True}

def emit_state(out,r,state,acquired):
    rows,surfaces,images,ids=acquired[:4]
    need(rows==r[state+"_roles"],"exact actual state rows")
    mask={"schema":"fate.static-inspection.explicit-l2-mask.v1","source_sha256":r["source_sha256"],"evaluated_l2_sha256":rows[0]["evaluated_sha256"],"skin_triangles":ids}
    w={"schema":WITNESS_SCHEMA,"source_sha256":r["source_sha256"],"mask_sha256":sha(canonical(mask)),"evaluated_l2_sha256":rows[0]["evaluated_sha256"],"surfaces":surfaces}
    raw,receipt=export(w,mask,images);folder=out/state
    folder.mkdir(mode=0o700);need(stat.S_IMODE(folder.stat().st_mode)==0o700,"fresh private comparison state")
    data={"selection.json":canonical(mask),"measured.json":canonical(w),"inspection.glb":raw}
    for n,b in data.items():need(0<len(b)<=LIMITS[n],"bounded comparison state file");exclusive(folder/n,b)
    actual={n:regular(folder/n,LIMITS[n]) for n in MEMBERS}
    need(actual==data and sha(actual["inspection.glb"])==receipt["glb_sha256"],"actual disk state closure")
    proof=raw_check(actual["inspection.glb"],parse(actual["measured.json"]),images)
    return {"mask_sha256":sha(actual["selection.json"]),"witness_sha256":sha(actual["measured.json"]),"serializer":receipt,"actual_raw_proof":proof},actual,parse(actual["measured.json"]),images

def positions(raw):
    n=struct.unpack_from("<I",raw,12)[0];d=json.loads(raw[20:20+n]);blob=memoryview(raw)[28+n:]
    for mesh in d["meshes"]:
        a=d["accessors"][mesh["primitives"][0]["attributes"]["POSITION"]];v=d["bufferViews"][a["bufferView"]]
        yield from struct.iter_unpack("<3f",blob[v["byteOffset"]:v["byteOffset"]+v["byteLength"]])

def inventory(out,marker=False):
    need(set(p.name for p in out.iterdir())==set(STATES)|{RECEIPT}|({MARKER} if marker else set()),"exact comparison root inventory")
    for state in STATES:
        p=out/state;need(p.resolve()==p and p.is_dir() and stat.S_IMODE(p.stat().st_mode)==0o700 and set(x.name for x in p.iterdir())==set(MEMBERS),"exact private comparison state inventory")

def ref(path,data):
    return {"path":str(path),"sha256":sha(data),"size_bytes":len(data)}

def write_marker(out,marker,check):
    b=canonical(marker);need(len(b)<=65536,"bounded comparison marker")
    p=out/MARKER;fd,name=tempfile.mkstemp(prefix=".sculpt-comparison-pending-",dir=out);tmp=Path(name);linked=False;identity=None
    try:
        with os.fdopen(fd,"wb") as f:f.write(b);f.flush();os.fsync(f.fileno())
        need(regular(tmp,65536)==b,"complete staged comparison marker")
        st=tmp.stat();identity=(st.st_dev,st.st_ino)
        os.link(tmp,p,follow_symlinks=False);linked=True;tmp.unlink()
        fd=os.open(out,os.O_RDONLY|os.O_DIRECTORY)
        try:os.fsync(fd)
        finally:os.close(fd)
        need(regular(p,65536)==b,"actual complete final comparison marker")
        check(True)
    except Exception:
        if linked and p.exists():
            st=p.lstat()
            if (st.st_dev,st.st_ino)==identity:p.unlink()
        raise
    return sha(b)

def publish_pair(source,request,rp,frame_path,fp,out,r,neutral,posed,protection):
    need(out.is_absolute() and out.resolve()==out and out.is_dir() and stat.S_IMODE(out.stat().st_mode)==0o700 and not any(out.iterdir()),"fresh private comparison root")
    need(not out.is_relative_to(frame_path.parent) and not frame_path.is_relative_to(out) and len({source,request,frame_path})==3,"separate explicit frame input and output")
    frame,fb=frame_read(frame_path,fp)
    sr=regular(source,256*MiB);qr=regular(request,8*MiB)
    need(sha(sr)==r["source_sha256"] and sha(qr)==rp and read_request(source,request,rp)==r,"exact actual source/request binding")
    n,nd,nw,ni=emit_state(out,r,"neutral",neutral)
    p,pd,pw,pi=emit_state(out,r,"posed",posed)
    metric=validate_metric(frame,positions(nd["inspection.glb"]))
    need(validate_metric(frame,positions(pd["inspection.glb"]))==metric,"same actual native metric both states")
    need(parse(nd["selection.json"])["skin_triangles"]==parse(pd["selection.json"])["skin_triangles"] and sha(nd["inspection.glb"])!=sha(pd["inspection.glb"]),"same explicit selected lineage/actual distinct bytes")
    pair=source_corner_proof(nw,pw,ni,pi)
    flags={"unsigned":True,"native_verified":False,"stageable":False,"art_accepted":False}
    rec={"schema":"fate.static-inspection.evaluated-relative-key-comparison.v1","source_sha256":r["source_sha256"],"request_sha256":rp,"frame_input_sha256":fp,
         "relative_key":r["relative_key"],"neutral_roles":r["neutral_roles"],"posed_roles":r["posed_roles"],"frame":metric,"neutral":n,"posed":p,
         "actual_geometry_protection":protection,"actual_pair_proof":pair,"source_unchanged":True,**flags}
    rb=canonical(rec);need(len(rb)<=65536,"bounded actual comparison receipt")
    exclusive(out/RECEIPT,rb)
    files={**{f"neutral/{k}":v for k,v in nd.items()},**{f"posed/{k}":v for k,v in pd.items()},RECEIPT:rb}
    need(sum(map(len,files.values()))+len(sr)+len(qr)+len(fb)<=640*MiB,"bounded complete comparison aggregate")
    def check(marker=False):
        inventory(out,marker)
        need(all(regular(out/k,65536 if k==RECEIPT else LIMITS[k.split("/")[1]])==v for k,v in files.items()),"all actual comparison output bytes unchanged")
        need(regular(source,256*MiB)==sr and regular(request,8*MiB)==qr and regular(frame_path,65536)==fb and read_request(source,request,rp)==r,"all exact source/request/frame inputs unchanged")
    marker={"schema":SCHEMA,"source":ref(source,sr),"request":ref(request,qr),"frame_input":ref(frame_path,fb),"relative_key":r["relative_key"],
            "roles":{"neutral":r["neutral_roles"],"posed":r["posed_roles"]},"frame":metric,"files":{k:{"sha256":sha(v),"size_bytes":len(v)} for k,v in files.items()},**flags}
    check()
    return write_marker(out,marker,check)
