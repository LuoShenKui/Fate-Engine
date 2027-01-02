"""Portable strict request binding for local unsigned static inspection only."""
import hashlib,json,os,stat
from pathlib import Path
ROLES=("Skin","LeftEye","RightEye")
SCHEMA="fate.static-inspection.local-request.v1"
def need(x,m):
    if not x:raise ValueError(m)
def sha(b):return hashlib.sha256(b).hexdigest()
def canonical(v):return json.dumps(v,sort_keys=True,separators=(",",":"),allow_nan=False).encode()
def pin(v):return type(v)is str and len(v)==64 and all(c in "0123456789abcdef" for c in v)
def label(v):return type(v)is str and 0<len(v)<=128 and not any(ord(c)<32 for c in v)
def schema(d,keys):need(type(d)is dict and set(d)==set(keys),"exact request fields")
def validate(r):
    schema(r,("schema","source_sha256","roles","skin_raw_faces"))
    need(r["schema"]==SCHEMA and pin(r["source_sha256"]),"exact saved source pin")
    rows=r["roles"];need(type(rows)is list and len(rows)==3,"three explicit role rows")
    names=[]
    for role,s in zip(ROLES,rows):
        schema(s,("role","object","material","raw_sha256","evaluated_sha256","png_sha256","raw_face_count"))
        need(s["role"]==role and label(s["object"]) and label(s["material"]),"exact role/order/names")
        need(all(pin(s[k]) for k in ("raw_sha256","evaluated_sha256","png_sha256")),"actual live evidence pins")
        need(type(s["raw_face_count"])is int and 0<s["raw_face_count"]<=500000,"source face budget")
        names.extend((s["object"],s["material"]))
    need(len(set(names))==6 and len({s["png_sha256"] for s in rows})==3,"distinct mesh/material/image roles")
    f=r["skin_raw_faces"];need(type(f)is list and bool(f) and len(f)<=500000 and all(type(i)is int and 0<=i<rows[0]["raw_face_count"] for i in f) and f==sorted(set(f)),"explicit unique sorted actual selected raw face IDs")
    return r
def regular(p,limit):
    p=Path(p);need(p.is_absolute() and p.resolve()==p,"canonical input path")
    s=p.lstat();need(stat.S_ISREG(s.st_mode) and s.st_nlink==1 and 0<s.st_size<=limit,"bounded ordinary single-link input")
    b=p.read_bytes();need(len(b)==s.st_size,"exact input size");return b
def read_request(source,request,request_sha):
    data=regular(request,8*1024*1024);need(pin(request_sha) and sha(data)==request_sha,"exact request file pin")
    r=validate(json.loads(data));need(data==canonical(r),"exact canonical request")
    need(sha(regular(source,256*1024*1024))==r["source_sha256"],"stale saved source")
    return r
def verify_live_cold(r,rows):
    validate(r);need(rows==r["roles"],"live versus cold raw/evaluated/material identity")
def reserve_output(source,request,out):
    out=Path(out);source=Path(source);request=Path(request)
    need(out.is_absolute() and out.resolve()==out and not out.exists() and not out.is_relative_to(source.parent) and not out.is_relative_to(request.parent),"fresh local destination outside input trees")
    out.mkdir(mode=0o700);need(stat.S_IMODE(out.stat().st_mode)==0o700,"private exclusive output")
def exclusive(path,raw):
    fd=os.open(path,os.O_WRONLY|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW,0o600)
    with os.fdopen(fd,'wb') as f:f.write(raw)

def validate_static_dependencies(roles,objects):
    """Pure actual-inventory policy; actual values measured by Blender caller."""
    names={row["role"]:row["object"] for row in roles}
    need(set(names)==set(ROLES) and set(names.values())<=set(objects),"exact static declared role inventory")
    for name,row in objects.items():
        schema(row,("type","parent","dynamic","linked"))
        need(type(row["dynamic"])is bool and not row["dynamic"] and type(row["linked"])is bool and not row["linked"],"no actual dynamic/linked dependencies")
        if name in names.values():
            need(row["type"]=="MESH","declared static mesh")
            permitted=(None,names["Skin"]) if name!=names["Skin"] else (None,)
            need(row["parent"] in permitted,"only intentional direct static eye-to-skin parent")
        else:need(row["type"]=="CAMERA" and row["parent"] is None,"only inert local unparented camera metadata")
def validate_texture_sampling(projection,extension,interpolation):
    need((projection,extension,interpolation)==("FLAT","REPEAT","Linear"),"exact supported flat/repeat/linear UV sampling")
