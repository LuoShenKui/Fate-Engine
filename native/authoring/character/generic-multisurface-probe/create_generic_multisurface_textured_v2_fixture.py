"""New explicit pigments on a previously saved controlled abstract V2 source.
No geometry/weights/rig generation, no source mutation or external asset.
"""
import bpy,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generic_multisurface_handoff_v2 import fresh,write,canonical,pin,MiB
from generic_multisurface_textured_v2 import SCHEMA,validate_plan
from verify_generic_multisurface_glb import need,sha
from blender_generic_multisurface_handoff_v2 import startup,open_capture
from blender_generic_multisurface_textured_v2 import actual_principled_defaults,measured
from test_generic_multisurface_textured_v2 import png

def main():
    startup(__file__);a=sys.argv[sys.argv.index("--")+1:]
    need(len(a)==5,"exact prior abstract BLEND SHA PLAN SHA fresh output")
    blend,bs,plan_path,ps,out=Path(a[0]),a[1],Path(a[2]),a[3],Path(a[4])
    # This fixture is confined to the exact actual accepted four-owner
    # abstract source, not arbitrary user .blend paths or geometry.
    need(bs=="e81af9f8a848ccafdb8834526ed7003e85e25b1e6b04c8fe78e888f9fafd46e0" and ps=="fb39879693a3b2d6e22236505ca205d0070cbf2d194ffbf40de4f31caaf16675","exact prior actual abstract source and plan pins")
    defaults=actual_principled_defaults();raw,old,w,m,wr,mr=open_capture(blend,bs,plan_path,ps)
    need(sha(wr)=="bdf15a5d1f8966e86556c3a5114baaa7a57bb507a861e9872d3a9e37f5daf8bc" and sha(mr)=="6425e6912599ec22af132dd2833f4d9cb15d9e44680f8db93028758eab18ef51","exact prior accepted measured source geometry and seam map")
    need([s["role"] for s in old["surfaces"]]==["Skin","LeftEye","RightEye","Wing"] and len(old["bones"])==5,"exact prior authored abstract source role roster")
    out=fresh(out,blend,plan_path)
    plan=validate_plan(dict(old,schema=SCHEMA,surfaces=[dict(s,image="Abstract"+s["role"]+"Pigment") for s in old["surfaces"]]))
    mats=[];ts=[];bsdfs=[]
    for i,s in enumerate(plan["surfaces"]):
        o=bpy.context.scene.objects[s["object"]];mat=o.data.materials[0];mat.use_nodes=True
        nodes=mat.node_tree.nodes;b=next(n for n in nodes if n.type=="BSDF_PRINCIPLED")
        b.inputs["Base Color"].default_value=(1,1,1,1);b.inputs["Metallic"].default_value=0;b.inputs["Roughness"].default_value=.5;b.inputs["Alpha"].default_value=1
        pg=out/(s["image"]+".png");write(pg,png(25+i*40));im=bpy.data.images.load(str(pg),check_existing=False);im.name=s["image"];im.colorspace_settings.name="sRGB";im.pack()
        t=nodes.new("ShaderNodeTexImage");t.image=im;t.projection="FLAT";t.extension="REPEAT";t.interpolation="Linear"
        mat.node_tree.links.new(t.outputs["Color"],b.inputs["Base Color"]);mats.append(mat);ts.append(t);bsdfs.append(b)
    pb=canonical(plan);newps=sha(pb);write(out/"plan.json",pb);bpy.context.view_layer.update()
    # Check real source geometry precisely against prior accepted neutral capture;
    # only source material graph/pigments and saved-file identity differ.
    w2,m2,pr,ims=measured(plan,bs,newps,defaults);need(w2==wr and m2==mr,"actual geometry/rig/source map unchanged before new pigment save")
    bpy.context.preferences.filepaths.save_version=0
    def save(name):
        p=out/(name+".blend");need(not p.exists() and bpy.ops.wm.save_as_mainfile(filepath=str(p),compress=True)=={"FINISHED"},"fresh separate explicit textured source")
        return sha(p.read_bytes())
    positive=save("textured-source")
    ts[0].interpolation="Closest";sampler=save("sampler-source");ts[0].interpolation="Linear"
    ts[0].mute=True;muted=save("muted-source");ts[0].mute=False
    mapping=ts[0].texture_mapping;old_translation=tuple(mapping.translation);mapping.translation[0]=.1
    mapped=save("mapped-source");mapping.translation=old_translation
    extra=mats[0].node_tree.nodes.new("ShaderNodeValue");graph=save("graph-source");mats[0].node_tree.nodes.remove(extra)
    bsdfs[0].inputs["Alpha"].default_value=.5;alpha=save("alpha-source");bsdfs[0].inputs["Alpha"].default_value=1
    ts[0].image.unpack(method="REMOVE");unpacked=save("unpacked-source")
    need(pin(blend,bs,256*MiB)==raw and sha((out/"textured-source.blend").read_bytes())==positive,"prior accepted and fresh positive saved sources unchanged")
    write(out/"source-receipt.json",canonical({"source_sha256":positive,"plan_sha256":newps,"sampler_sha256":sampler,"muted_sha256":muted,"mapped_sha256":mapped,"graph_sha256":graph,"alpha_sha256":alpha,"unpacked_sha256":unpacked,"prior_geometry_witness_sha256":sha(wr),"prior_source_map_sha256":sha(mr),"art_accepted":False,"stageable":False}))
    print("ACTUAL SEPARATE ABSTRACT TEXTURED SOURCE SAVED",flush=True)
if __name__=="__main__":main()
