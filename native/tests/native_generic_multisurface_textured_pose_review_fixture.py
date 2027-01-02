"""Actual independently measured same-textured-source DCC pose and exact native textured closure.
All malformed cases use distinct private copies; actual source untouched.
"""
import json,os,shutil,subprocess,sys,tempfile
from pathlib import Path
from native_generic_multisurface_review_fixture import MiB,preflight,stamp,sha,canonical
from native_generic_multisurface_textured_review_fixture import NAMES,CAPS
POSE_NAMES=("spec-input/pose.json","actual/evaluated-pose.json","actual/evaluated-pose-receipt.json")
POSE_CAPS=(MiB,32*MiB,MiB)
def run(exe,textured_root,pose_root,pins):
    assert len(pins)==12 and all(len(h)==64 and all(c in "0123456789abcdef" for c in h) for h in pins)
    names=tuple("textured/"+n for n in NAMES)+tuple("pose/"+n for n in POSE_NAMES);caps=CAPS+POSE_CAPS
    genuine=[textured_root/n for n in NAMES]+[pose_root/n for n in POSE_NAMES]
    ids=[preflight(p,c) for p,c in zip(genuine,caps,strict=True)];assert len({(x[1],x[2]) for x in ids})==12
    before=[stamp(p,c,i) for p,c,i in zip(genuine,caps,ids,strict=True)];assert [s[0] for s in before]==pins
    root=Path(tempfile.mkdtemp(prefix="fate-generic-v2-native-textured-pose-")).resolve();print("NATIVE_GENERIC_V2_TEXTURED_POSE_OWNED_EVIDENCE",root,flush=True)
    count=0
    def invoke(paths,digests,success,why=None,old=False):
        nonlocal count
        count+=1;case=root/f"run-{count:03d}";case.mkdir(mode=0o700)
        args=[str(exe),*(x for p,h in zip(paths,digests,strict=True) for x in (str(p),h))]+(["old-neutral-refusal"] if old else [])
        try:q=subprocess.run(args,capture_output=True,timeout=60)
        except subprocess.TimeoutExpired as e:
            (case/"stdout.log").write_bytes(e.stdout or b"");(case/"stderr.log").write_bytes(e.stderr or b"")
            (case/"result.json").write_bytes(canonical(dict(timeout=True,expected_success=success,expected_error=why,pins=digests)))
            raise
        (case/"stdout.log").write_bytes(q.stdout);(case/"stderr.log").write_bytes(q.stderr)
        (case/"result.json").write_bytes(canonical(dict(exit=q.returncode,expected_success=success,expected_error=why,pins=digests)))
        if old:
            assert q.returncode==0 and b"ACTUAL_OLD_NEUTRAL_POSE_TEXTURE_PROFILE_REFUSED" in q.stdout,(q.returncode,q.stdout,q.stderr)
        elif success:
            assert b"same_textured_source=true pigment_owners=4 native_png_pixels_decoded=false" in q.stdout
            assert q.returncode==0 and b"protected_world=7 protected_raw=6 mixed=2 export_vertices=20" in q.stdout and b"restored_world=0 restored_positions=0" in q.stdout,(q.returncode,q.stdout,q.stderr)
            for row in (b"owner=owner:Skin raw=4 affected=2 protected=2 positive=2 mixed=1",b"owner=owner:Wing raw=4 affected=4 protected=0 positive=4 mixed=1",b"owner=owner:LeftEye raw=4 affected=4 protected=0 positive=3 mixed=0",b"owner=owner:RightEye raw=4 affected=0 protected=4 positive=0 mixed=0"):
                assert row in q.stdout,(row,q.stdout)
        else:
            assert q.returncode==2,(q.returncode,q.stdout,q.stderr)
            if why:assert why.encode() in q.stderr,(why,q.stderr)
        return q.stdout.decode(errors="replace")
    print(invoke(genuine,pins,True),end="")
    def clone(name,omit_pigment=False):
        case=root/name;case.mkdir(mode=0o700);paths=[case/n for n in names]
        for i,p in enumerate(paths):
            p.parent.mkdir(mode=0o700,parents=True,exist_ok=True);assert stamp(genuine[i],caps[i])==before[i]
            if omit_pigment and i==5:continue
            shutil.copyfile(genuine[i],p);p.chmod(0o600);assert stamp(p,caps[i])[0]==pins[i]
        return paths
    def mutate(paths,i,fn):
        j=json.loads(paths[i].read_bytes());fn(j);paths[i].write_bytes(canonical(j))
    def repin(paths):
        # Only changed pose-spec/witness/receipt hashes are recomputed in
        # explicit negative copies. The nine textured source pins stay exact.
        h=pins.copy();h[9]=sha(paths[9].read_bytes())
        mutate(paths,10,lambda j:j.update(pose_spec_sha256=h[9]));h[10]=sha(paths[10].read_bytes())
        mutate(paths,11,lambda j:j.update(pose_spec_sha256=h[9],evaluated_pose_sha256=h[10]));h[11]=sha(paths[11].read_bytes())
        return h
    paths=clone("wrong-pose-pin");h=pins.copy();h[10]="0"*64;invoke(paths,h,False,"SHA")
    paths=clone("invalid-unit-axis");mutate(paths,9,lambda j:j["rotations"][0].update(local_axis=[0,0,0]));invoke(paths,repin(paths),False,"unit axis")
    paths=clone("foreign-bone");mutate(paths,9,lambda j:j["rotations"][0].update(bone_id="rig"));invoke(paths,repin(paths),False,"existing deform rotation")
    paths=clone("repinned-changed-local-rotation");mutate(paths,9,lambda j:j["rotations"][0].update(degrees=45));mutate(paths,10,lambda j:j["rotations"][0].update(degrees=45));invoke(paths,repin(paths),False,"native local-rotation propagation")
    paths=clone("repinned-foreign-protected-world");mutate(paths,10,lambda j:j["posed"]["world_by_node"]["right"].__setitem__(12,1.125));invoke(paths,repin(paths),False,"native local-rotation propagation")
    paths=clone("repinned-protected-raw-position");mutate(paths,10,lambda j:j["posed"]["positions_by_surface"]["owner:RightEye"][0].__setitem__(0,1.03125));invoke(paths,repin(paths),False,"exported-index SkinPosition")
    paths=clone("repinned-affected-raw-position");mutate(paths,10,lambda j:j["posed"]["positions_by_surface"]["owner:Wing"][0].__setitem__(0,1.75));invoke(paths,repin(paths),False,"exported-index SkinPosition")
    paths=clone("repinned-restored-raw-position");mutate(paths,10,lambda j:j["restored_neutral"]["positions_by_surface"]["owner:Skin"][0].__setitem__(0,.03125));invoke(paths,repin(paths),False,"DCC restored positions")
    paths=clone("repinned-movement-count");mutate(paths,10,lambda j:j["movement"]["owners"]["owner:Skin"].update(positive_raw_vertices=1));mutate(paths,11,lambda j:j["movement"]["owners"]["owner:Skin"].update(positive_raw_vertices=1));invoke(paths,repin(paths),False,"movement receipt recomputed")
    paths=clone("repinned-foreign-neutral-lineage");mutate(paths,10,lambda j:j.update(glb_sha256="0"*64));mutate(paths,11,lambda j:j.update(glb_sha256="0"*64));invoke(paths,repin(paths),False,"spec/stock/witness/index-map lineage")
    paths=clone("repinned-signed-authority");mutate(paths,10,lambda j:j.update(signed=True));invoke(paths,repin(paths),False,"authority/measurement flag")
    paths=clone("repinned-foreign-textured-spec-pigment");mutate(paths,9,lambda j:j.update(pigment_witness_sha256="0"*64));invoke(paths,repin(paths),False,"same textured pigment witness lineage")
    paths=clone("repinned-foreign-textured-payload-pigment");mutate(paths,10,lambda j:j.update(pigment_witness_sha256="0"*64));invoke(paths,repin(paths),False,"same textured pigment witness lineage")
    paths=clone("repinned-foreign-textured-receipt-pigment");mutate(paths,11,lambda j:j.update(pigment_witness_sha256="0"*64));invoke(paths,repin(paths),False,"same textured pigment witness lineage")
    paths=clone("repinned-foreign-textured-spec-stock");mutate(paths,9,lambda j:j.update(glb_sha256="0"*64));invoke(paths,repin(paths),False,"spec/stock/witness/index-map lineage")
    paths=clone("repinned-neutral-pose-schema");mutate(paths,9,lambda j:j.update(schema="fate.artist.generic-multisurface-pose-selection.v2"));invoke(paths,repin(paths),False,"Separate explicit local pose spec")
    paths=clone("old-neutral-pose-refuses-texture",omit_pigment=True);assert not paths[5].exists();print(invoke(paths,pins,True,old=True),end="")
    assert [stamp(p,c) for p,c in zip(genuine,caps,strict=True)]==before
    print(invoke(genuine,pins,True),end="")
    assert [stamp(p,c) for p,c in zip(genuine,caps,strict=True)]==before
    print("ACTUAL_GENERIC_V2_NATIVE_TEXTURED_POSE_CONTEXT 16 negatives plus old neutral pose refusal; real same-source independent textured DCC; no render/animation/runtime/admission")
if __name__=="__main__":
    assert len(sys.argv)==16;run(Path(sys.argv[1]).resolve(),Path(sys.argv[2]),Path(sys.argv[3]),sys.argv[4:])
