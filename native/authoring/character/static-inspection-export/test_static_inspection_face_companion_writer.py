"""Pure synthetic closure mechanics only, no Blender or artist evidence."""
import copy,json,math,tempfile,unittest
from pathlib import Path
from static_inspection_request import canonical,sha,exclusive,SCHEMA
from static_inspection_export import export
from static_inspection_raw_check import raw_check
from static_inspection_artist_revision import publish_revision
from static_inspection_face_ownership import derive_ownership,SCHEMA as TABLE_SCHEMA,ATTRIBUTE
from static_inspection_face_companion_writer import make_companion,publish_companion,geometry_mask,MARKER
from face_ownership_graph_contract import validate_raw,validate_evaluated
from test_face_ownership_graph_contract import synthetic_evaluated,N
from test_static_inspection_export import fixture
def synthetic(root):
    src=root/"source";src.mkdir();out=root/"base";out.mkdir(mode=0o700);deps=root/"deps";deps.mkdir();comp=root/"companion";comp.mkdir(mode=0o700)
    source=src/"abstract.blend";source.write_bytes(b"pure synthetic base marker fixture, not Blender")
    kw=synthetic_evaluated();inv=json.loads(kw["inventory_bytes"]);prop=json.loads(kw["proposal_bytes"]);dec=json.loads(kw["declaration_bytes"]);rawpoint=json.loads(kw["actual_raw_values_bytes"])
    ss=sha(source.read_bytes());inv["source_sha256"]=ss;ib=canonical(inv)
    prop.update(source_sha256=ss,source_inventory_sha256=sha(ib));pb=canonical(prop)
    dec.update(source_sha256=ss,inventory_sha256=sha(ib),proposal_sha256=sha(pb));db=canonical(dec)
    rawpoint.update(source_sha256=ss,declaration_sha256=sha(db));rb=canonical(rawpoint)
    kw.update(inventory_bytes=ib,proposal_bytes=pb,declaration_bytes=db,actual_raw_values_bytes=rb,inventory_sha256=sha(ib),proposal_sha256=sha(pb),declaration_sha256=sha(db),actual_raw_values_sha256=sha(rb))
    mask=json.loads(kw["selection_bytes"]);mask["source_sha256"]=ss;mb=canonical(mask);kw.update(selection_bytes=mb,selection_sha256=sha(mb))
    graph=validate_evaluated(**kw);raw_result=validate_raw(ib,pb,db,rb,inventory_sha256=sha(ib),proposal_sha256=sha(pb),declaration_sha256=sha(db),actual_raw_values_sha256=sha(rb))
    w,_,images=fixture();w["source_sha256"]=ss;w["mask_sha256"]=sha(mb);w["evaluated_l2_sha256"]=mask["evaluated_l2_sha256"]
    # A pure periodic torus geometry model for the independent graph fixture,
    # not actual DCC geometry or a claimed source measurement.
    n=4*N;corners=[]
    for i in range(n*n):
        u=2*math.pi*(i%n)/n;v=2*math.pi*(i//n)/n;rr=.12+.035*math.cos(v)
        corners.append({"vertex":i,"position":[rr*math.cos(u),rr*math.sin(u),.035*math.sin(v)],"normal":[0,0,1],"uv":[(i%n)/n,(i//n)/n]})
    rows=kw["actual_triangle_rows"]
    w["surfaces"][0]["source_triangle_count"]=len(rows)
    w["surfaces"][0]["triangles"]=[{"triangle":i,"corners":[dict(corners[v]) for v in vs]} for i,(_,vs) in enumerate(rows)]
    wb=canonical(w);raw,ser=export(w,mask,images)
    req={"schema":SCHEMA,"source_sha256":ss,"skin_raw_faces":list(range(len(inv["raw_faces"]))),"roles":[{"role":s["role"],"object":s["node"],"material":s["material"],"raw_sha256":"a"*64,"evaluated_sha256":w["evaluated_l2_sha256"],"png_sha256":s["image_sha256"],"raw_face_count":len(inv["raw_faces"]) if i==0 else s["source_triangle_count"]} for i,s in enumerate(w["surfaces"])]}
    request=src/"request.json";exclusive(request,canonical(req))
    receipt={"kind":"local unsigned static inspection","source_sha256":ss,"request_sha256":sha(canonical(req)),"mask_sha256":sha(mb),"witness_sha256":sha(wb),"serializer":ser,"actual_raw_proof":raw_check(raw,w,images),"native_verified":False,"stageable":False,"art_accepted":False}
    for name,b in (("selection.json",mb),("measured.json",wb),("inspection.glb",raw),("receipt.json",canonical(receipt))):exclusive(out/name,b)
    base_sha=publish_revision(source,request,sha(canonical(req)),out,{"pivot":[0,0,0],"radius":.9,"front":"+z"})
    authored=b"pure synthetic derivative fixture, not Blender";vh=sha(canonical(kw["actual_values"]));ph=sha(canonical(rows));authsha=sha(authored)
    a={"kind":"actual guarded technical reference POINT field, no art","mode":"author","original_source_sha256":ss,"authored_source_sha256":authsha,"declaration_sha256":sha(db),"actual_raw_point_sha256":sha(rb),"actual_l2_values_sha256":vh,"actual_l2_parent_rows_sha256":ph,"original_full_l2_sha256":w["evaluated_l2_sha256"],"raw":raw_result,"graph_policy":graph,"actual_same_source_capture_no_clipping":True,"cold_verified":False,"stageable":False,"art_accepted":False}
    c=dict(a,mode="cold",cold_verified=True);ab=canonical(a);cb=canonical(c)
    table={"schema":TABLE_SCHEMA,"source_sha256":ss,"authored_source_sha256":authsha,"evaluated_l2_sha256":w["evaluated_l2_sha256"],"mask_sha256":sha(mb),"witness_sha256":sha(wb),"attribute":ATTRIBUTE,"authored_attribute":"PureSyntheticField","rows":[[i,v] for i,v in enumerate(kw["actual_values"])]}
    tb=canonical(table);marked,derivative=derive_ownership(raw,w,mask,images,table,sha(raw),sha(wb),sha(mb),sha(tb));proof=derivative["actual_raw_proof"]["Skin"]
    d={"kind":"actual private technical reference scalar derivative, not artist model","author_receipt_sha256":sha(ab),"cold_receipt_sha256":sha(cb),"actual_full_field_sha256":vh,"actual_full_parent_sha256":ph,"independent_selected_counts":{k:graph[k] for k in ("selected_vertices","zero_vertices","core_vertices","transition_vertices","excluded_zero_corners")},"actual_skin_split_vertices":proof["actual_unique_vertices"]-proof["ownership_source_vertices"],"derivative":derivative,"source_unchanged":True,"native_verified":False,"stageable":False,"art_accepted":False}
    data={"authored_source":authored,"raw_inventory":ib,"raw_proposal":pb,"declaration":db,"raw_point":rb,"evaluated_values":canonical(kw["actual_values"]),"evaluated_parent_rows":canonical(rows),"author_receipt":ab,"cold_receipt":cb,"selected_table":tb,"derivative_receipt":canonical(d),"marked_glb":marked}
    paths={}
    for k,v in data.items():
        p=deps/(k+(".blend" if k=="authored_source" else ".glb" if k=="marked_glb" else ".json"));exclusive(p,v);paths[k]=p
    return out/"artist-revision.json",base_sha,paths,comp
class Test(unittest.TestCase):
    def test_abstract_complete_closure(self):
        with tempfile.TemporaryDirectory() as d:
            base,bs,paths,out=synthetic(Path(d))
            before=base.read_bytes();m=make_companion(base,bs,paths,out)
            self.assertEqual(m["geometry_mask_sha256"],geometry_mask(paths["marked_glb"].read_bytes()))
            self.assertEqual(m["base"]["marker_sha256"],bs);self.assertIsNone(m["face_light_profile"])
            self.assertTrue(m["unsigned"]);self.assertFalse(m["native_verified"] or m["stageable"] or m["art_accepted"])
            # Explicit profile selected by independent pin; wrong binding refuses.
            profile=Path(d)/"profile.json"
            v={"schema":"fate.static-inspection.face-light.v1","asset_sha256":"0"*64,"geometry_mask_sha256":m["geometry_mask_sha256"],"skin_material":m["skin_material"],"ramp_policy":"existing_skin_ramp","key_space":"actor","direction":[0,0,1],"tint_linear":None}
            profile.write_bytes(canonical(v))
            with self.assertRaises(ValueError):make_companion(base,bs,paths,out,light=(profile,sha(profile.read_bytes())))
            v["asset_sha256"]=m["scalar_dependencies"]["marked_glb"]["sha256"];profile.write_bytes(canonical(v))
            mh=publish_companion(base,bs,paths,out,light=(profile,sha(profile.read_bytes())))
            self.assertEqual(sha((out/MARKER).read_bytes()),mh);self.assertEqual(base.read_bytes(),before)
            with self.assertRaises(ValueError):publish_companion(base,bs,paths,out)
    def test_refusals_no_marker(self):
        with tempfile.TemporaryDirectory() as d:
            base,bs,paths,out=synthetic(Path(d))
            with self.assertRaises(ValueError):make_companion(base,"0"*64,paths,out)
            missing=dict(paths);missing.pop("raw_point")
            with self.assertRaises(ValueError):make_companion(base,bs,missing,out)
            original=paths["selected_table"].read_bytes();t=json.loads(original);t["rows"][0][1]=.5;paths["selected_table"].write_bytes(canonical(t))
            with self.assertRaises(ValueError):publish_companion(base,bs,paths,out)
            self.assertFalse((out/MARKER).exists());paths["selected_table"].write_bytes(original)
            original=paths["cold_receipt"].read_bytes();paths["cold_receipt"].write_bytes(paths["author_receipt"].read_bytes())
            with self.assertRaises(ValueError):publish_companion(base,bs,paths,out)
            self.assertFalse((out/MARKER).exists());paths["cold_receipt"].write_bytes(original)
if __name__=="__main__":unittest.main()
