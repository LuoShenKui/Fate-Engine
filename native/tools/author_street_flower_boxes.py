#!/usr/bin/env python3
"""Replace only the visual triangles of the original blockout flower boxes.

The original glTF collision position/index stream is preserved in the same
order; no replacement decorative geometry participates in physics/navigation.
"""
import argparse
import json
import math
from pathlib import Path
import random
import shutil
import struct

from author_street_shop_rows import Mesh, PALETTE, digest, write_json

ASSET = "original-street-flower-boxes"
COLORS = {
    "pot_shadow": "714c41", "pot_body": "b87e63", "pot_lit": "d2a184",
    "pot_rim": "e3b396", "pot_inset": "9a604d", "soil": "4d4438",
    "soil_light": "827155",
    "leaf_dark": "344d42", "leaf_base": "587747", "leaf_light": "839953", "leaf_tip": "a4b16b",
    "pink_dark": "b95e78", "pink_base": "e396a4", "pink_light": "f7bdc3",
    "cream_dark": "d2b481", "cream_base": "f0dfb1", "cream_light": "fff2d9",
    "coral_dark": "b75251", "coral_base": "db7870", "coral_light": "f4a090",
    "pollen": "e3b75a", "pollen_dark": "ad733e",
}
TARGET_MATERIALS={"planter","foliage","rose","ivory","vermilion","paper"}

def box_locations(sign):
    x = -11 if sign>0 else 7.55
    z = 3.83 if sign>0 else 4.17
    return [(x+.26,z-.90),(x+4-1.04,z-.90)]

def decode(raw):
    magic,ver,total,size,kind=struct.unpack_from("<4sIII4s",raw)
    if (magic,ver,total,kind)!=(b"glTF",2,len(raw),b"JSON"):
        raise ValueError("expected GLB v2")
    d=json.loads(raw[20:20+size])
    bin_size,bin_kind=struct.unpack_from("<I4s",raw,20+size)
    if bin_kind!=b"BIN\0" or 28+size+bin_size!=total:
        raise ValueError("unexpected GLB chunks")
    return d,raw[28+size:]

def encode(d,buf):
    doc=json.dumps(d,separators=(",",":")).encode()
    doc+=b" "*(-len(doc)%4)
    return struct.pack("<4sII",b"glTF",2,28+len(doc)+len(buf))+struct.pack("<I4s",len(doc),b"JSON")+doc+struct.pack("<I4s",len(buf),b"BIN\0")+buf

def positions(doc,buf,primitive):
    if "indices" in primitive or set(primitive["attributes"])!={"POSITION"}:
        raise ValueError("expected original non-indexed positions for block flowers")
    acc=doc["accessors"][primitive["attributes"]["POSITION"]]
    view=doc["bufferViews"][acc["bufferView"]]
    if acc["type"]!="VEC3" or acc["componentType"]!=5126 or view.get("byteStride",12)!=12:
        raise ValueError("unanticipated geometry accessor")
    offset=view.get("byteOffset",0)+acc.get("byteOffset",0)
    return list(struct.iter_unpack("<fff",buf[offset:offset+12*acc["count"]]))

