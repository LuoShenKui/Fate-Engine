#!/usr/bin/env python3
"""Author two original shop rows as ordinary static assets in a copied Fate project.

The existing street floor, spawn, character and animation bindings are not rewritten.
The input Recipe must be the Authored Street validation fixture. It is never edited.
"""
import argparse
from collections import defaultdict
import hashlib
import json
from pathlib import Path
import shutil
import struct

PALETTE = {
    "plaster": "ddc9a7", "sage": "a8ab8a", "cream": "e5dabe", "store": "bf9c7e",
    "wood": "695442", "dark": "403b3b", "tile": "5c6972", "copper": "6d8c85",
    "glass": "68878d", "reflection": "95acac", "paper": "eccb86",
    "noren": "425e78", "brick": "9b6252", "trim": "b8a48a",
    "concrete": "b6ad9e", "ground": "a5a59c", "shrub": "778c69",
    "planter": "a0886b", "letter": "dfd0ae",
    "asphalt": "494947", "gutter": "7b7d77",
    "vermilion": "a84940", "rose": "cf8c94", "ivory": "eee4c8", "foliage": "536c58",
}


def srgb(code):
    values = (int(code[i:i+2], 16) / 255 for i in (0, 2, 4))
    return [v / 12.92 if v <= .04045 else ((v + .055) / 1.055) ** 2.4
            for v in values] + [1]


