"""Pure explicit local multisurface authoring plan; not a runtime authority."""
import json,os,stat
from pathlib import Path
from verify_generic_multisurface_glb import need,shape,arr,ident,label,digest_string,strict,sha,MAX_NODES

SCHEMA="fate.artist.generic-deform-rig.v2"
MAX_SURFACES=8
MAX_PLAN=1024*1024
MiB=1024*1024
def canonical(x):return (json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False)+"\n").encode()
def read(path,limit):
    p=Path(path);need(p.is_absolute() and p.resolve(strict=True)==p,"canonical local input")
    def check(s):
        need(stat.S_ISREG(s.st_mode) and s.st_uid==os.geteuid() and not s.st_mode&0o022 and s.st_nlink==1 and 0<s.st_size<=limit,"bounded owner-local ordinary single-link input")
        return (s.st_dev,s.st_ino,s.st_size,s.st_mtime_ns)
    before=check(p.lstat())
    fd=os.open(p,os.O_RDONLY|os.O_NOFOLLOW)
    with os.fdopen(fd,"rb") as f:
        need(check(os.fstat(f.fileno()))==before,"exact unchanged input identity before FD read")
        b=f.read(limit+1)
        need(len(b)==before[2] and check(os.fstat(f.fileno()))==before,"exact unchanged input identity after FD read")
    need(check(p.lstat())==before,"exact unchanged input pathname identity after read")
    return b
def pin(path,h,limit):
    b=read(path,limit);need(digest_string(h) and sha(b)==h,"exact independently selected input pin");return b
def fresh(path,*inputs):
    p=Path(path)
    need(p.is_absolute() and p.resolve()==p and not p.exists() and p.parent.is_dir()
         and all(not p.is_relative_to(Path(q).parent) and not Path(q).is_relative_to(p) for q in inputs),"fresh private sibling outside input trees")
    p.mkdir(mode=0o700);private_dir(p);return p
def private_dir(p):
    s=p.lstat();need(p.is_absolute() and p.resolve()==p and stat.S_ISDIR(s.st_mode) and s.st_uid==os.geteuid() and stat.S_IMODE(s.st_mode)==0o700,"exact owner private output directory")
def write(p,b):
    with os.fdopen(os.open(p,os.O_WRONLY|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW,0o600),"wb") as f:f.write(b)
def validate(plan):
    shape(plan,("schema","rig","bones","surfaces","semantic_groups"))
    need(plan["schema"]==SCHEMA,"explicit separate generic v2 plan")
    rig=plan["rig"];shape(rig,("id","object"));need(ident(rig["id"]) and label(rig["object"]),"explicit rig stable ID/name")
    ids={rig["id"]};names={rig["object"]};bone_ids=set();bone_names=set()
    for b in arr(plan["bones"],1,MAX_NODES-3):
        shape(b,("id","bone"));need(ident(b["id"]) and label(b["bone"]) and b["id"] not in ids and b["bone"] not in names,"unique stable bone ID/actual name")
        ids.add(b["id"]);names.add(b["bone"]);bone_ids.add(b["id"]);bone_names.add(b["bone"])
    surface_ids=set();roles=set();materials=set();exclusive=set()
    for s in arr(plan["surfaces"],2,MAX_SURFACES):
        shape(s,("id","node_id","object","role","material","allowed_bones","exclusive_bone"))
        need(ident(s["id"]) and ident(s["node_id"]) and s["id"]!=s["node_id"] and not {s["id"],s["node_id"]}&ids and label(s["object"]) and s["object"] not in names,"unique explicit surface owner and node")
        need(ident(s["role"]) and s["role"] not in roles and label(s["material"]) and s["material"] not in materials,"unique explicit role and neutral material")
        ids.update((s["id"],s["node_id"]));surface_ids.add(s["id"]);names.add(s["object"]);roles.add(s["role"]);materials.add(s["material"])
        allowed=arr(s["allowed_bones"],1,len(bone_ids));need(all(ident(k) and k in bone_ids for k in allowed) and len(set(allowed))==len(allowed),"actual owner allowed stable deform IDs")
        e=s["exclusive_bone"]
        need(e is None or (ident(e) and allowed==[e] and e not in exclusive),"one exclusive rigid unit owner")
        if e is not None:exclusive.add(e)
    need(len(ids)-len(surface_ids)<=MAX_NODES,"actual aggregate runtime node budget")
    for s in plan["surfaces"]:
        e=s["exclusive_bone"];need(not ((set(s["allowed_bones"])-({e} if e else set()))&exclusive),"foreign exclusive bone domain")
    claimed=set();group_ids=set()
    for g in arr(plan["semantic_groups"],0,128):
        shape(g,("id","kind","root","bones"))
        need(ident(g["id"]) and ident(g["kind"]) and g["id"] not in group_ids and g["id"] not in ids and ident(g["root"]),"unique arbitrary semantic group")
        members=arr(g["bones"],1,len(bone_ids))
        need(all(ident(k) and k in bone_ids for k in members) and len(set(members))==len(members) and g["root"] in members and not claimed&set(members),"explicit disjoint semantic members")
        group_ids.add(g["id"]);claimed.update(members)
    return plan
def read_plan(path,h):
    raw=pin(path,h,MAX_PLAN);p=validate(strict(raw,MAX_PLAN));need(canonical(p)==raw,"exact canonical explicit v2 plan");return p
def semantic_tree(plan,parents):
    """Exact actual deform subtree membership, no inferred anatomy."""
    declared={b["id"] for b in plan["bones"]};need(set(parents)==declared,"exact actual stable deform graph")
    descendants={k:set() for k in declared}
    for k in declared:
        n=k;seen=set()
        while n is not None:
            need(n in declared and n not in seen,"actual deform ancestry escapes/cycles");seen.add(n);descendants[n].add(k);n=parents[n]
    for g in plan["semantic_groups"]:
        need(set(g["bones"])==descendants[g["root"]],"declared semantic group is not complete actual subtree")
    return True
