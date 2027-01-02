"""Explicit packed opaque RGB texture V2 stock/cold source review only."""
import bpy,sys,math
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generic_multisurface_handoff_v2 import canonical,pin,fresh,write,read,private_dir,MiB
from generic_multisurface_textured_v2 import SCHEMA,read_plan,neutral_plan,rgb_png,pigment_witness,verify_textured
from verify_generic_multisurface_glb import need,sha,strict,MAX_WITNESS
from blender_generic_multisurface_handoff_v2 import startup,capture,local
from blender_generic_multisurface_probe import own_props
from generic_multisurface_export_map import export_map

def socket_values(node):
    result={}
    for s in node.inputs:
        if not hasattr(s,"default_value"):continue
        x=s.default_value
        result[s.name]=x if type(x) in (int,float,bool,str) else tuple(x)
    return result

def mapping_state(node):
    """Actual complete implicit TextureMapping/ColorMapping scalar defaults."""
    def scalars(obj,skip=()):
        values={}
        for p in obj.bl_rna.properties:
            k=p.identifier
            if k=="rna_type" or k in skip:continue
            need(p.type in ("BOOLEAN","INT","FLOAT","ENUM","STRING"),"unsupported actual mapping RNA state")
            v=getattr(obj,k);values[k]=tuple(v) if getattr(p,"is_array",False) else tuple(sorted(v)) if isinstance(v,set) else v
        return values
    color=node.color_mapping;ramp=color.color_ramp
    return {"texture_mapping":scalars(node.texture_mapping),"color_mapping":scalars(color,("color_ramp",)),
            "color_ramp":scalars(ramp,("elements",)),
            "color_ramp_elements":[scalars(e) for e in ramp.elements]}

def actual_principled_defaults():
    # Fresh disposable startup, before any artist source is opened. No
    # material is added to, saved into or removed from the artist file.
    need(not bpy.data.filepath,"fresh source-free defaults measurement")
    m=bpy.data.materials.new("FATE_Temporary_Principled_Default_Profile")
    try:
        m.use_nodes=True
        b=next(n for n in m.node_tree.nodes if n.type=="BSDF_PRINCIPLED")
        t=m.node_tree.nodes.new("ShaderNodeTexImage")
        return {"sockets":socket_values(b),"mapping":mapping_state(t)}
    finally:bpy.data.materials.remove(m)

def open_textured(path,plan):
    expected={s["image"] for s in plan["surfaces"]}
    with bpy.data.libraries.load(str(path),link=False) as (src,dst):
        need(expected<=set(src.images)<=expected|{"Render Result"},"exact named source image inventory before open")
    need(bpy.ops.wm.open_mainfile(filepath=str(path),use_scripts=False)=={"FINISHED"} and Path(bpy.data.filepath).resolve()==path and not bpy.data.use_autopack
         and not bpy.context.preferences.filepaths.use_scripts_auto_execute,"actual trusted pinned noautoexec source")
    bpy.context.view_layer.update()

