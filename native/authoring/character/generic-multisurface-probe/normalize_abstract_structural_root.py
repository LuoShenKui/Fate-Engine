"""Explicit abstract-only stock exporter structural-node restoration.

No geometry/skin/BIN rewrite, no general rig retarget, no signed admission.
Stock source and original failed strict review remain separate. A projected
witness comparison is diagnostic preflight, never an original source pass.
"""
import copy
import json
import os
from pathlib import Path
import struct
import sys

from verify_generic_multisurface_glb import (
    GLB, MAX_WITNESS, close, digest_string, local, multiply, need, rigid, sha,
    source, strict, verify)

RIG="AbstractDeformRig"
ROOT="structural:root"
CHILD="joint:trunk"
BRANCHES={"joint:branch","joint:left","joint:right"}
SURFACES={"surface:body","surface:left","surface:right"}
TRANSFORM={"matrix","translation","rotation","scale"}
PRESERVE_WORLD_EPS=1e-9  # stricter than independent raw review matrix tolerance

def encoded(doc):
    return json.dumps(doc,sort_keys=True,separators=(",",":"),allow_nan=False).encode()
def inverse_rigid(m):
    rigid(m)
    # Column-major rigid inverse. Rotation transposed; inverse t=-R^T*t.
    r=tuple(m[4*r+c] if c<3 and r<3 else 1. if c==r==3 else 0.
            for c in range(4) for r in range(4))
    t=tuple(-sum(r[4*k+j]*m[12+k] for k in range(3)) for j in range(3))
    return rigid(r[:12]+t+(1.,))
def glb_document(raw):
    n=struct.unpack_from("<I",raw,12)[0];need(0<n<=len(raw)-28,"Invalid GLB JSON chunk length")
    d=strict(raw[20:20+n],64*1024*1024)
    try:g=GLB(raw)
    except (KeyError,TypeError,IndexError) as exc:raise ValueError("Malformed stock GLB inventory") from exc
    return d,bytes(g.buf)
def pack_glb(d,b):
    j=encoded(d);j+=b" "*((-len(j))%4)
    need(len(b)%4==0,"Exact preserved BIN padding")
    return struct.pack("<III",0x46546c67,2,12+8+len(j)+8+len(b))+struct.pack("<II",len(j),0x4e4f534a)+j+struct.pack("<II",len(b),0x004e4942)+b

def world_table(doc):
    nn=doc["nodes"];parents={j:i for i,n in enumerate(nn) for j in n.get("children",[])}
    result={}
    for i in range(len(nn)):
        chain=[];seen=set();j=i
        while j not in result:
            need(j not in seen,"Cyclic derived hierarchy");seen.add(j);chain.append(j)
            if j not in parents:break
            j=parents[j]
        for j in reversed(chain):
            m=local(nn[j]);result[j]=rigid(multiply(result[parents[j]],m) if j in parents else m)
    return result
def max_delta(a,b):return max(abs(x-y) for x,y in zip(a,b))

