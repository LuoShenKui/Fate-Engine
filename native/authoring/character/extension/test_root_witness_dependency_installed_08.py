"""Actual v0.8 installed opt-in dependency lifecycle and cold source reviews.
No asset packaged, no geometry generation, isolated local Blender preferences.
"""
import bpy,sys,json,hashlib,addon_utils,importlib,copy
from pathlib import Path
from bpy.props import PointerProperty
args=sys.argv[sys.argv.index("--")+1:];mode=args[0]
box,hair_path,hair_receipt,eye_path,eye_receipt,root_path,root_receipt,root_witness_path,out=map(Path,args[1:])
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
    except ValueError as exc:
        assert part.lower() in str(exc).lower(),(label,str(exc));rows.append({"case":label,"refused":True,"reason":str(exc)});return
    raise AssertionError(label+" unexpectedly accepted")
def enabled(ext,expected):
    assert set(ext._optional_registered)==set(expected)
    assert all(hasattr(bpy.types.Scene,k) for k in ext._scene_props)
    for tool,(mod,prop,props)in ext._optional.items():
        on=tool in expected
        assert getattr(ext._prefs(),prop)==on
        assert all(bool(c.is_registered)==on and (getattr(bpy.types,ext._rna_name(c),None)is c)==on for c in mod.CLASSES)
        assert all(hasattr(bpy.types.Scene,n)==on for n in props)
    if "ROOT_WITNESS"in expected:
        assert ext._optional_registered.index("VOLUME_LOCK")<ext._optional_registered.index("ROOT_WITNESS")
def toggle(k,on):return bpy.ops.fate_authoring.toggle_source_tool(tool=k,enable=on)
def activate(o):
    for q in bpy.context.selected_objects:q.select_set(False)
    o.select_set(True);bpy.context.view_layer.objects.active=o
def actual_fixture(ext,kind,rows,negative=False):
    fixture,expected={"hair":(hair_path,hair_receipt),"eye":(eye_path,eye_receipt),"root":(root_path,root_receipt)}[kind]
    old=json.loads(expected.read_text());before=sha(fixture);assert before==old["blend_sha256"]
    bpy.ops.wm.open_mainfile(filepath=str(fixture.resolve()),use_scripts=False);s=bpy.context.scene
    if kind=="hair":
        o=next(o for o in s.objects if o.get(ext.volume_lock.PREVIEW)==ext.volume_lock.VERSION)
        review=ext.volume_lock.review(s,o);assert review==old["review"]
        activate(o);assert bpy.ops.fate_hair_volume.review()=={"FINISHED"}
    elif kind=="eye":
        review=ext.eye_patch.scene_review(s);assert review==old["review"]
        assert bpy.ops.fate_eye_patch.review()=={"FINISHED"}
    else:
        assert sha(root_witness_path)==old["witness_sha256"]
        guide=s.fate_hair_root_guide;review=ext.root_witness.review(s,guide,ext.root_witness.read_witness(root_witness_path));assert review==old["proof"]
        assert bpy.ops.fate_hair_root.review('EXEC_DEFAULT',filepath=str(root_witness_path.resolve()))=={"FINISHED"}
        if negative:
            before_scene=scene_signature()
            # Existing synthetic source retains its selected scalp triangle
            # and explicit root cursor. Actual capture is a deliberate action.
            assert bpy.context.active_object==s.fate_hair_scalp
            result=out/"installed-explicit-root-witness.json"
            assert bpy.ops.fate_hair_root.capture('EXEC_DEFAULT',filepath=str(result.resolve()))=={"FINISHED"}
            assert result.read_bytes()==root_witness_path.read_bytes()
            same=sha(result)
            expect_op("root witness no overwrite",lambda:bpy.ops.fate_hair_root.capture('EXEC_DEFAULT',filepath=str(result.resolve())),"File exists",rows)
            assert sha(result)==same
            bad=copy.deepcopy(review);bad["explicit_cursor_world_m"][0]=10**500
            malformed=out/"malformed-root-number.json";malformed.write_text(json.dumps(bad))
            expect_op("root witness huge integer file",lambda:bpy.ops.fate_hair_root.review('EXEC_DEFAULT',filepath=str(malformed.resolve())),"oversized numeric token",rows)
            oversized=out/"oversized-root-input.json";oversized.write_bytes(b" "*(ext.root_witness.MAX_WITNESS_BYTES+1))
            expect_op("root witness bounded input",lambda:bpy.ops.fate_hair_root.review('EXEC_DEFAULT',filepath=str(oversized.resolve())),"65536",rows)
            co=guide.data.vertices[-1].co.copy();guide.data.vertices[-1].co.z+=.00001;guide.data.update()
            expect_value("stale packaged root guide",lambda:ext.root_witness.review(s,guide,review),"stale selected root guide",rows)
            guide.data.vertices[-1].co=co;guide.data.update()
            assert ext.root_witness.review(s,guide,review)==review and scene_signature()==before_scene and sha(root_witness_path)==same
    assert sha(fixture)==before
    return {"source_sha256":before,"canonical_review_digest":digest(review),"actual_operator_review":True,"unchanged":True}

