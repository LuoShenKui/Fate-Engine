#!/usr/bin/env python3
"""Rehearse original vs dressed Fate street and produce a moving contact sheet."""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import struct
import subprocess

from PIL import Image, ImageDraw

from review_street_morph_sequence import COUNT, FIRST, H, W, curve
from verify_street_camera import measure, rows
from verify_street_cheek_pair import pixel_hashes


def road_geometry(project, asset="original-street-road"):
    raw = (project.parent/asset/"mesh.glb").read_bytes()
    width = struct.unpack_from("<I",raw,12)[0]
    doc, binary = json.loads(raw[20:20+width]), raw[28+width:]
    def read(index, layout):
        accessor = doc["accessors"][index]
        view = doc["bufferViews"][accessor["bufferView"]]
        data = binary[view["byteOffset"]:view["byteOffset"]+view["byteLength"]]
        values = list(struct.iter_unpack(layout,data))
        if len(values) != accessor["count"]:
            raise ValueError("Unexpected generated accessor length")
        return values
    geometry, matching_uv_corners = {}, 0
    for part in doc["meshes"][0]["primitives"]:
        material = doc["materials"][part["material"]]
        name, attrs = material["name"], part["attributes"]
        xyz = geometry[name] = read(attrs["POSITION"],"<fff")
        if name != "asphalt" or "TEXCOORD_0" not in attrs:
            continue
        uv = read(attrs["TEXCOORD_0"],"<ff")
        for (x,_,z),(u,v) in zip(xyz,uv,strict=True):
            if max(abs(u-x/3),abs(v+abs(z)/3)) > 1e-6:
                raise ValueError("Approach asphalt phase no longer matches the original street")
            if abs(abs(x)-3.) < 1e-6:
                matching_uv_corners += 1
    return geometry, matching_uv_corners


def verify_landmarks(old, new):
    """Require the paired projects to differ only in the two signed storefronts."""
    names = tuple("original-street-"+side for side in ("north","south"))
    expected = {Path("scene.recipe.json"), *(Path(name)/leaf for name in names
                for leaf in ("mesh.glb","mesh.asset.json"))}

    def files(project):
        return {f.relative_to(project.parent): sha256(f.read_bytes()).hexdigest()
                for f in project.parent.rglob("*") if f.is_file()}

    a,b = map(files, (old,new))
    if a.keys() != b.keys() or {f for f in a if a[f] != b[f]} != expected:
        raise ValueError("Landmark replay must change exactly the two signed storefronts")
    recipes = [json.loads((p.parent/"scene.recipe.json").read_bytes()) for p in (old,new)]
    instances = [{i["id"]:i for i in r.pop("static_instances")} for r in recipes]
    if recipes[0] != recipes[1] or instances[0].keys() != instances[1].keys():
        raise ValueError("Unexpected changes to the scene or placement identities")
    for key, prior in instances[0].items():
        chosen = instances[1][key]
        if key in names:
            if (chosen["runtime_sha256"] != b[Path(key)/"mesh.glb"] or
                    prior["runtime_sha256"] != a[Path(key)/"mesh.glb"]):
                raise ValueError("Storefront Recipe does not pin both real asset revisions")
            prior = prior | {"runtime_sha256":chosen["runtime_sha256"]}
        if prior != chosen:
            raise ValueError("Landmark replay altered a placement or its collision mode")
    return list(names)



