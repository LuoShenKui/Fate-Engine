"""Native proof using portable abstract writer rows, NOT actual DCC/anatomy."""
import copy,json,subprocess,sys,tempfile
from pathlib import Path

def main(repo,exe):
    sys.path.insert(0,str(repo/"native/authoring/character/static-inspection-export"))
    from static_inspection_request import canonical,sha
    from static_inspection_sculpt_request import SCHEMA as REQUEST_SCHEMA
    from static_inspection_sculpt_comparison import publish_pair,MARKER
    from test_static_inspection_export import fixture
    root=Path(tempfile.mkdtemp(prefix="fate-sculpt-pair-")).resolve()
    print("NATIVE_STATIC_SCULPT_COMPARISON_OWNED_EVIDENCE",root,flush=True)
    evidence=root/"evidence";evidence.mkdir(mode=0o700)
    invocation=0
    for name in ("source","request","frame","output"):(root/name).mkdir(mode=0o700)
    source=root/"source"/"abstract.blend";source.write_bytes(b"pure abstract source token, not DCC")
    request=root/"request"/"sculpt-request.json";frame=root/"frame"/"frame.json";out=root/"output"
    w,m,images=fixture()
    def roles(w):return [dict(role=s["role"],object=s["node"],material=s["material"],raw_sha256="a"*64,
        evaluated_sha256=w["evaluated_l2_sha256"] if i==0 else str(i)*64,png_sha256=s["image_sha256"],raw_face_count=s["source_triangle_count"]) for i,s in enumerate(w["surfaces"])]
    p=copy.deepcopy(w);p["evaluated_l2_sha256"]="c"*64
    # Move only the unique fourth Skin source vertex; triangle order,
    # UVs, mirrored separate eye geometry and pigment are unchanged.
    p["surfaces"][0]["triangles"][1]["corners"][1]["position"]=[.11,.1,0]
    r=dict(schema=REQUEST_SCHEMA,source_sha256=sha(source.read_bytes()),neutral_roles=roles(w),posed_roles=roles(p),
           skin_raw_faces=[0,1],editable_raw_faces=[1],relative_key=dict(name="AbstractKey",weight=.5,coordinates_sha256="d"*64))
    request.write_bytes(canonical(r));frame.write_bytes(canonical(dict(pivot=[.05,0,-.05],radius=.4,front="+z")))
    # This is a portable policy fixture; the native reader pins but
    # does not recompute these DCC-only assertions. Real DCC is separate.
    protection=dict(changed_skin_vertices=1,protected_skin_vertices=3,protected_skin_corners=3,actual_eye_geometry_exact=True,
        neutral_bvh_candidate_counts=[0]*6,posed_bvh_candidate_counts=[0]*6,new_bvh_candidate_identities=0)
    ms=publish_pair(source,request,sha(request.read_bytes()),frame,sha(frame.read_bytes()),out,r,
        (r["neutral_roles"],w["surfaces"],images,[0,1]),(r["posed_roles"],p["surfaces"],images,[0,1]),protection)
    marker=out/MARKER;valid=json.loads(marker.read_bytes());receipt=out/"sculpt-comparison-receipt.json"
    def invoke(ok,pin=None,consent=None,why=None):
        nonlocal invocation
        invocation+=1;case=evidence/f"{invocation:03d}";case.mkdir(mode=0o700)
        pin=pin or sha(marker.read_bytes());actual_consent=consent if consent is not None else pin
        def write(name,data):
            with (case/name).open("xb") as stream:stream.write(data)
        write("marker.json",marker.read_bytes())
        write("sculpt-comparison-receipt.json",receipt.read_bytes())
        try:
            q=subprocess.run([str(exe),str(marker),pin,actual_consent],capture_output=True,timeout=60)
        except subprocess.TimeoutExpired as e:
            write("stdout.log",e.stdout or b"");write("stderr.log",e.stderr or b"")
            write("invocation.json",canonical(dict(expected_ok=ok,pin=pin,consent=actual_consent,expected_error=why,timeout=True)))
            raise
        write("stdout.log",q.stdout);write("stderr.log",q.stderr)
        write("invocation.json",canonical(dict(expected_ok=ok,pin=pin,consent=actual_consent,expected_error=why,returncode=q.returncode)))
        stdout=q.stdout.decode(errors="replace");stderr=q.stderr.decode(errors="replace")
        if ok:assert q.returncode==0 and "changed_skin_source_vertices=1" in stdout,(q.returncode,stdout,stderr)
        else:
            assert q.returncode in (2,3),(q.returncode,stdout,stderr)
            if why:assert why in stderr,(why,stderr)
        return stdout.strip()
    def inventory():return {str(p.relative_to(root)):(sha(p.read_bytes()),p.stat().st_mtime_ns,p.stat().st_ino) for p in root.rglob("*") if p.is_file() and not p.is_relative_to(evidence)}
    before=inventory();assert ms==sha(marker.read_bytes());print(invoke(True));assert inventory()==before
    cases=[]
    def mark(label,fn,why=None):
        doc=copy.deepcopy(valid);fn(doc);marker.write_bytes(canonical(doc))
        try:invoke(False,why=why);cases.append(label)
        finally:marker.write_bytes(canonical(valid))
    mark("stageability",lambda x:x.update(stageable=True))
    mark("v1 marker alias",lambda x:x.update(schema="fate.static-inspection.artist-revision.v1"))
    mark("foreign key weight",lambda x:x["relative_key"].update(weight=.75))
    mark("eye identity",lambda x:x["roles"]["posed"][1].update(evaluated_sha256="e"*64))
    mark("extra member",lambda x:x["files"].update(extra=x["files"]["neutral/selection.json"]))
    mark("external path traversal",lambda x:x["request"].update(path=str(root/"request"/"../request/sculpt-request.json")))
    invoke(False,pin="0"*64,why="marker digest mismatch");cases.append("wrong pin")
    old=source.read_bytes();owned=source.lstat();hidden=source.with_name("abstract-hidden.blend")
    assert not hidden.exists();source.rename(hidden)
    try:invoke(False,consent="0"*64,why="consent");cases.append("consent precedes missing source")
    finally:
        st=hidden.lstat();assert (st.st_dev,st.st_ino)==(owned.st_dev,owned.st_ino) and not source.exists()
        hidden.rename(source)
    source.write_bytes(bytes([old[0]^1])+old[1:])
    try:invoke(False,why="external digest changed");cases.append("same-size stale source")
    finally:source.write_bytes(old)
    alias=root/"alias";alias.hardlink_to(source)
    try:invoke(False);cases.append("hardlink source")
    finally:alias.unlink()
    mode=source.stat().st_mode&0o777;source.chmod(0o666)
    try:invoke(False,why="owner-local");cases.append("group/other-writable source")
    finally:source.chmod(mode)
    def repin_receipt(label,fn,why=None):
        orig=receipt.read_bytes();doc=copy.deepcopy(valid);rr=json.loads(orig);fn(rr);b=canonical(rr);receipt.write_bytes(b);doc["files"][receipt.name]=dict(sha256=sha(b),size_bytes=len(b));marker.write_bytes(canonical(doc))
        try:invoke(False,why=why);cases.append(label)
        finally:receipt.write_bytes(orig);marker.write_bytes(canonical(valid))
    repin_receipt("repinned change count",lambda x:x["actual_pair_proof"].update(changed_skin_source_vertices=2),"positive Skin pair change")
    repin_receipt("repinned contact assertion",lambda x:x["actual_geometry_protection"].update(new_bvh_candidate_identities=1))
    # Repin source-ID-only change, GLB unchanged. The fresh SAX parser
    # still binds each oriented raw stream but cross-state IDs refuse.
    wpath=out/"posed"/"measured.json";original=wpath.read_bytes();rb=receipt.read_bytes();changed=json.loads(original)
    changed["surfaces"][0]["triangles"][1]["corners"][1]["vertex"]=40
    b=canonical(changed);wpath.write_bytes(b);doc=copy.deepcopy(valid);doc["files"]["posed/measured.json"]=dict(sha256=sha(b),size_bytes=len(b));rr=json.loads(rb);rr["posed"]["witness_sha256"]=sha(b)
    data=canonical(rr);receipt.write_bytes(data);doc["files"][receipt.name]=dict(sha256=sha(data),size_bytes=len(data));marker.write_bytes(canonical(doc))
    try:invoke(False,why="source IDs/selection/orientation");cases.append("repinned foreign source corner ID")
    finally:wpath.write_bytes(original);receipt.write_bytes(rb);marker.write_bytes(canonical(valid))
    print(invoke(True));print(json.dumps({"native_abstract_pair":True,"negative_cases":cases,"dcc_recomputed":False},sort_keys=True))
if __name__=="__main__":main(*(Path(x).resolve() for x in sys.argv[1:]))
