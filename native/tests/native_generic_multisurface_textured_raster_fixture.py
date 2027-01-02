"""Exact real stock textured closure, actual shared native 1x base-level raster.
No mip fidelity, posed DCC proof, human asset, style or product claim.
"""
import json,math,os,struct,subprocess,sys,tempfile,zlib
from pathlib import Path
from native_generic_multisurface_review_fixture import preflight,fields,stamp,sha,canonical
from native_generic_multisurface_textured_review_fixture import NAMES,CAPS

W,H=1280,720
MARK=b"\nNATIVE_GENERIC_TEXTURED_RASTER_V1 Vulkan RGBA8 linear 1280x720 mip0\n"

def pinned_bytes(path,cap,identity,pin):
    assert preflight(path,cap)==identity
    fd=os.open(path,os.O_RDONLY|os.O_NOFOLLOW)
    try:
        assert fields(os.fstat(fd),cap)==identity
        b=bytearray()
        while chunk:=os.read(fd,min(65536,identity[4]+1-len(b))):
            b.extend(chunk);assert len(b)<=identity[4]
        assert len(b)==identity[4] and fields(os.fstat(fd),cap)==identity
    finally:os.close(fd)
    assert preflight(path,cap)==identity and sha(b)==pin
    return bytes(b)

def png_pixels(raw):
    # Independent exact original bytes, stdlib zlib, no bimg or shader
    # reference. This deliberately supports only the actual saved 4x4 RGB8,
    # noninterlaced filter-0 source and rejects every other profile.
    assert raw[:8]==b"\x89PNG\r\n\x1a\n"
    p=8;parts=[];kinds=[]
    while p<len(raw):
        assert p+12<=len(raw)
        n=struct.unpack_from(">I",raw,p)[0];k=raw[p+4:p+8];end=p+12+n
        assert end<=len(raw)
        b=raw[p+8:p+8+n]
        assert zlib.crc32(k+b)&0xffffffff==struct.unpack_from(">I",raw,p+8+n)[0]
        kinds.append(k)
        if k==b"IHDR":assert b==struct.pack(">IIBBBBB",4,4,8,2,0,0,0)
        elif k==b"IDAT":parts.append(b)
        elif k==b"IEND":assert n==0 and end==len(raw)
        else:raise AssertionError("unexpected original PNG chunk")
        p=end
    assert kinds==[b"IHDR"]+[b"IDAT"]*len(parts)+[b"IEND"] and parts
    decompress=zlib.decompressobj();rows=decompress.decompress(b"".join(parts),53)
    assert decompress.eof and not decompress.unused_data and not decompress.unconsumed_tail and len(rows)==52
    out=bytearray()
    for y in range(4):
        row=rows[13*y:13*y+13];assert row[0]==0
        for x in range(4):out.extend(row[1+3*x:4+3*x]+b"\xff")
    return bytes(out)

