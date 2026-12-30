"""Explicit diagnostic original Body-v02 GLB revision; no original asset edits.

Verify actual exported source/skin/normal/identity correspondence and prior
reviewed full-head+apparel asset. Preserve original material/texture contract;
derive and compare physical body-region triangles by semantic corners rather
than copying old runtime indices. New candidate remains unapproved.
"""
import argparse
from collections import Counter
import copy
import hashlib
import json
import math
from pathlib import Path
import struct
import tempfile

from preflight_original_dcc_glb import GLB,expect,report
from migrate_original_full_head_expressions import Append,primitive,stream,rig,same_base
from recover_original_physical_template import hash_file

HEAD_APPAREL_SHA="76189e9dd3946086fcbb5f08560ae96ac73e2e7e5e38c606e96219eb7dabdf64"
PHYSICAL_PROJECT="8f3dd444a0dd81fabb98ae482856447095bb3ec0575dbc35bd0ffd0b66752c40"
PHYSICAL_MATERIAL="6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f"
BODY="Fate_BaseBody_v01"
KEYS=["FATE_ID_BodyWaist","FATE_ID_BodyShoulder","FATE_ID_BodyLegBuild"]

def sha(b):return hashlib.sha256(b).hexdigest()
def enc(v):return (json.dumps(v,sort_keys=True,indent=2,allow_nan=False)+"\n").encode()
def exact(p,digest):
    expect(p.is_file() and not p.is_symlink() and 0<p.stat().st_size<=64*1024*1024,"Expected bounded ordinary exact reviewed file")
    data=p.read_bytes();expect(sha(data)==digest,f"Approved digest mismatch {p.name}");return data

def body_material(g):
    _,_,_,p=primitive(g,BODY)
    m=copy.deepcopy(g.doc["materials"][p["material"]])
    expect(m["name"]=="Fate_BaseBody_Neutral","Original canonical body material name mismatch")
    t=m["pbrMetallicRoughness"]["baseColorTexture"];expect(t.get("texCoord",0)==0,"Original body UV0 required")
    tx=copy.deepcopy(g.doc["textures"][t.pop("index")]);i=g.doc["images"][tx.pop("source")]
    v,off,size=g.view(i["bufferView"])
    expect(set(tx)<={"sampler"},"Unsupported original body texture extension")
    sampler=g.doc["samplers"][tx["sampler"]] if "sampler" in tx else None
    return m,sampler,i["mimeType"],sha(g.buf[off:off+size]),i.get("name")

def collision_corners(g,bounds):
    _,_,m,p=primitive(g,BODY)
    a={k:stream(g,i)[2] for k,i in p["attributes"].items()}
    positions=a["POSITION"];indices=[x[0] for x in stream(g,p["indices"])[2]]
    targets=[stream(g,t["POSITION"])[2] for t in p["targets"]]
    expect(m["extras"]["targetNames"]==KEYS and len(targets)==3,"Original three body identity endpoints required")
    def corner(i):return tuple((tuple(a[k][i]) for k in sorted(a)))+tuple(t[i] for t in targets)
    faces=Counter()
    for j in range(0,len(indices),3):
        ix=indices[j:j+3];v=[positions[i] for i in ix]
        if max(x[1] for x in v)>bounds[0] and min(x[1] for x in v)<bounds[1] and min(abs(x[0]) for x in v)<bounds[2]:
            c=[corner(i) for i in ix];faces[min(tuple(c[i:]+c[:i]) for i in range(3))]+=1
    expect(faces,"Original physical body collision region missing")
    return faces

