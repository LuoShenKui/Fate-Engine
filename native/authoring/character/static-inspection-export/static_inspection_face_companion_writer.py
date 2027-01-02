"""Explicit local face companion marker writer. No native/render authority.
Inputs are already independently captured/verified owner-local artifacts.
Never fabricate receipts, infer ownership, open Blender or alter base v1.
"""
import copy,json,math,os,stat,struct,tempfile
from pathlib import Path
from static_inspection_request import canonical,need,pin,sha,regular
from static_inspection_artist_revision import verify_existing_revision,FILES,LIMITS
from static_inspection_face_ownership import validate_table,derive_ownership
from static_inspection_raw_check import raw_check
from face_ownership_graph_contract import validate_raw,validate_evaluated
SCHEMA="fate.static-inspection.artist-face-companion.v1"
MARKER="artist-face-companion.json"
MiB=1024*1024
SPECS={"authored_source":(".blend",256*MiB),"raw_inventory":(".json",16*MiB),"raw_proposal":(".json",MiB),"declaration":(".json",MiB),"raw_point":(".json",16*MiB),"evaluated_values":(".json",16*MiB),"evaluated_parent_rows":(".json",64*MiB),"author_receipt":(".json",65536),"cold_receipt":(".json",65536),"selected_table":(".json",16*MiB),"derivative_receipt":(".json",65536),"marked_glb":(".glb",128*MiB)}
def strict_json(b):
    def pairs(items):
        d={}
        for k,v in items:need(k not in d,"duplicate companion evidence JSON");d[k]=v
        return d
    def invalid(_):raise ValueError("nonfinite companion evidence JSON")
    return json.loads(b,object_pairs_hook=pairs,parse_constant=invalid)
def parsed(b):
    v=strict_json(b);need(canonical(v)==b or canonical(v)+b"\n"==b,"exact canonical dependency JSON");return v
def flags(d):
    need(d["stageable"] is False and d["art_accepted"] is False,"no stage/art authority")
def geometry_mask(raw):
    # Same domain-separated actual scalar and oriented uint32 index bytes as native.
    # Existing base GLB uses baked world coordinates and identity nodes.
    n=struct.unpack_from("<I",raw,12)[0];d=json.loads(raw[20:20+n]);b=raw[28+n:]
    p=d["meshes"][0]["primitives"][0]
    def view(i):
        a=d["accessors"][i];v=d["bufferViews"][a["bufferView"]]
        return a["count"],b[v["byteOffset"]:v["byteOffset"]+v["byteLength"]]
    vc,scalar=view(p["attributes"]["_FATE_FACE_OWNERSHIP"]);ic,index=view(p["indices"])
    need(len(scalar)==vc*4 and len(index)==ic*4,"actual scalar/index byte budget")
    return sha(b"fate.static-inspection.geometry-mask.v1\n"+sha(raw).encode()+struct.pack("<II",vc,ic)+scalar+index)
def profile_check(data,marked_sha,geometry_sha,skin):
    j=strict_json(data)
    need(set(j)=={"schema","asset_sha256","geometry_mask_sha256","skin_material","ramp_policy","key_space","direction","tint_linear"} and j["schema"]=="fate.static-inspection.face-light.v1" and j["asset_sha256"]==marked_sha and j["geometry_mask_sha256"]==geometry_sha and j["skin_material"]==skin and j["ramp_policy"]=="existing_skin_ramp" and j["key_space"] in ("actor","world"),"exact separately selected FaceLight source/geometry/material")
    def vec(v,lo,hi):return type(v)is list and len(v)==3 and all(type(x) in (int,float) and math.isfinite(x) and lo<=x<=hi for x in v)
    need(vec(j["direction"],-1,1) and abs(math.hypot(*j["direction"])-1)<=.002 and (j["tint_linear"] is None or vec(j["tint_linear"],0,2)),"bounded explicit authored FaceLight profile")
