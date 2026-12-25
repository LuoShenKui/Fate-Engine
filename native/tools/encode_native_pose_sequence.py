#!/usr/bin/env python3
"""Encode verified sequential native linear RGBA captures; no invented frames."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import numpy as np

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("log",type=Path)
    p.add_argument("rgba",type=Path)
    p.add_argument("mp4",type=Path)
    p.add_argument("receipt",type=Path)
    a=p.parse_args()
    dimensions=None; summary=None; hashes={}
    for line in a.log.read_text().splitlines():
        f=line.split(",")
        if f[0]=="StreetPoseCaptureResolution":dimensions=tuple(map(int,f[1:]))
        elif f[0]=="StreetPoseCapture":
            i=int(f[1])
            if i in hashes:raise ValueError("Duplicate native frame")
            hashes[i]=f[2]
        elif f[0]=="StreetPoseCaptureSummary":summary=tuple(map(int,f[1:]))
    if dimensions!=(960,540) or len(hashes) not in (168,360) or set(hashes)!=set(range(len(hashes))) or summary!=(len(hashes),1):
        raise ValueError("Expected complete deterministic full sequence")
    w,h=dimensions; n=w*h*4
    if a.rgba.stat().st_size!=n*len(hashes):raise ValueError("Incorrect raw length")
    if a.mp4.exists() or a.receipt.exists():raise FileExistsError("Choose new evidence paths")
    lut=np.round(255*np.where(np.arange(256)/255<=.0031308,12.92*np.arange(256)/255,
                   1.055*(np.arange(256)/255)**(1/2.4)-.055)).clip(0,255).astype(np.uint8)
    # Encode only into a temporary location. A failed frame digest cannot leave
    # a published partial movie or overwrite an existing verified file.
    with tempfile.TemporaryDirectory(dir=a.mp4.parent) as tmp:
        output=Path(tmp)/"sequence.mp4"
        with a.rgba.open("rb") as raw:
            proc=subprocess.Popen(["ffmpeg","-v","error","-f","rawvideo","-pix_fmt","rgb24",
                "-s",f"{w}x{h}","-r","60","-i","-","-an","-c:v","libx264","-pix_fmt","yuv420p",
                "-crf","16","-movflags","+faststart",str(output)],stdin=subprocess.PIPE)
            try:
                for i in range(len(hashes)):
                    data=raw.read(n)
                    if hashlib.sha256(data).hexdigest()!=hashes[i]:raise ValueError(f"Native frame {i} digest mismatch")
                    rgb=lut[np.frombuffer(data,np.uint8).reshape(h,w,4)[:,:,:3]]
                    proc.stdin.write(rgb.tobytes())
                proc.stdin.close()
                if proc.wait()!=0:raise ValueError("Video encoding failed")
            except BaseException:
                proc.kill();proc.wait();raise
        probe=json.loads(subprocess.check_output(["ffprobe","-v","error","-select_streams","v:0",
            "-show_entries","stream=width,height,r_frame_rate,nb_frames","-of","json",str(output)]))
        info=probe["streams"][0]
        if (info["width"],info["height"],info["r_frame_rate"],int(info["nb_frames"]))!=(w,h,"60/1",len(hashes)):
            raise ValueError("Encoded frame count/resolution/cadence mismatch")
        with a.rgba.open("rb") as source, output.open("rb") as encoded:
            source_hash=hashlib.file_digest(source,"sha256").hexdigest()
            video_hash=hashlib.file_digest(encoded,"sha256").hexdigest()
        info.update(native_frames=len(hashes),source_rgba_sha256=source_hash,video_sha256=video_hash,
                    capture="60 Hz logical offscreen frames, not measured real-time performance",
                    artistic_acceptance=False)
        output.rename(a.mp4)
        a.receipt.write_text(json.dumps(info,indent=2)+"\n")
if __name__=="__main__":main()
