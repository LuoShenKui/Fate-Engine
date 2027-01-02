"""Create actual abstract review B: only newly authored synthetic Skin pigment."""
import bpy,sys,stat,json
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from static_inspection_request import SCHEMA,canonical,sha,need,exclusive,regular,read_request,verify_live_cold,validate
from static_inspection_child import measure_request,actual_material,raw_signature
from static_inspection_synthetic_blender import png
A_SOURCE="5032fdcc73ed0a8b8f46a2a510e0edf8baca1be0287ddfce8e826fe71f873c6e"
A_REQUEST="f551f8a6ff6ef892f785bdbd2a0e08031ab30eb01eb7c76876fcedb18e17d09f"
SKIN_B=(210,90,55,255) # explicit abstract test pigment, not artist/human data
def main():
    args=sys.argv[sys.argv.index("--")+1:];need(len(args)==4,"explicit source/request/request pin/new folder")
    source,request=map(Path,args[:2]);rp=args[2];out=Path(args[3])
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and "--factory-startup" in sys.argv and "--disable-autoexec" in sys.argv,"fresh factory noautoexec")
    need(rp==A_REQUEST and source.name=="abstract-metric.blend","only exact prior actual abstract fixture A")
    a=read_request(source,request,rp)
    need(a["source_sha256"]==A_SOURCE and [r["object"] for r in a["roles"]]==["AbstractMetricSkin","AbstractMetricLeft","AbstractMetricRight"],"exact original abstract role identity")
    need(out.is_absolute() and out.resolve()==out and not out.exists() and not out.is_relative_to(source.parent) and not out.is_relative_to(request.parent),"fresh canonical separate synthetic B")
    out.mkdir(mode=0o700);need(stat.S_IMODE(out.stat().st_mode)==0o700,"private synthetic B source")
    need(bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False)=={"FINISHED"} and not bpy.data.use_autopack and not bpy.context.preferences.filepaths.use_scripts_auto_execute,"actual exact cold A")
    rows,_,images,_=measure_request(a["roles"],a["skin_raw_faces"],False);verify_live_cold(a,rows)
    skin=bpy.context.scene.objects[a["roles"][0]["object"]];material=skin.material_slots[0].material
    tex=next(n for n in material.node_tree.nodes if n.type=="TEX_IMAGE");old=tex.image
    # Real distinct packed texture; retain same object/material/node and every geometry field.
    p=out/"AbstractReviewB-Skin.png";exclusive(p,png(SKIN_B))
    new=bpy.data.images.load(str(p),check_existing=False);new.colorspace_settings.name="sRGB";new.pack();tex.image=new
    need(old.users==0 and old.library is None,"only actual replaced original Skin image is unused")
    bpy.data.images.remove(old)
    bpy.context.view_layer.update()
    for s in a["roles"]:
        o=bpy.context.scene.objects[s["object"]]
        need(raw_signature(o,s["material"],images[s["role"]])==s["raw_sha256"],"actual raw geometry/UV/normals/transform/modifier original equality despite pigment")
    live,_,newimages,_=measure_request(a["roles"],a["skin_raw_faces"],False)
    need(all(x==y for x,y in zip(live[1:],a["roles"][1:])) and live[0]["evaluated_sha256"]==a["roles"][0]["evaluated_sha256"] and live[0]["png_sha256"]!=a["roles"][0]["png_sha256"] and newimages["Skin"]==p.read_bytes() and all(newimages[r]==images[r] for r in ("LeftEye","RightEye")),"only explicit Skin pigment changed in actual live rows")
    dest=out/"abstract-metric-B.blend";bpy.context.preferences.filepaths.save_version=0
    need(bpy.ops.wm.save_as_mainfile(filepath=str(dest),compress=True)=={"FINISHED"},"fresh separate actual B save")
    sh=sha(dest.read_bytes());after,_,_,_=measure_request(a["roles"],a["skin_raw_faces"],False);need(after==live,"actual saved B live measurement exact")
    b=validate({"schema":SCHEMA,"source_sha256":sh,"roles":after,"skin_raw_faces":a["skin_raw_faces"]})
    need(read_request(source,request,rp)==a and sha(dest.read_bytes())==sh,"A source/request and B saved source unchanged")
    exclusive(out/"request.json",canonical(b));exclusive(out/"source-receipt.json",canonical({"original_source_sha256":a["source_sha256"],"source_sha256":sh,"request_sha256":sha(canonical(b)),"skin_png_sha256":after[0]["png_sha256"],"actual_original_geometry_exact":True,"only_skin_pigment_changed":True}))
    print("ACTUAL ABSTRACT B SAVED LIVE",sh,sha(canonical(b)),flush=True)
if __name__=="__main__":main()
