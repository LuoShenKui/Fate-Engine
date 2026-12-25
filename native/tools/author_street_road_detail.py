#!/usr/bin/env python3
"""Author actual painted street details as a native visual-only GLB.

The center and extensions retain their exact signed collision geometry. Every
overlay triangle is sampled against the original road surfaces before export.
"""
import argparse
from io import BytesIO
import json
import math
from pathlib import Path
import random
import shutil
import struct

from PIL import Image, ImageDraw
from author_street_shop_rows import Mesh, PALETTE, digest, write_json
from author_street_surface_finish import decode, encode, append, blob, png

ASSET="original-street-road-detail"
COLORS={
    "paint_warm":"c5c5b7","paint_worn":"acafa7","paint_faded":"949da0",
    "patch_dark":"60676f", "seam_dark":"535b63","seam_light":"747c81",
    "iron_edge":"343d45","iron_rim":"6f777b","iron_mid":"525c61",
    "iron_lit":"87908e","iron_deep":"424c52","iron_leaf":"687773",
    "iron_leaf_lit":"929b8f","manhole_art":"ffffff","drain_frame":"656d70","drain_slot":"3d484e",
}
# One common top surface, 5..14 mm offset over the highest old decal.
PATCH=-.143
PAINT=-.139
RIM=-.140
TOP=-.136

def triangle(mesh,color,a,b,c):
    # Mesh exports triangle lists; enforce upward normals on the flat details.
    cross=(b[2]-a[2])*(c[0]-a[0])-(b[0]-a[0])*(c[2]-a[2])
    if abs(cross)<1.e-10: return
    if cross<0: b,c=c,b
    mesh.faces[color].append((a,b,c))

def polygon(mesh,color,points,y):
    p=[(x,y,z) for x,z in points]
    for i in range(1,len(p)-1): triangle(mesh,color,p[0],p[i],p[i+1])

def rect(mesh,color,x0,x1,z0,z1,y):
    polygon(mesh,color,[(x0,z0),(x1,z0),(x1,z1),(x0,z1)],y)

def disk(mesh,color,x,z,r,y,segments=40):
    for i in range(segments):
        t=math.tau*i/segments;u=math.tau*(i+1)/segments
        triangle(mesh,color,(x,y,z),(x+r*math.cos(t),y,z+r*math.sin(t)),
                 (x+r*math.cos(u),y,z+r*math.sin(u)))

def line(mesh,color,a,b,width,y):
    dx,dz=b[0]-a[0],b[1]-a[1];length=math.hypot(dx,dz);dx,dz=-dz/length*width/2,dx/length*width/2
    polygon(mesh,color,[(a[0]+dx,a[1]+dz),(b[0]+dx,b[1]+dz),(b[0]-dx,b[1]-dz),(a[0]-dx,a[1]-dz)],y)

def faded_edge(mesh):
    # Narrow local street: no center divider or highway stripes. Edge paint
    # stops well before the existing station and garden intersection.
    rng=random.Random(614)
    breaks=[(-13.45,-8.25),(-7.85,-3.35),(-3.05,2.93),(3.25,8.60),(9.02,13.42)]
    for side in (-1,1):
        z=side*2.30
        for start,end in breaks:
            x=start
            while x<end-.04:
                length=min(end-x,rng.uniform(.45,.90))
                w=rng.uniform(.078,.104)
                color=rng.choices(("paint_warm","paint_worn","paint_faded"),(.72,.23,.05))[0]
                j=rng.uniform(-.009,.009)
                polygon(mesh,color,[(x,z-w/2+j),(x+length,z-w/2-j*.4),
                    (x+length,z+w/2+j*.4),(x,z+w/2-j)],PAINT)
                x+=length + rng.choices((0,.013,.038),(.78,.18,.04))[0]

def manhole(mesh,x,z,seed):
    # A single planar disc, not stacked submillimetre rings which can
    # disappear or shimmer in a long, low camera. The painted relief is in
    # the mipmapped albedo, with an independent beveled perimeter silhouette.
    disk(mesh,"manhole_art",x,z,.325,TOP,64)

