"""Actual Blender synthetic guide/atlas source test; never character art."""
import sys,json,hashlib,struct
from pathlib import Path
import bpy
from mathutils import Vector
mode,out,canonical=sys.argv[sys.argv.index("--")+1:]
out=Path(out);out.mkdir(exist_ok=True,parents=True)
sys.path.insert(0,canonical);sys.path.insert(0,str(Path(__file__).parent))
import fate_hair_plate as hp
import fate_hair_stable_atlas as atlas
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def require(x,msg="assertion failed"):
    if not x:raise AssertionError(msg)
def select(*objs):
    for x in bpy.context.selected_objects:x.select_set(False)
    for x in objs:x.select_set(True)
    bpy.context.view_layer.objects.active=objs[0]
def lock_fingerprints(scene,preview):
    r=atlas.review(scene,preview);m=preview.data;uv=m.uv_layers.active
    result={}
    for a in r["lock_ranges"]:
        vbase=a["vertex_start"];fb=a["face_start"]
        h=hashlib.sha256()
        for v in m.vertices[vbase:vbase+a["vertex_count"]]:h.update(struct.pack("<3f",*v.co))
        for p in m.polygons[fb:fb+a["face_count"]]:
            h.update(m.materials[p.material_index].name.encode()+b"\0")
            for i in p.loop_indices:h.update(struct.pack("<I2f",m.loops[i].vertex_index-vbase,*uv.data[i].uv))
        result[a["lock_id"]]=h.hexdigest()
    return result
def rejected(neg,name,fn,message):
    try:fn()
    except ValueError as e:
        require(message.lower() in str(e).lower(),str(e));neg[name]=str(e);return
    raise AssertionError(name+" unexpectedly accepted")

