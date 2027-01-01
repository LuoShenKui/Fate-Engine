"""Pure validation for explicit artist-owned neutral human landmarks/weights.

No anatomy positions, inferred vertex IDs, bone heat, shape changes or CLR
rig data originate here. This is an opt-in standard-human authoring adapter,
not a constraint on the generic Fate skeleton engine.
"""
import collections
import hashlib
import json
import math
import re

PLAN = "fate.artist.standard-neutral-deform-rig.v1"
WEIGHTS = "fate.artist.standard-neutral-body-weights.v1"
ID = re.compile(r"[A-Za-z0-9_.:-]{1,63}\Z")
SHA = re.compile(r"[0-9a-f]{64}\Z")

def need(condition, reason):
    if not condition:
        raise ValueError(reason)

def keys(value, required):
    need(type(value) is dict and set(value) == set(required), "Exact object fields required")

def identifier(value):
    need(type(value) is str and ID.fullmatch(value) is not None, "Invalid explicit ID")
    return value

def digest(value):
    return hashlib.sha256(json.dumps(value,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()

def read_json(path, limit):
    need(path.stat().st_size <= limit, "Authored input exceeds bounded size")
    raw=path.read_bytes()
    need(0<len(raw)<=limit,"Authored input empty or exceeds bounded size")
    def pairs(rows):
        out={}
        for k,v in rows:
            need(k not in out,"Duplicate JSON field")
            out[k]=v
        return out
    def invalid(_):raise ValueError("Nonfinite JSON number")
    return json.loads(raw,object_pairs_hook=pairs,parse_constant=invalid),hashlib.sha256(raw).hexdigest()

def vector(x, magnitude=5.0):
    need(type(x) is list and len(x)==3 and all(type(v) in (int,float) and math.isfinite(v) and abs(v)<=magnitude for v in x),
         "Finite metre-space vector required")
    return tuple(float(v) for v in x)

def sub(a,b):return tuple(x-y for x,y in zip(a,b))
def norm(v):return math.sqrt(sum(x*x for x in v))
def dot(a,b):return sum(x*y for x,y in zip(a,b))

# Semantic hierarchy for this human adapter only. Internal source bone IDs
# are artist-owned; no old Fate name/rest or fixed native joint count.
PARENTS={"root":None,"pelvis":"root","spine":"pelvis","chest":"spine","neck":"chest","head":"neck"}
for side in ("L","R"):
    for role,parent in (("clavicle","chest"),("upper_arm","clavicle"),("forearm","upper_arm"),("hand","forearm"),
                        ("thigh","pelvis"),("shin","thigh"),("foot","shin"),("toe","foot"),("eye","head")):
        PARENTS[role+"."+side]=parent+"."+side if parent not in ("chest","pelvis","head") else parent
    for digit in ("thumb","index","middle","ring","little"):
        parent="hand."+side
        for i in range(1,3 if digit=="thumb" else 4):
            role=digit+"."+str(i)+"."+side;PARENTS[role]=parent;parent=role
EYES={"eye.L":"eye.L","eye.R":"eye.R"}

def anchor_point(anchor, meshes):
    keys(anchor,("mesh","triangle","barycentric","surface_m"))
    domain=anchor["mesh"];need(domain in meshes,"Unknown source anchor mesh")
    tri=anchor["triangle"];vertices=meshes[domain]["vertices"];triangles=meshes[domain]["triangles"]
    need(type(tri) is list and len(tri)==3 and all(type(x) is int and 0<=x<len(vertices) for x in tri)
         and len(set(tri))==3 and tuple(tri) in triangles,"Anchor not an actual oriented source triangle")
    b=vector(anchor["barycentric"],1.0)
    need(all(w>=0 for w in b) and abs(sum(b)-1.)<=1e-7,"Invalid triangle barycentric weights")
    point=tuple(sum(b[k]*vertices[tri[k]][i] for k in range(3)) for i in range(3))
    need(norm(sub(point,vector(anchor["surface_m"])))<=2e-6,"Stale source anchor correspondence")
    return domain,point

def landmarks(rows, meshes):
    need(type(rows) is list and 2<=len(rows)<=256,"Bounded explicit landmark inventory required")
    out={}
    for row in rows:
        keys(row,("id","position_m","anchors"))
        key=identifier(row["id"]);need(key not in out,"Duplicate landmark ID")
        p=vector(row["position_m"]);anchors=row["anchors"]
        need(type(anchors) is list and 1<=len(anchors)<=8,"Explicit surface anchors required")
        resolved=[anchor_point(a,meshes) for a in anchors]
        domains={d for d,_ in resolved};need(len(domains)==1,"Landmark mixes unrelated source domains")
        # Coarse fail-closed guard only, not an anatomical fit claim.
        cap=.03 if next(iter(domains)) in EYES else .25
        need(all(norm(sub(p,v))<=cap for _,v in resolved),"Internal joint not adjacent to authored surface witnesses")
        out[key]=(p,next(iter(domains)))
    return out

def bone_graph(rows, marks, meshes):
    need(type(rows) is list and len(rows)==len(PARENTS),"Complete standard human role inventory required")
    by_id={};by_role={};used=set();segments=set()
    for row in rows:
        keys(row,("id","role","parent","head","tail","roll_axis_unit","deform"))
        key=identifier(row["id"]);role=row["role"]
        need(role in PARENTS and role not in by_role and key not in by_id,"Missing/duplicate standard role or bone ID")
        need(type(row["deform"]) is bool and row["deform"]==(role!="root"),"Only root control is non-deform")
        head,tail=row["head"],row["tail"]
        need(head in marks and tail in marks and head!=tail,"Missing bone landmark")
        h,hd=marks[head];t,td=marks[tail];d=sub(t,h);length=norm(d)
        need(.002<=length<=.6,"Degenerate or overlong bone")
        pair=frozenset((h,t));need(pair not in segments,"Coincident duplicate rest-bone segment");segments.add(pair)
        axis=vector(row["roll_axis_unit"],1.0)
        need(abs(norm(axis)-1.)<=1e-6 and abs(dot(axis,d)/length)<=1e-5,"Roll axis must be unit and perpendicular to rest bone")
        domain=EYES.get(role,"body")
        need(hd==td==domain,"Bone landmarks have wrong actual source domain")
        if role in EYES:
            vs=meshes[domain]["vertices"]
            center=tuple((min(v[k] for v in vs)+max(v[k] for v in vs))*.5 for k in range(3))
            need(norm(sub(h,center))<=.001,"Explicit eye pivot does not match actual globe center")
        by_id[key]=dict(row,head_m=h,tail_m=t,roll=axis);by_role[role]=key;used|={head,tail}
    need(set(by_role)==set(PARENTS) and used==set(marks),"Missing role or unused landmark")
    for key,b in by_id.items():
        expected=PARENTS[b["role"]]
        need(b["parent"]==(by_role[expected] if expected else None),"Explicit semantic parent mismatch")
        role=b["role"]
        branch=role=="pelvis" or role.startswith(("clavicle.","thigh.","eye.")) or any(role.startswith(d+".1.") for d in ("thumb","index","middle","ring","little"))
        if expected and not branch:
            need(by_id[b["parent"]]["tail"]==b["head"],"Connected anatomical chain must share explicit end/start landmark")
        if role in EYES:
            need(not any(x["parent"]==key for x in by_id.values()),"Eye joint must be leaf")
    # Stable actual parent-first construction, no dependence on JSON row order.
    ordered=[];remaining=set(by_id)
    while remaining:
        ready=sorted(k for k in remaining if by_id[k]["parent"] is None or by_id[k]["parent"] not in remaining)
        need(bool(ready),"Cyclic rig hierarchy")
        for k in ready:ordered.append(by_id[k]);remaining.remove(k)
    return ordered

def validate_plan(doc, source_sha, source_witness, meshes):
    keys(doc,("schema","source_sha256","source_witness_sha256","landmarks","bones"))
    need(doc["schema"]==PLAN and doc["source_sha256"]==source_sha and doc["source_witness_sha256"]==source_witness
         and all(SHA.fullmatch(x) for x in (source_sha,source_witness)),"Exact source and geometry witness required")
    need(set(meshes)=={"body","eye.L","eye.R"},"Exact body and two independent eye sources required")
    return bone_graph(doc["bones"],landmarks(doc["landmarks"],meshes),meshes)

def _connected(items, adjacency):
    first=next(iter(items));seen={first};todo=[first]
    while todo:
        for n in adjacency[todo.pop()]&items-seen:
            seen.add(n);todo.append(n)
    return seen==items

def validate_weights(doc, plan_sha, source_witness, bones, vertex_count, edges):
    keys(doc,("schema","plan_sha256","source_witness_sha256","regions","vertices"))
    need(doc["schema"]==WEIGHTS and doc["plan_sha256"]==plan_sha and doc["source_witness_sha256"]==source_witness,
         "Weight plan differs from exact source/rig")
    by_id={b["id"]:b for b in bones}
    allowed_body={k for k,b in by_id.items() if b["deform"] and b["role"] not in EYES}
    graph={k:set() for k in by_id}
    for k,b in by_id.items():
        if b["parent"] is not None:graph[k].add(b["parent"]);graph[b["parent"]].add(k)
    regions={};region_rows=doc["regions"]
    need(type(region_rows) is list and 1<=len(region_rows)<=256,"Bounded explicit topology regions required")
    for row in region_rows:
        keys(row,("id","permitted_bones"))
        key=identifier(row["id"]);values=row["permitted_bones"]
        need(type(values) is list and 1<=len(values)<=16 and len(set(values))==len(values),"Invalid region bone inventory")
        allowed=set(values)
        need(key not in regions and allowed<=allowed_body and _connected(allowed,graph),"Region allows disconnected or non-body bones")
        regions[key]=allowed
    rows=doc["vertices"]
    need(type(rows) is list and len(rows)==vertex_count,"Every actual body vertex needs one explicit weight row")
    out={};members=collections.defaultdict(set);used_bones=set()
    for row in rows:
        keys(row,("vertex","region","influences"));i=row["vertex"];region=row["region"]
        need(type(i) is int and 0<=i<vertex_count and i not in out and region in regions,"Invalid/duplicate vertex or region")
        weights=row["influences"];need(type(weights) is list and 1<=len(weights)<=4,"Body weights require one to four positive influences, no truncation")
        vals={}
        for item in weights:
            keys(item,("bone","weight"));k=item["bone"];w=item["weight"]
            need(k in regions[region] and k not in vals and type(w) in (int,float) and math.isfinite(w) and 0<w<=1,
                 "Invalid, duplicate, cross-region or eye/root body influence")
            vals[k]=float(w);used_bones.add(k)
        need(abs(sum(vals.values())-1.)<=1e-6,"Explicit body weights are not normalized")
        out[i]=vals;members[region].add(i)
    need(set(members)==set(regions) and used_bones==allowed_body,"Unused region or unweighted declared body deform bone")
    adjacent={i:set() for i in range(vertex_count)}
    for a,b in edges:adjacent[a].add(b);adjacent[b].add(a)
    need(all(_connected(v,adjacent) for v in members.values()),"Topology region is disconnected; author separate connected regions")
    return out