def derive(raw,witness_raw,raw_sha,witness_sha):
    # Pure byte API: caller owns exact independent trusted source pin.
    need(type(raw)is bytes and 28<=len(raw)<=64*1024*1024 and digest_string(raw_sha) and sha(raw)==raw_sha,"Exact stock GLB pin required")
    need(type(witness_raw)is bytes and 0<len(witness_raw)<=MAX_WITNESS and digest_string(witness_sha) and sha(witness_raw)==witness_sha,"Exact independent witness pin required")
    w=strict(witness_raw,MAX_WITNESS);nodes,surfaces=source(w);byname={n["node"]:n for n in nodes.values()}
    # This first utility is deliberately scoped to our original abstract
    # proof topology, not a reusable policy for arbitrary real assets.
    expected={RIG,ROOT,CHILD,*BRANCHES,*SURFACES}
    need(set(byname)==expected,"Exact abstract source node inventory required")
    r=byname[RIG];o=byname[ROOT];c=byname[CHILD]
    need(r["kind"]==o["kind"]=="structural" and r["parent"] is None and o["parent"]==r["id"] and c["kind"]=="deform" and c["parent"]==o["id"],
         "Exactly one nondeform structural root between abstract rig and trunk required")
    need({n["node"] for n in nodes.values() if n["parent"]==o["id"]}=={CHILD},"Only one exact structural child permitted")
    need(all(byname[n]["kind"]=="deform" and byname[n]["parent"]==c["id"] for n in BRANCHES) and
         all(byname[n]["kind"]=="surface" and byname[n]["parent"] is None for n in SURFACES),"Exact abstract preserved branches and independent surfaces")
    need(len(surfaces)==3 and all(len(s["vertices"])==3 and s["triangles"]==[[0,1,2]] for s in surfaces.values()),"Exact abstract three single-triangle surfaces")
    # Exact actual abstract intended positive roles, not human semantics or
    # a generic inference from names. A shared palette is expected from this
    # fixture; actual palette order stays whatever the stock bytes declare.
    expected_palette={byname[n]["id"] for n in {CHILD,*BRANCHES}}
    domains={"surface:body":({c["id"],byname["joint:branch"]["id"]},None),
             "surface:left":({byname["joint:left"]["id"]},byname["joint:left"]["id"]),
             "surface:right":({byname["joint:right"]["id"]},byname["joint:right"]["id"])}
    for surface in surfaces.values():
        owner=nodes[surface["node"]]["node"];allowed,exclusive=domains[owner]
        need(set(surface["palette"])==expected_palette and set(surface["allowed"])==allowed and surface["exclusive"]==exclusive,
             "Exact abstract per-surface domain and shared deform palette required")
    need(all(o["id"] not in s["palette"] and o["id"] not in s["allowed"] and all(o["id"] not in v["weights"] for v in s["vertices"]) for s in surfaces.values()),
         "Omitted structural node cannot own skin or surface weights")
    d,binary=glb_document(raw)
    actual=d.get("nodes");need(type(actual)is list and all(type(n)is dict and type(n.get("name"))is str for n in actual),"Actual stock node list")
    names={n["name"]:i for i,n in enumerate(actual)}
    need(len(names)==len(actual)==len(expected)-1 and set(names)==expected-{ROOT},"Stock must omit exactly declared structural root")
    need(type(d.get("skins"))is list and len(d["skins"])==1 and all(actual[names[n]].get("skin")==0 for n in SURFACES),"Exact shared stock palette ownership required")
    ri,ci=names[RIG],names[CHILD];pr=actual[ri];ch=actual[ci]
    need(pr.get("children")==[ci] and not set(pr)&{"mesh","skin"} and not set(ch)&{"mesh","skin"},"Stock must reparent exactly trunk directly under rig")
    # No original pass reinterpretation. Confirm the exact original failure
    # before running a separately labeled diagnostic comparison with the
    # one missing structural node projected out of the source witness.
    try:verify(raw,witness_raw,raw_sha,witness_sha)
    except ValueError as exc:need(str(exc)=="Actual exact node inventory","Stock has different strict raw failure: "+str(exc))
    else:raise ValueError("Stock already passes original witness; refuse normalization")
    projected=copy.deepcopy(w)
    projected["nodes"]=[n for n in projected["nodes"] if n["id"]!=o["id"]]
    for n in projected["nodes"]:
        if n["id"]==c["id"]:n["parent"]=r["id"]
    projected_raw=encoded(projected)
    projection=verify(raw,projected_raw,raw_sha,sha(projected_raw))
    # Full strict preflight against projected hierarchy; every surviving
    # world, skin palette, per-owner IBM relation, raw indexed corners and
    # weights/metadata matches original independent witness otherwise.
    need(projection["raw_source_witness_matched"] is True and projection["nodes"]==8 and projection["surfaces"]==3,
         "Stock projected diagnostic proof incomplete")
    # Rig is a selected scene root (confirmed by projected strict verifier).
    rw=local(pr);cw=rigid(multiply(rw,local(ch)));missing_world=rigid(o["world"])
    need(close(rw,r["world"]) and close(cw,c["world"]),"Stock retained transforms differ")
    new_local=rigid(multiply(inverse_rigid(rw),missing_world))
    child_local=rigid(multiply(inverse_rigid(missing_world),cw))
    check_root=rigid(multiply(rw,new_local))
    check_child=rigid(multiply(check_root,child_local))
    need(max_delta(check_root,missing_world)<=PRESERVE_WORLD_EPS and max_delta(check_child,cw)<=PRESERVE_WORLD_EPS,"Restoration cannot preserve measured structural/retained worlds")
    # Append new node so every existing index stays exact; only replace
    # parent child index and the trunk local transform. No other metadata.
    derivative=copy.deepcopy(d);nn=derivative["nodes"];added=len(nn)
    nn[ri]["children"]=[added]
    for k in TRANSFORM:nn[ci].pop(k,None)
    nn[ci]["matrix"]=list(child_local)
    nn.append({"name":ROOT,"matrix":list(new_local),"children":[ci]})
    # Reverse only these exact edits and check the entire prior JSON value
    # tree, not merely selected arrays. BIN bytes are passed intact.
    reverse=copy.deepcopy(derivative);reverse["nodes"].pop();reverse["nodes"][ri]=pr;reverse["nodes"][ci]=ch
    need(reverse==d,"Normalization modified unrelated stock JSON")
    candidate=pack_glb(derivative,binary)
    actual_d,actual_b=glb_document(candidate)
    need(actual_d==derivative and actual_b==binary,"Derivative JSON roundtrip or BIN preservation failed")
    before_world,after_world=world_table(d),world_table(actual_d)
    retained_max=max(max_delta(before_world[i],after_world[i]) for i in before_world)
    root_error=max_delta(after_world[added],missing_world)
    need(retained_max<=PRESERVE_WORLD_EPS and root_error<=PRESERVE_WORLD_EPS,
         "Derived retained world or source structural world changed")
    return candidate,{"schema":"fate.abstract-structural-restore.preflight.v1",
        "stock_glb_sha256":raw_sha,"stock_original_strict_pass":False,"stock_original_failure":"Actual exact node inventory",
        "source_witness_sha256":witness_sha,"stock_projected_witness_sha256":sha(projected_raw),
        "stock_projected_comparison_only":True,"stock_projected_proof_sha256":sha(encoded(projection)),
        "preserved_bin_sha256":sha(binary),"derivative_glb_sha256":sha(candidate),"added_node":ROOT,
        "reparented_node":CHILD,"parent_node":RIG,"unrelated_json_preserved":True,
        "retained_world_max_abs":retained_max,"restored_root_world_max_abs":root_error,
        "native_verified":False,"signed":False,"production_admitted":False,"art_accepted":False}

