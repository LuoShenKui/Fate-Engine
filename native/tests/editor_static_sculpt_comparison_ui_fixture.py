"""Explicit genuine saved/cold local sculpt pair, real SDL/Vulkan operator.
The existing small pair is authority/display only; separate larger fixture
explicitly requires positive Skin pixel contribution. No geometry mutation
of either genuine input, no Blender execution or runtime authority.
"""
import hashlib,json,os,selectors,shutil,stat,subprocess,sys,tempfile,time
from pathlib import Path

MEMBERS=("neutral/selection.json","neutral/measured.json","neutral/inspection.glb",
         "posed/selection.json","posed/measured.json","posed/inspection.glb","sculpt-comparison-receipt.json")
MiB=1024*1024
CAPS=(8*MiB,256*MiB,128*MiB,8*MiB,256*MiB,128*MiB,65536)
def digest(data):return hashlib.sha256(data).hexdigest()
def is_pin(value):return type(value)is str and len(value)==64 and all(c in "0123456789abcdef" for c in value)
def fields(st,cap):
    assert stat.S_ISREG(st.st_mode) and st.st_uid==os.geteuid() and not st.st_mode&(stat.S_IWGRP|stat.S_IWOTH)
    assert st.st_nlink==1 and 0<st.st_size<=cap
    return st.st_mode,st.st_size,st.st_dev,st.st_ino,st.st_nlink,st.st_mtime_ns
def preflight(path,cap):
    assert path.is_absolute() and path.resolve()==path
    return fields(path.lstat(),cap)
def stamp(path,cap,expected_identity=None):
    before=preflight(path,cap)
    assert expected_identity is None or before==expected_identity
    fd=os.open(path,os.O_RDONLY|os.O_NOFOLLOW)
    try:
        assert fields(os.fstat(fd),cap)==before
        h=hashlib.sha256();n=0
        while block:=os.read(fd,65536):
            n+=len(block);assert n<=before[1];h.update(block)
        assert n==before[1] and fields(os.fstat(fd),cap)==before
    finally:os.close(fd)
    assert preflight(path,cap)==before
    return (h.hexdigest(),*before)
def pinned_small(path,cap,expected):
    assert preflight(path,cap)==expected[1:]
    fd=os.open(path,os.O_RDONLY|os.O_NOFOLLOW)
    try:
        assert fields(os.fstat(fd),cap)==expected[1:]
        data=os.pread(fd,expected[2]+1,0)
        assert len(data)==expected[2] and digest(data)==expected[0] and fields(os.fstat(fd),cap)==expected[1:]
    finally:os.close(fd)
    assert preflight(path,cap)==expected[1:]
    return data
def strict_json(data):
    def unique(rows):
        out={}
        for key,value in rows:
            assert key not in out;out[key]=value
        return out
    return json.loads(data,object_pairs_hook=unique,parse_constant=lambda _:(_ for _ in ()).throw(ValueError("nonfinite metadata")))

