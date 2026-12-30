"""Actual existing Studio registration/review witness test.
Portable synthetic guide pixels only; actual original private validation is separate."""
import bpy,sys,json,hashlib,math
from pathlib import Path
from mathutils import Vector
module_dir,studio_dir,mode,out,*args=sys.argv[sys.argv.index("--")+1:]
module_dir,studio_dir,out=map(Path,(module_dir,studio_dir,out))
sys.path.insert(0,str(studio_dir));sys.path.insert(0,str(module_dir))
import reference_registration_review as rr
st=rr.setup_module()
def refuse(name,fn,part,neg):
    try:fn()
    except ValueError as e:assert part.lower()in str(e).lower(),(name,str(e));neg[name]=str(e);return
    raise AssertionError(name+" unexpectedly accepted")
if mode=="synthetic":
    out.mkdir(exist_ok=False);gdir=out/"guides";gdir.mkdir()
    # Existing Studio source / cameras; do not generate new head geometry.
    s=bpy.context.scene;cfg=s.fate_art_studio
    assert bpy.ops.fate_art.setup()=={"FINISHED"};bpy.context.view_layer.update()
    rows={}
    for i,v in enumerate(rr.VIEWS):
        # 64px actual original synthetic local file; the visible anchor pair
        # is deliberately different for each view.
        image=bpy.data.images.new("Synthetic Calibration Guide "+v,width=64,height=64)
        pixels=[]
        for y in range(64):
            for x in range(64):
                c=.8 if (x%8 or y%8) else .3
                pixels += [c,.65+.04*i,.55,1.]
        image.pixels=pixels;image.filepath_raw=str(gdir/(v+".png"));image.file_format="PNG";image.save();bpy.data.images.remove(image)
        p=gdir/(v+".png")
        rows[v]={"image":"guides/"+v+".png","sha256":rr.sha(p),"size":[64,64],"crown_px":[30-i,9+i],"menton_px":[31+i,51-i]}
    manifest=out/"synthetic-registration.json";rr.new_json(manifest,{"version":1,"anchor_meaning":"visible_outer_hair_crown","views":rows})
    r=rr.registration(st,s,manifest,True)
    assert rr.validate_registration(st,s,manifest,r)
    neg={}
    # Actual camera/guide changes via existing Studio recalibrate, then stale refusal.
    m=st.owned("FATE_LM_Menton");before=m.location.copy();m.location.z-=.012;bpy.context.view_layer.update()
    assert bpy.ops.fate_art.calibrate()=={"FINISHED"};bpy.context.view_layer.update()
    refuse("existing_studio_drift",lambda:rr.validate_registration(st,s,manifest,r),"stale or misaligned",neg)
    refreshed=rr.registration(st,s,manifest,True);assert rr.validate_registration(st,s,manifest,refreshed)
    m.location=before;bpy.context.view_layer.update();assert bpy.ops.fate_art.calibrate()=={"FINISHED"}
    r=rr.registration(st,s,manifest,True)
    g=st.owned(st.reference_name("front"));origin=g.location.copy();g.location.x+=.01;bpy.context.view_layer.update()
    refuse("guide_manual_transform",lambda:rr.validate_registration(st,s,manifest,r),"stale or misaligned",neg)
    g.location=origin;bpy.context.view_layer.update()
    cam=st.owned(st.camera_name("quarter"));old=cam.data.ortho_scale;cam.data.ortho_scale*=1.1
    refuse("camera_changed",lambda:rr.validate_registration(st,s,manifest,r),"camera changed",neg);cam.data.ortho_scale=old
    g.hide_render=False
    refuse("guide_visible_render",lambda:rr.validate_registration(st,s,manifest,r),"render-hidden",neg);g.hide_render=True
    path=gdir/"front.png";bytes0=path.read_bytes();path.write_bytes(bytes0+b"stale-test")
    refuse("private_file_changed",lambda:rr.validate_registration(st,s,manifest,r),"bytes changed",neg);path.write_bytes(bytes0)
    assert rr.validate_registration(st,s,manifest,r)
    # Existing sample contains exact two synthetic meshes; no new model.
    source_names=[o.name for o in s.objects if o.type=="MESH"and o.get("fate_art_staged")]
    assert len(source_names)==2,source_names
    selection={"head_objects":[source_names[0]],"hair_objects":[source_names[1]]}
    w=rr.volume_witness(s,selection)
    refuse("duplicate_selected_mesh",lambda:rr.volume_witness(s,{"head_objects":[source_names[0]],"hair_objects":[source_names[0]]}),"distinct",neg)
    o=s.objects[source_names[0]];o.hide_set(True)
    refuse("hidden_selected_mesh",lambda:rr.volume_witness(s,selection),"visible",neg);o.hide_set(False);bpy.context.view_layer.update()
    assert rr.volume_witness(s,selection)==w
    # Save portable external synthetic guide paths relative to .blend location.
    # During saving Blender's path remap can otherwise rewrite relative
    # paths from old input source dir, so explicitly set after location set.
    target=out/"Fate-guide-registration-synthetic.blend";cfg.template_path="";cfg.reference_path="";cfg.destination=""
    bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True)
    for v in rr.VIEWS:
        g=st.owned(st.reference_name(v));g.data.filepath="//guides/"+v+".png"
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True,relative_remap=False)
    r["saved_source_sha256"]=rr.sha(target);rr.new_json(out/"registration-receipt.json",r)
    rr.new_json(out/"selection.json",selection)
    rr.new_json(out/"test-receipt.json",{"source_sha256":rr.sha(target),"negative":neg,"selected_volume_witness":w,"synthetic_pixels_only":True,"artist_acceptance":False})
