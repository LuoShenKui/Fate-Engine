"""Independent actual exported index to measured source identity for v2.
Uses exact oriented corner rows only after the existing strict raw proof;
never repairs or renumbers stock exporter output.
"""
from verify_generic_multisurface_glb import (
    need,shape,strict,source,sha,cycle,corner,GLB,MAX_WITNESS,MAX_VERTICES,MAX_INDICES,
)

def match_owner_indices(surface,source_ids,actual_vertices,indices):
    vv=surface["vertices"];tt=surface["triangles"]
    need(len(source_ids)==len(vv) and len(indices)==3*len(tt) and len(actual_vertices)>=3,"actual owner source/index count")
    lookup={cycle(tuple(corner(vv[j]) for j in t)):t for t in tt}
    need(len(lookup)==len(tt),"ambiguous source triangle witness")
    export_witness=[None]*len(actual_vertices);export_raw=[None]*len(actual_vertices);seen=set()
    for k in range(0,len(indices),3):
        ii=indices[k:k+3];need(len(set(ii))==3 and all(type(j)is int and 0<=j<len(actual_vertices) for j in ii),"actual owner triangle index")
        cc=tuple(actual_vertices[j] for j in ii);key=cycle(cc)
        need(key in lookup and key not in seen,"actual oriented source triangle identity");seen.add(key)
        tri=lookup[key];corners=[corner(vv[j]) for j in tri]
        for j,c in zip(ii,cc,strict=True):
            wi=tri[corners.index(c)];ri=source_ids[wi]
            need(export_raw[j] is None or export_raw[j]==ri,"actual exported index ambiguously merged distinct raw source IDs")
            need(export_witness[j] is None or export_witness[j]==wi,"actual exported index ambiguously merged distinct witness seam rows")
            export_raw[j]=ri;export_witness[j]=wi
    need(seen==set(lookup) and None not in export_raw and None not in export_witness and set(export_witness)==set(range(len(vv))),"complete actual exported/witness source identity coverage")
    return export_raw,export_witness

def export_map(gb,wr,mr):
    w=strict(wr,MAX_WITNESS);nodes,surfaces=source(w)
    m=strict(mr,8*1024*1024);shape(m,("schema","source_sha256","surfaces","semantic_groups"))
    need(m["schema"]=="fate.artist.generic-multisurface-source-map.v2" and m["source_sha256"]==w["source_sha256"],"exact measured witness-to-source map identity")
    need(type(m["surfaces"])is list and len(m["surfaces"])==len(surfaces),"exact measured source map owner count")
    maps={}
    for s in m["surfaces"]:
        shape(s,("id","role","raw_vertex_count","seam_vertex_source_ids"))
        sid=s["id"];need(sid in surfaces and sid not in maps,"unique source map owner")
        vv=surfaces[sid]["vertices"];raw=s["seam_vertex_source_ids"];count=s["raw_vertex_count"]
        need(type(count)is int and 3<=count<=MAX_VERTICES and type(raw)is list and len(raw)==len(vv) and all(type(j)is int and 0<=j<count for j in raw) and set(raw)==set(range(count)),"complete measured raw vertex identity")
        stable={}
        for v,j in zip(vv,raw,strict=True):
            k=(tuple(v["position"]),tuple(sorted(v["weights"].items())))
            need(stable.setdefault(j,k)==k,"conflicting measured raw vertex position/weights across seams")
        maps[sid]=raw
    g=GLB(gb);d=g.doc;by_name={n["name"]:n for n in d["nodes"]}
    def values(i,kind,allowed,limit):
        count,_,it=g.accessor(i,kind,allowed)
        need(0<count<=limit,"bounded actual export identity stream")
        a=list(it);need(len(a)==count,"complete actual export identity stream");return a
    out=[]
    for sid,s in surfaces.items():
        owner=by_name[nodes[s["node"]]["node"]];p=d["meshes"][owner["mesh"]]["primitives"][0];a=p["attributes"]
        pos=values(a["POSITION"],"VEC3",[5126],MAX_VERTICES);norm=values(a["NORMAL"],"VEC3",[5126],MAX_VERTICES);uv=values(a["TEXCOORD_0"],"VEC2",[5126],MAX_VERTICES)
        need(len(pos)==len(norm)==len(uv),"actual export corner streams")
        cc=[tuple(x)+tuple(y)+tuple(z) for x,y,z in zip(pos,norm,uv,strict=True)]
        ix=[q[0] for q in values(p["indices"],"SCALAR",[5121,5123,5125],MAX_INDICES)]
        raw,wi=match_owner_indices(s,maps[sid],cc,ix)
        out.append({"id":sid,"node_id":s["node"],"export_vertex_source_ids":raw,"export_vertex_witness_indices":wi})
    return {"schema":"fate.artist.generic-multisurface-export-map.v2","source_sha256":w["source_sha256"],
            "glb_sha256":sha(gb),"witness_sha256":sha(wr),"source_map_sha256":sha(mr),"surfaces":out}
