"""Prepare a PRIVATE manual artist workfile using the existing calibrated Studio.
No generated geometry, no replacement/signed/native source, no public private reference.
The selected baseline is comparison-only, hidden, and explicitly refused by Studio stage.
"""
import bpy,sys,json,hashlib,shutil
from pathlib import Path
from mathutils import Vector
COLS=(
 ("01_ARTIST_Head_Neck_Primary_Sculpt","EMPTY: author coherent original skull/face/neck anatomical mass. Human art milestone 1."),
 ("02_ARTIST_Hair_Primary_Sculpt","EMPTY: author one continuous scalp/temple/nape/hem primary mass. Human art milestone 2."),
 ("03_ARTIST_Eye_Lid_Lip_Details","EMPTY: independent artist anatomy details only after primary volumes accepted."),
 ("04_ARTIST_Retopo_Review","EMPTY: original artist editable retopo against approved sculpt. Existing Studio retopo draft/snapshot may also be used."),
 ("05_ARTIST_Hair_Secondary_Accents","EMPTY: only after coherent hair primary mass is artist-approved. Existing Hair Plates are secondary."),
 ("06_ARTIST_Approved_Neutral_Source","EMPTY: explicit reviewed geometry roles and actual shape targets only after visual acceptance.")
)
COMPARATOR="00_REJECTED_Original_Comparison_ONLY"
TAG="fate_comparison_only_never_stage"
def need(a,text):
    if not a:raise ValueError(text)
def raw_digest(o,rr):
    m=o.data;doc={"vertices":[list(x.co)for x in m.vertices],"faces":[list(p.vertices)for p in m.polygons],
      "shape_keys":{k.name:[list(x.co)for x in k.data]for k in m.shape_keys.key_blocks}if m.shape_keys else{},
      "mesh_groups":[{"name":g.name,"rows":[[v.index,float(a.weight)]for v in m.vertices for a in v.groups if a.group==g.index]}for g in o.vertex_groups],
      "uv":[[l.name,[list(x.uv)for x in l.data]]for l in m.uv_layers]}
    return rr.digest(doc)
def make_collection(scene,name,desc):
    need(name not in bpy.data.collections,"Artist/comparator collection name collision: "+name)
    c=bpy.data.collections.new(name);scene.collection.children.link(c);c["fate_artist_workflow_note"]=desc
    return c
