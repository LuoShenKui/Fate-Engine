"""Same actual textured DCC pose -> real shared native neutral/pose/reset raster.
Independent original stock, raw source ID and recorded DCC pose positions.
No runtime pose authority, mip fidelity, human character or art claim.
"""
import json,math,subprocess,sys,tempfile
from pathlib import Path
from native_generic_multisurface_review_fixture import preflight,stamp,sha,canonical
from native_generic_multisurface_textured_review_fixture import NAMES,CAPS
from native_generic_multisurface_textured_pose_review_fixture import POSE_NAMES,POSE_CAPS
from native_generic_multisurface_textured_raster_fixture import W,H,pinned_bytes,stock,project,barycentric,sample,check

MARK=b"\nNATIVE_GENERIC_TEXTURED_POSE_RASTER_V1 Vulkan RGBA8 linear 1280x720 mip0 retained-resources\n"

def pose_owners(owners,witness,source_map,export_map,payload):
    """Independently relate the raw oriented stock indices back to the
    actual source seam IDs and actual measured DCC state, not to native
    posed matrix values or actual GPU pixels."""
    def rows(d):
        out={r["id"]:r for r in d["surfaces"]};assert len(out)==len(d["surfaces"])==4
        return out
    measured=rows(witness);raws=rows(source_map);exports=rows(export_map)
    posed=[];role_ids={r[0] for r in owners};assert role_ids==set(measured)==set(raws)==set(exports)
    for state in ("neutral","posed","restored_neutral"):
        assert set(payload[state]["positions_by_surface"])==role_ids
    for owner,pos,uv,ix,colors in owners:
        we,sm,em=measured[owner],raws[owner],exports[owner]
        ids=em["export_vertex_source_ids"];wi=em["export_vertex_witness_indices"]
        seam=sm["seam_vertex_source_ids"];assert len(ids)==len(wi)==len(pos)==5 and sm["raw_vertex_count"]==4
        assert set(ids)==set(range(4)) and set(wi)==set(range(5)) and len(seam)==len(we["vertices"])==5
        assert all(ids[k]==seam[wi[k]] for k in range(5))
        assert [wi[k] for k in ix]==[v for tri in we["triangles"] for v in tri]
        n,p,r=(payload[state]["positions_by_surface"][owner] for state in ("neutral","posed","restored_neutral"))
        assert len(n)==len(p)==len(r)==4 and n==r
        assert all(len(v)==3 and all(math.isfinite(x) for x in v) for v in n+p+r)
        for k,v in enumerate(pos):
            w=we["vertices"][wi[k]]
            assert math.dist(v,w["position"])<=2e-6 and math.dist(v,n[ids[k]])<=2e-6
            # Measured source witness already records the actual converted
            # glTF UV convention. Preserve it; no second flip and no new
            # posed UV inference from images.
            assert math.dist(uv[k],w["uv"])<=2e-6
        if owner=="owner:RightEye":assert n==p
        else:assert any(math.dist(a,b)>.02 for a,b in zip(n,p,strict=True))
        posed.append((owner,[p[k] for k in ids],uv,ix,colors))
    return posed

def triangles(owners):
    all_tris={}
    for owner,pos,uv,ix,colors in owners:
        proj=[project(p) for p in pos]
        # The fixed genuine source pose is essentially planar, although the
        # independent barycentric oracle still uses each actual depth.
        assert all(abs(v[2])<1e-6 for v in pos)
        all_tris[owner]=[(tuple(proj[k] for k in ix[q:q+3]),tuple(uv[k] for k in ix[q:q+3]),colors) for q in (0,3)]
    return all_tris

def box(tris):
    p=[point for tri,_,_ in tris for point in tri];x=[v[0] for v in p];y=[v[1] for v in p]
    return math.floor(min(x)),math.ceil(max(x)),math.floor(min(y)),math.ceil(max(y))

def known_sample(tri,uv,colors,x,y):
    w=barycentric(*tri,x+.5,y+.5)
    if min(w)<.08:return None
    z=[a/v[2] for a,v in zip(w,tri,strict=True)];den=sum(z)
    u,v=(sum(z[k]*uv[k][d] for k in range(3))/den for d in range(2))
    return sample(colors,u,v)

