"""Measure selected source POINT scalar on an independently pinned actual L2.
No source-file open/save, no attribute creation, no inference; caller owns provenance.
"""
import hashlib,json
from static_inspection_request import canonical,need,pin,sha
from static_inspection_face_ownership import SCHEMA,ATTRIBUTE,validate_table

def measure_ownership(obj,depsgraph,attribute_name,authored_source_sha,w,mask):
    need(pin(authored_source_sha) and type(attribute_name)is str and 0<len(attribute_name)<=128 and obj.type=="MESH" and len(obj.modifiers)==1 and obj.modifiers[0].type=="MULTIRES" and obj.modifiers[0].levels==2,"explicit already evaluated L2 artist source")
    need(obj.name==w["surfaces"][0]["node"],"exact measured Skin object identity")
    e=obj.evaluated_get(depsgraph);m=e.to_mesh(preserve_all_data_layers=True,depsgraph=depsgraph)
    try:
        a=m.attributes.get(attribute_name);need(a and a.domain=="POINT" and a.data_type=="FLOAT" and len(a.data)==len(m.vertices),"actual authored evaluated FLOAT POINT attribute")
        m.calc_loop_triangles();need(len(m.loop_triangles)==w["surfaces"][0]["source_triangle_count"] and len(m.uv_layers)==1 and m.uv_layers[0].active_render,"exact original evaluated Skin triangle inventory")
        uv=m.uv_layers[0];world=e.matrix_world;linear=world.to_3x3();need(abs(linear.determinant())>1e-12,"nondegenerate actual world transform");normal_matrix=linear.inverted().transposed()
        h=hashlib.sha256()
        for t in m.loop_triangles:
            row=[]
            for l in t.loops:
                v=m.loops[l].vertex_index;n=(normal_matrix@m.corner_normals[l].vector).normalized()
                row.append({"vertex":v,"position":list(world@m.vertices[v].co),"normal":list(n),"uv":list(uv.data[l].uv)})
            h.update(canonical(row)+b"\n")
        need(h.hexdigest()==w["evaluated_l2_sha256"],"actual authored evaluation preserves exact measured L2 geometry/UV/normals")
        selected=sorted({c["vertex"] for t in w["surfaces"][0]["triangles"] for c in t["corners"]})
        table={"schema":SCHEMA,"source_sha256":w["source_sha256"],"authored_source_sha256":authored_source_sha,"evaluated_l2_sha256":h.hexdigest(),"mask_sha256":sha(canonical(mask)),"witness_sha256":sha(canonical(w)),"attribute":ATTRIBUTE,"authored_attribute":attribute_name,"rows":[[i,float(a.data[i].value)] for i in selected]}
        validate_table(table,w,mask,sha(canonical(table)),table["witness_sha256"],table["mask_sha256"])
        return table
    finally:e.to_mesh_clear()