class Mesh:
    def __init__(self, sign):
        self.sign = sign
        self.faces = defaultdict(list)
        self.window_styles = []

    def solid(self, vertices, faces, color):
        points = [(x, y, self.sign * z) for x, y, z in vertices]
        mid = tuple(sum(p[i] for p in points) / len(points) for i in range(3))
        for face in faces:
            coords = [points[i] for i in face]
            p, q, r = coords[:3]
            u, v = ([b - a for a, b in zip(p, e)] for e in (q, r))
            n = tuple(u[(i+1)%3]*v[(i+2)%3] - u[(i+2)%3]*v[(i+1)%3] for i in range(3))
            if sum((p[i]-mid[i])*n[i] for i in range(3)) < 0:
                coords.reverse()
            self.faces[color].extend((coords[0], coords[i], coords[i+1])
                                     for i in range(1, len(coords)-1))

    def box(self, x, y, z, w, h, d, color, *, split_z=False, window_style=0):
        assert min(w, h, d) > 0
        assert (z >= 2.54 or x >= 14 or x + w <= -14 or
                (y + h <= -.149 and (x >= 3 or x + w <= -3)))
        v = [(x + j*w, y + k*h, z + l*d)
             for l in (0, 1) for k in (0, 1) for j in (0, 1)]
        top = [(2,3,7,6)]
        if split_z:
            v.extend([(x,y+h,z+d/2),(x+w,y+h,z+d/2)])
            top = [(2,3,9,8),(8,9,7,6)]
        if color == "glass":
            self.window_styles.append(window_style)
        self.solid(v, [(0,1,3,2),(4,6,7,5),(0,2,6,4),(1,5,7,3),(0,4,5,1),*top], color)

    def roof(self, x, y, z, w, d, rise, color):
        side = [(y,z),(y+.14,z),(y+.14+rise,z+d/2),
                (y+.14,z+d),(y,z+d),(y+rise,z+d/2)]
        self.solid([(i, a, b) for i in (x, x+w) for a, b in side],
                   [(0,1,7,6),(1,2,8,7),(2,3,9,8),(3,4,10,9),(4,5,11,10),
                    (5,0,6,11),(0,1,2,5),(5,2,3,4),(6,7,8,11),(11,8,9,10)], color)

    def glb(self, name, asphalt=None, painted_windows=None, *, illustrated=None):
        # An illustrated asset supplies (material, encoded RGB PNG, UV pairs).
        if sum(option is not None for option in (asphalt,painted_windows,illustrated)) > 1:
            raise ValueError("Street GLB accepts one embedded texture")
        buf = bytearray()
        g = {"asset":{"version":"2.0","generator":"Fate original street kit"},
             "scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0,"name":name}],
             "meshes":[{"primitives":[]}],"accessors":[],"bufferViews":[],"materials":[]}
        for color, triangles in sorted(self.faces.items()):
            xyz = [p for tri in triangles for p in tri]
            data = struct.pack("<" + "f" * (3*len(xyz)), *(v for p in xyz for v in p))
            view = len(g["bufferViews"])
            g["bufferViews"].append({"buffer":0,"byteOffset":len(buf),
                                     "byteLength":len(data),"target":34962})
            buf.extend(data)
            g["accessors"].append({"bufferView":view,"componentType":5126,"type":"VEC3",
                                   "count":len(xyz),"min":list(map(min,zip(*xyz))),
                                   "max":list(map(max,zip(*xyz)))})
            g["materials"].append({"name":color,"pbrMetallicRoughness":{
                "baseColorFactor":srgb(PALETTE[color]),"metallicFactor":0,"roughnessFactor":1}})
            g["meshes"][0]["primitives"].append({
                "attributes":{"POSITION":len(g["accessors"])-1},
                "material":len(g["materials"])-1})
            uv_coordinates = None
            if color == "glass" and painted_windows is not None:
                from paint_street_shop_windows import window_uv
                uv_coordinates = window_uv(xyz, self.window_styles)
            elif illustrated is not None and color == illustrated[0]:
                uv_coordinates = illustrated[2]
            elif color == "asphalt" and asphalt is not None:
                # Original Street_2Lane repeats every three metres in both
                # axes. Phase-align in world metres rather than stretching.
                uv_coordinates = ((x/3., -abs(z)/3.) for x, _, z in xyz)
            if uv_coordinates is not None:
                uv = struct.pack("<" + "ff"*len(xyz), *(v for uv in uv_coordinates for v in uv))
                g["bufferViews"].append({"buffer":0,"byteOffset":len(buf),
                                         "byteLength":len(uv),"target":34962})
                g["accessors"].append({"bufferView":len(g["bufferViews"])-1,
                                       "componentType":5126,"type":"VEC2","count":len(xyz)})
                buf.extend(uv)
                g["meshes"][0]["primitives"][-1]["attributes"]["TEXCOORD_0"] = len(g["accessors"])-1
                material = g["materials"][-1]["pbrMetallicRoughness"]
                material["baseColorFactor"] = [1,1,1,1]
                material["baseColorTexture"] = {"index":0}
        texture = asphalt if asphalt is not None else painted_windows
        if illustrated is not None:
            if illustrated[0] not in self.faces:
                raise ValueError("Illustration requires its bound material")
            texture = illustrated[1]
        if texture is not None:
            g["images"] = [{"bufferView":len(g["bufferViews"]),"mimeType":"image/png"}]
            g["textures"] = [{"source":0,"sampler":0}]
            wrap = 10497 if asphalt is not None else 33071
            g["samplers"] = [{"wrapS":10497 if illustrated is not None else wrap,"wrapT":wrap,"magFilter":9729,"minFilter":9987}]
            g["bufferViews"].append({"buffer":0,"byteOffset":len(buf),"byteLength":len(texture)})
            buf.extend(texture)
            buf.extend(b"\0" * (-len(buf) % 4))
        key = g["meshes"][0]["primitives"]
        assert len(key) < 32 and len(buf) % 4 == 0
        g["buffers"] = [{"byteLength":len(buf)}]
        doc = json.dumps(g, separators=(",", ":")).encode()
        doc += b" " * (-len(doc) % 4)
        return (struct.pack("<4sII", b"glTF", 2, 28+len(doc)+len(buf)) +
                struct.pack("<I4s", len(doc), b"JSON") + doc +
                struct.pack("<I4s", len(buf), b"BIN\0") + buf)