def hide_blockouts(raw,sign):
    d,buf=decode(raw)
    mesh=d["meshes"][0]
    hidden_material=len(d["materials"])
    d["materials"].append({"name":"original flower collision (hidden)",
        "alphaMode":"BLEND","pbrMetallicRoughness":{"baseColorFactor":[0,0,0,0],"metallicFactor":0,"roughnessFactor":1}})
    revised=[]
    hidden=0
    for p in mesh["primitives"]:
        if d["materials"][p["material"]]["name"] not in TARGET_MATERIALS:
            revised.append(p)
            continue
        xyz=positions(d,buf,p)
        def is_flower(tri):
            return any(all(a-.002<=x<=a+.742 and .118<=y<=.80 and
                z-.002<=sgn*zz<=z+.492 for x,y,zz in tri)
                for a,z in box_locations(sign) for sgn in (sign,))
        mask=[is_flower(xyz[i:i+3]) for i in range(0,len(xyz),3)]
        hidden+=3*sum(mask)
        if not any(mask):
            revised.append(p)
            continue
        if all(mask):
            revised.append(dict(p,material=hidden_material))
            continue
        # Partition only at contiguous triangle boundaries. Accessors point at
        # the same bytes in original order, preserving the collision stream.
        index=0; result=[]
        old=d["accessors"][p["attributes"]["POSITION"]]
        while index<len(mask):
            end=index+1
            while end<len(mask) and mask[end]==mask[index]: end+=1
            part=xyz[3*index:3*end]
            acc=dict(old,byteOffset=old.get("byteOffset",0)+36*index,count=len(part),
                     min=list(map(min,zip(*part))),max=list(map(max,zip(*part))))
            d["accessors"].append(acc)
            q=dict(p,attributes={"POSITION":len(d["accessors"])-1},
                   material=hidden_material if mask[index] else p["material"])
            result.append(q)
            index=end
        assert [v for q in result for v in positions(d,buf,q)]==xyz
        revised.extend(result)
    # 2 flower boxes, each 5 plants of 4 rectangular cuboids, plus the 2 boxes.
    if hidden!=1512:
        raise ValueError(f"expected exact 504 original blockout triangles, hid {hidden//3}")
    mesh["primitives"]=revised
    output=encode(d,buf)
    _,same=decode(output)
    if same!=buf: raise ValueError("modified original collision bytes")
    return output,hidden//3

def ring(x,y,z,w,d,corner):
    return [(x+dx,y,z+dz) for dx,dz in
        ((corner,0),(w-corner,0),(w,corner),(w,d-corner),
         (w-corner,d),(corner,d),(0,d-corner),(0,corner))]

def band(mesh,lower,upper,colors):
    # Closed convex band; all side facets are assigned painted tonal values.
    verts=lower+upper
    n=len(lower)
    for i in range(n):
        j=(i+1)%n
        mesh.solid(verts,[(i,j,n+j,n+i)],colors[i%len(colors)])

def filled_ring(mesh,outer,inner,color):
    verts=outer+inner; n=len(outer)
    for i in range(n):
        j=(i+1)%n
        # Two-sided rim top made as a thin strip with explicit outward winding.
        mesh.solid(verts+[(outer[0][0],outer[0][1]-.05,outer[0][2])],
                   [(i,n+i,n+j,j)],color)

def pot(mesh,x,z):
    # Tapered chamfered pot, painted rim and stepped foot, with dark soil inset.
    a=ring(x+.05,.12,z+.045,.64,.40,.055)
    b=ring(x+.018,.18,z+.014,.704,.46,.06)
    c=ring(x+.003,.325,z+.003,.734,.484,.055)
    d=ring(x-.01,.345,z-.01,.76,.51,.065)
    e=ring(x-.01,.375,z-.01,.76,.51,.065)
    f=ring(x+.045,.375,z+.045,.65,.40,.050)
    g=ring(x+.055,.343,z+.055,.63,.38,.048)
    band(mesh,a,b,("pot_shadow","pot_inset"))
    band(mesh,b,c,("pot_body","pot_lit","pot_body","pot_shadow"))
    band(mesh,c,d,("pot_inset","pot_shadow"))
    band(mesh,d,e,("pot_lit","pot_rim","pot_lit","pot_body"))
    filled_ring(mesh,e,f,"pot_rim")
    band(mesh,f,g,("pot_inset","pot_shadow"))
    soil=ring(x+.057,.342,z+.057,.626,.376,.048)
    mesh.solid(soil+[(x+.37,.32,z+.245)], [tuple(range(8))],"soil")
    # Thin panel insets and terracotta ribs suggest craft without overly busy texture.
    for i in range(1,6):
        cx=x+.075+i*.098
        mesh.box(cx,.205,z+.007,.009,.109,.008,"pot_inset")

