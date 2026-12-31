"""Read-only actual source topology/eye metrics and rejected morph edge-strain diagnosis.
No shape edits, no rendering, no source vertex coordinates exported.
"""
import bpy,sys,json,math,hashlib
from pathlib import Path
from collections import Counter,defaultdict
from mathutils import Vector
from mathutils.bvhtree import BVHTree
bundle,candidate,receipt,out=map(Path,sys.argv[sys.argv.index("--")+1:])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def stat(values):
    if not values:return {"n":0}
    a=sorted(values)
    def p(x):return a[round((len(a)-1)*x)]
    return {"n":len(a),"min":a[0],"p05":p(.05),"median":p(.5),"p95":p(.95),"max":a[-1]}
def bounds(v):return [Vector([min(x[i] for x in v) for i in range(3)]),Vector([max(x[i] for x in v) for i in range(3)])]
def eye_local(head,eye):
    M=head.matrix_world.inverted()@eye.matrix_world
    v=[M@p.co for p in eye.data.vertices];a,b=bounds(v)
    return v,(a+b)*.5,b-a
def faceset_values(mesh):
    for name in (".sculpt_face_set","sculpt_face_set","face_set"):
        a=mesh.attributes.get(name)
        if a and a.domain=="FACE" and a.data_type=="INT":return name,[q.value for q in a.data]
    return None,[None]*len(mesh.polygons)
def face_graph(mesh):
    edges=defaultdict(list)
    for p in mesh.polygons:
        v=tuple(p.vertices)
        for a,b in zip(v,v[1:]+v[:1]):edges[tuple(sorted((a,b)))].append(p.index)
    return edges
def components(ids,adj):
    left=set(ids);result=[]
    while left:
        q=[left.pop()];n=1
        while q:
            for v in adj[q.pop()]:
                if v in left:left.remove(v);q.append(v);n+=1
        result.append(n)
    return sorted(result,reverse=True)
def contact_metrics(head,eye,cv,center,diam,sets,adj):
    m=head.data;m.calc_loop_triangles();eye.data.calc_loop_triangles()
    V=[v.co.copy() for v in m.vertices]
    # Exact actual triangles, localized by the explicit actual eye extent,
    # not an inferred eyelid contour. No arbitrary reconstruction.
    T=[];pid=[]
    for tri in m.loop_triangles:
        rows=tuple(tri.vertices)
        if all(abs((V[j]-center).x)<diam.x*2 and abs((V[j]-center).y)<diam.length*1.5 and abs((V[j]-center).z)<diam.z*2 for j in rows):
            T.append(rows);pid.append(tri.polygon_index)
    E=[tuple(t.vertices)for t in eye.data.loop_triangles]
    tree=BVHTree.FromPolygons(V,T,all_triangles=True)
    other=BVHTree.FromPolygons(cv,E,all_triangles=True)
    hits=tree.overlap(other)
    contact={pid[a]for a,b in hits}
    group=Counter(sets[p] for p in contact)
    ring=set(contact);visited=set(contact);layers=[]
    for _ in range(5):
        layers.append({"faces":len(ring),"quads":sum(len(m.polygons[p].vertices)==4 for p in ring),
                       "face_sets":{str(k):v for k,v in Counter(sets[p]for p in ring).items()}})
        ring={q for p in ring for q in adj[p]}-visited;visited|=ring
    return {"triangle_overlap_pairs":len(hits),"contact_polygons":len(contact),"contact_face_components":components(contact,adj),
            "contact_face_sets":{str(k):v for k,v in group.items()},"graph_distance_layers_from_actual_contacts":layers,
            "scope":"localized base surface BVH; overlap topology diagnostic, not accepted contact clearance or semantic eyelid loop"}

