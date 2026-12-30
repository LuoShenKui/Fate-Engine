"""Explicit separate F02 asymmetric fringe technical composition on exact L04/V03."""
import argparse,json,tempfile
from pathlib import Path
from review_original_hair_l04_composition import compact_graph,material,ROLE
from preflight_original_dcc_glb import GLB,expect,report
from migrate_original_full_head_expressions import nodes,primitive,stream,rig,same_base
from prove_original_dcc_uv0 import runtime_stream
from review_original_body_v02_composition import exact,enc,sha,collision_corners

L04="a4ce6bc2d152433a75b987495c1ff64f38a9e5ef9a408d7c8c1daca21a0d331a"
BASE="61cfcace6137ef3c208487ca94add04c5114dc686724ce4a9994a062dbf54b96"
F02="140b6999c64c21911f1f9c1273d5910a364641171941ef17fd131b7f130de38d"
NEW="Fate_Hair_AsymmetricFringe_Study"
WRAP="Fate_Hair_BackSideShell_Study"
RETIRED={f"Fate_Fringe_{i:02d}"for i in range(7)}

def inspect(args):
    previous=json.loads(exact(args.bound/"receipt.json",args.bound_receipt_sha256))
    base=exact(args.bound/"character.glb",BASE);old=exact(args.legacy,L04)
    expect(previous["kind"]=="unsigned_L04_hair_on_original_V03_technical_diagnostic" and previous["glb_sha256"]==BASE and
           previous["study_glb_sha256"]==L04 and previous["original_v3_expression_semantics_exact"] and
           previous["V03_physical_body_collision_region_exact"] and previous["visual_accepted"] is False,"Exact prior separate L04/V03 source required")
    source=exact(args.study/"candidate.glb",F02)
    sr=json.loads(exact(args.study/"study-receipt.json",args.study_sha256))
    cr=json.loads(exact(args.study/"contact-review.json",args.contact_sha256))
    uv=json.loads(exact(args.study/"uv0-contact-correspondence.json",args.uv_sha256))
    rm=json.loads(exact(args.study/"native-contact-map.json",args.root_sha256))
    expect(sr["kind"]=="unsigned_unaccepted_artist_fringe_study" and sr["source_glb_sha256"]==L04 and
           sr["source_contact_sha256"]==previous["contact_receipt_sha256"] and sr["study_glb_sha256"]==cr["study_glb_sha256"]==uv["glb_sha256"]==rm["study_glb_sha256"]==F02 and
           set(sr["old_hair_roles"])==RETIRED and sr["new_hair_node"]==NEW and sr["canonical_material"]==ROLE and
           all(q["visual_accepted"] is False and q["signed_runtime"] is False for q in (sr,cr,uv,rm)) and
           cr["full_hair_contact_gate"] and cr["verified_non_target_streams_exact"] and len(cr["cases"])==108 and cr["lower_layer_pairs"]==0,
           "Exact independently reviewed F02 source contact required; visual acceptance false")
    expect(len(uv["meshes"])==1 and uv["source_applied_blend_sha256"]==sr["applied_blend_sha256"]==rm["source_blend_sha256"] and
           uv["contact_receipt_sha256"]==rm["contact_receipt_sha256"]==args.contact_sha256 and rm["uv0_receipt_sha256"]==args.uv_sha256,
           "Exact F02 authored UV/root provenance required")
    u=uv["meshes"][0]
    expect(u["export_node"]==NEW and u["canonical_material"]==ROLE and u["material_role"]=="HairBase" and u["status"]=="verified" and
           u["export_vertex_count"]==1252 and u["export_triangle_count"]==2496 and u["source_corner_count"]==7488 and
           u["split_source_vertex_count"]==0 and rm["kind"]=="fate.original.fringe-contact-map.v1" and
           rm["export_node"]==NEW and rm["canonical_material"]==ROLE and rm["export_stream_sha256"]==u["export_stream_sha256"] and
           rm["root_contact_policy"]=="cap_only_all_triangle_vertices_near_artist_root_points" and rm["root_distance_m"]==.015 and
           len(rm["source_root_vertices"])==len(rm["export_root_vertices"])==30 and
           len(rm["export_to_source_vertex"])==1252,"Actual F02 source/root identity mismatch")
    a,b,c=map(GLB,(base,old,source))
    expect(rig(a)==rig(b)==rig(c) and material(a,ROLE)==material(b,ROLE)==material(c,ROLE),"Original named rig or HairBase material changed")
    an,bn,cn=nodes(a),nodes(b),nodes(c)
    expect(set(cn)==set(bn)-RETIRED|{NEW} and RETIRED<=set(an) and NEW not in an and WRAP in an and WRAP in cn,
           "Exact seven old fringe owners, preserved wrap and one new fringe required")
    for n in RETIRED:same_base(a,b,n)
    for n in set(bn)-RETIRED:same_base(b,c,n)
    same_base(a,b,WRAP)
    raw_uv=runtime_stream(c,NEW,ROLE)[0]
    expect(all(raw_uv[k]==u[k]for k in raw_uv),"Actual F02 UV stream differs")
    _,nn,nm,np=primitive(c,NEW)
    expect(set(nn)=={"mesh","name","skin"} and nn["skin"]==0 and set(nm)<={"name","primitives"} and not np.get("targets") and
           set(np["attributes"])=={"POSITION","NORMAL","TEXCOORD_0","JOINTS_0","WEIGHTS_0"},"Unexpected F02 mesh/skin/morph metadata")
    palette=[c.doc["nodes"][i]["name"]for i in c.doc["skins"][0]["joints"]]
    ws=stream(c,np["attributes"]["WEIGHTS_0"])[2];js=stream(c,np["attributes"]["JOINTS_0"])[2]
    expect(all(sum(w>0 for w in row)==1 and sum(row)==1 and all(w==0 or palette[j]=="Fate_Head" for j,w in zip(jr,row))for jr,row in zip(js,ws)),
           "Expected exact 100% original named Head rigid fringe")
    result,g=compact_graph(a,c,RETIRED,NEW,ROLE)
    expect(runtime_stream(g,NEW,ROLE)[0]["export_stream_sha256"]==u["export_stream_sha256"] and
           collision_corners(a,[.45,1.05,.23])==collision_corners(g,[.45,1.05,.23]),"Fringe changed UV or V03 physical body region")
    same_base(a,g,WRAP)
    pre=report(result);expect(pre["checks_pass"],"New exact F02 composed GLB preflight rejected")
    rec={"schema":1,"kind":"unsigned_F02_fringe_on_L04_V03_technical_diagnostic","source_glb_sha256":BASE,"glb_sha256":sha(result),
         "prior_L04_receipt_sha256":args.bound_receipt_sha256,"legacy_L04_glb_sha256":L04,"study_glb_sha256":F02,"study_receipt_sha256":args.study_sha256,
         "contact_receipt_sha256":args.contact_sha256,"uv0_receipt_sha256":args.uv_sha256,"root_map_sha256":args.root_sha256,
         "retired_fringe_nodes":sorted(RETIRED),"new_hair_node":NEW,"new_material_role":ROLE,"new_semantic_skin_nodes":["Fate_Head"],
         "retained_other_meshes_exact":len(an)-len(RETIRED),"original_named_rest_rig_exact":True,"rig_rest_preserved":True,
         "all_original_material_images_exact":True,"original_binary_prefix_exact":True,"original_v3_expression_semantics_exact":True,
         "L04_wrap_exact":True,"V03_physical_body_collision_region_exact":True,"new_fringe_UV0_stream_sha256":u["export_stream_sha256"],
         "old_fringe_mesh_owners_retired":True,"changed_node_mesh_graph_semantic_remap":True,"source_contact_verified":True,
         "combined_hair_contact_verified":False,"native_cook_verified":False,"visual_accepted":False,"automatic_signing":False,
         "diagnostic_only":True,"preflight":pre}
    rec["approval_sha256"]=sha(enc(rec));return result,rec

