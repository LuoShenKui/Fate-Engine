"""Exact independently pinned actual saved/cold V2 technical source; no DCC.
Negative cases use only separate owned private copies and retain raw logs.
"""
import hashlib,json,os,shutil,stat,struct,subprocess,sys,tempfile
from pathlib import Path
MiB=1024*1024
NAMES=("source/artist-source.blend","source/plan.json","stage/character.glb","stage/source-witness.json","stage/source-map.json","stage/actual-export-map.json","stage/stage-receipt.json","cold/cold-receipt.json")
CAPS=(256*MiB,MiB,64*MiB,32*MiB,8*MiB,8*MiB,MiB,MiB)
def sha(b):return hashlib.sha256(b).hexdigest()
def canonical(x):return (json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False)+"\n").encode()
def fields(s,cap):
    assert stat.S_ISREG(s.st_mode) and s.st_uid==os.geteuid() and s.st_nlink==1 and not s.st_mode&0o022 and 0<s.st_size<=cap
    return s.st_mode,s.st_dev,s.st_ino,s.st_nlink,s.st_size,s.st_mtime_ns
def preflight(p,cap):
    assert p.is_absolute() and p.resolve()==p
    return fields(p.lstat(),cap)
def stamp(p,cap,expected=None):
    a=preflight(p,cap);assert expected is None or a==expected
    fd=os.open(p,os.O_RDONLY|os.O_NOFOLLOW)
    try:
        assert fields(os.fstat(fd),cap)==a;h=hashlib.sha256();n=0
        while b:=os.read(fd,65536):n+=len(b);assert n<=a[4];h.update(b)
        assert n==a[4] and fields(os.fstat(fd),cap)==a
    finally:os.close(fd)
    assert preflight(p,cap)==a
    return h.hexdigest(),*a