def inspect(args):
    br=json.loads(exact(args.bound/"receipt.json",args.bound_receipt_sha256))
    target=exact(args.bound/"character.glb",br["glb_sha256"])
    expect(sha(target)==HEAD_APPAREL_SHA and br["kind"]=="unsigned_original_B05_apparel_delta_on_verified_v3" and
           br["all_other_GLTF_metadata_and_accessors_exact"] and br["authored_v3_expression_exact"],
           "Expected exact prior independently verified full-head+apparel diagnostic")
    er=json.loads(exact(args.export/"body-export-receipt.json",args.export_receipt_sha256))
    cr=json.loads(exact(args.correspondence,args.correspondence_sha256))
    source=exact(args.export/"body-v02.glb",er["body_glb_sha256"])
    expect(er["kind"]=="explicit_original_body_v02_diagnostic_export" and cr["kind"]=="body_v02_actual_source_to_export_correspondence" and
           cr["body_glb_sha256"]==sha(source) and cr["artist_map_sha256"]==er["artist_map_sha256"] and
           er["rig_rest_preserved"] and er["native_admitted"] is False and er["proof"]["global_body_orientation_accepted"] is False and
           cr["exact_source_position_uv_triangles"] and cr["max_semantic_weight_error"]==0 and
           cr["max_normal_vector_error_after_exporter_rounding"]==0 and cr["max_identity_endpoint_delta_error_m"]==0 and
           cr["native_admitted"] is False,"Explicit body source/export proof missing or falsely claimed global acceptance")
    a,b=map(GLB,(target,source))
    expect(rig(a)==rig(b),"New diagnostic body skeleton/inverse bind palette differs from exact original")
    expect(body_material(a)==body_material(b),"Actual body export changed original material/sampler/image/texture contract")
    # Verify historical physical role comes from exact recovered owning
    # template, no authored cage or explicit numeric body ownership to rebind.
    rr=json.loads((args.physical_template/"recovery-receipt.json").read_text())
    pp=args.physical_template/rr["project"]
    expect(hash_file(pp)==rr["files"][rr["project"]]["sha256"]==PHYSICAL_PROJECT,"Historical physical template digest mismatch")
    actor=json.loads(pp.read_text())["character"]
    mp=args.physical_template/actor["material_profile"]["path"]
    expect(hash_file(mp)==actor["material_profile"]["sha256"]==PHYSICAL_MATERIAL,"Historical physical material profile digest mismatch")
    contact=json.loads(mp.read_text())["materials"]["Fate_Original_Pleated_Skirt"]["garment_contact"]
    expect(contact["body_slot"]=="Fate_BaseBody_Neutral" and contact["jolt_cloth"] is True and
           "jolt_authored_cage" not in contact and "under_layer" not in contact,
           "Changed physical contract needs explicitly reviewed authored mapping, cannot infer old indices")
    cb=collision_corners(a,contact["body_bounds"]);cn=collision_corners(b,contact["body_bounds"])
    expect(cb==cn,"New body changed actual historical collision region corner/UV/weights/identity endpoint set")
    _,na,ma,p=primitive(a,BODY);_,nb,mb,q=primitive(b,BODY)
    expect(q["attributes"].keys()==p["attributes"].keys() and mb["extras"]["targetNames"]==ma["extras"]["targetNames"]==KEYS and
           len(q["targets"])==len(p["targets"])==3 and mb.get("weights",[0,0,0])==[0,0,0],
           "Exact original editable three-key body schema required")
    ap=Append(a);d=ap.d;dst=d["meshes"][na["mesh"]]["primitives"][0]
    original=copy.deepcopy(dst)
    dst["attributes"]={k:ap.accessor(b,i) for k,i in q["attributes"].items()}
    dst["indices"]=ap.accessor(b,q["indices"])
    dst["targets"]=[{k:ap.accessor(b,i) for k,i in t.items()} for t in q["targets"]]
    result=ap.finish();g=GLB(result);restored=copy.deepcopy(g.doc)
    restored["accessors"]=restored["accessors"][:len(a.doc["accessors"])]
    restored["bufferViews"]=restored["bufferViews"][:len(a.doc["bufferViews"])]
    restored["buffers"][0]["byteLength"]=a.length
    restored["meshes"][na["mesh"]]["primitives"][0]=original
    expect(restored==a.doc and bytes(g.buf[:len(a.buf)])==bytes(a.buf),
           "Unexpected non-body metadata or binary/identity/other role changes")
    same_base(b,g,BODY)
    _,_,_,outp=primitive(g,BODY)
    expect(all(t.keys()==u.keys() and all(stream(b,i)==stream(g,u[k]) for k,i in t.items()) for t,u in zip(q["targets"],outp["targets"])),
           "Actual reviewed body identity endpoint data changed in composition")
    pre=report(result);expect(pre["checks_pass"],"New original body preflight rejected")
    receipt={"schema":1,"kind":"reviewed_original_body_v02_diagnostic","source_glb_sha256":sha(target),
        "glb_sha256":sha(result),"body_export_sha256":sha(source),"body_export_receipt_sha256":args.export_receipt_sha256,
        "source_to_export_correspondence_sha256":args.correspondence_sha256,"bound_receipt_sha256":args.bound_receipt_sha256,
        "artist_map_sha256":er["artist_map_sha256"],"artist_receipt_sha256":er["artist_receipt_sha256"],
        "rig_rest_preserved":True,"original_body_material_texture_exact":True,
        "all_non_body_metadata_and_binary_prefix_exact":True,"body_v02_source_export_exact":True,
        "three_identity_endpoint_streams_exact":True,"physical_body_collision_triangles_exact":sum(cb.values()),
        "historical_physical_template_sha256":hash_file(pp),"historical_garment_profile_sha256":hash_file(mp),
        "historical_contact_contract_requires_native_revalidation":True,"artwork_skin_guard_admitted":False,
        "global_body_orientation_accepted":False,"art_accepted":False,"visual_accepted":False,
        "automatic_signing":False,"diagnostic_only":True,"native_loader_verified":False,"native_cook_verified":False,
        "preflight":pre}
    receipt["approval_sha256"]=sha(enc(receipt))
    return result,receipt

