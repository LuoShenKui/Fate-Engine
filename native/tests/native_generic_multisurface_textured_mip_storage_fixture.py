"""Actual original four-owner opaque full mip chain STORAGE only.
Independent PNG decode and recursive sRGB/linear area average.
Same real magnified native raster for binding consistency, no minification
or trilinear/transfer-order sampling claim, no art/production.
"""
import json,math,subprocess,sys,tempfile
from pathlib import Path
from native_generic_multisurface_review_fixture import preflight,stamp,sha,canonical
from native_generic_multisurface_textured_review_fixture import NAMES,CAPS
from native_generic_multisurface_textured_raster_fixture import W,H,pinned_bytes,stock,check

MARK=b"\nNATIVE_GENERIC_TEXTURED_MIP_STORAGE_V1 Vulkan RGBA8 sRGB 4/2/1\n"

def to_linear(n):
    f=n/255
    return f/12.92 if f<=.04045 else ((f+.055)/1.055)**2.4

def to_srgb(f):
    assert 0<=f<=1
    v=12.92*f if f<=.0031308 else 1.055*f**(1/2.4)-.055
    return min(255,max(0,math.floor(255*v+.5)))

def levels(original):
    # Independent fixed 4x4 opaque RGB source: each 2x reduction averages
    # four decoded linear-light samples and quantizes back to sRGB, then
    # level two reduces the recorded/quantized level one, not the base.
    assert len(original)==64 and original[3::4]==bytes([255])*16
    chain=bytearray(original);prior=original
    for side in (4,2):
        result=bytearray()
        for y in range(side//2):
            for x in range(side//2):
                taps=[4*((2*y+dy)*side+2*x+dx) for dy in (0,1) for dx in (0,1)]
                result.extend(to_srgb(sum(to_linear(prior[i+c]) for i in taps)/4) for c in range(3))
                result.append(255)
        chain.extend(result);prior=bytes(result)
    assert len(chain)==84
    return bytes(chain)

def run(exe,source,pins):
    assert len(pins)==9 and all(len(h)==64 and all(c in "0123456789abcdef" for c in h) for h in pins)
    paths=[source/n for n in NAMES];identities=[preflight(p,c) for p,c in zip(paths,CAPS,strict=True)]
    assert len({(x[1],x[2]) for x in identities})==9
    before=[stamp(p,c,i) for p,c,i in zip(paths,CAPS,identities,strict=True)]
    assert [x[0] for x in before]==pins
    out=Path(tempfile.mkdtemp(prefix="fate-generic-v2-native-opaque-mip-storage-")).resolve()
    print("NATIVE_GENERIC_TEXTURED_MIP_STORAGE_EVIDENCE",out,flush=True)
    (out/"input-before.json").write_bytes(canonical(dict(stamps=before,pins=pins)))
    try:
        def read(i):return pinned_bytes(paths[i],CAPS[i],identities[i],pins[i])
        owners,decoded=stock(read(2),json.loads(read(5)))
        expected=b"".join(levels(decoded[64*i:64*(i+1)]) for i in range(4))
        assert len(expected)==336 and len({expected[84*i+80:84*i+84] for i in range(4)})==4
        args=[str(exe),*(x for p,h in zip(paths,pins,strict=True) for x in (str(p),h)),"--opaque-mip-storage"]
        try:q=subprocess.run(args,capture_output=True,timeout=90)
        except subprocess.TimeoutExpired as e:
            (out/"stdout.raw").write_bytes(e.stdout or b"");(out/"stderr.log").write_bytes(e.stderr or b"")
            (out/"result.json").write_bytes(canonical(dict(timeout=True,pins=pins)));raise
        (out/"stdout.raw").write_bytes(q.stdout);(out/"stderr.log").write_bytes(q.stderr)
        (out/"result.json").write_bytes(canonical(dict(exit=q.returncode,pins=pins)))
        assert q.returncode==0,(q.returncode,q.stderr)
        leading,sep,raw=q.stdout.partition(MARK);size=W*H*4
        assert sep and len(raw)==672+2*size,(leading,q.stderr,len(raw))
        uploaded=raw[:336];stored=raw[336:672];empty=raw[672:672+size];raster=raw[672+size:]
        for name,blob in (("expected.rgba-mips",expected),("actual-uploaded.rgba-mips",uploaded),
                          ("actual-gpu-stored.rgba-mips",stored),("empty.rgba",empty),("magnified.rgba",raster)):
            (out/name).write_bytes(blob)
        # Per-level, per-owner independent exact CPU and actual GPU storage
        # receipts. The actual GPU bytes are copies of the resident native
        # source mip levels; exact transfer storage is not filtered sampling.
        rows=[]
        for i in range(4):
            for level,start,count in ((0,0,64),(1,64,16),(2,80,4)):
                a=84*i+start;b=a+count
                cpu=uploaded[a:b]==expected[a:b];gpu=stored[a:b]==expected[a:b]
                row=dict(image_index=i,mip=level,bytes=count,cpu_match=cpu,gpu_match=gpu,
                         expected_sha256=sha(expected[a:b]),upload_sha256=sha(uploaded[a:b]),stored_sha256=sha(stored[a:b]))
                rows.append(row);print("ACTUAL_OPAQUE_MIP_STORAGE",row,flush=True)
        assert len(rows)==12 and all(r["cpu_match"] and r["gpu_match"] for r in rows)
        # Existing original magnified texture+UV/pigment oracle remains
        # strict, even with new full-chain resident textures. This does
        # not establish how actual minification chooses or blends levels.
        metrics=check(owners,empty,raster)
    finally:
        try:final=[stamp(p,c) for p,c in zip(paths,CAPS,strict=True)]
        except Exception as e:
            (out/"input-after.json").write_bytes(canonical(dict(unchanged=False,error=str(e))));raise
        (out/"input-after.json").write_bytes(canonical(dict(stamps=final,unchanged=final==before)))
        assert final==before
    (out/"accepted.json").write_bytes(canonical(dict(pins=pins,levels=rows,metrics=metrics,
        original_decoded_sha256=sha(decoded),expected_chain_sha256=sha(expected),actual_uploaded_sha256=sha(uploaded),
        actual_stored_sha256=sha(stored),empty_sha256=sha(empty),magnified_sha256=sha(raster),
        renderer="Vulkan",format="RGBA8 SRGB",full_storage_bytes=336,actual_minification_tested=False,
        actual_trilinear_tested=False,actual_transfer_order_causality=False,stageable=False,art_accepted=False)))
    print("ACTUAL_NATIVE_GENERIC_TEXTURED_MIP_STORAGE_OK 4 owners 12 levels exact upload/GPU storage, magnified base consistency only",flush=True)

if __name__=="__main__":
    assert len(sys.argv)==12
    run(Path(sys.argv[1]).resolve(),Path(sys.argv[2]),sys.argv[3:])