def make_companion(base_marker,base_sha,paths,out,*,light=None):
    base_marker,out=Path(base_marker),Path(out);base=verify_existing_revision(base_marker,base_sha)
    need(type(paths)is dict and set(paths)==set(SPECS),"exact twelve explicitly selected scalar dependency paths")
    root=base_marker.parent;source=Path(base["source"]["path"]);request=Path(base["request"]["path"])
    need(out.is_absolute() and out.resolve()==out and out.is_dir() and stat.S_IMODE(out.stat().st_mode)==0o700 and not (out/MARKER).exists() and not out.is_relative_to(root) and not root.is_relative_to(out) and not source.is_relative_to(out) and not request.is_relative_to(out) and not out.is_relative_to(source.parent) and not out.is_relative_to(request.parent),"fresh private companion directory outside base/source/request trees")
    bc={k:regular(root/k,LIMITS[k]) for k in FILES}
    w=parsed(bc["measured.json"]);mask=parsed(bc["selection.json"]);original=bc["inspection.glb"]
    refs={};data={};seen={base_marker,source,request,out/MARKER};total=0
    for role,(ext,limit) in SPECS.items():
        p=Path(paths[role]);need(p.suffix==ext and p not in seen and not p.is_relative_to(root),"exact distinct dependency path outside base")
        b=regular(p,limit);seen.add(p);total+=len(b);need(total<=640*MiB,"bounded scalar dependency aggregate")
        refs[role]={"path":str(p),"sha256":sha(b),"size_bytes":len(b)};data[role]=b
    need(refs["authored_source"]["sha256"]!=base["source"]["sha256"] and refs["marked_glb"]["sha256"]!=base["files"]["inspection.glb"]["sha256"],"separate authored source and marked derivative")
    ar,cr=parsed(data["author_receipt"]),parsed(data["cold_receipt"])
    keys={"kind","mode","original_source_sha256","authored_source_sha256","declaration_sha256","actual_raw_point_sha256","actual_l2_values_sha256","actual_l2_parent_rows_sha256","original_full_l2_sha256","raw","graph_policy","actual_same_source_capture_no_clipping","cold_verified","stageable","art_accepted"}
    need(set(ar)==set(cr)==keys and ar["kind"]==cr["kind"]=="actual guarded technical reference POINT field, no art" and ar["mode"]=="author" and ar["cold_verified"] is False and cr["mode"]=="cold" and cr["cold_verified"] is True and {k:v for k,v in ar.items() if k not in ("mode","cold_verified")}=={k:v for k,v in cr.items() if k not in ("mode","cold_verified")},"actual independent author/cold receipt binding")
    flags(ar);flags(cr)
    need(cr["actual_same_source_capture_no_clipping"] is True and cr["original_source_sha256"]==base["source"]["sha256"] and cr["authored_source_sha256"]==refs["authored_source"]["sha256"] and cr["original_full_l2_sha256"]==base["roles"][0]["evaluated_sha256"],"exact original/derivative/evaluated source lineage")
    for key,role in (("declaration_sha256","declaration"),("actual_raw_point_sha256","raw_point"),("actual_l2_values_sha256","evaluated_values"),("actual_l2_parent_rows_sha256","evaluated_parent_rows")):
        need(cr[key]==refs[role]["sha256"],"actual captured artifact receipt pin")
    rawargs=dict(inventory_bytes=data["raw_inventory"],proposal_bytes=data["raw_proposal"],declaration_bytes=data["declaration"],actual_raw_values_bytes=data["raw_point"],inventory_sha256=refs["raw_inventory"]["sha256"],proposal_sha256=refs["raw_proposal"]["sha256"],declaration_sha256=refs["declaration"]["sha256"],actual_raw_values_sha256=refs["raw_point"]["sha256"])
    need(strict_json(data["raw_inventory"])["source_sha256"]==base["source"]["sha256"],"actual original raw inventory source")
    for role in ("raw_proposal","declaration","raw_point"):strict_json(data[role])
    need(validate_raw(**rawargs)==cr["raw"],"independent exact raw graph/declaration/field proof")
    values=parsed(data["evaluated_values"]);parents=parsed(data["evaluated_parent_rows"])
    graph=validate_evaluated(**rawargs,actual_triangle_rows=parents,actual_values=values,actual_evaluated_values_sha256=refs["evaluated_values"]["sha256"],full_eval_before_sha256=cr["original_full_l2_sha256"],full_eval_after_sha256=cr["original_full_l2_sha256"],independently_pinned_eval_sha256=base["roles"][0]["evaluated_sha256"],selection_bytes=bc["selection.json"],selection_sha256=base["files"]["selection.json"]["sha256"])
    need(graph==cr["graph_policy"],"independent actual evaluated full graph proof")
    table=parsed(data["selected_table"]);th=refs["selected_table"]["sha256"];wh=base["files"]["measured.json"]["sha256"];mh=base["files"]["selection.json"]["sha256"]
    t=validate_table(table,w,mask,th,wh,mh)
    need(table["authored_source_sha256"]==refs["authored_source"]["sha256"] and all(v==values[i] for i,v in t.items()) and len(t)==graph["selected_vertices"],"exact full evaluated point to selected source scalar")
    for triangle in w["surfaces"][0]["triangles"]:
        need([q["vertex"] for q in triangle["corners"]]==parents[triangle["triangle"]][1],"actual measured source triangle vertex order")
    n=struct.unpack_from("<I",original,12)[0];d=json.loads(original[20:20+n]);blob=original[28+n:];images={}
    for i,r in enumerate(base["roles"]):
        v=d["bufferViews"][d["images"][i]["bufferView"]];images[r["role"]]=blob[v["byteOffset"]:v["byteOffset"]+v["byteLength"]]
    actual,derivative=derive_ownership(original,w,mask,images,table,base["files"]["inspection.glb"]["sha256"],wh,mh,th)
    need(actual==data["marked_glb"],"actual existing marked GLB is exact append-only derivative")
    proof=raw_check(data["marked_glb"],w,images,skin_ownership=t)
    dr=parsed(data["derivative_receipt"])
    need(set(dr)=={"kind","author_receipt_sha256","cold_receipt_sha256","actual_full_field_sha256","actual_full_parent_sha256","independent_selected_counts","actual_skin_split_vertices","derivative","source_unchanged","native_verified","stageable","art_accepted"} and dr["kind"]=="actual private technical reference scalar derivative, not artist model" and dr["source_unchanged"] is True and dr["native_verified"] is False and dr["stageable"] is False and dr["art_accepted"] is False and dr["derivative"]==derivative and proof==derivative["actual_raw_proof"],"exact actual existing derivative raw receipt")
    need(dr["author_receipt_sha256"]==refs["author_receipt"]["sha256"] and dr["cold_receipt_sha256"]==refs["cold_receipt"]["sha256"] and dr["actual_full_field_sha256"]==refs["evaluated_values"]["sha256"] and dr["actual_full_parent_sha256"]==refs["evaluated_parent_rows"]["sha256"],"actual derivative captured source receipts")
    counts={k:graph[k] for k in ("selected_vertices","zero_vertices","core_vertices","transition_vertices","excluded_zero_corners")}
    need(dr["independent_selected_counts"]==counts and dr["actual_skin_split_vertices"]==proof["Skin"]["actual_unique_vertices"]-proof["Skin"]["ownership_source_vertices"],"actual derivative source/split proof")
    geometry=geometry_mask(actual);lightref=None
    if light is not None:
        lp,expected=Path(light[0]),light[1];need(lp.suffix==".json" and lp not in seen and not lp.is_relative_to(root) and pin(expected),"explicit independent selected profile")
        lb=regular(lp,16384);need(sha(lb)==expected and total+len(lb)<=640*MiB,"exact selected profile digest and budget")
        profile_check(lb,refs["marked_glb"]["sha256"],geometry,base["roles"][0]["material"]);lightref={"path":str(lp),"sha256":expected,"size_bytes":len(lb)}
        need(regular(lp,16384)==lb,"selected profile unchanged")
    need(verify_existing_revision(base_marker,base_sha)==base and all(regular(root/k,LIMITS[k])==bc[k] for k in FILES) and all(sha(regular(Path(refs[role]["path"]),SPECS[role][1]))==refs[role]["sha256"] for role in SPECS),"all independently verified base/companion inputs unchanged")
    if lightref is not None:need(sha(regular(Path(lightref["path"]),16384))==lightref["sha256"],"final immutable selected light profile pin")
    return {"schema":SCHEMA,"base":{"marker_sha256":base_sha,"source_sha256":base["source"]["sha256"],"selection_sha256":mh,"measured_witness_sha256":wh,"glb_sha256":base["files"]["inspection.glb"]["sha256"],"evaluated_skin_sha256":base["roles"][0]["evaluated_sha256"]},"skin_material":base["roles"][0]["material"],"geometry_mask_sha256":geometry,"scalar_dependencies":refs,"face_light_profile":lightref,"unsigned":True,"native_verified":False,"stageable":False,"art_accepted":False}
def publish_companion(base_marker,base_sha,paths,out,*,light=None):
    d=make_companion(base_marker,base_sha,paths,out,light=light);b=canonical(d);need(len(b)<=65536,"bounded marker")
    out=Path(out);p=out/MARKER;fd,name=tempfile.mkstemp(prefix=".face-companion-pending-",dir=out);tmp=Path(name);linked=False;identity=None
    try:
        with os.fdopen(fd,"wb") as f:f.write(b);f.flush();os.fsync(f.fileno())
        need(regular(tmp,65536)==b,"complete staged marker disk readback")
        st=tmp.stat();identity=(st.st_dev,st.st_ino);os.link(tmp,p,follow_symlinks=False);linked=True;tmp.unlink()
        fd=os.open(out,os.O_RDONLY|os.O_DIRECTORY)
        try:os.fsync(fd)
        finally:os.close(fd)
        need(regular(p,65536)==b,"actual marker disk readback")
    except Exception:
        if linked and p.exists():
            st=p.lstat()
            if (st.st_dev,st.st_ino)==identity:p.unlink()
        raise
    return sha(b)
