"""Explicit private guide registration + selected actual neutral clay witness.
Reuses existing Fate Studio cameras/UI operators; no sculpting or shape fit.
No private image export, source mutation on disk, signing or aesthetic metric.
"""
import bpy,sys,json,hashlib,math,struct
from pathlib import Path
from mathutils import Vector
VIEWS=("front","quarter","profile")
KIND="fate.original.private_artist_reference_registration.v1"
REVIEW="fate.original.selected_primary_volume_neutral_review.v1"
def need(ok,msg):
    if not ok:raise ValueError(msg)
def sha(p):
    with Path(p).open("rb")as f:return hashlib.file_digest(f,"sha256").hexdigest()
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def mat(m):return [[float(x)for x in row]for row in m]
def finite(v):return all(math.isfinite(float(x))for x in v)
def close(a,b,tol=2e-6):return max(abs(x-y)for x,y in zip(a,b))<=tol
def flatten(m):return [x for r in m for x in r]
def new_json(p,doc):
    with Path(p).open("x",encoding="utf-8")as f:json.dump(doc,f,indent=2,allow_nan=False);f.write("\n")
def setup_module():
    # Exact sibling helper functions; existing installed Studio may already
    # own the operators/property IDs. Do not register twice.
    sys.path.insert(0,str(Path(__file__).parent))
    import fate_technical_art_studio as st
    if not hasattr(bpy.types.Scene,"fate_art_studio"):st.register()
    return st
def markers(st,scene):
    a=st.owned("FATE_LM_Crown");b=st.owned("FATE_LM_Menton")
    need(a is not None and b is not None and a.name in scene.objects and b.name in scene.objects,"Initialize actual Studio landmark markers")
    c=a.matrix_world.translation.copy();m=b.matrix_world.translation.copy()
    need(finite(c)and finite(m)and .05<=c.z-m.z<=2,"Explicit crown/menton world height invalid")
    return c,m
def load_manifest(path):
    p=Path(path).resolve();need(p.is_file(),"Choose an explicit private registration manifest")
    doc=json.loads(p.read_text());need(doc.get("version")==1 and doc.get("anchor_meaning")in("visible_outer_hair_crown","artist_anatomical_crown"),"Declare whether image crown is hair apex or anatomical crown")
    rows=doc.get("views");need(isinstance(rows,dict)and set(rows)==set(VIEWS),"Explicit front, quarter and profile guides required")
    for k,row in rows.items():
        need(set(row)=={"image","sha256","size","crown_px","menton_px"},"Each view requires exact image SHA/size and two explicit pixel anchors")
        im=Path(row["image"]).expanduser()
        im=(im if im.is_absolute()else p.parent/im).resolve()
        row["image"]=str(im)
        need(im.is_file()and im.suffix.lower()in(".png",".jpg",".jpeg")and im.stat().st_size<30*1024*1024,"Private guide must be actual local PNG/JPEG under 30MiB")
        need(sha(im)==row["sha256"],"Private image bytes changed: "+k)
        w,h=row["size"];need(type(w)is int and type(h)is int and w==h and 64<=w<=8192,"Use explicit square guide dimensions 64–8192")
        c,m=row["crown_px"],row["menton_px"]
        need(len(c)==len(m)==2 and finite(c+m)and all(0<=x<w for x in(c[0],m[0]))and all(0<=y<h for y in(c[1],m[1]))and m[1]-c[1]>.1*h,"Malformed or reversed manual image anchors: "+k)
    return doc,sha(p)
def camera_witness(st,scene,view):
    o=st.owned(st.camera_name(view))
    need(o is not None and o.name in scene.objects and o.type=="CAMERA"and o.data.type=="ORTHO","Actual orthographic Studio camera required: "+view)
    need(abs(o.data.shift_x)<1e-8 and abs(o.data.shift_y)<1e-8,"No hidden camera lens shift")
    return {"name":o.name,"matrix":mat(o.matrix_world),"ortho_scale":float(o.data.ortho_scale),"clip_start":float(o.data.clip_start),"clip_end":float(o.data.clip_end)}