def disjoint_support(before,after,clear,neutral_raster,posed_raster):
    """Causal old-only/new-only projected support independent of actual
    raster. Eroded own triangle samples and strict exterior of every other
    actual projected triangle in the opposite frame; same fixed camera."""
    def outside(all_tris,x,y):
        return all(min(barycentric(*v,x+.5,y+.5))<=-.045 for ts in all_tris.values() for v,_,_ in ts)
    def evaluate(own,opposite,own_raw,opposite_raw,owner):
        l,h,t,b=box(own[owner]);count=bad=maxerr=0;seen=set()
        for tri,uv,colors in own[owner]:
            for y in range(t,b):
                for x in range(l,h):
                    c=known_sample(tri,uv,colors,x,y)
                    if c is None or not outside(opposite,x,y):continue
                    i=y*W+x;assert i not in seen;seen.add(i)
                    a=own_raw[4*i:4*i+4];z=opposite_raw[4*i:4*i+4]
                    error=max(abs(a[k]-c[k]) for k in range(3));maxerr=max(maxerr,error)
                    bad+=error>2 or a[3]!=255 or a==clear or z!=clear;count+=1
        return dict(count=count,bad=bad,max_rgb_lsb=maxerr)
    metrics={}
    assert box(before["owner:RightEye"])==box(after["owner:RightEye"])
    # Full protected source rectangle including conservative boundary margin,
    # not a selected set of similar colors or just the protected bone matrix.
    l,h,t,b=box(before["owner:RightEye"]);protected=protected_bad=protected_visible=0
    for y in range(t-2,b+3):
        for x in range(l-2,h+3):
            i=4*(y*W+x);a=neutral_raster[i:i+4];z=posed_raster[i:i+4]
            protected+=1;protected_bad+=a!=z;protected_visible+=a!=clear
    print("ACTUAL_TEXTURED_POSE_PROTECTED_RIGHT",protected,protected_visible,protected_bad,flush=True)
    assert protected_visible>=16 and protected_bad==0
    metrics["protected_right"]=dict(compared=protected,visible=protected_visible,bad=protected_bad)
    for owner in ("owner:Skin","owner:LeftEye","owner:Wing"):
        old=evaluate(before,after,neutral_raster,posed_raster,owner)
        new=evaluate(after,before,posed_raster,neutral_raster,owner)
        print("ACTUAL_TEXTURED_POSE_DISJOINT",owner,"old_only",old,"new_only",new,flush=True)
        assert old["bad"]==new["bad"]==0
        # Read-only projection preflight of the exact genuine pose showed
        # both disjoint directions are available for all three moved owners.
        assert old["count"]>=16 and new["count"]>=16
        metrics[owner]=dict(old_only=old,new_only=new)
    return metrics