def stock(raw,pigment):
    magic,version,length,jn,jt=struct.unpack_from("<IIIII",raw)
    assert (magic,version,length,jt)==(0x46546c67,2,len(raw),0x4e4f534a)
    j=json.loads(raw[20:20+jn]);bn,bt=struct.unpack_from("<II",raw,20+jn)
    assert bt==0x004e4942 and 28+jn+bn==len(raw)
    b=raw[28+jn:]
    def view(i):
        v=j["bufferViews"][i];assert v["buffer"]==0
        return b[v.get("byteOffset",0):v.get("byteOffset",0)+v["byteLength"]]
    def accessor(i,kind,component,fmt):
        a=j["accessors"][i];v=j["bufferViews"][a["bufferView"]]
        assert a["type"]==kind and a["componentType"]==component and "sparse" not in a
        size=struct.calcsize("<"+fmt);stride=v.get("byteStride",size);o=a.get("byteOffset",0);data=view(a["bufferView"])
        assert o+(a["count"]-1)*stride+size<=len(data)
        return [struct.unpack_from("<"+fmt,data,o+k*stride) for k in range(a["count"])]
    assert len(j["meshes"])==len(j["materials"])==len(j["images"])==len(j["textures"])==4
    assert len(pigment["surfaces"])==4
    by_material={s["material"]:s for s in pigment["surfaces"]};assert len(by_material)==4
    owners=[];decoded=[None]*4
    for mesh in j["meshes"]:
        assert len(mesh["primitives"])==1
        prim=mesh["primitives"][0];m=j["materials"][prim["material"]]
        row=by_material.pop(m["name"]);tex=j["textures"][m["pbrMetallicRoughness"]["baseColorTexture"]["index"]]
        i=tex["source"];image=j["images"][i];assert image["name"]==row["image"] and decoded[i] is None
        png=view(image["bufferView"]);assert sha(png)==row["png_sha256"] and len(png)==row["size_bytes"]
        colors=png_pixels(png);decoded[i]=colors
        # Unchanged stock RGB8 source is nonuniform in both axes. There must
        # be actual orientation evidence, not merely a per-owner flat color.
        assert len({colors[k:k+4] for k in range(0,64,4)})==16
        a=prim["attributes"];positions=accessor(a["POSITION"],"VEC3",5126,"fff")
        uv=accessor(a["TEXCOORD_0"],"VEC2",5126,"ff");normals=accessor(a["NORMAL"],"VEC3",5126,"fff")
        ix=[x[0] for x in accessor(prim["indices"],"SCALAR",5123,"H")]
        assert len(positions)==len(uv)==len(normals)==5 and len(ix)==6
        assert all(abs(p[2])<1e-6 and n==(0.,0.,1.) for p,n in zip(positions,normals,strict=True))
        assert all(0<=k<len(positions) for k in ix)
        assert len({p for p in positions})==4 and len({(p,t) for p,t in zip(positions,uv,strict=True)})==5
        owners.append((row["id"],positions,uv,ix,colors))
    assert not by_material and all(x is not None for x in decoded) and len(set(decoded))==4
    return owners,b"".join(decoded)

def project(p):
    # Independent pinned left-handed, +Z eye, top-left pixel centers,
    # actual SceneRenderer 55 degree vertical perspective. No renderer
    # projection helper or image-driven fit.
    depth=3.2-p[2];assert depth>0
    scale=(H/2)/math.tan(math.radians(55/2))/depth
    return W/2-(p[0]-.625)*scale,H/2-(p[1]-1.125)*scale,depth

def barycentric(a,b,c,x,y):
    ax,ay,_=a;bx,by,_=b;cx,cy,_=c
    den=(by-cy)*(ax-cx)+(cx-bx)*(ay-cy);assert abs(den)>100
    w0=((by-cy)*(x-cx)+(cx-bx)*(y-cy))/den
    w1=((cy-ay)*(x-cx)+(ax-cx)*(y-cy))/den
    return w0,w1,1-w0-w1

def srgb(x):
    v=x/255
    return v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4

def sample_float(colors,u,v,wrap="repeat",filtering="linear",transfer="srgb_before"):
    def idx(i):
        return i%4 if wrap=="repeat" else max(0,min(3,i))
    if filtering=="point":
        taps=((math.floor(u*4),math.floor(v*4),1.),)
    else:
        x,y=u*4-.5,v*4-.5;ix,iy=math.floor(x),math.floor(y);fx,fy=x-ix,y-iy
        taps=((ix,iy,(1-fx)*(1-fy)),(ix+1,iy,fx*(1-fy)),(ix,iy+1,(1-fx)*fy),(ix+1,iy+1,fx*fy))
    channels=[]
    for c in range(3):
        if transfer=="srgb_before":
            value=sum(srgb(colors[4*(idx(y)*4+idx(x))+c])*weight for x,y,weight in taps)
        else:
            value=srgb(sum(colors[4*(idx(y)*4+idx(x))+c]*weight for x,y,weight in taps))
        channels.append(255*value)
    return channels

def sample(colors,u,v,**kw):
    return tuple(round(x) for x in sample_float(colors,u,v,**kw))+(255,)

