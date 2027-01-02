"""Fresh synthetic abstract lattice only; no artist input or existing source save."""
import bpy,sys,stat
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from static_inspection_request import canonical,sha,need,exclusive
from static_inspection_child import measure_request
from static_inspection_synthetic_companion_blender import grid,startup,fresh
from static_inspection_synthetic_blender import cube,mat

def main():
    args=sys.argv[sys.argv.index("--")+1:];need(len(args)==1,"fresh synthetic source sibling")
    out=Path(args[0]);need(out.name=="source" and out.parent.is_dir() and stat.S_IMODE(out.parent.stat().st_mode)==0o700,"private synthetic fixture source sibling")
    startup();need(bpy.ops.wm.read_factory_settings(use_empty=True)=={"FINISHED"} and not bpy.context.scene.objects and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute,"actual isolated empty factory")
    fresh(out)
    skin,selected,editable,_,_=grid(front=True)
    l=cube("AbstractSculptLeft",(.112,-.1925,.07),.07);r=cube("AbstractSculptRight",(-.112,-.1925,.07),.07)
    l.parent=skin;r.parent=skin
    mat(skin,"AbstractSculptSkinPigment",(110,120,130,255),out);mat(l,"AbstractSculptLeftPigment",(72,83,94,255),out);mat(r,"AbstractSculptRightPigment",(105,116,127,255),out)
    bpy.context.view_layer.objects.active=skin;skin.select_set(True)
    mod=skin.modifiers.new("Abstract sculpt L2","MULTIRES")
    for _ in range(2):need(bpy.ops.object.multires_subdivide(modifier=mod.name,mode="CATMULL_CLARK")=={"FINISHED"},"actual authored abstract L2")
    mod.levels=mod.render_levels=2
    basis=skin.shape_key_add(name="Basis",from_mix=False);key=skin.shape_key_add(name="AbstractLocalSculpt",from_mix=False)
    need(len(skin.data.vertices)==1538 and len(skin.data.polygons)==1536 and selected==list(range(512,768)) and len(editable)==144,"exact synthetic grid face order")
    # Explicit authored central grid vertex and explicit protected corner by
    # known fixture topology, not a search/fitted human landmark.
    center=int(skin.data.polygons[512+8*16+8].vertices[0])
    protected=int(skin.data.polygons[512].vertices[0])
    boundary=int(skin.data.polygons[512+3*16+3].vertices[0])
    incident=lambda v:{p.index for p in skin.data.polygons if v in p.vertices}
    need(center!=protected and center!=boundary and incident(center)<=set(editable) and incident(boundary)<=set(editable) and bool(incident(protected)-set(editable)),"actual declared center and raw protected/near-boundary identities")
    need(tuple(basis.data[center].co)==tuple(key.data[center].co),"exact initial key")
    key.data[center].co.y-=.006;key.value=.25;skin.data.update();bpy.context.view_layer.update()
    roles=[{"role":role,"object":o.name,"material":o.data.materials[0].name} for role,o in zip(("Skin","LeftEye","RightEye"),(skin,l,r),strict=True)]
    try:measure_request(roles,selected,False)
    except ValueError as e:
        need(str(e)=="static local mesh only","exact old v1 shape refusal")
        print("EXPECTED ABSTRACT SOURCE REFUSAL old static v1 shape refusal: static local mesh only",flush=True)
    else:raise ValueError("missing old v1 shape refusal")
    bpy.context.preferences.filepaths.save_version=0
    def save(name,weight=.25):
        p=out/(name+".blend");need(not p.exists() and bpy.ops.wm.save_as_mainfile(filepath=str(p),compress=True)=={"FINISHED"},"fresh explicit synthetic source")
        sh=sha(p.read_bytes());spec={"schema":"fate.static-inspection.relative-key-selection.v1","source_sha256":sh,"roles":roles,"skin_raw_faces":selected,"editable_raw_faces":editable,"relative_key":{"name":key.name,"weight":weight}}
        exclusive(out/(name+".json"),canonical(spec));return p,sh,spec
    p,ph,spec=save("positive")
    wrong=dict(spec,relative_key=dict(spec["relative_key"],weight=.5));exclusive(out/"wrong-weight.json",canonical(wrong))
    # Controlled new fixture-only derivative violating raw protection.
    key.data[protected].co.y-=.006;skin.data.update();bpy.context.view_layer.update();save("raw-protected")
    key.data[protected].co=basis.data[protected].co
    # Distinct controlled near-boundary case: raw vertex has editable parents,
    # but Catmull-Clark support can reach the protected evaluated boundary.
    key.data[boundary].co.y-=.006;skin.data.update();bpy.context.view_layer.update();save("near-boundary")
    key.data[boundary].co=basis.data[boundary].co
    skin.shape_key_add(name="ForbiddenAdditionalKey",from_mix=False);skin.data.update();bpy.context.view_layer.update();save("extra-key")
    need(sha(p.read_bytes())==ph,"positive saved source never modified")
    print("ACTUAL ABSTRACT RELATIVE KEY SOURCES SAVED",flush=True)
if __name__=="__main__":main()
