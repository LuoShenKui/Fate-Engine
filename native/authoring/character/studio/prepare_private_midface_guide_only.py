"""New private editable guide-only Blender workfile, no original calibration recovered.
No model, source image or generated geometry. Pure schema functions need no bpy.
"""
import hashlib,json,math,sys
from pathlib import Path
KIND="fate.private.artist-directed.midface-curve-stations.v1"
ROLES={"aperture_upper":7,"aperture_lower":7,"upper_orbital_support":5,"lower_orbital_to_cheek":6,"malar_to_temple":5,"nasal_sidewall_to_cheek":6}
SIDES=("positive_x","negative_x")
VIEWS=("front","quarter","profile")
COL="FATE_PRIVATE_MIDFACE_GUIDES_ONLY"
OWNER="fate_art_studio_owned";GUIDE="fate_private_midface_guide_only"
def need(ok,msg):
    if not ok:raise ValueError(msg)
def sha(p):
    p=Path(p);need(p.is_file()and not p.is_symlink(),"Exact local regular input required")
    with p.open("rb")as f:return hashlib.file_digest(f,"sha256").hexdigest()
def canonical(x):return (json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False)+"\n").encode()
def digest(x):return hashlib.sha256(canonical(x)).hexdigest()
def open_json(p):
    p=Path(p);need(p.is_file()and not p.is_symlink()and 0<p.stat().st_size<=1024*1024,"Bounded local JSON")
    def pairs(rows):
        d={}
        for k,v in rows:need(k not in d,"Duplicate JSON key");d[k]=v
        return d
    def bad(_):raise ValueError("Nonfinite JSON")
    return json.loads(p.read_bytes(),object_pairs_hook=pairs,parse_constant=bad)
def new_json(p,x):
    with Path(p).open("xb")as f:f.write(canonical(x))