def check(owners,empty,raster):
    clear=empty[:4];assert clear[3]==255 and empty==clear*(W*H)
    boxes=[];metrics={};all_pixels=set();distinct=set()
    for owner,positions,uv,ix,colors in owners:
        p=[project(v) for v in positions];xs=[v[0] for v in p];ys=[v[1] for v in p]
        lo,hi=math.floor(min(xs)),math.ceil(max(xs));top,bottom=math.floor(min(ys)),math.ceil(max(ys))
        assert 2<=lo<hi<=W-2 and 2<=top<bottom<=H-2 and hi-lo>=40 and bottom-top>=40
        assert all(hi+2<x0 or lo-2>x1 or bottom+2<y0 or top-2>y1 for x0,x1,y0,y1 in boxes)
        boxes.append((lo,hi,top,bottom));pixels=0;maxerr=0;wrong=0;flipped_u=0;flipped_v=0;triangles=[];color_core=set();repeat_positive=0
        clamp_discriminates=0;point_discriminates=0;order_discriminates=0;order_max_lsb=0.
        for start in (0,3):
            inds=ix[start:start+3];a,b,c=(p[k] for k in inds);count=0
            for y in range(top,bottom):
                for x in range(lo,hi):
                    w=barycentric(a,b,c,x+.5,y+.5)
                    # Strict eroded support: far from silhouette, shared
                    # diagonal and seam. Both actual oriented triangles
                    # must independently contribute known sample interiors.
                    if min(w)<.08:continue
                    z=[v/p[k][2] for v,k in zip(w,inds,strict=True)];s=sum(z)
                    u,v=(sum(z[i]*uv[inds[i]][d] for i in range(3))/s for d in range(2))
                    expected=sample(colors,u,v);actual=tuple(raster[4*(y*W+x):4*(y*W+x)+4])
                    i=y*W+x;assert i not in all_pixels;all_pixels.add(i)
                    err=max(abs(actual[c]-expected[c]) for c in range(3));maxerr=max(maxerr,err)
                    wrong+=err>2 or actual[3]!=255 or bytes(actual)==clear
                    mirror_u=sample(colors,1-u,v);mirror_v=sample(colors,u,1-v)
                    # Directional causal evidence only where the original
                    # pigment has >4 LSB separation; never widen the fixed
                    # 2-LSB gate or infer causality for weak gradients.
                    if max(abs(expected[c]-mirror_u[c]) for c in range(3))>4:
                        flipped_u+=1;wrong+=max(abs(actual[c]-mirror_u[c]) for c in range(3))<=2
                    if max(abs(expected[c]-mirror_v[c]) for c in range(3))>4:
                        flipped_v+=1;wrong+=max(abs(actual[c]-mirror_v[c]) for c in range(3))<=2
                    if u<.125 or u>.875 or v<.125 or v>.875:repeat_positive+=1
                    # Counterfactual discrimination requires strictly more
                    # than the sum of two 2-LSB intervals. Weak source
                    # gradients cannot prove filtering/transfer order just
                    # because the actual fixed configuration is consistent.
                    clamp=sample(colors,u,v,wrap="clamp");point=sample(colors,u,v,filtering="point")
                    encoded_first=sample(colors,u,v,transfer="encoded_before")
                    for alternate,kind in ((clamp,"clamp"),(point,"point"),(encoded_first,"order")):
                        if max(abs(expected[c]-alternate[c]) for c in range(3))>4:
                            wrong+=max(abs(actual[c]-alternate[c]) for c in range(3))<=2
                            if kind=="clamp":clamp_discriminates+=1
                            elif kind=="point":point_discriminates+=1
                            else:order_discriminates+=1
                    order_max_lsb=max(order_max_lsb,max(abs(a-b) for a,b in zip(
                        sample_float(colors,u,v),sample_float(colors,u,v,transfer="encoded_before"),strict=True)))
                    color_core.add(actual);count+=1;pixels+=1
            assert count>=16;triangles.append(count)
        # Confirm actual unequal gradients under independent directional
        # controls, repeat-border sample support and distinct owner pigment.
        assert pixels>=32 and len(color_core)>=16 and repeat_positive>=16
        # Declared before raster: original RightEye and Wing pigments use
        # the higher-contrast 105/145 seeds, unlike Skin seed25 whose V
        # mirror has at most 3.878 linear LSB even before interpolation.
        # All four still require exact decoded rows and fixed <=2-LSB GPU
        # consistency, but only these two require both directional causal
        # supports. Report every owner (including a zero) honestly.
        if owner in ("owner:RightEye","owner:Wing"):
            assert flipped_u>=16 and flipped_v>=16

        assert not distinct.intersection(color_core);distinct.update(color_core)
        metrics[owner]=dict(positive=pixels,triangles=triangles,max_rgb_lsb=maxerr,bad=wrong,
                            distinct_actual=len(color_core),u_flip_discriminates=flipped_u,v_flip_discriminates=flipped_v,repeat_support=repeat_positive,
                            clamp_discriminates=clamp_discriminates,point_discriminates=point_discriminates,
                            transfer_order_discriminates=order_discriminates,transfer_order_max_unrounded_lsb=order_max_lsb)
        print("ACTUAL_NATIVE_TEXTURE_OWNER",owner,metrics[owner],flush=True)
    outside=0;bad=0
    for y in range(H):
        for x in range(W):
            if any(x0-2<=x<=x1+2 and y0-2<=y<=y1+2 for x0,x1,y0,y1 in boxes):continue
            outside+=1;i=4*(y*W+x);bad+=raster[i:i+4]!=empty[i:i+4]
    print("ACTUAL_NATIVE_TEXTURE_EXTERIOR",outside,bad,flush=True)
    assert outside>=W*H//2 and bad==0 and all(v["bad"]==0 for v in metrics.values())
    return dict(owners=metrics,outside=outside,outside_bad=bad)