def verify_window_atlas(old, new):
    """Geometry and all non-glass base materials stay bit-identical."""
    import io

    def parts(project, name):
        raw = (project.parent/name/"mesh.glb").read_bytes()
        n = struct.unpack_from("<I",raw,12)[0]
        g, blob = json.loads(raw[20:20+n]), raw[28+n:]
        def data(view):
            v = g["bufferViews"][view]
            return blob[v["byteOffset"]:v["byteOffset"]+v["byteLength"]]
        def attr(i):
            return data(g["accessors"][i]["bufferView"])
        return ({g["materials"][p["material"]]["name"]:
                 (attr(p["attributes"]["POSITION"]),g["materials"][p["material"]],
                  attr(p["attributes"]["TEXCOORD_0"]) if "TEXCOORD_0" in p["attributes"] else None)
                 for p in g["meshes"][0]["primitives"]},
                [data(i["bufferView"]) for i in g.get("images",[])])

    atlas_hashes = set()
    for side in ("north","south"):
        name = "original-street-"+side
        (a,blank),(b,images) = (parts(p,name) for p in (old,new))
        if blank or len(images) != 1 or a.keys() != b.keys() or any(
                a[k][0]!=b[k][0] or (k!="glass" and a[k]!=b[k]) for k in a):
            raise ValueError("Hand-painted atlas changed non-glass material or shop geometry")
        uv = b["glass"][2]
        if not uv or a["glass"][2] or len(uv)//8 != len(b["glass"][0])//12:
            raise ValueError("Missing or inconsistent glass UVs")
        if b["glass"][1]["pbrMetallicRoughness"].get("baseColorTexture") != {"index":0}:
            raise ValueError("Glass must sample the embedded atlas")
        if not all(0<u<1 and 0<v<1 for u,v in struct.iter_unpack("<ff",uv)):
            raise ValueError("Atlas UV outside clamp bounds")
        with Image.open(io.BytesIO(images[0])) as png:
            if png.mode != "RGB" or png.size != (512,128):
                raise ValueError("Expected single 512x128 opaque RGB atlas")
        atlas_hashes.add(sha256(images[0]).hexdigest())
    if len(atlas_hashes)!=1:
        raise ValueError("Both shop rows must share a byte-identical atlas")
    return atlas_hashes.pop()


def verify_depth_asset(old, new, *, sky=False, crossing=False, support=False):
    """Only one non-colliding backdrop can be added; painted shop and road bytes stay pinned."""
    from author_street_depth import ASSET_ID
    if sky:
        from author_street_day_sky import ASSET_ID
    if crossing:
        from author_street_crossings import ASSET_ID
    if support:
        from author_station_support import ASSET_ID
    name = Path(ASSET_ID)
    a,b = [{f.relative_to(project.parent):sha256(f.read_bytes()).hexdigest()
            for f in project.parent.rglob("*") if f.is_file()} for project in (old,new)]
    recipe = Path("scene.recipe.json")
    mesh,manifest = name/"mesh.glb",name/"mesh.asset.json"
    if (a.keys()-b.keys() or b.keys()-a.keys()!={mesh,manifest} or
            {f for f in a if a[f]!=b[f]}!={recipe}):
        raise ValueError("Street depth must leave all signed inputs intact except the Recipe addition")
    r0,r1 = [json.loads((f.parent/recipe).read_bytes()) for f in (old,new)]
    instance=r1["static_instances"].pop()
    expected={"id":ASSET_ID,"asset_manifest":str(manifest),
              "runtime_sha256":b[mesh],"position_meters":[0,0,0],"collision_mode":"visual_only"}
    if sky:
        expected["presentation_background"]=True
    if support:
        expected["collision_mode"]="mesh"
        expected["collision_partition"]=True
    if r0!=r1 or instance!=expected:
        raise ValueError("Depth art changed gameplay inputs or collision")
    meta=json.loads((new.parent/manifest).read_bytes())
    if meta["runtime"]["sha256"]!=b[mesh] or meta["license"]["id"]!="CC0-1.0":
        raise ValueError("Backdrop digest or source license missing")
    if crossing:
        from author_street_shop_rows import original_asphalt
        raw=(new.parent/mesh).read_bytes()
        n=struct.unpack_from("<I",raw,12)[0]
        doc=json.loads(raw[20:20+n])
        image,=doc["images"]
        view=doc["bufferViews"][image["bufferView"]]
        start=28+n+view["byteOffset"]
        expected,_,_=original_asphalt(old.resolve().parent,json.loads(old.read_bytes()))
        if raw[start:start+view["byteLength"]]!=expected:
            raise ValueError("Crossing no longer uses the exact licensed asphalt texture")
        geometry,_ = road_geometry(new,ASSET_ID)
        if "asphalt" not in geometry or any(
                not (min(p[0] for p in tri)>=14 or max(p[0] for p in tri)<=-14)
                for v in geometry.values() for tri in zip(v[::3],v[1::3],v[2::3],strict=True)):
            raise ValueError("Crossing geometry enters the protected playable slice")
    if support:
        raw=(new.parent/mesh).read_bytes()
        n=struct.unpack_from("<I",raw,12)[0]
        doc=json.loads(raw[20:20+n])
        if not doc["materials"] or any(
                m.get("alphaMode")!="BLEND" or
                m["pbrMetallicRoughness"]["baseColorFactor"][3]!=0 for m in doc["materials"]):
            raise ValueError("Station support must not modify the approved junction art")
    return b[mesh]