def guide_record(st,scene,view,row,c,m):
    cam=st.owned(st.camera_name(view));g=st.owned(st.reference_name(view))
    need(g and g.name in scene.objects and g.type=="EMPTY"and g.empty_display_type=="IMAGE"and g.data and g.hide_render and g.data.source=="FILE" and not g.data.packed_file and not g.data.is_dirty,"Missing/private guide is not a render-hidden unpacked IMAGE: "+view)
    fn=Path(bpy.path.abspath(g.data.filepath)).resolve()
    need(fn==Path(row["image"]).resolve() and sha(fn)==row["sha256"] and list(g.data.size)==row["size"],"Actual guide file/dimensions changed: "+view)
    need(close(list(g.empty_image_offset),[-.5,-.5]),"Guide image origin changed; reapply explicit registration")
    need(g.empty_image_depth=="BACK" and g.show_empty_image_orthographic and not g.show_empty_image_perspective,"Guide display contract changed")
    inv=cam.matrix_world.inverted();size=row["size"][0];s=float(g.empty_display_size)
    def local(key):
        x,y=row[key]
        return inv@(g.matrix_world@Vector(((x/size-.5)*s,(.5-y/size)*s,0)))
    cg=local("crown_px");mg=local("menton_px");ct=inv@c;mt=inv@m
    e={"crown_vertical_m":float(cg.y-ct.y),"menton_vertical_m":float(mg.y-mt.y),"menton_horizontal_m":float(mg.x-mt.x),"crown_horizontal_residual_m":float(cg.x-ct.x)}
    need(max(abs(e[k])for k in("crown_vertical_m","menton_vertical_m","menton_horizontal_m"))<2e-5,"Guide anchor registration stale or misaligned: "+view)
    return {"image_sha256":sha(fn),"image_size":list(g.data.size),"guide_matrix":mat(g.matrix_world),"guide_size":s,"image_offset":list(g.empty_image_offset),"camera":camera_witness(st,scene,view),"anchor_errors_m":e}
def registration(st,scene,manifest_path,apply=False):
    need(bpy.context.scene==scene,"Operate on active artist Studio scene")
    cfg=scene.fate_art_studio;doc,ms=load_manifest(manifest_path);c,m=markers(st,scene)
    prior=cfg.active_view
    if apply:
        need(bpy.context.mode=="OBJECT","Use Object Mode for deliberate guide reapplication")
        # Validate actual dimensions with temporary image data before edits.
        for row in doc["views"].values():
            im=bpy.data.images.load(str(row["image"]),check_existing=False)
            try:need(list(im.size)==row["size"],"Declared guide image dimensions differ")
            finally:bpy.data.images.remove(im)
        # Same canonical calibration, cameras and guide operators.
        need(bpy.ops.fate_art.calibrate()=={"FINISHED"},"Current Studio calibration failed")
        bpy.context.view_layer.update()
        for view,row in doc["views"].items():
            need(bpy.ops.fate_art.view(view=view)=={"FINISHED"},"Current Studio view failed");bpy.context.view_layer.update()
            cam=st.owned(st.camera_name(view));inv=cam.matrix_world.inverted();local=inv@m
            w=float(row["size"][0]);scale=(c.z-m.z)*w/(row["menton_px"][1]-row["crown_px"][1])
            ratio=scale/cam.data.ortho_scale;need(.05<=ratio<=10,"Guide scale exceeds existing Studio control")
            x,y=row["menton_px"]
            cfg.reference_path=str(row["image"]);cfg.reference_scale=ratio
            cfg.reference_offset=(local.x-(x/w-.5)*scale,local.y-(.5-y/w)*scale)
            need(bpy.ops.fate_art.reference()=={"FINISHED"},"Actual existing Studio guide load failed")
            g=st.owned(st.reference_name(view));g.data.reload();g.empty_image_offset=(-.5,-.5)
        need(bpy.ops.fate_art.view(view=prior)=={"FINISHED"},"Restore original view failed")
        cfg.reference_path="" # private image path persists only as the guide's own external dependency.
        bpy.context.view_layer.update()
    # Actual camera settings can be intentionally changed but invalidate the
    # exact earlier comparison; registration is explicitly refreshed only.
    need(close(list(cfg.center),list((c+m)*.5)) and abs(cfg.head_height-(c.z-m.z))<2e-6,"Studio anchor calibration is stale; deliberately reapply")
    rows={k:guide_record(st,scene,k,v,c,m)for k,v in doc["views"].items()}
    return {"kind":KIND,"manifest_sha256":ms,"anchor_meaning":doc["anchor_meaning"],"crown_world_m":list(c),"menton_world_m":list(m),"head_height_m":float(cfg.head_height),"frame_scale":float(cfg.frame_scale),"views":rows,"private_guide_pixels_packed":False,"artist_acceptance":False}