def run(exe,root,pins):
    assert len(pins)==9 and all(len(h)==64 and all(c in "0123456789abcdef" for c in h) for h in pins)
    paths=[root/n for n in NAMES];ids=[preflight(p,c) for p,c in zip(paths,CAPS,strict=True)]
    assert len({(x[1],x[2]) for x in ids})==9
    before=[stamp(p,c,a) for p,c,a in zip(paths,CAPS,ids,strict=True)];assert [a[0] for a in before]==pins
    out=Path(tempfile.mkdtemp(prefix="fate-generic-v2-native-textured-raster-")).resolve()
    print("NATIVE_GENERIC_TEXTURED_RASTER_EVIDENCE",out,flush=True)
    args=[str(exe),*(x for p,h in zip(paths,pins,strict=True) for x in (str(p),h))]
    owners,expected=stock(pinned_bytes(paths[2],CAPS[2],ids[2],pins[2]),json.loads(pinned_bytes(paths[5],CAPS[5],ids[5],pins[5])))
    try:
        q=subprocess.run(args,capture_output=True,timeout=90)
    except subprocess.TimeoutExpired as e:
        (out/"stdout.raw").write_bytes(e.stdout or b"");(out/"stderr.log").write_bytes(e.stderr or b"")
        (out/"result.json").write_bytes(canonical(dict(timeout=True,pins=pins)));raise
    (out/"stdout.raw").write_bytes(q.stdout);(out/"stderr.log").write_bytes(q.stderr)
    (out/"result.json").write_bytes(canonical(dict(exit=q.returncode,pins=pins)))
    assert q.returncode==0,(q.returncode,q.stderr)
    leading,sep,raw=q.stdout.partition(MARK)
    assert sep and len(raw)==256+2*W*H*4,(leading,q.stderr,len(raw))
    decoded=raw[:256];empty=raw[256:256+W*H*4];raster=raw[256+W*H*4:]
    # Save exact actual readback and decoded bytes before any oracle failure.
    for name,b in (("actual-decoded.rgba",decoded),("empty.rgba",empty),("raster.rgba",raster)):(out/name).write_bytes(b)
    assert decoded==expected,"actual decoder RGBA differs from independent original PNG rows"
    metrics=check(owners,empty,raster)
    assert [stamp(p,c) for p,c in zip(paths,CAPS,strict=True)]==before
    (out/"accepted.json").write_bytes(canonical(dict(metrics=metrics,pins=pins,decoded_sha256=sha(decoded),
         empty_sha256=sha(empty),raster_sha256=sha(raster),renderer="Vulkan",width=W,height=H,
         samples=1,base_level_only=True,native_png_decode=True,pose="neutral",
         scope="Actual SRGB upload and linear repeat sampler configuration; raster consistency within 2 LSB. RightEye/Wing must discriminate both UV axes at >4 LSB; other original owners report even zero. No general per-owner or transfer/filter-order causality; alternate discrimination only at individually reported support.",stageable=False,art_accepted=False)))
    print("ACTUAL_NATIVE_GENERIC_TEXTURED_RASTER_OK four independently decoded owners / actual sRGB + linear repeat configuration and base-level consistency only; no transfer-order causality",flush=True)

if __name__=="__main__":
    assert len(sys.argv)==12
    run(Path(sys.argv[1]).resolve(),Path(sys.argv[2]),sys.argv[3:])
