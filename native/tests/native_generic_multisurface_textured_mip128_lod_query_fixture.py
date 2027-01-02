"""Separate diagnostic for the retained failed ideal mip128 observation.

Actual Q12 query values are not fitted to colors. The original strict
fixture and all production shaders stay unchanged. A positive diagnostic
does not accept the ideal formula or modify its two-LSB requirement.
"""
from native_generic_multisurface_textured_mip128_minified_fixture import *

MARK=b"\nNATIVE_GENERIC_TEXTURED_MIP128_LOD_QUERY_V1 Vulkan RGBA8 Q12\n"

def check_query(owners,empty0,base,empty1,full,query):
    assert empty0==empty1;clear=empty0[:4]
    assert clear[3]==255 and empty0==clear*(W*H)
    boxes=[];results={};seen=set();ideal_failed=0
    def error(a,b):return max(abs(a[k]-b[k]) for k in range(3))
    for owner,pos,uv,ix,colors in owners:
        projected=[project(v) for v in pos]
        xs=[v[0] for v in projected];ys=[v[1] for v in projected]
        lo,hi=math.floor(min(xs)),math.ceil(max(xs));top,bottom=math.floor(min(ys)),math.ceil(max(ys))
        assert 2<=lo<hi<=W-2 and 2<=top<bottom<=H-2 and hi-lo>=40 and bottom-top>=40
        assert all(hi+2<x0 or lo-2>x1 or bottom+2<y0 or top-2>y1 for x0,x1,y0,y1 in boxes);boxes.append((lo,hi,top,bottom))
        mips=chain(colors);wrong_mips=chain(colors,wrong_encoded=True);rows=[]
        for q in (0,3):
            inds=ix[q:q+3];tri=tuple(projected[k] for k in inds);tuv=tuple(uv[k] for k in inds)
            lod,dx,dy=lod_for_triangle(tri,tuv)
            assert abs(lod-(1.244375 if q==0 else 1.405339))<.00002
            support=bad=base_error=ideal_error=measured_error=ideal_bad=0
            selected=[];unclamped=[]
            counter={k:0 for k in ("base_only","nearest_mip","nearest_texel","encoded_average","encoded_filter")}
            for y in range(top,bottom):
                for x in range(lo,hi):
                    w=barycentric(*tri,x+.5,y+.5)
                    if min(w)<.08:continue
                    u,v=(sum(w[k]*tuv[k][d] for k in range(3)) for d in (0,1))
                    i=y*W+x;assert i not in seen;seen.add(i);at=4*i
                    a=tuple(base[at:at+4]);b=tuple(full[at:at+4]);r,g,h,j=query[at:at+4]
                    # RG contains actual selected fractional mip; BA
                    # contains actual unclamped lambda. No color fit.
                    actual=(r*256+g)/4096;raw=(h*256+j)/4096
                    selected.append(actual);unclamped.append(raw)
                    # Diagnostic sanity, not an asserted Vulkan error
                    # guarantee. Constant-depth planar triangles should
                    # have nearby interior derivatives and distinct LOD.
                    assert 1<actual<2 and 1<raw<2
                    assert abs(actual-lod)<=.125 and abs(raw-lod)<=.125 and abs(actual-raw)<=.125
                    expected_base=quant(level_rgb(mips,0,u,v));ideal=trilinear(mips,lod,u,v)
                    measured=trilinear(mips,actual,u,v)
                    e0=error(a,expected_base);ei=error(b,ideal);em=error(b,measured)
                    base_error=max(base_error,e0);ideal_error=max(ideal_error,ei);measured_error=max(measured_error,em)
                    ideal_bad+=ei>2
                    bad+=e0>2 or em>2 or a[3]!=255 or b[3]!=255 or bytes(a)==clear or bytes(b)==clear
                    alternatives=dict(base_only=expected_base,nearest_mip=quant(level_rgb(mips,math.floor(actual+.5),u,v)),
                        nearest_texel=trilinear(mips,actual,u,v,point=True),encoded_average=trilinear(wrong_mips,actual,u,v),
                        encoded_filter=trilinear(mips,actual,u,v,encoded_first=True))
                    for key,alt in alternatives.items():
                        if error(measured,alt)>4:
                            counter[key]+=1;bad+=error(b,alt)<=2
                            if key=="base_only":bad+=a==b
                    support+=1
            assert selected and unclamped
            row=dict(triangle=q//3,ideal_lod=lod,texel_dx=dx,texel_dy=dy,support=support,
                selected_range=[min(selected),max(selected)],unclamped_range=[min(unclamped),max(unclamped)],
                max_base_lsb=base_error,max_ideal_lsb=ideal_error,ideal_rgb_bad=ideal_bad,
                max_measured_lsb=measured_error,bad=bad,counter=counter)
            print("ACTUAL_MIP128_QUERY_TRIANGLE",owner,row,flush=True)
            assert support>=16 and all(v>=16 for v in counter.values())
            assert max(selected)-min(selected)<=1/64 and max(unclamped)-min(unclamped)<=1/64
            rows.append(row);ideal_failed+=ideal_bad
        assert rows[1]["selected_range"][0]-rows[0]["selected_range"][1]>=.1
        assert rows[1]["unclamped_range"][0]-rows[0]["unclamped_range"][1]>=.1
        results[owner]=rows
    outside=outside_bad=0
    for y in range(H):
        for x in range(W):
            if any(x0-2<=x<=x1+2 and y0-2<=y<=y1+2 for x0,x1,y0,y1 in boxes):continue
            outside+=1;i=4*(y*W+x)
            outside_bad+=base[i:i+4]!=clear or full[i:i+4]!=clear or query[i:i+4]!=clear
    print("ACTUAL_MIP128_QUERY_EXTERIOR",outside,outside_bad,"ideal_rgb_failed",ideal_failed,flush=True)
    assert outside>=W*H//2 and outside_bad==0
    assert ideal_failed>0 and all(r["bad"]==0 for v in results.values() for r in v)
    return dict(owners=results,outside=outside,outside_bad=outside_bad,ideal_rgb_failed=ideal_failed)

