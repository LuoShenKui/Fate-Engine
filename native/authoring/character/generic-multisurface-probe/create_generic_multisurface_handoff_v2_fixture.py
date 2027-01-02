"""Fresh deliberately abstract four-owner editable Blender source for v2 tests.
The actual handoff consumes this saved file independently; not a human rig.
"""
import bpy,sys
from pathlib import Path
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generic_multisurface_handoff_v2 import fresh,write,canonical,validate
from verify_generic_multisurface_glb import need,sha
from blender_generic_multisurface_probe import factory_guard,empty_images
from blender_generic_multisurface_handoff_v2 import startup
from test_generic_multisurface_handoff_v2 import fixture

def main():
    startup(__file__);args=sys.argv[sys.argv.index("--")+1:];need(len(args)==1,"explicit fresh source root")
    scene=factory_guard()
    for o in list(bpy.data.objects):bpy.data.objects.remove(o,do_unlink=True)
    for seq in (bpy.data.meshes,bpy.data.cameras,bpy.data.lights,bpy.data.materials):
        for d in list(seq):need(d.users==0,"unexpected factory owner");seq.remove(d)
    scene.world=None
    for world in list(bpy.data.worlds):need(world.users==0,"unexpected factory world owner");bpy.data.worlds.remove(world)
    for c in list(bpy.data.collections):bpy.data.collections.remove(c,do_unlink=True)
    bpy.data.images.remove(bpy.data.images["Viewer Node"],do_unlink=True)
    bpy.data.linestyles.remove(bpy.data.linestyles["LineStyle"],do_unlink=True)
    bpy.data.palettes.remove(bpy.data.palettes["Palette"],do_unlink=True)
    empty_images()
    plan=validate(fixture());data=bpy.data.armatures.new("ArtistRig");rig=bpy.data.objects.new(plan["rig"]["object"],data);scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active=rig;rig.select_set(True)
    need(bpy.ops.object.mode_set(mode="EDIT")=={"FINISHED"},"actual editable source bones")
    specs=(("Body",None,(0,0,0),(0,0,1)),("Wing","Body",(0,0,1),(0,0,2)),("Tip","Wing",(0,0,2),(0,0,3)),
           ("Eye.L","Body",(-1,0,1),(-1,0,2)),("Eye.R","Body",(1,0,1),(1,0,2)))
    for name,parent,head,tail in specs:
        b=data.edit_bones.new(name);b.head=head;b.tail=tail;b.use_deform=True;b.use_connect=False;b.bbone_segments=1;b.inherit_scale="FULL";b.align_roll(Vector((0,1,0)))
        if parent:b.parent=data.edit_bones[parent]
    need(bpy.ops.object.mode_set(mode="OBJECT")=={"FINISHED"},"actual neutral object mode")
    by_id={b["id"]:b["bone"] for b in plan["bones"]}
    for i,s in enumerate(plan["surfaces"]):
        x=(0,-1,1,2)[i];vertices=((x,0,1),(x+.25,0,1),(x,0,1.25),(x+.25,0,1.25))
        mesh=bpy.data.meshes.new(s["object"]+".mesh");mesh.from_pydata(vertices,[],[(0,1,2),(1,3,2)]);mesh.update()
        o=bpy.data.objects.new(s["object"],mesh);scene.collection.objects.link(o)
        uv=mesh.uv_layers.new(name="UVMap");uv.active_render=True
        for poly,values in zip(mesh.polygons,(((0,0),(1,0),(0,1)),((.5,0),(1,1),(0,1))),strict=True):
            for l,q in zip(poly.loop_indices,values,strict=True):uv.data[l].uv=q
        mat=bpy.data.materials.new(s["material"]);mat.diffuse_color=(1,1,1,1);mat.metallic=0;mat.roughness=.5;mesh.materials.append(mat)
        gs=[o.vertex_groups.new(name=by_id[k]) for k in s["allowed_bones"]]
        for v in mesh.vertices:
            if len(gs)==2 and v.index==1:
                for g in gs:g.add([v.index],.5,"REPLACE")
            elif len(gs)==2 and v.index==3:gs[1].add([v.index],1.,"REPLACE")
            else:gs[0].add([v.index],1.,"REPLACE")
        mod=o.modifiers.new("Artist ordinary LBS","ARMATURE");mod.object=rig;mod.use_vertex_groups=True;mod.use_bone_envelopes=False;mod.use_deform_preserve_volume=False;mod.use_multi_modifier=False;mod.invert_vertex_group=False
    bpy.context.view_layer.update()
    out=fresh(args[0]);pb=canonical(plan);write(out/"plan.json",pb)
    bpy.context.preferences.filepaths.save_version=0
    def save(name):
        p=out/(name+".blend");need(not p.exists() and bpy.ops.wm.save_as_mainfile(filepath=str(p),compress=True)=={"FINISHED"},"fresh actual separate synthetic source")
        return sha(p.read_bytes())
    positive=save("artist-source")
    # Explicit separate negative sources; never save original again.
    body=scene.objects["SkinMesh"];body.shape_key_add(name="Basis",from_mix=False);body.shape_key_add(name="UnsupportedMorph",from_mix=False)
    morph=save("morph-source");body.shape_key_clear()
    g=body.vertex_groups.new(name="Eye.L");g.add([0],.1,"REPLACE")
    foreign=save("foreign-weight-source");body.vertex_groups.remove(g)
    extra=bpy.data.objects.new("UndeclaredControl",None);scene.collection.objects.link(extra)
    control=save("control-source")
    need(sha((out/"artist-source.blend").read_bytes())==positive,"exact original positive source unchanged")
    write(out/"source-receipt.json",canonical({"source_sha256":positive,"plan_sha256":sha(pb),"morph_sha256":morph,"foreign_weight_sha256":foreign,"control_sha256":control,"art_accepted":False,"stageable":False}))
    print("ACTUAL EDITABLE FOUR OWNER ABSTRACT SOURCE SAVED",flush=True)
if __name__=="__main__":main()