def check_derivative(candidate,witness_raw,preflight):
    proof=verify(candidate,witness_raw,preflight["derivative_glb_sha256"],preflight["source_witness_sha256"])
    need(proof["nodes"]==9 and proof["surfaces"]==3 and proof["raw_source_witness_matched"] is True,"Incomplete strict derived proof")
    return proof

def pin(p,digest,maximum):
    p=Path(p);need(p.is_absolute() and p.resolve(strict=True)==p and p.is_file() and not p.is_symlink() and p.stat().st_nlink==1 and 0<p.stat().st_size<=maximum,"Canonical trusted regular input required")
    raw=p.read_bytes();need(digest_string(digest) and sha(raw)==digest,"Exact input file pin required")
    return p,raw
def write(p,data):
    with os.fdopen(os.open(p,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600),"wb") as f:f.write(data)
def main(a):
    need(len(a)==5,"STOCK.glb STOCK_SHA WITNESS.json WITNESS_SHA FRESH_OUTPUT_DIR")
    stock,raw=pin(a[0],a[1],64*1024*1024);wp,wr=pin(a[2],a[3],MAX_WITNESS)
    candidate,preflight=derive(raw,wr,a[1],a[3])
    out=Path(a[4]);need(out.is_absolute() and out.parent.resolve(strict=True)==out.parent and out.parent.is_dir() and not out.exists() and not out.is_symlink(),"Fresh private output folder required")
    out.mkdir(mode=0o700)
    write(out/"abstract-normalized-derivative.glb",candidate)
    write(out/"structural-preflight.json",encoded(preflight)+b"\n")
    try:
        # Same original independent witness and unchanged strict verifier.
        proof=check_derivative(candidate,wr,preflight)
        need(sha(stock.read_bytes())==a[1] and sha(wp.read_bytes())==a[3],"Stock or independent witness input changed")
        need(sha((out/"abstract-normalized-derivative.glb").read_bytes())==preflight["derivative_glb_sha256"],"Derived bytes changed")
    except ValueError as exc:
        write(out/"strict-derivative-failure.json",encoded({"strict_derivative_pass":False,"error":str(exc),"preflight":preflight})+b"\n")
        raise
    receipt={"schema":"fate.abstract-structural-restore.strict-derivative.v1","preflight":preflight,"strict_derivative_pass":True,"proof":proof,
        "cold_source_verified":False,"native_verified":False,"signed":False,"production_admitted":False,"art_accepted":False}
    write(out/"strict-derivative-receipt.json",encoded(receipt)+b"\n")
    print("Abstract metadata-only derivative strict raw witness comparison PASS; original stock strict failure unchanged, no cold/native/admission")

if __name__=="__main__":main(sys.argv[1:])