if mode=="install":
    out.mkdir(exist_ok=False);assert addon_utils.check(module)==(False,False)
    original=scene_signature();assert bpy.ops.preferences.addon_enable(module=module)=={"FINISHED"}
    ext=importlib.import_module(module);enabled(ext,());assert scene_signature()==original
    assert ext.root_witness.vol is ext.volume_lock and ext.root_witness.hp is ext.hair and ext.volume_lock.hp is ext.hair and ext.eye_patch.ordered_cycle is ext.retopo.ordered_cycle
    assert hasattr(bpy.types,"FATEHAIR_PT_mass_first") and hasattr(bpy.types,"FATEEYE_PT_patch_discovery")
    rows=[]
    expect_op("root requires packaged volume",lambda:toggle("ROOT_WITNESS",True),"Enable packaged VOLUME_LOCK",rows);enabled(ext,());assert scene_signature()==original
    assert toggle("EYE_PATCH",True)=={"FINISHED"};enabled(ext,("EYE_PATCH",));assert scene_signature()==original
    assert toggle("VOLUME_LOCK",True)=={"FINISHED"};enabled(ext,("VOLUME_LOCK","EYE_PATCH"));assert scene_signature()==original
    rw=ext.root_witness
    # Actual independent registration and actual RNA-only registration are
    # both conflicts, not implicit ownership. Their prerequisite cannot be
    # turned off from this extension while they are active.
    rw.register();assert ext._optional_conflict("ROOT_WITNESS")
    expect_op("standalone root conflict",lambda:toggle("ROOT_WITNESS",True),"Disable standalone ROOT_WITNESS",rows)
    expect_op("foreign root retains packaged volume dependency",lambda:toggle("VOLUME_LOCK",False),"Disable ROOT_WITNESS",rows)
    assert all(c.is_registered for c in rw.CLASSES) and not ext._prefs().enable_root_witness and ext._prefs().enable_volume_lock
    rw.unregister();assert not ext._optional_conflict("ROOT_WITNESS");enabled(ext,("VOLUME_LOCK","EYE_PATCH"));assert scene_signature()==original
    op=rw.CLASSES[0];bpy.utils.register_class(op)
    assert getattr(bpy.types,ext._rna_name(op),None)is op
    expect_op("partial standalone root RNA conflict",lambda:toggle("ROOT_WITNESS",True),"Disable standalone ROOT_WITNESS",rows)
    expect_op("partial foreign root retains dependency",lambda:toggle("VOLUME_LOCK",False),"Disable ROOT_WITNESS",rows)
    assert op.is_registered and not ext._prefs().enable_root_witness and ext._prefs().enable_volume_lock
    bpy.utils.unregister_class(op);assert not ext._optional_conflict("ROOT_WITNESS");enabled(ext,("VOLUME_LOCK","EYE_PATCH"));assert scene_signature()==original
    # Deliberately inject a failure after creating real own RNA, rather than
    # testing a mock registration state. Cleanup must affect only own partial
    # class/prop; independently enabled canonical parent/eye remain intact.
    original_register=rw.register
    def partial_failure():
        bpy.utils.register_class(rw.CLASSES[0])
        bpy.types.Scene.fate_hair_root_guide=PointerProperty(type=bpy.types.Object)
        raise RuntimeError("Synthetic interrupted own root registration")
    rw.register=partial_failure
    try:
        expect_op("actual partial own root registration rollback",lambda:toggle("ROOT_WITNESS",True),"interrupted own root",rows)
    finally:rw.register=original_register
    enabled(ext,("VOLUME_LOCK","EYE_PATCH"));assert scene_signature()==original
    assert toggle("ROOT_WITNESS",True)=={"FINISHED"};enabled(ext,("VOLUME_LOCK","ROOT_WITNESS","EYE_PATCH"));assert scene_signature()==original
    expect_op("owned root blocks parent disable",lambda:toggle("VOLUME_LOCK",False),"Disable ROOT_WITNESS",rows)
    enabled(ext,("VOLUME_LOCK","ROOT_WITNESS","EYE_PATCH"));assert scene_signature()==original
    assert toggle("ROOT_WITNESS",False)=={"FINISHED"};enabled(ext,("VOLUME_LOCK","EYE_PATCH"))
    assert toggle("VOLUME_LOCK",False)=={"FINISHED"};enabled(ext,("EYE_PATCH",));assert scene_signature()==original
    assert toggle("VOLUME_LOCK",True)=={"FINISHED"};assert toggle("ROOT_WITNESS",True)=={"FINISHED"}
    enabled(ext,("VOLUME_LOCK","ROOT_WITNESS","EYE_PATCH"));assert scene_signature()==original
    bpy.ops.wm.save_userpref()
    hair=actual_fixture(ext,"hair",rows);eye=actual_fixture(ext,"eye",rows);root=actual_fixture(ext,"root",rows,True)
    report={"kind":"actual_installed_v08_root_witness_dependency","default_all_optional_off":True,"dependency_explicit":True,"full_partial_standalone_owners_preserved":True,"actual_partial_registration_rollback":True,"unrelated_scene_unchanged":True,"unrelated_scene_signature":original,"canonical_helpers_exact":True,"old_eye_and_volume_review_preserved":True,"actual_root_capture_bytes_equal":True,"negatives":rows,"hair":hair,"eye":eye,"root":root,"asset_binaries_packaged":False,"art_accepted":False,"native_signed":False}
    (out/"install-receipt.json").write_text(json.dumps(report,sort_keys=True,indent=2)+"\n");print("FATE_0.8_ACTUAL_DEPENDENCY_INSTALL_PASS")