def artist_prepare(st,rr,scene,manifest,registration,selection,out):
    source=Path(bpy.data.filepath).resolve();need(source.is_file(),"Saved calibrated original source required")
    before=rr.sha(source)
    reg=json.loads(Path(registration).read_text());need(reg.get("saved_source_sha256")==before,"Exact prior calibrated source SHA required")
    rr.validate_registration(st,scene,manifest,reg)
    chosen=json.loads(Path(selection).read_text());witness=rr.volume_witness(scene,chosen)
    chosen_names=chosen["head_objects"]+chosen["hair_objects"]
    # Actual comparator excluding only the current owned Studio helper
    # objects. Reject pre-existing artist work rather than swallowing it.
    baseline=[o for o in scene.objects if not o.get(st.MARKER)]
    need(all(scene.objects.get(n) in baseline for n in chosen_names),"Explicit comparator inventory invalid")
    need(not any(o.get(TAG)for o in baseline)and not any(c.name.startswith(("01_ARTIST_","02_ARTIST_","03_ARTIST_","04_ARTIST_","05_ARTIST_","06_ARTIST_"))for c in scene.collection.children),"New artist work already exists; do not overwrite it")
    baseline_digests={o.name:raw_digest(o,rr)for o in baseline if o.type=="MESH"}
    out=Path(out).resolve();need(out.parent.is_dir()and not out.exists(),"Choose new absent private artist folder")
    out.mkdir();gpath=out/"guides";gpath.mkdir()
    # Copy only three explicitly registered external guides, bytes unchanged.
    doc,prior_manifest_sha=rr.load_manifest(manifest)
    for v,row in doc["views"].items():
        imp=Path(row["image"]);dst=gpath/(v+imp.suffix.lower());shutil.copyfile(imp,dst)
        need(rr.sha(dst)==row["sha256"],"Guide byte copy changed")
        row["image"]="guides/"+dst.name
    local_manifest=out/"private-registration.json";rr.new_json(local_manifest,doc)
    new_reg=rr.registration(st,scene,local_manifest,True)
    # Actual source comparison exact before disabling it; no new geometry.
    need(rr.volume_witness(scene,chosen)==witness,"Original selected comparator changed while re-registering guides")
    comparator=make_collection(scene,COMPARATOR,"REJECTED comparison only. Hidden by default; no source role/staging. To compare deliberately enable collection and then hide again.")
    for o in baseline:
        for c in list(o.users_collection):c.objects.unlink(o)
        comparator.objects.link(o)
        o[TAG]=True;o[st.MARKER]=True;o.hide_select=True
        for p in ("fate_art_staged","fate_art_export_node","fate_art_material_role","fate_art_replace_existing","fate_art_expression_bindings"):
            if p in o:del o[p]
    cols=[make_collection(scene,n,d)for n,d in COLS]
    # Actual original evaluated geometry is still exactly accessible in
    # comparison mode before hiding. Source markers explicitly flag it as
    # non-stageable; validate raw mesh state independently.
    need(all(raw_digest(o,rr)==baseline_digests[o.name]for o in comparator.objects if o.type=="MESH"),"Comparator raw geometry or weights changed")
    # Existing Studio stage guard actual refusal, deliberate temporary tag
    # on a comparator mesh, immediately restored. Never stage it.
    test=scene.objects[chosen_names[0]];test["fate_art_staged"]=True
    try:st.stage_records(scene)
    except ValueError as err:need("Non-artist mesh" in str(err),"Existing actual stage refused for unexpected reason");reject=str(err)
    else:raise ValueError("Comparator unexpectedly stageable")
    finally:del test["fate_art_staged"]
    comparator.hide_render=True;comparator.hide_viewport=True
    # Empty artist-owned collections and front view ready to sculpt in
    # Blender. No primitive starter to confuse with finished artwork.
    need(all(len(c.objects)==0 for c in cols),"Artist collection not empty")
    for o in bpy.context.selected_objects:o.select_set(False)
    bpy.context.view_layer.objects.active=None
    bpy.context.view_layer.active_layer_collection=bpy.context.view_layer.layer_collection.children[cols[0].name]
    need(bpy.ops.fate_art.view(view="front")=={"FINISHED"},"Actual Studio front selection failed")
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=="VIEW_3D":
                area.spaces.active.show_region_ui=True
                area.spaces.active.overlay.show_extras=True
    scene["fate_primary_artist_workflow"]="EMPTY new original artist sculpt/retopo source only; rejected comparator never stage."
    scene["fate_primary_artist_visual_accepted"]=False
    scene["fate_primary_artist_runtime_accepted"]=False
    cfg=scene.fate_art_studio;cfg.reference_path="";cfg.template_path="";cfg.destination=""
    # Studio exact new marker/image witness unchanged after comparator hidden.
    rr.validate_registration(st,scene,local_manifest,new_reg)
    target=out/"Fate-primary-manual-artist-workfile.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True)
    # The private guide PNGs are explicit and next to the workfile; relative
    # paths make the entire private folder relocatable without repacking.
    for v,row in doc["views"].items():
        ob=st.owned(st.reference_name(v));ob.data.filepath="//"+row["image"];need(not ob.data.packed_file,"Private reference unexpectedly packed")
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True,relative_remap=False)
    new_reg["saved_source_sha256"]=rr.sha(target)
    rr.new_json(out/"private-registration-receipt.json",new_reg)
    rr.new_json(out/"comparison-selection.json",chosen)
    proof={"kind":"fate.original.private_manual_artist_handoff.v1","old_calibrated_source_unchanged":rr.sha(source)==before,
      "source_sha256":before,"new_private_workfile_sha256":rr.sha(target),"prior_registration_sha256":rr.sha(registration),
      "copied_external_guide_count":3,"comparator_objects":len(baseline),"comparator_meshes":len(baseline_digests),
      "comparator_geometry_digest":rr.digest(baseline_digests),"comparison_source_witness_sha256":rr.digest(witness),
      "comparator_stage_refusal":reject,"comparison_hidden_render_and_view":comparator.hide_render and comparator.hide_viewport,
      "empty_artist_collections":[{"name":c.name,"object_count":len(c.objects)}for c in cols],
      "generated_geometry":0,"visual_accepted":False,"runtime_accepted":False}
    rr.new_json(out/"private-workfile-proof.json",proof)
    need(proof["old_calibrated_source_unchanged"],"Original calibrated source changed")
    return proof