def run(exe,source,pins):
    assert len(pins)==8 and all(len(h)==64 and all(c in "0123456789abcdef" for c in h) for h in pins)
    genuine=[source/n for n in NAMES];ids=[preflight(p,c) for p,c in zip(genuine,CAPS,strict=True)]
    assert len({(x[1],x[2]) for x in ids})==8
    original=[stamp(p,c,i) for p,c,i in zip(genuine,CAPS,ids,strict=True)];assert [s[0] for s in original]==pins
    root=Path(tempfile.mkdtemp(prefix="fate-generic-v2-native-review-")).resolve();print("NATIVE_GENERIC_V2_EVIDENCE",root,flush=True)
    count=0
    def invoke(paths,hashes,success,why=None):
        nonlocal count
        count+=1;case=root/f"run-{count:03d}";case.mkdir(mode=0o700)
        args=[str(exe),*(x for p,h in zip(paths,hashes,strict=True) for x in (str(p),h))]
        try:q=subprocess.run(args,capture_output=True,timeout=60)
        except subprocess.TimeoutExpired as e:
            (case/"stdout.log").write_bytes(e.stdout or b"");(case/"stderr.log").write_bytes(e.stderr or b"")
            (case/"result.json").write_bytes(canonical(dict(timeout=True,expected_success=success,expected_error=why,pins=hashes)))
            raise
        (case/"stdout.log").write_bytes(q.stdout);(case/"stderr.log").write_bytes(q.stderr)
        (case/"result.json").write_bytes(canonical(dict(exit=q.returncode,expected_success=success,expected_error=why,pins=hashes)))
        if success:assert q.returncode==0 and b"owners=4 joints=5 nodes=10 skins=1 vertices=20 corners=24 groups=3" in q.stdout,(q.returncode,q.stdout,q.stderr)
        else:
            assert q.returncode==2,(q.returncode,q.stdout,q.stderr)
            if why:assert why.encode() in q.stderr,(why,q.stderr)
        return q.stdout.decode(errors="replace")
    print(invoke(genuine,pins,True),end="")
    # Every negative has its own exact private source/plan/stage/cold tree,
    # and keeps the changed inputs rather than restoring evidence.
    def clone(name):
        case=root/name;case.mkdir(mode=0o700);paths=[case/n for n in NAMES]
        for i,p in enumerate(paths):
            p.parent.mkdir(mode=0o700,parents=True,exist_ok=True);assert stamp(genuine[i],CAPS[i])==original[i]
            shutil.copyfile(genuine[i],p);p.chmod(0o600);assert stamp(p,CAPS[i])[0]==pins[i]
        return paths
    def change(paths,i,fn):
        j=json.loads(paths[i].read_bytes());fn(j);paths[i].write_bytes(canonical(j))
    def repin(paths):
        # Independent negative metadata links, so native actual geometry/map
        # must refuse even when all altered bytes have consistent new SHAs.
        h=[stamp(p,c)[0] for p,c in zip(paths,CAPS,strict=True)]
        def rec(j):
            for key,i in (("source_blend_sha256",0),("plan_sha256",1),("source_witness_sha256",3),("source_map_sha256",4),("actual_export_map_sha256",5)):j[key]=h[i]
            j["proof"].update(glb_sha256=h[2],witness_sha256=h[3],source_sha256=h[0])
        change(paths,6,rec);h[6]=sha(paths[6].read_bytes());change(paths,7,lambda j:(rec(j),j.update(stage_receipt_sha256=h[6])));h[7]=sha(paths[7].read_bytes());return h
    paths=clone("wrong-pin");bad=pins.copy();bad[2]="0"*64;invoke(paths,bad,False,"SHA")
    paths=clone("stale-source");b=paths[0].read_bytes();paths[0].write_bytes(bytes([b[0]^1])+b[1:]);invoke(paths,pins,False,"SHA")
    paths=clone("foreign-exclusive-plan");change(paths,1,lambda j:j["surfaces"][0]["allowed_bones"].append("left"));invoke(paths,repin(paths),False,"exclusive owner domain")
    paths=clone("incomplete-semantic-subtree");change(paths,1,lambda j:j["semantic_groups"][0].update(bones=["wing"]));change(paths,4,lambda j:j["semantic_groups"][0].update(bones=["wing"]));h4=sha(paths[4].read_bytes());change(paths,5,lambda j:j.update(source_map_sha256=h4));invoke(paths,repin(paths),False,"complete actual subtree")
    paths=clone("repinned-export-source-alias");change(paths,5,lambda j:j["surfaces"][0]["export_vertex_source_ids"].__setitem__(1,2));invoke(paths,repin(paths),False,"exported-index source map mismatch")
    paths=clone("repinned-export-witness-alias");change(paths,5,lambda j:j["surfaces"][0]["export_vertex_witness_indices"].__setitem__(1,1));invoke(paths,repin(paths),False,"exported-index source map mismatch")
    def raw_mutation(label,attribute,change_value,why):
        paths=clone(label);data=bytearray(paths[2].read_bytes());js=struct.unpack_from("<I",data,12)[0];d=json.loads(data[20:20+js])
        primitive=d["meshes"][0]["primitives"][0]
        ai=d["skins"][0]["inverseBindMatrices"] if attribute=="IBM" else primitive["attributes"][attribute]
        a=d["accessors"][ai];v=d["bufferViews"][a["bufferView"]];offset=28+js+v.get("byteOffset",0)+a.get("byteOffset",0)
        change_value(data,offset,a);paths[2].write_bytes(data);change(paths,5,lambda j:j.update(glb_sha256=sha(data)))
        invoke(paths,repin(paths),False,why)
    # The old native loader deliberately accepts modest weight error and
    # normalizes. This stricter independent review must refuse raw .99
    # before any positive owner receipt, even with repinned closure.
    raw_mutation("repinned-raw-weight-sum","WEIGHTS_0",lambda b,o,a:struct.pack_into("<f",b,o,.99),"Raw normalized")
    raw_mutation("repinned-raw-uv","TEXCOORD_0",lambda b,o,a:struct.pack_into("<f",b,o,.125),"oriented raw source triangle")
    raw_mutation("repinned-raw-IBM","IBM",lambda b,o,a:struct.pack_into("<f",b,o+12*4,.125),"inverse bind equals identity")
    paths=clone("repinned-cold-authority");change(paths,7,lambda j:j.update(native_verified=True));h=pins.copy();h[7]=sha(paths[7].read_bytes());invoke(paths,h,False,"authority/measurement flag")
    paths=clone("repinned-foreign-cold-stage");change(paths,7,lambda j:j.update(stage_receipt_sha256="0"*64));h=pins.copy();h[7]=sha(paths[7].read_bytes());invoke(paths,h,False,"cold review stage/proof pin")
    paths=clone("same-byte-hardlink");alias=paths[0].with_name("alias.blend");alias.hardlink_to(paths[0]);invoke(paths,pins,False,"single-link")
    paths=clone("group-writable");paths[0].chmod(0o666);invoke(paths,pins,False,"owner-local")
    assert [stamp(p,c) for p,c in zip(genuine,CAPS,strict=True)]==original
    print(invoke(genuine,pins,True),end="")
    assert [stamp(p,c) for p,c in zip(genuine,CAPS,strict=True)]==original
    print("ACTUAL_GENERIC_V2_NATIVE_REVIEW_CONTEXT 13 negatives; no DCC pose or admission")
if __name__=="__main__":
    assert len(sys.argv)==11;run(Path(sys.argv[1]).resolve(),Path(sys.argv[2]),sys.argv[3:])