elif mode=="reopen":
    p=out/"Fate-guide-registration-synthetic.blend";before=rr.sha(p);saved=json.loads((out/"registration-receipt.json").read_text());assert saved["saved_source_sha256"]==before
    bpy.ops.wm.open_mainfile(filepath=str(p),use_scripts=False);s=bpy.context.scene
    val=rr.validate_registration(st,s,out/"synthetic-registration.json",saved)
    w=rr.volume_witness(s,json.loads((out/"selection.json").read_text()))
    assert w==json.loads((out/"test-receipt.json").read_text())["selected_volume_witness"]and rr.sha(p)==before
    rr.new_json(out/"cold-reopen-receipt.json",{"exact_guide_calibration":True,"source_unchanged":True,"source_sha256":before,"selected_source_witness_exact":True,"reference_images_external":True,"artist_acceptance":False})
elif mode=="original":
    # Existing original private calibrated scene from actual drift test.
    manifest,selection=map(Path,args);out.mkdir(exist_ok=False);s=bpy.context.scene
    r=rr.registration(st,s,manifest,True);current=rr.validate_registration(st,s,manifest,r)
    names=json.loads(selection.read_text());w=rr.volume_witness(s,names)
    # Test actual marker drift against helper, explicit reapply, restore.
    neg={};m=st.owned("FATE_LM_Menton");old=m.location.copy();m.location.z-=.012;bpy.context.view_layer.update();assert bpy.ops.fate_art.calibrate()=={"FINISHED"}
    refuse("original_stale_anchor",lambda:rr.validate_registration(st,s,manifest,r),"stale or misaligned",neg)
    fixed=rr.registration(st,s,manifest,True);assert rr.validate_registration(st,s,manifest,fixed)
    m.location=old;bpy.context.view_layer.update();assert bpy.ops.fate_art.calibrate()=={"FINISHED"}
    r=rr.registration(st,s,manifest,True);assert rr.volume_witness(s,names)==w
    target=out/"private-calibrated-source.blend";oldhash=rr.sha(Path(bpy.data.filepath));src=Path(bpy.data.filepath)
    bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True)
    r["saved_source_sha256"]=rr.sha(target);rr.new_json(out/"private-registration-receipt.json",r)
    rr.new_json(out/"private-original-helper-proof.json",{"original_source_sha256":oldhash,"original_source_unchanged":rr.sha(src)==oldhash,"private_new_source_sha256":rr.sha(target),"negative":neg,"selected_volume_witness":w,"actual_reapply_exact":True,"artist_acceptance":False})
elif mode=="render-original":
    manifest,registration,selection=map(Path,args)
    r=json.loads(registration.read_text());sel=json.loads(selection.read_text())
    result=rr.review(st,bpy.context.scene,manifest,r,sel,out)
    assert len(result["frames"])==6 and result["source_geometry_unchanged"] and not result["artist_acceptance"]
else:raise ValueError(mode)
