"""Exact source-to-exported UV0 correspondence for explicit original head binds.

This proves corner correspondence on the *actual* Blender GLB streams;
source vertex numbers need not equal exported vertex numbers. It does not
sign pigment, approve art, or infer a UV layer from material/texture names.
"""
from collections import defaultdict
import hashlib
import math
import struct

from preflight_original_dcc_glb import GLB, array_item, expect


def canonical_uv(obj, layer):
    """Byte-compatible with artist pigment draft's version 1 fingerprint."""
    m = obj.data
    expect(len(layer.data) == len(m.loops) > 0, "UV loop coverage missing")
    h = hashlib.sha256()
    h.update(struct.pack(">III", len(m.vertices), len(m.loops), len(m.polygons)))
    coords = []
    for i, loop in enumerate(m.loops):
        u,v = map(float, layer.data[i].uv)
        expect(all(math.isfinite(x) and -1e-6 <= x <= 1.000001 for x in (u,v)),
               "UV layer outside finite [0,1] chart")
        coords.append((u,v))
        h.update(struct.pack(">Iff", loop.vertex_index,u,v))
    for p in m.polygons:
        h.update(struct.pack(">III", p.loop_start,p.loop_total,p.material_index))
    return h.hexdigest(), {"vertices":len(m.vertices),"loops":len(m.loops),
        "polygons":len(m.polygons),"uv_min":[min(x[i] for x in coords) for i in range(2)],
        "uv_max":[max(x[i] for x in coords) for i in range(2)],
        "uv_layer_index":list(m.uv_layers).index(layer),"active_render_uv":bool(layer.active_render)}, coords


def source_uv_snapshot(obj):
    m=obj.data
    h=hashlib.sha256(struct.pack(">I",len(m.vertices)))
    for v in m.vertices:
        h.update(struct.pack(">fff",*v.co))
    result={"neutral_geometry_sha256":h.hexdigest(),"layers":[],"has_uv":bool(m.uv_layers)}
    for layer in m.uv_layers:
        try:
            digest,stats,coords=canonical_uv(obj,layer)
            result["layers"].append({"uv_layer":layer.name,"uv_topology_sha256":digest,
                                     "uv_stats":stats,"coords":coords})
        except ValueError:
            # Non-pigment-ready UVs still permit a geometry-only bridge.
            continue
    return result


def baked_triangles(obj, source):
    m=obj.data
    m.calc_loop_triangles()
    for record in source["layers"]:
        current,_,_=canonical_uv(obj,m.uv_layers[record["uv_layer"]])
        expect(current==record["uv_topology_sha256"],"Bind changed source UV topology")
    return {"positions":[tuple(v.co) for v in m.vertices],
            "loops":[l.vertex_index for l in m.loops],
            "triangles":[tuple(t.loops) for t in m.loop_triangles]}


def f32(x):
    return struct.unpack(">f",struct.pack(">f",x))[0]


def xyz_uv(position,uv):
    # Blender glTF default Y-up conversion, source bottom-left UV origin
    # -> glTF top-left. Use exact float32, including canonical +/-0.
    x,y,z=position
    u,v=uv
    return tuple(0. if q==0. else f32(q) for q in (x,z,-y,u,1.-v))


def cyclic_key(corners):
    rots=[tuple(corners[i:]+corners[:i]) for i in range(3)]
    return min(rots)


