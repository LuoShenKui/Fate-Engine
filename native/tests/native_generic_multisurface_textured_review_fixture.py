"""Actual saved/cold textured stock closure; all malformed cases isolated.
No Blender execution, image decoding, renderer, signing or production.
"""
import json,os,struct,shutil,subprocess,sys,tempfile
from pathlib import Path
from native_generic_multisurface_review_fixture import MiB,preflight,stamp,sha,canonical,fields
NAMES=("source/textured-source.blend","source/plan.json","stage/character.glb","stage/source-witness.json","stage/source-map.json","stage/pigment-witness.json","stage/actual-export-map.json","stage/stage-receipt.json","cold/cold-receipt.json")
CAPS=(256*MiB,MiB,64*MiB,32*MiB,8*MiB,MiB,8*MiB,MiB,MiB)
def run(exe,source,pins):
    assert len(pins)==9 and all(len(h)==64 and all(c in "0123456789abcdef" for c in h) for h in pins)
    genuine=[source/n for n in NAMES];ids=[preflight(p,c) for p,c in zip(genuine,CAPS,strict=True)]
    assert len({(x[1],x[2]) for x in ids})==9
    original=[stamp(p,c,i) for p,c,i in zip(genuine,CAPS,ids,strict=True)];assert [s[0] for s in original]==pins
    # Read the independently pinned expected rows from the same bounded
    # owner-local inode, not an unbounded pathname read after preflight.
    p,cap,a=genuine[7],CAPS[7],ids[7]
    fd=os.open(p,os.O_RDONLY|os.O_NOFOLLOW)
    try:
        assert fields(os.fstat(fd),cap)==a
        data=bytearray()
        while chunk:=os.read(fd,min(65536,a[4]+1-len(data))):
            data.extend(chunk);assert len(data)<=a[4]
        assert len(data)==a[4] and fields(os.fstat(fd),cap)==a
    finally:os.close(fd)
    assert preflight(p,cap)==a and sha(data)==pins[7]
    expected=json.loads(data)["proof"]["actual_texture_owners"]
    assert len(expected)==4 and sum(r["size_bytes"] for r in expected)==437
    root=Path(tempfile.mkdtemp(prefix="fate-generic-v2-native-textured-review-")).resolve();print("NATIVE_GENERIC_TEXTURED_V2_EVIDENCE",root,flush=True)
    count=0
    def invoke(paths,hashes,success,why=None,old=False):
        nonlocal count
        count+=1;case=root/f"run-{count:03d}";case.mkdir(mode=0o700)
        args=[str(exe),*(x for p,h in zip(paths,hashes,strict=True) for x in (str(p),h))]+(["neutral-refusal"] if old else [])
        try:q=subprocess.run(args,capture_output=True,timeout=60)
        except subprocess.TimeoutExpired as e:
            (case/"stdout.log").write_bytes(e.stdout or b"");(case/"stderr.log").write_bytes(e.stderr or b"")
            (case/"result.json").write_bytes(canonical(dict(timeout=True,expected_success=success,expected_error=why,pins=hashes,old_neutral=old)));raise
        (case/"stdout.log").write_bytes(q.stdout);(case/"stderr.log").write_bytes(q.stderr);(case/"result.json").write_bytes(canonical(dict(exit=q.returncode,expected_success=success,expected_error=why,pins=hashes,old_neutral=old)))
        if old:assert q.returncode==0 and b"ACTUAL_OLD_NEUTRAL_TEXTURE_PROFILE_REFUSED" in q.stdout,(q.returncode,q.stdout,q.stderr)
        elif success:
            assert q.returncode==0 and b"owners=4 joints=5 nodes=10 skins=1 images=4 textures=4 encoded_bytes=437 native_png_pixels_decoded=false" in q.stdout,(q.returncode,q.stdout,q.stderr)
            for r in expected:
                marker=f'owner={r["id"]} material={r["material"]} image={r["image"]} view={r["buffer_view"]} bytes={r["size_bytes"]} png={r["png_sha256"]} texture={r["texture_index"]} image_index={r["image_index"]} sampler=0 wrap=10497/10497 filter=9729/9987 dimensions=4x4'
                assert marker.encode() in q.stdout,(marker,q.stdout)
        else:
            assert q.returncode==2,(q.returncode,q.stdout,q.stderr)
            if why:assert why.encode() in q.stderr,(why,q.stderr)
        return q.stdout.decode(errors="replace")
    print(invoke(genuine,pins,True),end="")
    def clone(name,omit_pigment=False):
        case=root/name;case.mkdir(mode=0o700);paths=[case/n for n in NAMES]
        for i,p in enumerate(paths):
            p.parent.mkdir(mode=0o700,parents=True,exist_ok=True);assert stamp(genuine[i],CAPS[i])==original[i]
            if omit_pigment and i==5:continue
            shutil.copyfile(genuine[i],p);p.chmod(0o600);assert stamp(p,CAPS[i])[0]==pins[i]
        return paths
    def change(paths,i,fn):
        j=json.loads(paths[i].read_bytes());fn(j);paths[i].write_bytes(canonical(j))
    def repin(paths):
        h=[stamp(p,c)[0] for p,c in zip(paths,CAPS,strict=True)]
        # Full consistent negative closure hashes, never treat changed
        # payload as genuine source. Preserve expected original pigment
        # hashes so independent raw/native ownership still must agree.
        change(paths,6,lambda j:j.update(glb_sha256=h[2],witness_sha256=h[3],source_map_sha256=h[4]));h[6]=sha(paths[6].read_bytes())
        def rec(j):
            for k,i in (("source_blend_sha256",0),("plan_sha256",1),("source_witness_sha256",3),("source_map_sha256",4),("pigment_witness_sha256",5),("actual_export_map_sha256",6)):j[k]=h[i]
            j["proof"]["geometry"].update(glb_sha256=h[2],witness_sha256=h[3],source_sha256=h[0]);j["proof"]["pigment_witness_sha256"]=h[5]
        change(paths,7,rec);h[7]=sha(paths[7].read_bytes());change(paths,8,lambda j:(rec(j),j.update(stage_receipt_sha256=h[7])));h[8]=sha(paths[8].read_bytes());return h
    def raw_edit(paths,fn):
        raw=paths[2].read_bytes();n=struct.unpack_from("<I",raw,12)[0];j=json.loads(raw[20:20+n]);b=bytearray(raw[28+n:])
        fn(j,b);js=json.dumps(j,sort_keys=True,separators=(",",":"),allow_nan=False).encode();js+=b" "*(-len(js)%4)
        paths[2].write_bytes(struct.pack("<III",0x46546c67,2,28+len(js)+len(b))+struct.pack("<II",len(js),0x4e4f534a)+js+struct.pack("<II",len(b),0x004e4942)+b)
    def mutation(name,fn,why):
        paths=clone(name);raw_edit(paths,fn);invoke(paths,repin(paths),False,why)
    paths=clone("wrong-pigment-pin");h=pins.copy();h[5]="0"*64;invoke(paths,h,False,"SHA")
    paths=clone("old-neutral-refusal",omit_pigment=True);assert not paths[5].exists();print(invoke(paths,pins,True,old=True),end="")
    mutation("repinned-swapped-owner-texture",lambda j,b:j["materials"][0]["pbrMetallicRoughness"]["baseColorTexture"].update(index=1),"named embedded PNG owner")
    mutation("repinned-aliased-owner-texture",lambda j,b:j["materials"][1]["pbrMetallicRoughness"]["baseColorTexture"].update(index=0),"Distinct actual texture owner")
    mutation("repinned-aliased-image-view",lambda j,b:j["images"][1].update(bufferView=j["images"][0]["bufferView"]),"no geometry/image alias")
    mutation("repinned-nearest-sampler",lambda j,b:j["samplers"][0].update(magFilter=9728),"linear/repeat stock sampler")
    mutation("repinned-foreign-UV-set",lambda j,b:j["materials"][0]["pbrMetallicRoughness"]["baseColorTexture"].update(texCoord=1),"unsupported UV transform or set")
    def crc(j,b):
        v=j["bufferViews"][j["images"][0]["bufferView"]];o=v["byteOffset"];b[o+16]^=1
    mutation("repinned-corrupted-PNG",crc,"PNG chunk CRC")
    def swapped_bytes(j,b):
        a=j["bufferViews"][j["images"][0]["bufferView"]];z=j["bufferViews"][j["images"][2]["bufferView"]];assert a["byteLength"]==z["byteLength"]
        x,y,n=a["byteOffset"],z["byteOffset"],a["byteLength"];b[x:x+n]=b[y:y+n]
    mutation("repinned-different-valid-PNG",swapped_bytes,"differs from measured original pigment")
    mutation("repinned-unused-buffer-view",lambda j,b:j["bufferViews"].append(dict(j["bufferViews"][0])),"No hidden unused generic raw accessor/view")
    paths=clone("repinned-pigment-owner-hash");change(paths,5,lambda j:j["surfaces"][0].update(png_sha256="f"*64));invoke(paths,repin(paths),False,"differs from measured original pigment")
    paths=clone("repinned-cold-authority");change(paths,8,lambda j:j.update(native_verified=True));h=pins.copy();h[8]=sha(paths[8].read_bytes());invoke(paths,h,False,"authority/measurement flag")
    assert [stamp(p,c) for p,c in zip(genuine,CAPS,strict=True)]==original
    print(invoke(genuine,pins,True),end="")
    assert [stamp(p,c) for p,c in zip(genuine,CAPS,strict=True)]==original
    print("ACTUAL_GENERIC_TEXTURED_V2_NATIVE_CONTEXT 11 negatives plus old-neutral refusal; no rendered or decoded pixels")
if __name__=="__main__":
    assert len(sys.argv)==12;run(Path(sys.argv[1]).resolve(),Path(sys.argv[2]),sys.argv[3:])