def window(m, x, y, z, w, h, shutter=False, style=0):
    m.box(x,y,z-.034,w,h,.050,"wood")
    m.box(x+.075,y+.075,z-.065,w-.15,h-.15,.03,"glass",window_style=style)
    m.box(x+.111,y+h*.80,z-.071,w-.222,h*.10,.010,"reflection")
    m.box(x+w*.49,y+.060,z-.078,.040,h-.12,.015,"trim")
    m.box(x-.06,y-.035,z-.16,w+.12,.055,.21,"trim")
    if shutter:
        for a in (x-.182,x+w+.035):
            m.box(a,y,z-.037,.15,h,.031,"copper")


def sloped_awning(m, x, y, z, w, depth, color, drop=.40):
    points = [(a, y+b, z+c) for a in (x,x+w)
              for b,c in ((0,0),(.07,0),(.07-drop,-depth),(-drop,-depth))]
    m.solid(points, [(0,1,2,3),(4,7,6,5),(0,4,5,1),
                     (1,5,6,2),(2,6,7,3),(3,7,4,0)], color)


def badge(m, x, y, z, grid, color, step=.088):
    """Original pixel pictogram, not a font or borrowed brand."""
    for iy,row in enumerate(grid):
        for ix,on in enumerate(row):
            if on == "#":
                m.box(x+ix*step, y+(len(grid)-1-iy)*step, z,
                      step,step,.024,color)


def blossoms(m, x, y, z, color):
    m.box(x+.052,y,z+.04,.025,.23,.024,"foliage")
    m.box(x+.009,y+.191,z,.112,.045,.066,color)
    m.box(x+.045,y+.155,z+.009,.040,.117,.048,color)
    m.box(x+.049,y+.194,z-.006,.032,.034,.023,"paper")


def landmark(m, k, x, w, z):
    """Kit-built landmark; frontage varies without blocking the shared route."""
    if k == 0:  # Flower shop: wide striped canvas and low flower boxes.
        for i in range(12):
            sloped_awning(m,x+.12+i*(w-.24)/12,2.5,z,(w-.24)/12,.91,
                          "rose" if i%2==0 else "ivory")
        for a in (x+.26,x+w-1.04):
            m.box(a,.12,z-.90,.74,.24,.49,"planter")
            for i in range(5):
                blossoms(m,a+.06+.13*i,.35+.035*(i%2),z-.79,
                         ("rose","ivory","vermilion")[i%3])
        grid = ("..#..",".###.","#####",".###.","..#..","..#..")
    elif k == 1:  # Tea shop: dark timber, separated indigo noren and tea emblem.
        for a in (x+.17,x+w-.32):
            m.box(a,.13,z-.49,.15,2.52,.26,"wood")
        sloped_awning(m,x+.075,2.65,z,w-.15,.8,"tile",drop=.24)
        for i in range(5):
            a=x+w*.48-.36+i*.24
            m.box(a,1.82-.046*(i%2),z-.737,.211,.56+.046*(i%2),.043,"noren")
        grid = (".#.#.",".....","####.","#..##",".##..","#####")
    elif k == 2:  # Small workshop: rust red access frontage and window grilles.
        m.box(x+.17,.14,z-.18,1.23,2.3,.14,"vermilion")
        for i in range(4):
            m.box(x+.25,.52+.37*i,z-.201,1.06,.039,.025,"wood")
        sloped_awning(m,x+.12,2.52,z,w-.24,.67,"copper",drop=.25)
        grid = ("#...#",".#.#.","..#..",".#.#.","#...#")
    elif k == 3:  # Café: taller glazed frontage, pale awning and A-frame menu.
        m.box(x+.18,.22,z-.155,1.67,2.05,.12,"wood")
        m.box(x+.24,.30,z-.178,1.55,1.89,.04,"glass",window_style=3)
        m.box(x+.99,.30,z-.198,.04,1.89,.022,"trim")
        sloped_awning(m,x+.05,2.69,z,w-.10,1.01,"ivory",drop=.26)
        m.box(x+w-1.05,.14,z-.94,.50,.66,.16,"wood")
        m.box(x+w-.995,.27,z-.951,.39,.42,.018,"dark")
        for i in range(3):
            m.box(x+w-.94,.54-i*.10,z-.965,.24-.06*(i%2),.027,.015,"letter")
        grid = ("..#..",".###.","##.##","#...#","#####")
    else:  # General store: split shutters and a red fascia.
        for a in (x+.27,x+w-1.29):
            m.box(a,.21,z-.16,1.02,.44,.16,"brick")
        sloped_awning(m,x+.10,2.56,z,w-.20,.76,"vermilion",drop=.24)
        grid = ("#.#.#","#####","..#..","..#..",".###.")
    cx=x+w*.50
    m.box(cx-.38,2.88,z-.209,.76,.72,.24,"wood")
    m.box(cx-.325,2.935,z-.232,.65,.61,.028,"dark")
    badge(m,cx-.220,2.979,z-.25,grid,"letter")


