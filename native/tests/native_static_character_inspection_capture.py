#!/usr/bin/env python3
"""Actual same Editor Vulkan capture; independent source normals and pigment controls."""
import hashlib
import json
import math
import os
import stat
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib
from native_npr_stage_review_test import decode_png_rgba8

NAMES=("SkinSource","LeftPigment","RightPigment")
ANGLES=(0,45,90,135,180,-135,-90,-45)
def sha(data):return hashlib.sha256(data).hexdigest()
def png(rgb):
    def chunk(kind,data):return struct.pack(">I",len(data))+kind+data+struct.pack(">I",zlib.crc32(kind+data)&0xffffffff)
    return b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",1,1,8,2,0,0,0))+chunk(b"IDAT",zlib.compress(bytes((0,*rgb))))+chunk(b"IEND",b"")
def glb(smooth,ownership_grid=False,include_mask=False):
    # Synthetic technical source: explicit broad rectangle transition on
    # front skin topology only, not inferred human anatomy.
    gx=(-.14,-.11,-.07,-.035,.035,.07,.11,.14)
    gy=(-.13,-.10,-.07,-.04,.04,.07,.10,.13)
    weights=(0,0,.5,1,1,.5,0,0)
    def ownership(p):
        x,y,z=p
        return min(weights[gx.index(x)],weights[gy.index(y)]) if z==.06 else 0
    doc={"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0,1,2]}]}
    for key in ("bufferViews","accessors","images","textures","materials","nodes","meshes"):doc[key]=[]
    binary=bytearray()
    def view(data):
        i=len(doc["bufferViews"]);doc["bufferViews"].append({"buffer":0,"byteOffset":len(binary),"byteLength":len(data)})
        binary.extend(data)
        while len(binary)%4:binary.append(0)
        return i
    def attr(values,t):
        vals=[x for row in values for x in row]
        i=len(doc["accessors"]);a={"bufferView":view(struct.pack("<"+"f"*len(vals),*vals)),"componentType":5126,"count":len(values),"type":t}
        if t=="VEC3":a.update(min=[min(v[k] for v in values) for k in range(3)],max=[max(v[k] for v in values) for k in range(3)])
        doc["accessors"].append(a);return i
    def mesh(i,faces,rgb):
        pos=[];normal=[];uv=[];ix=[]
        for vertices,normals in faces:
            off=len(pos);pos.extend(vertices);normal.extend(normals);uv.extend(((0,0),(1,0),(1,1),(0,1)));ix.extend((off,off+1,off+2,off,off+2,off+3))
        p,n,u=attr(pos,"VEC3"),attr(normal,"VEC3"),attr(uv,"VEC2")
        ix_id=len(doc["accessors"]);doc["accessors"].append({"bufferView":view(struct.pack("<"+"I"*len(ix),*ix)),"componentType":5125,"count":len(ix),"type":"SCALAR"})
        doc["images"].append({"bufferView":view(png(rgb)),"mimeType":"image/png"});doc["textures"].append({"source":i})
        doc["materials"].append({"name":NAMES[i],"pbrMetallicRoughness":{"baseColorTexture":{"index":i},"metallicFactor":0,"roughnessFactor":.8}})
        attributes={"POSITION":p,"NORMAL":n,"TEXCOORD_0":u}
        if i==0 and ownership_grid and include_mask:
            attributes["_FATE_FACE_OWNERSHIP"]=attr([(ownership(v),) for v in pos],"SCALAR")
        doc["meshes"].append({"name":"Surface"+str(i),"primitives":[{"attributes":attributes,"indices":ix_id,"material":i}]})
        doc["nodes"].append({"name":"Object"+str(i),"mesh":i})
    l,r,b,t,z,f=-.14,.14,-.13,.13,-.06,.06
    front_normal=(-.95,0,(1-.95**2)**.5)
    box=[
        (((l,b,f),(r,b,f),(r,t,f),(l,t,f)),(front_normal,(0,0,1),(0,0,1),front_normal) if smooth else ((0,0,1),)*4),
        (((r,b,z),(l,b,z),(l,t,z),(r,t,z)),((0,0,-1),)*4),
        (((l,b,z),(l,b,f),(l,t,f),(l,t,z)),((-1,0,0),)*4),
        (((r,b,f),(r,b,z),(r,t,z),(r,t,f)),((1,0,0),)*4),
        (((l,t,f),(r,t,f),(r,t,z),(l,t,z)),((0,1,0),)*4),
        (((l,b,z),(r,b,z),(r,b,f),(l,b,f)),((0,-1,0),)*4)]
    if ownership_grid:
        front_faces=[]
        for y0,y1 in zip(gy,gy[1:]):
            for x0,x1 in zip(gx,gx[1:]):
                front_faces.append((((x0,y0,f),(x1,y0,f),(x1,y1,f),(x0,y1,f)),((0,0,1),)*4))
        box=front_faces+box[1:]
    mesh(0,box,(220,158,110))
    for i,x,color in ((1,-.065,(40,20,240)),(2,.065,(10,230,30))):
        mesh(i,[(((x-.030,.005,.075),(x+.030,.005,.075),(x+.030,.045,.075),(x-.030,.045,.075)),((0,0,1),)*4)],color)
    doc["buffers"]=[{"byteLength":len(binary)}];j=json.dumps(doc,separators=(",",":")).encode()
    j+=b" "*((-len(j))%4)
    return struct.pack("<III",0x46546c67,2,28+len(j)+len(binary))+struct.pack("<II",len(j),0x4e4f534a)+j+struct.pack("<II",len(binary),0x004e4942)+binary

def check_resolve(out,proof,png_pixels):
    # Independent raw actual 2x and resolved logical bytes; compare every
    # channel to CPU integer four-tap mean, not to a sibling renderer.
    high=(out/proof["raw_file"]).read_bytes();low=(out/proof["logical_file"]).read_bytes()
    assert len(high)==1280*960*4 and len(low)==640*480*4
    assert sha(high)==proof["raw_sha256"] and sha(low)==proof["logical_sha256"]
    assert high[3::4]==b"\xff"*(1280*960) and low[3::4]==b"\xff"*(640*480)
    assert proof["raw_resolution"]==[1280,960] and proof["logical_resolution"]==[640,480]
    h=memoryview(high);l=memoryview(low);maximum=mixed=not_point=0
    for y in range(480):
        for x in range(640):
            at=(2*y*1280+2*x)*4;dst=(y*640+x)*4
            m=np=False
            for c in range(4):
                a,b,d,e=h[at+c],h[at+4+c],h[at+5120+c],h[at+5124+c]
                value=l[dst+c];maximum=max(maximum,abs(value-(a+b+d+e+2)//4))
                if c<3:
                    m|=a!=b or a!=d or a!=e
                    np|=value!=a
            mixed+=m;not_point+=np
    assert maximum<=1 and mixed>=16 and not_point>=16
    assert (maximum,mixed,not_point)==(proof["max_rgba_lsb_error"],proof["mixed_rgb_cells"],proof["not_point_rgb_cells"])
    assert proof["compared_rgba_channels"]==len(low)
    # The published logical PNG is transfer-encoded once from resolved
    # linear RGBA bytes (Vulkan top-left); alpha never color-converted.
    lut=[int((v/255*12.92 if v/255<=.0031308 else 1.055*(v/255)**(1/2.4)-.055)*255+.5) for v in range(256)]
    assert all(abs(png_pixels[i]-lut[value])<=1 if i%4!=3 else png_pixels[i]==value for i,value in enumerate(low))
    return mixed,not_point,maximum

def run(exe,source,out,digest,doubled=False,ownership_mode=None):
    args=[exe,"--capture-static-character-inspection",str(source),digest,*NAMES,"0","0","0",".65","+z",str(out)]
    if doubled:args.append("--supersample-2x")
    if ownership_mode:args.append("--face-ownership-"+ownership_mode)
    result=subprocess.run(args,capture_output=True,text=True,timeout=90)
    assert result.returncode==0,(result.stdout,result.stderr)
    assert stat.S_IMODE(out.stat().st_mode)==0o700 and out.stat().st_uid==os.geteuid()
    assert all(p.is_file() and not p.is_symlink() and stat.S_IMODE(p.stat().st_mode)==0o600 and p.stat().st_uid==os.geteuid()
               for p in out.iterdir())
    report=json.loads((out/"static-character-inspection.json").read_text())
    assert report["source_sha256"]==digest and report["source_unchanged"] and report["raster_samples"]==1
    assert report["reviewed"] is False and report["production"] is False and report["art_accepted"] is False
    if doubled:
        assert report["raster_scale"]==2 and report["raw_resolution"]==[1280,960]
    else:
        assert "raster_scale" not in report and "resolve" not in report
    if ownership_mode:
        witness=report["face_ownership"]
        assert witness["mode"]==ownership_mode and witness["attribute"]=="_FATE_FACE_OWNERSHIP"
        assert min(witness[k] for k in ("excluded","core","transition"))>0
    else:assert "face_ownership" not in report
    assert [r["material"] for r in report["roles"]]==list(NAMES)
    assert len({r["pigment_sha256"] for r in report["roles"]})==3
    assert [r["azimuth_degrees"] for r in report["images"]]==list(ANGLES)
    pixels={}
    for row in report["images"]:
        actual=(out/row["file"]).read_bytes()
        assert sha(actual)==row["sha256"] and row["nonuniform_rgb"]>=16
        # Independent PNG decoding verifies actual color, not a report string.
        pixels[row["azimuth_degrees"]]=decode_png_rgba8(actual,(640,480))
        if doubled:
            assert row["linear_rgba_sha256"]==row["resolve"]["logical_sha256"]
            counts=check_resolve(out,row["resolve"],pixels[row["azimuth_degrees"]])
            print("StaticInspection2x actual yaw",row["azimuth_degrees"],"mixed/not-point/max",counts)
        else:assert "resolve" not in row
    assert sha(source.read_bytes())==digest
    return pixels

def projected_mask_change(off,on,w,h):
    # Front face plane z=.06, camera .65, FOV55, real pixel centers.
    # Independent support of the source grid interior (not image mask).
    scale=h*.5/math.tan(math.radians(27.5))/(.65-.06)
    changed=outside=0
    for i in range(0,len(off),4):
        if off[i:i+4]==on[i:i+4]:continue
        assert off[i+3]==on[i+3]
        changed+=1
        y,x=divmod(i//4,w)
        if abs(x+.5-w*.5)>.11*scale+2 or abs(y+.5-h*.5)>.10*scale+2:outside+=1
    assert changed>=16 and outside==0,(changed,outside)
    return changed

def raw_front(out):
    r=json.loads((out/"static-character-inspection.json").read_text())
    row=next(x for x in r["images"] if x["azimuth_degrees"]==0)
    return (out/row["resolve"]["raw_file"]).read_bytes()

def raw_mask_oracle(off,on):
    # Independently derive actual linear pigment and ordinary-vs-opposite
    # FaceKey ramp multipliers at known front grid core/transition samples.
    def linear(v):
        x=v/255
        return x/12.92 if x<=.04045 else ((x+.055)/1.055)**2.4
    pigment=tuple(linear(v) for v in (220,158,110));shadow=(.56,.38,.43)
    w,h=1280,960;scale=h*.5/math.tan(math.radians(27.5))/(.65-.06)
    core=transition=excluded=0;maximum=0
    for y in range(h):
        wy=(h*.5-y-.5)/scale
        if not -.03<wy<-.015:continue
        for x in range(w):
            wx=abs((x+.5-w*.5)/scale)
            if wx<.03:weight=1.;core+=1
            elif .042<wx<.063:weight=1-(wx-.035)/.035*.5;transition+=1
            elif .115<wx<.125:weight=0.;excluded+=1
            else:continue
            i=(y*w+x)*4
            for c in range(3):
                expected=int(pigment[c]*(1-weight+weight*shadow[c])*255+.5)
                baseline=int(pigment[c]*255+.5)
                assert abs(off[i+c]-baseline)<=1,(x,y,c,off[i+c],baseline)
                maximum=max(maximum,abs(on[i+c]-expected))
            assert on[i+3]==off[i+3]==255
    assert min(core,transition,excluded)>=16 and maximum<=1,(core,transition,excluded,maximum)
    return core,transition,excluded,maximum

def check_face_ownership(exe,src,root):
    blank=src/"ownership-unmasked.glb";masked=src/"ownership-authored.glb"
    blank.write_bytes(glb(False,True,False));masked.write_bytes(glb(False,True,True))
    bs=sha(blank.read_bytes());ms=sha(masked.read_bytes())
    legacy=run(exe,blank,root/"ownership-blank",bs)
    off=run(exe,masked,root/"ownership-off",ms,False,"off")
    on=run(exe,masked,root/"ownership-on",ms,False,"on")
    assert legacy==off,"optional authored field with key off must preserve actual old output at all angles"
    assert off[180]==on[180],"actual rear excluded"
    changed=projected_mask_change(off[0],on[0],640,480)
    off2=run(exe,masked,root/"ownership-off2x",ms,True,"off")
    on2=run(exe,masked,root/"ownership-on2x",ms,True,"on")
    assert off2[180]==on2[180],"actual rear excluded in logical 2x"
    changed2=projected_mask_change(off2[0],on2[0],640,480)
    raw_off=raw_front(root/"ownership-off2x");raw_on=raw_front(root/"ownership-on2x")
    raw_changed=projected_mask_change(raw_off,raw_on,1280,960)
    # Eye colors have independent actual opaque source textures. Raw
    # sample centers reject contamination, without interpreting AA mixtures.
    def eye(q,left):return (q[2]>180 and q[2]>q[0]*2 and q[2]>q[1]*2) if left else (q[1]>180 and q[1]>q[0]*2 and q[1]>q[2]*2)
    for is_left in (True,False):
        # 1x PNG and actual 2x raw are separate evidence; classify each
        # independently rather than claim equality between resolutions.
        for a,b in ((off[0],on[0]),(raw_off,raw_on)):
            sa={i for i in range(0,len(a),4) if eye(a[i:i+4],is_left)}
            sb={i for i in range(0,len(b),4) if eye(b[i:i+4],is_left)}
            assert len(sa)>=16 and sa==sb and all(a[i:i+4]==b[i:i+4] for i in sa)
    print("StaticFaceOwnership actual front change",changed,changed2,raw_changed,"CPU core/transition/excluded/max",raw_mask_oracle(raw_off,raw_on),"outside/rear/eye exact")
    # Actual same installed CLI must refuse absent opt-in/missing source or duplicate flags.
    for source,flags in ((masked,[]),(blank,["--face-ownership-on"]),(masked,["--face-ownership-on","--face-ownership-off"])):
        dest=root/("ownership-negative-"+str(len(flags)))
        args=[exe,"--capture-static-character-inspection",str(source),sha(source.read_bytes()),*NAMES,"0","0","0",".65","+z",str(dest),*flags]
        denied=subprocess.run(args,capture_output=True,text=True,timeout=30)
        assert denied.returncode!=0 and not dest.exists()

def main(exe):
    with tempfile.TemporaryDirectory(prefix="fate-static-character-capture-") as d:
        root=Path(d).resolve();src=root/"source";src.mkdir()
        smooth=src/"smooth.glb";flat=src/"flat.glb";smooth.write_bytes(glb(True));flat.write_bytes(glb(False))
        a=run(exe,smooth,root/"smooth-output",sha(smooth.read_bytes()))
        b=run(exe,flat,root/"flat-output",sha(flat.read_bytes()))
        ss=run(exe,smooth,root/"smooth-2x-output",sha(smooth.read_bytes()),True)
        assert sum(a[0][i:i+3]!=ss[0][i:i+3] for i in range(0,len(a[0]),4))>=16
        # Both source GLBs have identical positions, UV, indices, pigment and
        # transforms; only the authored skin front normals differ.
        pa,pb=a[0],b[0]
        def tuples(data):return [tuple(data[i:i+4]) for i in range(0,len(data),4)]
        pa,pb=tuples(pa),tuples(pb)
        def left(q):return q[2]>180 and q[2]>q[0]*2 and q[2]>q[1]*2
        def right(q):return q[1]>180 and q[1]>q[0]*2 and q[1]>q[2]*2
        def skin(q):return q[0]>q[1]>q[2] and q[0]>=90 and q[0]-q[2]>=30
        for predicate in (left,right):
            sa={i for i,q in enumerate(pa) if predicate(q)}
            sb={i for i,q in enumerate(pb) if predicate(q)}
            assert len(sa)>=16 and sa==sb and all(pa[i]==pb[i] for i in sa)
        positive=sum(x!=y and skin(x) and skin(y) for x,y in zip(pa,pb,strict=True))
        assert positive>=16,positive
        # Rear never sees front eye pigment; real depth, not overlaid cards.
        rear=tuples(a[180]);assert not any(left(q) or right(q) for q in rear)
        front2=tuples(ss[0]);rear2=tuples(ss[180])
        left2=sum(left(q) for q in front2);right2=sum(right(q) for q in front2)
        assert min(left2,right2)>=16 and not any(left(q) or right(q) for q in rear2)
        print("StaticInspection2x actual front separate eye pigment pixels",left2,right2,"rear absent")
        args=[exe,"--capture-static-character-inspection",str(smooth),"0"*64,*NAMES,"0","0","0",".65","+z",str(root/"wrong")]
        result=subprocess.run(args,capture_output=True,text=True,timeout=30)
        assert result.returncode!=0 and not (root/"wrong").exists()
        occupied=root/"occupied";occupied.mkdir();sentinel=occupied/"head-0.png";sentinel.write_bytes(b"existing")
        before=sentinel.stat()
        symlink=root/"occupied-link";symlink.symlink_to(occupied,target_is_directory=True)
        for bad in (occupied,symlink,src/"under-source"):
            args=[exe,"--capture-static-character-inspection",str(smooth),sha(smooth.read_bytes()),*NAMES,"0","0","0",".65","+z",str(bad)]
            result=subprocess.run(args,capture_output=True,text=True,timeout=30)
            assert result.returncode!=0 and not (bad/"static-character-inspection.json").exists()
        assert sentinel.read_bytes()==b"existing" and sentinel.stat().st_ino==before.st_ino and symlink.is_symlink() and symlink.resolve()==occupied and not (src/"under-source").exists()
        wrong_option=[exe,"--capture-static-character-inspection",str(smooth),sha(smooth.read_bytes()),*NAMES,"0","0","0",".65","+z",str(root/"wrong-option"),"--supersample-4x"]
        denied=subprocess.run(wrong_option,capture_output=True,text=True,timeout=30)
        assert denied.returncode!=0 and not (root/"wrong-option").exists()
        print(f"StaticCharacterInspection actual native front normal RGB change={positive}, independent eyes exact, rear occlusion, 8+8 unsigned 1x and 8 actual 2x resolved frames")
        check_face_ownership(exe,src,root)
if __name__=="__main__":main(sys.argv[1])