def validate_registration(st,scene,manifest_path,expected):
    need(expected.get("kind")==KIND,"Invalid exact registration receipt")
    current=registration(st,scene,manifest_path,False)
    # Float saved/reopened Blender properties can differ by tiny roundoff.
    # The actual projected anchor gate above is strict micrometre scale;
    # compare exact semantic/image hashes and metric state to 2µm, not pixels.
    need(current["manifest_sha256"]==expected["manifest_sha256"]and current["anchor_meaning"]==expected["anchor_meaning"],"Manifest/anchor meaning changed")
    for k in("crown_world_m","menton_world_m"):
        need(close(current[k],expected[k]),"Anchor changed: deliberately reapply")
    for k in("head_height_m","frame_scale"):need(abs(current[k]-expected[k])<=2e-6,"Shared framing changed; reapply registration")
    for v in VIEWS:
        a,b=current["views"][v],expected["views"][v]
        for k in("image_sha256","image_size","image_offset"):need(a[k]==b[k],"Guide changed: "+v)
        need(abs(a["guide_size"]-b["guide_size"])<=2e-6 and close(flatten(a["guide_matrix"]),flatten(b["guide_matrix"])),"Guide transform changed: "+v)
        c,d=a["camera"],b["camera"]
        need(c["name"]==d["name"]and close(flatten(c["matrix"]),flatten(d["matrix"]))and all(abs(c[k]-d[k])<=2e-6 for k in("ortho_scale","clip_start","clip_end")),"Camera changed; reapply registration: "+v)
    return current
def evaluated_witness(o,dg):
    need(o.type=="MESH","Selected primary volumes must be actual MESH objects")
    ev=o.evaluated_get(dg);m=ev.to_mesh()
    try:
        v=[list(ev.matrix_world@p.co)for p in m.vertices];faces=[list(p.vertices)for p in m.polygons]
        need(v and faces and len(v)<=1000000 and len(faces)<=2000000 and all(finite(x)for x in v),"Selected primary volume missing/too large/nonfinite")
        if o.data.shape_keys:
            need(all(abs(k.value)<1e-6 for k in list(o.data.shape_keys.key_blocks)[1:]),"Neutral review requires zero non-Basis shape key weights: "+o.name)
        rw={"vertices":[list(p.co)for p in o.data.vertices],"faces":[list(p.vertices)for p in o.data.polygons],"matrix":mat(o.matrix_world)}
        pose={}
        for x in ([o.parent]if o.parent else [])+[m.object for m in o.modifiers if m.type=="ARMATURE"and m.object]:
            if x.type=="ARMATURE":
                need(x.data.pose_position=="REST"or all(close(flatten(mat(b.matrix)),flatten(mat(b.bone.matrix_local)),2e-5)for b in x.pose.bones),"Neutral primary volume requires actual rest rig pose: "+x.name)
                pose[x.name]={"matrix":mat(x.matrix_world),"pose_position":x.data.pose_position,"rest_pose_sha256":digest({b.name:{"rest":mat(b.bone.matrix_local),"pose":mat(b.matrix)}for b in x.pose.bones})}
        return {"raw_source_sha256":digest(rw),"evaluated_world_geometry_sha256":digest({"vertices":v,"faces":faces}),"vertices":len(v),"faces":len(faces),"shape_key_values":{k.name:float(k.value)for k in o.data.shape_keys.key_blocks}if o.data.shape_keys else {},"rig_pose":pose,"modifiers":[{"name":m.name,"type":m.type,"show_render":m.show_render,"show_viewport":m.show_viewport}for m in o.modifiers]}
    finally:ev.to_mesh_clear()
