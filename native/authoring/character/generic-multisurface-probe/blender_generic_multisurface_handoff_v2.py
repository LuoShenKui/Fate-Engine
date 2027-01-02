"""Artist-selected v2 neutral multisurface rig review, actual stock export.
No generator, rig transfer, material dropping, promotion, signing or Play.
"""
import bpy,sys,math,stat,struct
from pathlib import Path
from mathutils import Matrix
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generic_multisurface_handoff_v2 import (
    SCHEMA,MiB,canonical,pin,fresh,write,read,read_plan,semantic_tree,private_dir,
)
from verify_generic_multisurface_glb import (
    SCHEMA as WITNESS_SCHEMA,MAX_VERTICES,MAX_INDICES,MAX_WITNESS,
    need,sha,strict,source,verify,stable_weights,rigid,
)
from generic_multisurface_export_map import export_map
from blender_generic_multisurface_probe import (
    actual_open,no_content_except,empty_images,own_props,rows,xyz,f32,same,C,I,MESH_ATTRS,
)

def local(x):return x.library is None and x.override_library is None and not getattr(x,"animation_data",None)
def startup(expected_script=__file__):
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and sys.argv.count("--")==1,"fresh noautoexec background")
    f=sys.argv[1:sys.argv.index("--")]
    need(f[:-1]==["--factory-startup","-b","--disable-autoexec","-t","1","--python-exit-code","2","--python"] and Path(f[-1]).resolve(strict=True)==Path(expected_script).resolve(strict=True),"exact isolated command")

