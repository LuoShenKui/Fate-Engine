"""Prepare a strictly non-shipping editable CC0 anatomy reference workfile.
No source shape change, copy into runtime, image or rendering.
"""
import bpy,sys,hashlib,json
from pathlib import Path
SRC="3c121505651140ceb4d69fd1d8923f7788ffadd81672f5be14845a5f2c75c137"
NAMES=("GEO-body_female_realistic","GEO-body_female_realistic.eye.L","GEO-body_female_realistic.eye.R")
MARKER="fate_art_studio_owned"
REF="fate_cc0_reference_never_stage"
def need(ok,msg):
    if not ok:raise ValueError(msg)
def sha(p):
    with Path(p).open("rb")as f:return hashlib.file_digest(f,"sha256").hexdigest()
def raw_digest(d):return hashlib.sha256(json.dumps(d,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def read(p):return json.loads(Path(p).read_bytes())
def write(p,d):
    with Path(p).open("x")as f:json.dump(d,f,sort_keys=True,indent=2,allow_nan=False);f.write("\n")
def owners(upstream,derivative,receipt,historical):
    r=read(receipt);h=read(historical)
    need(sha(upstream)==SRC and r["source_upstream_blend_sha256"]==r["selective_source_sha256"]==SRC and r["draft_source_sha256"]==sha(derivative),"Exact recovered upstream and new derivative receipt")
    need({k:v for k,v in r.items()if k!="draft_source_sha256"}=={k:v for k,v in h.items()if k!="draft_source_sha256"},"All historical actual anatomy evidence except Blender save bytes must exactly reproduce")
    need(r["license"]=="CC0"and not r["visual_accepted"]and not r["runtime_accepted"]and not r["retained_user_reference"]and not r["native_skin_bound"],"Reference only provenance")
    return r
def proof(r,tagged):
    sc=bpy.context.scene;need(not bpy.data.use_autopack and not any(im.packed_file or (im.source=="FILE"and im.filepath)for im in bpy.data.images if im.type!="RENDER_RESULT"),"No packed/external image dependency")
    meshes=[o for o in sc.objects if o.type=="MESH"];need(len(meshes)==3 and not any(o.type=="ARMATURE"for o in sc.objects)and not sc.objects.get("FATE_HEAD_REST_FRAME"),"Exactly connected adult body and two eyes, no native source-stage frame")
    lookup={o.get("source_upstream_object"):o for o in meshes};need(set(lookup)==set(NAMES),"Exact upstream object identities")
    out={}
    for n,o in lookup.items():
        need(o.get("source_license")=="CC0"and o.get("source_upstream_blend_sha256")==SRC and o.get("fate_artist_draft_only")and not o.animation_data and not o.constraints,"Exact nonshipping reference source owners")
        got=raw_digest({"vertices":[list(v.co)for v in o.data.vertices],"faces":[list(p.vertices)for p in o.data.polygons]})
        need(got==r["source_geometry_local_digest"][n],"Unchanged local vertex/polygon topology")
        if tagged:need(o.get(MARKER)and o.get(REF)and not o.get("fate_art_staged")and not o.hide_viewport and not o.hide_select,"Explicit editable but never-stageable reference")
        out[n]={"raw_geometry_sha256":got,"vertices":len(o.data.vertices),"faces":len(o.data.polygons),"matrix":[[float(x)for x in v]for v in o.matrix_world]}
    body=lookup[NAMES[0]]
    need(all(lookup[n].parent==body for n in NAMES[1:]),"Bilateral eye parent preserved")
    levels=[{"name":m.name,"levels":m.levels,"render_levels":m.render_levels,"total_levels":m.total_levels}for m in body.modifiers if m.type=="MULTIRES"]
    need(levels==r["source_multi_res_levels"],"Exact editable multires source")
    cams={o.name:{"matrix":[[float(x)for x in v]for v in o.matrix_world],"ortho_scale":float(o.data.ortho_scale)}for o in sc.objects if o.type=="CAMERA"}
    need(len(cams)==4 and all(sc.objects[n].data.type=="ORTHO"for n in cams),"Existing four source inspection camera views unchanged")
    need(not sc.get("fate_art_accepted")and not sc.get("fate_native_accepted"),"No art or native admission")
    if tagged:need(sc.get("fate_cc0_reference_workspace_only")and not sc.get("fate_art_accepted"),"Reference workspace scope")
    return {"objects":out,"actual_multires":levels,"camera_witness":cams,"actual_connected_body_vertices":len(body.data.vertices),"actual_connected_body_faces":len(body.data.polygons),"body_editable":not body.hide_select,"stageable":False}
def stage(upstream,derivative,receipt,historical,studio,out):
    need(bpy.app.background,"Isolated background source workspace")
    r=owners(upstream,derivative,receipt,historical);out=Path(out);need(out.parent.is_dir()and not out.exists(),"Fresh reference workspace directory")
    pins={str(p):sha(p)for p in (upstream,derivative,receipt,historical)}
    bpy.ops.wm.open_mainfile(filepath=str(derivative),use_scripts=False);bpy.context.view_layer.update()
    before=proof(r,False);sc=bpy.context.scene
    for o in sc.objects:
        if o.type=="MESH":
            o[MARKER]=True;o[REF]=True;o["fate_art_staged"]=False
            for k in ("fate_art_export_node","fate_art_material_role","fate_art_replace_existing","fate_art_expression_bindings"):
                if k in o:del o[k]
    sc["fate_cc0_reference_workspace_only"]=True
    sc["fate_art_accepted"]=False;sc["fate_native_accepted"]=False
    after=proof(r,True);need(after==before,"Reference tag must not alter actual geometry/transform/cameras")
    sys.path.insert(0,str(studio));import fate_technical_art_studio as st
    try:st.stage_records(sc)
    except ValueError as e:need("Load actual Fate_Head template frame before staging" in str(e),"Unexpected source-stage refusal")
    else:raise ValueError("Unadmitted CC0 reference stage unexpectedly available")
    need(not bpy.data.use_autopack,"No Auto Pack before save")
    out.mkdir();p=out/"Fate-CC0-anatomy-reference-sculpt-workspace.blend";bpy.context.preferences.filepaths.save_version=0
    need(bpy.ops.wm.save_as_mainfile(filepath=str(p),compress=True)=={"FINISHED"},"Save independent nonshipping reference workspace")
    need(proof(r,True)==before and all(sha(p)==h for p,h in pins.items()),"Reference source/owners unchanged")
    write(out/"receipt.json",{"kind":"fate.cc0.anatomy_reference_workspace.v1","upstream_sha256":SRC,"derivative_sha256":sha(derivative),"derivative_receipt_sha256":sha(receipt),"historical_receipt_sha256":sha(historical),"new_reference_workspace_sha256":sha(p),"historical_non_save_fields_exact":True,"proof":before,"stage_refused_without_frame":True,"reference_only":True,"new_geometry":False,"art_accepted":False,"runtime_accepted":False})
def cold(upstream,derivative,receipt,historical,out,rs,new):
    need(bpy.app.background,"Independent background source review")
    r=owners(upstream,derivative,receipt,historical);out=Path(out);rp=out/"receipt.json";p=out/"Fate-CC0-anatomy-reference-sculpt-workspace.blend";need(sha(rp)==rs,"Exact reference receipt")
    q=read(rp);need(sha(p)==q["new_reference_workspace_sha256"]and q["derivative_sha256"]==sha(derivative)and q["derivative_receipt_sha256"]==sha(receipt)and q["historical_receipt_sha256"]==sha(historical),"Exact private workspace/owners")
    bpy.ops.wm.open_mainfile(filepath=str(p),use_scripts=False);bpy.context.view_layer.update();need(proof(r,True)==q["proof"]and sha(p)==q["new_reference_workspace_sha256"],"Cold exact editable reference proof")
    write(new,{"exact_cold_review":True,"receipt_sha256":rs,"reference_only":True,"art_accepted":False})
if __name__=="__main__":
    a=sys.argv[sys.argv.index("--")+1:]
    if len(a)==7 and a[0]=="stage":stage(*a[1:])
    elif len(a)==8 and a[0]=="cold":cold(*a[1:])
    else:raise ValueError("stage UPSTREAM DERIVATIVE RECEIPT HISTORICAL_RECEIPT STUDIO_DIR NEW_DIR; cold UPSTREAM DERIVATIVE RECEIPT HISTORICAL_RECEIPT EXISTING_DIR RECEIPT_SHA NEW_JSON")