def volume_witness(scene,selection):
    need(set(selection)=={"head_objects","hair_objects"},"Explicit head-only and hair volume object lists required")
    h=selection["head_objects"];r=selection["hair_objects"]
    need(isinstance(h,list)and isinstance(r,list)and 1<=len(h)<=64 and 1<=len(r)<=64 and len(set(h+r))==len(h+r),"Distinct explicit head and hair lists required")
    objects={}
    for name in h+r:
        o=scene.objects.get(name);need(o and o.type=="MESH"and not o.get("fate_art_studio_owned"),"Unresolved/invalid source mesh "+str(name))
        need(o.visible_get(view_layer=bpy.context.view_layer) and not o.hide_viewport,"Selected artist mesh must be visible to actual evaluated viewport: "+name)
        # Workbench actual render may use different modifiers from evaluated
        # viewport. Reject mismatch rather than claiming geometry evidence.
        need(all(m.show_render==m.show_viewport for m in o.modifiers),"Resolve viewport/render modifier disparity: "+name)
        objects[name]=o
    bpy.context.view_layer.update();dg=bpy.context.evaluated_depsgraph_get()
    return {"scene":scene.name,"frame":float(scene.frame_current)+scene.frame_subframe,"geometry":{k:evaluated_witness(o,dg)for k,o in sorted(objects.items())}}
def visible_render_collection(o,layer):
    # Selected object needs an actual enabled layer-collection path, not
    # only a direct collection that might be hidden under an ancestor.
    if layer.exclude or layer.collection.hide_render:return False
    if o.name in layer.collection.objects:return True
    return any(visible_render_collection(o,c)for c in layer.children)
