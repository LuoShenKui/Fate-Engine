"""DCC-side measurement helper on already independently pinned local source.
No object edits, selection inference, save, exporter, or source opening.
Caller must verify authorized source/material provenance and restore L2
temporary evaluation state before any actual publication.
"""
import hashlib,json
from static_inspection_export import need,sha,ROLES,SCHEMA
def measure_surface(obj,depsgraph,role,material,png_bytes,indices=None):
    need(role in ROLES and obj.type=="MESH","Explicit actual source surface role")
    if role=="Skin":
        need(len(obj.modifiers)==1 and obj.modifiers[0].type=="MULTIRES" and obj.modifiers[0].levels==2,"Exact source L2 evaluation")
    else:need(not obj.modifiers,"Exact original independent eye globe")
    e=obj.evaluated_get(depsgraph);m=e.to_mesh(preserve_all_data_layers=True,depsgraph=depsgraph)
    try:
        m.calc_loop_triangles();need(len(m.uv_layers)==1 and m.uv_layers[0].active_render,"Actual rendered UV0")
        uv=m.uv_layers[0];world=e.matrix_world;linear=world.to_3x3();det=linear.determinant()
        need(abs(det)>1e-12,"Nondegenerate source transform");normal_matrix=linear.inverted().transposed()
        count=len(m.loop_triangles);need(0<count<=500000,"Actual evaluated triangles bound")
        # Full actual target-source evaluated inventory hash, including
        # all loop normals/UV, before choosing any explicit subset.
        h=hashlib.sha256()
        for t in m.loop_triangles:
            row=[]
            for l in t.loops:
                v=m.loops[l].vertex_index
                n=(normal_matrix@m.corner_normals[l].vector).normalized()
                row.append({"vertex":v,"position":list(world@m.vertices[v].co),"normal":list(n),"uv":list(uv.data[l].uv)})
            h.update(json.dumps(row,sort_keys=True,separators=(",",":"),allow_nan=False).encode()+b"\n")
        measured=h.hexdigest()
        selected=list(range(count)) if role!="Skin" else indices
        need(type(selected)is list and selected and selected==sorted(set(selected)) and all(type(i)is int and 0<=i<count for i in selected),"Explicit actual L2 source-triangle mask; complete eyes")
        result=[]
        for i in selected:
            corners=[]
            for l in m.loop_triangles[i].loops:
                v=m.loops[l].vertex_index;n=(normal_matrix@m.corner_normals[l].vector).normalized()
                corners.append({"vertex":v,"position":list(world@m.vertices[v].co),"normal":list(n),"uv":list(uv.data[l].uv)})
            result.append({"triangle":i,"corners":corners})
        return measured,{"role":role,"node":obj.name,"material":material,"image_sha256":sha(png_bytes),"mirrored":det<0,"source_triangle_count":count,"triangles":result}
    finally:e.to_mesh_clear()
