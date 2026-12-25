#!/usr/bin/env python3
"""Dress the existing closed station and skyline with genuine native art.

The physical street, station door collider, walkable-support bodies and camera
remain immutable. The current station and skyline are a signed visual-only
layer: retain its original geometry, retexture the station, and attach painted
elevation panels to verified distant building planes.
"""
import argparse
from io import BytesIO
import json
from pathlib import Path
import random
import shutil
import struct

from PIL import Image,ImageDraw,ImageFont
from author_street_shop_rows import Mesh,PALETTE,digest,write_json
from author_street_depth import ASSET_ID as DEPTH
from author_street_surface_finish import decode,encode,blob,append,png,unchanged_geometry
from author_street_facade_finish import texture_tiles,text_fit,FONT_SHA

END_LAYER="original-street-station-identity"
MATERIALS={"station_warm":("cream",2.7,2.7),"station_edge":("plaster",2.7,2.7),
           "station_wood":("wood",1.6,2.4)}
BANDS=(
    (-15.7,7.0,4.8,18.6,4.1,"mist_gray"),(-10.3,8.35,4.2,20.5,3.6,"distant_cream"),
    (-5.6,6.9,4.4,17.7,4.3,"mist_rose"),(-.6,9.15,4.6,21.5,4.2,"mist_gray"),
    (4.5,7.55,4.6,19.4,3.5,"distant_cream"),(9.6,8.63,4.3,22.8,4.3,"mist_rose"),
    (14.4,7.4,4.4,18.2,4.8,"mist_gray"),
)
TOWERS=((25.3,-9.8,3.6,6.0,7.25,"mist_rose"),(26.9,-3.45,4.7,5.0,6.2,"mist_gray"),
        (23.1,2.8,4.4,6.6,8.05,"distant_cream"),(28.4,8.7,3.8,5.1,8.4,"mist_gray"),
        (-29.8,-7.6,4.7,5.0,6.4,"mist_rose"),(-30.8,-2.14,4.4,6.1,7.45,"mist_gray"),
        (-28.4,4.4,3.5,7.,6.65,"distant_cream"))
# Modest atmospheric contrast; window/balcony detail not pixel noise.
TONES={"mist_gray":(163,172,182),"mist_rose":(180,162,169),"distant_cream":(193,191,177)}
CW,CH,G=256,384,4
COLS,ROWS=3,3
GLW,GLH=384,512

def with_guard(atlas,im,x,y,g=G):
    iw,ih=im.size
    atlas.paste(im,(x+g,y+g))
    for src,dst in ((0,x),(iw-1,x+g+iw)):
        atlas.paste(im.crop((src,0,src+1,ih)).resize((g,ih)),(dst,y+g))
    for src,dst in ((y+g,y),(y+g+ih-1,y+g+ih)):
        atlas.paste(atlas.crop((x,src,x+iw+2*g,src+1)).resize((iw+2*g,g)),(x,dst))