hp.register();atlas.register()
path=out/"stable-atlas-synthetic.blend"
if mode=="build":
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s=bpy.context.scene;s.fate_hair_stable_atlas_size=512;s.fate_hair_stable_atlas_padding=8
    mesh=bpy.data.meshes.new("Synthetic scalp panel")
    mesh.from_pydata([(-.15,0,1.35),(.15,0,1.35),(.15,0,1.68),(-.15,0,1.68)],[],[(0,1,2,3)]);mesh.update()
    scalp=bpy.data.objects.new("Synthetic_Scalp",mesh);s.collection.objects.link(scalp);s.fate_hair_scalp=scalp
    scalp_hash=hp.mesh_snapshot(scalp)[2]
    mats=[]
    for i,role in enumerate(("HairBase","HairDetail","HairBase")):
        m=bpy.data.materials.new("Synthetic_LockMaterial_"+str(i));m["FateHairRole"]=role
        m.diffuse_color=(.18+.05*i,.08,.055,1);mats.append(m)
    def guide(i,x,group,lock,rect):
        s.cursor.location=(x,0,1.61);require(bpy.ops.fate_hair.add_plate()=={"FINISHED"})
        o=bpy.context.object;o.name=f"Synthetic_Control_{i}"
        p=o.fate_hair_plate;p.role=mats[i]["FateHairRole"];p.material=mats[i];p.root_axis=(1,0,0);p.width_m=.04;p.camber_ratio=.06
        for j,k in enumerate(o.data.splines[0].bezier_points):
            k.handle_left_type="FREE";k.handle_right_type="FREE";k.co=(x+(j*.003 if i else -j*.003),-.018*j,1.61-.075*j)
            k.handle_left=k.co+Vector((0,.006,.023));k.handle_right=k.co+Vector((0,-.006,-.023));k.radius=(.75,1.0,.17)[j];k.tilt=(0,.1,.2)[j]
        q=o.fate_hair_stable_atlas;q.enabled=True;q.group_id=group;q.lock_id=lock;q.rect_px=rect
        bpy.context.view_layer.update();return o
    a=guide(0,-.07,"Back","lock.alpha",(0,0,96,256))
    b=guide(1,0.0,"Fringe","lock.beta",(128,32,112,224))
    old_hash=hp.digest([hp.curve_snapshot(x) for x in (a,b)])
    # Existing canonical behavior remains accessible and its old automatic
    # UV packing has not been changed by the companion.
    legacy=hp.build_preview(s,[a,b],s.collection);legacy.name="Synthetic_Legacy_Auto"
    require(hp.review(s,legacy)["uv_material_seam_verified"])
    select(a,b);require(bpy.ops.fate_hair_atlas.build_preview()=={"FINISHED"})
    first=bpy.context.object;first.name="Synthetic_Stable_First"
    require(bpy.ops.fate_hair_atlas.review()=={"FINISHED"})
    fp=lock_fingerprints(s,first)
    first_source=atlas.review(s,first)["selected_source_sha256"]
    swapped=atlas.build_preview(s,[b,a],s.collection)
    require(lock_fingerprints(s,swapped)==fp,"selection order changed UV/geometry/material")
    # Adding any unrelated lock to the reserved canvas does not alter
    # prior paint coordinates, even when lexical source order changes.
    c=guide(2,.07,"Side","lock.gamma",(320,16,128,288))
    c.name="AAA_Unrelated_EarlySort";bpy.context.view_layer.update()
    require(lock_fingerprints(s,first)==fp)
    require(atlas.review(s,first)["selected_source_sha256"]==first_source)
    combined=atlas.build_preview(s,[c,b,a],s.collection);combined.name="Synthetic_Stable_Combined"
    cf=lock_fingerprints(s,combined)
    require({k:cf[k] for k in fp}==fp and len(cf)==3,"unrelated lock moved existing UV/geometry/material")
    # Rename an original source. New previews remain allocated by stable
    # lock ID, not current Blender name. Existing preview intentionally
    # stale if its source object no longer resolves.
    old=a.name;a.name="ZZZ_Original_After";bpy.context.view_layer.update()
    renamed=atlas.build_preview(s,[b,a,c],s.collection)
    require(lock_fingerprints(s,renamed)==cf,"renaming changed per-lock painted UV")
    a.name=old;bpy.context.view_layer.update()
    require(hp.digest([hp.curve_snapshot(x) for x in (a,b)])==old_hash and hp.mesh_snapshot(scalp)[2]==scalp_hash)
    require(lock_fingerprints(s,combined)==cf and hp.review(s,legacy)["uv_material_seam_verified"])
    neg={}
    rejected(neg,"duplicate_register",atlas.register,"already registered")
    q=c.fate_hair_stable_atlas;old=q.lock_id;q.lock_id="lock.alpha"
    rejected(neg,"duplicate_stable_id",lambda:atlas.review(s,first),"Duplicate stable")
    q.lock_id=old
    old=q.rect_px[:];q.rect_px=(80,8,96,200)
    rejected(neg,"unselected_atlas_overlap",lambda:atlas.review(s,first),"Overlapping atlas")
    q.rect_px=old
    old=q.rect_px[:];q.rect_px=(500,0,64,64)
    rejected(neg,"out_of_bounds",lambda:atlas.review(s,first),"out of bounds")
    q.rect_px=old
    old=q.rect_px[:];q.rect_px=(320,16,12,20)
    rejected(neg,"insufficient_padding",lambda:atlas.review(s,first),"padding")
    q.rect_px=old
    qa=a.fate_hair_stable_atlas;old=qa.rect_px[:];qa.rect_px=(2,0,96,256)
    rejected(neg,"changed_selected_allocation",lambda:atlas.review(s,first),"Stale selected")
    qa.rect_px=old
    old=q.group_id;q.group_id=""
    rejected(neg,"missing_group",lambda:atlas.review(s,first),"stable group")
    q.group_id=old
    old=c.fate_hair_plate.material;c.fate_hair_plate.material=mats[1]
    rejected(neg,"mismatched_material_role",lambda:atlas.review(s,first),"role mismatch")
    c.fate_hair_plate.material=old
    uv=combined.data.uv_layers.active.data[0];old=uv.uv.copy();uv.uv=(.99,.99)
    rejected(neg,"tampered_uv",lambda:atlas.review(s,combined),"Edited preview");uv.uv=old
    p=combined.data.polygons[0];old=p.material_index;p.material_index=(old+1)%3
    rejected(neg,"tampered_material",lambda:atlas.review(s,combined),"Edited preview");p.material_index=old
    rejected(neg,"old_auto_review_not_alias",lambda:hp.review(s,combined),"untouched generated preview")
    rejected(neg,"new_review_not_alias",lambda:atlas.review(s,legacy),"untouched stable atlas")
    require(lock_fingerprints(s,combined)==cf)
    # Companion unload/reload coexists with original module.
    atlas.unregister();require(hasattr(bpy.types.Object,"fate_hair_plate"))
    atlas.register();require(lock_fingerprints(s,first)==fp and lock_fingerprints(s,combined)==cf)
    select(combined);require(bpy.ops.fate_hair_atlas.review()=={"FINISHED"})
    jsonpath=out/"stable-review.json";require(bpy.ops.fate_hair_atlas.export_review(filepath=str(jsonpath))=={"FINISHED"})
    old=sha(jsonpath)
    try:bpy.ops.fate_hair_atlas.export_review(filepath=str(jsonpath))
    except RuntimeError:pass
    require(sha(jsonpath)==old,"existing report overwritten")
    neg["occupied_report"]="actual existing report unchanged"
    require(not path.exists())
    bpy.ops.wm.save_as_mainfile(filepath=str(path),compress=True)
    report={"first":fp,"combined":cf,"selected_source_retained":first_source,"negatives":neg,
            "old_canonical_module_sha256":sha(Path(canonical)/"fate_hair_plate.py"),
            "new_module_sha256":sha(Path(__file__).parent/"fate_hair_stable_atlas.py"),
            "blend_sha256":sha(path),"ui_review_sha256":sha(jsonpath),"source_unchanged":True,
            "legacy_auto_review_pass":True,"reordered_renamed_added_exact":True,
            "art_accepted":False,"rig_accepted":False,"runtime_accepted":False}
    (out/"receipt.json").write_text(json.dumps(report,indent=2)+"\n")
    print("STABLE ATLAS ACTUAL SYNTHETIC PASS",len(neg),"negatives",json.dumps(cf,sort_keys=True))
elif mode=="reopen":
    before=sha(path);r=json.loads((out/"receipt.json").read_text())
    bpy.ops.wm.open_mainfile(filepath=str(path),use_scripts=False)
    s=bpy.context.scene
    require(lock_fingerprints(s,bpy.data.objects["Synthetic_Stable_First"])==r["first"])
    require(lock_fingerprints(s,bpy.data.objects["Synthetic_Stable_Combined"])==r["combined"])
    require(atlas.review(s,bpy.data.objects["Synthetic_Stable_Combined"])==json.loads((out/"stable-review.json").read_text()))
    require(hp.review(s,bpy.data.objects["Synthetic_Legacy_Auto"])["uv_material_seam_verified"])
    require(before==r["blend_sha256"]==sha(path))
    (out/"cold-reopen.json").write_text(json.dumps({"exact":True,"legacy_auto_exact":True,"blend_sha256":before,
                                                  "first":r["first"],"combined":r["combined"],"source_unchanged":True},indent=2)+"\n")
    print("STABLE ATLAS ACTUAL COLD REOPEN PASS")
else:raise ValueError(mode)
