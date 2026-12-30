"""Actual imported full original GLB expression review in Blender.

This is a diagnostic DCC review of real authored geometry and migrated
historical blink, not Fate runtime rendering or approved production art.
"""
import hashlib
import json
import math
from pathlib import Path
import sys
import bpy
from mathutils import Vector

def need(ok,msg):
    if not ok:raise RuntimeError(msg)

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()


def main(glb,out,legacy=False):
    need(not out.exists() and out.parent.is_dir(),"New private review folder required")
    source=sha(glb)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(glb))
    keys={"blink":[],"smile":[]}
    for o in bpy.context.scene.objects:
        if o.type!="MESH" or not o.data.shape_keys:continue
        for k in o.data.shape_keys.key_blocks:
            if k.name=="FATE_EXP_Blink":keys["blink"].append((o,k))
            if k.name=="FATE_EXP_Smile":keys["smile"].append((o,k))
    need(len(keys["blink"])==8 and len(keys["smile"])==(0 if legacy else 2),"Actual original expression shape key owners missing")
    head=bpy.data.objects["Fate_Head_Base_v01"];need(len(head.data.vertices)>2000,"Full original head not imported")
    def state(b,s):
        for name,val in (("blink",b),("smile",s)):
            for _,k in keys[name]:k.value=val
        bpy.context.view_layer.update()
    checks=[]
    for b in (0.,.25,.5,.75,1.):
        for s in ((0.,) if legacy else (0.,.5,1.)):
            state(b,s);moved=0;minimum=1.;dg=bpy.context.evaluated_depsgraph_get()
            for o,k in keys["blink"]+keys["smile"]:
                if not k.value:continue
                basis=o.data.shape_keys.key_blocks[0]
                o.data.calc_loop_triangles();ev=o.evaluated_get(dg);mesh=ev.to_mesh()
                try:
                    need(len(mesh.vertices)==len(basis.data),"Imported actual expression changed Blender topology")
                    v=[x.co for x in basis.data];u=[x.co for x in mesh.vertices]
                    moved+=sum((a-b).length>1e-7 for a,b in zip(v,u))
                    for t in o.data.loop_triangles:
                        ids=tuple(t.vertices)
                        if not any((v[i]-u[i]).length>1e-7 for i in ids):continue
                        x,y,z=(v[i] for i in ids);a,b_,c=(u[i] for i in ids)
                        normal=(y-x).cross(z-x);area=normal.dot(normal)
                        need(area>1e-22,"Imported original expression degeneracy")
                        ratio=(b_-a).cross(c-a).dot(normal)/area
                        minimum=min(minimum,ratio)
                        need(ratio>.05,"Imported actual expression triangle reversal")
                finally:ev.to_mesh_clear()
            checks.append({"blink":b,"smile":s,"actual_moved_blender_vertices":moved,"minimum_affected_orientation_ratio":minimum})
    sc=bpy.context.scene
    sc.render.engine="CYCLES";sc.cycles.device="CPU";sc.cycles.samples=4 if legacy else 16
    sc.cycles.use_denoising=False
    sc.render.resolution_x=sc.render.resolution_y=512;sc.render.resolution_percentage=100
    sc.render.image_settings.file_format="PNG"
    sc.render.film_transparent=False
    world=bpy.data.worlds.new("Technical review neutral world");sc.world=world;world.use_nodes=True
    world.node_tree.nodes.get("Background").inputs[0].default_value=(.73,.73,.73,1)
    world.node_tree.nodes.get("Background").inputs[1].default_value=.35
    target=Vector((0.,0.,1.545))
    def look(o):o.rotation_euler=(target-o.location).to_track_quat("-Z","Y").to_euler()
    for name,loc,power,size in (("Key",(-.6,-.8,2.),12,.75),("Fill",(.6,-.4,1.65),7,.65),("Rim",(0,.6,2.1),6,.65)):
        d=bpy.data.lights.new(name,"AREA");d.energy=power;d.shape="DISK";d.size=size
        o=bpy.data.objects.new(name,d);sc.collection.objects.link(o);o.location=loc;look(o)
    cd=bpy.data.cameras.new("Expression review camera");cam=bpy.data.objects.new("Expression review camera",cd)
    sc.collection.objects.link(cam);sc.camera=cam;cd.type="ORTHO";cd.ortho_scale=.36
    sc.view_settings.view_transform="AgX";sc.view_settings.exposure=-.3
    out.mkdir()
    for name,b,s in (("neutral",0.,0.),("half",.5,0.),("closed",1.,0.))+(() if legacy else (("smile",0.,1.),)):
        for deg in ((0,) if name=="half" else (0,45,90)):
            state(b,s);rad=math.radians(deg);cam.location=target+Vector((.7*math.sin(rad),-.7*math.cos(rad),0));look(cam)
            sc.render.filepath=str(out/f"{name}-{deg:02d}.png")
            bpy.ops.render.render(write_still=True)
    state(0.,0.);cam.location=target+Vector((0.,-.7,0.));look(cam)
    bpy.ops.wm.save_as_mainfile(filepath=str(out/"actual-v3-expression-review.blend"),compress=True)
    need(sha(glb)==source,"Original bound GLB changed during Blender review")
    receipt={"schema":1,"source_glb_sha256":source,"actual_imported_shape_keys":{n:[o.name for o,k in v] for n,v in keys.items()},
             "mixed_blender_states":checks,"historical_legacy_comparison":legacy,"render_samples":sc.cycles.samples,"actual_blender_render_views":7 if legacy else 10,"renderer":"Blender Cycles CPU diagnostic, not Fate NPR",
             "art_accepted":False,"visual_accepted":False}
    (out/"blender-review-receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
    print(json.dumps(receipt,indent=2))

if __name__=="__main__":
    args=sys.argv[sys.argv.index("--")+1:]
    need(len(args)==2 or len(args)==3 and args[2]=="--legacy","Expected GLB new-output [--legacy]")
    main(Path(args[0]).resolve(),Path(args[1]).resolve(),len(args)==3)