def run(args):
    raw,rec=inspect(args)
    if args.command=="review":
        with args.review_file.open("xb")as f:f.write(enc(rec))
        return rec
    expect(json.loads(args.review_file.read_text())==rec and rec["approval_sha256"]==args.approve_review_sha256,"Explicit exact F02 diagnostic approval required")
    out=args.output.absolute()
    expect(out.parent.is_dir() and not out.exists() and not out.is_symlink() and
           all(not out.resolve().is_relative_to(p.resolve())for p in (args.bound,args.study,args.legacy.parent)),"Choose new isolated diagnostic output")
    with tempfile.TemporaryDirectory(prefix=".fate-F02-",dir=out.parent)as t:
        stage=Path(t);(stage/"character.glb").write_bytes(raw);(stage/"receipt.json").write_bytes(enc(rec))
        expect(inspect(args)[1]==rec,"Reviewed exact inputs changed")
        out.mkdir();moved=[]
        try:
            for p in stage.iterdir():dest=out/p.name;p.rename(dest);moved.append(dest)
        except BaseException:
            for p in reversed(moved):p.rename(stage/p.name)
            out.rmdir();raise
    return rec

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("command",choices=("review","apply"))
    for k in ("bound","legacy","study","review-file"):p.add_argument("--"+k,required=True,type=Path)
    for k in ("bound-receipt-sha256","study-sha256","contact-sha256","uv-sha256","root-sha256"):p.add_argument("--"+k,required=True)
    p.add_argument("--output",type=Path);p.add_argument("--approve-review-sha256")
    try:print(json.dumps(run(p.parse_args()),indent=2))
    except (ValueError,KeyError,OSError,TypeError)as e:p.exit(1,f"F02 diagnostic rejected: {e}\n")
