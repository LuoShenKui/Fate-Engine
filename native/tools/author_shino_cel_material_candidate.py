#!/usr/bin/env python3
"""Author a reversible, licensed Shino cel-material review variant.

The scene, animation, geometry, rig, expressions, UVs, alpha and original
binary accessors stay intact. Only selected image references/material
parameters and the project default Fidelity are changed. The source project
is read-only; this is an art candidate, not automatic visual acceptance.
"""
import argparse
import hashlib
import io
import json
from pathlib import Path
import shutil
import struct

import numpy as np
from PIL import Image, ImageFilter

PIN = "5bad6bac03df5cb4592504ac766487d9d93e2eb3417a08e230646ea1330094d1"
FACE = "F00_000_Face_00"
HAIR = ("F00_000_HairBack_00", "F00_000_Hair_00_01")
SPEC = "F00_000_Hair_00_spe"
CLOTH = ("F00_001_Tops_01", "F00_001_Accessory_01", "F00_001_Bottoms_01", "F00_001_Shoes_01")


def digest(data):
    return hashlib.sha256(data).hexdigest()


def save_json(path, obj):
    data = (json.dumps(obj, ensure_ascii=False, indent=2) + "\n").encode()
    path.write_bytes(data)
    return digest(data)


def flatten_face(image):
    """Soft baked form shading becomes restrained anime skin.

    Keep the ear islands, small mouth/nose dark details and alpha exactly
    anchored to the original UV texture. Face planes are a warm cel tone,
    with deliberately reduced baked cheek/nose gradients."""
    a = np.asarray(image, dtype=np.float32)
    h, w = a.shape[:2]
    yy, xx = np.mgrid[:h, :w]
    x, y = xx / (w - 1), yy / (h - 1)
    # Ears occupy the atlas corners; preserve their drawn anatomy.
    ears = ((x < .24) | (x > .76)) & ((y < .18) | (y > .84))
    # Keep lip/nostril details without carrying over a smooth 3D nose.
    central = (np.abs(x - .5) < .12) & (y > .58) & (y < .82)
    ink = central & (a[:, :, 1] < 155)
    blend = np.full((h, w), .22, dtype=np.float32)
    blend[ears] = .82
    blend[ink] = .92
    base = np.array([249., 218., 202.], dtype=np.float32)
    rgb = base[None, None, :] * (1 - blend[:, :, None]) + a[:, :, :3] * blend[:, :, None]
    result = np.dstack([np.clip(np.rint(rgb), 0, 255).astype(np.uint8), a[:, :, 3].astype(np.uint8)])
    return Image.fromarray(result, "RGBA")


