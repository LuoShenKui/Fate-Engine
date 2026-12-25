#!/usr/bin/env python3
"""Pack an artist's grayscale shadow mask into B of a signed Face SDF atlas."""
import argparse
import copy
import hashlib
import io
import json
import math
import os
from pathlib import Path
import tempfile

from PIL import Image


def sha(data):
    return hashlib.sha256(data).hexdigest()


def encode(value):
    return (json.dumps(value, indent=2, ensure_ascii=False, allow_nan=False)+"\n").encode()


def local_file(root, parent, value):
    path=Path(value)
    if path.is_absolute():
        raise ValueError("Expected a project-local relative path")
    p=(parent/path).resolve(strict=True)
    if not p.is_relative_to(root) or not p.is_file():
        raise ValueError("Signed asset must remain inside the project")
    return p


def signed_read(root,parent,entry,limit=8*1024*1024):
    path=local_file(root,parent,entry["path"])
    if not 0<path.stat().st_size<=limit:
        raise ValueError("Signed input exceeds its byte budget")
    data=path.read_bytes()
    if sha(data)!=entry["sha256"]:
        raise ValueError(f"Signed fingerprint mismatch: {path.name}")
    return path,data


def immutable_write(path,data):
    if path.exists() or path.is_symlink():
        if path.is_symlink() or path.read_bytes()!=data:
            raise ValueError(f"Refusing to overwrite {path.name}")
        return
    f=tempfile.NamedTemporaryFile(dir=path.parent,prefix=".face-shadow-",delete=False)
    temp=Path(f.name)
    try:
        with f:
            f.write(data);f.flush();os.fsync(f.fileno())
        try:
            os.link(temp,path)
        except FileExistsError:
            if path.is_symlink() or path.read_bytes()!=data:
                raise ValueError(f"Refusing to overwrite {path.name}")
    finally:
        temp.unlink()


def pack(project,mask,output,slot,strength,tint):
    project=project.resolve(strict=True);root=project.parent
    if output.is_symlink() or output.parent.resolve()!=root or output.resolve()==project:
        raise ValueError("Output must be a distinct descriptor in the original project directory")
    if len(tint)!=3 or not all(not isinstance(v,bool) and isinstance(v,(int,float)) and math.isfinite(v) and 0<=v<=1 for v in (strength,*tint)):
        raise ValueError("Strength and three linear tint multipliers must be finite in [0,1]")
    original=project.read_bytes();config=json.loads(original)
    profile,profile_raw=signed_read(root,root,config["character"]["material_profile"])
    material=json.loads(profile_raw)
    authored=material["materials"][slot]
    if authored.get("semantic")!="Skin" or authored.get("region")!="Face":
        raise ValueError("Choose an existing signed Face/Skin material")
    field=authored["face_field"]
    atlas,atlas_raw=signed_read(root,profile.parent,{"path":field["png"],"sha256":field["sha256"]},1024*1024)
    with Image.open(io.BytesIO(atlas_raw)) as source:
        if source.format!="PNG" or source.mode!="RGBA":
            raise ValueError("The signed face field must be an 8-bit RGBA PNG")
        if source.width*source.height>4_194_304:
            raise ValueError("Face atlas exceeds the supported pixel budget")
        r,g,old_b,a=source.split()
    with Image.open(mask) as art:
        if art.format!="PNG" or art.mode!="L" or art.size!=r.size:
            raise ValueError("Paint mask must be one grayscale PNG matching the face field dimensions")
        blue=art.copy()
    out_atlas=Image.merge("RGBA",(r,g,blue,a))
    target=io.BytesIO();out_atlas.save(target,format="PNG",compress_level=6)
    atlas_data=target.getvalue()
    if len(atlas_data)>1024*1024:
        raise ValueError("Signed face field would exceed the native 1 MiB limit")
    with Image.open(io.BytesIO(atlas_data)) as check:
        cr,cg,cb,ca=check.split()
        if cr.tobytes()!=r.tobytes() or cg.tobytes()!=g.tobytes() or ca.tobytes()!=a.tobytes() or cb.tobytes()!=blue.tobytes():
            raise ValueError("Unexpected face-field channel modification")
    image_hash=sha(atlas_data);image_name=f"face-painted-{image_hash}.png"
    revised=copy.deepcopy(material);target_field=revised["materials"][slot]["face_field"]
    target_field["png"]=image_name;target_field["sha256"]=image_hash
    target_field["painted_shadow"]={"strength":strength,"tint_linear":list(tint)}
    profile_data=encode(revised);profile_hash=sha(profile_data)
    profile_path=profile.parent/f"face-painted-{profile_hash}.json"
    result=copy.deepcopy(config)
    result["character"]["material_profile"]={"path":profile_path.relative_to(root).as_posix(),"sha256":profile_hash}
    doc_data=encode(result)
    if output.exists() and output.read_bytes()!=doc_data:
        raise ValueError(f"Refusing to overwrite {output.name}")
    if project.read_bytes()!=original or profile.read_bytes()!=profile_raw or atlas.read_bytes()!=atlas_raw:
        raise ValueError("Source changed while packing the mask")
    immutable_write(profile.parent/image_name,atlas_data)
    immutable_write(profile_path,profile_data)
    if project.read_bytes()!=original or profile.read_bytes()!=profile_raw or atlas.read_bytes()!=atlas_raw:
        raise ValueError("Source changed before publishing the descriptor")
    immutable_write(output,doc_data)
    return {"source_atlas_sha256":sha(atlas_raw),"painted_atlas_sha256":image_hash,
            "signed_material_sha256":profile_hash,"source_rg_alpha_exact":True,
            "mask_changed_pixels":sum(a!=b for a,b in zip(old_b.tobytes(),blue.tobytes())),
            "slot":slot,"strength":strength,"tint_linear":tint,"derived_project":str(output)}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("project",type=Path);p.add_argument("mask",type=Path);p.add_argument("output_project",type=Path)
    p.add_argument("--slot",required=True);p.add_argument("--strength",type=float,required=True)
    p.add_argument("--tint",type=float,nargs=3,required=True)
    a=p.parse_args()
    try:
        print(json.dumps(pack(a.project,a.mask,a.output_project,a.slot,a.strength,a.tint),indent=2))
    except (OSError,ValueError,KeyError,TypeError) as ex:
        p.error(str(ex))


if __name__=="__main__":
    main()
