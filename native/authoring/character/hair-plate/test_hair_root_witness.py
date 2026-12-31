"""Actual synthetic selected-triangle workflow; separate cold open, no raster."""
import bpy,sys,json,hashlib,math,copy
from pathlib import Path
from mathutils import Vector
args=sys.argv[sys.argv.index("--")+1:];canonical,own,mode,root=Path(args[0]),Path(args[1]),args[2],Path(args[3])
sys.path.insert(0,str(canonical));sys.path.insert(0,str(own))
import fate_hair_plate as hp
import fate_hair_volume_lock as vol
import fate_hair_root_witness as witness
hp.register();vol.register();witness.register()
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def require(x,msg="test condition failed"):assert x,msg
def rejects(label,fn,expected,rows):
    try:fn()
    except ValueError as exc:
        require(expected.lower() in str(exc).lower(),f"{label}: expected {expected!r}, got {exc!r}");rows.append({"case":label,"reason":str(exc),"refused":True})
    else:raise AssertionError(f"{label}: unexpectedly accepted")
def op_reject(label,fn,rows):
    try:ret=fn()
    except RuntimeError as exc:rows.append({"case":label,"reason":str(exc),"refused":True});return
    require(ret=={"CANCELLED"},label);rows.append({"case":label,"refused":True})
def mesh(name,v,e,f):
    m=bpy.data.meshes.new(name);m.from_pydata(v,e,f);m.update();o=bpy.data.objects.new(name,m);bpy.context.scene.collection.objects.link(o);return o
def select(o):
    for x in bpy.context.selected_objects:x.select_set(False)
    o.select_set(True);bpy.context.view_layer.objects.active=o
def signature(s,scalp,guide):
    return hp.digest({"scene_objects":sorted(o.name for o in s.objects),"active":bpy.context.view_layer.objects.active.name,"cursor":list(s.cursor.location),"scalp_geometry":hp.mesh_snapshot(scalp)[2],"scalp_topology":witness.scalp_snapshot(scalp)[3],"scalp_face_selection":[p.select for p in scalp.data.polygons],"scalp_properties":sorted(scalp.keys()),"guide_source":vol.lock_source(guide)[0],"guide_properties":sorted(guide.keys()),"guide_selection":guide.select_get(),"scalp_selection":scalp.select_get()})
def setup():
    bpy.ops.wm.read_factory_settings(use_empty=True);s=bpy.context.scene
    scalp=mesh("SyntheticExplicitTriScalp",[(-.10,-.10,0),(.10,-.10,0),(.10,.10,0),(-.10,.10,0)],[],[(0,1,2),(0,2,3)])
    s.fate_hair_scalp=scalp;s.fate_hair_root_tolerance=.004
    vs=[];es=[];n=8
    for i,(x,y,z,rx,ry)in enumerate(((.015,-.01,.001,.009,.005),(.017,-.009,.018,.010,.006),(.020,-.007,.037,.008,.004),(.024,-.006,.052,.003,.002))):
        for j in range(n):
            q=2*math.pi*j/n;vs.append((x+rx*math.cos(q),y+ry*math.sin(q),z));es.append((i*n+j,i*n+(j+1)%n))
    guide=mesh("SyntheticExplicitArtistWire",vs,es,[])
    for i in range(4):guide.vertex_groups.new(name=f"{vol.SECTION}{i:03d}").add(list(range(i*n,(i+1)*n)),1.,"REPLACE")
    guide.vertex_groups.new(name=vol.SEAM).add([i*n for i in range(4)],1.,"REPLACE")
    mat=bpy.data.materials.new("SyntheticSelectedRootHairBase");mat["FateHairRole"]="HairBase";guide.data.materials.append(mat)
    select(guide);require(bpy.ops.fate_hair_volume.tag_guide()=={"FINISHED"});s.fate_hair_root_guide=guide
    select(scalp)
    for f in scalp.data.polygons:f.select=f.index==0
    s.cursor.location=(.015,-.010,.00005);bpy.context.view_layer.update()
    return s,scalp,guide

