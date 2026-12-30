#!/usr/bin/env python3
"""Review and publish an unsigned base-color-only revision of an exact bound GLB.

No original/source mutations, asset signing, private guide import, or visual
approval. A separate project/material signing process is mandatory afterwards.
"""
import argparse
import copy
import json
import math
from pathlib import Path
import struct
import sys
import tempfile

import assemble_pigment_bundle as A
sys.path.insert(0,str(Path(__file__).resolve().parent.parent))
from preflight_original_dcc_glb import GLB, array_item, report
from prove_original_dcc_uv0 import runtime_stream

ROLE_SLOT={"HeadSkin":"Fate_Head_Skin","EyeSurface":"Fate_Eye_Surface",
           "EyeInk":"Fate_Eyelid_Ink","Brow":"Fate_Brow","MouthInk":"Fate_Mouth_Ink",
           "HairBase":"Fate_Hair_Base","HairDetail":"Fate_Hair_Detail"}
need=A.need


def document(data):
    return json.loads(data,object_pairs_hook=A.unique_object,
                      parse_constant=lambda _:(_ for _ in ()).throw(ValueError("Nonfinite JSON")))


def exact(path,digest,limit):
    need(A.digest(digest),"Supply approved exact input SHA-256")
    raw=A.read_regular(path,limit)
    need(A.sha(raw)==digest,"Approved input SHA-256 mismatch: "+path.name)
    return raw


def verify_uv(raw,receipt,group,node):
    proof=receipt["uv0_correspondence"];u=group["uv"]
    slot=ROLE_SLOT[u["material_role"]];digest=A.sha(raw)
    need(receipt["schema"]==1 and receipt["glb_sha256"]==digest and
         proof["version"]==1 and proof["glb_sha256"]==digest and
         receipt["rig_rest_preserved"] is True and receipt["preflight"]["checks_pass"] is True and
         receipt["preflight"]["asset_sha256"]==digest and A.digest(receipt["source_sha256"]) and
         A.digest(receipt["mapping_sha256"]),"Bound GLB receipt/preflight mismatch")
    matches=[r for r in proof["meshes"] if r["export_node"]==node]
    declared=[r for r in receipt["meshes"] if r["export_node"]==node]
    need(len(matches)==len(declared)==1,"Require unique explicitly bound source export node")
    r=matches[0]
    for record in (r,declared[0]):
        need(record["source_object"]==group["source_object"] and record["export_node"]==node and
             record["material_role"]==u["material_role"] and record["canonical_material"]==slot,
             "Reviewed canonical role/node/source mismatch")
    need(r["status"]=="verified" and r["neutral_geometry_sha256"]==u["reviewed_neutral_geometry_sha256"] and
         r["uv_layer"]==u["uv_layer"] and r["uv_topology_sha256"]==u["uv_topology_sha256"] and
         r["uv_stats"]==u["uv_stats"] and A.digest(r["triangle_correspondence_sha256"]),
         "Reviewed named UV or neutral geometry does not match binder correspondence")
    asset=GLB(raw);d=asset.doc
    stream=runtime_stream(asset,node,slot)
    need(stream is not None,"Actual UV0 stream absent")
    info,corners,triangles=stream
    need(all(r[k]==v for k,v in info.items()),"Actual GLB UV0 stream differs from binder")
    ni,mi,si=(info[k] for k in ("glb_node_index","glb_mesh_index","glb_material_index"))
    mat=array_item(d["materials"],si,"canonical material")
    nd=array_item(d["nodes"],ni,"bound node")
    mesh=array_item(d["meshes"],mi,"bound mesh")
    p=mesh["primitives"][0]
    need("skin" in nd and sum(x.get("mesh")==mi for x in d["nodes"])==1 and
         sum(x.get("name")==slot for x in d["materials"])==1 and
         sum(q.get("material")==si for m in d["meshes"] for q in m["primitives"])==1,
         "Canonical material must have one exact skinned mesh owner")
    need(all(not k.startswith("TEXCOORD_") or k=="TEXCOORD_0" for k in p["attributes"]),
         "Multiple UV sets not supported by this base-color stage")
    need(all(all(math.isfinite(v) and -1e-6<=v<=1.000001 for v in c[3:]) for c in corners) and
         len(triangles)==r["source_triangle_count"]==r["export_triangle_count"] and
         len(triangles)*3==r["source_corner_count"] and
         0<=r["split_source_vertex_count"]<=u["uv_stats"]["vertices"],"Invalid verified UV0 bounds/counts")
    need(mat.get("alphaMode","OPAQUE")=="OPAQUE",
         "Only opaque canonical roles admitted; alpha cutout/blend needs separate reviewed contract")
    return r