def run(args):
    raw,r=inspect(args)
    expect(all(not args.review_file.resolve().is_relative_to(p.resolve()) for p in (args.bound,args.export,args.physical_template)),
           "Choose review receipt outside original inputs")
    if args.command=="review":
        with args.review_file.open("xb") as f:f.write(enc(r))
        return r
    saved=json.loads(args.review_file.read_text())
    expect(saved==r and r["approval_sha256"]==args.approve_review_sha256,"Explicit diagnostic-only body composition approval missing/stale")
    out=args.output.absolute()
    expect(out.parent.is_dir() and not out.exists() and not out.is_symlink() and
           all(not out.resolve().is_relative_to(p.resolve()) for p in (args.bound,args.export,args.physical_template)),
           "Choose new isolated diagnostic candidate output")
    with tempfile.TemporaryDirectory(prefix=".fate-body-v02-",dir=out.parent) as folder:
        stage=Path(folder);(stage/"character.glb").write_bytes(raw);(stage/"receipt.json").write_bytes(enc(r))
        again=inspect(args)[1];expect(again==r,"Reviewed inputs changed during staging")
        out.mkdir();moved=[]
        try:
            for p in stage.iterdir():dest=out/p.name;p.rename(dest);moved.append(dest)
        except BaseException:
            for p in reversed(moved):p.rename(stage/p.name)
            out.rmdir();raise
    return r

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("command",choices=("review","apply"))
    for key in ("bound","export","correspondence","physical-template","review-file"):p.add_argument("--"+key,type=Path,required=True)
    for key in ("bound-receipt-sha256","export-receipt-sha256","correspondence-sha256"):p.add_argument("--"+key,required=True)
    p.add_argument("--output",type=Path);p.add_argument("--approve-review-sha256")
    args=p.parse_args()
    try:print(json.dumps(run(args),indent=2))
    except (ValueError,KeyError,OSError,TypeError) as e:p.exit(1,f"Body-v02 diagnostic rejected: {e}\n")
