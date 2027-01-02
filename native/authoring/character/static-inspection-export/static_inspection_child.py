"""Cold, disposable Blender helper. No automatic source save/import/rig/sign."""
import bpy,sys,hashlib,json,collections
from pathlib import Path
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from static_inspection_request import ROLES,SCHEMA as REQUEST_SCHEMA,canonical,sha,need,read_request,verify_live_cold,reserve_output,exclusive,validate,validate_static_dependencies,validate_texture_sampling
from static_inspection_export import export,SCHEMA,png
from capture_static_inspection_rows import measure_surface
from static_inspection_raw_check import raw_check

def actual_material(obj,material,*,_validated_shape_keys=None):
    need(obj.type=="MESH" and obj.library is None and obj.data.library is None and len(obj.material_slots)==1 and len(obj.data.materials)==1 and not obj.vertex_groups and obj.data.shape_keys==_validated_shape_keys,"static local mesh only")
    need(not obj.animation_data and not obj.data.animation_data and not obj.constraints and all(p.material_index==0 for p in obj.data.polygons),"unanimated one material surface")
    m=obj.material_slots[0].material
    need(m and m.name==material and m.library is None and m.use_nodes and not m.animation_data,"actual local material")
    nodes=m.node_tree.nodes;links=m.node_tree.links
    need(sorted(n.type for n in nodes)==["BSDF_PRINCIPLED","OUTPUT_MATERIAL","TEX_IMAGE"] and len(links)==2 and not m.node_tree.animation_data,"exact simple opaque source graph")
    t=next(n for n in nodes if n.type=="TEX_IMAGE");b=next(n for n in nodes if n.type=="BSDF_PRINCIPLED");o=next(n for n in nodes if n.type=="OUTPUT_MATERIAL")
    need(any(l.from_node==t and l.from_socket.name=="Color" and l.to_node==b and l.to_socket.name=="Base Color" for l in links) and any(l.from_node==b and l.to_node==o and l.to_socket.name=="Surface" for l in links) and not t.inputs["Vector"].is_linked and b.inputs["Alpha"].default_value==1,"actual opaque base color texture and UV")
    validate_texture_sampling(t.projection,t.extension,t.interpolation)
    im=t.image;need(im and im.library is None and im.source=="FILE" and im.colorspace_settings.name=="sRGB" and len(im.packed_files)==1,"actual distinct original packed sRGB image")
    raw=bytes(im.packed_files[0].packed_file.data);png(raw)
    return raw,im.name

def raw_signature(o,material,image):
    m=o.data;need(len(m.uv_layers)==1 and m.uv_layers[0].active_render and 0<len(m.polygons)<=500000 and 0<len(m.vertices)<=500000,"raw mesh and UV bound")
    return sha(canonical({"vertices":[list(v.co) for v in m.vertices],"faces":[list(p.vertices) for p in m.polygons],"smooth":[p.use_smooth for p in m.polygons],"uv":[list(v.uv) for v in m.uv_layers[0].data],"normal":[list(n.vector) for n in m.corner_normals],"world":[list(r) for r in o.matrix_world],"material":material,"png":sha(image),"modifiers":[[p.name,p.type,p.levels,p.render_levels,p.total_levels,p.show_viewport] for p in o.modifiers]}))

def snapshot(obj,attr=None,*,triangle_limit=500000):
    dg=bpy.context.evaluated_depsgraph_get();o=obj.evaluated_get(dg);mm=o.to_mesh(preserve_all_data_layers=True,depsgraph=dg)
    try:
        mm.calc_loop_triangles();need(len(mm.uv_layers)==1 and mm.uv_layers[0].active_render and 0<len(mm.loop_triangles)<=triangle_limit,"actual evaluated mesh/UV bound")
        vs=np.empty(len(mm.vertices)*3,np.float32);mm.vertices.foreach_get("co",vs)
        fv=np.empty(len(mm.loops),np.int32);mm.loops.foreach_get("vertex_index",fv)
        uv=np.empty(len(mm.loops)*2,np.float32);mm.uv_layers[0].data.foreach_get("uv",uv)
        norm=np.empty(len(mm.corner_normals)*3,np.float32);mm.corner_normals.foreach_get("vector",norm)
        tt=np.asarray([tuple(t.vertices)for t in mm.loop_triangles],np.int32)
        tl=np.asarray([tuple(t.loops)for t in mm.loop_triangles],np.int32)
        tp=np.asarray([t.polygon_index for t in mm.loop_triangles],np.int32)
        n=np.empty(len(mm.polygons),np.int32);mm.polygons.foreach_get("loop_total",n)
        ids=None
        if attr:
            a=mm.attributes.get(attr);need(a and a.domain=="FACE" and a.data_type=="INT","actual propagated FACE parent")
            ids=np.empty(len(mm.polygons),np.int32);a.data.foreach_get("value",ids);ids-=1
        return (vs,fv,uv,norm,tt,tl,tp,n),o.matrix_world.copy(),ids
    finally:o.to_mesh_clear()

