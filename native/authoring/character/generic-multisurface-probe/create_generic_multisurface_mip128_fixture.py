"""Create only new controlled abstract 128 pigments on exact prior neutral."""
import bpy,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generic_multisurface_handoff_v2 import fresh,write,canonical,pin,MiB,read
from generic_multisurface_textured_v2 import SCHEMA as TEXTURE_SCHEMA,validate_plan,rgb_png
from verify_generic_multisurface_glb import need,sha
from blender_generic_multisurface_handoff_v2 import startup,open_capture
from blender_generic_multisurface_textured_v2 import actual_principled_defaults,measured
from generic_multisurface_mip128_fixture import SCHEMA,SIDE,png128

def main():
    startup(__file__);a=sys.argv[sys.argv.index("--")+1:];need(len(a)==5,"exact prior neutral BLEND SHA PLAN SHA fresh output")
    blend,bs,plan_path,ps,out=Path(a[0]),a[1],Path(a[2]),a[3],Path(a[4])
    need(bs=="e81af9f8a848ccafdb8834526ed7003e85e25b1e6b04c8fe78e888f9fafd46e0" and ps=="fb39879693a3b2d6e22236505ca205d0070cbf2d194ffbf40de4f31caaf16675","exact prior controlled abstract source and plan")
    defaults=actual_principled_defaults();raw,old,w,m,wr,mr=open_capture(blend,bs,plan_path,ps)
    need(sha(wr)=="bdf15a5d1f8966e86556c3a5114baaa7a57bb507a861e9872d3a9e37f5daf8bc" and sha(mr)=="6425e6912599ec22af132dd2833f4d9cb15d9e44680f8db93028758eab18ef51","exact prior measured source geometry/map")
    need([s["role"] for s in old["surfaces"]]==["Skin","LeftEye","RightEye","Wing"] and len(old["bones"])==5,"exact controlled four-owner roster")
    out=fresh(out,blend,plan_path)
    # Same supported ordinary textured source graph as the existing strict
    # fixture, same exact names and plan; only distinct new pigment bytes.
    plan=validate_plan(dict(old,schema=TEXTURE_SCHEMA,surfaces=[dict(s,image="Abstract"+s["role"]+"Pigment") for s in old["surfaces"]]))
    pb=canonical(plan);newps=sha(pb);need(newps=="03e7182f82b8153b1dea2e338e075c6d1eb3055f3b7c51f3e879d220daaed637","exact original textured plan unchanged")
    expected={}
    for i,s in enumerate(plan["surfaces"]):
        o=bpy.context.scene.objects[s["object"]];mat=o.data.materials[0];mat.use_nodes=True
        nodes=mat.node_tree.nodes;b=next(n for n in nodes if n.type=="BSDF_PRINCIPLED")
        b.inputs["Base Color"].default_value=(1,1,1,1);b.inputs["Metallic"].default_value=0;b.inputs["Roughness"].default_value=.5;b.inputs["Alpha"].default_value=1
        pg=out/(s["image"]+".png");pixels=png128(i);need(rgb_png(pixels)==(SIDE,SIDE),"exact controlled source RGB8 dimensions");write(pg,pixels)
        im=bpy.data.images.load(str(pg),check_existing=False);im.name=s["image"];im.colorspace_settings.name="sRGB";im.pack()
        t=nodes.new("ShaderNodeTexImage");t.image=im;t.projection="FLAT";t.extension="REPEAT";t.interpolation="Linear";mat.node_tree.links.new(t.outputs["Color"],b.inputs["Base Color"])
        expected[s["id"]]=pixels
    write(out/"plan.json",pb);bpy.context.view_layer.update()
    w2,m2,pr,ims=measured(plan,bs,newps,defaults)
    need(w2==wr and m2==mr and ims==expected and len(set(ims.values()))==4,"actual exact prior source geometry/rig/map and four independently packed 128 pigments")
    p=out/"textured-source.blend";bpy.context.preferences.filepaths.save_version=0
    need(not p.exists() and bpy.ops.wm.save_as_mainfile(filepath=str(p),compress=True)=={"FINISHED"},"actual fresh separate controlled pigment source")
    positive=sha(read(p,256*MiB))
    need(pin(blend,bs,256*MiB)==raw and pin(plan_path,ps,MiB)==canonical(old) and read(out/"plan.json",MiB)==pb,"exact prior neutral and fresh plan unchanged")
    write(out/"source-receipt.json",canonical({"schema":SCHEMA,"source_sha256":positive,"plan_sha256":newps,
       "prior_geometry_witness_sha256":sha(wr),"prior_source_map_sha256":sha(mr),"source_png_sha256":{k:sha(v) for k,v in expected.items()},"width":SIDE,"height":SIDE,
       "native_verified":False,"stageable":False,"art_accepted":False}))
    print("ACTUAL SEPARATE ABSTRACT MIP128 SOURCE SAVED",positive,flush=True)
if __name__=="__main__":main()
