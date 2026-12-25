#!/usr/bin/env python3
"""Check authored-street swap-chain color transfer through actual X11 resizes.

Run against an isolated, authenticated X11 virtual display with SDL x11 and
Vulkan available. Requires xdotool, ImageMagick import, and Pillow.
"""
import argparse
from collections import Counter
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import time

from PIL import Image

# The signed street faces clear sky in this sample window. These are the exact
# byte triples from the known clear color before and after sRGB transfer.
SCENE_DISPLAY_RGB = (108, 125, 142)
SCENE_LINEAR_RGB = (38, 52, 69)
SIZES = ((1280, 720), (800, 450), (1000, 600), (1280, 720))


def capture(win, dst, size, expected):
    stable = 0
    last = None
    for _ in range(40):
        subprocess.run(("import", "-window", win, dst), check=True, timeout=10)
        with Image.open(dst) as png:
            if png.size == size:
                tile = png.convert("RGB").crop((6, 12, 22, 26))
                rgb = tile.tobytes()
                colors = Counter(zip(rgb[::3], rgb[1::3], rgb[2::3], strict=True))
                color, count = colors.most_common(1)[0]
                last = color
                if count == tile.width * tile.height and color == expected:
                    stable += 1
                    if stable == 3:
                        return color
                else:
                    stable = 0
            else:
                stable = 0
        time.sleep(.35)
    raise ValueError(f"{size}: expected stable sky {expected}; last sample was {last}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("project", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--negative-control", action="store_true",
                        help="Assert legacy linear output after resize using the known-broken runtime")
    args = parser.parse_args()
    exe, project, out = (p.resolve() for p in (args.runtime, args.project, args.out))
    if out == project.parent or project.parent in out.parents:
        raise ValueError("Keep evidence outside the signed street")
    out.mkdir()
    env = dict(os.environ, SDL_VIDEODRIVER="x11", LP_NUM_THREADS="1")
    base = sha256(project.read_bytes()).hexdigest()
    with (out / "window.log").open("w") as log:
        process = subprocess.Popen([exe, "--view-project", project], cwd=out,
                                   stdout=log, stderr=subprocess.STDOUT, env=env)
        try:
            for _ in range(40):
                result = subprocess.run(("xdotool", "search", "--all", "--pid", str(process.pid), "--onlyvisible",
                                         "--name", "Fate Native Room"), capture_output=True, text=True, timeout=5)
                if result.returncode == 0 and len(result.stdout.split()) == 1:
                    win = result.stdout.strip()
                    break
                if process.poll() is not None:
                    raise RuntimeError("Native street process stopped before displaying its window")
                time.sleep(.25)
            else:
                raise RuntimeError("Could not identify exactly one native SDL street window")
            stages = []
            for index, size in enumerate(SIZES):
                if index:
                    subprocess.run(("xdotool", "windowsize", "--sync", win, *map(str, size)), check=True, timeout=10)
                    time.sleep(3)
                image = out / f"{index}-{size[0]}x{size[1]}.png"
                expected = SCENE_LINEAR_RGB if args.negative_control and index else SCENE_DISPLAY_RGB
                actual = capture(win, image, size, expected)
                stages.append(dict(size=size, sky_rgb=actual, screenshot_sha256=sha256(image.read_bytes()).hexdigest()))
        finally:
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
    if sha256(project.read_bytes()).hexdigest() != base:
        raise ValueError("Resize changed the authored project")
    summary = dict(runtime_sha256=sha256(exe.read_bytes()).hexdigest(), scene_project_sha256=base,
                   legacy_negative_control=args.negative_control, stages=stages, desktop="virtual Linux X11 Vulkan")
    (out / "receipt.json").write_text(json.dumps(summary, indent=2) + "\n")
    print(json.dumps(summary))


if __name__ == "__main__":
    main()
