"""Explicit unsigned F02 HairBase UV guide for a technical renderer diagnostic.

Uses exact bound GLB UV0, not private reference pixels, old IDs, base-color
RGB, a signed material mutation, or a production art claim. Two manually
declared tapered brush shapes test upper-lock stable painted response only.
"""
import argparse
import hashlib
import json
import math
import struct
import sys
from pathlib import Path
from preflight_original_dcc_glb import GLB,expect,LIMIT
sys.path.insert(0,str(Path(__file__).resolve().parent/"pigment"))
from assemble_pigment_bundle import encode_png

SOURCE="2a9d1838b8269bb9aa8ef33181e9fa2e9188e13033ddbe27732466512bde94b2"
MATERIAL="Fate_Hair_Base"
NODES=("Fate_Hair_BackSideShell_Study","Fate_Hair_AsymmetricFringe_Study")
SIZE=256
# Actual F02 UV0 V coordinate grows upwards on both back/side and fringe
# locks (confirmed from their real bound UV/position rows). Leave negative
# space between two broad tapering painted strokes, at upper-middle lock
# height, and feather edges. This is a deliberately visible proof guide,
# NOT the owner's approved hair art.
STROKES=(
    ((.08,.61),(.17,.69),(.29,.74),(.47,.72),(.43,.66),(.25,.63),(.13,.58)),
    ((.51,.72),(.67,.76),(.83,.70),(.94,.62),(.88,.59),(.76,.64),(.57,.67)),
)
FEATHER=.016
BAND=(.69,.16,.04,.55)
TINT=(.24,.16,.12)
VIEW_RESPONSE=0.


def sha(raw):return hashlib.sha256(raw).hexdigest()


def scalar(u,v):
    result=0.
    for polygon in STROKES:
        inside=False;distance=1.
        for (x,y),(xx,yy) in zip(polygon,polygon[1:]+polygon[:1]):
            if (y>v)!=(yy>v) and u<(xx-x)*(v-y)/(yy-y)+x:inside=not inside
            dx,dy=xx-x,yy-y
            t=max(0.,min(1.,((u-x)*dx+(v-y)*dy)/(dx*dx+dy*dy)))
            distance=min(distance,math.hypot(u-x-t*dx,v-y-t*dy))
        signed=distance if inside else -distance
        result=max(result,max(0.,min(1.,.5+signed/(2*FEATHER))))
    return round(255*result)


def inspect(raw):
    expect(sha(raw)==SOURCE,"Wrong exact original F02 diagnostic source")
    g=GLB(raw);d=g.doc
    slots=[i for i,m in enumerate(d["materials"]) if m.get("name")==MATERIAL]
    expect(len(slots)==1,"Exact unique HairBase material required")
    slot=slots[0];mat=d["materials"][slot]
    expect(mat.get("alphaMode","OPAQUE")=="OPAQUE" and
           "baseColorTexture" in mat.get("pbrMetallicRoughness",{}),"Actual opaque textured HairBase required")
    records=[]
    for node in d["nodes"]:
        if "mesh" not in node:continue
        for prim in d["meshes"][node["mesh"]]["primitives"]:
            if prim.get("material")!=slot:continue
            name=node.get("name","");expect(name in NODES,"Undeclared HairBase owner")
            _,_,rows=g.accessor(prim["attributes"]["TEXCOORD_0"],"VEC2",{5126:True});uv=list(rows)
            _,_,index_rows=g.accessor(prim["indices"],"SCALAR",{5121:True,5123:True,5125:True})
            indices=[x[0] for x in index_rows]
            expect(all(math.isfinite(k) and -.000001<=k<=1.000001 for u in uv for k in u),"Noncanonical UV0")
            expect(indices and len(indices)%3==0 and all(0<=x<len(uv) for x in indices),"Invalid triangle rows")
            fp=hashlib.sha256()
            for u in uv:fp.update(struct.pack("<2f",*u))
            for x in indices:fp.update(struct.pack("<I",x))
            hits=sum(scalar(*u)>127 for u in uv)
            expect(0<hits<len(uv),"Diagnostic stroke must actually cover a strict subset of each real UV stream")
            records.append({"node":name,"slot":MATERIAL,"uv0_index_rows_sha256":fp.hexdigest(),
                            "vertices":len(uv),"triangles":len(indices)//3,"guide_positive_vertices":hits})
    expect(sorted(x["node"] for x in records)==sorted(NODES),"Exact declared HairBase node ownership required")
    return records


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("glb",type=Path);p.add_argument("output",type=Path);args=p.parse_args()
    source=args.glb.resolve(strict=True);out=args.output.resolve()
    expect(not out.exists() and not out.is_relative_to(source.parent),"Choose a new separate diagnostic output")
    with source.open("rb") as f:raw=f.read(LIMIT+1)
    records=inspect(raw)
    pixels=bytes(scalar((x+.5)/SIZE,(y+.5)/SIZE) for y in range(SIZE) for x in range(SIZE))
    png=encode_png(SIZE,SIZE,0,pixels)
    expect(0<sum(q>127 for q in pixels)<len(pixels),"Degenerate diagnostic mask")
    expect(sha(source.read_bytes())==SOURCE,"Source changed during guide review")
    out.mkdir()
    with (out/"hair-guide.png").open("xb") as f:f.write(png)
    receipt={"schema":"fate.original.f02.hair_band_diagnostic.v1","source_glb_sha256":SOURCE,
             "material_slot":MATERIAL,"actual_uv0_streams":records,"brush_strokes_uv0":STROKES,
             "feather_uv":FEATHER,"resolution":SIZE,"guide_sha256":sha(png),
             "white_or_soft_mask_texels":sum(q>0 for q in pixels),"band":BAND,"tint_linear":TINT,
             "view_response":VIEW_RESPONSE,"source_modified":False,"signed_runtime_material":False,
             "native_admission":False,"artist_acceptance":False}
    with (out/"guide-review.json").open("x") as f:json.dump(receipt,f,indent=2);f.write("\n")


if __name__=="__main__":main()