def flatten_hair(image):
    """Remove high-frequency baked strand stripes; retain broad value masses."""
    a = np.asarray(image, dtype=np.float32)
    grey = Image.fromarray(np.rint(a[:, :, :3].mean(axis=2)).astype(np.uint8), "L")
    # Muffle across-strand texture while respecting the UV length.
    blurred = grey.resize((max(8, grey.width // 12), grey.height), Image.Resampling.BOX).resize(grey.size, Image.Resampling.BILINEAR)
    v = .80 * np.asarray(blurred, dtype=np.float32) + .20 * np.asarray(grey, dtype=np.float32)
    # Three restrained painted values; blend transitions to avoid UV aliasing.
    q = np.clip((v - 80.) / 145., 0., 1.) * 2.
    tones = .81 + .095 * np.floor(q + .5)
    smooth = .81 + .095 * q
    out = np.clip(np.rint(255 * (.75 * tones + .25 * smooth)), 0, 255).astype(np.uint8)
    return Image.fromarray(np.dstack([out, out, out, a[:, :, 3].astype(np.uint8)]), "RGBA")


def broad_highlight(image):
    """Repaint the narrow CG glints as a continuous, controlled sheen band."""
    a = np.asarray(image)
    grey = image.convert("L")
    broad = grey.resize((max(8,grey.width // 18),grey.height),Image.Resampling.BOX).resize(grey.size,Image.Resampling.BILINEAR).filter(ImageFilter.GaussianBlur(7))
    v = .85 * np.asarray(broad, dtype=np.float32) / 255. + .15 * a[:, :, 0].astype(np.float32) / 255.
    t = np.clip((v - .045) / .42, 0., 1.)
    t = t * t * (3. - 2. * t)
    out = np.rint(255 * t).astype(np.uint8)
    return Image.fromarray(np.dstack([out, out, out, a[:, :, 3]]), "RGBA")


def cel_fabric(image):
    """Turn baked smooth fabric sheen into a few authored color-value steps.

    Retain black seam lines, stitch/button silhouettes, original hue and
    UV/alpha; remove most of the soft 3D fold gradients.
    """
    a = np.asarray(image, dtype=np.float32)
    rgb = a[:, :, :3]
    y = rgb @ np.array([.2126, .7152, .0722], dtype=np.float32)
    # Smooth noisy microtexture before value grouping. Preserve original
    # hue and thin dark seams rather than quantising RGB channels separately.
    lum=Image.fromarray(np.clip(np.rint(y),0,255).astype(np.uint8),"L")
    smooth=np.asarray(lum.filter(ImageFilter.GaussianBlur(max(.8,image.width/450.))),dtype=np.float32)
    levels = np.array([12, 31, 49, 69, 96, 132, 176, 220, 247],dtype=np.float32)
    indices = np.searchsorted((levels[:-1]+levels[1:])*.5,smooth)
    value = .72*levels[indices] + .28*y
    # Pure black seams/atlas padding stay black.
    value = np.where(y<14,y,value)
    ratio = value/np.maximum(y,.5)
    colors=np.clip(np.rint(rgb*ratio[:,:,None]),0,255).astype(np.uint8)
    return Image.fromarray(np.dstack([colors,a[:,:,3].astype(np.uint8)]),"RGBA")


def cel_bow(image):
    """A cyan ribbon with broad graphic folds instead of a glossy CG sheen."""
    a = np.asarray(image, dtype=np.float32)
    rgb=a[:,:,:3]
    y=rgb @ np.array([.2126,.7152,.0722],dtype=np.float32)
    smooth=np.asarray(Image.fromarray(np.rint(y).astype(np.uint8),"L").filter(ImageFilter.GaussianBlur(2.8)),dtype=np.float32)
    palette=np.array([[25.,41.,75.],[26.,91.,142.],[28.,137.,187.],[38.,184.,221.]],dtype=np.float32)
    steps=np.searchsorted(np.array([65.,103.,143.]),smooth)
    target=palette[steps]
    # Obey original UV islands and deep folds; the original chroma keeps
    # the ribbon recognisable while the graphic palette provides cel shapes.
    target=.84*target+.16*rgb
    target=np.where((y<18)[:,:,None],rgb,target)
    return Image.fromarray(np.dstack([np.clip(np.rint(target),0,255).astype(np.uint8),a[:,:,3].astype(np.uint8)]),"RGBA")


def author_face_threshold(output,profile):
    """Art-directed threshold contours in the existing face-SDF protocol.

    Contrast the diagnostic planar ramp with a curved cheek/nose terminator,
    gentle eye-region protection and a shallow under-fringe threshold. The
    mirrored map is sampled by the real character shader.
    """
    n=512
    y,x=np.mgrid[:n,:n].astype(np.float32)/(n-1)
    def bell(v,c,w): return np.exp(-((v-c)/w)**2)
    # Face atlas: eyes ~.55, nose ~.65, mouth ~.75. A modest curve changes
    # the directional shadow boundary around these landmarks, not UVs/mesh.
    warp=x+.065*bell(y,.64,.075)-.055*bell(y,.47,.09)+.040*bell(y,.80,.10)
    threshold=np.clip(.16+.79*warp+.05*bell(y,.36,.11)*bell(x,.68,.31),.04,.975)
    protect=.10*bell(y,.53,.08)*bell(x,.50,.32)+.035*bell(y,.65,.055)*bell(x,.50,.10)
    zeros=np.zeros_like(threshold)
    field=Image.fromarray(np.rint(255*np.dstack([threshold,protect,zeros,np.ones_like(zeros)])).astype(np.uint8),"RGBA")
    name="shino-cel-face-threshold-review.png"
    field.save(output/name,compress_level=6)
    detail=profile["materials"]["F00_000_00_Face_00_SKIN"]["face_field"]
    detail.update(png=name,sha256=digest((output/name).read_bytes()),softness=.020,seam=.045,
                  shadow=.29,light=.84,shadow_fill_luma=.68)


def independent_actor_key(output,project):
    # The actor has its own head-relative presentation key; the street key,
    # mood definitions, scene shadows and environment ramp are not changed.
    for reference in project["fidelity"]["presets"]:
        preset_file=output/reference["path"]
        preset=json.loads(preset_file.read_bytes())
        if preset["id"]!="bishoujo": continue
        preset["actor_key_light"]=[.68,.55,-.48]
        preset["actor_key_space"]="actor"
        # A single clear shadow tone avoids the double-band contour seen
        # with the original three-stage face ramp under an angled key.
        ramp_file=preset_file.parent/preset["ramp"]
        ramp=json.loads(ramp_file.read_bytes())
        face,=(entry for entry in ramp["materialOverrides"]
               if entry["semantic"]=="Skin" and entry["region"]=="Face")
        face["ramp"]={"colors":[{"r":.79,"g":.65,"b":.71},{"r":1.04,"g":1.01,"b":1.0}],
                      "thresholds":[.58],"softness":[.012],"antialias":True}
        name="bishoujo-cel-face-review.ramp.json"
        preset["ramp"]=name
        preset["ramp_sha256"]=save_json(preset_file.parent/name,ramp)
        name="bishoujo-cel-character-key-review.json"
        reference["path"]=(preset_file.parent/name).relative_to(output).as_posix()
        reference["sha256"]=save_json(preset_file.parent/name,preset)
        return
    raise ValueError("Bishoujo Fidelity preset not found")

def retune_cloth_ramp(output, project):
    """Only a Cloth material override; the scene's default ramp stays exact."""
    for reference in project["fidelity"]["presets"]:
        preset_file=output/reference["path"]
        preset=json.loads(preset_file.read_bytes())
        if preset["id"]!="bishoujo":
            continue
        ramp_file=preset_file.parent/preset["ramp"]
        ramp=json.loads(ramp_file.read_bytes())
        if any(v["semantic"]=="Cloth" for v in ramp["materialOverrides"]):
            raise ValueError("Existing Cloth override should be reviewed, not silently replaced")
        ramp["materialOverrides"].append({"semantic":"Cloth","region":"","ramp":{
            "colors":[{"r":.58,"g":.61,"b":.76},{"r":.84,"g":.86,"b":.95},{"r":1.02,"g":1.01,"b":1.0}],
            "thresholds":[.42,.70],"softness":[.012,.01],"antialias":True}})
        name="bishoujo-cel-cloth-review.ramp.json"
        preset["ramp"]=name
        preset["ramp_sha256"]=save_json(preset_file.parent/name,ramp)
        name="bishoujo-cel-cloth-review.json"
        reference["path"]=str((preset_file.parent/name).relative_to(output).as_posix())
        reference["sha256"]=save_json(preset_file.parent/name,preset)
        return
    raise ValueError("Bishoujo Fidelity preset not found")


def author(source, output, scope, face_shadows=False):
    source, output = source.resolve(), output.resolve()
    if output.exists() or source == output or source in output.parents:
        raise ValueError("Art candidate must be a new, separate project folder")
    snapshot = lambda root: {str(f.relative_to(root)): digest(f.read_bytes())
                             for f in root.rglob("*") if f.is_file()}
    original = snapshot(source)
    shutil.copytree(source, output)
    pp = output / "fate.project.json"
    project = json.loads(pp.read_bytes())
    marker = project["character"]
    mp = output / marker["asset_manifest"]
    manifest = json.loads(mp.read_bytes())
    blob = (mp.parent / manifest["runtime"]["entry"]).read_bytes()
    if digest(blob) != PIN or manifest["runtime"]["sha256"] != PIN or manifest["license"]["id"] != "CC0-1.0":
        raise ValueError("Expected exact reviewed CC0 Shino mesh with both cheek correctives")
    tag, version, length, n, kind = struct.unpack_from("<4sIII4s", blob)
    if (tag, version, length, kind) != (b"glTF", 2, len(blob), b"JSON"):
        raise ValueError("Invalid GLB header")
    size, kind = struct.unpack_from("<I4s", blob, 20+n)
    if kind != b"BIN\0" or len(blob)!=28+n+size:
        raise ValueError("Unexpected GLB chunks")
    doc = json.loads(blob[20:20+n])
    raw = bytearray(blob[28+n:])
    source_raw = bytes(raw)
    if len(doc["buffers"]) != 1:
        raise ValueError("Expected single original GLB buffer")
    if scope not in {"face","hair","both","all"}:
        raise ValueError("Invalid material scope")
    transforms = {}
    if scope in {"face", "both","all"}:
        transforms[FACE] = flatten_face
    if scope in {"hair", "both","all"}:
        transforms.update({name: flatten_hair for name in HAIR})
        transforms[SPEC] = broad_highlight
    if scope=="all":
        transforms.update({name:cel_fabric for name in CLOTH})
        transforms["F00_001_Accessory_01"]=cel_bow
    changed = []
    for name, transform in transforms.items():
        image, = (im for im in doc["images"] if im.get("name") == name)
        view = doc["bufferViews"][image["bufferView"]]
        if view["buffer"] != 0:
            raise ValueError("Unexpected external image buffer")
        start, count = view.get("byteOffset", 0), view["byteLength"]
        original_bytes = source_raw[start:start+count]
        old = Image.open(io.BytesIO(original_bytes)).convert("RGBA")
        new = transform(old)
        if new.size!=old.size or new.getchannel("A").tobytes()!=old.getchannel("A").tobytes():
            raise ValueError("Art candidate modified UV dimensions or alpha")
        sink=io.BytesIO()
        new.save(sink,format="PNG",compress_level=6)
        data=sink.getvalue()
        raw.extend(b"\0" * (-len(raw)%4))
        view_index=len(doc["bufferViews"])
        doc["bufferViews"].append({"buffer":0,"byteOffset":len(raw),"byteLength":len(data)})
        raw.extend(data)
        image.update(bufferView=view_index,mimeType="image/png")
        changed.append(dict(name=name,old_sha256=digest(original_bytes),new_sha256=digest(data),size=list(old.size)))
    if scope in {"hair", "both","all"}:
        # Only the actual hair material factors, not the blue accessory.
        for mat in doc["materials"]:
            if mat.get("name") in {"F00_000_HairBack_00_HAIR", "F00_000_Hair_00_HAIR_01"}:
                mat["pbrMetallicRoughness"]["baseColorFactor"]=[.018,.030,.060,1.]
    doc["buffers"][0]["byteLength"]=len(raw)
    if raw[:len(source_raw)] != source_raw:
        raise ValueError("Original mesh/rig/accessor bytes changed")
    raw.extend(b"\0"*(-len(raw)%4))
    encoded=json.dumps(doc,separators=(",",":"),ensure_ascii=False).encode()
    encoded+=b" "*(-len(encoded)%4)
    candidate=(struct.pack("<4sIII4s",b"glTF",2,28+len(encoded)+len(raw),len(encoded),b"JSON")+encoded+
               struct.pack("<I4s",len(raw),b"BIN\0")+raw)
    out_asset=mp.parent / f"shino-cel-{scope}-review.vrm"
    out_asset.write_bytes(candidate)
    manifest["runtime"].update(entry=out_asset.name,sha256=digest(candidate))
    manifest["provenance"]["author"] += "; Fate Engine (cel-material review)"
    manifest["provenance"]["source"] += "; native/tools/author_shino_cel_material_candidate.py"
    save_json(mp,manifest)
    # Re-use the existing authored hair-band mask/parameters, not a new protocol.
    profile=json.loads((output/marker["material_profile"]["path"]).read_bytes())
    if scope in {"hair","both"}:
        for name in ("F00_000_Hair_00_HAIR_01","F00_000_Hair_00_HAIR_02"):
            profile["materials"][name]["hair_band"].update(center=.68,width=.23,softness=.035,strength=.38)
    if face_shadows:
        author_face_threshold(output,profile)
    profile_name=f"shino-cel-{scope}-review.material.json"
    marker["material_profile"]={"path":profile_name,"sha256":save_json(output/profile_name,profile)}
    project["fidelity"]["default"]="bishoujo"
    if scope=="all": retune_cloth_ramp(output,project)
    if face_shadows: independent_actor_key(output,project)
    save_json(pp,project)
    if snapshot(source)!=original:
        raise ValueError("Source project was modified")
    receipt={"scope":scope,"source_mesh_sha256":PIN,"candidate_mesh_sha256":digest(candidate),
             "original_binary_bytes_preserved":len(source_raw),"texture_changes":changed,
             "fidelity":"bishoujo","authored_face_threshold":face_shadows,
             "source_files_unchanged":len(original),"visual_acceptance":False}
    save_json(output/"cel-material-receipt.json",receipt)
    print(json.dumps(receipt))


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source",type=Path)
    parser.add_argument("output",type=Path)
    parser.add_argument("--scope",choices=("face","hair","both","all"),default="both")
    parser.add_argument("--face-shadows",action="store_true",help="Try a curved authored field and independent actor key")
    ns=parser.parse_args()
    author(ns.source,ns.output,ns.scope,ns.face_shadows)
