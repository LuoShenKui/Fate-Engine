"""Separate deliberate abstract sculpt silhouette fixture; no human data."""
import bpy,sys,stat
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from static_inspection_request import canonical,sha,need,exclusive
from static_inspection_synthetic_companion_blender import grid,startup,fresh
from static_inspection_synthetic_blender import cube,mat

# Explicit synthetic authored symmetric bump; no fitted joints, geometry search
# or human anatomy. These are the grid u/v=6..10 raw lattice vertices.
COEFFICIENTS=(
    (.10,.25,.35,.25,.10),
    (.25,.55,.75,.55,.25),
    (.35,.75,1.0,.75,.35),
    (.25,.55,.75,.55,.25),
    (.10,.25,.35,.25,.10),
)
PEAK_M=.060

def main():
    args=sys.argv[sys.argv.index("--")+1:];need(len(args)==1,"fresh synthetic source sibling")
    out=Path(args[0]);need(out.name=="source" and out.parent.is_dir() and stat.S_IMODE(out.parent.stat().st_mode)==0o700,"private synthetic fixture source sibling")
    startup();need(bpy.ops.wm.read_factory_settings(use_empty=True)=={"FINISHED"} and not bpy.context.scene.objects and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute,"actual isolated empty factory")
    fresh(out)
    skin,selected,editable,_,_=grid(front=True,closed=True)
    l=cube("AbstractVisibleSculptLeft",(.112,-.1925,.07),.07);r=cube("AbstractVisibleSculptRight",(-.112,-.1925,.07),.07)
    l.parent=skin;r.parent=skin
    mat(skin,"AbstractVisibleSculptSkinPigment",(110,120,130,255),out);mat(l,"AbstractVisibleSculptLeftPigment",(72,83,94,255),out);mat(r,"AbstractVisibleSculptRightPigment",(105,116,127,255),out)
    bpy.context.view_layer.objects.active=skin;skin.select_set(True)
    mod=skin.modifiers.new("Abstract visible sculpt L2","MULTIRES")
    for _ in range(2):need(bpy.ops.object.multires_subdivide(modifier=mod.name,mode="CATMULL_CLARK")=={"FINISHED"},"actual authored abstract L2")
    mod.levels=mod.render_levels=2
    basis=skin.shape_key_add(name="Basis",from_mix=False);key=skin.shape_key_add(name="AbstractVisibleLocalSculpt",from_mix=False)
    need(len(skin.data.vertices)==1538 and len(skin.data.polygons)==1536 and selected==list(range(1536)) and len(editable)==144,"exact synthetic closed grid topology")
    edited={}
    for i,row in enumerate(COEFFICIENTS):
        for j,coefficient in enumerate(row):
            u,v=6+i,6+j
            vid=int(skin.data.polygons[512+u*16+v].vertices[0])
            incident={p.index for p in skin.data.polygons if vid in p.vertices}
            need(vid not in edited and incident and incident<=set(editable),"explicit actual front grid vertex inside editable raw parents")
            # Independent declared grid coordinate identity (not inference).
            actual=basis.data[vid].co
            need(abs(actual.x-.35*(u/16-.5))<1e-7 and abs(actual.y+.175)<1e-7 and abs(actual.z-.35*(v/16-.5))<1e-7,"exact authored lattice identity")
            need(tuple(actual)==tuple(key.data[vid].co),"exact initial key coordinate")
            key.data[vid].co.y-=PEAK_M*coefficient
            edited[vid]=coefficient
    need(len(edited)==25 and sum(v==1 for v in edited.values())==1,"exact authored bump support")
    key.value=1.0;skin.data.update();bpy.context.view_layer.update()
    roles=[{"role":role,"object":o.name,"material":o.data.materials[0].name} for role,o in zip(("Skin","LeftEye","RightEye"),(skin,l,r),strict=True)]
    bpy.context.preferences.filepaths.save_version=0
    p=out/"visible.blend";need(not p.exists() and bpy.ops.wm.save_as_mainfile(filepath=str(p),compress=True)=={"FINISHED"},"fresh separate explicit synthetic sculpt source")
    sh=sha(p.read_bytes());spec={"schema":"fate.static-inspection.relative-key-selection.v1","source_sha256":sh,"roles":roles,"skin_raw_faces":selected,"editable_raw_faces":editable,"relative_key":{"name":key.name,"weight":1.0}}
    exclusive(out/"selection-spec.json",canonical(spec))
    exclusive(out/"source-receipt.json",canonical({"source_sha256":sh,"selection_spec_sha256":sha(canonical(spec)),"authored_raw_vertices":25,"peak_raw_displacement_m":PEAK_M,"art_accepted":False,"stageable":False}))
    print("ACTUAL ABSTRACT VISIBLE SCULPT SOURCE SAVED",flush=True)
if __name__=="__main__":main()