def runtime_stream(asset, export_node, canonical_material):
    d=asset.doc
    nodes=[(i,n) for i,n in enumerate(d["nodes"]) if n.get("name")==export_node]
    expect(len(nodes)==1,"Unique bound export node required")
    ni,node=nodes[0]
    expect(not any(k in node for k in ("matrix","translation","rotation","scale")),
           "UV0 proof requires identity export mesh-node transform")
    mi=node["mesh"]
    mesh=array_item(d["meshes"],mi,"mesh")
    expect(len(mesh["primitives"])==1,"One canonical material primitive required")
    p=mesh["primitives"][0]
    expect(p.get("mode",4)==4,"Expected indexed triangles")
    matidx=p["material"]
    mat=array_item(d["materials"],matidx,"material")
    expect(mat.get("name")==canonical_material,"Canonical GLB material role mismatch")
    a=p["attributes"]
    if "TEXCOORD_0" not in a:
        return None
    n,_,pos=asset.accessor(a["POSITION"],"VEC3",[5126])
    nu,_,uv=asset.accessor(a["TEXCOORD_0"],"VEC2",[5126])
    expect(n==nu,"UV0 vertex count mismatch")
    corners=[tuple(p)+tuple(t) for p,t in zip(pos,uv)]
    expect(all(all(map(math.isfinite,r)) for r in corners),"Nonfinite exported UV/position")
    count,_,rows=asset.accessor(p["indices"],"SCALAR",[5121,5123,5125])
    inds=[i[0] for i in rows]
    expect(count%3==0 and all(i<n for i in inds) and len(set(inds))==n,
           "UV0 index coverage mismatch")
    h=hashlib.sha256(struct.pack(">II",n,count))
    for row in corners:h.update(struct.pack(">5f",*row))
    for i in inds:h.update(struct.pack(">I",i))
    return {"glb_node_index":ni,"glb_mesh_index":mi,"glb_primitive_index":0,
        "glb_material_index":matidx,"export_vertex_count":n,"export_triangle_count":count//3,
        "export_stream_sha256":h.hexdigest()},corners,[tuple(inds[i:i+3]) for i in range(0,count,3)]


def match_layer(layer, baked, stream):
    info,runtime_corners,runtime_tris=stream
    src={}
    for loops in baked["triangles"]:
        corners=[xyz_uv(baked["positions"][baked["loops"][l]],layer["coords"][l]) for l in loops]
        key=cyclic_key(corners)
        expect(len(set(corners))==3 and key not in src,"Ambiguous or overlapping identical source triangle")
        src[key]=(loops,corners)
    seen=set()
    pairs=[]
    vertex_splits=defaultdict(set)
    for tri in runtime_tris:
        corners=[runtime_corners[i] for i in tri]
        key=cyclic_key(corners)
        expect(key in src and key not in seen,"GLB triangle/corner UV0 differs from source")
        seen.add(key)
        loops,expected=src[key]
        matched=tuple(tri[corners.index(c)] for c in expected)
        for l,i in zip(loops,matched):
            vertex_splits[baked["loops"][l]].add(i)
        pairs.append((tuple(loops),matched))
    expect(len(seen)==len(src),"Export omitted source triangle")
    h=hashlib.sha256(struct.pack(">I",len(pairs)))
    for loops,indices in sorted(pairs):
        h.update(struct.pack(">6I",*loops,*indices))
    return {**info,**{k:v for k,v in layer.items() if k!="coords"},
        "source_triangle_count":len(src),"source_corner_count":3*len(src),
        "split_source_vertex_count":sum(len(v)>1 for v in vertex_splits.values()),
        "triangle_correspondence_sha256":h.hexdigest()}


def prove(raw, mesh_records, snapshots):
    asset=GLB(raw)
    result={"version":1,"glb_sha256":hashlib.sha256(raw).hexdigest(),"meshes":[]}
    for record,(source,baked) in zip(mesh_records,snapshots,strict=True):
        row={k:record[k] for k in ("source_object","export_node","material_role","canonical_material")}
        row["neutral_geometry_sha256"]=source["neutral_geometry_sha256"]
        # A wrong role or node assignment is a hard intake failure, not an
        # unverified pigment status; other unsupported UV encodings remain
        # eligible only for the historical geometry-only path.
        if source["has_uv"]:
            try:
                stream=runtime_stream(asset,row["export_node"],row["canonical_material"])
            except ValueError as e:
                if "Canonical GLB material role mismatch" in str(e) or "Unique bound export node" in str(e):
                    raise
                stream=None
            matches=[]
            if stream:
                for layer in source["layers"]:
                    try:matches.append(match_layer(layer,baked,stream))
                    except ValueError:continue
            if len(matches)==1:
                row.update(matches[0]);row["status"]="verified"
            else:
                row["status"]="unverified"
                row["reason"]="No unique exact source UV layer matches exported oriented GLB triangles"
        else:
            row["status"]="no-source-uv"
        result["meshes"].append(row)
    return result
