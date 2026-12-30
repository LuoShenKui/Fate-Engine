"""Explicit technical-only L04 original HairBase graph revision on exact V03 diagnostic."""
import argparse,copy,json,struct,tempfile
from pathlib import Path
from preflight_original_dcc_glb import GLB,expect,report
from migrate_original_full_head_expressions import Append,nodes,primitive,stream,rig,same_base
from prove_original_dcc_uv0 import runtime_stream
from review_original_body_v02_composition import exact,enc,sha,collision_corners,PHYSICAL_PROJECT,PHYSICAL_MATERIAL

OLD="0e558d86b370ca0ccd24c6134d7b1ef6d20b6da5e738c7ccdc0ea853ee8c71a5"
V03="a304f8d893ac43241d1d33285f2e46c66343894e10307f998074c9a1fbae7015"
L04="a4ce6bc2d152433a75b987495c1ff64f38a9e5ef9a408d7c8c1daca21a0d331a"
ROLE="Fate_Hair_Base"
NEW="Fate_Hair_BackSideShell_Study"
RETIRED={f"Fate_BackLock_{i:02d}" for i in range(11)}|{f"Fate_SideLock_{s}_{i}" for s in (-1,1) for i in (0,1)}

def material(g,name):
    d=g.doc
    m=copy.deepcopy(next(x for x in d["materials"] if x["name"]==name))
    # This exact original material uses only its canonical UV0 base texture.
    expect(set(m)=={"doubleSided","name","pbrMetallicRoughness"} and
           set(m["pbrMetallicRoughness"])=={"baseColorTexture","metallicFactor","roughnessFactor"},
           "Unsupported target HairBase material revision")
    t=m["pbrMetallicRoughness"]["baseColorTexture"]
    expect(t.get("texCoord",0)==0,"HairBase UV0 required")
    tx=d["textures"][t.pop("index")];expect(set(tx)<={"source","sampler"},"External or extension texture unsupported")
    i=d["images"][tx["source"]];_,off,size=g.view(i["bufferView"])
    sampler=d["samplers"][tx["sampler"]] if "sampler" in tx else None
    return m,sampler,i["mimeType"],i.get("name"),sha(g.buf[off:off+size])

def pmeta(g,name):
    _,n,m,p=primitive(g,name)
    return (dict((k,v) for k,v in n.items() if k!="mesh"),m,p)

def compact_graph(a,c,retired,new,role):
    an=nodes(a)
    _,nn,nm,np=primitive(c,new)
    # Only known v3 semantic mesh-owner expression extension is allowed.
    # Compact retired nodes and meshes explicitly; preserve all old BIN
    # data/accessors, all surviving mesh metadata, no orphan mesh or stale
    # numeric metadata owner. No implicit numeric identity transfer.
    d0=a.doc
    expect(set(d0)=={"asset","scene","scenes","nodes","materials","meshes","textures","images","skins","accessors","bufferViews","samplers","buffers","extensionsUsed","extensions"} and
           d0["extensionsUsed"]==["FATE_npr_expression"] and set(d0["extensions"])=={"FATE_npr_expression"} and
           d0["extensions"]["FATE_npr_expression"]["version"]==3,
           "New graph contains unsupported extension or numeric metadata; explicit migration required")
    removed_nodes={an[n][0] for n in retired};removed_meshes={an[n][1]["mesh"] for n in retired}
    expect(len(removed_nodes)==len(removed_meshes)==len(retired) and all(set(d0["nodes"][i])=={"mesh","name","skin"} for i in removed_nodes),
           "Retired mesh owners contain unexpected transforms/children/metadata")
    expect(not removed_nodes.intersection(d0["skins"][0]["joints"]),"Retired hair unexpectedly owns rig joints")
    ap=Append(a);d=ap.d
    nmapping={old:new for new,old in enumerate(i for i in range(len(d0["nodes"])) if i not in removed_nodes)}
    mmapping={old:new for new,old in enumerate(i for i in range(len(d0["meshes"])) if i not in removed_meshes)}
    new_node=len(nmapping);new_mesh=len(mmapping)
    d["nodes"]=[copy.deepcopy(n) for i,n in enumerate(d0["nodes"]) if i in nmapping]
    d["meshes"]=[copy.deepcopy(m) for i,m in enumerate(d0["meshes"]) if i in mmapping]
    parents=[i for i,n in enumerate(d0["nodes"]) if removed_nodes.intersection(n.get("children",[]))]
    expect(len(parents)==1 and d0["nodes"][parents[0]]["name"]=="Fate_HeadRig_v01" and removed_nodes<=set(d0["nodes"][parents[0]]["children"]),
           "Retired hair parent graph not exact original rest owner")
    parent=nmapping[parents[0]]
    for i,n in enumerate(d["nodes"]):
        if "mesh" in n:n["mesh"]=mmapping[n["mesh"]]
        if "children" in n:n["children"]=[nmapping[j] for j in n["children"] if j not in removed_nodes]
    d["nodes"][parent]["children"].append(new_node)
    d["nodes"].append({"name":new,"mesh":new_mesh,"skin":0})
    material_index=next(i for i,m in enumerate(d0["materials"]) if m["name"]==role)
    mesh=copy.deepcopy(nm);p=mesh["primitives"][0];p["attributes"]={k:ap.accessor(c,i) for k,i in np["attributes"].items()}
    p["indices"]=ap.accessor(c,np["indices"]);p["material"]=material_index
    d["meshes"].append(mesh)
    for s in d["skins"]:
        s["joints"]=[nmapping[i] for i in s["joints"]]
        if "skeleton" in s:s["skeleton"]=nmapping[s["skeleton"]]
    for s in d["scenes"]:s["nodes"]=[nmapping[i] for i in s["nodes"]]
    result=ap.finish();g=GLB(result);out=g.doc
    expect(set(nodes(g))==set(an)-retired|{new} and rig(g)==rig(a),"Retired mesh roles or original rest rig changed")
    expect(out["extensions"]==d0["extensions"] and out["materials"]==d0["materials"] and
           all(out[k]==d0[k] for k in ("textures","images","samplers","asset","extensionsUsed")) and bytes(g.buf[:len(a.buf)])==bytes(a.buf),
           "Original expressions/material/texture/BIN prefix changed")
    for name in set(an)-retired:
        same_base(a,g,name)
        _,oldmeta,oldmesh,op=primitive(a,name);_,newmeta,newmesh,newp=primitive(g,name)
        expect(oldmesh==newmesh and {k:v for k,v in oldmeta.items() if k!="mesh"}=={k:v for k,v in newmeta.items() if k!="mesh"},
               "Non-target mesh metadata, skin or identity changed")
    same_base(c,g,new)
    return result,g