def run(repo,exe,mode,marker,pin):
    assert sys.platform=="linux" and mode in ("sculpt-real","sculpt-real-visible")
    assert marker.name=="artist-sculpt-comparison.json" and is_pin(pin)
    marker_stamp=stamp(marker,65536);assert marker_stamp[0]==pin
    doc=strict_json(pinned_small(marker,65536,marker_stamp))
    assert type(doc)is dict and set(doc)=={"schema","source","request","frame_input","relative_key","frame","roles","files","unsigned","native_verified","stageable","art_accepted"}
    assert doc["schema"]=="fate.static-inspection.artist-sculpt-comparison.v1" and doc["unsigned"] is True
    assert all(doc[k] is False for k in ("native_verified","stageable","art_accepted"))
    assert {p.name for p in marker.parent.iterdir()}=={"neutral","posed","sculpt-comparison-receipt.json",marker.name}
    for state in ("neutral","posed"):
        folder=marker.parent/state;assert folder.resolve()==folder and stat.S_ISDIR(folder.lstat().st_mode)
        assert {p.name for p in folder.iterdir()}=={"selection.json","measured.json","inspection.glb"}
    # Complete metadata/path/owner/identity/size preflight before opening
    # even one external dependency payload. Same 640MiB budget as native.
    inputs=[(marker,65536,pin)]
    identities={str(marker):marker_stamp[1:]};seen_paths={marker};seen_files={(marker_stamp[3],marker_stamp[4])};total=0
    def add(path,cap,ref,external=False):
        nonlocal total
        assert type(ref)is dict and set(ref)==({"path","sha256","size_bytes"} if external else {"sha256","size_bytes"})
        assert is_pin(ref["sha256"]) and type(ref["size_bytes"])is int and 0<ref["size_bytes"]<=cap
        if external:assert not path.is_relative_to(marker.parent) and not marker.parent.is_relative_to(path.parent)
        ident=preflight(path,cap);assert ident[1]==ref["size_bytes"]
        assert path not in seen_paths and (ident[2],ident[3]) not in seen_files
        total+=ident[1];assert total<=640*MiB
        seen_paths.add(path);seen_files.add((ident[2],ident[3]));identities[str(path)]=ident
        inputs.append((path,cap,ref["sha256"]))
    for key,cap,extension in (("source",256*MiB,".blend"),("request",8*MiB,".json"),("frame_input",65536,".json")):
        ref=doc[key];assert type(ref)is dict and type(ref.get("path"))is str and 0<len(ref["path"])<=4096 and all(ord(c)>=32 and ord(c)!=127 for c in ref["path"])
        path=Path(ref["path"]);assert str(path)==ref["path"] and path.suffix==extension;add(path,cap,ref,True)
    assert type(doc["files"])is dict and set(doc["files"])==set(MEMBERS)
    for name,cap in zip(MEMBERS,CAPS,strict=True):add(marker.parent/name,cap,doc["files"][name])
    before={str(p):stamp(p,cap,identities[str(p)]) for p,cap,_ in inputs}
    assert before[str(marker)]==marker_stamp and all(before[str(p)][0]==expected for p,_,expected in inputs)
    assert strict_json(pinned_small(marker,65536,marker_stamp))==doc
    receipt=strict_json(pinned_small(marker.parent/MEMBERS[-1],65536,before[str(marker.parent/MEMBERS[-1])]))
    count=receipt["actual_pair_proof"]["changed_skin_source_vertices"];assert type(count)is int and count>0
    root=Path(tempfile.mkdtemp(prefix="fate-static-sculpt-ui-")).resolve();print("ACTUAL_SCULPT_UI_OWNED_EVIDENCE",root,flush=True)
    ordinary=root/"ordinary"
    names=("native/fixtures/navigation.project.json","native/fixtures/navigation.recipe.json","native/fixtures/navigation.brick.lock.json",
           "native/fixtures/navigation.asset.json","native/fixtures/navigation_ring.glb","systems/brick/packages/door/manifest.json","style/profiles/anime/programmable-cel-v1.json")
    for name in names:
        dst=ordinary/name;dst.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(repo/name,dst)
    def ordinary_stamp():return {str(p.relative_to(ordinary)):stamp(p,128*MiB) for p in ordinary.rglob("*") if p.is_file()}
    ordinary_before=ordinary_stamp()
    stale=root/"disposable-pair";stale.mkdir(mode=0o700)
    for name in (*MEMBERS,marker.name):
        dest=stale/name;dest.parent.mkdir(mode=0o700,parents=True,exist_ok=True)
        src=marker.parent/name if name in MEMBERS else marker
        cap=CAPS[MEMBERS.index(name)] if name in MEMBERS else 65536
        assert stamp(src,cap)==before[str(src)]
        shutil.copyfile(src,dest);dest.chmod(0o600)
        assert stamp(dest,cap)[0]==before[str(src)][0] and stamp(src,cap)==before[str(src)]
    stale_marker=stale/marker.name;assert stamp(stale_marker,65536)[0]==pin
    disposable=stale/"posed/inspection.glb";copy_before=stamp(disposable,128*MiB);assert copy_before[0]==doc["files"]["posed/inspection.glb"]["sha256"]
    args=[str(exe),str(ordinary/names[0]),str(marker),pin,mode,str(stale_marker),pin,str(count)]
    proc=subprocess.Popen(args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    signal=b"";stdout=b"";stderr=b"";mutated=None
    try:
        deadline=time.monotonic()+120
        with selectors.DefaultSelector() as sel:
            sel.register(proc.stdout,selectors.EVENT_READ)
            while b"\n" not in signal:
                remain=deadline-time.monotonic();assert remain>0 and sel.select(remain),"Actual sculpt pending entry timeout"
                block=os.read(proc.stdout.fileno(),4096);assert block,"Native exited before sculpt pending entry";signal+=block;assert len(signal)<=4096
        assert signal==b"ARTIST_SCULPT_PENDING_ENTER\n",signal
        assert {str(p):stamp(p,cap) for p,cap,_ in inputs}==before
        assert disposable.is_relative_to(stale) and stamp(disposable,128*MiB)==copy_before
        fd=os.open(disposable,os.O_RDWR|os.O_NOFOLLOW)
        try:
            st=os.fstat(fd);assert (st.st_dev,st.st_ino,st.st_nlink)==(copy_before[3],copy_before[4],1)
            old=os.pread(fd,st.st_size,0);assert digest(old)==copy_before[0];data=bytes([old[0]^1])+old[1:]
            assert os.pwrite(fd,data,0)==len(data);os.fsync(fd);assert os.pread(fd,len(data),0)==data;mutated=digest(data)
        finally:os.close(fd)
        stdout,stderr=proc.communicate(b"sculpt-source-changed\n",timeout=240)
    except BaseException:
        # The exact direct owned native test child is the only process
        # operated here. No arbitrary process/group lookup or kill.
        if proc.poll() is None:
            proc.kill()
        try:
            tail,err=proc.communicate(timeout=5);stdout+=tail;stderr+=err
        except (subprocess.TimeoutExpired,ValueError):pass
        raise
    finally:
        for name,data in (("child.stdout.log",signal+stdout),("child.stderr.log",stderr)):
            with (root/name).open("xb") as f:f.write(data)
        assert proc.poll() is not None,"Retain unresolved native child evidence."
        after={str(p):stamp(p,cap) for p,cap,_ in inputs}
        copy_after=stamp(disposable,128*MiB)
        with (root/"evidence.json").open("x") as f:
            json.dump(dict(mode=mode,source_before=before,source_after=after,copy_before=copy_before,copy_after=copy_after,exit_code=proc.returncode,expected_changed_source_vertices=count),f,sort_keys=True)
        assert before==after and ordinary_stamp()==ordinary_before
    print(stdout.decode(errors="replace"),end="");print(stderr.decode(errors="replace"),end="")
    assert copy_after[0]==mutated and copy_after[0]!=copy_before[0] and copy_after[1:6]==copy_before[1:6]
    assert proc.returncode==0 and ("ACTUAL_STATIC_SCULPT_COMPARISON_UI "+mode).encode() in stdout,(proc.returncode,stdout,stderr)

if __name__=="__main__":
    assert len(sys.argv)==6
    repo,exe=map(lambda p:Path(p).resolve(),sys.argv[1:3]);run(repo,exe,sys.argv[3],Path(sys.argv[4]),sys.argv[5])