def shops(sign, landmarks=False):
    m = Mesh(sign)
    m.box(-14,-.25,2.62,28,.36,1.02,"concrete")
    m.box(-14,-.24,3.6,28,.36,11.5,"ground")
    # Painted tramline-era shops opposite an airy garden frontage.
    for k, (x,w,top,plaster,roof,curtain) in enumerate(
        [(-11,4.0,4.5,"sage","copper","noren"),(-6.8,4.8,5.35,"plaster","tile","brick"),
         (-1.8,3.8,4.05,"store","tile","noren"),(2.2,5.5,5.05,"cream","tile","copper"),
         (7.9,4.0,4.65,"plaster","copper","brick")]):
        if sign < 0:
            x = -x - w + .55
            if k == 2:
                # Short garden wall on the south side breaks the two roof silhouettes.
                m.box(x,.10,4.36,w,.78,.21,"plaster")
                m.box(x-.06,.88,4.27,w+.12,.08,.36,"tile")
                for i in range(7):
                    m.box(x+i*.52,.14,4.65,.45,.80+.18*(i%3),.65,"shrub")
                continue
        z = 3.83 + .29 * (k%3) + (.34 if sign < 0 else 0)
        d = 3.55 + .38 * (k%2)
        m.box(x,.10,z,w,top-.10,d,plaster)
        m.roof(x-.22,top-.06,z-.26,w+.44,d+.58,.77+(k%2)*.22,roof)
        for i in range(11):
            m.box(x-.22+(w+.39)*i/11,top-.10,z-.26,.037,.07,.24,"trim")
        m.box(x,.14,z-.063,w,.48,.11,"trim")
        m.box(x,2.54,z-.13,w,.12,.26,"wood")
        for i in range(2 if w < 4.2 else 3):
            window(m,x+.37+i*(w-.55)/(2 if w < 4.2 else 3),top-1.37,z,
                   .75,.84,shutter=k%2==0)
        display = (1,2,2,3,2)[k]
        window(m,x+.28,.67,z,1.02,1.50,style=display)
        window(m,x+w-1.31,.67,z,1.02,1.50,style=display)
        m.box(x+w*.48,.14,z-.09,.83,2.10,.10,"dark")
        m.box(x+w*.48+.053,.23,z-.11,.72,1.73,.026,"glass")
        if landmarks:
            landmark(m,k,x,w,z)
            continue
        m.box(x+.1,2.31,z-.59,w-.2,.07,.71,curtain)
        for i in range(5):
            m.box(x+w*.31+i*w*.083,1.89-(i%2)*.028,z-.616,w*.078,.42,.033,curtain)
        # Non-text shop mark, visibly inset from the edge; no copied trade dress.
        m.box(x+.19,2.70,z-.16,min(w*.60,2.25),.29,.17,"dark")
        for i in range(6):
            m.box(x+.31+i*.21,2.78,z-.177,.055+.02*(i%2),.115,.020,"letter")
        m.box(x+w-.33,1.53,z-.34,.17,.30,.19,"paper")
        m.box(x+.15,.14,z-.52,.38,.30,.29,"planter")
        m.box(x+.19,.41,z-.49,.29,.33,.23,"shrub")
    # Set back and vary roof lines so full-body orbit has a second depth layer.
    for k in range(5):
        x = -13+5.3*k
        y = 4.8 + (k%3)*.75
        m.box(x,.11,10.3,4.82,y,3.,("cream","sage","store")[k%3])
        m.roof(x-.15,y+.09,10.1,5.12,3.4,.73,"tile")
    return m