def glass_atlas():
    atlas=Image.new("RGB",(GLW*3,GLH),"#536b75")
    for k in range(3):
        w,h=GLW-2*G,GLH-2*G
        im=Image.new("RGB",(w,h),"#657d85")
        d=ImageDraw.Draw(im)
        for y in range(h):
            t=y/(h-1)
            c=tuple(round(a*(1-t)+b*t) for a,b in zip((143,169,174),(67,89,100)))
            d.line((0,y,w,y),fill=c)
        # Recessed silhouettes and warm ceiling lamps behind closed glass.
        if k==0:
            d.rectangle((18,82,w-15,h-23),fill="#6f7e7e")
            d.rectangle((35,126,w-30,250),fill="#8c938a")
            for x in (82,264):
                d.line((x,28,x,107),fill="#627583",width=4)
                d.polygon([(x-33,118),(x-20,99),(x+20,99),(x+33,118)],fill="#d4c5a1")
            d.rectangle((28,h-142,w-27,h-99),fill="#a8977f")
            d.rectangle((28,h-98,w-27,h-50),fill="#746e67")
            d.rectangle((53,h-175,126,h-150),fill="#c2c3ad")
        elif k==1:
            # Upper glazed transom: muted sky and dark interior blind.
            d.rectangle((13,h//2,w-14,h-12),fill="#71858a")
            for y in range(h//2+11,h-12,31):d.line((23,y,w-24,y),fill="#829598",width=4)
        else:
            d.rectangle((13,63,w-14,h-13),fill="#788a87")
            d.rectangle((23,73,w-24,177),fill="#a2aaa0")
            d.rectangle((23,h-119,w-24,h-16),fill="#66797c")
            d.rectangle((w//2-6,65,w//2+6,h-14),fill="#576d74")
            d.rectangle((w//2+9,h//2-18,w//2+15,h//2+31),fill="#c7c8b5")
        # Reflected sky planes keep the material unmistakably glazed and
        # opaque: never imply a walk-through open doorway.
        d.polygon([(9,12),(w*.72,8),(9,h*.53)],fill="#a6b7b7")
        d.polygon([(w*.37,h*.68),(w-10,h*.34),(w-10,h*.44),(w*.48,h*.78)],fill="#91a5a9")
        d.rectangle((0,0,w-1,h-1),outline="#596d72",width=6)
        with_guard(atlas,im,k*GLW,0)
    return png(atlas)

def add_texture(doc,buf,part,material,uv,texture,wrap):
    view=append(doc,buf,struct.pack("<"+"f"*len(uv),*uv),True)
    part["attributes"]["TEXCOORD_0"]=len(doc["accessors"])
    doc["accessors"].append({"bufferView":view,"componentType":5126,"type":"VEC2","count":len(uv)//2})
    material["baseColorFactor"]=[1,1,1,1]
    material["baseColorTexture"]={"index":len(doc.setdefault("textures",[]))}
    doc["textures"].append({"source":len(doc.setdefault("images",[])),"sampler":len(doc.setdefault("samplers",[]))})
    doc["samplers"].append({"wrapS":wrap,"wrapT":wrap,"magFilter":9729,"minFilter":9987})
    doc["images"].append({"mimeType":"image/png","bufferView":append(doc,buf,texture)})

def station_materials(raw,tiles):
    doc,buf=decode(raw)
    found=set()
    for part in doc["meshes"][0]["primitives"]:
        name=doc["materials"][part["material"]]["name"]
        if name not in MATERIALS and name!="station_glass":continue
        found.add(name)
        acc=doc["accessors"][part["attributes"]["POSITION"]]
        if acc["componentType"]!=5126 or acc["type"]!="VEC3" or "TEXCOORD_0" in part["attributes"]:
            raise ValueError("Unexpected original station geometry")
        pts=list(struct.iter_unpack("<fff",blob(doc,buf,acc["bufferView"])))
        if len(pts)!=acc["count"]:raise ValueError("Unexpected position count")
        uv=[]
        if name=="station_glass":
            if len(pts)%36:raise ValueError("Expected box-based original station panes")
            for i in range(0,len(pts),36):
                box=pts[i:i+36]
                z0,z1=min(z for _,_,z in box),max(z for _,_,z in box)
                y0,y1=min(y for _,y,_ in box),max(y for _,y,_ in box)
                k=1 if y0>2.5 else (2 if abs(z0)<.95 and abs(z1)<.95 else 0)
                for _,y,z in box:
                    u=(z1-z)/(z1-z0);v=(y1-y)/(y1-y0)
                    uv.extend(((k*GLW+G+.5+(GLW-2*G-1)*u)/(3*GLW),
                               (G+.5+(GLH-2*G-1)*v)/GLH))
            texture,wrap=glass_atlas(),33071
        else:
            tile,su,sv=MATERIALS[name]
            for i in range(0,len(pts),3):
                tri=pts[i:i+3]
                axis=min(range(3),key=lambda j:max(p[j] for p in tri)-min(p[j] for p in tri))
                for x,y,z in tri:
                    u,v=((z,-y) if axis==0 else (x,z) if axis==1 else (x,-y))
                    uv.extend((u/su,v/sv))
            texture,wrap=tiles[tile],33648
        add_texture(doc,buf,part,doc["materials"][part["material"]]["pbrMetallicRoughness"],uv,texture,wrap)
    if found!=set(MATERIALS)|{"station_glass"}:raise ValueError("Missing original station materials")
    return encode(doc,buf)

def painted_elevation(tone,style):
    w,h=CW-2*G,CH-2*G
    c=TONES[tone]
    rgba=lambda delta:tuple(max(0,min(255,x+delta)) for x in c)
    im=Image.new("RGB",(w,h),c);d=ImageDraw.Draw(im)
    rng=random.Random(style*123+sum(c))
    # Rooftop parapet and slightly cooler shadowed lower floors.
    d.rectangle((0,0,w-1,15),fill=rgba(-18))
    d.rectangle((0,16,w-1,23),fill=rgba(10))
    d.rectangle((0,h-31,w-1,h-1),fill=rgba(-18))
    d.rectangle((9,22,14,h-33),fill=rgba(-13))
    d.rectangle((w-15,22,w-10,h-33),fill=rgba(-12))
    cols=(3,4,3)[style];floors=(4,3,5)[style]
    margin=26; gap=(w-2*margin)/cols
    fheight=(h-72)/floors
    for level in range(floors):
        y=32+level*fheight
        # continuous belt, eaves or concrete balcony slab
        d.rectangle((14,int(y+fheight-10),w-15,int(y+fheight-5)),fill=rgba(-24 if style==1 else -12))
        for j in range(cols):
            xx=margin+j*gap
            ww=gap*.67
            yy=y+8
            hh=fheight-22
            d.rectangle((xx-2,yy-3,xx+ww+3,yy+hh+3),fill=rgba(-18))
            glass=(111+rng.randint(-6,8),133+rng.randint(-4,6),142+rng.randint(-4,7))
            d.rectangle((xx,yy,xx+ww,yy+hh),fill=glass)
            d.polygon([(xx+2,yy+2),(xx+ww-2,yy+2),(xx+2,yy+hh*.62)],fill=(142,158,166))
            d.line((xx+ww*.5,yy,xx+ww*.5,yy+hh),fill=rgba(-31),width=2)
            if style==1:
                d.rectangle((xx-3,yy+hh*.67,xx+ww+3,yy+hh+1),fill=rgba(-8))
                for v in range(int(xx+3),int(xx+ww),9):
                    d.line((v,yy+hh*.67,v,yy+hh),fill=rgba(-27),width=2)
            elif (j+level)%3==0:
                d.rectangle((xx+ww*.68,yy+hh*.20,xx+ww,yy+hh-1),fill=rgba(1))
    # Broad painted flecks only, muted far-plane texture.
    for _ in range(32):
        x=rng.randrange(18,w-28);y=rng.randrange(23,h-47)
        d.line((x,y,x+rng.randrange(3,14),y+1),fill=rgba(rng.choice((-4,3))),width=1)
    return im

def verify_host(doc,buf,axis,plane,along,y0,y1,a0,a1,material):
    found=0
    for p in doc["meshes"][0]["primitives"]:
        if doc["materials"][p["material"]]["name"]!=material:continue
        acc=doc["accessors"][p["attributes"]["POSITION"]]
        pts=list(struct.iter_unpack("<fff",blob(doc,buf,acc["bufferView"])))
        close=lambda x,y:abs(x-y)<2.e-5
        for i in range(0,len(pts),3):
            t=pts[i:i+3]
            if (all(close(v[axis],plane) for v in t) and close(min(v[1] for v in t),y0)
                and close(max(v[1] for v in t),y1) and close(min(v[along] for v in t),a0) and close(max(v[along] for v in t),a1)):
                found+=1
    if found!=2:raise ValueError(f"Lost original skyline host: {material} {axis} {plane} {a0} {a1}")

def street_end_layer(source,font):
    if digest(font.read_bytes())!=FONT_SHA:raise ValueError("Station font fingerprint mismatch")
    raw=(source/DEPTH/"mesh.glb").read_bytes()
    doc,buf=decode(raw)
    # One atlas: top three-by-three distant panel styles; separate extended
    # right column for signs at true station height, guard pixels prevent bleed.
    aw,ah=COLS*CW+512,ROWS*CH
    atlas=Image.new("RGB",(aw,ah),"#8a959a")
    index={}
    for i,tone in enumerate(TONES):
        for style in range(3):
            x=style*CW;y=i*CH
            with_guard(atlas,painted_elevation(tone,style),x,y)
            index[(tone,style)]=(x,y,CW,CH)
    sx=COLS*CW
    sign=Image.new("RGB",(504,152),"#4b666f");d=ImageDraw.Draw(sign)
    d.rectangle((4,4,499,147),outline="#ddd7bc",width=3)
    d.rounded_rectangle((20,33,108,119),radius=12,fill="#dfd7bd")
    d.rectangle((36,51,91,95),fill="#526a70")
    d.rectangle((42,59,85,75),fill="#c3d3cf")
    d.ellipse((45,92,56,106),fill="#526a70");d.ellipse((74,92,85,106),fill="#526a70")
    text_fit(d,font,"青葉町駅",(116,10,493,94),"#eee6ce",69)
    text_fit(d,font,"AOBA-CHO STATION",(116,98,493,145),"#eee6ce",30)
    with_guard(atlas,sign,sx,0)
    closed=Image.new("RGB",(504,120),"#efe1c4");d=ImageDraw.Draw(closed)
    d.rectangle((4,4,499,115),outline="#956d5b",width=4)
    text_fit(d,font,"入口閉鎖中",(15,8,490,79),"#775744",56)
    text_fit(d,font,"ENTRANCE CLOSED",(15,82,490,115),"#775744",24)
    with_guard(atlas,closed,sx,160)
    board=Image.new("RGB",(504,504),"#e5dfcb");d=ImageDraw.Draw(board)
    d.rectangle((0,0,503,65),fill="#627b80")
    text_fit(d,font,"駅案内",(12,3,490,63),"#f1e8d0",46)
    text_fit(d,font,"青葉町駅",(15,82,490,144),"#536877",45)
    d.line((55,205,444,205),fill="#768e8e",width=14)
    for x in (62,174,300,440):d.ellipse((x-17,188,x+17,222),fill="#f3ead7",outline="#617681",width=4)
    for i,label in enumerate(("北口","バスのりば","案内所")):
        yy=257+i*73
        d.rectangle((22,yy,481,yy+57),fill="#cad3cb")
        text_fit(d,font,label,(31,yy+2,420,yy+55),"#435b65",35)
        d.polygon([(443,yy+17),(466,yy+28),(443,yy+39)],fill="#617986")
    with_guard(atlas,board,sx,288)
    m=Mesh(1)
    PALETTE.update({"street_end_art":"ffffff","station_new_trim":"5f7478","station_new_wood":"897264",
                    "station_new_light":"ded0ab","station_new_dark":"505c60"})
    uv=[]
    def panel(points,quad,flip=False):
        col,row,w,h=quad
        # points order bottom-left, top-left, top-right, bottom-right as
        # seen by actual viewer; both winding directions supported.
        tris=((0,1,2),(0,2,3))
        if flip:tris=((2,1,0),(3,2,0))
        for tri in tris:
            m.faces["street_end_art"].append(tuple(points[j] for j in tri))
            for j in tri:
                u=j in (2,3);v=j in (0,3)
                uv.append(((col+G+.5+(w-2*G-1)*u)/aw,(row+G+.5+(h-2*G-1)*v)/ah))
    def tower_panel(axis,plane,along,y0,y1,a0,a1,material,style,sign):
        verify_host(doc,buf,axis,plane,along,y0,y1,a0,a1,material)
        p=plane+sign*.083
        lo,hi=a0+.015,a1-.015;u,v=y0+.025,y1-.025
        if axis==0:
            pts=((p,u,hi),(p,v,hi),(p,v,lo),(p,u,lo)) if sign<0 else ((p,u,lo),(p,v,lo),(p,v,hi),(p,u,hi))
        else:
            pts=((lo,u,p),(lo,v,p),(hi,v,p),(hi,u,p)) if sign<0 else ((hi,u,p),(hi,v,p),(lo,v,p),(lo,u,p))
        # Mesh is unindexed; orient the panel toward the street.
        panel(pts,index[(material,style)])
    # Original inward and two return faces of each skyline block. The
    # overlay supersedes tiny blockout windows, not the actual roof/shape.
    count=0
    for side in (-1,1):
        for i,(x,y,w,z,d,c) in enumerate(BANDS):
            height=y-(.54 if side<0 else 0)
            y0,y1=.07,.07+height
            a,b=sorted((z*side,(z+d)*side))
            tower_panel(2,z*side,0,y0,y1,x,x+w,c,i%3,-side);count+=1
            tower_panel(0,x,2,y0,y1,a,b,c,(i+1)%3,-1);count+=1
            tower_panel(0,x+w,2,y0,y1,a,b,c,(i+2)%3,1);count+=1
    for i,(x,z,w,d,h,c) in enumerate(TOWERS):
        y0,y1=.09,.09+h
        plane=x if x>0 else x+w
        tower_panel(0,plane,2,y0,y1,z,z+d,c,i%3,-1 if x>0 else 1);count+=1
        tower_panel(2,z,0,y0,y1,x,x+w,c,(i+1)%3,-1);count+=1
        tower_panel(2,z+d,0,y0,y1,x,x+w,c,(i+2)%3,1);count+=1
    # Station-facing panels. Actual west-side viewer looks +X and sees
    # larger world Z at screen left. Building is still physically closed.
    def station_panel(z0,z1,y0,y1,x,quad):
        panel(((x,y0,z1),(x,y1,z1),(x,y1,z0),(x,y0,z0)),quad)
    # Frame strips are shallow and entirely attached to the existing
    # facade. Do not add any new collidable entrance props.
    m.box(18.275,3.08,-1.80,.065,.51,3.60,"station_new_trim")
    station_panel(-1.74,1.74,3.12,3.55,18.27,(sx,0,512,160))
    m.box(18.295,1.18,-.49,.045,.29,.98,"station_new_wood")
    station_panel(-.45,.45,1.21,1.44,18.29,(sx,160,512,128))
    m.box(18.31,.95,1.62,.045,.95,.78,"station_new_trim")
    station_panel(1.66,2.36,.98,1.87,18.305,(sx,288,512,512))
    # Canopy's underside and small side lights, all above the walking actor
    # or immediately against the original closed wall.
    for i in range(9):
        m.box(17.49,2.38,-1.69+i*.42,.99,.045,.055,"station_new_wood")
    for z in (-1.63,1.48):
        m.box(18.29,2.14,z,.12,.20,.15,"station_new_dark")
        m.box(18.25,2.17,z+.018,.041,.14,.11,"station_new_light")
    return m.glb("Station Signage and Atmospheric Building Elevations",illustrated=("street_end_art",png(atlas),uv)),count

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for arg in ("source","out","generated_atlas","font"):p.add_argument(arg,type=Path)
    a=p.parse_args()
    source,out=a.source.resolve(strict=True),a.out.resolve()
    if out.exists() or out.is_relative_to(source):p.error("Separate new project required")
    project=json.loads((source/"fate.project.json").read_bytes())
    rp=Path(project["recipe"])
    if rp.name!=str(rp):p.error("Local Recipe required")
    recipe=json.loads((source/rp).read_bytes())
    instances={i["id"]:i for i in recipe["static_instances"]}
    if recipe["name"]!="Authored Street" or recipe["steps"] or END_LAYER in instances:p.error("Expected authored street")
    instance=instances[DEPTH]
    manifest=(source/instance["asset_manifest"]).resolve(strict=True)
    asset=json.loads(manifest.read_bytes())
    mesh=manifest.parent/asset["runtime"]["entry"];raw=mesh.read_bytes()
    if digest(raw)!=instance["runtime_sha256"] or digest(raw)!=asset["runtime"]["sha256"] or instance["collision_mode"]!="visual_only":
        p.error("Previous signed station artwork changed")
    changed=station_materials(raw,texture_tiles(a.generated_atlas))
    unchanged_geometry(raw,changed)
    added,count=street_end_layer(source,a.font)
    fingerprint=digest(added)
    asset["runtime"]["sha256"]=digest(changed)
    asset["asset"]["version"]="0.2.0"
    asset["semantic"]["tags"].append("station-painted-materials")
    asset["provenance"]["source"]+="; native/tools/author_street_station_finish.py; licensed project albedo"
    asset["license"]={"id":"LicenseRef-Fate-Project-Art","commercial_use":True,"redistribution":True,"derivatives":True,"attribution":"required"}
    instance["runtime_sha256"]=digest(changed)
    shutil.copytree(source,out)
    (out/mesh.relative_to(source)).write_bytes(changed);write_json(out/manifest.relative_to(source),asset)
    dest=out/END_LAYER;dest.mkdir();(dest/"mesh.glb").write_bytes(added)
    write_json(dest/"mesh.asset.json",{
      "asset":{"id":"fate.scene."+END_LAYER,"version":"0.1.0","name":"Station and Skyline Identity","type":"SceneAsset"},
      "semantic":{"category":"environment","subtype":"static_mesh","tags":["original-street","painted-station-and-skyline"]},
      "runtime":{"format":"glb","entry":"mesh.glb","sha256":fingerprint},
      "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
      "dependencies":[],"provenance":{"author":"Fate Engine project","source":"native/tools/author_street_station_finish.py; Noto Sans CJK JP raster text (SIL OFL)"},
      "license":{"id":"LicenseRef-Fate-Project-Art","commercial_use":True,"redistribution":True,"derivatives":True,"attribution":"not_required"}})
    recipe["static_instances"].append({"id":END_LAYER,"asset_manifest":f"{END_LAYER}/mesh.asset.json","runtime_sha256":fingerprint,
                                       "position_meters":[0,0,0],"collision_mode":"visual_only"})
    write_json(out/rp,recipe)
    print(json.dumps({"station_asset_sha256":digest(changed),"new_identity_sha256":fingerprint,
                      "skyline_panels":count,"station_interior":"closed","geometry_unchanged":True},indent=2))

if __name__=="__main__":main()