def add_image(raw,match,paint):
    """Append one embedded image/texture, preserve all original streams.

    If replacing an existing base texture, never mutate it or its existing
    image since they can be used by non-target materials or other channels.
    Preserve previous sampler and all target material factors/alpha flags.
    """
    source=GLB(raw);d=copy.deepcopy(source.doc)
    si=match["glb_material_index"];target=d["materials"][si]
    need(target.get("alphaMode","OPAQUE")=="OPAQUE","Opaque material required")
    pbr=target.setdefault("pbrMetallicRoughness",{})
    old=copy.deepcopy(pbr.get("baseColorTexture"))
    new_texture={}
    if old is not None:
        need(set(old)<= {"index","texCoord"} and old.get("texCoord",0)==0,
             "Existing base texture is not a plain UV0 binding")
        old_texture=array_item(d["textures"],old["index"],"base texture")
        if "sampler" in old_texture:new_texture["sampler"]=old_texture["sampler"]
    png=paint["raw"]
    need(all(v==255 for v in paint["pixels"][3::4]),"Opaque base color requires alpha 255 on every reviewed pixel")
    vi=len(d["bufferViews"]);ii=len(d.get("images",[]));ti=len(d.get("textures",[]))
    need(ii<1024 and ti<1024,"Character texture/image budget exhausted")
    b=bytes(source.buf)
    name=target["name"]+"_ReviewedBase_"+A.sha(png)[:16]
    need(not any(x.get("name")==name for x in d.get("images",[])),"Reviewed image already exists")
    d["bufferViews"].append({"buffer":0,"byteOffset":len(b),"byteLength":len(png)})
    d.setdefault("images",[]).append({"name":name,"bufferView":vi,"mimeType":"image/png"})
    d.setdefault("textures",[]).append({**new_texture,"source":ii})
    pbr["baseColorTexture"]={"index":ti,"texCoord":0}
    b+=png
    d["buffers"][0]["byteLength"]=len(b)
    b+=b"\0"*((-len(b))%4)
    j=json.dumps(d,separators=(",",":"),ensure_ascii=False,allow_nan=False).encode()
    j+=b" "*((-len(j))%4)
    candidate=struct.pack("<4s4I",b"glTF",2,28+len(j)+len(b),len(j),0x4e4f534a)+j+struct.pack("<2I",len(b),0x004e4942)+b
    # Independent semantic diff using the parsed output, not just the planned
    # document. Revert exactly allowed fields and require entire old JSON and
    # original BIN prefix identical, including embedded textures and morphs.
    out=GLB(candidate);rest=copy.deepcopy(out.doc)
    need(rest["materials"][si]["pbrMetallicRoughness"]["baseColorTexture"]=={"index":ti,"texCoord":0},
         "Candidate base-color material binding mismatch")
    need(rest["bufferViews"].pop()=={"buffer":0,"byteOffset":len(source.buf),"byteLength":len(png)} and
         rest["images"].pop()=={"name":name,"bufferView":vi,"mimeType":"image/png"} and
         rest["textures"].pop()=={**new_texture,"source":ii},"Candidate image/texture closure mismatch")
    for k in ("images","textures"):
        if k not in source.doc:need(not rest.pop(k),"Unexpected original texture list mutation")
    r=rest["materials"][si]["pbrMetallicRoughness"]
    if old is None:del r["baseColorTexture"]
    else:r["baseColorTexture"]=old
    if "pbrMetallicRoughness" not in source.doc["materials"][si]:
        need(not rest["materials"][si].pop("pbrMetallicRoughness"),"Unexpected introduced PBR values")
    rest["buffers"][0]["byteLength"]=source.length
    need(rest==source.doc and bytes(out.buf[:len(source.buf)])==bytes(source.buf) and
         bytes(out.buf[len(source.buf):len(source.buf)+len(png)])==png,
         "Candidate altered non-target original geometry/material/image streams")
    preflight=report(candidate)
    need(preflight["checks_pass"],"Candidate GLB structural preflight rejected")
    return candidate,{"image_index":ii,"image_name":name,"texture_index":ti,"buffer_view_index":vi,
        "image_sha256":A.sha(png),"old_base_texture":old,"new_base_texture":{"index":ti,"texCoord":0},
        "all_original_binary_streams_exact":True,"all_other_glb_metadata_exact":True,
        "existing_material_factors_preserved":True,"preflight":preflight}