def road_ends(split_asphalt=False):
    m = Mesh(1)
    for x in (-21.,3.):
        if split_asphalt:
            # Surface UV has a change in slope at z=0. Split the top only,
            # without overlapping faces (a collider seam is allowed, an
            # interior wall across the driving surface is not).
            m.box(x,-.27,-2.64,18.,.12,5.28,"asphalt",split_z=True)
        else:
            m.box(x,-.27,-2.64,18.,.12,5.28,"asphalt")
        for z in (-2.61,2.58):
            m.box(x,-.16,z,18.,.011,.03,"gutter")
    # End on two different silhouettes beyond the route: a low garden
    # wall and a stepped house. The near intersections remain open.
    m.box(-21,-.26,-7.,3.2,.33,14.,"concrete")
    m.box(-20.7,.06,-6.,.44,1.2,12.,"sage")
    m.box(-20.76,1.26,-6.08,.58,.14,12.16,"tile")
    for i,z in enumerate((-5.5,-3.6,-1.9,.2,2.,4.0)):
        m.box(-20.4,.32,z,.32,1.06,1.25,"plaster")
        m.box(-21.0,1.3,z-.15,1.35,1.0+.25*(i%3),1.62,"shrub")
    m.box(18.7,.05,-4.9,2.7,3.9,9.8,"plaster")
    m.box(18.6,3.85,-5.16,3.0,.4,10.32,"copper")
    m.box(19.04,4.25,-3.47,2.56,.53,6.94,"tile")
    m.box(18.57,.05,-1.1,.11,2.45,2.2,"wood")
    for z in (-4.,-2.8,2.,3.2):
        m.box(18.56,2.8,z,.14,.68,.64,"glass")
    return m


def digest(data):
    return hashlib.sha256(data).hexdigest()


def write_json(path, data):
    path.write_text(json.dumps(data, ensure_ascii=False, indent=2)+"\n", encoding="utf-8")


