"""Exact actual rejected plate preview intersection localization, read-only."""
import bpy,sys,json,hashlib
from pathlib import Path
from collections import Counter
from mathutils.bvhtree import BVHTree
source,receipt,out=map(Path,sys.argv[sys.argv.index("--")+1:])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
r=json.loads(receipt.read_text());before=sha(source);assert before==r["blend_sha256"] and not r["strict_source_gate_pass"]
name="Artist_Bob_V01_Draft"
with bpy.data.libraries.load(str(source),link=False)as(src,dst):
 assert name in src.objects;dst.objects=[name]
o=dst.objects[0];assert o.name==name
m=o.data;V=[v.co.copy()for v in m.vertices];groups={}
for a in r["draft_review"]["lock_ranges"]:
    polys=list(m.polygons[a["face_start"]:a["face_start"]+a["face_count"]]);tris=[]
    for p in polys:
        x,y,z,w=tuple(p.vertices);tris.extend([(x,y,z),(x,z,w)])
    groups[a["lock_id"]]={"tri":tris,"tree":BVHTree.FromPolygons(V,tris,all_triangles=True)}
def bounds(points):return [[min(q[i]for q in points),max(q[i]for q in points)]for i in range(3)]
rows=[]
for a,b in ((x["a"],x["b"])for x in r["interplate_pairs"]):
    A,B=groups[a],groups[b];hits=A["tree"].overlap(B["tree"])
    aa=[i for i,j in hits];bb=[j for i,j in hits]
    # Each longitudinal interval owns four quads/eight triangles.
    def details(ids,g):
        touched=set(ids);pts=[V[j]for i in touched for j in g["tri"][i]]
        return {"row_intervals":dict(sorted(Counter(i//8 for i in touched).items())),
                "touched_triangles":len(touched),"bounds_xyz_m":bounds(pts)}
    rows.append({"a":a,"b":b,"triangle_pairs":len(hits),"a_details":details(aa,A),"b_details":details(bb,B)})
assert [(p["a"],p["b"],p["triangle_pairs"])for p in rows]==[(p["a"],p["b"],p["triangle_pairs"])for p in r["interplate_pairs"]]
assert sha(source)==before
out.write_text(json.dumps({"source_sha256":before,"source_unchanged":True,"exact_pair_count_reproduced":True,"pairs":rows},indent=2)+"\n")
print(json.dumps(rows,indent=2))