def run(exe,source,pose_root,pins):
    assert len(pins)==12 and all(len(h)==64 and all(c in "0123456789abcdef" for c in h) for h in pins)
    paths=[source/n for n in NAMES]+[pose_root/n for n in POSE_NAMES];caps=CAPS+POSE_CAPS
    identities=[preflight(p,c) for p,c in zip(paths,caps,strict=True)]
    assert len({(x[1],x[2]) for x in identities})==12
    before=[stamp(p,c,i) for p,c,i in zip(paths,caps,identities,strict=True)]
    assert [x[0] for x in before]==pins
    out=Path(tempfile.mkdtemp(prefix="fate-generic-v2-native-textured-pose-raster-")).resolve()
    print("NATIVE_GENERIC_TEXTURED_POSE_RASTER_EVIDENCE",out,flush=True)
    (out/"input-before.json").write_bytes(canonical(dict(stamps=before,pins=pins)))
    try:
        def read(i):return pinned_bytes(paths[i],caps[i],identities[i],pins[i])
        owners,expected=stock(read(2),json.loads(read(5)))
        payload=json.loads(read(10));spec=json.loads(read(9));receipt=json.loads(read(11))
        assert payload["pose_spec_sha256"]==pins[9] and receipt["evaluated_pose_sha256"]==pins[10]
        for key,i in (("source_sha256",0),("plan_sha256",1),("glb_sha256",2),("source_witness_sha256",3),
                      ("source_map_sha256",4),("pigment_witness_sha256",5),("actual_export_map_sha256",6),
                      ("stage_receipt_sha256",7),("cold_receipt_sha256",8)):
            assert all(j[key]==pins[i] for j in (spec,payload,receipt))
        powners=pose_owners(owners,json.loads(read(3)),json.loads(read(4)),json.loads(read(6)),payload)
        ntris,ptris=triangles(owners),triangles(powners)
        args=[str(exe),*(x for p,h in zip(paths,pins,strict=True) for x in (str(p),h))]
        try:q=subprocess.run(args,capture_output=True,timeout=90)
        except subprocess.TimeoutExpired as e:
            (out/"stdout.raw").write_bytes(e.stdout or b"");(out/"stderr.log").write_bytes(e.stderr or b"")
            (out/"result.json").write_bytes(canonical(dict(timeout=True,pins=pins)));raise
        (out/"stdout.raw").write_bytes(q.stdout);(out/"stderr.log").write_bytes(q.stderr)
        (out/"result.json").write_bytes(canonical(dict(exit=q.returncode,pins=pins)))
        assert q.returncode==0,(q.returncode,q.stderr)
        leading,sep,raw=q.stdout.partition(MARK);size=W*H*4
        assert sep and len(raw)==256+4*size,(leading,q.stderr,len(raw))
        decoded=raw[:256];empty,neutral,posed,restored=(raw[256+i*size:256+(i+1)*size] for i in range(4))
        for name,blob in (("actual-decoded.rgba",decoded),("empty.rgba",empty),("neutral.rgba",neutral),
                          ("posed.rgba",posed),("restored.rgba",restored)):(out/name).write_bytes(blob)
        assert decoded==expected,"actual shared decoder exact original PNG rows"
        # Same original neutral test and tolerance; now actual same-resident
        # native pose and reset, independently measured projection per pose.
        print("ACTUAL_TEXTURED_POSE_STATE neutral",flush=True);nm=check(owners,empty,neutral)
        print("ACTUAL_TEXTURED_POSE_STATE posed",flush=True);pm=check(powners,empty,posed)
        assert restored==neutral,"actual full raster exact restoration"
        assert posed!=neutral
        changed=disjoint_support(ntris,ptris,empty[:4],neutral,posed)
    finally:
        # Preserve actual raw/nonzero/timeout/oracle failure diagnostics, but
        # independently verify all originals on every path. Never publish
        # accepted metrics before this final custody check passes.
        try:
            final=[stamp(p,c) for p,c in zip(paths,caps,strict=True)]
        except Exception as e:
            (out/"input-after.json").write_bytes(canonical(dict(unchanged=False,error=str(e))))
            raise
        (out/"input-after.json").write_bytes(canonical(dict(stamps=final,unchanged=final==before)))
        assert final==before
    (out/"accepted.json").write_bytes(canonical(dict(pins=pins,neutral=nm,posed=pm,changed=changed,
         decoded_sha256=sha(decoded),empty_sha256=sha(empty),neutral_sha256=sha(neutral),
         posed_sha256=sha(posed),restored_sha256=sha(restored),restored_exact=True,
         retained_resources=True,renderer="Vulkan",width=W,height=H,samples=1,base_level_only=True,
         scope="Same exact textured source static pose, actual SRGB/linear repeat configuration, <=2 LSB raster consistency. No mip or transfer-order causality, gameplay, artist or production admission.",stageable=False,art_accepted=False)))
    print("ACTUAL_NATIVE_GENERIC_TEXTURED_POSE_RASTER_OK exact same source, original neutral/real posed/fully restored native raster",flush=True)

if __name__=="__main__":
    assert len(sys.argv)==16
    run(Path(sys.argv[1]).resolve(),Path(sys.argv[2]),Path(sys.argv[3]),sys.argv[4:])