def parent_mask(skin,selected):
    # Disposable cold copy only. Exact sampled untagged/tagged geometry/UV/normals.
    m=skin.data;raw_edges=collections.defaultdict(list)
    for p in m.polygons:
        f=list(p.vertices)
        for a,b in zip(f,f[1:]+f[:1]):raw_edges[tuple(sorted((a,b)))].append(p.index)
    need(all(len(q)==2 for q in raw_edges.values()),"closed manifold raw cage subset")
    a,W,_=snapshot(skin);name="FATE_StaticInspection_TransientParent";need(name not in m.attributes,"fresh temporary FACE tag")
    at=m.attributes.new(name,"INT","FACE")
    try:
        at.data.foreach_set("value",np.arange(1,len(m.polygons)+1,dtype=np.int32));bpy.context.view_layer.update()
        z,Z,ids=snapshot(skin,name);need(W==Z and all(np.array_equal(x,y) for x,y in zip(a,z)),"actual evaluated geometry/triangle/loop/UV/normal exact under tag")
        need(ids is not None and len(ids)==len(z[7]) and ids.min()==0 and ids.max()==len(m.polygons)-1 and np.array_equal(np.bincount(ids,minlength=len(m.polygons)),np.array([len(p.vertices)*4 for p in m.polygons])),"exact L2 raw parent child counts")
        need(np.all(z[7]==4),"exact L2 quad child topology")
        ff=z[1].reshape(-1,4);ee=np.stack([ff,np.roll(ff,-1,axis=1)],axis=-1).reshape(-1,2);ee.sort(axis=1)
        owners=np.repeat(ids,4);order=np.lexsort((ee[:,1],ee[:,0]));ee=ee[order];owners=owners[order]
        need(len(ee)%2==0 and np.array_equal(ee[::2],ee[1::2]),"actual full L2 closed edge incidence")
        actual=collections.Counter(tuple(sorted((int(i),int(j)))) for i,j in zip(owners[::2],owners[1::2]) if i!=j)
        expected=collections.Counter(tuple(sorted(x)) for x in raw_edges.values())
        need(actual==collections.Counter({k:v*4 for k,v in expected.items()}),"exact raw parent cross-edge correspondence")
        own=ids[z[6]];mask=np.flatnonzero(np.isin(own,selected)).tolist()
        need(len(mask)==sum(len(m.polygons[i].vertices)*8 for i in selected) and set(own[mask])==set(selected),"exact selected parent footprint")
    finally:
        m.attributes.remove(at);bpy.context.view_layer.update()
    q,Q,_=snapshot(skin);need(W==Q and all(np.array_equal(x,y) for x,y in zip(a,q)),"actual restored untagged evaluated geometry exact")
    return mask

def static_inventory(source_rows):
    need(bpy.context.mode=="OBJECT","measurement requires actual Object Mode")
    need(len(bpy.data.scenes)==1 and not bpy.data.libraries and not bpy.data.armatures and not bpy.data.actions,"no linked scene, rig or animation data")
    scene=bpy.context.scene
    need(scene.library is None and not scene.animation_data and (scene.world is None or (scene.world.library is None and not scene.world.animation_data and (not scene.world.use_nodes or not scene.world.node_tree.animation_data))),"static local scene/world")
    need(len(scene.objects)==len(bpy.data.objects),"no hidden other scene object dependencies")
    objects={}
    for o in bpy.data.objects:
        data=o.data
        dynamic=bool(o.animation_data or o.constraints or (data is not None and getattr(data,"animation_data",None)) or o.parent_type!="OBJECT" or (o.type=="CAMERA" and o.modifiers))
        linked=bool(o.library is not None or o.override_library is not None or (data is not None and (data.library is not None or data.override_library is not None)))
        objects[o.name]={"type":o.type,"parent":o.parent.name if o.parent else None,"dynamic":dynamic,"linked":linked}
    validate_static_dependencies(source_rows,objects)
    # No linked collection/instance or untracked object dependencies.
    need(all(c.library is None and c.override_library is None for c in bpy.data.collections) and all(o.instance_type=="NONE" for o in bpy.data.objects),"static local non-instanced source")
    return scene

