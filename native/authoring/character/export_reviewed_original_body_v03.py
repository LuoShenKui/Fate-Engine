"""Exact B05→V02→V03 mapped pelvis support export; diagnostic only."""
import json
from pathlib import Path
from functools import partial
from collections import Counter
import sys
import bpy
ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT))
from export_reviewed_original_body_v02 import main,content,rest,sha,expect,verify_map

def verify_v03(old,new,rig,newrig,m,r,*,previous_study,previous_map,previous_receipt,previous_study_sha,previous_map_sha,previous_receipt_sha):
    expect(sha(previous_study)==previous_study_sha and sha(previous_map)==previous_map_sha and
           sha(previous_receipt)==previous_receipt_sha and previous_map_sha==m["upstream_v02_map_sha256"] and
           previous_study_sha==m["old_asset_binary_sha256"]==r["old_source_blend_sha256"],
           "Exact independently reviewed predecessor files required")
    pm=json.loads(previous_map.read_text());pr=json.loads(previous_receipt.read_text())
    with bpy.data.libraries.load(str(previous_study),link=False) as (a,b):
        name="Fate_OriginalBody_Authoring_v02_UNAPPROVED"
        expect(name in a.objects,"Actual V02 source missing");b.objects=[name]
    mid=b.objects[0];midrig=mid.modifiers[0].object
    upstream=verify_map(old,mid,rig,midrig,pm,pr)
    a,aw=content(old,rig);b,bw=content(mid,midrig);c,cw=content(new,newrig)
    expect(a==m["original_b05_source_stream_digests"] and b==m["old_source_stream_digests"]==r["old_source_stream_digests"] and
           c==m["candidate_stream_digests"]==r["candidate_stream_digests"],"Actual chained original/V02/V03 streams mismatch")
    expect(rest(rig)==rest(midrig)==rest(newrig)==m["rig_rest_signature"]==r["rig_rest_signature"],"Named original rest rig changed")
    expect(all(r[k] is True for k in ("strict_zero_skin_and_garment_contact_pass","whole_body_skin_pose_gate_pass",
           "global_all_body_orientation_pass","old_new_protected_pose_matrices_exact_all66","all_v02_arm_support_weights_exact","all_existing_weights_outside_hip_columns_exact")) and
           r["native_admitted"] is False and r["visual_accepted"] is False and m["native_admitted"] is False,
           "Require explicit independent DCC V03 full-body pose proof, not native approval")
    expect(len(old.data.vertices)==2484 and len(mid.data.vertices)==m["old_vertices_exact"]==r["old_vertices"]==2708 and
           len(new.data.vertices)==r["new_vertices"]==2964,"Original chained topology cardinality mismatch")
    interp={int(k):v for k,v in m["new_vertex_interpolation"].items()}
    expect(set(interp)==set(range(2708,2964)),"Incomplete hip vertex map")
    keys=old.data.shape_keys.key_blocks
    expect(list(keys.keys())==list(mid.data.shape_keys.key_blocks.keys())==list(new.data.shape_keys.key_blocks.keys()),"Original three identity keys changed")
    for p in (old,mid,new):
        expect(len(p.data.uv_layers)==1 and p.data.uv_layers[0].name=="Fate_Original_Body_Paint_UV","Original named UV chart changed")
    for k in keys.keys():
        x=mid.data.shape_keys.key_blocks[k];y=new.data.shape_keys.key_blocks[k]
        expect(x.value==y.value==0. and all(x.data[i].co==y.data[i].co for i in range(2708)),"Old V02 identity endpoint changed")
        for i,(a0,b0,t) in interp.items():
            expect(type(a0) is int and type(b0) is int and 0<=a0<2708 and 0<=b0<2708 and a0!=b0 and t in (1/3,1/2,2/3),"Invalid hip support map")
            expect(x.data[a0].co.lerp(x.data[b0].co,t)==y.data[i].co,"Actual hip endpoint interpolation mismatch")
    # Independently compose the source lineage rather than treating old indices
    # as unchanged runtime identifiers.
    mix={int(i):{int(a):float(w) for a,w in v} for i,v in m["composed_added_vertex_original_b05_barycentric_sources"].items()}
    expect(set(mix)==set(range(2484,2964)),"Incomplete composed original barycentric map")
    oldmix={int(i):{a:1-t,b:t} for i,(a,b,t) in pm["new_vertex_interpolation"].items()}
    def row(i):return oldmix.get(i,{i:1.})
    for i in mix:
        if i<2708:computed=row(i)
        else:
            a0,b0,t=interp[i];computed={}
            for v,w in row(a0).items():computed[v]=computed.get(v,0.)+(1-t)*w
            for v,w in row(b0).items():computed[v]=computed.get(v,0.)+t*w
        expect(computed.keys()==mix[i].keys() and all(abs(w-mix[i][v])<=1e-15 for v,w in computed.items()),"V03 composed B05 vertex lineage mismatch")
    delta={i:w for i,w in enumerate(cw) if i>=2708 or w!=bw[i]}
    expect(delta=={int(i):w for i,w in m["generated_candidate_weight_rows_for_changed_old_and_new_vertices"].items()} and len(delta)==384,"Actual hip skin rows differ")
    expect({i:w for i,w in enumerate(cw) if i>=2484 or w!=aw[i]}=={int(i):w for i,w in m["composed_generated_weight_rows_relative_original_b05"].items()},"Chained original authored weights differ")
    bones=set(rig.data.bones.keys());hip={"Fate_Pelvis","Fate_Thigh.L","Fate_Thigh.R"}
    for i,w in enumerate(cw):
        deform={n:v for n,v in w.items() if n in bones and v>0}
        expect(len(deform)<=4 and abs(sum(deform.values())-1.)<1e-5,"V03 weight normalization/max4 differs")
        if i<2708:
            expect(all(w.get(n,0.)==bw[i].get(n,0.) for n in set(w)|set(bw[i]) if n not in hip),"Unreviewed old non-hip semantics changed")
    expect(all(cw[i]==bw[i] for i in m["shared_crotch_vertex_ids_preserved"]),"Shared crotch seam weights changed")
    owners=m["new_face_source_indices"]
    expect(len(owners)==len(new.data.polygons)==3064 and set(owners)==set(range(len(mid.data.polygons))) and
           [pm["new_face_source_indices"][i] for i in owners]==m["new_face_original_b05_lineage"],"Chained original face lineage mismatch")
    affected={i for i,v in Counter(owners).items() if v>1}
    expect(len(affected)==192 and all(v in (1,2,3) for v in Counter(owners).values()),"Unexpected hip support strip split")
    changed={v for i in affected for v in mid.data.polygons[i].vertices}
    n0=mid.data.uv_layers[0];n1=new.data.uv_layers[0];unaffected_normals=0
    for p,fi in zip(new.data.polygons,owners):
        q=mid.data.polygons[fi]
        expect(p.use_smooth==q.use_smooth and p.material_index==q.material_index,"Old source material/shading changed")
        uv={mid.data.loops[i].vertex_index:n0.data[i].uv.copy() for i in q.loop_indices}
        for i in p.loop_indices:
            v=new.data.loops[i].vertex_index
            if v<2708:
                expect(v in uv,"Unowned original V02 corner");target=uv[v]
            else:
                a0,b0,t=interp[v];expect(a0 in uv and b0 in uv,"Unowned hip subdivision corner");target=uv[a0].lerp(uv[b0],t)
            expect((target-n1.data[i].uv).length<1e-7,"New UV corner differs from exact source face interpolation")
        if fi not in affected:
            expect(tuple(p.vertices)==tuple(q.vertices),"Unsplit V02 face changed")
            if not any(v in changed for v in q.vertices):
                for i,j in zip(q.loop_indices,p.loop_indices):
                    expect((mid.data.corner_normals[i].vector-new.data.corner_normals[j].vector).length<=2e-6,"Unexpected non-hip corner normal change")
                    unaffected_normals+=1
    return {"original_B05_to_V02_proof":upstream,"old_and_new_identity_interpolation_exact":True,
        "composed_original_source_lineage_exact":True,"composed_original_weight_rows_exact":864,
        "previous_study_sha256":previous_study_sha,"previous_map_sha256":previous_map_sha,"previous_receipt_sha256":previous_receipt_sha,
        "explicit_hip_weight_rows":len(delta),"explicit_split_face_owners":len(affected),
        "unaffected_normal_corners_verified":unaffected_normals,"global_body_orientation_accepted":True,
        "native_global_skin_admitted":False,"physical_collision_region_requires_recook":True}

if __name__=="__main__":
    a=sys.argv[sys.argv.index("--")+1:]
    expect(len(a)==13,"V03 study/map/receipt/hashes/output followed by exact V02 study/map/receipt/hashes")
    verify=partial(verify_v03,previous_study=Path(a[7]),previous_map=Path(a[8]),previous_receipt=Path(a[9]),
                   previous_study_sha=a[10],previous_map_sha=a[11],previous_receipt_sha=a[12])
    main(Path(a[0]),Path(a[1]),Path(a[2]),*a[3:6],Path(a[6]),version="v03",verify=verify)
