#!/usr/bin/env python3
"""Real typed static source and ordinary edit-session controller CPU gates."""
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from native_static_character_inspection_capture import glb, sha

def inventory(root):
    return {str(p.relative_to(root)):(hashlib.sha256(p.read_bytes()).hexdigest(),p.stat().st_mtime_ns)
            for p in root.rglob("*") if p.is_file() and not p.is_symlink()}

def main(repo,exe,mode=None):
    with tempfile.TemporaryDirectory(prefix="fate-static-inspection-controller-") as tmp:
        base=Path(tmp).resolve()
        ordinary=base/"ordinary"
        files=("native/fixtures/navigation.project.json","native/fixtures/navigation.recipe.json",
               "native/fixtures/navigation.brick.lock.json","native/fixtures/navigation.asset.json",
               "native/fixtures/navigation_ring.glb","systems/brick/packages/door/manifest.json",
               "style/profiles/anime/programmable-cel-v1.json")
        for name in files:
            target=ordinary/name
            target.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(repo/name,target)
        source=base/"static.glb"
        source.write_bytes(glb(True))
        link=base/"linked.glb"
        link.symlink_to(source)
        before=inventory(base)
        assert mode in (None,"on","off")
        result=subprocess.run([str(exe),str(ordinary/files[0]),str(source),sha(source.read_bytes()),str(link) if mode is None else mode],
                              capture_output=True,text=True,timeout=40 if mode is None else 120)
        assert result.returncode==0,(result.stdout,result.stderr)
        assert inventory(base)==before and link.is_symlink() and link.resolve()==source
        print(result.stdout,end="")