def original_asphalt(source, project):
    """Extract the original, digest-pinned CC0 embedded texture and attribution."""
    asset_path = (source/project["asset_manifest"]).resolve(strict=True)
    if not asset_path.is_relative_to(source):
        raise ValueError("Expected a project-local street asset manifest")
    asset = json.loads(asset_path.read_text())
    runtime = asset["runtime"]
    mesh = (asset_path.parent/runtime["entry"]).resolve(strict=True)
    if not mesh.is_relative_to(source):
        raise ValueError("Expected a project-local street GLB")
    raw = mesh.read_bytes()
    expected = "e15e33cfb6904e7583e8d70a9e5fb6eab1c8c5bb762d76c97a1327efd596c2de"
    if (digest(raw) != expected or runtime["sha256"] != expected or
            asset["license"]["id"] != "CC0-1.0" or asset["provenance"]["author"] != "Quaternius"):
        raise ValueError("Expected the original licensed Street_2Lane asset")
    length = struct.unpack_from("<I", raw, 12)[0]
    gltf = json.loads(raw[20:20+length])
    png, = (img for img in gltf["images"] if img["name"] == "T_Concrete_Asphalt_BaseColor")
    view = gltf["bufferViews"][png["bufferView"]]
    start = 28+length+view["byteOffset"]
    texture = raw[start:start+view["byteLength"]]
    if png["mimeType"] != "image/png" or not texture.startswith(b"\x89PNG\r\n\x1a\n"):
        raise ValueError("Expected embedded source asphalt PNG")
    return texture, asset["provenance"], asset["license"]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("output", type=Path)
    asphalt_mode = p.add_mutually_exclusive_group()
    asphalt_mode.add_argument("--continuous-asphalt", action="store_true")
    asphalt_mode.add_argument("--flat-asphalt-control", action="store_true",
                              help="Use the same split road surface without the asphalt texture")
    p.add_argument("--street-landmarks", action="store_true",
                   help="Use individualized original shopfronts and pictograms")
    p.add_argument("--painted-windows", action="store_true",
                   help="Bake the original illustrative window atlas into both shop rows")
    args = p.parse_args()
    windows = None
    if args.painted_windows:
        if not args.street_landmarks:
            p.error("painted windows require the authored shopfront landmarks")
        from paint_street_shop_windows import atlas
        windows = atlas()
    source, out = args.source.resolve(), args.output.resolve()
    if out.exists() or source in out.parents:
        p.error("create a new, separate project directory")
    project = json.loads((source/"fate.project.json").read_text())
    recipe_path = Path(project["recipe"])
    if recipe_path.name != str(recipe_path):
        p.error("expected local fixture Recipe")
    recipe = json.loads((source/recipe_path).read_text())
    if recipe["name"] != "Authored Street" or recipe["steps"] or any(
            abs(a-b) > 1e-5 for a,b in zip(recipe["player_spawn_meters"], (2.65,-.1,0))):
        p.error("expected the original doorless authored street fixture")
    # Replace both registered test props: the giant generic facade and
    # sidewalk tile suspended in what is now a continuous street.
    before = recipe["static_instances"]
    legacy = {
        "static-1": "a4e5d64893db841246ec1883feaf0d721097e64f47d55f08caa88afbee2de3e7",
        "static-2": "80fd1f11deb55d62878be5e434cbba9bdd4f1b4183145c446d2560317ca2cfd5",
    }
    keep = [i for i in before if legacy.get(i["id"]) != i["runtime_sha256"]]
    if len(keep) != len(before) - len(legacy):
        p.error("expected the two original registered test props")
    recipe["static_instances"] = keep
    paint = original_asphalt(source, project) if args.continuous_asphalt else None
    shutil.copytree(source, out)
    for key, label, mesh in (("north","Indigo Shop Row",shops(1,args.street_landmarks)),
                             ("south","Garden Shop Row",shops(-1,args.street_landmarks)),
                             ("road","Street Approaches",road_ends(bool(paint) or args.flat_asphalt_control))):
        name = "original-street-" + key
        directory = out/name
        directory.mkdir()
        textured = key == "road" and paint is not None
        raw = mesh.glb(label, paint[0] if textured else None, windows if key != "road" else None)
        checksum = digest(raw)
        (directory/"mesh.glb").write_bytes(raw)
        manifest = {
            "asset":{"id":"fate.scene."+name,"version":"0.1.0","name":label,"type":"SceneAsset"},
            "semantic":{"category":"environment","subtype":"static_mesh","tags":["original-street"]},
            "runtime":{"format":"glb","entry":"mesh.glb","sha256":checksum},
            "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
            "dependencies":[],
            "provenance":{"author":"Fate Engine project","source":"native/tools/author_street_shop_rows.py"},
            "license":{"id":"CC0-1.0","commercial_use":True,"redistribution":True,
                       "derivatives":True,"attribution":"not_required"},
        }
        if args.street_landmarks and key != "road":
            manifest["asset"]["version"] = "0.2.0"
            manifest["semantic"]["tags"].append("shopfront-landmark")
            if windows:
                manifest["asset"]["version"] = "0.3.0"
                manifest["semantic"]["tags"].append("painted-window")
                manifest["provenance"]["source"] += "; native/tools/paint_street_shop_windows.py"
        if textured:
            manifest["provenance"] = paint[1] | {"author":"Quaternius (asphalt texture); Fate Engine (geometry)"}
            manifest["license"] = paint[2]
            manifest["asset"]["version"] = "0.2.0"
        write_json(directory/"mesh.asset.json", manifest)
        recipe["static_instances"].append({"id":name,"asset_manifest":name+"/mesh.asset.json",
            "runtime_sha256":checksum,"position_meters":[0,0,0],"collision_mode":"mesh"})
    write_json(out/recipe_path, recipe)


if __name__ == "__main__":
    main()