def measure_request(source_rows,selection,child=False,*,_validated_shape_keys=None):
    """Shared actual measurement API; foreground later may use child=False.
    Never FACE-tag live source. For live full digest use a single selected
    corner row (skin) while still hashing every evaluated triangle."""
    scene=static_inventory(source_rows);need(not bpy.data.use_autopack,"no automatic packing");actual=[];surfaces=[];images={};objects={};used_images=set()
    need(set(o.name for o in bpy.data.objects if o.type=="MESH")=={s["object"] for s in source_rows},"exact three mesh source inventory")
    for s in source_rows:
        o=scene.objects[s["object"]];role=s["role"];objects[role]=o
        im,name=actual_material(o,s["material"],_validated_shape_keys=_validated_shape_keys if role=="Skin" else None);images[role]=im;used_images.add(name)
        if role=="Skin":need(len(o.modifiers)==1 and o.modifiers[0].type=="MULTIRES" and o.modifiers[0].show_viewport and o.modifiers[0].total_levels>=2,"exact supported skin multires")
        else:need(not o.modifiers,"complete unmodified eyes")
        actual.append({"role":role,"object":o.name,"material":s["material"],"raw_sha256":raw_signature(o,s["material"],im),"png_sha256":sha(im),"raw_face_count":len(o.data.polygons)})
    need(len(used_images)==3 and len(set(sha(v) for v in images.values()))==3,"distinct role pigment bytes")
    for im in bpy.data.images:
        if im.name not in used_images:
            need(im.name=="Render Result" and im.library is None and im.type=="RENDER_RESULT" and not im.filepath and not im.packed_files and not im.has_data,"no unsupported dormant/external image dependencies")
    skin=objects["Skin"];mod=skin.modifiers[0];old=mod.levels
    need(child or old==2,"live measurement requires artist already at L2; no live modifier edit")
    try:
        if child:mod.levels=2;bpy.context.view_layer.update()
        indices=parent_mask(skin,selection) if child else [0]
        dg=bpy.context.evaluated_depsgraph_get()
        for row in actual:
            role=row["role"];dig,s=measure_surface(objects[role],dg,role,row["material"],images[role],indices if role=="Skin" else None)
            row["evaluated_sha256"]=dig
            if child:surfaces.append(s)
    finally:
        if child:mod.levels=old;bpy.context.view_layer.update()
    for row in actual:
        o=objects[row["role"]];need(raw_signature(o,row["material"],images[row["role"]])==row["raw_sha256"],"source raw state restored")
    return actual,surfaces,images,indices

def main():
    source,request,out=map(Path,sys.argv[sys.argv.index("--")+1:][:3]);request_sha=sys.argv[sys.argv.index("--")+4]
    need(len(sys.argv[sys.argv.index("--")+1:])==4,"explicit child arguments")
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and "--factory-startup" in sys.argv and "--disable-autoexec" in sys.argv,"fresh factory noautoexec")
    r=read_request(source,request,request_sha);reserve_output(source,request,out)
    need(bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False)=={"FINISHED"} and not bpy.data.use_autopack and not bpy.context.preferences.filepaths.use_scripts_auto_execute,"actual pinned cold open")
    rows,surfaces,images,ids=measure_request(r["roles"],r["skin_raw_faces"],True);verify_live_cold(r,rows)
    mask={"schema":"fate.static-inspection.explicit-l2-mask.v1","source_sha256":r["source_sha256"],"evaluated_l2_sha256":rows[0]["evaluated_sha256"],"skin_triangles":ids}
    w={"schema":SCHEMA,"source_sha256":r["source_sha256"],"mask_sha256":sha(canonical(mask)),"evaluated_l2_sha256":rows[0]["evaluated_sha256"],"surfaces":surfaces}
    exclusive(out/"selection.json",canonical(mask));exclusive(out/"measured.json",canonical(w))
    raw,receipt=export(w,mask,images);exclusive(out/"inspection.glb",raw)
    actual=(out/"inspection.glb").read_bytes();wbytes=(out/"measured.json").read_bytes();need(actual==raw and sha(actual)==receipt["glb_sha256"] and wbytes==canonical(w),"actual emitted bytes")
    proof=raw_check(actual,json.loads(wbytes),images)
    need(read_request(source,request,request_sha)==r,"source and request unchanged")
    exclusive(out/"receipt.json",canonical({"kind":"local unsigned static inspection","source_sha256":r["source_sha256"],"request_sha256":request_sha,"mask_sha256":sha(canonical(mask)),"witness_sha256":sha(wbytes),"serializer":receipt,"actual_raw_proof":proof,"native_verified":False,"stageable":False,"art_accepted":False}))
if __name__=="__main__":main()