def manhole_albedo():
    size=768; c=size/2
    im=Image.new("RGB",(size,size),(57,66,70)); d=ImageDraw.Draw(im)
    def circle(rad,fill):
        d.ellipse((c-rad,c-rad,c+rad,c+rad),fill=fill)
    # Wide cast-iron rim, recessed ring and slightly green slate interior.
    for radius,color in ((382,(49,57,62)),(368,(95,104,106)),(353,(66,75,78)),
                         (343,(113,120,118)),(331,(55,64,68)),(313,(79,90,92)),
                         (274,(98,109,109)),(268,(76,88,90)),(222,(54,66,70)),
                         (216,(81,94,92))):
        circle(radius,color)
    # Highlight is broad enough for distance mips; downlight rather than
    # black/white subpixel geometry. All motifs are original to this project.
    for j in range(24):
        angle=j*math.tau/24; x=c+293*math.cos(angle); y=c+293*math.sin(angle)
        tangent=(-math.sin(angle),math.cos(angle)); radial=(math.cos(angle),math.sin(angle))
        pt=lambda u,v:(x+u*radial[0]+v*tangent[0],y+u*radial[1]+v*tangent[1])
        d.polygon([pt(-11,0),pt(0,12),pt(11,0),pt(0,-12)],fill=(58,70,72))
        d.polygon([pt(-8,-1),pt(0,-9),pt(8,-1),pt(0,7)],fill=(126,138,133))
    for j in range(4):
        ang=j*math.pi/2+.18
        ex=(math.cos(ang),math.sin(ang)); ey=(-ex[1],ex[0])
        def p(u,v):return (c+u*ex[0]+v*ey[0],c+u*ex[1]+v*ey[1])
        outline=[p(20,0),p(75,-42),p(138,-47),p(190,0),p(138,47),p(75,42)]
        d.polygon(outline,fill=(56,69,67))
        inner=[p(29,0),p(77,-34),p(136,-38),p(178,0),p(136,38),p(77,34)]
        d.polygon(inner,fill=(113,132,121))
        d.line((p(37,0),p(166,0)),fill=(152,165,148),width=7)
        for distance in (82,116,145):
            d.line((p(distance,0),p(distance-22,24)),fill=(82,101,91),width=5)
            d.line((p(distance,0),p(distance-22,-24)),fill=(82,101,91),width=5)
    circle(23,(51,62,65));circle(16,(115,130,122))
    for angle in (.4,math.pi+.4):
        x=c+324*math.cos(angle);y=c+324*math.sin(angle)
        d.rounded_rectangle((x-11,y-20,x+11,y+20),radius=5,fill=(48,57,58))
    return png(im.resize((512,512),Image.Resampling.LANCZOS))

def attach_manhole_texture(raw,mesh,manholes):
    d,buf=decode(raw)
    primitive=next(p for p in d["meshes"][0]["primitives"] if d["materials"][p["material"]]["name"]=="manhole_art")
    coords=[]
    centers=[(x,z) for x,z,_ in manholes]
    for tri in mesh.faces["manhole_art"]:
        cx,cz=min(centers,key=lambda v:sum((p[0]-v[0])**2+(p[2]-v[1])**2 for p in tri))
        for x,_,z in tri: coords.append(((x-cx)/.65+.5,(z-cz)/.65+.5))
    accessor=len(d["accessors"])
    view=append(d,buf,struct.pack("<"+"ff"*len(coords),*(v for uv in coords for v in uv)),vertex=True)
    d["accessors"].append({"bufferView":view,"componentType":5126,"type":"VEC2","count":len(coords)})
    primitive["attributes"]["TEXCOORD_0"]=accessor
    image=len(d["images"]); view=append(d,buf,manhole_albedo())
    d["images"].append({"bufferView":view,"mimeType":"image/png"})
    sampler=len(d["samplers"]);d["samplers"].append({"wrapS":33071,"wrapT":33071,"magFilter":9729,"minFilter":9987})
    tex=len(d["textures"]);d["textures"].append({"source":image,"sampler":sampler})
    material=d["materials"][primitive["material"]]["pbrMetallicRoughness"]
    material["baseColorFactor"]=[1,1,1,1];material["baseColorTexture"]={"index":tex}
    return encode(d,buf)

def road_patches(mesh):
    # Restrained local repairs with natural edge irregularities. Their albedo
    # uses the original continuous asphalt phase rather than flat stickers.
    for poly in [
        [(4.05,-1.20),(5.22,-1.17),(5.28,-.40),(4.89,-.32),(4.12,-.37),(3.99,-.66)],
        [(-5.35,.55),(-4.22,.50),(-4.16,1.24),(-4.65,1.31),(-5.38,1.18)],
        [(9.40,1.12),(10.37,1.04),(10.64,1.61),(10.40,1.77),(9.48,1.74)],
    ]:
        polygon(mesh,"patch_dark",poly,PATCH)
        for a,b in zip(poly,poly[1:]+poly[:1]):
            line(mesh,"seam_dark",a,b,.010,PATCH+.0007)
    # Thin tar seam on two older repairs, not fake cracks all over the road.
    for a,b,c in [((5.2,-.42),(5.58,-.30),(5.74,-.24)),
                  ((-4.22,.50),(-4.02,.41),(-3.92,.30))]:
        line(mesh,"seam_dark",a,b,.012,PATCH)
        line(mesh,"seam_dark",b,c,.010,PATCH)