def inspect_head(name,eyes):
    o=bpy.data.objects[name];mesh=o.data
    graph=face_graph(mesh);adj=defaultdict(set)
    for p in graph.values():
        for a in p:adj[a].update(x for x in p if x!=a)
    set_name,sets=faceset_values(mesh)
    rec={"object":name,"source_vertices":len(mesh.vertices),"source_faces":len(mesh.polygons),
         "face_counts":dict(Counter(len(p.vertices) for p in mesh.polygons)),
         "attributes":[[a.name,a.domain,a.data_type] for a in mesh.attributes],"sculpt_face_set_attribute":set_name,
         "eye_rows":[]}
    if set_name and not eyes:
        groups=sorted(set(sets));stats={}
        for g in groups:
            ps=[i for i,v in enumerate(sets) if v==g]
            coords=[mesh.polygons[p].center for p in ps]
            a,b=bounds(coords)
            stats[str(g)]={"faces":len(ps),"quads":sum(len(mesh.polygons[p].vertices)==4 for p in ps),
                           "components":components(ps,adj),
                           "face_center_extent_m":[float(x) for x in b-a],
                           "boundary_edges_to_other_sets":sum(len(f)==2 and ((sets[f[0]]==g)!=(sets[f[1]]==g))for f in graph.values())}
        rec["actual_face_set_groups"]=stats
    if not eyes:
        rec["scope"]="standalone head base topology; eyes not present in prior selective file, no invented eye positions"
        return rec
    cs=[];ds=[]
    for e in eyes:
        eye=bpy.data.objects[e];v,c,d=eye_local(o,eye);cs.append(c);ds.append(d)
        rec["eye_rows"].append({"object":e,"vertices":len(eye.data.vertices),"faces":len(eye.data.polygons),
                  "diameter_in_head_local_m":[float(x) for x in d],"materials":len(eye.data.materials),
                  "actual_surface_contact":contact_metrics(o,eye,v,c,d,sets,adj)})
    distance=(cs[0]-cs[1]).length
    rec["eye_center_spacing_in_head_local_m"]=distance
    rec["eye_horizontal_diameter_to_center_spacing"]=[float(d.x/distance)for d in ds]
    # Face sets are authored topology partitions, not necessarily named. Summarize
    # eye-front group arrangement from actual object attributes only.
    if set_name:
        for er,c,d in zip(rec["eye_rows"],cs,ds):
            near=[p.index for p in mesh.polygons if abs((p.center-c).x)<1.25*d.x and
                  abs((p.center-c).z)<1.25*d.z and p.center.y<c.y+.1*d.y]
            er["front_orbit_face_set_counts"]={str(k):v for k,v in Counter(sets[q]for q in near).items()}
            # Entire connected group component is actual artist partition even
            # when group ID repeats elsewhere. No inference of semantic name.
            groups=set(sets[p]for p in near)
            gstats={}
            for g in groups:
                group=[p for p in near if sets[p]==g]
                gstats[str(g)]={"near_faces":len(group),"quads":sum(len(mesh.polygons[p].vertices)==4 for p in group),
                                "front_components":components(group,adj)}
            er["front_orbit_groups"]=gstats
    return rec

def face_normal(coords,poly):
    n=Vector((0,0,0));v=tuple(poly.vertices)
    for i in range(1,len(v)-1):n+=(coords[v[i]]-coords[v[0]]).cross(coords[v[i+1]]-coords[v[0]])
    return n.normalized() if n.length>1e-12 else None
def angle(a,b):
    return math.degrees(math.acos(max(-1.,min(1.,a.dot(b)))))
def inspect_rejected():
    s=bpy.context.scene;body=s.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"]
    eyes=[s.objects["Fate_Artist_CC0_Eye_"+x+"_Draft"] for x in ("L","R")]
    m=body.data;keys=m.shape_keys.key_blocks;basis=keys["Basis"];morph=keys["FATE_ARTIST_MatureAnime_Sketch01"]
    P=[p.co.copy() for p in basis.data];Q=[q.co.copy() for q in morph.data]
    # Exact source algorithm's authored radius/inner/outer values, used ONLY
    # to categorize existing failed displacement. Never fit or alter source.
    param=json.loads(receipt.read_text())["procedure"]
    rad=param["eye_support_radii_m"];inner=param["eye_support_inner"];outer=param["eye_support_outer"]
    centers=[eye_local(body,e)[1]for e in eyes]
    N=[face_normal(P,p)for p in m.polygons];K=[face_normal(Q,p)for p in m.polygons]
    record={}
    for (u,v),polys in face_graph(m).items():
        if len(polys)!=2:continue
        p=(P[u]+P[v])*.5;c=centers[0] if p.x>=0 else centers[1]
        r=math.sqrt(sum(((p[i]-c[i])/rad[i])**2 for i in range(3)))
        # Front-visible-orbit candidate region: exclude posterior socket
        # surfaces using actual eye center. This is an explicit exploratory
        # coordinate diagnostic, not semantic region assignment.
        if r>=1.60 or p.y>=c.y-.002:continue
        k="core" if r<inner else "transition" if r<outer else "outer"
        row=record.setdefault(k,{"edge_length_ratio":[],"relative_displacement_gradient":[],"rest_dihedral_degrees":[],
                                  "morph_dihedral_degrees":[],"absolute_dihedral_change_degrees":[]})
        l=(P[u]-P[v]).length
        a,b=polys
        if l<=1e-12 or not all(x is not None for x in (N[a],N[b],K[a],K[b])):continue
        d0=angle(N[a],N[b]);d1=angle(K[a],K[b])
        row["edge_length_ratio"].append((Q[u]-Q[v]).length/l)
        row["relative_displacement_gradient"].append(((Q[u]-P[u])-(Q[v]-P[v])).length/l)
        row["rest_dihedral_degrees"].append(d0);row["morph_dihedral_degrees"].append(d1);row["absolute_dihedral_change_degrees"].append(abs(d1-d0))
    return {"key":morph.name,"scope":"raw same-topology endpoint; actual source half/end clay reviewed separately",
            "front_local_predicate":"p.y < eye_center.y - .002m and r<1.60",
            "radial_inner_outer":[inner,outer],"radial_radii_m":rad,
            "zones":{k:{metric:stat(values)for metric,values in row.items()}for k,row in record.items()}}
