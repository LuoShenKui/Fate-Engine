"""Actual genuine separate mip128 source. Independent raw geometry, stored
mips and ordinary/minified native raster at original fixed camera.
No product/rig/artist admission or new shader.
"""
import json,math,struct,subprocess,sys,tempfile,zlib
from pathlib import Path
from native_generic_multisurface_review_fixture import MiB,preflight,stamp,sha,canonical
from native_generic_multisurface_textured_review_fixture import NAMES,CAPS
from native_generic_multisurface_textured_raster_fixture import W,H,pinned_bytes,stock,project,barycentric

SIDE=128
CHAIN_BYTES=87380
SCHEMA="fate.technical.generic-multisurface-mip128-fixture.v1"
MARK=b"\nNATIVE_GENERIC_TEXTURED_MIP128_MINIFIED_V1 Vulkan RGBA8 SRGB\n"
LOW=((4,17,29),(23,5,41),(34,28,7),(11,35,19))
HIGH=((245,227,205),(211,248,225),(232,209,250),(206,238,252))

def strict(raw):
    def pairs(rows):
        obj={}
        for k,v in rows:
            assert k not in obj,"duplicate fixture JSON key"
            obj[k]=v
        return obj
    return json.loads(raw,object_pairs_hook=pairs,parse_constant=lambda x:(_ for _ in ()).throw(ValueError(x)))

def raw_glb(raw):
    magic,version,length,n,kind=struct.unpack_from("<IIIII",raw)
    assert (magic,version,length,kind)==(0x46546c67,2,len(raw),0x4e4f534a) and 0<n<=len(raw)-28
    d=strict(raw[20:20+n]);bn,bt=struct.unpack_from("<II",raw,20+n)
    assert bt==0x004e4942 and 28+n+bn==len(raw)
    return d,raw[28+n:]

def view(d,b,i):
    v=d["bufferViews"][i];assert v["buffer"]==0
    o=v.get("byteOffset",0);n=v["byteLength"];assert n>0 and 0<=o<=len(b)-n
    return b[o:o+n]

def png128(raw):
    assert raw[:8]==b"\x89PNG\r\n\x1a\n"
    p=8;parts=[];kinds=[]
    while p<len(raw):
        assert p+12<=len(raw)
        n=struct.unpack_from(">I",raw,p)[0];k=raw[p+4:p+8];end=p+12+n
        assert end<=len(raw)
        b=raw[p+8:p+8+n]
        assert zlib.crc32(k+b)&0xffffffff==struct.unpack_from(">I",raw,p+8+n)[0]
        kinds.append(k)
        if k==b"IHDR":assert b==struct.pack(">IIBBBBB",SIDE,SIDE,8,2,0,0,0)
        elif k==b"IDAT":parts.append(b)
        elif k==b"IEND":assert n==0 and end==len(raw)
        else:raise AssertionError("unexpected controlled original PNG chunk")
        p=end
    assert kinds==[b"IHDR"]+[b"IDAT"]*len(parts)+[b"IEND"] and parts
    expected=SIDE*(1+SIDE*3);decoder=zlib.decompressobj();rows=decoder.decompress(b"".join(parts),expected+1)
    assert decoder.eof and not decoder.unused_data and not decoder.unconsumed_tail and len(rows)==expected
    rgba=bytearray()
    for y in range(SIDE):
        row=rows[y*(1+SIDE*3):(y+1)*(1+SIDE*3)];assert row[0]==0
        for x in range(SIDE):rgba.extend(row[1+x*3:4+x*3]+b"\xff")
    return bytes(rgba)

