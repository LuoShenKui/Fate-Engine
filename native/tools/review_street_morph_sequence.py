#!/usr/bin/env python3
"""Validate the moving A/B frames and build a side-by-side human review clip.

The native probe renders each pair from the same simulation tick. Linear RGBA
hashes are checked before converting to sRGB. This is evidence for visual
review, not an automatic judgment of art quality.
"""
import argparse
import csv
from hashlib import sha256
import json
from pathlib import Path
import subprocess

from PIL import Image, ImageDraw
from verify_street_cheek_pair import pixel_hashes

W, H, FIRST, COUNT = 640, 360, 24, 96


def curve(i):
    linear = i / 255
    srgb = 12.92 * linear if linear <= .0031308 else 1.055 * linear ** (1/2.4) - .055
    return round(255 * srgb)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("sequence", type=Path)
    parser.add_argument("receipt", type=Path)
    parser.add_argument("--video", type=Path)
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--playback-fps", type=int, choices=(15, 30, 60), default=60,
                        help="Play each verified 60 Hz frame once at a lower rate for review")
    args = parser.parse_args()
    log = args.log.read_text()
    if "Doorless project smoke: 168 runtime frames" not in log:
        raise ValueError("Incomplete native runtime pass")
    rows = list(csv.reader(log.splitlines()))
    counts = [(int(row[1]), int(row[2]), int(row[3]), int(row[4]))
              for row in rows if row and row[0] == "StreetCameraMorph"]
    if ([i[0] for i in counts] != list(range(FIRST, FIRST + COUNT))
            or any(pose not in (0, 1) or not 0 <= changed <= W * H or same != 1
                   for _, pose, changed, same in counts)):
        raise ValueError("Incomplete or non-repeatable camera morph probe")
    expected = pixel_hashes(log)
    pixels = W * H * 4
    paths = [args.sequence / name for name in ("enabled.rgba", "disabled.rgba")]
    if any(path.stat().st_size != pixels * COUNT for path in paths):
        raise ValueError("Incomplete raw sequence")
    frames = []
    lut = [curve(i) for i in range(256)] * 3
    video = None
    try:
        if args.video:
            video = subprocess.Popen([
                args.ffmpeg, "-n", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24",
                "-video_size", f"{2*W}x{H+32}", "-framerate", str(args.playback_fps), "-i", "pipe:0",
                "-an", "-c:v", "libx264", "-pix_fmt", "yuv420p", str(args.video)
            ], stdin=subprocess.PIPE)
        with paths[0].open("rb") as on, paths[1].open("rb") as off:
            for index, checksums in enumerate(expected, FIRST):
                samples = (on.read(pixels), off.read(pixels))
                if tuple(sha256(b).hexdigest() for b in samples) != checksums:
                    raise ValueError(f"Frame {index}: raw sequence did not reproduce the render")
                _, publish, changed, _ = counts[index - FIRST]
                frames.append(dict(frame=index, pose_published=bool(publish), changed_linear_rgba_pixels=changed))
                if video:
                    panel = Image.new("RGB", (2*W,H+32), "#222222")
                    draw = ImageDraw.Draw(panel)
                    label = f"Frame {index:03d}  /  {'new pose' if publish else 'held pose'}"
                    draw.text((8,10), f"Camera morph ON  |  {label}  |  {changed} pixels", fill="white")
                    draw.text((W+8,10), f"Camera morph OFF  |  {label}", fill="white")
                    for n, sample in enumerate(samples):
                        frame = Image.frombytes("RGBA",(W,H),sample).convert("RGB").point(lut)
                        panel.paste(frame,(n*W,32))
                    video.stdin.write(panel.tobytes())
        if video:
            video.stdin.close()
            if video.wait():
                raise RuntimeError("Could not encode the complete camera morph sequence")
    finally:
        if video and video.poll() is None:
            video.kill()
            video.wait()
    if not any(frame["changed_linear_rgba_pixels"] for frame in frames):
        raise ValueError("No visibly affected frames in the bound review")
    with args.receipt.open("x") as out:
        json.dump(dict(frames=frames, paired_hashes_verified=len(frames), logical_hz=60,
                       video_playback_fps=args.playback_fps if args.video else None,
                       visual_acceptance=False), out, indent=2)
        out.write("\n")


if __name__ == "__main__":
    main()