def inspect(args):
    vr=json.loads(exact(args.bound/"receipt.json",args.bound_receipt_sha256))
    base=exact(args.bound/"character.glb",vr["glb_sha256"])
    expect(sha(base)==V03 and vr["kind"]=="reviewed_original_body_v03_diagnostic" and
           vr["diagnostic_only"] and vr["physical_collision_region_reselected_from_new_body"] and vr["art_accepted"] is False,
           "Require exact separate reviewed native V03 source")
    old=exact(args.legacy,OLD)
    sr=json.loads(exact(args.study/"study-receipt.json",args.study_sha256))
    cr=json.loads(exact(args.study/"contact-review.json",args.contact_sha256))
    uv=json.loads(exact(args.study/"uv0-correspondence.json",args.uv_sha256))
    source=exact(args.study/"candidate.glb",L04)
    expect(sr["kind"]=="unsigned_unaccepted_artist_wrap_shell_study" and sr["source_glb_sha256"]==OLD and
           sr["study_glb_sha256"]==cr["study_glb_sha256"]==uv["glb_sha256"]==L04 and
           set(sr["old_hair_roles"])==RETIRED and sr["new_hair_node"]==NEW and sr["canonical_material"]==ROLE and
           sr["signed_runtime"] is False and sr["visual_accepted"] is False and cr["signed_runtime"] is False and
           cr["visual_accepted"] is False and cr["full_hair_contact_gate"] and cr["verified_non_target_streams_exact"] and
           len(cr["cases"])==108 and cr["lower_layer_pairs"]==0,
           "Exact L04 separately reviewed structural evidence required; art acceptance false")
    expect(uv["source_applied_blend_sha256"]==sr["applied_blend_sha256"] and len(uv["meshes"])==1,"Actual source UV correspondence missing")
    u=uv["meshes"][0]
    expect(u["export_node"]==NEW and u["material_role"]=="HairBase" and u["canonical_material"]==ROLE and
           u["status"]=="verified" and u["export_vertex_count"]==3938 and u["export_triangle_count"]==7104 and
           u["source_corner_count"]==21312 and u["split_source_vertex_count"]==384,"L04 actual UV0 role mismatch")
    a,b,c=map(GLB,(base,old,source))
    expect(rig(a)==rig(b)==rig(c),"L04 original named rig rest and inverse palette differs")
    expect(material(a,ROLE)==material(b,ROLE)==material(c,ROLE),"Original HairBase material/image/sampler changed")
    an,bn,cn=nodes(a),nodes(b),nodes(c)
    expect(set(cn)==set(bn)-RETIRED|{NEW} and RETIRED<=set(an) and NEW not in an,"Exact retired and new hair mesh owner set required")
    for n in RETIRED:same_base(a,b,n)
    for n in set(bn)-RETIRED:same_base(b,c,n)
    raw_uv=runtime_stream(c,NEW,ROLE)[0]
    expect(all(raw_uv[k]==u[k] for k in raw_uv),"L04 actual exported source UV stream differs from receipt")
    _,nn,nm,np=primitive(c,NEW)
    expect(set(nn)=={"mesh","name","skin"} and nn["skin"]==0 and
           set(nm)<={"name","primitives"} and not np.get("targets") and
           set(np["attributes"])=={"POSITION","NORMAL","TEXCOORD_0","JOINTS_0","WEIGHTS_0"},
           "Expected original rigid canonical HairBase role with explicit named skin, no hidden morph")
    palette=[c.doc["nodes"][i]["name"] for i in c.doc["skins"][0]["joints"]]
    weights=stream(c,np["attributes"]["WEIGHTS_0"])[2];joints=stream(c,np["attributes"]["JOINTS_0"])[2]
    used={palette[j] for js,ws in zip(joints,weights) for j,w in zip(js,ws) if w>0}
    expect(used=={"Fate_Head","Fate_Neck","Fate_Chest"} and all(sum(w>0 for w in ws)<=4 and abs(sum(ws)-1)<1e-5 for ws in weights),
           "Unexpected new hair skin joint or non-normalized weight")
    result,g=compact_graph(a,c,RETIRED,NEW,ROLE)
    expect(runtime_stream(g,NEW,ROLE)[0]["export_stream_sha256"]==u["export_stream_sha256"],"New composed hair UV stream changed")
    expect(collision_corners(a,[.45,1.05,.23])==collision_corners(g,[.45,1.05,.23]),"V03 new lower physical contact region changed")
    pre=report(result);expect(pre["checks_pass"],"New composed original GLB preflight rejected")
    receipt={"schema":1,"kind":"unsigned_L04_hair_on_original_V03_technical_diagnostic","source_glb_sha256":sha(base),
        "glb_sha256":sha(result),"legacy_glb_sha256":sha(old),"study_glb_sha256":sha(source),"study_receipt_sha256":args.study_sha256,
        "contact_receipt_sha256":args.contact_sha256,"uv0_receipt_sha256":args.uv_sha256,"body_receipt_sha256":args.bound_receipt_sha256,
        "retired_hair_nodes":sorted(RETIRED),"new_hair_node":NEW,"new_material_role":ROLE,"new_semantic_skin_nodes":sorted(used),
        "retained_non_hair_meshes_exact":len(an)-len(RETIRED),"all_original_material_images_exact":True,"original_binary_prefix_exact":True,
        "original_named_rest_rig_exact":True,"rig_rest_preserved":True,"original_v3_expression_semantics_exact":True,
        "V03_physical_body_collision_region_exact":True,"hair_UV0_stream_sha256":u["export_stream_sha256"],
        "changed_node_mesh_graph_semantic_remap":True,"old_hair_mesh_owners_retired":True,
        "old_hair_source_contact_verified":True,"combined_hair_contact_verified":False,"native_cook_verified":False,
        "physical_simulation_verified":False,"visual_accepted":False,"automatic_signing":False,"diagnostic_only":True,"preflight":pre}
    receipt["approval_sha256"]=sha(enc(receipt));return result,receipt