def actual_stock(new_raw,old_raw,new_pigment,old_pigment,source_receipt,summary):
    """Independent exact prior/new GLB structural and non-image BIN view
    equality, not a stock rewrite. Positions/UV/indices from the original
    actual raw stock are identically present in the new actual stock."""
    a,ab=raw_glb(old_raw);b,bb=raw_glb(new_raw)
    old_owners,_=stock(old_raw,old_pigment)
    assert len(a["bufferViews"])==len(b["bufferViews"])==26
    indices=[im["bufferView"] for im in a["images"]]
    assert indices==[im["bufferView"] for im in b["images"]] and len(set(indices))==4
    nonimage=[];imagerows=[]
    for i,(x,y) in enumerate(zip(a["bufferViews"],b["bufferViews"],strict=True)):
        u,v=view(a,ab,i),view(b,bb,i)
        x.pop("byteOffset",None);y.pop("byteOffset",None)
        if i in indices:
            x.pop("byteLength");y.pop("byteLength");assert u!=v
            imagerows.append(dict(view=i,old_png_sha256=sha(u),new_png_sha256=sha(v),old_size=len(u),new_size=len(v)))
        else:
            assert u==v
            nonimage.append(dict(view=i,size_bytes=len(u),sha256=sha(u)))
    a["buffers"][0].pop("byteLength");b["buffers"][0].pop("byteLength")
    assert a==b and len(nonimage)==22 and len(imagerows)==4
    assert summary["actual_stock_only_image_packing_delta"]==dict(non_image_views=nonimage,image_views=imagerows,metadata_unchanged_except_image_packing=True)
    # Parse again without the comparison-only offset removals above.
    d,binbuf=raw_glb(new_raw);assert len(new_pigment["surfaces"])==len(old_pigment["surfaces"])==4
    assert set(source_receipt["source_png_sha256"])=={r["id"] for r in new_pigment["surfaces"]}
    newowners={};decoded=[None]*4
    for i,(r,old) in enumerate(zip(new_pigment["surfaces"],old_pigment["surfaces"],strict=True)):
        assert {k:v for k,v in r.items() if k not in ("png_sha256","size_bytes","width","height")}=={k:v for k,v in old.items() if k not in ("png_sha256","size_bytes","width","height")}
        assert r["width"]==r["height"]==128 and old["width"]==old["height"]==4
        ti=[k for k,m in enumerate(d["materials"]) if m["name"]==r["material"]];assert len(ti)==1
        tex=d["textures"][d["materials"][ti[0]]["pbrMetallicRoughness"]["baseColorTexture"]["index"]]
        j=tex["source"];img=d["images"][j];assert img["name"]==r["image"] and decoded[j] is None
        png=view(d,binbuf,img["bufferView"]);assert sha(png)==r["png_sha256"]==source_receipt["source_png_sha256"][r["id"]] and len(png)==r["size_bytes"]
        pixels=png128(png)
        # Validate actual independently decoded authored fixture pattern.
        # Expected filter/storage/raster oracle below uses these original
        # packed bytes, never regenerated pigment.
        for y in range(128):
            for x in range(128):
                high_block=(x//2+y//2+int((x//16+2*(y//8)+i)%3==0))%2==1
                rare=(x//8+2*(y//16)+i)%4;corner=2*(y%2)+x%2
                c=HIGH[i] if high_block!=(corner==rare) else LOW[i]
                at=4*(y*128+x);assert pixels[at:at+4]==bytes(c)+(b"\xff")
        decoded[j]=pixels;newowners[r["id"]]=pixels
    assert all(x is not None for x in decoded) and len(set(decoded))==4
    return [(owner,p,uv,ix,newowners[owner]) for owner,p,uv,ix,_ in old_owners],decoded

def linear(n):
    f=n/255
    return f/12.92 if f<=.04045 else ((f+.055)/1.055)**2.4
LUT=[linear(i) for i in range(256)]
def encoded(x):
    x=max(0.,min(1.,x));f=12.92*x if x<=.0031308 else 1.055*x**(1/2.4)-.055
    return max(0,min(255,math.floor(f*255+.5)))

def chain(base,wrong_encoded=False):
    assert len(base)==128*128*4 and base[3::4]==b"\xff"*(128*128)
    out=[base];dim=128
    while dim>1:
        src=out[-1];dst=bytearray()
        for y in range(dim//2):
            for x in range(dim//2):
                idx=[4*((2*y+dy)*dim+2*x+dx) for dy in (0,1) for dx in (0,1)]
                for c in range(3):
                    if wrong_encoded:dst.append(math.floor(sum(src[i+c] for i in idx)/4+.5))
                    else:dst.append(encoded(sum(LUT[src[i+c]] for i in idx)/4))
                dst.append(255)
        out.append(bytes(dst));dim//=2
    assert len(out)==8 and sum(map(len,out))==CHAIN_BYTES
    return out

def filter_level(pixels,dim,u,v,point=False,encoded_first=False):
    if point:taps=[(math.floor(u*dim),math.floor(v*dim),1.)]
    else:
        x,y=u*dim-.5,v*dim-.5;ix,iy=math.floor(x),math.floor(y);fx,fy=x-ix,y-iy
        taps=[(ix,iy,(1-fx)*(1-fy)),(ix+1,iy,fx*(1-fy)),(ix,iy+1,(1-fx)*fy),(ix+1,iy+1,fx*fy)]
    # Wrong encoded-filter order is a separate counterfactual, not the
    # mip-averaging counterfactual. Actual expectation is SRGB before taps.
    for c in range(3):
        vals=[(pixels[4*((y%dim)*dim+(x%dim))+c],w) for x,y,w in taps]
        yield linear(sum(n*w for n,w in vals)) if encoded_first else sum(LUT[n]*w for n,w in vals)

def level_rgb(mips,level,u,v,**kw):return tuple(filter_level(mips[level],128>>level,u,v,**kw))
def quant(v):return tuple(round(x*255) for x in v)+(255,)
def trilinear(mips,lod,u,v,**kw):
    lo=math.floor(lod);hi=lo+1;f=lod-lo
    a,b=level_rgb(mips,lo,u,v,**kw),level_rgb(mips,hi,u,v,**kw)
    return quant(tuple((1-f)*x+f*y for x,y in zip(a,b,strict=True)))

def lod_for_triangle(tri,uv):
    # This actual raw fixture is planar: perspective w identical per tri.
    assert tri[0][2]==tri[1][2]==tri[2][2]
    a,b,c=tri;det=(b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1]);assert abs(det)>100
    x=[];y=[]
    for d in (0,1):
        q=uv[1][d]-uv[0][d];r=uv[2][d]-uv[0][d]
        x.append((q*(c[1]-a[1])-r*(b[1]-a[1]))/det*128)
        y.append(((b[0]-a[0])*r-(c[0]-a[0])*q)/det*128)
    rho=max(math.hypot(*x),math.hypot(*y));lod=math.log2(rho)
    assert 1<lod<2
    return lod,x,y

def check(owners,empty0,base,empty1,full):
    assert empty0==empty1;clear=empty0[:4];assert clear[3]==255 and empty0==clear*(W*H)
    boxes=[];results={};seen=set()
    def error(a,b):return max(abs(a[k]-b[k]) for k in range(3))
    for owner,pos,uv,ix,colors in owners:
        projected=[project(v) for v in pos];xs=[v[0] for v in projected];ys=[v[1] for v in projected]
        lo,hi=math.floor(min(xs)),math.ceil(max(xs));top,bottom=math.floor(min(ys)),math.ceil(max(ys))
        assert 2<=lo<hi<=W-2 and 2<=top<bottom<=H-2 and hi-lo>=40 and bottom-top>=40
        assert all(hi+2<x0 or lo-2>x1 or bottom+2<y0 or top-2>y1 for x0,x1,y0,y1 in boxes);boxes.append((lo,hi,top,bottom))
        mips=chain(colors);wrong_mips=chain(colors,wrong_encoded=True);rows=[]
        for q in (0,3):
            inds=ix[q:q+3];tri=tuple(projected[k] for k in inds);tuv=tuple(uv[k] for k in inds)
            lod,dx,dy=lod_for_triangle(tri,tuv);assert abs(lod-(1.244375 if q==0 else 1.405339))<.00002
            support=bad=base_error=full_error=0
            counter={k:0 for k in ("base_only","nearest_mip","nearest_texel","encoded_average","encoded_filter")}
            for y in range(top,bottom):
                for x in range(lo,hi):
                    w=barycentric(*tri,x+.5,y+.5)
                    if min(w)<.08:continue
                    u,v=(sum(w[k]*tuv[k][d] for k in range(3)) for d in (0,1))
                    expected_base=quant(level_rgb(mips,0,u,v));expected=trilinear(mips,lod,u,v)
                    i=y*W+x;assert i not in seen;seen.add(i)
                    a=tuple(base[4*i:4*i+4]);b=tuple(full[4*i:4*i+4])
                    e0=error(a,expected_base);e1=error(b,expected);base_error=max(base_error,e0);full_error=max(full_error,e1)
                    bad+=e0>2 or e1>2 or a[3]!=255 or b[3]!=255 or bytes(a)==clear or bytes(b)==clear
                    alternatives=dict(base_only=expected_base,nearest_mip=quant(level_rgb(mips,math.floor(lod+.5),u,v)),
                        nearest_texel=trilinear(mips,lod,u,v,point=True),encoded_average=trilinear(wrong_mips,lod,u,v),
                        encoded_filter=trilinear(mips,lod,u,v,encoded_first=True))
                    for key,alt in alternatives.items():
                        if error(expected,alt)>4:
                            counter[key]+=1;bad+=error(b,alt)<=2
                            if key=="base_only":bad+=a==b
                    support+=1
            row=dict(triangle=q//3,lod=lod,texel_dx=dx,texel_dy=dy,support=support,max_base_lsb=base_error,max_full_lsb=full_error,bad=bad,counter=counter)
            print("ACTUAL_MIP128_TRIANGLE",owner,row,flush=True)
            # Read-only analytic preflight from the actual new source
            # proves >4 LSB support for each of these five distinct
            # counterfactuals on each actual oriented triangle.
            assert support>=16 and all(counter[k]>=16 for k in ("base_only","nearest_mip","nearest_texel","encoded_average","encoded_filter"))
            rows.append(row)
        results[owner]=rows
    outside=outside_bad=0
    for y in range(H):
        for x in range(W):
            if any(x0-2<=x<=x1+2 and y0-2<=y<=y1+2 for x0,x1,y0,y1 in boxes):continue
            outside+=1;i=4*(y*W+x);outside_bad+=base[i:i+4]!=clear or full[i:i+4]!=clear
    print("ACTUAL_MIP128_EXTERIOR",outside,outside_bad,flush=True)
    assert outside>=W*H//2 and outside_bad==0 and all(r["bad"]==0 for v in results.values() for r in v)
    return dict(owners=results,outside=outside,outside_bad=outside_bad)

def run(exe,source,prior,pins):
    assert len(pins)==20 and all(len(h)==64 and all(c in "0123456789abcdef" for c in h) for h in pins)
    paths=[source/n for n in NAMES]+[source/"source/source-receipt.json",source/"actual-summary.json"]+[prior/n for n in NAMES]
    caps=CAPS+(MiB,MiB)+CAPS
    identities=[preflight(p,c) for p,c in zip(paths,caps,strict=True)];assert len({(x[1],x[2]) for x in identities})==20
    before=[stamp(p,c,i) for p,c,i in zip(paths,caps,identities,strict=True)];assert [x[0] for x in before]==pins
    out=Path(tempfile.mkdtemp(prefix="fate-generic-v2-native-mip128-minified-")).resolve()
    print("NATIVE_GENERIC_MIP128_MINIFIED_EVIDENCE",out,flush=True)
    (out/"input-before.json").write_bytes(canonical(dict(stamps=before,pins=pins)))
    try:
        def read(i):return pinned_bytes(paths[i],caps[i],identities[i],pins[i])
        sr,summary=strict(read(9)),strict(read(10))
        assert set(sr)=={"schema","source_sha256","plan_sha256","prior_geometry_witness_sha256","prior_source_map_sha256","source_png_sha256","width","height","native_verified","stageable","art_accepted"}
        assert set(summary)=={"schema","stage_receipt_sha256","cold_receipt_sha256","proof","actual_stock_only_image_packing_delta","prior_and_new_sources_unchanged","native_verified","minification_tested","stageable","art_accepted"}
        assert sr["schema"]==summary["schema"]==SCHEMA and sr["source_sha256"]==pins[0] and sr["plan_sha256"]==pins[1]==pins[12] and sr["width"]==sr["height"]==128
        assert sr["prior_geometry_witness_sha256"]=="bdf15a5d1f8966e86556c3a5114baaa7a57bb507a861e9872d3a9e37f5daf8bc"
        assert sr["prior_source_map_sha256"]=="6425e6912599ec22af132dd2833f4d9cb15d9e44680f8db93028758eab18ef51"
        assert summary["stage_receipt_sha256"]==pins[7] and summary["cold_receipt_sha256"]==pins[8] and summary["prior_and_new_sources_unchanged"] is True
        assert all(j[k] is False for j in (sr,summary) for k in ("native_verified","stageable","art_accepted")) and summary["minification_tested"] is False
        assert summary["proof"]==strict(read(7))["proof"]==strict(read(8))["proof"]
        owners,decoded=actual_stock(read(2),read(13),strict(read(5)),strict(read(16)),sr,summary)
        # New/old native actual closure verified independently by child.
        chosen=list(range(9))+list(range(11,20))
        args=[str(exe),*(x for i in chosen for x in (str(paths[i]),pins[i])),"--mip128-minified"]
        try:q=subprocess.run(args,capture_output=True,timeout=90)
        except subprocess.TimeoutExpired as e:
            (out/"stdout.raw").write_bytes(e.stdout or b"");(out/"stderr.log").write_bytes(e.stderr or b"")
            (out/"result.json").write_bytes(canonical(dict(timeout=True,pins=pins)));raise
        (out/"stdout.raw").write_bytes(q.stdout);(out/"stderr.log").write_bytes(q.stderr)
        (out/"result.json").write_bytes(canonical(dict(exit=q.returncode,pins=pins)))
        assert q.returncode==0,(q.returncode,q.stderr)
        leading,sep,raw=q.stdout.partition(MARK);base_size=4*128*128*4;full_size=4*CHAIN_BYTES;size=W*H*4
        assert sep and len(raw)==base_size+full_size+4*size,(leading,q.stderr,len(raw))
        stored_base=raw[:base_size];stored_full=raw[base_size:base_size+full_size]
        eb,baseline,ef,minified=(raw[base_size+full_size+i*size:base_size+full_size+(i+1)*size] for i in range(4))
        expected_base=b"".join(decoded);expected_full=b"".join(b"".join(chain(v)) for v in decoded)
        for name,blob in (("expected-base.rgba",expected_base),("expected-full.rgba-mips",expected_full),
            ("actual-base-storage.rgba",stored_base),("actual-full-storage.rgba-mips",stored_full),
            ("empty-base.rgba",eb),("base.rgba",baseline),("empty-full.rgba",ef),("minified.rgba",minified)):
            (out/name).write_bytes(blob)
        levels=[]
        for i,pixels in enumerate(decoded):
            off=i*CHAIN_BYTES
            for mip,level in enumerate(chain(pixels)):
                actual=stored_full[off:off+len(level)];off+=len(level)
                row=dict(image=i,mip=mip,bytes=len(level),expected_sha256=sha(level),actual_sha256=sha(actual),match=actual==level)
                levels.append(row);print("ACTUAL_MIP128_GPU_STORAGE",row,flush=True)
        assert stored_base==expected_base and len(levels)==32 and all(r["match"] for r in levels)
        assert stored_full==expected_full
        metrics=check(owners,eb,baseline,ef,minified)
    finally:
        try:final=[stamp(p,c) for p,c in zip(paths,caps,strict=True)]
        except Exception as e:
            (out/"input-after.json").write_bytes(canonical(dict(unchanged=False,error=str(e))));raise
        (out/"input-after.json").write_bytes(canonical(dict(stamps=final,unchanged=final==before)))
        assert final==before
    (out/"accepted.json").write_bytes(canonical(dict(pins=pins,levels=levels,metrics=metrics,actual_base_storage_sha256=sha(stored_base),
        actual_full_storage_sha256=sha(stored_full),baseline_sha256=sha(baseline),minified_sha256=sha(minified),renderer="Vulkan",
        scene_resolution=[W,H],samples=1,actual_minification_tested=True,
        scope="Exact separately saved opaque RGB8 same-geometry 128 fixture, known actual per-triangle trilinear counterfactuals; no general material/filter transfer/backend/art claim.",stageable=False,art_accepted=False)))
    print("ACTUAL_NATIVE_GENERIC_TEXTURED_MIP128_MINIFIED_OK 32 real GPU levels and independent fixed-camera minification",flush=True)

if __name__=="__main__":
    assert len(sys.argv)==24
    run(Path(sys.argv[1]).resolve(),Path(sys.argv[2]),Path(sys.argv[3]),sys.argv[4:])
