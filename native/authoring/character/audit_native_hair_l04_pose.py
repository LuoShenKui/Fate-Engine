"""Strict actual native skinned L04 shell: no arbitrary contact exemption.
Blender provides only BVH and vector math; pose positions are actual native
Ozz/SkinPosition, not Blender resampling or authored cage approximation.
"""
import hashlib,json,math,sys
from pathlib import Path
from mathutils import Matrix,Vector
from mathutils.bvhtree import BVHTree

NAME="Fate_Hair_BackSideShell_Study"
CAP="Fate_Hair_Cap_Original"
def need(v,msg):
    if not v:raise ValueError(msg)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def mat(m):return Matrix([[m[4*c+r] for c in range(4)] for r in range(4)])
def cross(v,t):
    a,b,c=(v[i]for i in t);return (b-a).cross(c-a)

def main(dump,rootmap,rootmap_sha,out):
    need(not out.exists() and sha(rootmap)==rootmap_sha,"Fresh receipt and exact root membership digest required")
    d=json.loads(dump.read_text());r=json.loads(rootmap.read_text())
    need(d["schema"]=="fate.native.L04.actual-ozz-hair-contact.v1" and d["art_accepted"] is False and
         r["kind"]=="fate.original.hair-wrap-contact-map.v1" and r["study_glb_sha256"]==d["source_L04_glb_sha256"] and
         r["export_node"]==NAME and r["canonical_material"]=="Fate_Hair_Base" and r["root_local_boundary_m"]==.05 and
         r["visual_accepted"] is False and r["signed_runtime"] is False,
         "Exact reviewed L04 source root correspondence required")
    need(len(d["poses"])==33 and [x["phase"] for x in d["poses"]]==[i/32 for i in range(33)],"Wrong actual Ozz phase clock")
    g=d["meshes"];h=g[NAME];need(h["material"]=="Fate_Hair_Base" and h["semantic"]=="Hair" and CAP in g,"Actual new HairBase/cap roles missing")
    tri=[tuple(t)for t in h["triangles"]]
    rest=[Vector(v)for v in h["rest"]];source=[Vector(v)for v in h["source_position"]]
    need(len(rest)==len(source)==len(r["export_to_source_vertex"])==3938 and len(tri)==7104,"Actual native shell stream differs from reviewed export")
    roots=r["export_root_vertices"];weld=r["export_to_source_vertex"];srcroot=set(r["source_root_vertices"])
    need(len(roots)==59 and len(srcroot)==53 and sorted(set(weld))==list(range(3554)) and
         roots==[i for i,v in enumerate(weld)if v in srcroot],"Invalid explicit authored root membership or seam equivalence")
    groups={}
    for i,v in enumerate(weld):
        if v in groups:need(source[groups[v]]==source[i],"Actual source seam positions differ")
        else:groups[v]=i
    wt=h["weights"];need(len(wt)==len(rest),"Native hair skin rows missing")
    j=d["skin_joints"]
    used={j[i]["name"] for row in wt for i,w in row if w>0}
    need(used=={"Fate_Head","Fate_Neck","Fate_Chest"},"Unexpected actual native shell skin weights")
    head=next(x["node"] for x in j if x["name"]=="Fate_Head")
    restareas=[cross(rest,t).length*.5 for t in tri];nrm=[cross(source,t).normalized()for t in tri]
    need(all(x>1e-10 for x in restareas),"Actual native rest degeneracy")
    # For UV/flat-normal split boundaries only exact source vertex identity
    # is used for adjacency; no broad spatial overlap exemption.
    welded=[{weld[i]for i in t}for t in tri]
    expected_other={name for name in g if name!=NAME}
    need(len(expected_other)==38,"Actual retained semantic mesh owner set incomplete")
    faces={name:[tuple(t)for t in g[name]["triangles"]]for name in expected_other}
    cases=[]
    for idx,case in enumerate(d["poses"]):
        p={name:[Vector(v)for v in vv]for name,vv in case["positions"].items()}
        need(set(p)==set(g) and all(len(p[name])==len(g[name]["rest"])for name in g),"Actual pose mesh cardinality changed")
        v=p[NAME];tree=BVHTree.FromPolygons(v,tri,all_triangles=True,epsilon=0)
        overflow=len({(a,b)for a,b in tree.overlap(tree)if a<b and not welded[a]&welded[b]})
        pose=case["world_matrices"]
        blend=[(mat(pose[x["node"]])@mat(x["inverse_bind"])).to_3x3()for x in j]
        inv=mat(pose[head]).inverted()
        root_local=min((inv@v[i]).y for i in roots)
        ratios=[];dots=[]
        for k,t in enumerate(tri):
            q=cross(v,t);n=nrm[k];expected=Vector((0,0,0))
            for i in t:
                for bone,w in wt[i]:expected+=(blend[bone]@n)*(w/3.)
            ratios.append(q.length*.5/restareas[k]);dots.append(q.normalized().dot(expected.normalized())if q.length>1e-10 and expected.length>1e-10 else -1.)
        hit={};cap_root=0;cap_lower=0;gap=None
        for name in sorted(expected_other):
            vv=p[name];tt=faces[name];other=BVHTree.FromPolygons(vv,tt,all_triangles=True,epsilon=0)
            pairs=tree.overlap(other)
            if name==CAP:
                gap=max(other.find_nearest(v[i])[3]*1000 for i in roots)
                for a,b in pairs:
                    low=min([(inv@v[i]).y for i in tri[a]]+[(inv@vv[i]).y for i in tt[b]])
                    if low>=root_local-.05:cap_root+=1
                    else:cap_lower+=1
            elif pairs:hit[name]=len(pairs)
        row={"index":idx,"phase":case["phase"],"unapproved_cross_mesh_pairs":hit,"cap_root_pairs":cap_root,
             "cap_lower_pairs":cap_lower,"root_gap_max_mm":gap,"nonadjacent_self_pairs":overflow,
             "min_area_ratio":min(ratios),"min_transported_orientation":min(dots)}
        print("ActualHair",idx,len(hit),cap_lower,overflow,row["root_gap_max_mm"],row["min_transported_orientation"],flush=True)
        cases.append(row)
    accepted=all(not x["unapproved_cross_mesh_pairs"] and x["cap_lower_pairs"]==0 and x["root_gap_max_mm"]<=2.5 and
                 x["nonadjacent_self_pairs"]==0 and x["min_area_ratio"]>=.15 and x["min_transported_orientation"]>.15 for x in cases)
    receipt={"schema":1,"scope":"native pure Ozz Move / actual skin positions, no Jolt final presentation claim",
        "native_dump_sha256":sha(dump),"root_map_sha256":rootmap_sha,"character_sha256":d["character_sha256"],
        "move_sha256":d["move_sha256"],"cases":cases,"actual_legacy_cap_only_root_exception":True,"strict_hair_contact_pass":accepted,
        "visual_accepted":False,"native_production_admitted":False}
    with out.open("x")as f:json.dump(receipt,f,indent=2);f.write("\n")
    print("Actual native L04 strict combined hair gate",accepted)
    if not accepted:raise ValueError("Native L04 combined hair rejected; no automatic source revision admission")
if __name__=="__main__":
    a=sys.argv[sys.argv.index("--")+1:]
    main(Path(a[0]),Path(a[1]),a[2],Path(a[3]))
