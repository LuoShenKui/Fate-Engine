"""Actual v0.7 isolated installed optional registration, no source modification.
Uses previously validated synthetic standalone fixtures; no asset packaged.
"""
import bpy,sys,json,hashlib,addon_utils,importlib
from pathlib import Path
mode,box,hair_path,hair_receipt,eye_path,eye_receipt,out=sys.argv[sys.argv.index("--")+1:]
box,hair_path,hair_receipt,eye_path,eye_receipt,out=map(Path,(box,hair_path,hair_receipt,eye_path,eye_receipt,out))
module="bl_ext.fate_local.fate_authoring"
assert Path(bpy.utils.user_resource("CONFIG")).resolve().is_relative_to(box.resolve())
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def digest(v):return hashlib.sha256(json.dumps(v,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def scene_signature():
    s=bpy.context.scene
    return digest({"scene":s.name,"scene_custom_keys":sorted(s.keys()),"collections":[(c.name,sorted(o.name for o in c.objects))for c in bpy.data.collections],"camera":s.camera.name if s.camera else None,"world":s.world.name if s.world else None,"active":bpy.context.view_layer.objects.active.name if bpy.context.view_layer.objects.active else None,"objects":[{"name":o.name,"type":o.type,"matrix":[list(x)for x in o.matrix_world],"selected":o.select_get(),"custom":sorted(o.keys()),"materials":[m.name if m else None for m in o.data.materials]if o.type=="MESH"else [],"verts":[list(v.co)for v in o.data.vertices]if o.type=="MESH"else [],"faces":[list(f.vertices)for f in o.data.polygons]if o.type=="MESH"else [],"uv":{a.name:[list(q.uv)for q in a.data]for a in o.data.uv_layers}if o.type=="MESH"else {}}for o in sorted(s.objects,key=lambda q:q.name)]})
def expect_operator_refusal(label,fn,rows):
    try:ret=fn()
    except RuntimeError as exc:rows.append({"case":label,"refused":True,"error":str(exc)});return
    assert ret=={"CANCELLED"},(label,ret);rows.append({"case":label,"refused":True})
def expect_value(label,fn,part,rows):
    try:fn()
    except ValueError as e:
        assert part.lower()in str(e).lower(),(label,str(e));rows.append({"case":label,"refused":True,"error":str(e)});return
    raise AssertionError(label+" unexpectedly accepted")
def enabled(ext,expected):
    assert set(ext._optional_registered)==set(expected)
    assert all(hasattr(bpy.types.Scene,k)for k in ext._scene_props)
    for tool,(mod,prop,props) in ext._optional.items():
        on=tool in expected
        assert getattr(ext._prefs(),prop)==on
        assert all(bool(c.is_registered)==on and (getattr(bpy.types,ext._rna_name(c),None) is c)==on for c in mod.CLASSES)
        assert all(hasattr(bpy.types.Scene,n)==on for n in props)
def toggle(key,on):return bpy.ops.fate_authoring.toggle_source_tool(tool=key,enable=on)
def open_existing(ext,fixture,expected,kind,rows,negative):
    before=sha(fixture);old=json.loads(expected.read_text());assert before==old["blend_sha256"]
    bpy.ops.wm.open_mainfile(filepath=str(fixture.resolve()),use_scripts=False)
    s=bpy.context.scene
    if kind=="hair":
        o=next(o for o in s.objects if o.get(ext.volume_lock.PREVIEW)==ext.volume_lock.VERSION);r=ext.volume_lock.review(s,o);assert r==old["review"]
        for q in bpy.context.selected_objects:q.select_set(False)
        o.select_set(True);bpy.context.view_layer.objects.active=o
        assert bpy.ops.fate_hair_volume.review()=={"FINISHED"}
        if negative:
            uv=o.data.uv_layers.active.data[0].uv.copy();o.data.uv_layers.active.data[0].uv.x+=.001
            expect_value("installed closed-lock UV tamper",lambda:ext.volume_lock.review(s,o),"Preview was edited",rows);o.data.uv_layers.active.data[0].uv=uv;assert ext.volume_lock.review(s,o)==r
    else:
        r=ext.eye_patch.scene_review(s);assert r==old["review"]
        assert bpy.ops.fate_eye_patch.review()=={"FINISHED"}
        if negative:
            outpath=out/"installed-eye-review.json";assert bpy.ops.fate_eye_patch.export_review('EXEC_DEFAULT',filepath=str(outpath.resolve()))=={"FINISHED"};assert json.loads(outpath.read_text())==r
            exp=sha(outpath);expect_operator_refusal("installed eye review overwrite",lambda:bpy.ops.fate_eye_patch.export_review('EXEC_DEFAULT',filepath=str(outpath.resolve())),rows);assert sha(outpath)==exp
            mat=s.fate_eye_patch_iris.data.materials[0];old_mode=mat[ext.eye_patch.ALPHA];mat[ext.eye_patch.ALPHA]="OPAQUE"
            expect_value("installed fake opaque iris claim",lambda:ext.eye_patch.scene_review(s),"Opaque layer",rows);mat[ext.eye_patch.ALPHA]=old_mode;assert ext.eye_patch.scene_review(s)==r
    assert sha(fixture)==before
    return {"source_sha256":before,"canonical_review_digest":digest(r),"actual_operator_review":True,"unchanged":True}
if mode=="install":
    out.mkdir(exist_ok=False);assert addon_utils.check(module)==(False,False)
    original=scene_signature();assert bpy.ops.preferences.addon_enable(module=module)=={"FINISHED"}
    ext=importlib.import_module(module);enabled(ext,());assert scene_signature()==original
    assert ext.volume_lock.hp is ext.hair and ext.eye_patch.ordered_cycle is ext.retopo.ordered_cycle and ext.eyelid.audit is ext.retopo.audit
    assert hasattr(bpy.types,"FATEHAIR_PT_mass_first") and hasattr(bpy.types,"FATEEYE_PT_patch_discovery")
    rows=[]
    # Standalone ownership exists independently. Extension must refuse,
    # preserve registration, keep preference false and not adopt it.
    for key in ("VOLUME_LOCK","EYE_PATCH"):
        mod,prop,props=ext._optional[key];mod.register();assert ext._optional_conflict(key)
        expect_operator_refusal("standalone conflict "+key,lambda:toggle(key,True),rows)
        assert key not in ext._optional_registered and not getattr(ext._prefs(),prop) and ext._optional_conflict(key)
        mod.unregister();assert not ext._optional_conflict(key);assert scene_signature()==original
        # An independently registered actual RNA Operator without its panel
        # must also fail closed; Python class names differ from Blender IDs.
        op=mod.CLASSES[0];bpy.utils.register_class(op)
        assert getattr(bpy.types,ext._rna_name(op),None)is op and ext._optional_conflict(key)
        expect_operator_refusal("partial standalone RNA conflict "+key,lambda:toggle(key,True),rows)
        assert op.is_registered and not getattr(ext._prefs(),prop) and key not in ext._optional_registered
        bpy.utils.unregister_class(op);assert not ext._optional_conflict(key);assert scene_signature()==original
    for key in ("VOLUME_LOCK","EYE_PATCH"):assert toggle(key,True)=={"FINISHED"}
    enabled(ext,("VOLUME_LOCK","EYE_PATCH"));assert scene_signature()==original
    expect_operator_refusal("unrelated scene not a wire guide",lambda:bpy.ops.fate_hair_volume.tag_guide(),rows)
    assert scene_signature()==original
    before_keys=set(bpy.context.scene.keys())
    expect_operator_refusal("unrelated scene no explicit eye pair",lambda:bpy.ops.fate_eye_patch.review(),rows)
    # An explicit failed review reads three unset Scene pointers. Blender
    # materializes null IDProperty slots on read. This is not registration
    # or source geometry change. Verify and remove just those newly created
    # null test-only slots, then demand exact unrelated-scene signature.
    sc=bpy.context.scene;null_slots=set(sc.keys())-before_keys
    assert null_slots=={"fate_eye_patch_sclera","fate_eye_patch_iris","fate_eye_patch_frame"}
    assert all(getattr(sc,k) is None for k in null_slots)
    for k in null_slots:del sc[k]
    assert scene_signature()==original
    # Disable only the owned optional tool, then explicitly re-enable it.
    assert toggle("VOLUME_LOCK",False)=={"FINISHED"};enabled(ext,("EYE_PATCH",));assert scene_signature()==original
    assert toggle("VOLUME_LOCK",True)=={"FINISHED"};enabled(ext,("VOLUME_LOCK","EYE_PATCH"));assert scene_signature()==original
    # Actual preference save is isolated from user's environment, then
    # read canonical stand-alone synthetic saved proof without copying it.
    bpy.ops.wm.save_userpref()
    hair=open_existing(ext,hair_path,hair_receipt,"hair",rows,True)
    eye=open_existing(ext,eye_path,eye_receipt,"eye",rows,True)
    enabled(ext,("VOLUME_LOCK","EYE_PATCH"))
    report={"kind":"actual_installed_v07_optional_source_tools","default_optional_off":True,"explicit_enable_disable_unchanged_unrelated_scene":True,"explicit_invalid_eye_review_blender_null_pointer_slots":sorted(null_slots),"unrelated_scene_signature":original,"canonical_helpers_exact":True,"existing_base_tools_remain_registered":True,"standalone_conflicts_preserved":True,"negatives":rows,"hair":hair,"eye":eye,"asset_binaries_packaged":False,"art_accepted":False,"native_signed":False}
    (out/"install-receipt.json").write_text(json.dumps(report,sort_keys=True,indent=2)+"\n");print("FATE_0.7_ACTUAL_INSTALLED_OPTIONAL_PASS")
elif mode=="cold":
    assert addon_utils.check(module)==(True,True)
    ext=importlib.import_module(module);enabled(ext,("VOLUME_LOCK","EYE_PATCH"))
    old=json.loads((out/"install-receipt.json").read_text());hair=open_existing(ext,hair_path,hair_receipt,"hair",[],False);eye=open_existing(ext,eye_path,eye_receipt,"eye",[],False);assert hair==old["hair"] and eye==old["eye"]
    # Actual extension disable/re-enable with persisted explicit preferences
    # must remove only its own registrations. No object/source operations.
    before=scene_signature()
    assert bpy.ops.preferences.addon_disable(module=module)=={"FINISHED"}
    assert not any(c.is_registered for m,_,_ in ext._optional.values() for c in m.CLASSES)
    assert scene_signature()==before
    assert bpy.ops.preferences.addon_enable(module=module)=={"FINISHED"}
    # Blender disables an addon by deleting its preference entry; a later
    # explicit enable then starts with safe optional-off defaults. Persisted
    # preferences are proven separately at this process's cold start.
    prefs=ext._prefs();selection={k for k,(_,prop,_)in ext._optional.items() if getattr(prefs,prop)}
    enabled(ext,selection)
    assert scene_signature()==before
    for key in set(ext._optional)-selection:assert toggle(key,True)=={"FINISHED"}
    enabled(ext,("VOLUME_LOCK","EYE_PATCH"));assert scene_signature()==before;assert ext.eye_patch.scene_review(bpy.context.scene)==json.loads(eye_receipt.read_text())["review"]
    assert sha(eye_path)==eye["source_sha256"] and sha(hair_path)==hair["source_sha256"]
    (out/"cold-receipt.json").write_text(json.dumps({"kind":"actual_installed_v07_optional_cold","explicit_opt_in_restored_on_cold_start":True,"both_exact_reviews_replayed":True,"addon_disable_reenable_no_scene_mutation":True,"addon_reenable_restored_keys":sorted(selection),"both_source_files_unchanged":True,"install_receipt_sha256":sha(out/"install-receipt.json"),"art_accepted":False,"native_signed":False},sort_keys=True,indent=2)+"\n");print("FATE_0.7_ACTUAL_COLD_OPTIONAL_PASS")
else:raise ValueError(mode)