def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("runtime", "baseline", "dressed", "output"):
        p.add_argument(name, type=Path)
    p.add_argument("--sprint", action="store_true")
    mode = p.add_mutually_exclusive_group()
    mode.add_argument("--paint-only", action="store_true",
                      help="Compare flat against continuous asphalt on identical geometry")
    mode.add_argument("--landmarks", action="store_true",
                      help="Require only the signed storefronts to change")
    mode.add_argument("--window-atlas", action="store_true",
                      help="Require the same geometry with only encoded glass paint changed")
    mode.add_argument("--street-depth", action="store_true",
                      help="Require only one independent visual-only backdrop added")
    p.add_argument("--eye-level", action="store_true",
                   help="Use the existing eye-level optics for a second depth composition")
    mode.add_argument("--native-sky", action="store_true",
                      help="Compare the standalone presentation background")
    mode.add_argument("--end-crossings", action="store_true",
                      help="Compare only the junction art, with unchanged asphalt phase and route")
    mode.add_argument("--station-support", action="store_true",
                      help="Require exact prior render and center movement after adding physical support")
    p.add_argument("--read-captures", action="store_true",
                   help="Recheck existing raw captures and verify their logged pixel hashes")
    a = p.parse_args()
    if a.eye_level and not (a.street_depth or a.native_sky or a.end_crossings):
        p.error("--eye-level requires a depth, sky or crossing mode")
    runtime, baseline, dressed = [x.resolve(strict=True) for x in (a.runtime, a.baseline, a.dressed)]
    output = a.output.resolve()
    landmarks = verify_landmarks(baseline, dressed) if a.landmarks or a.window_atlas else None
    atlas_hash = verify_window_atlas(baseline,dressed) if a.window_atlas else None
    opt_asset = a.street_depth or a.native_sky or a.end_crossings or a.station_support
    depth_hash = verify_depth_asset(baseline,dressed,sky=a.native_sky,crossing=a.end_crossings,support=a.station_support) if opt_asset else None
    if not a.read_captures:
        output.mkdir()
    uv_corners = None
    if a.paint_only:
        old_geometry, old_corners = road_geometry(baseline)
        new_geometry, uv_corners = road_geometry(dressed)
        if old_geometry != new_geometry or old_corners or not uv_corners:
            raise ValueError("Expected byte-equivalent control geometry and phase-matched UVs only in the candidate")

    def replay(project, name):
        sequence = output/name
        env = dict(os.environ, FATE_NATIVE_SMOKE_SOLE_TRACE="1",
                   FATE_NATIVE_SMOKE_SOLE_MATERIAL="F00_001_01_Shoes_01_CLOTH",
                   FATE_NATIVE_SMOKE_STREET_CAMERA="orbit-eye" if a.eye_level else "orbit-wide",
                   FATE_NATIVE_SMOKE_STREET_CAMERA_MORPH="bound",
                   FATE_NATIVE_SMOKE_STREET_MORPH_SEQUENCE=str(sequence))
        env.pop("FATE_NATIVE_SMOKE_STREET_SPRINT", None)
        if a.sprint:
            env["FATE_NATIVE_SMOKE_STREET_SPRINT"] = "sprint"
        recipe = project.parent / "scene.recipe.json"
        sources = [project, recipe]
        before = [x.read_bytes() for x in sources]
        if not a.read_captures:
            with (output/f"{name}.log").open("w") as log:
                subprocess.run([runtime,"--smoke-project-headless",project], cwd=output,
                               env=env, stdout=log, stderr=subprocess.STDOUT, timeout=480, check=True)
        log = (output/f"{name}.log").read_text()
        if "Doorless project smoke: 168 runtime frames" not in log or before != [
                x.read_bytes() for x in sources]:
            raise ValueError("Native replay incomplete or wrote to the source")
        camera, sole = rows(log,"StreetCamera",8), rows(log,"Sole",20)
        stats = measure(camera,sole,True,False,expected_boom=.56 if a.eye_level else None)
        hashes = pixel_hashes(log)
        if len(hashes) != COUNT:
            raise ValueError("No full exact-replay pixel trace")
        bpf = W*H*4
        with (sequence/"enabled.rgba").open("rb") as data:
            rgb = []
            for digest, _ in hashes:
                pixel_data = data.read(bpf)
                if len(pixel_data) != bpf or sha256(pixel_data).hexdigest() != digest:
                    raise ValueError("Render bytes differ from trace")
                rgb.append(Image.frombytes("RGBA",(W,H),pixel_data).convert("RGB"))
            if data.read(1):
                raise ValueError("Unexpected data after final frame")
        return camera,sole,stats,rgb

    with ThreadPoolExecutor(2) as pool:
        old,new = pool.map(lambda args: replay(*args), [(baseline,"baseline"), (dressed,"dressed")])
    delta = lambda x,y,start,stop: max(
        abs(a[i]-b[i]) for a,b in zip(x,y) for i in range(start,stop))
    camera_change = delta(old[0],new[0],2,8)
    root_change = delta(old[1],new[1],5,8)
    sole_change = delta(old[1],new[1],8,20)
    for left, right in zip(old[1],new[1]):
        if (left[:3] != right[:3] or abs(left[3]-right[3]) > .001 or
                abs(math.remainder(left[4]-right[4],math.tau)) > .001):
            raise ValueError("Street changed animation cadence, grounding, speed or facing")
    if (a.paint_only or a.window_atlas or opt_asset) and (old[0] != new[0] or old[1] != new[1]):
        raise ValueError("Compatibility variant changed a camera, physics or skeletal trace")
    # Separate collider geometry can alter the order of float contact calculations.
    # Use a sub-millimetre change bound, not a byte-equality claim.
    if max(camera_change,root_change,sole_change) > .00025 or any(
            a[:2]!=b[:2] for a,b in zip(old[0],new[0])):
        raise ValueError("Street changed the Jolt trajectory or follow camera")
    lut = [curve(i) for i in range(256)] * 3
    angles = [math.degrees(math.atan2(row[5]-row[2],row[7]-row[4])) % 360 for row in old[0]]
    frames = range(FIRST,FIRST+COUNT)
    selects = [min(frames,key=lambda f: abs(math.remainder(angles[f]-angle,360)))
               for angle in (0,90,180,270)]
    panel = Image.new("RGB",(W*2,H*4+4*28),"#222222")
    pen = ImageDraw.Draw(panel)
    groups = []
    for row, frame in enumerate(selects):
        before, after = [x[3][frame-FIRST] for x in (old,new)]
        diff = sum(x != y for x,y in zip(before.getdata(),after.getdata()))
        if not (a.window_atlas or opt_asset) and diff < W*H//(400 if a.paint_only else 50):
            raise ValueError(f"Too little composition change for card {row}")
        off = row*(H+28)
        pen.text((8,off+7),f"Before | orbit {angles[frame]:.0f} deg | frame {frame}",fill="white")
        pen.text((W+8,off+7),("Phase-matched asphalt" if a.paint_only else
                  "Illustrated glass" if a.window_atlas else
                  "Layered street depth" if a.street_depth else
                  "Painted day sky" if a.native_sky else
                  "Station and garden crossings" if a.end_crossings else
                  "Collision support only" if a.station_support else
                  "Individual shopfronts" if a.landmarks else "Shop rows, original Fate runtime") +
                 " | same tick",fill="white")
        panel.paste(before.point(lut),(0,off+28))
        panel.paste(after.point(lut),(W,off+28))
        most_common = Counter(before.crop((0,0,W,H//8)).getdata()).most_common(1)[0][0]
        count = lambda im: sum(pixel==most_common for pixel in im.getdata())
        groups.append({"frame":frame,"angle_degrees":round(angles[frame],2),"changed_rgb_pixels":diff,
                       "baseline_dominant_top_rgb":most_common,"baseline_matching_pixels":count(before),
                       "dressed_matching_pixels":count(after)})
    if a.window_atlas:
        from PIL import ImageChops
        # Select actual geometric views where the painted glass is visible,
        # rather than assuming all four compass views face a shop window.
        deltas = [(sum(a!=b for a,b in zip(x.getdata(),y.getdata())),i)
                  for i,(x,y) in enumerate(zip(old[3],new[3],strict=True))]
        peak, i = max(deltas)
        if peak < 96 or sum(n >= 20 for n,_ in deltas) < 20:
            raise ValueError("The paint does not appear reliably in orbit")
        bounds = ImageChops.difference(old[3][i],new[3][i]).getbbox()
        if bounds is None:
            raise ValueError("Expected a visibility crop")
        crops = [x[3][i].point(lut).crop(bounds) for x in (old,new)]
        width,height = crops[0].size
        crop = Image.new("RGB",(2*width,height+24),"#222222")
        draw = ImageDraw.Draw(crop)
        draw.text((3,4),"Before",fill="white")
        draw.text((width+3,4),"Illustrated",fill="white")
        for j,img in enumerate(crops):
            crop.paste(img,(j*width,24))
        crop.resize((crop.width*2,crop.height*2)).save(output/"glass-detail.png")
        groups.append({"peak_changed_rgb_pixels":peak,"peak_frame":i+FIRST,
                       "frames_with_visible_glass":sum(n>=20 for n,_ in deltas),
                       "changed_bounds":bounds})
    if a.street_depth or a.end_crossings:
        if sum(g["changed_rgb_pixels"]>=W*H//200 for g in groups) < 2:
            raise ValueError("Depth pass must appear from at least two cardinal views")
    if a.native_sky:
        clear=(0x26,0x34,0x45)
        sky_area=[]
        for i,(base,change) in enumerate(zip(old[3],new[3],strict=True)):
            replaced, other, total=0,0,0
            for x,y in zip(base.getdata(),change.getdata(),strict=True):
                if x==clear:
                    total+=1
                    replaced+=x!=y
                elif x!=y:
                    other+=1
            sky_area.append({"frame":FIRST+i,"sky_changed":replaced,"clear_total":total,
                             "nonclear_changed":other})
        # Visibility depends on framing; require replacement of the actual
        # clear area, not a fixed pixel quota that rejects a downward shot.
        if sum(x["clear_total"] for x in sky_area) < 100_000 or any(
                f["nonclear_changed"] or f["sky_changed"]!=f["clear_total"] for f in sky_area):
            raise ValueError("Sky must replace the measured clear area without changing any foreground RGB")
        groups.append({"sky_frames":sky_area})
    if a.station_support and any(
            a.tobytes()!=b.tobytes() for a,b in zip(old[3],new[3],strict=True)):
        raise ValueError("Station collision support altered rendered pixels in the center route")
    panel.save(output/"four-directions.png")
    (output/"report.json").write_text(json.dumps({
        "executable_sha256":sha256(runtime.read_bytes()).hexdigest(),
        "sprint":a.sprint,"eye_level":a.eye_level,"paint_only":a.paint_only,"phase_matched_join_corners":uv_corners,"exact_pose_cadence_and_grounding":True,
        "max_delta_metres":{"camera":camera_change,"root":root_change,"sole":sole_change},
        "paired_render_hashes_verified_per_variant":COUNT,
        "changed_landmark_assets":landmarks,"window_atlas_sha256":atlas_hash,"backdrop_sha256":depth_hash, "physics_per_run_frames":168,"orbit":old[2],"directions":groups,
        "artistic_acceptance":False},indent=2)+"\n")


if __name__ == "__main__":
    main()