class CaptureTextures:
    def __init__(self,plan,defaults,*,_post_export=False):
        self.plan={s["id"]:s for s in plan["surfaces"]};self.defaults=defaults;self.images={};self.rows=[];self.names=set();self.hashes=set()
        self._post_export=_post_export;self.transient_nodes=[]
    def material(self,s,mat):
        p=self.plan[s["id"]]
        need(mat.name==p["material"] and local(mat) and mat.use_nodes and mat.node_tree and local(mat.node_tree) and tuple(mat.diffuse_color)==(1,1,1,1),"actual explicit white local textured material")
        own_props(mat.node_tree)
        nodes=mat.node_tree.nodes;links=mat.node_tree.links
        need(sorted(n.type for n in nodes)==["BSDF_PRINCIPLED","OUTPUT_MATERIAL","TEX_IMAGE"] and len(links)==2,"exact supported three-node opaque graph")
        need(all(not n.mute for n in nodes) and all(l.is_valid and not l.is_muted for l in links),"actual unmuted nodes and valid unmuted links")
        for n in nodes:
            if self._post_export and n.type=="TEX_IMAGE":
                # Blender 4.3 stock texture_info marks the actual used
                # image node after export. Never permit this in the saved
                # source or independent cold capture; no deletion/repair.
                keys=set(n.keys());need(keys==set() or (keys=={"used"} and type(n["used"]) is bool and n["used"] is True),"unexpected post-export actual image node property")
                self.transient_nodes.append({"id":s["id"],"properties":{"used":True} if keys else {}})
            else:
                try:own_props(n)
                except TypeError:pass
        t=next(n for n in nodes if n.type=="TEX_IMAGE");b=next(n for n in nodes if n.type=="BSDF_PRINCIPLED");o=next(n for n in nodes if n.type=="OUTPUT_MATERIAL")
        need(o.is_active_output and o.target=="ALL" and not t.inputs["Vector"].is_linked and any(l.from_node==t and l.from_socket.name=="Color" and l.to_node==b and l.to_socket.name=="Base Color" for l in links)
             and any(l.from_node==b and l.from_socket.name=="BSDF" and l.to_node==o and l.to_socket.name=="Surface" for l in links),"actual direct base-color UV and surface graph")
        v=socket_values(b);allowed={"Base Color","Metallic","Roughness","Alpha"};defaults=self.defaults["sockets"]
        need(set(v)==set(defaults) and all(v[k]==defaults[k] for k in v if k not in allowed)
             and v["Base Color"]==(1,1,1,1) and v["Metallic"]==0 and v["Roughness"]==.5 and v["Alpha"]==1,"exact supported opaque Principled factors/default other lobes")
        need((t.projection,t.extension,t.interpolation)==("FLAT","REPEAT","Linear"),"actual explicit flat/repeat/linear source sampler")
        need(mapping_state(t)==self.defaults["mapping"],"actual implicit image texture/color mapping equals pristine defaults")
        im=t.image
        need(im and im.name==p["image"] and local(im) and im.source=="FILE" and im.colorspace_settings.name=="sRGB" and len(im.packed_files)==1 and im.name not in self.names,"actual distinct named packed sRGB PNG, no external/unpacked dependency")
        own_props(im);raw=bytes(im.packed_files[0].packed_file.data);dims=rgb_png(raw);h=sha(raw)
        need(tuple(im.size)==dims and h not in self.hashes and sum(map(len,self.images.values()))+len(raw)<=64*MiB,"actual distinct packed RGB dimensions and aggregate bytes")
        self.names.add(im.name);self.hashes.add(h);self.images[s["id"]]=raw
        self.rows.append({"id":s["id"],"material":mat.name,"image":im.name,"png_sha256":h,"size_bytes":len(raw),"width":dims[0],"height":dims[1],"uv_set":0,
                          "projection":t.projection,"wrap":t.extension,"interpolation":t.interpolation,"double_sided":not mat.use_backface_culling})
    def finish(self):
        need(self.names=={s["image"] for s in self.plan.values()} and set(self.images)==set(self.plan),"complete distinct source pigment owners")
        for im in bpy.data.images:
            if im.name not in self.names:
                need(im.name=="Render Result" and local(im) and im.type=="RENDER_RESULT" and im.source=="VIEWER" and not im.filepath and not im.packed_file and not im.packed_files and not im.has_data and tuple(im.size)==(0,0),"no hidden source image")
                own_props(im)

def measured(plan,bs,ps,defaults,*,_post_export_cache=None):
    profile=CaptureTextures(plan,defaults,_post_export=_post_export_cache is not None);w,m=capture(neutral_plan(plan),bs,_texture_capture=profile)
    if _post_export_cache is not None:
        need(len(profile.transient_nodes)==len(plan["surfaces"]),"complete actual post-export texture node property inventory")
        _post_export_cache.extend(profile.transient_nodes)
    wr=canonical(w);mr=canonical(m);pr=canonical(pigment_witness(bs,ps,wr,profile.rows))
    need(len(wr)<=MAX_WITNESS and len(mr)<=8*MiB and len(pr)<=MiB,"actual independent geometry/map/pigment witness budget")
    return wr,mr,pr,profile.images