def review(st,scene,manifest_path,registration_receipt,selection,out):
    out=Path(out).resolve();need(out.parent.is_dir()and not out.exists(),"Choose absent review output folder")
    reg=validate_registration(st,scene,manifest_path,registration_receipt);first=volume_witness(scene,selection)
    saved=Path(bpy.data.filepath).resolve();need(saved.is_file(),"Review requires separately saved private artist source");source_sha=sha(saved)
    need(registration_receipt.get("saved_source_sha256")==source_sha,"Exact saved artist revision differs; revalidate guides or reapply explicitly")
    # Retain exact current scene visibility/frame and existing destination.
    cfg=scene.fate_art_studio;dest=cfg.destination;vis={o.name:bool(o.hide_render)for o in scene.objects}
    active=cfg.active_view;frames=[]
    fmt=scene.render.image_settings.file_format
    shading=scene.display.shading;look={"renderer":"BLENDER_WORKBENCH","light":"STUDIO","single_color":[.64,.62,.60],"show_cavity":True,"show_shadows":True,"studio_light":shading.studio_light,"background_type":shading.background_type,"show_object_outline":shading.show_object_outline,"display_device":scene.display_settings.display_device,"view_transform":scene.view_settings.view_transform,"look":scene.view_settings.look,"exposure":scene.view_settings.exposure,"gamma":scene.view_settings.gamma}
    scene.render.image_settings.file_format="PNG"
    out.mkdir()
    try:
        for label,names in (("head-only",selection["head_objects"]),("head-plus-hair",selection["head_objects"]+selection["hair_objects"])):
            selected=set(names)
            for o in scene.objects:
                if o.type not in("CAMERA","LIGHT"):o.hide_render=o.name not in selected
            # Refuse collection-level hidden selected sources, rather than
            # silently reporting a comparison which omitted actual geometry.
            for n in selected:
                o=scene.objects[n]
                need(not o.hide_render and visible_render_collection(o,bpy.context.view_layer.layer_collection),"Selected volume hidden in render collection: "+n)
            cfg.destination=str(out/label)
            need(volume_witness(scene,selection)==first,"Selected source geometry changed before render")
            need(bpy.ops.fate_art.render_neutral()=={"FINISHED"},"Actual existing neutral clay render failed")
            need(volume_witness(scene,selection)==first,"Selected source geometry changed during render")
            validate_registration(st,scene,manifest_path,registration_receipt)
            for v in VIEWS:
                p=out/label/f"neutral-{v}.png";need(p.is_file(),"Missing actual render")
                with p.open("rb")as f:header=f.read(24)
                need(header[:8]==b"\x89PNG\r\n\x1a\n"and struct.unpack(">II",header[16:24])==(720,720),"Actual neutral render not exact 720px PNG")
                frames.append({"variant":label,"view":v,"sha256":sha(p),"resolution":[720,720],"camera":reg["views"][v]["camera"],"selected_meshes":sorted(selected)})
    finally:
        for o in scene.objects:
            if o.name in vis:o.hide_render=vis[o.name]
        cfg.destination=dest;cfg.active_view=active;scene.render.image_settings.file_format=fmt
        bpy.context.view_layer.update()
    need(volume_witness(scene,selection)==first,"Source volume changed after review")
    need(validate_registration(st,scene,manifest_path,registration_receipt),"Registration stale after review")
    need(sha(saved)==source_sha,"Saved source changed during review")
    receipt={"kind":REVIEW,"saved_source_sha256":source_sha,"registration_sha256":digest(registration_receipt),"manifest_sha256":reg["manifest_sha256"],"source":first,"selection":selection,"neutral_look":look,"frames":frames,"source_geometry_unchanged":True,"private_guide_pixels_in_render":False,"artist_acceptance":False,"runtime_accepted":False}
    new_json(out/"private-neutral-review.json",receipt)
    return receipt
def main():
    st=setup_module();argv=sys.argv[sys.argv.index("--")+1:];need(argv,"Use apply/review with saved private source")
    command=argv[0];scene=bpy.context.scene;source=Path(bpy.data.filepath).resolve()
    need(source.is_file(),"Open exact separately saved artist source")
    before=sha(source)
    if command=="apply":
        need(len(argv)==3,"Use -- apply PRIVATE_MANIFEST NEW_OUTPUT_DIR")
        manifest,out=map(Path,argv[1:]);out=out.resolve();need(out.parent.is_dir()and not out.exists()and not out.is_relative_to(source),"Choose absent output directory")
        receipt=registration(st,scene,manifest,True);out.mkdir()
        bpy.ops.wm.save_as_mainfile(filepath=str(out/"private-calibrated-source.blend"),compress=True)
        receipt["saved_source_sha256"]=sha(out/"private-calibrated-source.blend")
        new_json(out/"private-registration-receipt.json",receipt)
    elif command=="revalidate":
        need(len(argv)==4,"Use -- revalidate PRIVATE_MANIFEST PRIOR_REGISTRATION NEW_RECEIPT")
        manifest,rr,out=map(Path,argv[1:]);old=json.loads(rr.read_text())
        current=validate_registration(st,scene,manifest,old)
        current["saved_source_sha256"]=before
        need(out.parent.is_dir()and not out.exists(),"Choose new exact registration receipt")
        new_json(out,current)
    elif command=="review":
        need(len(argv)==5,"Use -- review PRIVATE_MANIFEST REGISTRATION_RECEIPT SELECTION_JSON NEW_OUTPUT_DIR")
        manifest,rr,ss,out=map(Path,argv[1:]);reg=json.loads(rr.read_text())
        need(reg.get("saved_source_sha256")==before,"Exact saved calibrated source digest changed; reapply on deliberate new revision")
        result=review(st,scene,manifest,reg,json.loads(ss.read_text()),out)
    else:raise ValueError(command)
    need(sha(source)==before,"Original saved source changed")
if __name__=="__main__":main()
