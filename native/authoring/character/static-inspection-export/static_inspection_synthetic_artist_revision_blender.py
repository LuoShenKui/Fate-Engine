"""Genuine small abstract Blender source for review-marker/native parser proof."""
import bpy,sys,stat
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from static_inspection_request import SCHEMA,canonical,sha,need,exclusive,validate
from static_inspection_child import measure_request
from static_inspection_synthetic_blender import cube,mat
def main():
    args=sys.argv[sys.argv.index("--")+1:];need(len(args)==1,"explicit fresh abstract output")
    out=Path(args[0]);need(out.is_absolute() and out.resolve()==out and not out.exists(),"fresh canonical output")
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and "--factory-startup" in sys.argv and "--disable-autoexec" in sys.argv,"factory background noautoexec")
    need(bpy.ops.wm.read_factory_settings(use_empty=True)=={"FINISHED"} and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.context.scene.objects,"actual empty isolated factory")
    out.mkdir(mode=0o700);need(stat.S_IMODE(out.stat().st_mode)==0o700,"private abstract output")
    # New actual small source. Do not scale an emitted GLB or modify older fixture.
    skin=cube("AbstractMetricSkin",(0,0,0),.35)
    left=cube("AbstractMetricLeft",(.112,-.1925,.07),.07);right=cube("AbstractMetricRight",(-.112,-.1925,.07),.07)
    left.parent=skin;right.parent=skin
    mat(skin,"AbstractMetricSkinPigment",(21,32,43,255),out);mat(left,"AbstractMetricLeftPigment",(72,83,94,255),out);mat(right,"AbstractMetricRightPigment",(105,116,127,255),out)
    bpy.context.view_layer.objects.active=skin;skin.select_set(True);mod=skin.modifiers.new("Abstract metric L2","MULTIRES")
    for _ in range(2):need(bpy.ops.object.multires_subdivide(modifier=mod.name,mode="CATMULL_CLARK")=={"FINISHED"},"actual authored L2")
    mod.levels=mod.render_levels=2;bpy.context.view_layer.update()
    # Explicit abstract selection and frame in real metric source units.
    selected=[1,2];frame={"pivot":[0,.0175,.04],"radius":.9,"front":"+z"}
    source=out/"abstract-metric.blend";bpy.context.preferences.filepaths.save_version=0
    need(bpy.ops.wm.save_as_mainfile(filepath=str(source),compress=True)=={"FINISHED"},"fresh actual saved source")
    source_sha=sha(source.read_bytes());specs=[{"role":r,"object":o.name,"material":o.data.materials[0].name} for r,o in zip(("Skin","LeftEye","RightEye"),(skin,left,right))]
    rows,_,_,_=measure_request(specs,selected,False)
    req=validate({"schema":SCHEMA,"source_sha256":source_sha,"roles":rows,"skin_raw_faces":selected})
    need(sha(source.read_bytes())==source_sha and mod.levels==2,"actual source unchanged")
    exclusive(out/"request.json",canonical(req));exclusive(out/"source-receipt.json",canonical({"source_sha256":source_sha,"request_sha256":sha(canonical(req)),"frame":frame,"selected_raw_faces":len(selected),"actual_metric_fixture":True}))
    print("ACTUAL ABSTRACT METRIC SAVED LIVE",source_sha,sha(canonical(req)),flush=True)
if __name__=="__main__":main()