def acquire(blend,bs,plan_path,ps):
    raw=pin(blend,bs,256*MiB);p=read_plan(plan_path,ps);defaults=actual_principled_defaults();open_textured(blend,p)
    return raw,p,defaults,measured(p,bs,ps,defaults)

def receipt(bs,ps,wr,mr,pr,er,proof):
    return {"schema":SCHEMA,"source_blend_sha256":bs,"plan_sha256":ps,"source_witness_sha256":sha(wr),"source_map_sha256":sha(mr),"pigment_witness_sha256":sha(pr),
            "actual_export_map_sha256":sha(er),"source_unchanged":True,"strict_stock_raw_pass":True,"proof":proof,"native_verified":False,"stageable":False,"signed":False,"art_accepted":False}

def stage(blend,bs,plan_path,ps,out):
    raw,plan,defaults,(wr,mr,pr,images)=acquire(blend,bs,plan_path,ps)
    out=fresh(out,blend,plan_path)
    for name,data in (("source-witness.json",wr),("source-map.json",mr),("pigment-witness.json",pr)):write(out/name,data)
    rig=bpy.context.scene.objects[plan["rig"]["object"]]
    bpy.ops.object.select_all(action="DESELECT");rig.select_set(True)
    for s in plan["surfaces"]:bpy.context.scene.objects[s["object"]].select_set(True)
    bpy.context.view_layer.objects.active=rig;p=out/"character.glb"
    result=bpy.ops.export_scene.gltf(filepath=str(p),export_format="GLB",use_selection=True,export_yup=True,export_apply=False,export_animations=False,
        export_def_bones=True,export_leaf_bone=False,export_armature_object_remove=False,export_rest_position_armature=True,export_skins=True,
        export_all_influences=False,export_influence_nb=4,export_morph=False,export_extras=False,export_cameras=False,export_lights=False,export_image_format="AUTO")
    need(result=={"FINISHED"},"actual ordinary textured stock GLB export failed; no repair")
    transient=[]
    need(measured(plan,bs,ps,defaults,_post_export_cache=transient)==(wr,mr,pr,images) and pin(blend,bs,256*MiB)==raw and read_plan(plan_path,ps)==plan,"actual measured source/pigments unchanged during stock export")
    print("ACTUAL STOCK TRANSIENT IMAGE NODE PROPERTIES",canonical(transient).decode().strip(),flush=True)
    # Discard only the disposable in-memory export session by reopening the
    # unchanged saved source. The ordinary strict no-ID capture must pass
    # again; stock bytes are never rewritten or repaired.
    open_textured(blend,plan)
    need(measured(plan,bs,ps,defaults)==(wr,mr,pr,images) and pin(blend,bs,256*MiB)==raw and read_plan(plan_path,ps)==plan,"strict re-open of original saved source after stock export")
    gb=read(p,64*MiB)
    try:
        proof=verify_textured(gb,wr,pr,images,ps);er=canonical(export_map(gb,wr,mr));need(len(er)<=8*MiB,"actual exported map budget")
    except Exception:
        write(out/"failed-stock-review.json",canonical({"schema":SCHEMA,"source_blend_sha256":bs,"plan_sha256":ps,"glb_sha256":sha(gb),"source_witness_sha256":sha(wr),"pigment_witness_sha256":sha(pr),"strict_stock_raw_pass":False,"native_verified":False,"stageable":False,"signed":False,"art_accepted":False}))
        raise
    write(out/"actual-export-map.json",er)
    files={"character.glb":(gb,64*MiB),"source-witness.json":(wr,MAX_WITNESS),"source-map.json":(mr,8*MiB),"pigment-witness.json":(pr,MiB),"actual-export-map.json":(er,8*MiB)}
    need(set(q.name for q in out.iterdir())==set(files) and all(read(out/k,limit)==v for k,(v,limit) in files.items()) and pin(blend,bs,256*MiB)==raw and read_plan(plan_path,ps)==plan,"exact final actual stock and source")
    r=receipt(bs,ps,wr,mr,pr,er,proof);write(out/"stage-receipt.json",canonical(r))
    print("ACTUAL LOCAL TEXTURED MULTISURFACE STOCK REVIEW",sha(gb),sha(pr),flush=True)