def inspect(args):
    groups=A.load_reviewed_bundle(args.draft,args.draft_sha256)
    need(len(groups)==1 and args.node in groups and set(groups[args.node]["maps"])=={"base_color"},
         "Provide exactly one explicit reviewed base-color-only bundle; separate other maps")
    need(args.bound.is_dir() and not args.bound.is_symlink(),"Select ordinary bound geometry directory")
    receipt=document(exact(args.bound/"receipt.json",args.binder_sha256,4*1024*1024))
    raw=exact(args.bound/"character.glb",receipt["glb_sha256"],64*1024*1024)
    group=groups[args.node];match=verify_uv(raw,receipt,group,args.node)
    paint=group["maps"]["base_color"]
    candidate,mutation=add_image(raw,match,paint)
    review={"version":1,"kind":"reviewed_artist_base_color_geometry_revision",
        "parent_bound_glb_sha256":A.sha(raw),"binder_receipt_sha256":args.binder_sha256,
        "source_blend_sha256":receipt["source_sha256"],"source_mapping_sha256":receipt["mapping_sha256"],
        "source_draft_manifest_sha256":args.draft_sha256,"verified_source_uv0":match,
        "reviewed_map":paint["record"],"candidate_glb_sha256":A.sha(candidate),"mutation":mutation,
        "explicit_approval_required":True,"signed_runtime_materials":False,"requires_new_project_signing":True,
        "native_loader_verified":False,"native_cook_verified":False,"visual_accepted":False}
    review["approval_sha256"]=A.sha(A.json_bytes(review))
    return review,candidate


def outside(path,roots):
    need(all(not path.resolve().is_relative_to(p.resolve()) for p in roots),"Output must be outside reviewed inputs")


def run(args):
    review,candidate=inspect(args)
    outside(args.review_file,(args.draft,args.bound))
    if args.command=="review":
        with args.review_file.open("xb") as f:f.write(A.json_bytes(review))
        return review
    saved=document(A.read_regular(args.review_file,4*1024*1024))
    need(A.digest(args.approve_review_sha256) and saved==review and
         saved["approval_sha256"]==args.approve_review_sha256,"Explicit approval digest missing or reviewed inputs changed")
    out=args.output.absolute()
    outside(out,(args.draft,args.bound))
    need(out.parent.is_dir() and not out.parent.is_symlink() and not out.exists() and not out.is_symlink(),
         "Select a fresh output directory")
    with tempfile.TemporaryDirectory(prefix=".fate-base-color-",dir=out.parent) as temp:
        stage=Path(temp)
        (stage/"character.glb").write_bytes(candidate)
        done={**review,"kind":"unsigned_artist_base_color_geometry_candidate","approved_review_sha256":review["approval_sha256"]}
        (stage/"base-color-revision-receipt.json").write_bytes(A.json_bytes(done))
        again,_=inspect(args);need(again==review,"Reviewed inputs changed during staging")
        # Reserve final directory without replacing any raced directory.
        out.mkdir()
        moved=[]
        try:
            for name in ("character.glb","base-color-revision-receipt.json"):
                dest=out/name;need(not dest.exists() and not dest.is_symlink(),"Output changed during staging")
                (stage/name).rename(dest);moved.append(dest)
        except BaseException:
            for dest in reversed(moved):dest.rename(stage/dest.name)
            try:out.rmdir()
            except OSError:pass
            raise
    return done


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("command",choices=("review","apply"))
    for name in ("draft","bound","review-file"):p.add_argument("--"+name,type=Path,required=True)
    for name in ("draft-sha256","binder-sha256","node"):p.add_argument("--"+name,required=True)
    p.add_argument("--approve-review-sha256");p.add_argument("--output",type=Path)
    args=p.parse_args()
    try:
        need(args.command!="apply" or args.output is not None,"Apply requires a fresh output")
        print(json.dumps(run(args),indent=2,ensure_ascii=False));return 0
    except (OSError,ValueError,IndexError,KeyError,TypeError) as e:
        print("Base-color revision rejected:",e,file=sys.stderr);return 1


if __name__=="__main__":raise SystemExit(main())
