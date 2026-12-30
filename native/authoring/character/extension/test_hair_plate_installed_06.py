import sys,json,hashlib,math
from pathlib import Path
import bpy
from mathutils import Vector
import addon_utils,importlib
module="bl_ext.fate_local.fate_authoring";assert addon_utils.check(module)==(True,True)
ext=importlib.import_module(module);hp=ext.hair
assert ext.eyelid.audit is ext.retopo.audit
assert all(hasattr(bpy.types.Scene,k) for k in ext._scene_props)
assert hasattr(bpy.types,"FATEHAIR_PT_mass_first")
mode,out= sys.argv[sys.argv.index("--")+1:]
out=Path(out);out.mkdir(exist_ok=True,parents=True)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def select(*objs):
    for x in bpy.context.selected_objects:x.select_set(False)
    for x in objs:x.select_set(True)
    bpy.context.view_layer.objects.active=objs[0]
def expect(name,fn,part,neg):
    try: fn()
    except ValueError as e:
        assert part.lower() in str(e).lower(),(name,str(e));neg[name]=str(e);return
    raise AssertionError(name+" unexpectedly accepted")
if mode=="build":
    bpy.ops.object.select_all(action="SELECT");bpy.ops.object.delete(use_global=False)
    s=bpy.context.scene
    m=bpy.data.meshes.new("Synthetic neutral scalp panel")
    m.from_pydata([(-.12,0,1.45),(.12,0,1.45),(.12,0,1.68),(-.12,0,1.68)],[],[(0,1,2,3)]);m.update()
    scalp=bpy.data.objects.new("Synthetic_Scalp",m);s.collection.objects.link(scalp);s.fate_hair_scalp=scalp
    mats=[]
    for role,col in (("HairBase",(.18,.08,.055,1)),("HairDetail",(.28,.13,.09,1))):
        mat=bpy.data.materials.new("Synthetic_"+role);mat["FateHairRole"]=role;mat.diffuse_color=col;mats.append(mat)
    guides=[]
    for i,x in enumerate((-.035,.035)):
        s.cursor.location=(x,0,1.61)
        assert bpy.ops.fate_hair.add_plate()=={"FINISHED"}
        o=bpy.context.object;o.name=f"Synthetic_Control_{i}"
        p=o.fate_hair_plate;p.role=("HairBase","HairDetail")[i];p.material=mats[i];p.root_axis=(1,0,0);p.width_m=.04;p.camber_ratio=.06
        for j,k in enumerate(o.data.splines[0].bezier_points):
            k.handle_left_type="FREE";k.handle_right_type="FREE";k.co=(x+(j*.007 if i else -j*.004),-.018*j,1.61-.075*j)
            k.handle_left=k.co+Vector((0,.006,.023));k.handle_right=k.co+Vector((0,-.006,-.023));k.radius=(.75,1.0,.17)[j];k.tilt=(0,.15 if i else -.1,.27 if i else -.22)[j]
        guides.append(o)
    bpy.context.view_layer.update()
    initial=hp.digest([hp.curve_snapshot(x) for x in guides]);scalp_hash=hp.mesh_snapshot(scalp)[2]
    select(*guides);assert bpy.ops.fate_hair.build_preview()=={"FINISHED"};preview=bpy.context.object;preview.name="Synthetic_Preview"
    assert bpy.ops.fate_hair.review()=={"FINISHED"}
    report=out/"ui-export.json"
    assert bpy.ops.fate_hair.export_review(filepath=str(report))=={"FINISHED"}
    report_sha=sha(report)
    try:bpy.ops.fate_hair.export_review(filepath=str(report))
    except RuntimeError:pass
    assert sha(report)==report_sha
    r=hp.review(s,preview);assert hp.digest([hp.curve_snapshot(x) for x in guides])==initial
    assert hp.mesh_snapshot(scalp)[2]==scalp_hash
    assert r["plates"][0]["quads"]==64 and r["plates"][1]["quads"]==64 and len(preview.data.materials)==2
    neg={"occupied_review_export":"actual existing file unchanged"}
    expect("duplicate_registration",hp.register,"already registered",neg)
    k=guides[0].data.splines[0].bezier_points[1];old=k.tilt;k.tilt=.33
    expect("stale_twist",lambda:hp.review(s,preview),"stale preview",neg);k.tilt=old
    uv=preview.data.uv_layers.active.data[0];old=uv.uv.copy();uv.uv=(.99,.99)
    expect("preview_uv_tamper",lambda:hp.review(s,preview),"edited",neg);uv.uv=old
    e=next(e for e in preview.data.edges if e.use_seam);e.use_seam=False
    expect("preview_seam_tamper",lambda:hp.review(s,preview),"edited",neg);e.use_seam=True
    p=guides[0].fate_hair_plate;old=p.role;p.role="HairDetail"
    expect("role_material_mismatch",lambda:hp.snapshot(s,guides),"matching FateHairRole",neg);p.role=old
    old=guides[0].location.copy();guides[0].location.y=-.03;bpy.context.view_layer.update()
    expect("detached_root",lambda:hp.snapshot(s,guides),"misses",neg);guides[0].location=old;bpy.context.view_layer.update()
    old=guides[1].location.copy();guides[1].location.x=-.07;bpy.context.view_layer.update()
    expect("crossing_plates",lambda:hp.snapshot(s,guides),"inter-plate",neg);guides[1].location=old;bpy.context.view_layer.update()
    old=p.root_axis[:];p.root_axis=(0,-.006,-.023)
    # Axis must have valid magnitude; use normalized exact tangent.
    p.root_axis=Vector((0,-.006,-.023)).normalized()
    expect("parallel_root_axis",lambda:hp.snapshot(s,guides),"parallel",neg);p.root_axis=old
    old=guides[0].scale[:];guides[0].scale=(2,1,1);bpy.context.view_layer.update()
    expect("unapplied_scale",lambda:hp.snapshot(s,guides),"scale",neg);guides[0].scale=old;bpy.context.view_layer.update()
    k=guides[0].data.splines[0].bezier_points[0];old=k.handle_right.copy();k.handle_right=k.co
    expect("zero_tangent",lambda:hp.snapshot(s,guides),"zero tangent",neg);k.handle_right=old
    assert hp.review(s,preview)==r
    # Actual disable/re-enable preserves source settings and proof.
    assert bpy.ops.preferences.addon_disable(module=module)=={"FINISHED"}
    assert not hasattr(bpy.types.Object,"fate_hair_plate") and not hasattr(bpy.types.Scene,"fate_eyelid_side") and not hasattr(bpy.types,"FATEHAIR_PT_mass_first")
    # Same canonical standalone class/property ownership blocks combined register.
    hp.register()
    try:
        ext.register()
    except RuntimeError as e:assert "Disable standalone" in str(e)
    else:raise AssertionError("Conflicting Hair module allowed")
    assert hasattr(bpy.types.Object,"fate_hair_plate") and not hasattr(bpy.types.Scene,"fate_retopo_role")
    hp.unregister();ext.eyelid.register()
    try:
        ext.register()
    except RuntimeError as e:assert "Disable standalone" in str(e)
    else:raise AssertionError("Conflicting Eyelid module allowed")
    assert hasattr(bpy.types.Scene,"fate_eyelid_side") and not hasattr(bpy.types.Scene,"fate_retopo_role")
    ext.eyelid.unregister()
    assert bpy.ops.preferences.addon_enable(module=module)=={"FINISHED"}
    assert all(hasattr(bpy.types.Scene,k) for k in ext._scene_props)
    assert hasattr(bpy.types,"FATEHAIR_PT_mass_first")
    bpy.ops.wm.save_userpref()
    assert hp.review(s,preview)==r
    select(preview)
    path=out/"Fate-hair-plate-synthetic.blend";assert not path.exists()
    bpy.ops.wm.save_as_mainfile(filepath=str(path),compress=True)
    (out/"receipt.json").write_text(json.dumps({"review":r,"negatives":neg,"source_unchanged":True,"lifecycle":True,"actual_installed_extension":"0.6.0","standalone_hair_and_eyelid_conflict_preserved":True,"blend_sha256":sha(path)},indent=2))
elif mode=="reopen":
    path=out/"Fate-hair-plate-synthetic.blend";before=sha(path)
    bpy.ops.wm.open_mainfile(filepath=str(path),use_scripts=False)
    r=hp.review(bpy.context.scene,bpy.data.objects["Synthetic_Preview"])
    expected=json.loads((out/"receipt.json").read_text())
    assert r==json.loads((out/"ui-export.json").read_text())
    assert r==expected["review"] and before==expected["blend_sha256"]==sha(path)
    (out/"cold-reopen-receipt.json").write_text(json.dumps({"exact":True,"source_untouched":True,"blend_sha256":before,"review_sha256":hp.digest(r)},indent=2))
else:raise ValueError(mode)