def cold(st,rr,scene,out,receipt):
    out=Path(out);doc=json.loads(Path(receipt).read_text());p=Path(bpy.data.filepath).resolve();before=rr.sha(p)
    need(before==doc["new_private_workfile_sha256"],"Exact portable workfile bytes differ")
    reg=json.loads((out/"private-registration-receipt.json").read_text())
    rr.validate_registration(st,scene,out/"private-registration.json",reg)
    c=scene.collection.children.get(COMPARATOR);need(c and c.hide_viewport and c.hide_render,"Rejected comparison not actually hidden")
    baseline=list(c.objects);need(len(baseline)==doc["comparator_objects"]and all(o.get(TAG)and o.get(st.MARKER)and o.hide_select and not o.get("fate_art_staged")for o in baseline),"Comparator ownership changed")
    b={o.name:raw_digest(o,rr)for o in baseline if o.type=="MESH"};need(rr.digest(b)==doc["comparator_geometry_digest"],"Comparator raw source changed")
    for n,d in COLS:
        a=scene.collection.children.get(n);need(a and len(a.objects)==0,"Artist-owned starter collection should be empty")
    need(scene.camera==st.owned(st.camera_name("front")),"Front guide camera not active")
    need(all(st.owned(st.reference_name(v)).data.filepath.startswith("//guides/")and not st.owned(st.reference_name(v)).data.packed_file for v in rr.VIEWS),"Local relative unpacked reference guide required")
    test=next(o for o in baseline if o.type=="MESH");test["fate_art_staged"]=True
    try:st.stage_records(scene)
    except ValueError as err:need("Non-artist mesh" in str(err),"Existing stage did not refuse comparator")
    else:raise ValueError("Comparator leaked into source stage")
    finally:del test["fate_art_staged"]
    need(rr.sha(p)==before,"Workfile bytes changed by cold check")
    return {"kind":"fate.original.private_manual_artist_handoff_cold.v1","workfile_sha256":before,"actual_saved_relative_guides_revalidated":3,"actual_empty_artist_collections":len(COLS),"comparator_meshes_exact":len(b),"comparator_hidden_and_stage_refused":True,"source_unchanged":True,"visual_accepted":False,"runtime_accepted":False}
if __name__=="__main__":
    args=sys.argv[sys.argv.index("--")+1:];need(len(args)>=3,"Use -- HELPER_DIR STUDIO_DIR build/cold ...")
    helper,studio,mode,*a=args;sys.path.insert(0,str(Path(studio)));sys.path.insert(0,str(Path(helper)))
    import reference_registration_review as rr
    st=rr.setup_module();scene=bpy.context.scene
    if mode=="build":
        need(len(a)==4,"Use build MANIFEST REGISTRATION_RECEIPT SELECTION NEW_FOLDER")
        artist_prepare(st,rr,scene,*map(Path,a))
    elif mode=="cold":
        need(len(a)==3,"Use cold WORKFILE_DIR BUILD_RECEIPT NEW_COLD_RECEIPT")
        out,proof,new=map(Path,a);rr.new_json(new,cold(st,rr,scene,out,proof))
    else:raise ValueError(mode)