def ellipsoid(mesh,center,scale,angles,colors):
    # A closed, gently faceted organic form. Orientation expressed in an
    # orthonormal local basis so individual petals and leaves tilt naturally.
    ex,ey,ez=angles
    def point(x,y,z):
        return tuple(center[i]+ex[i]*x*scale[0]+ey[i]*y*scale[1]+ez[i]*z*scale[2] for i in range(3))
    verts=[point(0,1,0)]
    count=8
    for lat in (.68,1.36,2.07,2.67):
        for j in range(count):
            phi=2*math.pi*j/count
            verts.append(point(math.sin(lat)*math.cos(phi),math.cos(lat),math.sin(lat)*math.sin(phi)))
    verts.append(point(0,-1,0))
    for row in range(5):
        for j in range(count):
            k=(j+1)%count
            if row==0: face=(0,1+j,1+k)
            elif row==4: face=(25+j,len(verts)-1,25+k)
            else: face=(1+(row-1)*count+j,1+row*count+j,1+row*count+k,1+(row-1)*count+k)
            shade=colors[min(len(colors)-1, int((4-row)/5*len(colors)))]
            mesh.solid(verts,[face],shade)

def normalized(v):
    length=math.sqrt(sum(x*x for x in v))
    return tuple(x/length for x in v)

def cross(a,b):
    return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])

def basis(up):
    ey=normalized(up)
    ex=normalized(cross((0,0,1) if abs(ey[2])<.92 else (1,0,0),ey))
    return ex,ey,cross(ex,ey)

def add(a,b,s=1):
    return tuple(x+s*y for x,y in zip(a,b))

def leaf(mesh,origin,angle,length,rise,rng):
    # Long convex folded leaf with a visible central vein; always a volume.
    direction=(math.cos(angle)*length,rise,math.sin(angle)*length)
    center=add(origin,direction,.5)
    axes=basis(direction)
    ellipsoid(mesh,center,(length*.20,length*.60,.013),axes,
              ("leaf_dark","leaf_base","leaf_light","leaf_tip"))

def blossom(mesh,c,radius,palette,normal,rng):
    # Broad 5- or 6-petal corolla, each petal rises outward from the calyx.
    ex,ey,ez=basis(normal)
    family=[palette+"_dark",palette+"_base",palette+"_light"]
    count=5 if palette=="pink" else 6
    phase=rng.uniform(0,math.tau)
    ellipsoid(mesh,add(c,ey,-.011),(radius*.45,.016,radius*.45),(ex,ey,ez),
              ("leaf_dark","leaf_base"))
    for j in range(count):
        a=phase+math.tau*j/count
        forward=add(tuple(t*math.cos(a) for t in ex),ez,math.sin(a))
        side=normalized(cross(ey,forward))
        petal_axis=normalized(add(forward,ey,.30))
        petal_normal=normalized(cross(petal_axis,side))
        center=add(add(c,forward,radius*.50),ey,.010)
        ellipsoid(mesh,center,(radius*.33,radius*.49,radius*.15),(side,petal_axis,petal_normal),family)
    ellipsoid(mesh,add(c,ey,.018),(radius*.24,.019,radius*.24),(ex,ey,ez),
              ("pollen_dark","pollen","cream_light"))

def flowers(mesh,x,z,seed):
    rng=random.Random(seed)
    # A foreground row, taller backs and smaller filler blooms. Positions
    # fit inside the original box envelope, with varying leaf heights.
    for j,(u,v,h) in enumerate((
        (.12,.15,.23),(.37,.13,.19),(.61,.14,.25),
        (.20,.31,.36),(.48,.33,.33),(.65,.32,.30),
        (.06,.27,.14),(.33,.25,.15),(.57,.23,.15))):
        ox=x+u; oz=z+v; y=.35+h
        radius=rng.uniform(.058,.083) if j<6 else rng.uniform(.035,.047)
        # stems are slender tapered leaves + central actual stem
        direction=(rng.uniform(-.026,.026),h,rng.uniform(-.022,.022))
        center=add((ox,.35,oz),direction,.5)
        ellipsoid(mesh,center,(.009,h*.53,.009),basis(direction),("leaf_dark","leaf_base","leaf_light"))
        for k in range(3):
            phi=rng.uniform(0,math.tau)
            leaf(mesh,(ox,.35+h*(.18+.16*k),oz),phi,rng.uniform(.065,.115),rng.uniform(.03,.075),rng)
        normal=normalized((rng.uniform(-.30,.30),rng.uniform(.63,.92),rng.uniform(-.88,-.39)))
        blossom(mesh,add((ox,.35,oz),direction),radius,("pink","cream","coral")[(j+seed)%3],normal,rng)
    for j in range(16):
        ox=x+rng.uniform(.06,.68); oz=z+rng.uniform(.08,.40)
        leaf(mesh,(ox,.35+rng.uniform(.01,.04),oz),rng.uniform(0,math.tau),rng.uniform(.07,.13),rng.uniform(.06,.13),rng)

