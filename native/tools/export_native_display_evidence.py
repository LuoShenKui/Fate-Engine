#!/usr/bin/env python3
"""Export display-ready sRGB PNGs from original native linear RGBA8 evidence.

Only digest-matching native capture frames are accepted; their original
measurement bytes are never modified. Native Play performs the same sRGB
transfer in its swap chain. Quantized readback derivatives are not claimed
bit-identical to physical display pixels.
"""
from pathlib import Path
import argparse
import hashlib
import json
import tempfile
import os
import re
from PIL import Image, PngImagePlugin

def sha(data):
    return hashlib.sha256(data).hexdigest()

def transfer(v):
    x=v/255
    return round(255*(12.92*x if x<=.0031308 else 1.055*x**(1/2.4)-.055))

LUT=bytes(transfer(i) for i in range(256))

def display_rgba(linear):
    if len(linear)%4:raise ValueError("Invalid RGBA8 byte length")
    result=bytearray(linear)
    for channel in range(3): result[channel::4]=linear[channel::4].translate(LUT)
    return bytes(result)

def capture_metadata(log):
    dimensions=[];frames={}
    for line in log.read_text().splitlines():
        if line.startswith("StreetPoseCaptureResolution,"):
            x=line.split(",");dimensions.append((int(x[1]),int(x[2])))
        elif line.startswith("StreetPoseCapture,"):
            x=line.split(",");i=int(x[1]);h=x[2]
            if i<0 or i in frames or not re.fullmatch(r"[0-9a-f]{64}",h):raise ValueError("Invalid/duplicate capture hash")
            frames[i]=h
    if len(dimensions)!=1 or not frames:raise ValueError("Missing native resolution or frame hashes")
    w,h=dimensions[0]
    if not 0<w<=65535 or not 0<h<=65535:raise ValueError("Invalid native dimensions")
    return w,h,frames

def export(log,source,outputs,selected=None):
    log=Path(log).resolve(strict=True);source=Path(source).resolve(strict=True);outputs=Path(outputs)
    if outputs.exists():raise FileExistsError("Choose a new output directory")
    w,h,frames=capture_metadata(log)
    selected=set(frames) if selected is None else set(selected)
    if not selected or not selected<=frames.keys():raise ValueError("Requested frame not in native capture log")
    need=w*h*4
    if source.is_file():
        if source.stat().st_size!=need*len(frames):raise ValueError("Wrong raw capture byte length")
    elif not source.is_dir():raise ValueError("Choose the native raw stream or selected linear PNG directory")
    outputs.parent.mkdir(parents=True,exist_ok=True)
    receipts={}
    with tempfile.TemporaryDirectory(prefix=".fate-display-",dir=outputs.parent) as tmp:
        dest=Path(tmp)/"output";dest.mkdir()
        def handle(i,raw):
            if len(raw)!=need or sha(raw)!=frames[i]:raise ValueError(f"Native linear RGBA SHA mismatch at frame {i}")
            if i not in selected:return
            rgba=display_rgba(raw)
            if rgba[3::4]!=raw[3::4]:raise AssertionError("Alpha changed")
            path=dest/f"{i}-display-srgb.png"
            info=PngImagePlugin.PngInfo();info.add(b"sRGB",b"\x00")
            Image.frombytes("RGBA",(w,h),rgba).save(path,pnginfo=info)
            receipts[str(i)]={"linear_raw_sha256":frames[i],"display_rgba_sha256":sha(rgba),"display_png_sha256":sha(path.read_bytes())}
        if source.is_file():
            # Native log order is the raw stream order, even when frames sampled.
            with source.open("rb") as stream:
                for i in frames:handle(i,stream.read(need))
        else:
            for i in frames:
                if i not in selected:continue
                with Image.open(source/f"{i}.png") as img:
                    if img.mode!="RGBA" or img.size!=(w,h) or "srgb" in img.info:
                        raise ValueError(f"Expected unencoded native RGBA8 at frame {i}")
                    handle(i,img.tobytes())
        if set(map(int,receipts))!=selected:raise ValueError("Incomplete display export")
        manifest={"input_transfer":"native linear RGBA8","display_transfer":"sRGB IEC 61966-2-1 once","width":w,"height":h,"alpha_unchanged":True,"original_measurement_preserved":True,"not_exact_physical_window_pixels":True,"frames":receipts}
        (dest/"display-manifest.json").write_text(json.dumps(manifest,indent=2)+"\n")
        if outputs.exists():raise FileExistsError("Output appeared during export")
        os.rename(dest,outputs)
    return manifest

if __name__=="__main__":
    a=argparse.ArgumentParser(description=__doc__);a.add_argument("--log",type=Path,required=True);a.add_argument("--source",type=Path,required=True);a.add_argument("--output",type=Path,required=True);a.add_argument("--frame",type=int,action="append");v=a.parse_args()
    print(json.dumps(export(v.log,v.source,v.output,v.frame),indent=2))