if mode=="create":
    root.mkdir(exist_ok=False);s,scalp,guide=setup();before=signature(s,scalp,guide)
    receipt=root/"selected-root-witness.json";require(bpy.ops.fate_hair_root.capture('EXEC_DEFAULT',filepath=str(receipt.resolve()))=={"FINISHED"});proof=json.loads(receipt.read_text());require(witness.review(s,guide,proof)==proof)
    require(proof["selected_triangle"]["polygon_index"]==0 and abs(sum(proof["barycentric_weights"])-1)<1e-12 and proof["root_center_anchor_distance_m"]<=.004 and proof["canonical_root_max_gap_m"]<=.004)
    require(proof["selected_root_witness_pass"] and not proof["nonroot_scalp_contact_reviewed"] and not proof["closed_loft_reviewed"])
    require(bpy.ops.fate_hair_root.review('EXEC_DEFAULT',filepath=str(receipt.resolve()))=={"FINISHED"})
    require(signature(s,scalp,guide)==before,"Capture/review mutated authored source")
    rows=[];old_sha=sha(receipt)
    op_reject("existing JSON no overwrite",lambda:bpy.ops.fate_hair_root.capture('EXEC_DEFAULT',filepath=str(receipt.resolve())),rows);require(sha(receipt)==old_sha and signature(s,scalp,guide)==before)
    # Exactly one explicitly selected triangle; no nearest face fallback.
    scalp.data.polygons[1].select=True;rejects("ambiguous selected faces",lambda:witness.selected_capture(bpy.context),"exactly one visible",rows);scalp.data.polygons[1].select=False
    scalp.data.polygons[0].select=False;rejects("no selected face",lambda:witness.selected_capture(bpy.context),"exactly one visible",rows);scalp.data.polygons[0].select=True
    cursor=list(s.cursor.location)
    rejects("different triangle outside explicit cursor",lambda:witness.capture(s,guide,1,cursor),"strictly inside",rows)
    rejects("cursor on triangle diagonal",lambda:witness.capture(s,guide,0,(0,0,0)),"strictly inside",rows)
    rejects("cursor away from triangle plane",lambda:witness.capture(s,guide,0,(.015,-.010,.001)),"triangle plane",rows)
    rejects("explicit far same triangle anchor",lambda:witness.capture(s,guide,0,(.08,-.08,0)),"anchor lies outside",rows)
    rejects("wrong triangle not root competition",lambda:witness.capture(s,guide,1,(-.07,.07,0)),"not an actual root-center nearest competitor",rows)
    rejects("unavailable face id",lambda:witness.capture(s,guide,99,cursor),"face index invalid",rows)
    q=mesh("SyntheticNonTriangleScalp",[(-.1,-.1,0),(.1,-.1,0),(.1,.1,0),(-.1,.1,0)],[],[(0,1,2,3)])
    s.fate_hair_scalp=q;rejects("no guessed n-gon diagonal",lambda:witness.capture(s,guide,0,cursor),"must already be a triangle",rows);s.fate_hair_scalp=scalp;bpy.data.objects.remove(q,do_unlink=True)
    # Stale exact scalp world transform, then raw topology with same points.
    old=scalp.location.copy();scalp.location.x=.001;bpy.context.view_layer.update();rejects("stale scalp transform",lambda:witness.review(s,guide,proof),"Stale selected scalp",rows);scalp.location=old;bpy.context.view_layer.update()
    oldmesh=scalp.data;other=bpy.data.meshes.new("TemporaryAlternateDiagonal");other.from_pydata([list(v.co)for v in oldmesh.vertices],[],[(0,1,3),(1,2,3)]);other.update();scalp.data=other;bpy.context.view_layer.update()
    rejects("stale raw scalp topology",lambda:witness.review(s,guide,proof),"Stale selected scalp",rows);scalp.data=oldmesh;bpy.data.meshes.remove(other);bpy.context.view_layer.update()
    co=guide.data.vertices[-1].co.copy();guide.data.vertices[-1].co.z+=.00001;guide.data.update();rejects("stale guide source",lambda:witness.review(s,guide,proof),"Stale selected root guide",rows);guide.data.vertices[-1].co=co;guide.data.update()
    tol=s.fate_hair_root_tolerance;s.fate_hair_root_tolerance=.006;rejects("stale tolerance",lambda:witness.review(s,guide,proof),"Stale selected root tolerance",rows);s.fate_hair_root_tolerance=tol
    bad=copy.deepcopy(proof);bad["barycentric_weights"][0]+=.01;bad["barycentric_weights"][1]-=.01;rejects("tampered normalized barycentric",lambda:witness.review(s,guide,bad),"stale/tampered",rows)
    bad=copy.deepcopy(proof);bad["reconstructed_anchor_world_m"][2]+=.0005;rejects("tampered world anchor",lambda:witness.review(s,guide,bad),"stale/tampered",rows)
    old=guide.location.copy();guide.location.z+=.03;bpy.context.view_layer.update();rejects("canonical root gap still enforced",lambda:witness.capture(s,guide,0,cursor),"not within the neutral scalp tolerance",rows);guide.location=old;bpy.context.view_layer.update()
    # Valid selected root can coexist with a later failed nonroot loft:
    # receipt explicitly does not certify nonroot intersections.
    blocked=mesh("SyntheticRootAndNonrootCollisionScalp",[(-.10,-.10,0),(.10,-.10,0),(.10,.10,0),(-.10,.10,0),(-.05,-.05,.03),(.05,-.05,.03),(.05,.05,.03),(-.05,.05,.03)],[],[(0,1,2),(0,2,3),(4,5,6),(4,6,7)])
    s.fate_hair_scalp=blocked;bpy.context.view_layer.update();root_only=witness.capture(s,guide,0,cursor)
    require(root_only["selected_root_witness_pass"] and not root_only["nonroot_scalp_contact_reviewed"]);rejects("canonical nonroot scalp rejection remains",lambda:vol.geometry(s,guide),"Non-root lock intersects",rows)
    s.fate_hair_scalp=scalp;bpy.data.objects.remove(blocked,do_unlink=True);bpy.context.view_layer.update()
    require(witness.review(s,guide,proof)==proof and signature(s,scalp,guide)==before)
    # Durable JSON bound: real malicious serialized inputs, not mocks.
    # An ordinary witness remains exactly the same UTF-8 pretty bytes.
    require(receipt.read_bytes()==witness.encode_witness(proof) and witness.read_witness(receipt)==proof)
    huge=copy.deepcopy(proof);huge["explicit_cursor_world_m"][0]=10**500
    huge_path=root/"malformed-huge-integer.json";huge_path.write_text(json.dumps(huge),encoding="utf-8")
    require(huge_path.stat().st_size<witness.MAX_WITNESS_BYTES)
    op_reject("actual huge decoded integer JSON",lambda:bpy.ops.fate_hair_root.review('EXEC_DEFAULT',filepath=str(huge_path.resolve())),rows)
    require("numeric token" in rows[-1].get("reason",""),rows[-1])
    rejects("direct huge integer cursor record",lambda:witness.review(s,guide,huge),"Malformed selected root witness",rows)
    enormous_float=copy.deepcopy(proof);enormous_float["explicit_cursor_world_m"][0]=1e300
    rejects("finite but unrepresentable Blender cursor",lambda:witness.review(s,guide,enormous_float),"Malformed selected root witness",rows)
    nonfinite=copy.deepcopy(proof);nonfinite["explicit_cursor_world_m"][0]=float('nan')
    nonfinite_path=root/"malformed-nonfinite.json";nonfinite_path.write_text(json.dumps(nonfinite),encoding="utf-8")
    op_reject("actual nonfinite JSON token",lambda:bpy.ops.fate_hair_root.review('EXEC_DEFAULT',filepath=str(nonfinite_path.resolve())),rows)
    require("Nonfinite numeric token" in rows[-1].get("reason",""),rows[-1])
    oversized=root/"oversized-input.json";oversized.write_bytes(b" "*(witness.MAX_WITNESS_BYTES+1))
    op_reject("actual over-budget read",lambda:bpy.ops.fate_hair_root.review('EXEC_DEFAULT',filepath=str(oversized.resolve())),rows)
    require("65536" in rows[-1].get("reason",""),rows[-1])
    require(signature(s,scalp,guide)==before and sha(receipt)==old_sha)
    # True dense connected planar scalp, not monkeypatch or forged array:
    # a local fine grid around the explicit root yields thousands of actual
    # canonical nearest competitor triangles. The surrounding coarse grid
    # retains one connected planar neutral source and all root guards pass.
    count=90;cx=.015;cy=-.010;extent=.0007
    xs=[-.10]+[cx-extent+2*extent*i/count for i in range(count+1)]+[.10]
    ys=[-.10]+[cy-extent+2*extent*i/count for i in range(count+1)]+[.10]
    nx=len(xs);dv=[(x,y,0.)for y in ys for x in xs];df=[]
    for j in range(len(ys)-1):
        for i in range(len(xs)-1):
            a=j*nx+i;b=a+1;c=b+nx;d=a+nx;df.extend(((a,b,c),(a,c,d)))
    dense=mesh("SyntheticDenseConnectedScalp",dv,[],df)
    chosen=2*((1+count//2)*(nx-1)+(1+count//2))
    center=sum((Vector(dv[v])for v in df[chosen]),Vector())/3
    s.fate_hair_scalp=dense;select(dense);s.cursor.location=center
    for p in dense.data.polygons:p.select=p.index==chosen
    bpy.context.view_layer.update()
    dense_record=witness.selected_capture(bpy.context)
    size=len((json.dumps(dense_record,sort_keys=True,indent=2,allow_nan=False)+"\n").encode("utf-8"))
    require(size>witness.MAX_WITNESS_BYTES and dense_record["selected_root_witness_pass"],f"Actual dense witness {size} bytes")
    # Actual capture operator must fail before creating anything; direct
    # review must also refuse a compressed/in-memory unpersistable record.
    refused=root/"dense-over-budget-capture.json"
    op_reject("actual dense scalp over-budget capture",lambda:bpy.ops.fate_hair_root.capture('EXEC_DEFAULT',filepath=str(refused.resolve())),rows)
    require("65536" in rows[-1].get("reason","") and not refused.exists(),rows[-1])
    rejects("actual dense in-memory review exceeds same serialized limit",lambda:witness.review(s,guide,dense_record),"65536 serialized bytes",rows)
    dense_metrics={"actual_scalp_vertices":len(dv),"actual_scalp_triangles":len(df),"actual_root_competitive_triangles":len(dense_record["canonical_competitive_triangle_ids"]),"actual_center_competitive_triangles":len(dense_record["actual_center_competitive_triangle_ids"]),"serialized_utf8_bytes":size,"output_exists":refused.exists(),"canonical_root_pass_before_size_gate":True}
    s.fate_hair_scalp=scalp;select(scalp);s.cursor.location=cursor;bpy.data.objects.remove(dense,do_unlink=True);bpy.context.view_layer.update()
    require(witness.review(s,guide,proof)==proof and signature(s,scalp,guide)==before and sha(receipt)==old_sha)
    # Companion lifecycle independent of existing HairPlate/VolumeLock.
    witness.unregister();require(vol.FATELOCK_PT_panel.is_registered and hasattr(bpy.types.Object,"fate_hair_plate"))
    witness.register();s.fate_hair_root_guide=guide;require(witness.review(s,guide,proof)==proof and signature(s,scalp,guide)==before)
    bpy.context.preferences.filepaths.save_version=0;blend=root/"Fate-SelectedHairRoot-synthetic.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(blend.resolve()),compress=True)
    report={"kind":"actual_blender_selected_hair_root_witness_create","blend_sha256":sha(blend),"witness_sha256":sha(receipt),"proof":proof,"source_signature":before,"actual_capture_review_operators":True,"source_unchanged":True,"canonical_nonroot_rejection_unchanged":True,"negative_cases":rows,"created_geometry":False,"durable_json_byte_limit_hardening":dense_metrics,"normal_utf8_capture_review_exact":True,"art_accepted":False,"native_signed":False}
    (root/"create-receipt.json").write_text(json.dumps(report,sort_keys=True,indent=2)+"\n");print("Actual selected root witness",len(rows),"negative cases",sha(blend))
elif mode=="cold":
    blend=root/"Fate-SelectedHairRoot-synthetic.blend";p=root/"selected-root-witness.json";rec=json.loads((root/"create-receipt.json").read_text());before=sha(blend);require(before==rec["blend_sha256"]and sha(p)==rec["witness_sha256"])
    bpy.ops.wm.open_mainfile(filepath=str(blend.resolve()),use_scripts=False);s=bpy.context.scene;guide=s.fate_hair_root_guide;scalp=s.fate_hair_scalp
    require(witness.review(s,guide,json.loads(p.read_text()))==rec["proof"]and signature(s,scalp,guide)==rec["source_signature"])
    require(bpy.ops.fate_hair_root.review('EXEC_DEFAULT',filepath=str(p.resolve()))=={"FINISHED"});require(sha(blend)==before and sha(p)==rec["witness_sha256"])
    (root/"cold-receipt.json").write_text(json.dumps({"kind":"actual_blender_selected_hair_root_witness_cold","blend_sha256":before,"create_receipt_sha256":sha(root/"create-receipt.json"),"exact_review_replayed":True,"source_and_witness_unchanged":True,"art_accepted":False,"native_signed":False},sort_keys=True,indent=2)+"\n");print("Actual selected root cold PASS",before)
else:raise ValueError(mode)
