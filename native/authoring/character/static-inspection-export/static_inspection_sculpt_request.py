"""Explicit local evaluated relative-key snapshot contract; not v1 revision/admission."""
import json,math,struct
from static_inspection_request import (
    SCHEMA as BASE_SCHEMA,canonical,sha,need,pin,label,schema,validate as validate_base,
    regular,
)
SCHEMA="fate.static-inspection.local-relative-key-request.v1"

def validate(r):
    schema(r,("schema","source_sha256","neutral_roles","posed_roles","skin_raw_faces","editable_raw_faces","relative_key"))
    need(r["schema"]==SCHEMA,"explicit evaluated static review only")
    for k in ("neutral_roles","posed_roles"):
        validate_base({"schema":BASE_SCHEMA,"source_sha256":r["source_sha256"],"roles":r[k],"skin_raw_faces":r["skin_raw_faces"]})
    for i,(a,b) in enumerate(zip(r["neutral_roles"],r["posed_roles"],strict=True)):
        need({k:v for k,v in a.items() if k!="evaluated_sha256"}=={k:v for k,v in b.items() if k!="evaluated_sha256"},"exact raw/material/role identity")
        need((a["evaluated_sha256"]!=b["evaluated_sha256"]) if i==0 else a==b,"actual Skin change only; both eyes exact")
    e=r["editable_raw_faces"];f=r["skin_raw_faces"];n=r["neutral_roles"][0]["raw_face_count"]
    need(type(e)is list and 0<len(e)<n and all(type(i)is int and 0<=i<n for i in e) and e==sorted(set(e)) and set(e)<=set(f),"explicit editable raw faces within selection; protected complement")
    q=r["relative_key"];schema(q,("name","weight","coordinates_sha256"))
    need(label(q["name"]) and q["name"]!="Basis" and pin(q["coordinates_sha256"]),"explicit single named relative key and coordinate pin")
    x=q["weight"];need(type(x) in (int,float) and math.isfinite(x) and 0<x<=1 and struct.unpack("<f",struct.pack("<f",x))[0]==x,"exact positive f32 weight <=1")
    return r

def read_request(source,request,request_pin):
    raw=regular(request,8*1024*1024)
    need(pin(request_pin) and sha(raw)==request_pin,"exact sculpt request pin")
    r=validate(json.loads(raw));need(raw==canonical(r),"canonical sculpt request")
    need(sha(regular(source,256*1024*1024))==r["source_sha256"],"exact saved sculpt source")
    return r
