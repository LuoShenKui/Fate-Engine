"""Private explicit direct-cage review, not a morph or stage authority."""
import math
from static_inspection_request import canonical,sha,need,pin,label,schema,ROLES

SCHEMA="fate.artist.continuous-cage-review-request.v1"
def validate(r):
    schema(r,("schema","neutral_sha256","candidate_sha256","roles","editable_raw_faces","landmarks","artist_intent"))
    need(r["schema"]==SCHEMA and pin(r["neutral_sha256"]) and pin(r["candidate_sha256"]) and r["neutral_sha256"]!=r["candidate_sha256"],"explicit distinct saved source pins")
    roles=r["roles"]
    need(type(roles)is list and len(roles)==3,"exact three roles")
    for role,row in zip(ROLES,roles,strict=True):
        schema(row,("role","object"));need(row["role"]==role and label(row["object"]),"exact named role")
    need(len({x["object"] for x in roles})==3,"distinct role objects")
    f=r["editable_raw_faces"]
    need(type(f)is list and 0<len(f)<=20000 and all(type(i)is int and 0<=i<20000 for i in f) and f==sorted(set(f)),"explicit unique ordered raw face domain")
    need(label(r["artist_intent"]),"explicit artist-declared intent, not verified authorship")
    m=r["landmarks"];need(type(m)is list and len(m)<=128,"bounded optional explicit landmarks")
    for x in m:
        schema(x,("id","triangle","vertices","barycentric"))
        need(label(x["id"]) and type(x["triangle"])is int and 0<=x["triangle"]<40000,"explicit indexed raw triangle landmark")
        v=x["vertices"];b=x["barycentric"]
        need(type(v)is list and len(v)==3 and all(type(i)is int and 0<=i<40000 for i in v) and len(set(v))==3,"exact ordered raw triangle vertices")
        need(type(b)is list and len(b)==3 and all(type(t) in (float,int) and math.isfinite(t) and 0<=t<=1 for t in b) and abs(sum(b)-1)<=1e-9,"explicit barycentric weights")
    need(len({x["id"] for x in m})==len(m),"unique landmark IDs")
    return r

def domain(faces,selected):
    """Actual full indexed connected closed manifold; region connected along edges."""
    from collections import defaultdict
    n=len(faces);sel=set(selected)
    need(0<len(sel)<n and sel<=set(range(n)),"proper actual nonempty raw domain")
    edges=defaultdict(list);vertices=set();incident=defaultdict(set)
    for i,f in enumerate(faces):
        need(len(f) in (3,4) and len(set(f))==len(f),"ordinary indexed triangle/quad cage")
        vertices.update(f)
        for v in f:incident[v].add(i)
        for a,b in zip(f,f[1:]+f[:1]):edges[tuple(sorted((a,b)))].append((i,a,b))
    need(all(len(x)==2 and x[0][1:]==x[1][1:][::-1] for x in edges.values()),"closed consistently oriented raw manifold")
    adj=[set() for _ in faces];boundary=set();fans=defaultdict(lambda:defaultdict(set))
    for edge,(a,b) in edges.items():
        i,j=a[0],b[0];adj[i].add(j);adj[j].add(i)
        for v in edge:fans[v][i].add(j);fans[v][j].add(i)
        if (i in sel)!=(j in sel):boundary.update(edge)
    def connected(s):
        seen=set();todo=[next(iter(s))]
        while todo:
            i=todo.pop()
            if i in seen:continue
            seen.add(i);todo.extend((adj[i]&s)-seen)
        return seen==s
    for v,fs in incident.items():
        need(all(len(fans[v][i])==2 for i in fs),"closed single raw vertex fan")
        seen=set();todo=[next(iter(fs))]
        while todo:
            i=todo.pop()
            if i in seen:continue
            seen.add(i);todo.extend(fans[v][i]-seen)
        need(seen==fs,"no pinched raw vertex fan")
    need(connected(set(range(n))) and connected(sel) and boundary,"one connected actual body and one connected declared domain")
    protected={v for i,f in enumerate(faces) if i not in sel for v in f}
    need(boundary<=protected and vertices-protected,"actual shared boundary protected and interior exists")
    return protected,boundary,edges