elif mode=="cold":
    assert addon_utils.check(module)==(True,True);ext=importlib.import_module(module);enabled(ext,("VOLUME_LOCK","ROOT_WITNESS","EYE_PATCH"))
    old=json.loads((out/"install-receipt.json").read_text())
    for k in ("hair","eye","root"):assert actual_fixture(ext,k,[])==old[k]
    before=scene_signature();order=[]
    a,b=ext.root_witness.unregister,ext.volume_lock.unregister
    def wrap(k,f):
        def fn():order.append(k);return f()
        return fn
    ext.root_witness.unregister=wrap("ROOT_WITNESS",a);ext.volume_lock.unregister=wrap("VOLUME_LOCK",b)
    try:assert bpy.ops.preferences.addon_disable(module=module)=={"FINISHED"}
    finally:ext.root_witness.unregister=a;ext.volume_lock.unregister=b
    assert order==["ROOT_WITNESS","VOLUME_LOCK"]
    assert not any(c.is_registered for mod,_,_ in ext._optional.values()for c in mod.CLASSES)
    assert scene_signature()==before
    assert bpy.ops.preferences.addon_enable(module=module)=={"FINISHED"}
    prefs=ext._prefs();selection={k for k,(_,prop,_)in ext._optional.items() if getattr(prefs,prop)}
    enabled(ext,selection);assert scene_signature()==before
    for k in ("VOLUME_LOCK","ROOT_WITNESS","EYE_PATCH"):
        if k not in selection:assert toggle(k,True)=={"FINISHED"}
    enabled(ext,("VOLUME_LOCK","ROOT_WITNESS","EYE_PATCH"));assert scene_signature()==before
    assert actual_fixture(ext,"root",[])==old["root"]
    (out/"cold-receipt.json").write_text(json.dumps({"kind":"actual_v08_root_witness_dependency_cold","explicit_saved_dependency_restored":True,"all_three_exact_reviews_replayed":True,"reverse_unload_order":order,"addon_reenable_restored_keys":sorted(selection),"addon_lifecycle_scene_unchanged":True,"install_receipt_sha256":sha(out/"install-receipt.json"),"art_accepted":False,"native_signed":False},sort_keys=True,indent=2)+"\n");print("FATE_0.8_ACTUAL_DEPENDENCY_COLD_PASS")