def selective_load(path,names):
    # Do not open the whole large asset's scene or evaluate unrelated
    # display rigs/Multires. The in-memory objects are inspection-only;
    # disable modifiers before linking because this is base topology analysis.
    bpy.ops.wm.read_factory_settings(use_empty=True)
    expected=tuple(names)
    with bpy.data.libraries.load(str(path),link=False) as (src,dst):
        assert set(expected)<=set(src.objects)
        dst.objects=list(expected)
    scene=bpy.context.scene
    for name,o in zip(expected,dst.objects):
        assert o is not None and o.name==name,(name,o.name if o else None)
        for modifier in o.modifiers:modifier.show_viewport=False
        scene.collection.objects.link(o)
    bpy.context.view_layer.update()
    assert set(expected)<=set(scene.objects.keys()),(expected,list(scene.objects.keys()))

before={str(x.name):sha(x)for x in (bundle,candidate,receipt)}
assert before[bundle.name]=="25f8760463ac7078e5a6b0000a1a01dbd1e1c6119eb3750cf63e7530b26cc1a2"
heads=("GEO-body_female_stylized","GEO-body_female_realistic")
# Prior selective source file created from the actual upstream CC0 bundle:
# no standalone eye objects were explicitly appended. Use standalone head
# topology only; actual stylized/realistic eye comparisons use female bodies.
with bpy.data.libraries.load(str(bundle),link=False) as (src,dst):
    standalone_eyes=[n for n in ("GEO-head_stylized.eye.L","GEO-head_stylized.eye.R")if n in src.objects]
if len(standalone_eyes)!=2:standalone_eyes=[]
selective_load(bundle,["GEO-head_stylized"]+standalone_eyes+[n for h in heads for n in (h,h+".eye.L",h+".eye.R")])
result={"source_selective_sha256":before[bundle.name],"upstream_bundle_sha256":"3c121505651140ceb4d69fd1d8923f7788ffadd81672f5be14845a5f2c75c137",
    "sources":[inspect_head("GEO-head_stylized",standalone_eyes)]+[inspect_head(h,[h+".eye.L",h+".eye.R"])for h in heads],
    "load_method":"selective append from prior vetted 14MB study, only exact named meshes, modifiers disabled in memory for base topology, no save"}
selective_load(candidate,["Fate_Artist_CC0_Adult_ConnectedBody_Draft","Fate_Artist_CC0_Eye_L_Draft","Fate_Artist_CC0_Eye_R_Draft"])
result["rejected_candidate_sha256"]=before[candidate.name];result["rejected_candidate_raw_orbit_edge_diagnosis"]=inspect_rejected()
result["source_files_unchanged"]=before=={str(x.name):sha(x)for x in (bundle,candidate,receipt)}
result["no_raster_no_edits"]=True;result["art_accepted"]=False;result["runtime_accepted"]=False
assert result["source_files_unchanged"]
out.write_text(json.dumps(result,indent=2)+"\n")
print("ACTUAL ORBIT READ-ONLY",json.dumps({"sources":[(x["object"],x.get("eye_horizontal_diameter_to_center_spacing"),x["sculpt_face_set_attribute"])for x in result["sources"]],
     "rejected":result["rejected_candidate_raw_orbit_edge_diagnosis"]["zones"]},indent=2))