def flower_glb():
    PALETTE.update(COLORS)
    all_mesh=Mesh(1)
    for sign in (1,-1):
        m=Mesh(sign)
        for i,(x,z) in enumerate(box_locations(sign)):
            pot(m,x,z); flowers(m,x,z,17+i+40*(sign<0))
        for color,batch in m.faces.items(): all_mesh.faces[color].extend(batch)
    return all_mesh.glb("Painted Flower Shop Planters")

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path); p.add_argument("out",type=Path)
    a=p.parse_args()
    source,out=a.source.resolve(strict=True),a.out.resolve()
    if out.exists() or out.is_relative_to(source): p.error("separate project directory required")
    project=json.loads((source/"fate.project.json").read_bytes())
    recipe_path=Path(project["recipe"])
    if recipe_path.name!=str(recipe_path): p.error("expected local Recipe")
    recipe=json.loads((source/recipe_path).read_bytes())
    by_id={i["id"]:i for i in recipe["static_instances"]}
    if ASSET in by_id or recipe.get("name")!="Authored Street" or recipe["steps"]: p.error("expected unmodified authored street")
    pending=[]
    for sign,row in ((1,"north"),(-1,"south")):
        key="original-street-"+row
        inst=by_id[key]; path=source/key
        raw=(path/"mesh.glb").read_bytes(); manifest=json.loads((path/"mesh.asset.json").read_bytes())
        if digest(raw)!=inst["runtime_sha256"] or digest(raw)!=manifest["runtime"]["sha256"] or inst["collision_mode"]!="mesh":
            raise ValueError("original shop signature mismatch")
        new,count=hide_blockouts(raw,sign)
        checksum=digest(new); inst["runtime_sha256"]=manifest["runtime"]["sha256"]=checksum
        pending.append((key,new,manifest,count))
    overlay=flower_glb()
    checksum=digest(overlay)
    shutil.copytree(source,out)
    for key,new,manifest,count in pending:
        (out/key/"mesh.glb").write_bytes(new)
        write_json(out/key/"mesh.asset.json",manifest)
        print(key,"hidden collision triangles",count)
    target=out/ASSET; target.mkdir()
    (target/"mesh.glb").write_bytes(overlay)
    write_json(target/"mesh.asset.json",{
        "asset":{"id":"fate.scene."+ASSET,"version":"0.1.0","name":"Painted Flower Shop Planters","type":"SceneAsset"},
        "semantic":{"category":"environment","subtype":"static_mesh","tags":["original-street","flower-shop","painted-flowers"]},
        "runtime":{"format":"glb","entry":"mesh.glb","sha256":checksum},
        "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
        "dependencies":[],"provenance":{"author":"Fate Engine project","source":"native/tools/author_street_flower_boxes.py"},
        "license":{"id":"CC0-1.0","commercial_use":True,"redistribution":True,"derivatives":True,"attribution":"not_required"}})
    recipe["static_instances"].append({"id":ASSET,"asset_manifest":f"{ASSET}/mesh.asset.json","runtime_sha256":checksum,
                         "position_meters":[0,0,0],"collision_mode":"visual_only"})
    write_json(out/recipe_path,recipe)
    print("Decorative overlay:",checksum)

if __name__=="__main__":
    main()