def run(exe,source,prior,pins):
    assert len(pins)==20 and all(len(h)==64 and all(c in "0123456789abcdef" for c in h) for h in pins)
    paths=[source/n for n in NAMES]+[source/"source/source-receipt.json",source/"actual-summary.json"]+[prior/n for n in NAMES]
    caps=CAPS+(MiB,MiB)+CAPS
    identities=[preflight(p,c) for p,c in zip(paths,caps,strict=True)];assert len({(x[1],x[2]) for x in identities})==20
    before=[stamp(p,c,i) for p,c,i in zip(paths,caps,identities,strict=True)];assert [x[0] for x in before]==pins
    out=Path(tempfile.mkdtemp(prefix="fate-generic-v2-native-mip128-lod-query-")).resolve()
    print("NATIVE_GENERIC_MIP128_LOD_QUERY_EVIDENCE",out,flush=True)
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
        args=[str(exe),*(x for i in chosen for x in (str(paths[i]),pins[i])),"--mip128-lod-query"]
        try:q=subprocess.run(args,capture_output=True,timeout=90)
        except subprocess.TimeoutExpired as e:
            (out/"stdout.raw").write_bytes(e.stdout or b"");(out/"stderr.log").write_bytes(e.stderr or b"")
            (out/"result.json").write_bytes(canonical(dict(timeout=True,pins=pins)));raise
        (out/"stdout.raw").write_bytes(q.stdout);(out/"stderr.log").write_bytes(q.stderr)
        (out/"result.json").write_bytes(canonical(dict(exit=q.returncode,pins=pins)))
        assert q.returncode==0,(q.returncode,q.stderr)
        leading,sep,raw=q.stdout.partition(MARK);base_size=4*128*128*4;full_size=4*CHAIN_BYTES;size=W*H*4
        assert sep and len(raw)==base_size+full_size+5*size,(leading,q.stderr,len(raw))
        stored_base=raw[:base_size];stored_full=raw[base_size:base_size+full_size]
        eb,baseline,ef,minified,query=(raw[base_size+full_size+i*size:base_size+full_size+(i+1)*size] for i in range(5))
        expected_base=b"".join(decoded);expected_full=b"".join(b"".join(chain(v)) for v in decoded)
        for name,blob in (("expected-base.rgba",expected_base),("expected-full.rgba-mips",expected_full),
            ("actual-base-storage.rgba",stored_base),("actual-full-storage.rgba-mips",stored_full),
            ("empty-base.rgba",eb),("base.rgba",baseline),("empty-full.rgba",ef),("minified.rgba",minified),("lod-query.rgba",query)):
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
        # Require the ordinary color pass to reproduce the actual historical
        # ideal-oracle failure exactly, before interpreting any query.
        assert [sha(x) for x in (eb,baseline,ef,minified,stored_full)]==[
            "7e0c5c204206524325e4056b08df296c65ff9aac7764b7218db9f6e55221f367",
            "5fde55e8b66ab061d56023f1d222078fff1fb69c61445603f28c162fc225257e",
            "7e0c5c204206524325e4056b08df296c65ff9aac7764b7218db9f6e55221f367",
            "3f45090534e4d05d4136f1e0ad0ed76b328b6f00b295b84a340e95821e96a6be",
            "42732c88449ee669c2c5150a9b3205d8f833b2c7861ee70541a50f4942d01d38"]
        metrics=check_query(owners,eb,baseline,ef,minified,query)
    finally:
        try:final=[stamp(p,c) for p,c in zip(paths,caps,strict=True)]
        except Exception as e:
            (out/"input-after.json").write_bytes(canonical(dict(unchanged=False,error=str(e))));raise
        (out/"input-after.json").write_bytes(canonical(dict(stamps=final,unchanged=final==before)))
        assert final==before
    (out/"diagnostic.json").write_bytes(canonical(dict(pins=pins,levels=levels,metrics=metrics,actual_base_storage_sha256=sha(stored_base),
        actual_full_storage_sha256=sha(stored_full),baseline_sha256=sha(baseline),minified_sha256=sha(minified),renderer="Vulkan",
        scene_resolution=[W,H],samples=1,backend_query_reconstruction_verified=True,ideal_minification_accepted=False,query_sha256=sha(query),
        scope="Exact replay of historical ideal failure, private backend ImageQueryLod measurement and independent measured-LOD color reconstruction; not ideal or portable sampling acceptance.",stageable=False,art_accepted=False)))
    print("ACTUAL_NATIVE_GENERIC_TEXTURED_MIP128_LOD_QUERY_DIAGNOSTIC_OK historical ideal failure unchanged",flush=True)

if __name__=="__main__":
    assert len(sys.argv)==24
    run(Path(sys.argv[1]).resolve(),Path(sys.argv[2]),Path(sys.argv[3]),sys.argv[4:])