def drain(mesh,x,z):
    # Flush storm grates set in the roadway just inside the original curb.
    rect(mesh,"iron_edge",x-.24,x+.24,z-.08,z+.08,RIM)
    rect(mesh,"drain_frame",x-.221,x+.221,z-.067,z+.067,RIM+.001)
    rect(mesh,"drain_slot",x-.190,x+.190,z-.05,z+.05,TOP-0.001)
    for j in range(9):
        cx=x-.176+.044*j
        rect(mesh,"iron_rim",cx-.010,cx+.010,z-.046,z+.046,TOP)

def read_positions(doc,buf,primitive):
    idx=primitive["attributes"]["POSITION"];a=doc["accessors"][idx];v=doc["bufferViews"][a["bufferView"]]
    if a["componentType"]!=5126 or a["type"]!="VEC3": raise ValueError("Unexpected road positions")
    offset=v.get("byteOffset",0)+a.get("byteOffset",0); stride=v.get("byteStride",12)
    pos=[struct.unpack_from("<fff",buf,offset+i*stride) for i in range(a["count"])]
    if "indices" in primitive:
        a=doc["accessors"][primitive["indices"]];v=doc["bufferViews"][a["bufferView"]]
        fmt={5121:"B",5123:"H",5125:"I"}[a["componentType"]];step=struct.calcsize(fmt)
        o=v.get("byteOffset",0)+a.get("byteOffset",0)
        ids=[struct.unpack_from("<"+fmt,buf,o+i*step)[0] for i in range(a["count"])]
        pos=[pos[i] for i in ids]
    return [pos[i:i+3] for i in range(0,len(pos),3)]

def get_surfaces(raw):
    d,b=decode(raw)
    if any(any(k in node for k in ("translation","rotation","scale","matrix")) for node in d["nodes"]):
        raise ValueError("road has transformed node, explicit surface audit required")
    triangles=[]
    for mesh in d["meshes"]:
        for primitive in mesh["primitives"]:
            for tri in read_positions(d,b,primitive):
                if max(v[1] for v in tri)-min(v[1] for v in tri)<.0001:
                    triangles.append(tri)
    return triangles

def floor_height(tris,x,z):
    hits=[]
    for (a,b,c) in tris:
        v0=(b[0]-a[0],b[2]-a[2]); v1=(c[0]-a[0],c[2]-a[2])
        d=v0[0]*v1[1]-v0[1]*v1[0]
        if abs(d)<1.e-10: continue
        p=(x-a[0],z-a[2]);u=(p[0]*v1[1]-p[1]*v1[0])/d;v=(v0[0]*p[1]-v0[1]*p[0])/d
        if u>=-1.e-5 and v>=-1.e-5 and u+v<=1.00001: hits.append(a[1]+u*(b[1]-a[1])+v*(c[1]-a[1]))
    if not hits: raise ValueError(f"No underlying horizontal road at {x},{z}")
    return max(hits)

def audit(mesh,tris):
    minimum=1.; maximum=0.;count=0
    for paint,faces in mesh.faces.items():
        for tri in faces:
            for x,y,z in (*tri,tuple(sum(v[i] for v in tri)/3 for i in range(3))):
                if abs(x)>13.55 or abs(z)>2.58: raise ValueError("Detail crosses an intersection or curb")
                elevation=floor_height(tris,x,z);gap=y-elevation
                if not -.151<=elevation<=-.147 or not .004<=gap<=.018:
                    raise ValueError(f"Unsafe road overlay offset {paint}: {x,z,elevation,gap}")
                minimum=min(minimum,gap);maximum=max(maximum,gap);count+=1
    return {"samples":count,"minimum_offset_m":minimum,"maximum_offset_m":maximum}