elif mode=="invalid-save":
    # Separate isolated local Blender config. Simulate a manually corrupted
    # saved setting, not a normal UI path; do not execute any source operator.
    out.mkdir(exist_ok=False);assert addon_utils.check(module)==(False,False)
    before=scene_signature();assert bpy.ops.preferences.addon_enable(module=module)=={"FINISHED"}
    ext=importlib.import_module(module);enabled(ext,());ext._prefs().enable_root_witness=True
    assert not ext._prefs().enable_volume_lock and not ext._optional_registered and scene_signature()==before
    bpy.ops.wm.save_userpref();prefs=Path(bpy.utils.user_resource("CONFIG"))/"userpref.blend"
    (out/"malformed-preference-receipt.json").write_text(json.dumps({"scene_signature":before,"prefs_sha256":sha(prefs),"root_saved_true":True,"volume_saved_false":True},indent=2)+"\n")
    print("FATE_0.8_ACTUAL_INCONSISTENT_PREF_SAVED")
elif mode=="invalid-cold":
    # Blender startup may retain a disabled saved module entry in memory;
    # the required condition is no partial active base or optional classes,
    # no prerequisite activation, no implicit preference file rewrite.
    old=json.loads((out/"malformed-preference-receipt.json").read_text());ext=importlib.import_module(module)
    assert not addon_utils.check(module)[1]
    assert not ext._optional_registered and not ext._registered and not ext._wrapper_registered
    assert not any(hasattr(bpy.types.Scene,k) for k in ext._scene_props)
    assert not any(c.is_registered or hasattr(bpy.types,ext._rna_name(c)) for mod,_,_ in ext._optional.values()for c in mod.CLASSES)
    assert not any(getattr(c,"is_registered",False) for mod in ext._modules for c in ext._classes(mod))
    assert not any(getattr(c,"is_registered",False) for c in ext._wrapper_classes)
    assert scene_signature()==old["scene_signature"]
    prefs=Path(bpy.utils.user_resource("CONFIG"))/"userpref.blend";assert sha(prefs)==old["prefs_sha256"]
    # Explicit activation fails again if Blender retains inconsistent
    # stored choice; startup failure is checked separately by its log.
    (out/"invalid-cold-receipt.json").write_text(json.dumps({"kind":"actual_v08_inconsistent_saved_dependency_fail_closed","no_partial_registrations":True,"dependency_not_auto_enabled":True,"unrelated_scene_unchanged":True,"saved_preferences_file_unchanged":True,"prefs_sha256":sha(prefs)},sort_keys=True,indent=2)+"\n");print("FATE_0.8_ACTUAL_INCONSISTENT_PREF_COLD_REFUSED")
else:raise ValueError(mode)
