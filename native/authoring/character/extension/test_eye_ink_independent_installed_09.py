"""Actual v0.9 independent EyeInk opt-in installed lifecycle and cold proof.
Prior actual hardened synthetic source fixtures only, no character assets.
"""
import bpy,sys,json,hashlib,addon_utils,importlib
from pathlib import Path
from bpy.props import PointerProperty
args=sys.argv[sys.argv.index("--")+1:];mode=args[0]
box,hair_path,hair_receipt,eye_path,eye_receipt,root_path,root_receipt,root_witness_path,ink_path,ink_receipt,ink_witness_path,out=map(Path,args[1:])
module="bl_ext.fate_local.fate_authoring"
assert Path(bpy.utils.user_resource("CONFIG")).resolve().is_relative_to(box.resolve())
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def digest(v):return hashlib.sha256(json.dumps(v,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def scene_signature():
    s=bpy.context.scene
    return digest({"scene":s.name,"scene_custom_keys":sorted(s.keys()),"collections":[(c.name,sorted(o.name for o in c.objects))for c in bpy.data.collections],"camera":s.camera.name if s.camera else None,"world":s.world.name if s.world else None,"active":bpy.context.view_layer.objects.active.name if bpy.context.view_layer.objects.active else None,"objects":[{"name":o.name,"type":o.type,"matrix":[list(x)for x in o.matrix_world],"selected":o.select_get(),"custom":sorted(o.keys()),"materials":[m.name if m else None for m in o.data.materials]if o.type=="MESH"else [],"verts":[list(v.co)for v in o.data.vertices]if o.type=="MESH"else [],"faces":[list(f.vertices)for f in o.data.polygons]if o.type=="MESH"else [],"uv":{a.name:[list(q.uv)for q in a.data]for a in o.data.uv_layers}if o.type=="MESH"else {}}for o in sorted(s.objects,key=lambda q:q.name)]})
def expect_op(label,fn,part,rows):
    try:ret=fn()
    except RuntimeError as exc:
        assert part.lower() in str(exc).lower(),(label,str(exc));rows.append({"case":label,"refused":True,"reason":str(exc)});return
    assert ret=={"CANCELLED"},(label,ret);rows.append({"case":label,"refused":True,"expected_reason":part})
def expect_value(label,fn,part,rows):
    try:fn()
    except (ValueError,RuntimeError)as exc:
        assert part.lower() in str(exc).lower(),(label,str(exc));rows.append({"case":label,"refused":True,"reason":str(exc)});return
    raise AssertionError(label+" unexpectedly accepted")
def enabled(ext,expected):
    assert set(ext._optional_registered)==set(expected)
    assert all(hasattr(bpy.types.Scene,k) for k in ext._scene_props)
    for tool,(mod,prop,props)in ext._optional.items():
        on=tool in expected
        assert getattr(ext._prefs(),prop)==on
        assert all(bool(c.is_registered)==on and (ext._rna_owner(c)is c)==on for c in mod.CLASSES),(tool,[c.__name__ for c in mod.CLASSES if bool(c.is_registered)!=on or (ext._rna_owner(c)is c)!=on])
        assert all(hasattr(bpy.types.Scene,n)==on for n in props)
    if "ROOT_WITNESS"in expected:assert ext._optional_registered.index("VOLUME_LOCK")<ext._optional_registered.index("ROOT_WITNESS")
def toggle(k,on):return bpy.ops.fate_authoring.toggle_source_tool(tool=k,enable=on)
def activate(o):
    for q in bpy.context.selected_objects:q.select_set(False)
    o.select_set(True);bpy.context.view_layer.objects.active=o
def actual_fixture(ext,kind,rows,negative=False):
    fixture,receipt={"hair":(hair_path,hair_receipt),"eye":(eye_path,eye_receipt),"root":(root_path,root_receipt),"ink":(ink_path,ink_receipt)}[kind]
    old=json.loads(receipt.read_text());before=sha(fixture)
    expected=old["source_sha256"]if kind=="ink"else old["blend_sha256"];assert before==expected
    bpy.ops.wm.open_mainfile(filepath=str(fixture.resolve()),use_scripts=False);s=bpy.context.scene
    if kind=="hair":
        o=next(o for o in s.objects if o.get(ext.volume_lock.PREVIEW)==ext.volume_lock.VERSION);review=ext.volume_lock.review(s,o);assert review==old["review"];activate(o);assert bpy.ops.fate_hair_volume.review()=={"FINISHED"}
    elif kind=="eye":
        review=ext.eye_patch.scene_review(s);assert review==old["review"];assert bpy.ops.fate_eye_patch.review()=={"FINISHED"}
    elif kind=="root":
        assert sha(root_witness_path)==old["witness_sha256"]
        review=ext.root_witness.review(s,s.fate_hair_root_guide,ext.root_witness.read_witness(root_witness_path));assert review==old["proof"];assert bpy.ops.fate_hair_root.review('EXEC_DEFAULT',filepath=str(root_witness_path.resolve()))=={"FINISHED"}
    else:
        # Actual independent EyeInk review while EyePatch optional RNA OFF.
        assert "EYE_PATCH" not in ext._optional_registered and not hasattr(bpy.types.Scene,"fate_eye_patch_sclera")
        assert not any(c.is_registered for c in ext.eye_patch.CLASSES)
        I=ext.eye_ink;settings=s.fate_eye_ink_attach
        assert settings.skin and settings.strip and sha(ink_witness_path)==old["saved_witness_sha256"]
        assert Path(bpy.path.abspath(settings.path)).resolve()==ink_witness_path.resolve() and settings.expected_sha==old["saved_witness_sha256"]
        before_scene=scene_signature();before_sources=(I.snapshot(settings.skin),I.snapshot(settings.strip,True))
        record=I.path_read(ink_witness_path,settings.expected_sha);V,review=I.require_review(settings.skin,settings.strip,record)
        assert review==old["positive_neutral_proof"] and review["actual_authored_strip"]["geometry_pass"] and review["actual_reconstructed_preview"]["geometry_pass"]
        assert bpy.ops.fate_eyeink.review()=={"FINISHED"}
        prior_path=settings.path;prior_sha=settings.expected_sha
        if negative:
            result=out/"installed-explicit-eye-ink.json";settings.path=str(result.resolve())
            assert bpy.ops.fate_eyeink.export()=={"FINISHED"} and result.read_bytes()==ink_witness_path.read_bytes();same=sha(result)
            expect_op("EyeInk exact saved output no overwrite",lambda:bpy.ops.fate_eyeink.export(),"File exists",rows);assert sha(result)==same
            settings.path=prior_path;settings.expected_sha="0"*64
            expect_op("EyeInk wrong exact witness SHA",lambda:bpy.ops.fate_eyeink.review(),"Exact saved witness SHA differs",rows)
            malformed=out/"malformed-eye-ink-witness.json";malformed.write_bytes(b" "*(I.MAX_BYTES+1));settings.path=str(malformed.resolve());settings.expected_sha=sha(malformed)
            expect_op("EyeInk bounded witness input",lambda:bpy.ops.fate_eyeink.review(),"byte limit",rows)
            settings.path=prior_path;settings.expected_sha=prior_sha
            co=settings.strip.data.vertices[0].co.copy();settings.strip.data.vertices[0].co.x+=.000001;settings.strip.data.update()
            expect_value("EyeInk stale actual authored strip",lambda:I.require_review(settings.skin,settings.strip,record),"Tampered source face/corner",rows)
            settings.strip.data.vertices[0].co=co;settings.strip.data.update()
            assert I.require_review(settings.skin,settings.strip,record)[1]==review
            assert bpy.ops.fate_eyeink.review()=={"FINISHED"}
        assert scene_signature()==before_scene and (I.snapshot(settings.skin),I.snapshot(settings.strip,True))==before_sources
        assert sha(ink_witness_path)==prior_sha
    assert sha(fixture)==before
    return {"source_sha256":before,"canonical_review_digest":digest(review),"actual_operator_review":True,"unchanged":True}

if mode=="install":
    out.mkdir(exist_ok=False);assert addon_utils.check(module)==(False,False)
    original=scene_signature();assert bpy.ops.preferences.addon_enable(module=module)=={"FINISHED"}
    ext=importlib.import_module(module);enabled(ext,());assert scene_signature()==original
    I=ext.eye_ink
    assert I.retopo is ext.retopo and I.eyelid is ext.eyelid and I.ep is ext.eye_patch and I.need is ext.retopo.need and I.edge is ext.retopo.edge and I.canonical is ext.retopo.canonical
    assert "EYE_INK" not in ext._optional_dependencies
    rows=[]
    # Original v0.8 prerequisite unchanged, no EyePatch registration needed.
    expect_op("existing root dependency still explicit",lambda:toggle("ROOT_WITNESS",True),"Enable packaged VOLUME_LOCK",rows)
    enabled(ext,());assert scene_signature()==original
    # Independent full standalone and actual partial class conflicts,
    # including PropertyGroup and operator RNA, remain foreign-owned.
    I.register();assert ext._optional_conflict("EYE_INK")
    expect_op("standalone EyeInk conflict",lambda:toggle("EYE_INK",True),"Disable standalone EYE_INK",rows)
    assert all(c.is_registered for c in I.CLASSES)and hasattr(bpy.types.Scene,"fate_eye_ink_attach")and not ext._prefs().enable_eye_ink
    I.unregister();enabled(ext,());assert scene_signature()==original
    for c,label in ((I.CLASSES[0],"propertygroup"),(I.CLASSES[1],"operator")):
        bpy.utils.register_class(c);assert ext._rna_owner(c)is c and ext._optional_conflict("EYE_INK")
        expect_op("partial standalone EyeInk "+label+" conflict",lambda:toggle("EYE_INK",True),"Disable standalone EYE_INK",rows)
        assert c.is_registered and not ext._prefs().enable_eye_ink and "EYE_INK" not in ext._optional_registered
        bpy.utils.unregister_class(c);enabled(ext,());assert scene_signature()==original
    # Unrelated prior optional volume/root stay enabled during forced actual
    # partial registration cleanup of our own property group/operator/prop.
    assert toggle("VOLUME_LOCK",True)=={"FINISHED"};assert toggle("ROOT_WITNESS",True)=={"FINISHED"};enabled(ext,("VOLUME_LOCK","ROOT_WITNESS"))
    orig=I.register
    def partial_failure():
        bpy.utils.register_class(I.CLASSES[0]);bpy.utils.register_class(I.CLASSES[1])
        bpy.types.Scene.fate_eye_ink_attach=PointerProperty(type=I.InkSettings)
        raise RuntimeError("Synthetic interrupted own EyeInk registration")
    I.register=partial_failure
    try:expect_op("actual partial EyeInk registration rollback",lambda:toggle("EYE_INK",True),"interrupted own EyeInk",rows)
    finally:I.register=orig
    enabled(ext,("VOLUME_LOCK","ROOT_WITNESS"));assert scene_signature()==original
    assert toggle("EYE_INK",True)=={"FINISHED"};enabled(ext,("VOLUME_LOCK","ROOT_WITNESS","EYE_INK"));assert scene_signature()==original
    # Enabling/disabling the independent EyePatch is unrelated and must not
    # remove EyeInk; review actual old EyePatch fixture once enabled later.
    assert toggle("EYE_PATCH",True)=={"FINISHED"};enabled(ext,tuple(ext._optional));assert scene_signature()==original
    assert toggle("EYE_PATCH",False)=={"FINISHED"};enabled(ext,("VOLUME_LOCK","ROOT_WITNESS","EYE_INK"));assert scene_signature()==original
    assert toggle("EYE_INK",False)=={"FINISHED"};enabled(ext,("VOLUME_LOCK","ROOT_WITNESS"));assert scene_signature()==original
    assert toggle("EYE_INK",True)=={"FINISHED"};enabled(ext,("VOLUME_LOCK","ROOT_WITNESS","EYE_INK"));assert scene_signature()==original
    expect_op("existing owned root blocks volume disable",lambda:toggle("VOLUME_LOCK",False),"Disable ROOT_WITNESS",rows);assert scene_signature()==original
    bpy.ops.wm.save_userpref()
    hair=actual_fixture(ext,"hair",rows);root=actual_fixture(ext,"root",rows)
    assert toggle("EYE_PATCH",True)=={"FINISHED"};eye=actual_fixture(ext,"eye",rows);assert toggle("EYE_PATCH",False)=={"FINISHED"}
    ink=actual_fixture(ext,"ink",rows,True);enabled(ext,("VOLUME_LOCK","ROOT_WITNESS","EYE_INK"))
    (out/"install-receipt.json").write_text(json.dumps({"kind":"actual_installed_v09_independent_eye_ink","default_all_optional_off":True,"eye_ink_no_optional_eye_patch_dependency":True,"actual_full_partial_standalone_owners_preserved":True,"actual_partial_own_registration_rollback":True,"unrelated_scene_unchanged":True,"unrelated_scene_signature":original,"exact_packaged_helpers":True,"actual_eye_ink_raw_preview_review_while_eye_patch_off":True,"actual_export_same_bytes":True,"negatives":rows,"hair":hair,"eye":eye,"root":root,"ink":ink,"asset_binaries_packaged":False,"art_accepted":False,"native_signed":False},sort_keys=True,indent=2)+"\n");print("FATE_0.9_ACTUAL_INDEPENDENT_EYE_INK_INSTALL_PASS")
elif mode=="cold":
    assert addon_utils.check(module)==(True,True);ext=importlib.import_module(module);enabled(ext,("VOLUME_LOCK","ROOT_WITNESS","EYE_INK"))
    old=json.loads((out/"install-receipt.json").read_text())
    for k in ("hair","root","ink"):assert actual_fixture(ext,k,[])==old[k]
    before=scene_signature();order=[]
    names=("EYE_INK","ROOT_WITNESS","VOLUME_LOCK")
    originals={k:ext._optional[k][0].unregister for k in names}
    def wrap(k,f):
        def fn():order.append(k);return f()
        return fn
    for k,f in originals.items():ext._optional[k][0].unregister=wrap(k,f)
    try:assert bpy.ops.preferences.addon_disable(module=module)=={"FINISHED"}
    finally:
        for k,f in originals.items():ext._optional[k][0].unregister=f
    assert order==list(names)
    assert not any(c.is_registered for mod,_,_ in ext._optional.values()for c in mod.CLASSES)
    assert scene_signature()==before
    assert bpy.ops.preferences.addon_enable(module=module)=={"FINISHED"}
    prefs=ext._prefs();selection={k for k,(_,prop,_)in ext._optional.items()if getattr(prefs,prop)}
    enabled(ext,selection);assert scene_signature()==before
    # Blender re-enabling after a deleted pref entry defaults OFF. Only open
    # the EyeInk companion now; no EyePatch or closed-volume parent required.
    for k in ("ROOT_WITNESS","VOLUME_LOCK","EYE_PATCH"):
        if k in ext._optional_registered:assert toggle(k,False)=={"FINISHED"}
    if "EYE_INK" not in ext._optional_registered:assert toggle("EYE_INK",True)=={"FINISHED"}
    enabled(ext,("EYE_INK",));assert scene_signature()==before and actual_fixture(ext,"ink",[])==old["ink"]
    (out/"cold-receipt.json").write_text(json.dumps({"kind":"actual_v09_independent_eye_ink_cold","explicit_saved_eye_ink_on_eye_patch_off_restored":True,"actual_existing_root_and_volume_reviews_replayed":True,"actual_eye_ink_exact_replayed":True,"reverse_unload_order":order,"addon_reenable_restored_keys":sorted(selection),"addon_lifecycle_scene_unchanged":True,"independent_eye_ink_only_reenabled":True,"install_receipt_sha256":sha(out/"install-receipt.json"),"art_accepted":False,"native_signed":False},sort_keys=True,indent=2)+"\n");print("FATE_0.9_ACTUAL_INDEPENDENT_EYE_INK_COLD_PASS")
else:raise ValueError(mode)
