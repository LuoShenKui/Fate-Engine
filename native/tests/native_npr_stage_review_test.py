#!/usr/bin/env python3
"""Opt-in native Vulkan isolated stage A/B/A receipt and immutable input gate."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import uuid
import zlib

STAGES=("eye-detail","hair-detail","face-detail","face-layer-reveal","actor-outline",
        "authored-camera-morph","independent-actor-key","independent-face-key")
ANGLES=(0,45,180)
DIM=(640,480)


def sha(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f,"sha256").hexdigest()


def snapshot(root):
    result={}
    for p in root.rglob("*"):
        assert not p.is_symlink(),p
        name=p.relative_to(root).as_posix()
        if p.is_file():result[name]=("file",sha(p))
        elif p.is_dir():result[name]=("directory",None)
        else:raise ValueError(f"Unsupported source closure entry {p}")
    return result


def decode_png_rgba8(data, dims=DIM):
    """Independently decode the actual non-interlaced RGBA8 sRGB PNG."""
    assert data[:8]==bytes.fromhex("89504e470d0a1a0a")
    pos=8;idat=[];seen_header=seen_srgb=seen_end=False
    while pos<len(data):
        assert pos+12<=len(data)
        size=struct.unpack_from(">I",data,pos)[0]
        typ=data[pos+4:pos+8];end=pos+8+size
        assert end+4<=len(data)
        chunk=data[pos+8:end]
        assert zlib.crc32(typ+chunk)&0xffffffff==struct.unpack_from(">I",data,end)[0]
        pos=end+4
        if typ==b"IHDR":
            assert not seen_header and size==13
            width,height,depth,color,compression,filter_method,interlace=struct.unpack(">IIBBBBB",chunk)
            assert (width,height)==dims and (depth,color,compression,filter_method,interlace)==(8,6,0,0,0)
            seen_header=True
        elif typ==b"sRGB":
            assert seen_header and not seen_srgb and size==1 and chunk[0]<=3
            seen_srgb=True
        elif typ==b"IDAT":
            assert seen_header and not seen_end
            idat.append(chunk)
        elif typ==b"IEND":
            assert not seen_end and size==0 and pos==len(data)
            seen_end=True
    assert seen_header and seen_srgb and seen_end and idat
    width,height=dims;stride=width*4;expected=(stride+1)*height
    decomp=zlib.decompressobj()
    raw=decomp.decompress(b"".join(idat),expected+1)
    assert len(raw)==expected and decomp.eof and not decomp.unconsumed_tail and not decomp.unused_data
    previous=bytearray(stride);pixels=bytearray()
    for y in range(height):
        at=y*(stride+1);kind=raw[at]
        assert kind<=4
        row=bytearray(raw[at+1:at+1+stride])
        if kind:
            for k in range(stride):
                a=row[k-4] if k>=4 else 0
                b=previous[k]
                c=previous[k-4] if k>=4 else 0
                if kind==1:v=a
                elif kind==2:v=b
                elif kind==3:v=(a+b)//2
                else:
                    p=a+b-c;pa=abs(p-a);pb=abs(p-b);pc=abs(p-c)
                    v=a if pa<=pb and pa<=pc else b if pb<=pc else c
                row[k]=(row[k]+v)&255
        pixels.extend(row);previous=row
    return bytes(pixels)


def png_difference(a,b,dims=DIM):
    """Encoded sRGB differences, not reconstructed linear RGBA8 evidence."""
    assert len(a)==len(b)==dims[0]*dims[1]*4
    if a==b:return 0,0,None
    rgb=alpha=0;bounds=None
    for i in range(0,len(a),4):
        if a[i+3]!=b[i+3]:alpha+=1
        if a[i:i+3]==b[i:i+3]:continue
        rgb+=1;x=(i//4)%dims[0];y=(i//4)//dims[0]
        if bounds is None:bounds=[x,y,x,y]
        else:bounds=[min(bounds[0],x),min(bounds[1],y),max(bounds[2],x),max(bounds[3],y)]
    return rgb,alpha,bounds


def verify(out):
    report=json.loads((out/"npr-stage-review.json").read_text())
    assert report["schema"]=="fate.native.npr-stage-review.v1"
    assert report["capture_mode"]=="primary_head_stage_ab_a" and report["result"]=="completed"
    assert report["renderer"]=="Vulkan offscreen" and not report["project_modified"] and not report["visual_accepted"]
    pose=report["pose"];frame=report["framing"];fidelity=report["fidelity"]
    assert pose["kind"]=="bind" and pose["expression"]=="neutral" and pose["matrix_count"]>0
    assert not pose["animation_advanced"] and not pose["physics_advanced"]
    assert len(pose["matrices_sha256"])==64
    assert fidelity["viewport_samples"]==1 and len(fidelity["preset_sha256"])==len(fidelity["ramp_sha256"])==64
    assert tuple(frame["resolution"])==DIM and frame["crop"]=="none"
    files=set()
    def image(meta):
        name=meta["file"];assert name not in files and Path(name).name==name
        files.add(name);path=out/name;assert not path.is_symlink()
        payload=path.read_bytes()
        assert hashlib.sha256(payload).hexdigest()==meta["sha256"] and len(meta["linear_rgba_sha256"])==64
        return decode_png_rgba8(payload)
    assert tuple(v["azimuth_degrees"] for v in report["views"])==ANGLES
    active=observed=0
    observed_ids=set();png_observed_ids=set();inactive_ids=set();configured_rows=[]
    for v in report["views"]:
        assert v["pose_matrices_sha256"]==pose["matrices_sha256"] and v["camera_target"]==frame["camera_target"]
        angle=math.radians(v["azimuth_degrees"]);p=frame["camera_target"];r=frame["horizontal_radius_m"]
        want=(p[0]+r*math.sin(angle),p[1]+frame["eye_offset_y_m"],p[2]+(-1 if frame["faces_negative_z"] else 1)*r*math.cos(angle))
        assert all(math.isclose(a,b,abs_tol=2e-5) for a,b in zip(v["camera_eye"],want))
        baseline=v["baseline"];base_pixels=image(baseline)
        shadow=v["shadow_state"]
        assert set(shadow)=={"static_builds","actor_builds","static_active","actor_active"}
        assert shadow["static_builds"]>=0 and shadow["actor_builds"]>=0
        assert tuple(s["id"] for s in v["stages"])==STAGES
        configured_rows.append(tuple(s["configured"] for s in v["stages"]))
        for s in v["stages"]:
            if not s["configured"]:
                assert s["status"]=="inactive" and "disabled" not in s and "restored" not in s
                inactive_ids.add(s["id"]);continue
            active+=1
            disabled_pixels=image(s["disabled"]);restored_pixels=image(s["restored"])
            assert restored_pixels==base_pixels
            assert s["baseline_replay_exact"] and s["scene_outline_state_retained"] and s["scene_shadow_cache_state_retained"]
            for k in ("sha256","linear_rgba_sha256"):assert s["restored"][k]==baseline[k]
            rgb=s["changed_rgb_pixels"];alpha=s["changed_alpha_pixels"];bounds=s["changed_rgb_bounds_png_inclusive"]
            assert 0<=rgb<=DIM[0]*DIM[1] and 0<=alpha<=DIM[0]*DIM[1]
            assert not s["color_only"] or alpha==0
            if rgb:
                assert len(bounds)==4 and 0<=bounds[0]<=bounds[2]<DIM[0] and 0<=bounds[1]<=bounds[3]<DIM[1]
                assert 0<s["maximum_linear_rgb_delta_8bit"]<=255
            else:assert bounds is None and s["maximum_linear_rgb_delta_8bit"]==0
            encoded_rgb,encoded_alpha,encoded_bounds=png_difference(base_pixels,disabled_pixels)
            # RGB transfer is monotonic but not injective at 8 bits: encoded
            # changes can vanish, never reconstruct exact linear RGB masks.
            # Alpha is not transferred; its changed count must be exact.
            assert encoded_rgb<=rgb and encoded_alpha==alpha
            if encoded_bounds:
                assert bounds and bounds[0]<=encoded_bounds[0]<=encoded_bounds[2]<=bounds[2] and bounds[1]<=encoded_bounds[1]<=encoded_bounds[3]<=bounds[3]
            if encoded_rgb or encoded_alpha:png_observed_ids.add(s["id"])
            changed=rgb or alpha
            assert s["status"]==("observed" if changed else "unobserved")
            assert (s["disabled"]["linear_rgba_sha256"]!=baseline["linear_rgba_sha256"])==bool(changed)
            if changed:observed+=1;observed_ids.add(s["id"])
    assert len(set(configured_rows))==1
    assert report["active_stage_view_cases"]==active and report["observed_stage_view_cases"]==observed
    assert len(files)==len(ANGLES)+2*active==report["png_image_count"]
    assert set(p.name for p in out.iterdir())==files|{"npr-stage-review.json"}
    return report,observed_ids,inactive_ids,png_observed_ids


def run(args,out):
    runtime=args.runtime.resolve(strict=True);project=args.project.resolve(strict=True);out=out.resolve()
    assert not out.exists() and not out.is_relative_to(project.parent)
    before=snapshot(project.parent)
    # Direct real CLI negative, not just a Python wrapper-side restriction.
    forbidden=project.parent/("must-not-create-stage-"+uuid.uuid4().hex)
    denial=subprocess.run([runtime,"--capture-npr-stages",project,forbidden],capture_output=True,text=True,timeout=45)
    assert denial.returncode!=0 and "outside the source Project directory" in denial.stderr and not forbidden.exists()
    with tempfile.TemporaryDirectory(prefix="fate-stage-alias-",dir=out.parent) as d:
        alias=Path(d)/"alias"
        try:alias.symlink_to(project.parent,target_is_directory=True)
        except OSError:
            if sys.platform!="win32":raise
        else:
            alias_output=alias/forbidden.name
            denial=subprocess.run([runtime,"--capture-npr-stages",project,alias_output],capture_output=True,text=True,timeout=45)
            assert denial.returncode!=0 and "outside the source Project directory" in denial.stderr and not alias_output.exists()
    assert before==snapshot(project.parent)
    subprocess.run([runtime,"--capture-npr-stages",project,out],check=True,timeout=300)
    report,observed,inactive,png_observed=verify(out)
    assert set(args.require_observed)<=observed and set(args.require_observed)<=png_observed and set(args.require_inactive)<=inactive
    # Verify signed source identity and selected fidelity file bytes from actual Project closure.
    authored=json.loads(project.read_text());scene_at=project.parent/authored["asset_manifest"]
    scene=json.loads(scene_at.read_text());actor_at=project.parent/authored["character"]["asset_manifest"]
    actor=json.loads(actor_at.read_text())
    assert report["scene_sha256"]==sha(scene_at.parent/scene["runtime"]["entry"])
    assert report["character_sha256"]==sha(actor_at.parent/actor["runtime"]["entry"])
    assert report["recipe_sha256"]==sha(project.parent/authored["recipe"])
    assert report["material_sha256"]==sha(project.parent/authored["character"]["material_profile"]["path"])
    identity=authored["character"].get("identity_profile")
    assert report["identity_sha256"]==(sha(project.parent/identity["path"]) if identity else "")
    preset_paths=[project.parent/z["path"] for z in authored["fidelity"]["presets"]]
    preset=next(path for path in preset_paths if json.loads(path.read_text())["id"]==report["fidelity"]["id"])
    preset_doc=json.loads(preset.read_text())
    assert report["fidelity"]["preset_sha256"]==sha(preset)
    assert report["fidelity"]["ramp_sha256"]==sha(preset.parent/preset_doc["ramp"])
    captured=snapshot(out)
    repeat=subprocess.run([runtime,"--capture-npr-stages",project,out],capture_output=True,text=True,timeout=45)
    assert repeat.returncode!=0 and "new output directory" in repeat.stderr
    assert snapshot(out)==captured and before==snapshot(project.parent)
    if args.negative_project:
        negative=args.negative_project.resolve(strict=True)
        assert not out.is_relative_to(negative.parent)
        prior=snapshot(negative.parent)
        with tempfile.TemporaryDirectory(prefix="fate-stage-negative-",dir=out.parent) as d:
            refused=Path(d)/"must-not-exist"
            denial=subprocess.run([runtime,"--capture-npr-stages",negative,refused],capture_output=True,text=True,timeout=45)
            assert denial.returncode!=0 and "selected 1x Fidelity and single primary actor" in denial.stderr
            assert not refused.exists()
        assert prior==snapshot(negative.parent)
    print("Actual native NPR stages completed;",report["active_stage_view_cases"],"active;",
          report["observed_stage_view_cases"],"observed; exact replays and source closure unchanged.",
          "Linear observed:",sorted(observed),"Encoded PNG observed:",sorted(png_observed),"Inactive:",sorted(inactive))


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("runtime",type=Path);p.add_argument("project",type=Path);p.add_argument("output",type=Path,nargs="?")
    p.add_argument("--require-observed",nargs="*",default=[]);p.add_argument("--require-inactive",nargs="*",default=[])
    p.add_argument("--negative-project",type=Path)
    args=p.parse_args()
    if args.output is not None:run(args,args.output)
    else:
        with tempfile.TemporaryDirectory(prefix="fate-npr-stage-review-") as d:
            run(args,Path(d)/"capture")


if __name__=="__main__":main()