def actual_asset(root,manifest_rel,runtime_hash=None):
    path=(root/manifest_rel).resolve(strict=True)
    if not path.is_relative_to(root): raise ValueError("asset manifest escapes source project")
    m=json.loads(path.read_bytes())
    mesh_path=(path.parent/m["runtime"]["entry"]).resolve(strict=True)
    if not mesh_path.is_relative_to(root): raise ValueError("runtime mesh escapes source project")
    raw=mesh_path.read_bytes()
    if digest(raw)!=m["runtime"]["sha256"] or (runtime_hash and digest(raw)!=runtime_hash):
        raise ValueError("signed source geometry mismatch")
    return raw

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path);p.add_argument("out",type=Path)
    a=p.parse_args();source,out=a.source.resolve(strict=True),a.out.resolve()
    if out.exists() or out.is_relative_to(source): p.error("new separate project directory required")
    project=json.loads((source/"fate.project.json").read_bytes())
    rp=Path(project["recipe"])
    if rp.name!=str(rp): p.error("local Recipe required")
    recipe=json.loads((source/rp).read_bytes()); by_id={i["id"]:i for i in recipe["static_instances"]}
    if ASSET in by_id or recipe.get("name")!="Authored Street" or "original-street-flower-boxes" not in by_id:
        p.error("expected the verified flower street")
    road=by_id["original-street-road"]
    if road.get("position_meters")!=[0,0,0] or road.get("collision_mode")!="mesh" or road.get("yaw_degrees",0)!=0 or road.get("uniform_scale",1)!=1:
        p.error("expected unchanged original road")
    road_raw=actual_asset(source,road["asset_manifest"],road["runtime_sha256"])
    env_raw=actual_asset(source,project["asset_manifest"])
    tris=get_surfaces(road_raw)+get_surfaces(env_raw)
    PALETTE.update(COLORS); mesh=Mesh(1)
    faded_edge(mesh);road_patches(mesh)
    manholes=((4.10,.75,1),(-5.85,-.72,2),(10.9,-.72,3))
    for x,z,seed in manholes: manhole(mesh,x,z,seed)
    for x,z in ((-8.2,2.48),(-2.8,-2.48),(6.6,2.48),(11.5,-2.48)): drain(mesh,x,z)
    report=audit(mesh,tris)
    doc,buf=decode(road_raw)
    mat=next(m for m in doc["materials"] if m["name"]=="asphalt")
    tex=doc["textures"][mat["pbrMetallicRoughness"]["baseColorTexture"]["index"]]
    image=Image.open(BytesIO(blob(doc,buf,doc["images"][tex["source"]]["bufferView"]))).convert("RGB")
    # Slightly darker repair paint with exactly matching asphalt UV phase.
    repair=image.point([round(v*.95) for v in range(256)]*3)
    uv=[(x/3.,-abs(z)/3.) for tri in mesh.faces["patch_dark"] for x,y,z in tri]
    raw=mesh.glb("Painted Street Surface Details",illustrated=("patch_dark",png(repair),uv))
    # Patch uses the original periodic phase in both axes; the generic
    # illustrated Mesh helper defaults to clamp in T for storefront panels.
    decorated,bytes_=decode(raw)
    decorated["samplers"][0]["wrapT"]=10497
    raw=attach_manhole_texture(encode(decorated,bytes_),mesh,manholes)
    checksum=digest(raw)
    shutil.copytree(source,out)
    target=out/ASSET;target.mkdir();(target/"mesh.glb").write_bytes(raw)
    write_json(target/"mesh.asset.json",{
        "asset":{"id":"fate.scene."+ASSET,"version":"0.1.0","name":"Painted Street Surface Details","type":"SceneAsset"},
        "semantic":{"category":"environment","subtype":"static_mesh","tags":["original-street","road-detail","visual-only"]},
        "runtime":{"format":"glb","entry":"mesh.glb","sha256":checksum},
        "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
        "dependencies":[],"provenance":{"author":"Fate Engine project; Quaternius (original CC0 asphalt)",
            "source":"native/tools/author_street_road_detail.py; verified original asphalt"},
        "license":{"id":"CC0-1.0","commercial_use":True,"redistribution":True,"derivatives":True,"attribution":"not_required"}})
    recipe["static_instances"].append({"id":ASSET,"asset_manifest":f"{ASSET}/mesh.asset.json","runtime_sha256":checksum,
        "position_meters":[0,0,0],"collision_mode":"visual_only"})
    write_json(out/rp,recipe)
    report.update({"sha256":checksum,"visual_triangles":sum(len(t) for t in mesh.faces.values())})
    print(json.dumps(report,indent=2))

if __name__=="__main__":
    main()