def num(x):return type(x)in(int,float)and math.isfinite(x)
def vec(x,n):return type(x)is list and len(x)==n and all(num(a)for a in x)
def text(x):return type(x)is str and 0<len(x)<=2048
def hash_ok(s):return type(s)is str and len(s)==64 and all(c in "0123456789abcdef"for c in s)
def close(a,b,e):return len(a)==len(b)and all(abs(x-y)<=e for x,y in zip(a,b))
def validate(d):
    keys={"kind","privacy","artist_acceptance","mesh_generated","blender_executed","asset_signed","method","input_pins_sha256","guide_image_sha256","coordinate_frame","curves","landmarks","manual_projection_review","limitations"}
    need(type(d)is dict and set(d)==keys and d["kind"]==KIND,"Exact private source guide schema")
    need(all(d[k]is False for k in ("artist_acceptance","mesh_generated","blender_executed","asset_signed"))and text(d["privacy"])and text(d["method"]),"Source must remain art-unaccepted draft")
    pins=d["input_pins_sha256"];need(type(pins)is dict and set(pins)=={"workfile","registration_manifest","registration_receipt","workfile_proof"}and all(hash_ok(x)for x in pins.values()),"Explicit historical source pins, not recovered assets")
    im=d["guide_image_sha256"];need(type(im)is dict and set(im)==set(VIEWS)and all(hash_ok(x)for x in im.values()),"Historical private reference pins")
    co=d["coordinate_frame"];need(type(co)is dict and set(co)=={"unit","axes","menton_world_mm","outer_hair_crown_z_mm","scale_basis","projection","limitation"}and co["unit"]=="millimetres in exact registered Blender world"and co["axes"]=="+X image-right front; -Y forward; +Z up"and all(text(co[k])for k in ("scale_basis","projection","limitation")),"Explicit historical world basis")
    anchor=co["menton_world_mm"];top=co["outer_hair_crown_z_mm"];need(vec(anchor,3)and num(top)and 50<=top-anchor[2]<=500 and abs(anchor[0])<=.01 and all(abs(x)<=5000 for x in anchor),"Bounded explicit approximate framing anchors")
    rows=d["curves"];need(type(rows)is list and len(rows)==12,"Exactly 12 explicit paths")
    expected={s+"_"+r:(s,r,n)for s in SIDES for r,n in ROLES.items()};seen={}
    for row in rows:
        need(type(row)is dict and set(row)=={"id","side","intent","point_order","suggested_curve_type","points_world_mm","normalized_editor_note","projected_reference_pixels"},"Exact curve schema")
        name=row["id"];need(name in expected and name not in seen,"Unknown or duplicate guide path")
        side,role,n=expected[name];need(row["side"]==side and row["point_order"]==("superior_to_inferior"if role=="nasal_sidewall_to_cheek"else"medial_to_lateral")and row["suggested_curve_type"]=="manual_editable_open_Bezier_INTERPOLATING_stations_not_handles"and text(row["intent"])and text(row["normalized_editor_note"]),"Guide role/order metadata")
        p=row["points_world_mm"];need(type(p)is list and len(p)==n and all(vec(v,3)for v in p),"Exact finite station count")
        sign=1 if side=="positive_x"else -1
        need(all(0<sign*v[0]<150 and abs(v[1]-anchor[1])<150 and anchor[2]-20<v[2]<top+20 for v in p),"Bounded station world frame")
        need(len({tuple(v)for v in p})==n and all(.1<math.dist(a,b)<100 for a,b in zip(p,p[1:])),"Distinct open station sequence")
        if role=="nasal_sidewall_to_cheek":need(all(a[2]>b[2]for a,b in zip(p,p[1:])),"Superior to inferior order")
        else:need(all(sign*a[0]<sign*b[0]for a,b in zip(p,p[1:])),"Medial to lateral order")
        # Historical projection pixels retained as input metadata, not re-fit
        # or revalidated against the missing original images/cameras.
        q=row["projected_reference_pixels"];need(type(q)is dict and set(q)==set(VIEWS)and all(type(q[v])is list and len(q[v])==n and all(vec(t,2)for t in q[v])for v in VIEWS),"Explicit historical projection metadata")
        seen[name]=row
    need(sum(len(r["points_world_mm"])for r in rows)==72,"Exactly 72 stations")
    marks=d["landmarks"];need(type(marks)is dict and set(marks)=={s+"_manual_"+c+"_canthus_mm"for s in SIDES for c in ("medial","lateral")},"Four explicit canthi")
    for s in SIDES:
        u=seen[s+"_aperture_upper"]["points_world_mm"];l=seen[s+"_aperture_lower"]["points_world_mm"]
        need(u[0]==l[0]==marks[s+"_manual_medial_canthus_mm"]and u[-1]==l[-1]==marks[s+"_manual_lateral_canthus_mm"],"Shared canthi")
        need(all(a[2]>b[2]for a,b in zip(u[1:-1],l[1:-1])),"Open upper/lower aperture")
    for role in ROLES:
        p=seen["positive_x_"+role]["points_world_mm"];q=seen["negative_x_"+role]["points_world_mm"]
        need(q==[[-x,y,z]for x,y,z in p],"Exact neutral bilateral mirror")
    review=d["manual_projection_review"];need(type(review)is list and len(review)==6,"Six historical metadata records")
    rr=set()
    for x in review:
        need(type(x)is dict and set(x)=={"curve_id","view","approx_manual_visual_anchors_px","projected_station_triplet_px","difference_px","max_abs_component_px","note"}and text(x["note"]),"Explicit historical observation metadata")
        key=(x["curve_id"],x["view"]);need(key[0]in("positive_x_aperture_upper","positive_x_aperture_lower")and key[1]in VIEWS and key not in rr,"Unique historical aperture record");rr.add(key)
        a,b,c=(x[k]for k in ("approx_manual_visual_anchors_px","projected_station_triplet_px","difference_px"))
        need(all(type(y)is list and len(y)==3 and all(vec(v,2)for v in y)for y in (a,b,c))and num(x["max_abs_component_px"]),"Finite historical triplet")
        pr=seen[key[0]]["projected_reference_pixels"][key[1]];need(b==[pr[0],pr[len(pr)//2],pr[-1]]and all(close([i-j for i,j in zip(p,q)],z,.011)for p,q,z in zip(b,a,c))and abs(x["max_abs_component_px"]-max(abs(t)for v in c for t in v))<=.011,"Historical metadata arithmetic only")
    need(type(d["limitations"])is list and 1<=len(d["limitations"])<=16 and all(text(x)for x in d["limitations"]),"Explicit source limitations")
    return rows,anchor,top
def inputs(src,gs):
    need(hash_ok(gs)and sha(src)==gs,"Exact private guide JSON hash mismatch")
    d=open_json(src);return d,validate(d)
def frame(anchor,top):
    return (0.,anchor[1]*.001,(anchor[2]+top)*.0005),(top-anchor[2])*.001*1.85
def names(rows):return {"FATE_GUIDE_"+r["id"] for r in rows}
def camera_name(v):return "FATE_GUIDE_VIEW_"+v.upper()
def privacy(bpy):
    need(not bpy.data.use_autopack,"Auto Pack prohibited")
    need(not any(im.source=="FILE"or im.packed_file or im.filepath for im in bpy.data.images if im.type!="RENDER_RESULT"),"No external/packed image dependency")
    need(not bpy.data.meshes,"No mesh datablocks in guide-only file")
def real_verify(bpy,rows,anchor,top):
    from mathutils import Vector
    privacy(bpy);sc=bpy.context.scene;layer=bpy.context.view_layer
    c=sc.collection.children.get(COL);lc=layer.layer_collection.children.get(COL)
    need(c and c.get(GUIDE)and c.hide_render and not c.hide_viewport and lc and not lc.exclude and not lc.hide_viewport,"Visible private guide-only collection")
    need(set(o.name for o in sc.objects)==names(rows)|{camera_name(v)for v in VIEWS} and len(c.objects)==12,"Exact curve/camera scene inventory")
    points={}
    for row in rows:
        n="FATE_GUIDE_"+row["id"];o=c.objects.get(n)
        need(o and o.type=="CURVE"and o.get(OWNER)and o.get(GUIDE)and o.get("guide_station_id")==row["id"]and o.hide_render and not o.hide_select and not o.hide_viewport and not o.hide_get()and o.visible_get()and not o.get("fate_art_staged")and not o.parent and not o.modifiers,"Actual editable non-stageable curve")
        need(o.data.dimensions=="3D"and o.data.bevel_depth==0 and o.data.extrude==0 and len(o.data.splines)==1,"No generated surface")
        s=o.data.splines[0];need(s.type=="BEZIER"and not s.use_cyclic_u and len(s.bezier_points)==len(row["points_world_mm"]),"Actual open Bezier station path")
        q=[[float(x)*1000 for x in o.matrix_world@p.co]for p in s.bezier_points]
        need(all(close(a,b,.001)for a,b in zip(q,row["points_world_mm"]))and all(p.handle_left_type==p.handle_right_type=="VECTOR"for p in s.bezier_points),"Exact editable station points and initial handles")
        points[n]=q
    center,scale=frame(anchor,top);cams={}
    for view,yaw in zip(VIEWS,(0,45,90)):
        o=sc.objects.get(camera_name(view));need(o and o.type=="CAMERA"and o.data.type=="ORTHO"and abs(o.data.ortho_scale-scale)<1e-6,"Actual reconstructed ortho view")
        a=math.radians(yaw);direction=Vector((math.sin(a),-math.cos(a),0))
        need((o.location-(Vector(center)+direction)).length<1e-6 and (o.matrix_world.to_3x3()@Vector((0,0,-1))+direction).length<1e-6 and (o.matrix_world.to_3x3()@Vector((0,1,0))-Vector((0,0,1))).length<1e-6,"Exact new camera view basis")
        cams[view]={"matrix":[[float(x)for x in r]for r in o.matrix_world],"ortho_scale":float(o.data.ortho_scale),"yaw_degrees":yaw}
    need(sc.camera==sc.objects[camera_name("front")]and not sc.objects.get("FATE_HEAD_REST_FRAME"),"Front camera and no verified source-stage frame")
    need(sc.get("fate_guide_only")is True and sc.get("fate_original_registration_recovered")is False and sc.get("fate_primary_artist_visual_accepted")is False,"Explicit no art/registration claim")
    return {"curve_count":12,"station_count":72,"actual_station_sha256":digest(points),"camera_witness":cams,"mesh_objects":0,"external_image_files":0,"stageable_source":False}
def stage(src,gs,out):
    import bpy
    from mathutils import Vector
    need(bpy.app.background and not bpy.data.filepath,"New isolated factory startup only")
    d,(rows,anchor,top)=inputs(src,gs);out=Path(out);need(out.parent.is_dir()and not out.exists(),"Fresh private output directory")
    sc=bpy.context.scene
    need(not bpy.data.use_autopack and not any(im.source=="FILE"or im.packed_file for im in bpy.data.images if im.type!="RENDER_RESULT"),"No private image inputs or Auto Pack")
    # Factory scene only. Remove default startup objects and orphan default
    # mesh datablocks, not any loaded artist workfile.
    for o in list(sc.objects):bpy.data.objects.remove(o,do_unlink=True)
    for m in list(bpy.data.meshes):
        need(m.users==0,"Unexpected retained mesh in new factory scene");bpy.data.meshes.remove(m)
    c=bpy.data.collections.new(COL);sc.collection.children.link(c);c[GUIDE]=True;c[OWNER]=True;c.hide_render=True
    colors={"aperture_upper":(.85,.26,.62,1),"aperture_lower":(.85,.26,.62,1),"upper_orbital_support":(.40,.75,.95,1),"lower_orbital_to_cheek":(.36,.83,.65,1),"malar_to_temple":(.36,.83,.65,1),"nasal_sidewall_to_cheek":(.95,.68,.28,1)}
    for row in rows:
        n="FATE_GUIDE_"+row["id"];data=bpy.data.curves.new(n,"CURVE");data.dimensions="3D";data.bevel_depth=0;data.extrude=0;data.resolution_u=1
        s=data.splines.new("BEZIER");s.bezier_points.add(len(row["points_world_mm"])-1)
        for p,v in zip(s.bezier_points,row["points_world_mm"]):p.co=Vector(v)*.001;p.handle_left_type=p.handle_right_type="VECTOR"
        s.use_cyclic_u=False;o=bpy.data.objects.new(n,data);c.objects.link(o);o[OWNER]=True;o[GUIDE]=True;o["guide_station_id"]=row["id"];o["guide_intent"]=row["intent"];o.hide_render=True;o.show_in_front=True;o.color=colors[row["id"].split("_x_",1)[1]]
    center,scale=frame(anchor,top)
    for view,yaw in zip(VIEWS,(0,45,90)):
        n=camera_name(view);data=bpy.data.cameras.new(n);data.type="ORTHO";data.ortho_scale=scale
        o=bpy.data.objects.new(n,data);sc.collection.objects.link(o);a=math.radians(yaw);direction=Vector((math.sin(a),-math.cos(a),0));o.location=Vector(center)+direction;o.rotation_euler=(-direction).to_track_quat("-Z","Y").to_euler();o[OWNER]=True
    sc.camera=sc.objects[camera_name("front")]
    sc["fate_guide_only"]=True;sc["fate_original_registration_recovered"]=False;sc["fate_primary_artist_visual_accepted"]=False;sc["fate_primary_artist_runtime_accepted"]=False
    # Start camera-view and objects colored for actual interactive inspection.
    for scr in bpy.data.screens:
        for ar in scr.areas:
            if ar.type=="VIEW_3D":
                sp=ar.spaces.active;sp.region_3d.view_perspective="CAMERA";sp.shading.color_type="OBJECT";sp.overlay.show_extras=True
    bpy.context.view_layer.update();proof=real_verify(bpy,rows,anchor,top)
    privacy(bpy);out.mkdir();p=out/"Fate-private-midface-guide-only.blend";bpy.context.preferences.filepaths.save_version=0;privacy(bpy)
    need(bpy.ops.wm.save_as_mainfile(filepath=str(p),compress=True)=={"FINISHED"},"Save new private guide-only workfile")
    need(real_verify(bpy,rows,anchor,top)==proof and sha(src)==gs,"New workfile proof changed")
    rec={"kind":"fate.private.guide-only-workfile.v1","guide_source_sha256":gs,"new_blend_sha256":sha(p),"proof":proof,"historical_source_restored":False,"camera_registration_recovered":False,"art_accepted":False,"runtime_accepted":False,"source_unchanged":True}
    new_json(out/"private-receipt.json",rec)
def cold(src,gs,out,rs,new):
    import bpy
    need(bpy.app.background,"Cold background only");d,(rows,anchor,top)=inputs(src,gs);out=Path(out);p=out/"Fate-private-midface-guide-only.blend";rp=out/"private-receipt.json";need(sha(rp)==rs,"Exact prior receipt");r=open_json(rp)
    need(sha(p)==r["new_blend_sha256"]and r["guide_source_sha256"]==gs,"Exact guide-only file")
    bpy.ops.wm.open_mainfile(filepath=str(p),use_scripts=False);bpy.context.view_layer.update();need(real_verify(bpy,rows,anchor,top)==r["proof"]and sha(src)==gs and sha(p)==r["new_blend_sha256"]and sha(rp)==rs,"Independent cold exact proof mismatch")
    new_json(new,{"exact_cold_review":True,"receipt_sha256":rs,"curve_count":12,"station_count":72,"art_accepted":False})
if __name__=="__main__":
    a=sys.argv[sys.argv.index("--")+1:]
    if len(a)==4 and a[0]=="stage":stage(*a[1:])
    elif len(a)==6 and a[0]=="cold":cold(*a[1:])
    else:raise ValueError("stage GUIDE_JSON SHA NEW_PRIVATE_DIR; cold GUIDE_JSON SHA EXISTING_DIR RECEIPT_SHA NEW_JSON")