def run(args):
    raw,rec=inspect(args)
    if args.command=="review":
        with args.review_file.open("xb") as f:f.write(enc(rec))
        return rec
    expect(json.loads(args.review_file.read_text())==rec and rec["approval_sha256"]==args.approve_review_sha256,"Explicit exact technical-only L04 approval required")
    out=args.output.absolute()
    expect(out.parent.is_dir() and not out.exists() and not out.is_symlink() and
           all(not out.resolve().is_relative_to(p.resolve()) for p in (args.bound,args.study,args.legacy.parent)),"Choose new isolated diagnostic directory")
    with tempfile.TemporaryDirectory(prefix=".fate-L04-",dir=out.parent) as t:
        stage=Path(t);(stage/"character.glb").write_bytes(raw);(stage/"receipt.json").write_bytes(enc(rec))
        expect(inspect(args)[1]==rec,"Reviewed inputs changed")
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
    for k in ("bound-receipt-sha256","study-sha256","contact-sha256","uv-sha256"):p.add_argument("--"+k,required=True)
    p.add_argument("--output",type=Path);p.add_argument("--approve-review-sha256")
    try:print(json.dumps(run(p.parse_args()),indent=2))
    except (ValueError,KeyError,OSError,TypeError) as e:p.exit(1,f"L04 diagnostic rejected: {e}\n")