def cold(blend,bs,plan_path,ps,folder,rs,out):
    private_dir(folder);expected={"character.glb","source-witness.json","source-map.json","pigment-witness.json","actual-export-map.json","stage-receipt.json"}
    need(set(q.name for q in folder.iterdir())==expected,"exact successful textured stock inventory")
    rb=pin(folder/"stage-receipt.json",rs,MiB);r=strict(rb,MiB);need(canonical(r)==rb,"exact canonical textured stage receipt")
    raw,plan,defaults,(wr,mr,pr,images)=acquire(blend,bs,plan_path,ps)
    gb=pin(folder/"character.glb",r["proof"]["geometry"]["glb_sha256"],64*MiB)
    need(pin(folder/"source-witness.json",r["source_witness_sha256"],MAX_WITNESS)==wr and pin(folder/"source-map.json",r["source_map_sha256"],8*MiB)==mr
         and pin(folder/"pigment-witness.json",r["pigment_witness_sha256"],MiB)==pr,"independent cold exact geometry, source map and packed pigment witness")
    proof=verify_textured(gb,wr,pr,images,ps);er=canonical(export_map(gb,wr,mr));need(pin(folder/"actual-export-map.json",r["actual_export_map_sha256"],8*MiB)==er,"independent actual indexed map exact")
    need(r==receipt(bs,ps,wr,mr,pr,er,proof),"exact independent cold textured receipt")
    private_dir(folder);need(set(q.name for q in folder.iterdir())==expected and pin(folder/"stage-receipt.json",rs,MiB)==rb and read(folder/"character.glb",64*MiB)==gb and read(folder/"source-witness.json",MAX_WITNESS)==wr and read(folder/"source-map.json",8*MiB)==mr and read(folder/"pigment-witness.json",MiB)==pr and read(folder/"actual-export-map.json",8*MiB)==er
                            and pin(blend,bs,256*MiB)==raw and read_plan(plan_path,ps)==plan,"actual final immutable source and stock closure")
    out=fresh(out,blend,plan_path,folder/"stage-receipt.json")
    write(out/"cold-receipt.json",canonical({"schema":SCHEMA,"stage_receipt_sha256":rs,"source_blend_sha256":bs,"plan_sha256":ps,"source_witness_sha256":sha(wr),"source_map_sha256":sha(mr),"pigment_witness_sha256":sha(pr),"actual_export_map_sha256":sha(er),"proof":proof,"exact_cold_review":True,"native_verified":False,"stageable":False,"signed":False,"art_accepted":False}))
    print("ACTUAL LOCAL TEXTURED MULTISURFACE INDEPENDENT COLD REVIEW",sha(gb),flush=True)

def main():
    startup(__file__);a=sys.argv[sys.argv.index("--")+1:]
    need(a and (a[0],len(a)) in (("stage",6),("cold",8)),"stage BLEND SHA PLAN SHA FRESH_OUT | cold BLEND SHA PLAN SHA STAGE RECEIPT_SHA FRESH_OUT")
    if a[0]=="stage":stage(Path(a[1]),a[2],Path(a[3]),a[4],Path(a[5]))
    else:cold(Path(a[1]),a[2],Path(a[3]),a[4],Path(a[5]),a[6],Path(a[7]))
if __name__=="__main__":main()