def run_manifest(repo,exe,actual_marker=None,actual_sha=None,paired=False,actual_b_marker=None,actual_b_sha=None):
    """Explicit real SDL operator; only mutate a freshly generated source token."""
    import json
    import os
    import selectors
    import stat
    import time
    sys.path.insert(0,str(repo/"native/authoring/character/static-inspection-export"))
    from test_static_inspection_artist_revision import setup
    from static_inspection_artist_revision import publish_revision,MARKER

    # Keep the private fixture on abnormal parent/child completion. No
    # recursive cleanup while a child may still read its saved source.
    base=Path(tempfile.mkdtemp(prefix="fate-static-artist-revision-ui-")).resolve()
    ordinary=base/"ordinary"
    files=("native/fixtures/navigation.project.json","native/fixtures/navigation.recipe.json",
           "native/fixtures/navigation.brick.lock.json","native/fixtures/navigation.asset.json",
           "native/fixtures/navigation_ring.glb","systems/brick/packages/door/manifest.json",
           "style/profiles/anime/programmable-cel-v1.json")
    for name in files:
        dst=ordinary/name;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(repo/name,dst)
    ordinary_before=inventory(ordinary)
    def stamp(path,cap):
        assert path.is_absolute() and path.resolve()==path
        st=path.lstat()
        assert stat.S_ISREG(st.st_mode) and st.st_nlink==1 and 0<st.st_size<=cap
        digest=hashlib.sha256();total=0
        with path.open("rb") as stream:
            while block:=stream.read(65536):
                total+=len(block);assert total<=st.st_size;digest.update(block)
        assert total==st.st_size and path.stat().st_size==st.st_size
        return digest.hexdigest(),st.st_mtime_ns
    def command(marker,pin,mode):
        assert marker.name==MARKER and stamp(marker,65536)[0]==pin
        j=json.loads(marker.read_bytes());f=j["frame"];role=j["roles"][0]
        args=[str(exe),str(ordinary/files[0]),str(marker),pin,mode,j["files"]["inspection.glb"]["sha256"],
              j["source"]["path"],j["request"]["path"],
              "Metric pivot (native Y-up meters): "+", ".join(f"{x:.4f}" for x in f["pivot"]),
              f"Metric radius: {f['radius']:.4f} m | Front {f['front']}",
              f"{role['role']} | object {role['object']} | material {role['material']}"]
        return args,j
    def change_disposable_source(source,pin,expected_token=b"abstract saved source fixture"):
        # Caller allocated source via the exact pure abstract fixture below,
        # never an external path from a marker. Verify identity and exact
        # bytes before the intentional same-size stale mutation.
        assert source==source.resolve() and source.is_relative_to(base) and source.name=="abstract.blend"
        old=source.read_bytes()
        assert old==expected_token and sha(old)==pin
        own=source.lstat()
        assert stat.S_ISREG(own.st_mode) and own.st_nlink==1
        fd=os.open(source,os.O_RDWR|os.O_NOFOLLOW|os.O_CLOEXEC)
        try:
            opened=os.fstat(fd)
            assert (opened.st_dev,opened.st_ino,opened.st_nlink)==(own.st_dev,own.st_ino,1)
            assert os.pread(fd,len(old),0)==old and opened.st_size==len(old)
            changed=b"X"+old[1:]
            assert os.pwrite(fd,changed,0)==len(changed)
            os.fsync(fd)
            assert os.pread(fd,len(changed),0)==changed
        finally:os.close(fd)
        assert source.read_bytes()==changed
    def ordinary_exact():
        assert inventory(ordinary)==ordinary_before
    if paired:
        # Explicit vertical abstract indexed source rows and independent
        # actual writer/raw proof; source tokens are not Blender workfiles.
        from static_inspection_request import SCHEMA,canonical,exclusive
        from static_inspection_export import export
        from static_inspection_raw_check import raw_check
        from test_static_inspection_export import fixture,png
        def pair_revision(label,color,radius=.4):
            case=base/label;case.mkdir()
            inputs=case/"inputs";inputs.mkdir();requests=case/"request";requests.mkdir()
            out=case/"output";out.mkdir(mode=0o700)
            token=("abstract paired revision "+label).encode()
            source=inputs/"abstract.blend";exclusive(source,token)
            w,m,_=fixture()
            images={"Skin":png(color),"LeftEye":png((40,20,240)),"RightEye":png((10,230,30))}
            for i,surf in enumerate(w["surfaces"]):
                surf["image_sha256"]=sha(images[surf["role"]]);surf["mirrored"]=False
                for tri in surf["triangles"]:
                    # fixture() deliberately aliases a corner dictionary across
                    # Skin triangles. Transform each original corner occurrence
                    # exactly once, retaining its ID and UV seam. Mutating the
                    # shared dictionary twice folds the first triangle to zero
                    # area because the second pass reads transformed Y=0.
                    tri["corners"]=[dict(row) for row in tri["corners"]]
                    for row in tri["corners"]:
                        x,y,_=row["position"]
                        # Blender XZ vertical -> native XY upright. The
                        # two independent eyes sit in front, at +/- X.
                        if i==0:row["position"]=[x-.05,0,y-.05]
                        else:row["position"]=[(-.036 if i==1 else .015)+.21*x,-.012,.005+.21*y]
                        row["normal"]=[0,-1,0]
            source_sha=sha(token);skin_eval=sha(canonical(w["surfaces"][0]["triangles"]))
            w["source_sha256"]=m["source_sha256"]=source_sha
            w["evaluated_l2_sha256"]=m["evaluated_l2_sha256"]=skin_eval;w["mask_sha256"]=sha(canonical(m))
            roles=[{"role":r["role"],"object":r["node"],"material":r["material"],
                    "raw_sha256":sha(canonical(r["triangles"])),"evaluated_sha256":sha(canonical(r["triangles"])),
                    "png_sha256":r["image_sha256"],"raw_face_count":r["source_triangle_count"]} for r in w["surfaces"]]
            request=requests/"request.json";r={"schema":SCHEMA,"source_sha256":source_sha,"skin_raw_faces":[0,1],"roles":roles}
            exclusive(request,canonical(r));request_sha=sha(canonical(r))
            raw,ser=export(w,m,images)
            receipt={"kind":"local unsigned static inspection","source_sha256":source_sha,"request_sha256":request_sha,
                     "mask_sha256":sha(canonical(m)),"witness_sha256":sha(canonical(w)),"serializer":ser,
                     "actual_raw_proof":raw_check(raw,w,images),"native_verified":False,"stageable":False,"art_accepted":False}
            for name,data in (("selection.json",canonical(m)),("measured.json",canonical(w)),("inspection.glb",raw),("receipt.json",canonical(receipt))):
                exclusive(out/name,data)
            pin=publish_revision(source,request,request_sha,out,{"pivot":[0,0,0],"radius":radius,"front":"+z"})
            return out/MARKER,pin,source,token
        a=pair_revision("A",(220,158,110))
        b=pair_revision("B",(130,190,170))
        mismatch=pair_revision("mismatch",(130,190,170),.5)
        late=pair_revision("late",(130,190,170))
        args,_=command(a[0],a[1],"compare")
        args += [str(b[0]),b[1],sha((b[0].parent/"inspection.glb").read_bytes()),
                 str(mismatch[0]),mismatch[1],str(late[0]),late[1]]
        before=inventory(base)
        proc=subprocess.Popen(args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
        try:
            data=b"";deadline=time.monotonic()+60
            with selectors.DefaultSelector() as sel:
                sel.register(proc.stdout,selectors.EVENT_READ)
                while b"\n" not in data:
                    remaining=deadline-time.monotonic()
                    assert remaining>0 and sel.select(remaining),"Actual comparison pending-switch timeout"
                    block=os.read(proc.stdout.fileno(),4096);assert block,"Native exited before actual pending switch"
                    data+=block;assert len(data)<=4096
            assert data==b"ARTIST_COMPARE_PENDING_SWITCH\n",data
            assert inventory(base)==before
            change_disposable_source(late[2],sha(late[3]),late[3])
            changed=inventory(base)
            assert {k for k in before if before[k]!=changed[k]}=={str(late[2].relative_to(base))}
            stdout,stderr=proc.communicate(b"comparison-source-changed\n",timeout=150)
            assert proc.returncode==0,(stdout,stderr)
            assert b"ACTUAL_STATIC_ARTIST_REVISION_UI compare" in stdout
            assert inventory(base)==changed
            print(stdout.decode(),end="");print(stderr.decode(),end="")
        except BaseException:
            if proc.poll() is not None:
                print(proc.stdout.read().decode(errors="replace"),file=sys.stderr)
                print(proc.stderr.read().decode(errors="replace"),file=sys.stderr)
            raise
        finally:
            if proc.poll() is None:
                if proc.stdin and not proc.stdin.closed:proc.stdin.close()
                try:proc.wait(timeout=5)
                except subprocess.TimeoutExpired:pass
            assert proc.poll() is not None,"Retain unresolved paired fixture; no forced cleanup"
        ordinary_exact()
    elif actual_marker is not None:
        # This optional actual prior Blender output is read-only, never
        # cloned, edited, repinned, regenerated or removed by this test.
        real_pair=actual_b_marker is not None
        mode="compare-real" if real_pair else "manifest-real"
        args,j=command(actual_marker,actual_sha,mode)
        caps={"selection.json":8*1024*1024,"measured.json":256*1024*1024,
              "inspection.glb":128*1024*1024,"receipt.json":65536}
        def inputs_for(marker,pin,data):
            assert set(data["files"])==set(caps)
            return [(marker,65536,pin),(Path(data["source"]["path"]),256*1024*1024,data["source"]["sha256"]),
                    (Path(data["request"]["path"]),8*1024*1024,data["request"]["sha256"]),
                    *((marker.parent/name,caps[name],data["files"][name]["sha256"]) for name in caps)]
        inputs=inputs_for(actual_marker,actual_sha,j)
        if real_pair:
            # These are the independently reviewed actual saved/cold
            # abstract A/B writer proofs, not arbitrary artist models.
            assert actual_sha=="d3d18c5a69364e60c9dcb9e5df2b71167cf6bc2a9faf8dcf4eb2fb725c9cd356"
            assert actual_b_sha=="663670a7058ab0bbc752d62fac2bfa4c8d5616c56e86bdb8aec14f9850933163"
            _,b=command(actual_b_marker,actual_b_sha,mode)
            assert j["files"]["inspection.glb"]["sha256"]=="29ee213d7437b473996242322854ae4754445639d97cbaa06c3669fb1bb18ed3"
            assert b["files"]["inspection.glb"]["sha256"]=="45af72d3260982d30f2921b554fcaa3f0e90b4fe6f9d3e600bc9bd836cbf4282"
            assert j["frame"]==b["frame"] and j["roles"][1:]==b["roles"][1:]
            assert j["roles"][0]["png_sha256"]!=b["roles"][0]["png_sha256"]
            inputs+=inputs_for(actual_b_marker,actual_b_sha,b)
            args += [str(actual_b_marker),actual_b_sha,b["files"]["inspection.glb"]["sha256"]]
        stamps={str(p):stamp(p,cap) for p,cap,_ in inputs}
        assert all(stamps[str(p)][0]==pin for p,_,pin in inputs)
        result=subprocess.run(args,capture_output=True,text=True,timeout=120)
        assert result.returncode==0,(result.stdout,result.stderr)
        assert "ACTUAL_STATIC_ARTIST_REVISION_UI "+mode in result.stdout
        assert {str(p):stamp(p,cap) for p,cap,_ in inputs}==stamps
        ordinary_exact();print(result.stdout,end="");print(result.stderr,end="")
    else:
        for mode in ("manifest","manifest-stale","manifest-late-stale"):
            case=base/mode;case.mkdir()
            source,request,pin,out,frame=setup(case)
            marker_sha=publish_revision(source,request,pin,out,frame)
            marker=out/MARKER;args,j=command(marker,marker_sha,mode)
            if mode=="manifest-stale":change_disposable_source(source,j["source"]["sha256"])
            before=inventory(case)
            if mode!="manifest-late-stale":
                result=subprocess.run(args,capture_output=True,text=True,timeout=120)
                assert result.returncode==0,(result.stdout,result.stderr)
                assert f"ACTUAL_STATIC_ARTIST_REVISION_UI {mode}" in result.stdout
                assert inventory(case)==before;print(result.stdout,end="")
            else:
                proc=subprocess.Popen(args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
                try:
                    # Actual C++ pending-entry state follows real button
                    # click+full verification, before next renderer Draw.
                    data=b"";deadline=time.monotonic()+45
                    with selectors.DefaultSelector() as sel:
                        sel.register(proc.stdout,selectors.EVENT_READ)
                        while b"\n" not in data:
                            remaining=deadline-time.monotonic()
                            assert remaining>0 and sel.select(remaining),"Actual pending-entry signal timeout"
                            block=os.read(proc.stdout.fileno(),4096)
                            assert block,"Native exited before actual pending-entry signal"
                            data+=block
                            assert len(data)<=4096
                    assert data==b"ARTIST_REVISION_PENDING_ENTER\n",data
                    assert inventory(case)==before
                    change_disposable_source(source,j["source"]["sha256"])
                    changed=inventory(case)
                    assert {k for k in before if before[k]!=changed[k]}=={str(source.relative_to(case))}
                    stdout,stderr=proc.communicate(b"source-changed\n",timeout=120)
                    assert proc.returncode==0,(stdout,stderr)
                    assert b"ACTUAL_STATIC_ARTIST_REVISION_UI manifest-late-stale" in stdout
                    assert inventory(case)==changed;print(stdout.decode(),end="")
                except BaseException:
                    if proc.poll() is not None:
                        print(proc.stdout.read().decode(errors="replace"),file=sys.stderr)
                        print(proc.stderr.read().decode(errors="replace"),file=sys.stderr)
                    raise
                finally:
                    if proc.poll() is None:
                        if proc.stdin and not proc.stdin.closed:proc.stdin.close()
                        try:proc.wait(timeout=5)
                        except subprocess.TimeoutExpired:pass
                    assert proc.poll() is not None,"Retain unresolved live fixture; no forced kill"
            ordinary_exact()
    shutil.rmtree(base) # only after all actual child reaps and accepted gates

if __name__=="__main__":
    assert len(sys.argv) in (3,4,6,8)
    repo,exe=(Path(p).resolve() for p in sys.argv[1:3])
    mode=sys.argv[3] if len(sys.argv)>3 else None
    if mode=="manifest":
        assert len(sys.argv)==4
        run_manifest(repo,exe)
    elif mode=="compare":
        assert len(sys.argv)==4
        run_manifest(repo,exe,paired=True)
    elif mode=="compare-real":
        assert len(sys.argv)==8
        run_manifest(repo,exe,Path(sys.argv[4]),sys.argv[5],actual_b_marker=Path(sys.argv[6]),actual_b_sha=sys.argv[7])
    elif mode=="manifest-real":
        assert len(sys.argv)==6
        run_manifest(repo,exe,Path(sys.argv[4]),sys.argv[5])
    else:
        assert len(sys.argv) in (3,4)
        main(repo,exe,mode=mode)