def capture(plan,source_sha,*,_texture_capture=None):
    scene=bpy.context.scene;rig=scene.objects.get(plan["rig"]["object"])
    wanted={plan["rig"]["object"],*(s["object"] for s in plan["surfaces"])}
    # Initial explicit neutral stage: no controls, extra geometry, hidden
    # render material dependencies, alternative scenes or script payloads.
    need(bpy.context.mode=="OBJECT" and len(bpy.data.scenes)==1 and set(bpy.data.objects)==set(scene.objects) and {o.name for o in scene.objects}==wanted
         and local(scene) and scene.world is None and scene.camera is None and not bpy.data.use_autopack,"exact local neutral source object inventory, no other control or scene")
    own_props(scene);own_props(scene.collection)
    no_content_except({"scenes","objects","meshes","armatures","materials","images","collections"})
    if _texture_capture is None:empty_images()
    for c in bpy.data.collections:
        need(local(c),"no linked or animated collection");own_props(c)
    need(rig and rig.type=="ARMATURE" and rig.mode=="OBJECT" and local(rig) and local(rig.data) and rig.data.users==1 and set(bpy.data.armatures)=={rig.data}
         and not rig.parent and not rig.constraints and not rig.modifiers and rig.data.pose_position=="POSE" and same(rig.matrix_world,I),"one actual neutral identity deform rig")
    own_props(rig);own_props(rig.data)
    by_name={b["bone"]:b["id"] for b in plan["bones"]}
    need(set(by_name)=={b.name for b in rig.data.bones} and set(rig.pose.bones.keys())==set(by_name),"exact actual declared bone inventory")
    rid=plan["rig"]["id"];nodes=[{"id":rid,"node":rig.name,"kind":"structural","parent":None,"world":rows(rig.matrix_world)}]
    parents={};palette=sorted(by_name.values())
    for b in rig.data.bones:
        q=rig.pose.bones[b.name];own_props(b);own_props(q)
        need(b.use_deform and b.bbone_segments==1 and b.inherit_scale=="FULL" and b.use_inherit_rotation and b.use_local_location and not b.use_relative_parent
             and not q.constraints and same(q.matrix_basis,I) and (b.tail_local-b.head_local).length>1e-6,"ordinary neutral actual deform bone; no hidden structural/control promotion")
        k=by_name[b.name];parent=by_name[b.parent.name] if b.parent else None;parents[k]=parent
        world=rows(C@rig.matrix_world@b.matrix_local);rigid(world)
        nodes.append({"id":k,"node":b.name,"kind":"deform","parent":parent if parent else rid,"world":world})
    semantic_tree(plan,parents)
    surfaces=[];source_ids=[];meshes=set();materials=set();total_v=total_i=0
    for s in plan["surfaces"]:
        o=scene.objects[s["object"]];m=o.data
        need(o.type=="MESH" and m.users==1 and local(o) and local(m) and o.mode=="OBJECT" and not o.parent and same(o.matrix_world,I)
             and not o.constraints and not m.shape_keys and len(o.modifiers)==1,"independent identity source mesh, no hidden morph or transform")
        own_props(o);own_props(m)
        mod=o.modifiers[0]
        try:own_props(mod)
        except TypeError:pass
        need(mod.type=="ARMATURE" and mod.object==rig and mod.use_vertex_groups and not mod.use_bone_envelopes and not mod.use_deform_preserve_volume and not mod.use_multi_modifier
             and not mod.vertex_group and not mod.invert_vertex_group and mod.show_viewport and mod.show_render,"one actual ordinary unmasked LBS modifier")
        need(3<=len(m.vertices)<=MAX_VERTICES and 0<len(m.polygons)<=MAX_INDICES//3 and len(m.materials)==len(o.material_slots)==1 and m.materials[0] and o.material_slots[0].material==m.materials[0]
             and len(m.uv_layers)==1 and m.uv_layers[0].active_render and not m.color_attributes and all(p.material_index==0 for p in m.polygons),"one explicit neutral indexed material and UV0 per owner")
        uv=m.uv_layers[0];need(set(a.name for a in m.attributes)<=MESH_ATTRS|{uv.name},"unsupported mesh attribute would be dropped")
        mat=m.materials[0];own_props(mat)
        if _texture_capture is None:
            need(mat.name==s["material"] and local(mat) and not mat.use_nodes and mat.node_tree is None and tuple(mat.diffuse_color)[3]==1 and all(math.isfinite(v) and 0<=v<=1 for v in mat.diffuse_color)
                 and mat.metallic==0 and mat.roughness==.5,"exact explicit opaque neutral material; no texture/graph dropped")
        else:_texture_capture.material(s,mat)
        need(m not in meshes and mat not in materials,"distinct actual mesh/material owners");meshes.add(m);materials.add(mat)
        allowed=set(s["allowed_bones"]);exclusive=s["exclusive_bone"]
        need(all(g.name in by_name for g in o.vertex_groups) and {by_name[g.name] for g in o.vertex_groups}==allowed and len(o.vertex_groups)==len(allowed),"actual named group inventory differs from explicit owner domain")
        weights=[];positive=set()
        for v in m.vertices:
            named={}
            for g in v.groups:
                need(0<=g.group<len(o.vertex_groups) and math.isfinite(g.weight) and 0<=g.weight<=1,"invalid actual group slot")
                if g.weight>0:
                    k=by_name[o.vertex_groups[g.group].name];need(k not in named,"duplicate positive named group");named[k]=float(g.weight)
            stable_weights(named,allowed,exclusive);weights.append(named);positive.update(named)
        need(positive==allowed,"declared owner domain must have actual positive source weights")
        m.calc_loop_triangles();need(0<len(m.loop_triangles)<=MAX_INDICES//3 and total_i+3*len(m.loop_triangles)<=MAX_INDICES,"aggregate actual triangle budget before capture")
        vertices=[];triangles=[];raw_ids=[];lookup={};used=set()
        for t in m.loop_triangles:
            tri=[]
            for l in t.loops:
                v=m.vertices[m.loops[l].vertex_index];used.add(v.index)
                p=xyz(v.co);n=xyz(m.corner_normals[l].vector);q=uv.data[l].uv;u=[f32(q[0]),f32(1-q[1])]
                token=(v.index,*p,*n,*u)
                if token not in lookup:
                    need(total_v+len(vertices)<MAX_VERTICES,"aggregate actual seam vertex budget")
                    lookup[token]=len(vertices);raw_ids.append(v.index)
                    vertices.append({"position":p,"normal":n,"uv":u,"weights":weights[v.index]})
                tri.append(lookup[token])
            triangles.append(tri)
        need(used==set(range(len(m.vertices))),"loose source cage vertex")
        total_v+=len(vertices);total_i+=3*len(triangles)
        nodes.append({"id":s["node_id"],"node":o.name,"kind":"surface","parent":None,"world":rows(o.matrix_world)})
        surfaces.append({"id":s["id"],"node":s["node_id"],"palette":palette,"allowed":sorted(allowed),"exclusive":exclusive,
                         "material":{"name":mat.name,"base_color":list(mat.diffuse_color)},"vertices":vertices,"triangles":triangles})
        source_ids.append({"id":s["id"],"role":s["role"],"raw_vertex_count":len(m.vertices),"seam_vertex_source_ids":raw_ids})
    need(set(bpy.data.meshes)==meshes and set(bpy.data.materials)==materials,"no hidden source mesh or material")
    if _texture_capture is not None:_texture_capture.finish()
    w={"schema":WITNESS_SCHEMA,"source_kind":"externally-measured","source_sha256":source_sha,"nodes":nodes,"surfaces":surfaces}
    source(w)
    mapping={"schema":"fate.artist.generic-multisurface-source-map.v2","source_sha256":source_sha,"surfaces":source_ids,"semantic_groups":plan["semantic_groups"]}
    return w,mapping

def open_capture(blend,bs,plan_path,ps):
    raw=pin(blend,bs,256*MiB);plan=read_plan(plan_path,ps)
    actual_open(blend);w,m=capture(plan,bs)
    wr=canonical(w);mr=canonical(m);need(len(wr)<=MAX_WITNESS and len(mr)<=8*MiB,"actual source witness/map budget")
    return raw,plan,w,m,wr,mr

def stock_verify(gb,wr):
    proof=verify(gb,wr,sha(gb),sha(wr))
    n=struct.unpack_from("<I",gb,12)[0];doc=strict(gb[20:20+n],64*MiB)
    for m in doc["materials"]:
        p=m.get("pbrMetallicRoughness",{})
        need(abs(p.get("metallicFactor",1)-0)<=2e-6 and abs(p.get("roughnessFactor",1)-.5)<=2e-6,
             "actual neutral material metallic/roughness differs; no silent factor change")
    return proof

def receipt(bs,ps,wr,mr,er,proof):
    return {"schema":SCHEMA,"source_blend_sha256":bs,"plan_sha256":ps,"source_map_sha256":sha(mr),"actual_export_map_sha256":sha(er),"source_witness_sha256":sha(wr),"source_unchanged":True,
            "strict_stock_raw_pass":True,"proof":proof,"native_verified":False,"stageable":False,"signed":False,"art_accepted":False}

def stage(blend,bs,plan_path,ps,out):
    raw,plan,w,m,wr,mr=open_capture(blend,bs,plan_path,ps)
    out=fresh(out,blend,plan_path);write(out/"source-witness.json",wr);write(out/"source-map.json",mr)
    rig=bpy.context.scene.objects[plan["rig"]["object"]]
    bpy.ops.object.select_all(action="DESELECT");rig.select_set(True)
    for s in plan["surfaces"]:bpy.context.scene.objects[s["object"]].select_set(True)
    bpy.context.view_layer.objects.active=rig
    p=out/"character.glb"
    result=bpy.ops.export_scene.gltf(filepath=str(p),export_format="GLB",use_selection=True,
        export_yup=True,export_apply=False,export_animations=False,export_def_bones=True,export_leaf_bone=False,
        export_armature_object_remove=False,export_rest_position_armature=True,export_skins=True,
        export_all_influences=False,export_influence_nb=4,export_morph=False,export_extras=False,
        export_cameras=False,export_lights=False)
    need(result=={"FINISHED"},"actual standard GLB export failed; no normalization")
    need(capture(plan,bs)==(w,m) and pin(blend,bs,256*MiB)==raw and read_plan(plan_path,ps)==plan,"actual source unchanged during stock export")
    gb=read(p,64*MiB)
    try:
        proof=stock_verify(gb,wr)
        er=canonical(export_map(gb,wr,mr))
        need(len(er)<=8*MiB,"actual exported index map budget")
    except Exception:
        write(out/"failed-stock-review.json",canonical({"source_blend_sha256":bs,"plan_sha256":ps,"glb_sha256":sha(gb),"source_witness_sha256":sha(wr),"strict_stock_raw_pass":False,"native_verified":False,"stageable":False,"signed":False,"art_accepted":False}))
        raise
    write(out/"actual-export-map.json",er)
    need(read(out/"actual-export-map.json",8*MiB)==er and read(p,64*MiB)==gb and read(out/"source-witness.json",MAX_WITNESS)==wr and read(out/"source-map.json",8*MiB)==mr,"exact actual emitted stock closure")
    need(pin(blend,bs,256*MiB)==raw and read_plan(plan_path,ps)==plan,"exact final source/plan")
    r=receipt(bs,ps,wr,mr,er,proof);write(out/"stage-receipt.json",canonical(r))
    print("ACTUAL LOCAL MULTISURFACE V2 STOCK REVIEW",sha(gb),sha(wr),flush=True)

def cold(blend,bs,plan_path,ps,folder,rs,out):
    private_dir(folder);need(set(q.name for q in folder.iterdir())=={"source-witness.json","source-map.json","actual-export-map.json","character.glb","stage-receipt.json"},"exact successful private stage inventory")
    rb=pin(folder/"stage-receipt.json",rs,MiB);r=strict(rb,MiB);need(canonical(r)==rb,"exact canonical stage receipt")
    raw,plan,w,m,wr,mr=open_capture(blend,bs,plan_path,ps)
    need(pin(folder/"source-witness.json",r["source_witness_sha256"],MAX_WITNESS)==wr and pin(folder/"source-map.json",r["source_map_sha256"],8*MiB)==mr,"independently cold exact measured witness and seam-source map")
    gb=pin(folder/"character.glb",r["proof"]["glb_sha256"],64*MiB);proof=stock_verify(gb,wr)
    er=canonical(export_map(gb,wr,mr));need(pin(folder/"actual-export-map.json",r["actual_export_map_sha256"],8*MiB)==er,"independent actual exported index to raw source map")
    need(r==receipt(bs,ps,wr,mr,er,proof),"exact independent cold raw receipt")
    need(pin(blend,bs,256*MiB)==raw and read_plan(plan_path,ps)==plan and pin(folder/"stage-receipt.json",rs,MiB)==rb and read(folder/"character.glb",64*MiB)==gb and read(folder/"source-witness.json",MAX_WITNESS)==wr and read(folder/"source-map.json",8*MiB)==mr and read(folder/"actual-export-map.json",8*MiB)==er,"actual final immutable source/stage closure")
    out=fresh(out,blend,plan_path,folder/"stage-receipt.json")
    write(out/"cold-receipt.json",canonical({"schema":SCHEMA,"stage_receipt_sha256":rs,"source_blend_sha256":bs,"plan_sha256":ps,"source_witness_sha256":sha(wr),"source_map_sha256":sha(mr),"actual_export_map_sha256":sha(er),"proof":proof,"exact_cold_review":True,"native_verified":False,"stageable":False,"signed":False,"art_accepted":False}))
    print("ACTUAL LOCAL MULTISURFACE V2 INDEPENDENT COLD REVIEW",sha(gb),flush=True)

def main():
    startup();a=sys.argv[sys.argv.index("--")+1:]
    need(a and (a[0],len(a)) in (("stage",6),("cold",8)),"stage BLEND SHA PLAN SHA OUT | cold BLEND SHA PLAN SHA STAGE RECEIPT_SHA OUT")
    if a[0]=="stage":stage(Path(a[1]),a[2],Path(a[3]),a[4],Path(a[5]))
    else:cold(Path(a[1]),a[2],Path(a[3]),a[4],Path(a[5]),a[6],Path(a[7]))
if __name__=="__main__":main()
